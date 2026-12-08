/*
===========================================================================
Copyright (C) 2026, ModernJK contributors

This file is part of the ModernJK source code.

ModernJK is free software; you can redistribute it and/or modify it
under the terms of the GNU General Public License version 2 as
published by the Free Software Foundation.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, see <http://www.gnu.org/licenses/>.
===========================================================================
*/

// debug.cpp -- the collision's polygons for the debug drawing (debug.h): each brush side cut by the planes of its
// brush's other sides (what is left is the side's face; a bevel, which only touches the brush, leaves nothing), each
// patch facet's surface cut by its borders; the primitives of a region found through the BSP tree; and what a trace
// hit, found back from its plane. None of it is in a trace's path.

#include "debug.h"

#include "bsp_file.h"
#include "patch.h"
#include "winding.h"
#include "collision.h"
#include "geometry.h"
#include "vector.h"

#include <shared/qcommon/q_enum.h>
#include <shared/qcommon/q_fileformats.h>
#include <shared/qcommon/q_plane.h>
#include <shared/qcommon/q_surfaceflags.h>
#include <shared/qcommon/q_trace.h>

#include <algorithm>
#include <cassert>
#include <cstring>
#include <expected>
#include <limits>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace collision {

namespace {

// the points of a cut within this distance of its plane are kept on it
constexpr float CUT_EPSILON = 0.1f;

// a polygon's points, computed in double, rounded to the floats the renderer draws
void AppendPoints(std::vector<Vec3>& points, const detail::Winding<double>& w)
{
    for (std::size_t i = 0; i < w.numPoints; i++) {
        points.push_back({static_cast<float>(w.points[i][0]), static_cast<float>(w.points[i][1]), static_cast<float>(w.points[i][2])});
    }
}

[[nodiscard]] bool Touches(const Bounds& a, const Bounds& b) noexcept
{
    return a.mins[0] <= b.maxs[0] && a.mins[1] <= b.maxs[1] && a.mins[2] <= b.maxs[2] && a.maxs[0] >= b.mins[0] && a.maxs[1] >= b.mins[1] &&
           a.maxs[2] >= b.mins[2];
}

// the square of the distance from a point to a box, 0 inside it
[[nodiscard]] float DistanceSquared(const Bounds& box, const Vec3& p) noexcept
{
    float sum = 0.0f;
    for (std::size_t i = 0; i < 3; i++) {
        const float below = box.mins[i] - p[i];
        const float above = p[i] - box.maxs[i];
        const float d = std::max({below, above, 0.0f});
        sum += d * d;
    }
    return sum;
}

[[nodiscard]] Bounds PointsBounds(std::span<const Vec3> points) noexcept
{
    Bounds bounds{.mins = points.front(), .maxs = points.front()};
    for (const Vec3& p : points) {
        for (std::size_t i = 0; i < 3; i++) {
            bounds.mins[i] = std::min(bounds.mins[i], p[i]);
            bounds.maxs[i] = std::max(bounds.maxs[i], p[i]);
        }
    }
    return bounds;
}

// the shaders' names and the shader of each brush side and patch, read from the file again; empty when the file does
// not match the clip map (another file, or none)
struct ShaderTable {
    std::vector<std::string> names;
    std::vector<std::optional<int>> sideShaders;
    std::vector<std::optional<int>> patchShaders;
};

[[nodiscard]] ShaderTable ReadShaders(std::span<const std::byte> file, const detail::Geometry& g)
{
    const std::size_t numSides = g.sides.size();
    const std::size_t numPatches = g.patches.size();
    namespace bsp = detail::bsp;
    ShaderTable table;
    bsp::Header header;
    if (file.size() < sizeof(header)) {
        return table;
    }
    std::memcpy(&header, file.data(), sizeof(header));
    const auto lump = [&](bspLump_t which) -> const bsp::Lump& { return header.lumps[static_cast<std::size_t>(std::to_underlying(which))]; };

    const auto shaders = bsp::ReadRecords<bsp::Shader>(file, lump(bspLump_t::LUMP_SHADERS), "shaders");
    const auto sides = bsp::ReadRecords<bsp::BrushSide>(file, lump(bspLump_t::LUMP_BRUSHSIDES), "brush sides");
    const auto surfaces = bsp::ReadRecords<bsp::Surface>(file, lump(bspLump_t::LUMP_SURFACES), "surfaces");
    if (!shaders || !sides || !surfaces || sides->size() != numSides) {
        return table;
    }

    const auto valid = [&](int shader) -> std::optional<int> {
        if (shader >= 0 && static_cast<std::size_t>(shader) < shaders->size()) {
            return shader;
        }
        return std::nullopt;
    };
    for (const bsp::BrushSide& side : *sides) {
        table.sideShaders.push_back(valid(side.shaderNum));
    }
    // the clip map's patches are the file's patch surfaces, in their order
    for (const bsp::Surface& surface : *surfaces) {
        if (surface.surfaceType == bsp::SurfaceType::PATCH) {
            table.patchShaders.push_back(valid(surface.shaderNum));
        }
    }
    if (table.patchShaders.size() != numPatches) {
        return {};
    }
    for (const bsp::Shader& shader : *shaders) {
        const std::string_view name(shader.shader.data(), shader.shader.size());
        table.names.emplace_back(name.substr(0, name.find('\0')));
    }
    return table;
}

} // namespace

void ClipMap::HierarchyBoxes(const Bounds& box, std::vector<HierarchyBox>& out) const
{
    const detail::Hierarchy& h = geometry_.hierarchy;
    if (h.nodes.empty()) {
        return;
    }
    struct Pending {
        int node = 0;
        int depth = 0;
    };
    std::vector<Pending> pending{{.node = 0, .depth = 1}};
    while (!pending.empty()) {
        const Pending at = pending.back();
        pending.pop_back();
        const detail::HierarchyNode& node = h.nodes[static_cast<std::size_t>(at.node)];
        for (std::size_t lane = 0; lane < detail::HIERARCHY_WIDTH; lane++) {
            const detail::ChildKind kind = detail::KindOf(node.children[lane]);
            if (kind == detail::ChildKind::EMPTY) {
                continue;
            }
            const Bounds bounds{.mins = {node.min[0][lane], node.min[1][lane], node.min[2][lane]},
                                .maxs = {node.max[0][lane], node.max[1][lane], node.max[2][lane]}};
            if (!Touches(bounds, box)) {
                continue;
            }
            out.push_back({.bounds = bounds, .depth = at.depth, .leaf = kind == detail::ChildKind::LEAF});
            if (kind == detail::ChildKind::NODE) {
                pending.push_back({.node = detail::IndexOf(node.children[lane]), .depth = at.depth + 1});
            }
        }
    }
}

void ClipMap::Primitives(int model, const Bounds& box, contentsFlags_t mask, std::vector<Primitive>& out) const
{
    assert(model >= 0 && model < NumModels());
    const detail::Geometry& g = geometry_;
    const detail::Model& m = g.models[static_cast<std::size_t>(model)];

    std::vector<bool> seenBrushes(g.brushes.size());
    std::vector<bool> seenPatches(g.patches.size());
    const auto addLeaf = [&](const detail::Leaf& leaf) {
        for (int k = 0; k < leaf.numBrushes; k++) {
            const auto b = static_cast<std::size_t>(g.leafBrushes[detail::Index(leaf.firstBrush, k)]);
            if (seenBrushes[b]) {
                continue;
            }
            seenBrushes[b] = true;
            if (Any(g.brushes[b].contents & mask) && Touches(g.brushes[b].bounds, box)) {
                out.push_back({.kind = Primitive::Kind::BRUSH, .index = static_cast<int>(b)});
            }
        }
        for (int k = 0; k < leaf.numPatches; k++) {
            const auto p = static_cast<std::size_t>(g.leafPatches[detail::Index(leaf.firstPatch, k)]);
            if (seenPatches[p]) {
                continue;
            }
            seenPatches[p] = true;
            if (Any(g.patches[p].contents & mask) && Touches(g.patchCollides[p].bounds, box)) {
                out.push_back({.kind = Primitive::Kind::PATCH, .index = static_cast<int>(p)});
            }
        }
    };

    if (m.kind != detail::ModelKind::WORLD) {
        addLeaf(m.leaf);
        return;
    }

    // the leaves the box touches, down the tree from node 0
    std::vector<int> pending{0};
    while (!pending.empty()) {
        const int num = pending.back();
        pending.pop_back();
        if (num < 0) {
            addLeaf(g.leafs[static_cast<std::size_t>(-1 - num)]);
            continue;
        }
        const detail::Node& node = g.nodes[static_cast<std::size_t>(num)];
        const detail::BoxSide side = detail::BoxOnPlaneSide(box, node.plane);
        if (side != detail::BoxSide::BACK) {
            pending.push_back(node.children[0]);
        }
        if (side != detail::BoxSide::FRONT) {
            pending.push_back(node.children[1]);
        }
    }
}

contentsFlags_t ClipMap::PrimitiveContents(Primitive primitive) const noexcept
{
    const auto i = static_cast<std::size_t>(primitive.index);
    return primitive.kind == Primitive::Kind::BRUSH ? geometry_.brushes[i].contents : geometry_.patches[i].contents;
}

void DebugMesh::AddBrush(const detail::Geometry& g, const detail::Brush& brush, std::span<const std::optional<int>> sideShaders)
{
    for (int i = 0; i < brush.numSides; i++) {
        const std::size_t sideIndex = detail::Index(brush.firstSide, i);
        const cplane_t& plane = g.sides[sideIndex].plane;
        std::optional<detail::Winding<double>> w = detail::BaseWindingForPlane(detail::ToReal<double>(plane.normal), static_cast<double>(plane.dist));

        // what of the side's plane lies behind every other side is its face
        for (int j = 0; j < brush.numSides && w; j++) {
            if (j == i) {
                continue;
            }
            const cplane_t& other = g.sides[detail::Index(brush.firstSide, j)].plane;
            const detail::Plane4D behind{-static_cast<double>(other.normal[0]), -static_cast<double>(other.normal[1]), -static_cast<double>(other.normal[2]),
                                         -static_cast<double>(other.dist)};
            if (detail::ChopWindingInPlace(*w, behind, static_cast<double>(CUT_EPSILON)) != detail::ChopResult::KEPT) {
                w.reset();
            }
        }
        if (!w || w->numPoints < 3) {
            continue; // a bevel, or a side another one covers
        }

        faces_.push_back({.firstPoint = static_cast<std::uint32_t>(points_.size()),
                          .numPoints = static_cast<std::uint32_t>(w->numPoints),
                          .normal = {plane.normal[0], plane.normal[1], plane.normal[2]},
                          .dist = plane.dist,
                          .number = i,
                          .shader = sideShaders.empty() ? std::nullopt : sideShaders[sideIndex]});
        AppendPoints(points_, *w);
    }
}

void DebugMesh::AddPatch(const detail::PatchCollide<double>& pc, std::optional<int> shader)
{
    for (std::size_t f = 0; f < pc.facets.size(); f++) {
        const detail::Facet& facet = pc.facets[f];
        const std::expected<detail::Winding<double>, detail::FacetPolygonError> w = detail::FacetPolygon<double>(pc, facet);
        if (!w || w->numPoints < 3) {
            continue;
        }
        const detail::Plane4D& surface = pc.planes[facet.surface.Plane()];

        faces_.push_back({.firstPoint = static_cast<std::uint32_t>(points_.size()),
                          .numPoints = static_cast<std::uint32_t>(w->numPoints),
                          .normal = {static_cast<float>(surface[0]), static_cast<float>(surface[1]), static_cast<float>(surface[2])},
                          .dist = static_cast<float>(surface[3]),
                          .number = static_cast<int>(f),
                          .shader = shader});
        AppendPoints(points_, *w);
    }
}

DebugMesh DebugMesh::Build(const ClipMap& map, std::span<const std::byte> file)
{
    const detail::Geometry& g = map.geometry_;
    const ShaderTable shaders = ReadShaders(file, g);

    DebugMesh mesh;
    mesh.shaders_ = shaders.names;
    mesh.brushFirstFace_.reserve(g.brushes.size() + 1);
    for (const detail::Brush& brush : g.brushes) {
        mesh.brushFirstFace_.push_back(static_cast<std::uint32_t>(mesh.faces_.size()));
        mesh.AddBrush(g, brush, shaders.sideShaders);
    }
    mesh.brushFirstFace_.push_back(static_cast<std::uint32_t>(mesh.faces_.size()));

    mesh.patchFirstFace_.reserve(g.patches.size() + 1);
    for (std::size_t p = 0; p < g.patches.size(); p++) {
        mesh.patchFirstFace_.push_back(static_cast<std::uint32_t>(mesh.faces_.size()));
        mesh.AddPatch(g.patchCollides[p], shaders.patchShaders.empty() ? std::nullopt : shaders.patchShaders[p]);
    }
    mesh.patchFirstFace_.push_back(static_cast<std::uint32_t>(mesh.faces_.size()));

    mesh.points_.shrink_to_fit();
    mesh.faces_.shrink_to_fit();
    return mesh;
}

std::span<const DebugMesh::Face> DebugMesh::Faces(Primitive primitive) const noexcept
{
    const std::vector<std::uint32_t>& first = primitive.kind == Primitive::Kind::BRUSH ? brushFirstFace_ : patchFirstFace_;
    const auto i = static_cast<std::size_t>(primitive.index);
    if (i + 1 >= first.size()) {
        return {};
    }
    return std::span(faces_).subspan(first[i], first[i + 1] - first[i]);
}

std::span<const Vec3> DebugMesh::Points(const Face& face) const noexcept
{
    return std::span(points_).subspan(face.firstPoint, face.numPoints);
}

std::string_view DebugMesh::ShaderName(std::optional<int> shader) const noexcept
{
    if (!shader || *shader < 0 || static_cast<std::size_t>(*shader) >= shaders_.size()) {
        return {};
    }
    return shaders_[static_cast<std::size_t>(*shader)];
}

std::size_t DebugMesh::Bytes() const noexcept
{
    std::size_t bytes = (points_.capacity() * sizeof(Vec3)) + (faces_.capacity() * sizeof(Face)) +
                        ((brushFirstFace_.capacity() + patchFirstFace_.capacity()) * sizeof(std::uint32_t)) + (shaders_.capacity() * sizeof(std::string));
    for (const std::string& name : shaders_) {
        bytes += name.capacity();
    }
    return bytes;
}

std::optional<DebugMesh::Hit> DebugMesh::FindHit(const ClipMap& map, int model, const traceResult_t& trace, contentsFlags_t mask) const
{
    if (trace.fraction >= 1.0f || trace.allsolid != 0) {
        return std::nullopt;
    }

    // the trace stops SURFACE_CLIP_EPSILON before what it hits: the primitives within a unit of its end
    const Vec3 end{trace.endpos[0], trace.endpos[1], trace.endpos[2]};
    const Bounds around{.mins = {end[0] - 1, end[1] - 1, end[2] - 1}, .maxs = {end[0] + 1, end[1] + 1, end[2] + 1}};
    std::vector<Primitive> candidates;
    map.Primitives(model, around, mask, candidates);

    std::optional<Hit> best;
    float bestDistance = std::numeric_limits<float>::max();
    for (const Primitive candidate : candidates) {
        for (const Face& face : Faces(candidate)) {
            if (face.normal[0] != trace.plane.normal[0] || face.normal[1] != trace.plane.normal[1] || face.normal[2] != trace.plane.normal[2] ||
                face.dist != trace.plane.dist) {
                continue;
            }
            const float distance = DistanceSquared(PointsBounds(Points(face)), end);
            if (distance < bestDistance) {
                bestDistance = distance;
                best = Hit{.primitive = candidate, .face = &face};
            }
        }
    }
    return best;
}

} // namespace collision
