/*
===========================================================================
Copyright (C) 1999 - 2005, Id Software, Inc.
Copyright (C) 2000 - 2013, Raven Software, Inc.
Copyright (C) 2001 - 2013, Activision, Inc.
Copyright (C) 2013 - 2015, OpenJK contributors
Copyright (C) 2026, ModernJK contributors

This file is part of the OpenJK source code.

OpenJK is free software; you can redistribute it and/or modify it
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

// load.cpp -- a map's clip map read from its file (collision.h): the lumps the collision needs, the curved patches cut
// into facets, model 0's hierarchy; and the temporary box's brush. Every index of the file the collision reads is
// checked before anything follows it (a leaf's brushes, a node's children, a model's surfaces, a leaf's cluster and
// area), the BSP tree's shape too (no loop, no node shared, a bounded depth), and the map refused with which element
// names what, out of which array: a map comes from any pk3 a server or a player adds.

#include "bsp_file.h"
#include "collision.h"
#include "hierarchy.h"
#include "patch.h"
#include "geometry.h"
#include "grid.h"
#include "vector.h"

#include <shared/qcommon/q_limits.h>
#include <shared/qcommon/q_enum.h>
#include <shared/qcommon/q_fileformats.h>
#include <shared/qcommon/q_plane.h>
#include <shared/qcommon/q_surfaceflags.h>

#include <fmt/format.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>
#include <utility>
#include <expected>
#include <span>
#include <string>
#include <vector>

namespace collision {

namespace {

constexpr int MAX_PATCH_VERTS = 1024;
constexpr int VIS_HEADER = 8;
// the areas a snapshot's bits can carry
constexpr int MAX_AREAS = MAX_MAP_AREA_BYTES * 8;
// the deepest leaf of the BSP tree, in nodes from node 0: the walk of a box's leaves is recursive (the deepest of the
// 102 maps of the three games: 90, Jedi Outcast's yavin_canyon)
constexpr int MAX_TREE_DEPTH = 1024;

using detail::bsp::ReadRecords;

[[nodiscard]] bool InRange(int first, int count, std::size_t size) noexcept
{
    return first >= 0 && count >= 0 && static_cast<std::size_t>(first) + static_cast<std::size_t>(count) <= size;
}

// why a map is refused: an element whose list reaches past an array, or which names an element past it
[[nodiscard]] std::string ListOutOfMap(std::string_view element, std::size_t index, std::string_view what, int first, int count, std::size_t size)
{
    return fmt::format("{} {} lists {} {} from {}, out of the map's {}", element, index, count, what, first, size);
}

[[nodiscard]] std::string NameOutOfMap(std::string_view element, std::size_t index, std::string_view what, int value, std::size_t size)
{
    return fmt::format("{} {} names {} {}, out of the map's {}", element, index, what, value, size);
}

} // namespace

// reads the lumps into a ClipMap, whose members it reaches as a friend
class Loader {
public:
    Loader(std::span<const std::byte> file_, const LoadOptions& options_, std::vector<Message>& messages_) : file(file_), options(options_), messages(messages_)
    {
    }
    Loader(const Loader&) = delete;
    Loader(Loader&&) = delete;
    Loader& operator=(const Loader&) = delete;
    Loader& operator=(Loader&&) = delete;
    ~Loader() = default;

    // the map the file holds, or why it is refused
    [[nodiscard]] std::expected<ClipMap, std::string> Load()
    {
        if (file.size() < sizeof(header)) {
            return std::unexpected(std::string("too short for a header"));
        }
        std::memcpy(&header, file.data(), sizeof(header));
        if (header.version != BSP_VERSION) {
            return std::unexpected(fmt::format("has wrong version number ({} should be {})", header.version, BSP_VERSION));
        }

        // each lump after those its indices name: the leaves before the visibility, which can replace their number of
        // clusters; the surfaces before the models, which list them
        for (const auto step :
             {&Loader::LoadShaders, &Loader::LoadLeafs, &Loader::LoadLeafBrushes, &Loader::LoadLeafSurfaces, &Loader::LoadPlanes, &Loader::LoadBrushSides,
              &Loader::LoadBrushes, &Loader::LoadPatches, &Loader::LoadSubmodels, &Loader::LoadNodes, &Loader::LoadEntityString, &Loader::LoadVisibility}) {
            auto loaded = (this->*step)();
            if (!loaded) {
                return std::unexpected(std::move(loaded.error()));
            }
        }
        // a hierarchy's child numbers its primitives in 26 bits
        detail::Geometry& g = map.geometry_;
        if (g.brushes.size() + g.patches.size() > detail::MAX_CHILD_INDEX) {
            return std::unexpected(
                fmt::format("{} brushes and {} patches, more than the {} a hierarchy numbers", g.brushes.size(), g.patches.size(), detail::MAX_CHILD_INDEX));
        }
        LinkPatches();
        detail::BuildPlaneGroups(g);
        map.FloodAreaConnections();
        g.hierarchy = detail::BuildHierarchy(g, g.models[0], options.hierarchy);
        return std::move(map);
    }

private:
    struct ShaderInfo {
        surfaceFlags_t surfaceFlags = surfaceFlags_t::SURF_NONE;
        contentsFlags_t contents = contentsFlags_t::CONTENTS_NONE;
        bool bevel = false; // noshader, the shader the map's compiler gives the bevels it adds
    };

    // a leaf's or a model's surfaces, as the file lists them
    struct SurfaceList {
        int first = 0;
        int count = 0;
    };

    std::span<const std::byte> file;
    detail::bsp::Header header;
    LoadOptions options;
    std::vector<Message>& messages;
    ClipMap map;
    std::vector<ShaderInfo> shaders;
    std::vector<int> leafSurfaces;            // the file's: surfaces, of which the patches are kept
    std::vector<SurfaceList> leafSurfaceList; // per leaf
    std::vector<int> modelSurfaces;           // the brush models' surfaces, one after the other
    std::vector<SurfaceList> modelSurfaceList;
    std::vector<cplane_t> planes;  // copied into the sides and the nodes
    std::vector<int> surfacePatch; // per surface of the file: its patch, or none
    std::vector<bool> surfaceIsPatch;

    [[nodiscard]] const detail::bsp::Lump& LumpOf(bspLump_t lump) const noexcept { return header.lumps[static_cast<std::size_t>(std::to_underlying(lump))]; }

    [[nodiscard]] std::expected<void, std::string> LoadShaders()
    {
        auto in = ReadRecords<detail::bsp::Shader>(file, LumpOf(bspLump_t::LUMP_SHADERS), "CMod_LoadShaders");
        if (!in) {
            return std::unexpected(in.error());
        }
        if (in->empty()) {
            return std::unexpected(std::string("Map with no shaders"));
        }
        shaders.reserve(in->size());
        bool bevelShaderFound = false;
        for (const detail::bsp::Shader& shader : *in) {
            const bool bevel = IsBevelShader(shader.shader);
            shaders.push_back({.surfaceFlags = static_cast<surfaceFlags_t>(shader.surfaceFlags),
                               .contents = static_cast<contentsFlags_t>(shader.contentFlags),
                               .bevel = bevel});
            if (bevel && !bevelShaderFound) {
                map.bevelSurfaceFlags_ = shaders.back().surfaceFlags;
                bevelShaderFound = true;
            }
        }
        return {};
    }

    // the map's compiler writes the bevels it adds with the shader "noshader" (EmitShader of a side without a shader, id's
    // q3map/writebsp.c), which its shaders' lump names as it names the others, compared without the case
    [[nodiscard]] static bool IsBevelShader(const std::array<char, 64>& name) noexcept
    {
        constexpr std::string_view BEVEL = "noshader";
        for (std::size_t i = 0; i < BEVEL.size(); i++) {
            const char c = name[i];
            if ((c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c) != BEVEL[i]) {
                return false;
            }
        }
        return name[BEVEL.size()] == '\0';
    }

    [[nodiscard]] std::expected<void, std::string> LoadLeafs()
    {
        auto in = ReadRecords<detail::bsp::Leaf>(file, LumpOf(bspLump_t::LUMP_LEAFS), "CMod_LoadLeafs");
        if (!in) {
            return std::unexpected(in.error());
        }
        if (in->empty()) {
            return std::unexpected(std::string("Map with no leafs"));
        }

        int numAreas = 0;
        map.geometry_.leafs.reserve(in->size());
        leafSurfaceList.reserve(in->size());
        for (std::size_t i = 0; i < in->size(); i++) {
            const detail::bsp::Leaf& leaf = (*in)[i];
            if (leaf.cluster < -1) {
                return std::unexpected(fmt::format("leaf {} names cluster {}: -1 is none, the others count from 0", i, leaf.cluster));
            }
            // the clusters count from 0 over the leaves, each in one: their number, a row of the visibility, needs no more
            if (std::cmp_greater_equal(leaf.cluster, in->size())) {
                return std::unexpected(fmt::format("leaf {} names cluster {}: a map has fewer clusters than its {} leaves", i, leaf.cluster, in->size()));
            }
            if (leaf.area < -1 || leaf.area >= MAX_AREAS) {
                return std::unexpected(
                    fmt::format("leaf {} names area {}: the areas go from -1 (none) to {}, as many as a snapshot carries", i, leaf.area, MAX_AREAS - 1));
            }
            map.geometry_.leafs.push_back({.cluster = leaf.cluster,
                                           .area = leaf.area,
                                           .firstBrush = leaf.firstLeafBrush,
                                           .numBrushes = leaf.numLeafBrushes,
                                           .firstPatch = 0,
                                           .numPatches = 0});
            leafSurfaceList.push_back({.first = leaf.firstLeafSurface, .count = leaf.numLeafSurfaces});

            if (leaf.cluster >= map.numClusters_) {
                map.numClusters_ = leaf.cluster + 1;
            }
            if (leaf.area >= numAreas) {
                numAreas = leaf.area + 1;
            }
        }

        map.areas_.resize(static_cast<std::size_t>(numAreas));
        map.areaPortals_.resize(static_cast<std::size_t>(numAreas) * static_cast<std::size_t>(numAreas));
        return {};
    }

    [[nodiscard]] std::expected<void, std::string> LoadLeafBrushes()
    {
        auto in = ReadRecords<std::int32_t>(file, LumpOf(bspLump_t::LUMP_LEAFBRUSHES), "CMod_LoadLeafBrushes");
        if (!in) {
            return std::unexpected(in.error());
        }
        const std::vector<detail::Leaf>& leafs = map.geometry_.leafs;
        for (std::size_t i = 0; i < leafs.size(); i++) {
            if (!InRange(leafs[i].firstBrush, leafs[i].numBrushes, in->size())) {
                return std::unexpected(ListOutOfMap("leaf", i, "leaf brushes", leafs[i].firstBrush, leafs[i].numBrushes, in->size()));
            }
        }
        map.geometry_.leafBrushes.assign(in->begin(), in->end());
        return {};
    }

    [[nodiscard]] std::expected<void, std::string> LoadLeafSurfaces()
    {
        auto in = ReadRecords<std::int32_t>(file, LumpOf(bspLump_t::LUMP_LEAFSURFACES), "CMod_LoadLeafSurfaces");
        if (!in) {
            return std::unexpected(in.error());
        }
        for (std::size_t i = 0; i < leafSurfaceList.size(); i++) {
            if (!InRange(leafSurfaceList[i].first, leafSurfaceList[i].count, in->size())) {
                return std::unexpected(ListOutOfMap("leaf", i, "leaf surfaces", leafSurfaceList[i].first, leafSurfaceList[i].count, in->size()));
            }
        }
        leafSurfaces.assign(in->begin(), in->end());
        return {};
    }

    [[nodiscard]] std::expected<void, std::string> LoadPlanes()
    {
        auto in = ReadRecords<detail::bsp::Plane>(file, LumpOf(bspLump_t::LUMP_PLANES), "CMod_LoadPlanes");
        if (!in) {
            return std::unexpected(in.error());
        }
        if (in->empty()) {
            return std::unexpected(std::string("Map with no planes"));
        }

        planes.reserve(in->size());
        for (const detail::bsp::Plane& plane : *in) {
            cplane_t out{};
            unsigned bits = 0;
            for (std::size_t j = 0; j < 3; j++) {
                out.normal[j] = plane.normal[j];
                if (out.normal[j] < 0) {
                    bits |= 1U << j;
                }
            }

            out.dist = plane.dist;
            out.type = detail::PlaneTypeForNormal(out.normal);
            out.signbits = static_cast<std::uint8_t>(bits);
            planes.push_back(out);
        }
        return {};
    }

    [[nodiscard]] std::expected<void, std::string> LoadBrushSides()
    {
        auto in = ReadRecords<detail::bsp::BrushSide>(file, LumpOf(bspLump_t::LUMP_BRUSHSIDES), "CMod_LoadBrushSides");
        if (!in) {
            return std::unexpected(in.error());
        }

        map.geometry_.sides.reserve(in->size());
        for (std::size_t i = 0; i < in->size(); i++) {
            const detail::bsp::BrushSide& side = (*in)[i];
            if (!InRange(side.planeNum, 1, planes.size())) {
                return std::unexpected(NameOutOfMap("brush side", i, "plane", side.planeNum, planes.size()));
            }
            if (!InRange(side.shaderNum, 1, shaders.size())) {
                return std::unexpected(NameOutOfMap("brush side", i, "shader", side.shaderNum, shaders.size()));
            }
            const ShaderInfo& shader = shaders[static_cast<std::size_t>(side.shaderNum)];
            map.geometry_.sides.push_back(
                {.plane = planes[static_cast<std::size_t>(side.planeNum)], .surfaceFlags = shader.surfaceFlags, .bevel = shader.bevel});
        }
        return {};
    }

    [[nodiscard]] std::expected<void, std::string> LoadBrushes()
    {
        auto in = ReadRecords<detail::bsp::Brush>(file, LumpOf(bspLump_t::LUMP_BRUSHES), "CMod_LoadBrushes");
        if (!in) {
            return std::unexpected(in.error());
        }

        detail::Geometry& g = map.geometry_;
        g.brushes.reserve(in->size());
        for (std::size_t i = 0; i < in->size(); i++) {
            const detail::bsp::Brush& brush = (*in)[i];
            if (!InRange(brush.shaderNum, 1, shaders.size())) {
                return std::unexpected(NameOutOfMap("brush", i, "shader", brush.shaderNum, shaders.size()));
            }
            if (!InRange(brush.firstSide, brush.numSides, g.sides.size())) {
                return std::unexpected(ListOutOfMap("brush", i, "sides", brush.firstSide, brush.numSides, g.sides.size()));
            }
            // the bounds are read from the six axial sides
            if (brush.numSides < 6) {
                return std::unexpected(fmt::format("brush {} has {} sides: the six axial ones come first", i, brush.numSides));
            }

            detail::Brush out;
            out.firstSide = brush.firstSide;
            out.numSides = brush.numSides;
            const ShaderInfo& shader = shaders[static_cast<std::size_t>(brush.shaderNum)];
            out.contents = shader.contents;
            if (options.slickBrushesNotSolid && Any(shader.surfaceFlags & surfaceFlags_t::SURF_SLICK)) {
                out.contents &= ~contentsFlags_t::CONTENTS_SOLID;
            }

            // the sides -x, +x, -y, +y, -z, +z, which the map's compiler writes first
            for (int k = 0; k < 6; k++) {
                const cplane_t& plane = g.sides[detail::Index(brush.firstSide, k)].plane;
                const auto axis = static_cast<std::size_t>(k / 2);
                const float sign = k % 2 == 0 ? -1.0f : 1.0f;
                for (std::size_t a = 0; a < 3; a++) {
                    const float expected = a == axis ? sign : 0.0f;
                    if (plane.normal[a] != expected) {
                        return std::unexpected(fmt::format("brush {} side {} lies on the plane ({} {} {}): its first six sides, which its bounds are "
                                                           "read from, are the axial ones, -x, +x, -y, +y, -z, +z",
                                                           i, k, plane.normal[0], plane.normal[1], plane.normal[2]));
                    }
                }
            }
            const auto side = [&](int k) { return g.sides[detail::Index(brush.firstSide, k)].plane.dist; };
            out.bounds.mins[0] = -side(0);
            out.bounds.maxs[0] = side(1);
            out.bounds.mins[1] = -side(2);
            out.bounds.maxs[1] = side(3);
            out.bounds.mins[2] = -side(4);
            out.bounds.maxs[2] = side(5);
            g.brushes.push_back(out);
        }

        // the leaves' lists, read before the brushes
        for (std::size_t k = 0; k < g.leafBrushes.size(); k++) {
            if (!InRange(g.leafBrushes[k], 1, g.brushes.size())) {
                return std::unexpected(NameOutOfMap("leaf brush", k, "brush", g.leafBrushes[k], g.brushes.size()));
            }
        }
        return {};
    }

    [[nodiscard]] std::expected<void, std::string> LoadSubmodels()
    {
        auto in = ReadRecords<detail::bsp::Model>(file, LumpOf(bspLump_t::LUMP_MODELS), "CMod_LoadSubmodels");
        if (!in) {
            return std::unexpected(in.error());
        }
        if (in->empty()) {
            return std::unexpected(std::string("Map with no models"));
        }
        if (in->size() > static_cast<std::size_t>(MAX_SUBMODELS)) {
            return std::unexpected(fmt::format("{} models, more than the {} a map may have", in->size(), MAX_SUBMODELS));
        }

        detail::Geometry& g = map.geometry_;
        g.models.reserve(in->size());
        modelSurfaceList.reserve(in->size());
        for (std::size_t i = 0; i < in->size(); i++) {
            const detail::bsp::Model& model = (*in)[i];
            if (!InRange(model.firstBrush, model.numBrushes, g.brushes.size())) {
                return std::unexpected(ListOutOfMap("model", i, "brushes", model.firstBrush, model.numBrushes, g.brushes.size()));
            }
            if (!InRange(model.firstSurface, model.numSurfaces, surfaceIsPatch.size())) {
                return std::unexpected(ListOutOfMap("model", i, "surfaces", model.firstSurface, model.numSurfaces, surfaceIsPatch.size()));
            }

            detail::Model out;
            for (std::size_t j = 0; j < 3; j++) { // spread the mins / maxs by a pixel
                out.bounds.mins[j] = model.mins[j] - 1;
                out.bounds.maxs[j] = model.maxs[j] + 1;
            }

            // the world's model 0 is traced through the tree's brushes and patches; a sub-BSP's model 0 is real
            // architecture, its own list, traced through the hierarchy too
            if (i == 0 && options.kind == MapKind::WORLD) {
                out.kind = detail::ModelKind::WORLD;
                g.models.push_back(out);
                modelSurfaceList.push_back({});
                continue;
            }
            out.kind = i == 0 ? detail::ModelKind::PLACED_WORLD : detail::ModelKind::BRUSH_MODEL;

            // make a "leaf" just to hold the model's brushes and surfaces
            out.leaf.firstBrush = static_cast<int>(g.leafBrushes.size());
            out.leaf.numBrushes = model.numBrushes;
            for (int j = 0; j < model.numBrushes; j++) {
                g.leafBrushes.push_back(model.firstBrush + j);
            }

            modelSurfaceList.push_back({.first = static_cast<int>(modelSurfaces.size()), .count = model.numSurfaces});
            for (int j = 0; j < model.numSurfaces; j++) {
                modelSurfaces.push_back(model.firstSurface + j);
            }
            g.models.push_back(out);
        }
        return {};
    }

    [[nodiscard]] std::expected<void, std::string> LoadNodes()
    {
        auto in = ReadRecords<detail::bsp::Node>(file, LumpOf(bspLump_t::LUMP_NODES), "CMod_LoadNodes");
        if (!in) {
            return std::unexpected(in.error());
        }
        if (in->empty()) {
            return std::unexpected(std::string("Map has no nodes"));
        }

        detail::Geometry& g = map.geometry_;
        g.nodes.reserve(in->size());
        // each node the child of one node at most, node 0 of none: from node 0, a tree, which every walk ends
        std::vector<int> parent(in->size(), -1);
        for (std::size_t i = 0; i < in->size(); i++) {
            const detail::bsp::Node& node = (*in)[i];
            if (!InRange(node.planeNum, 1, planes.size())) {
                return std::unexpected(NameOutOfMap("node", i, "plane", node.planeNum, planes.size()));
            }
            for (const std::int32_t child : node.children) {
                if (child < 0) {
                    if (!InRange(-1 - child, 1, g.leafs.size())) {
                        return std::unexpected(NameOutOfMap("node", i, "leaf", -1 - child, g.leafs.size()));
                    }
                    continue;
                }
                if (!InRange(child, 1, in->size())) {
                    return std::unexpected(NameOutOfMap("node", i, "node", child, in->size()));
                }
                if (child == 0) {
                    return std::unexpected(fmt::format("node {} names node 0, the tree's root, as its child", i));
                }
                int& first = parent[static_cast<std::size_t>(child)];
                if (first >= 0) {
                    return std::unexpected(fmt::format("node {} is the child of node {} and of node {}", child, first, i));
                }
                first = static_cast<int>(i);
            }
            g.nodes.push_back({.plane = planes[static_cast<std::size_t>(node.planeNum)], .children = {node.children[0], node.children[1]}});
        }

        struct Pending {
            int node = 0;
            int depth = 1;
        };
        std::vector<Pending> pending{{.node = 0, .depth = 1}};
        while (!pending.empty()) {
            const Pending p = pending.back();
            pending.pop_back();
            if (p.depth > MAX_TREE_DEPTH) {
                return std::unexpected(fmt::format("node {} lies {} nodes deep in the tree, more than {}", p.node, p.depth, MAX_TREE_DEPTH));
            }
            for (const int child : g.nodes[static_cast<std::size_t>(p.node)].children) {
                if (child >= 0) {
                    pending.push_back({.node = child, .depth = p.depth + 1});
                }
            }
        }
        return {};
    }

    [[nodiscard]] std::expected<void, std::string> LoadEntityString()
    {
        const detail::bsp::Lump& lump = LumpOf(bspLump_t::LUMP_ENTITIES);
        auto in = ReadRecords<char>(file, lump, "CMod_LoadEntityString");
        if (!in) {
            return std::unexpected(in.error());
        }
        map.entityString_.assign(in->begin(), in->end());
        return {};
    }

    [[nodiscard]] std::expected<void, std::string> LoadVisibility()
    {
        auto in = ReadRecords<std::uint8_t>(file, LumpOf(bspLump_t::LUMP_VISIBILITY), "CMod_LoadVisibility");
        if (!in) {
            return std::unexpected(in.error());
        }
        if (in->empty()) {
            map.clusterBytes_ = static_cast<int>((static_cast<unsigned>(map.numClusters_) + 31U) & ~31U);
            map.visibility_.assign(static_cast<std::size_t>(map.clusterBytes_), 255);
            return {};
        }
        if (in->size() < VIS_HEADER) {
            return std::unexpected(std::string("CMod_LoadVisibility: funny lump size"));
        }

        map.vised_ = true;
        std::int32_t numClusters = 0;
        std::int32_t clusterBytes = 0;
        std::memcpy(&numClusters, in->data(), sizeof(numClusters));
        std::memcpy(&clusterBytes, std::span(*in).subspan(4).data(), sizeof(clusterBytes));
        // a row holds a bit for each cluster, and the rows fit in the lump
        if (numClusters < 0 || clusterBytes < (numClusters / 8) + (numClusters % 8 != 0 ? 1 : 0)) {
            return std::unexpected(fmt::format("the visibility's rows of {} bytes cannot hold {} clusters", clusterBytes, numClusters));
        }
        const std::int64_t rows = std::int64_t{numClusters} * std::int64_t{clusterBytes};
        const std::size_t rowBytes = in->size() - std::size_t{VIS_HEADER};
        if (std::cmp_greater(rows, rowBytes)) {
            return std::unexpected(
                fmt::format("the visibility's {} rows of {} bytes need {} bytes, its lump has {}", numClusters, clusterBytes, rows, rowBytes));
        }
        const std::vector<detail::Leaf>& leafs = map.geometry_.leafs;
        for (std::size_t i = 0; i < leafs.size(); i++) {
            if (leafs[i].cluster >= numClusters) {
                return std::unexpected(NameOutOfMap("leaf", i, "cluster", leafs[i].cluster, static_cast<std::size_t>(numClusters)));
            }
        }
        map.numClusters_ = numClusters;
        map.clusterBytes_ = clusterBytes;
        // as long as the lump, the rows followed by 8 zeros, as the engine kept them
        map.visibility_.assign(in->size(), 0);
        std::memcpy(map.visibility_.data(), std::span(*in).subspan(VIS_HEADER).data(), in->size() - VIS_HEADER);
        return {};
    }

    [[nodiscard]] std::expected<void, std::string> LoadPatches()
    {
        auto surfaces = ReadRecords<detail::bsp::Surface>(file, LumpOf(bspLump_t::LUMP_SURFACES), "MOD_LoadBmodel");
        if (!surfaces) {
            return std::unexpected(surfaces.error());
        }
        auto verts = ReadRecords<detail::bsp::DrawVert>(file, LumpOf(bspLump_t::LUMP_DRAWVERTS), "MOD_LoadBmodel");
        if (!verts) {
            return std::unexpected(verts.error());
        }

        // the leaves' lists, read before the surfaces
        for (std::size_t k = 0; k < leafSurfaces.size(); k++) {
            if (!InRange(leafSurfaces[k], 1, surfaces->size())) {
                return std::unexpected(NameOutOfMap("leaf surface", k, "surface", leafSurfaces[k], surfaces->size()));
            }
        }

        surfacePatch.assign(surfaces->size(), 0);
        surfaceIsPatch.assign(surfaces->size(), false);

        // each patch's grid as the renderer subdivides it; the drawn ones (without SURF_NODRAW) then stitched as it
        // stitches them, a patch it leaves out subdivided alone (grid.h)
        std::vector<detail::PatchGrid> grids;
        std::vector<std::size_t> gridSurfaces; // each grid's surface
        std::vector<bool> drawn;
        std::vector<Vec3> points;
        for (std::size_t i = 0; i < surfaces->size(); i++) {
            const detail::bsp::Surface& surface = (*surfaces)[i];
            if (surface.surfaceType != detail::bsp::SurfaceType::PATCH) {
                continue; // ignore other surfaces
            }

            const int width = surface.patchWidth;
            const int height = surface.patchHeight;
            // both widened before their product, which can pass an int's range
            if (width < 0 || height < 0 || std::int64_t{width} * std::int64_t{height} > MAX_PATCH_VERTS) {
                return std::unexpected(
                    fmt::format("surface {} is a patch of {} by {} points: {} points at most, no size negative", i, width, height, MAX_PATCH_VERTS));
            }
            // a quadratic patch: 3 points a side at least, an odd number, no more than the renderer's grid holds
            if (width < 3 || height < 3 || width % 2 == 0 || height % 2 == 0 || width > detail::MAX_DRAWN_GRID_SIZE || height > detail::MAX_DRAWN_GRID_SIZE) {
                return std::unexpected(
                    fmt::format("surface {} is a patch of {} by {} points: an odd number from 3 to {} a side", i, width, height, detail::MAX_DRAWN_GRID_SIZE));
            }
            const int c = width * height;
            if (!InRange(surface.firstVert, c, verts->size())) {
                return std::unexpected(ListOutOfMap("surface", i, "vertices", surface.firstVert, c, verts->size()));
            }
            if (!InRange(surface.shaderNum, 1, shaders.size())) {
                return std::unexpected(NameOutOfMap("surface", i, "shader", surface.shaderNum, shaders.size()));
            }

            points.clear();
            for (int j = 0; j < c; j++) {
                points.push_back((*verts)[detail::Index(surface.firstVert, j)].xyz);
            }
            detail::PatchGrid grid = detail::SubdivideToGrid(width, height, points);
            const bool isDrawn = !Any(shaders[static_cast<std::size_t>(surface.shaderNum)].surfaceFlags & surfaceFlags_t::SURF_NODRAW);
            if (isDrawn) {
                detail::SetDetailGroup(grid, surface.lightmapVecs[0], surface.lightmapVecs[1]);
            }
            grids.push_back(std::move(grid));
            gridSurfaces.push_back(i);
            drawn.push_back(isDrawn);
        }
        std::vector<detail::PatchGrid*> stitched;
        for (std::size_t k = 0; k < grids.size(); k++) {
            if (drawn[k]) {
                stitched.push_back(&grids[k]);
            }
        }
        detail::StitchGrids(stitched);

        // their facets, the renderer's triangles
        detail::PatchBuilder<double> builder(messages);
        for (std::size_t k = 0; k < grids.size(); k++) {
            const std::size_t i = gridSurfaces[k];
            auto collide = builder.Generate(grids[k]);
            if (!collide) {
                return std::unexpected(fmt::format("surface {}: {}", i, collide.error()));
            }

            const ShaderInfo& shader = shaders[static_cast<std::size_t>((*surfaces)[i].shaderNum)];
            surfacePatch[i] = static_cast<int>(map.geometry_.patches.size());
            surfaceIsPatch[i] = true;
            map.geometry_.patches.push_back({.surfaceFlags = shader.surfaceFlags, .contents = shader.contents});
            map.geometry_.patchCollides.push_back(std::move(*collide));
        }
        return {};
    }

    // a leaf's surfaces turned into its patches, in the same order: the others have no collision; every list and
    // surface number checked when it was read
    void AppendPatches(detail::Leaf& leaf, std::span<const int> surfaces, const SurfaceList& list)
    {
        detail::Geometry& g = map.geometry_;
        leaf.firstPatch = static_cast<int>(g.leafPatches.size());
        leaf.numPatches = 0;
        for (int k = 0; k < list.count; k++) {
            const auto surface = static_cast<std::size_t>(surfaces[detail::Index(list.first, k)]);
            if (surfaceIsPatch[surface]) {
                g.leafPatches.push_back(surfacePatch[surface]);
                leaf.numPatches++;
            }
        }
    }

    void LinkPatches()
    {
        detail::Geometry& g = map.geometry_;
        for (std::size_t i = 0; i < g.leafs.size(); i++) {
            AppendPatches(g.leafs[i], leafSurfaces, leafSurfaceList[i]);
        }
        for (std::size_t i = 0; i < g.models.size(); i++) {
            if (g.models[i].kind != detail::ModelKind::WORLD) {
                AppendPatches(g.models[i].leaf, modelSurfaces, modelSurfaceList[i]);
            }
        }
    }
};

namespace detail {

void BuildPlaneGroups(Geometry& g)
{
    g.planeGroups.clear();
    for (Brush& brush : g.brushes) {
        brush.firstGroup = static_cast<int>(g.planeGroups.size());
        for (int i = 0; i < brush.numSides; i++) {
            const auto lane = static_cast<std::size_t>(i % 4);
            if (lane == 0) {
                g.planeGroups.emplace_back();
            }
            PlaneGroup& group = g.planeGroups.back();
            const cplane_t& plane = g.sides[Index(brush.firstSide, i)].plane;
            group.normalX[lane] = static_cast<double>(plane.normal[0]);
            group.normalY[lane] = static_cast<double>(plane.normal[1]);
            group.normalZ[lane] = static_cast<double>(plane.normal[2]);
            group.dist[lane] = static_cast<double>(plane.dist);
            group.signbits[lane] = plane.signbits;
        }
    }
}

} // namespace detail

Loaded ClipMap::Load(std::span<const std::byte> file, const LoadOptions& options)
{
    Loaded loaded{.map = std::unexpected(std::string()), .messages = {}};
    Loader loader(file, options, loaded.messages);
    loaded.map = loader.Load();
    return loaded;
}

BoxModel::BoxModel()
{
    // the sides on +x, -x, +y, -y, +z, -z: as the engine's box, each +axis plane of type PLANE_X to PLANE_Z, each -axis
    // plane PLANE_NON_AXIAL with its sign bit
    detail::Geometry& g = geometry_;
    for (std::size_t i = 0; i < 6; i++) {
        cplane_t plane{};
        if ((i & 1U) == 0) {
            plane.normal[i >> 1U] = 1;
            plane.type = detail::PlaneTypeForNormal(plane.normal);
        }
        else {
            plane.normal[i >> 1U] = -1;
            plane.type = planeType_t::PLANE_NON_AXIAL;
            plane.signbits = detail::SignbitsForNormal(plane.normal);
        }
        g.sides.push_back({.plane = plane, .surfaceFlags = surfaceFlags_t::SURF_NONE});
    }

    g.brushes.push_back({.contents = contentsFlags_t::CONTENTS_BODY, .bounds = {}, .firstSide = 0, .numSides = 6, .firstGroup = 0});
    g.leafBrushes.push_back(0);

    detail::Model model;
    model.leaf.firstBrush = 0;
    model.leaf.numBrushes = 1;
    g.models.push_back(model);
    detail::BuildPlaneGroups(g);
}

void BoxModel::SetBounds(const Vec3& mins, const Vec3& maxs, contentsFlags_t contents) noexcept
{
    detail::Geometry& g = geometry_;
    g.models[0].bounds = {.mins = mins, .maxs = maxs};

    g.sides[0].plane.dist = maxs[0];
    g.sides[1].plane.dist = -mins[0];
    g.sides[2].plane.dist = maxs[1];
    g.sides[3].plane.dist = -mins[1];
    g.sides[4].plane.dist = maxs[2];
    g.sides[5].plane.dist = -mins[2];
    for (std::size_t i = 0; i < 6; i++) {
        g.planeGroups[i / 4].dist[i % 4] = static_cast<double>(g.sides[i].plane.dist);
    }

    g.brushes[0].bounds = {.mins = mins, .maxs = maxs};
    g.brushes[0].contents = contents;
}

} // namespace collision
