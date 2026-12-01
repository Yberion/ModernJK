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

// load.cpp -- a map's clip map read from its file (collision.h): the lumps the collision needs, in the engine's order,
// the curved patches cut into facets; and the temporary box's brush. An index the reading itself follows (a side's
// plane, a patch's vertices) is checked, and the map refused when it is out of the file's arrays.

#include "bsp_file.h"
#include "collision.h"
#include "hierarchy.h"
#include "patch.h"

#include <fmt/format.h>

#include <cstddef>
#include <cstring>
#include <optional>
#include <string_view>
#include <utility>

namespace collision {

namespace {

constexpr int MAX_PATCH_VERTS = 1024;
constexpr int VIS_HEADER = 8;

using detail::bsp::ReadRecords;

[[nodiscard]] bool InRange(int first, int count, std::size_t size) noexcept
{
    return first >= 0 && count >= 0 && static_cast<std::size_t>(first) + static_cast<std::size_t>(count) <= size;
}

} // namespace

// reads the lumps into a ClipMap, whose members it reaches as a friend
struct Loader {
    struct ShaderInfo {
        surfaceFlags_t surfaceFlags = surfaceFlags_t::SURF_NONE;
        contentsFlags_t contents = contentsFlags_t::CONTENTS_NONE;
    };

    // a leaf's or a model's surfaces, as the file lists them
    struct SurfaceList {
        int first = 0;
        int count = 0;
    };

    std::span<const std::byte> file;
    detail::bsp::Header header;
    LoadOptions options;
    std::vector<Message>* messages; // not null
    ClipMap map;
    std::vector<ShaderInfo> shaders;
    std::vector<int> leafSurfaces;            // the file's: surfaces, of which the patches are kept
    std::vector<SurfaceList> leafSurfaceList; // per leaf
    std::vector<int> modelSurfaces;           // the brush models' surfaces, one after the other
    std::vector<SurfaceList> modelSurfaceList;
    std::vector<cplane_t> planes;  // copied into the sides and the nodes
    std::vector<int> surfacePatch; // per surface of the file: its patch, or none
    std::vector<bool> surfaceIsPatch;

    Loader(std::span<const std::byte> file_, const LoadOptions& options_, std::vector<Message>& messages_)
        : file(file_), options(options_), messages(&messages_)
    {
    }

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
        for (const detail::bsp::Shader& shader : *in) {
            shaders.push_back(
                {.surfaceFlags = static_cast<surfaceFlags_t>(shader.surfaceFlags), .contents = static_cast<contentsFlags_t>(shader.contentFlags)});
        }
        return {};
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
        for (const detail::bsp::Leaf& leaf : *in) {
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
        map.geometry_.leafBrushes.assign(in->begin(), in->end());
        return {};
    }

    [[nodiscard]] std::expected<void, std::string> LoadLeafSurfaces()
    {
        auto in = ReadRecords<std::int32_t>(file, LumpOf(bspLump_t::LUMP_LEAFSURFACES), "CMod_LoadLeafSurfaces");
        if (!in) {
            return std::unexpected(in.error());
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
        for (const detail::bsp::BrushSide& side : *in) {
            if (!InRange(side.planeNum, 1, planes.size())) {
                return std::unexpected(fmt::format("CMod_LoadBrushSides: bad planeNum: {}", side.planeNum));
            }
            if (!InRange(side.shaderNum, 1, shaders.size())) {
                return std::unexpected(fmt::format("CMod_LoadBrushSides: bad shaderNum: {}", side.shaderNum));
            }
            map.geometry_.sides.push_back(
                {.plane = planes[static_cast<std::size_t>(side.planeNum)], .surfaceFlags = shaders[static_cast<std::size_t>(side.shaderNum)].surfaceFlags});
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
        for (const detail::bsp::Brush& brush : *in) {
            if (!InRange(brush.shaderNum, 1, shaders.size())) {
                return std::unexpected(fmt::format("CMod_LoadBrushes: bad shaderNum: {}", brush.shaderNum));
            }
            // the bounds are read from the six axial sides
            if (!InRange(brush.firstSide, brush.numSides, g.sides.size()) || !InRange(brush.firstSide, 6, g.sides.size())) {
                return std::unexpected(fmt::format("CMod_LoadBrushes: bad sides: {} from {}", brush.numSides, brush.firstSide));
            }

            detail::Brush out;
            out.firstSide = brush.firstSide;
            out.numSides = brush.numSides;
            out.contents = shaders[static_cast<std::size_t>(brush.shaderNum)].contents;

            // the sides -x, +x, -y, +y, -z, +z
            const auto side = [&](int k) { return g.sides[detail::Index(brush.firstSide, k)].plane.dist; };
            out.bounds.mins[0] = -side(0);
            out.bounds.maxs[0] = side(1);
            out.bounds.mins[1] = -side(2);
            out.bounds.maxs[1] = side(3);
            out.bounds.mins[2] = -side(4);
            out.bounds.maxs[2] = side(5);
            g.brushes.push_back(out);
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
            return std::unexpected(std::string("MAX_SUBMODELS exceeded"));
        }

        detail::Geometry& g = map.geometry_;
        g.models.reserve(in->size());
        modelSurfaceList.reserve(in->size());
        for (std::size_t i = 0; i < in->size(); i++) {
            const detail::bsp::Model& model = (*in)[i];
            detail::Model out;
            for (std::size_t j = 0; j < 3; j++) { // spread the mins / maxs by a pixel
                out.bounds.mins[j] = model.mins[j] - 1;
                out.bounds.maxs[j] = model.maxs[j] + 1;
            }

            // the world's model 0 is traced through the tree; a sub-BSP's model 0 can be real architecture, a model as
            // the others
            if (i == 0 && options.kind == MapKind::WORLD) {
                out.usesTree = true;
                g.models.push_back(out);
                modelSurfaceList.push_back({});
                continue;
            }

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

        map.geometry_.nodes.reserve(in->size());
        for (const detail::bsp::Node& node : *in) {
            if (!InRange(node.planeNum, 1, planes.size())) {
                return std::unexpected(fmt::format("CMod_LoadNodes: bad planeNum: {}", node.planeNum));
            }
            map.geometry_.nodes.push_back({.plane = planes[static_cast<std::size_t>(node.planeNum)], .children = {node.children[0], node.children[1]}});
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

        surfacePatch.assign(surfaces->size(), 0);
        surfaceIsPatch.assign(surfaces->size(), false);
        detail::PatchBuilder<double> builder(*messages);
        std::vector<Vec3> points;

        // scan through all the surfaces, but only load patches, not planar faces
        for (std::size_t i = 0; i < surfaces->size(); i++) {
            const detail::bsp::Surface& surface = (*surfaces)[i];
            if (surface.surfaceType != detail::bsp::SurfaceType::PATCH) {
                continue; // ignore other surfaces
            }

            const int width = surface.patchWidth;
            const int height = surface.patchHeight;
            const int c = width * height;
            if (c > MAX_PATCH_VERTS) {
                return std::unexpected(std::string("ParseMesh: MAX_PATCH_VERTS"));
            }
            if (!InRange(surface.firstVert, c, verts->size())) {
                return std::unexpected(fmt::format("ParseMesh: bad vertices: {} from {}", c, surface.firstVert));
            }
            if (!InRange(surface.shaderNum, 1, shaders.size())) {
                return std::unexpected(fmt::format("ParseMesh: bad shaderNum: {}", surface.shaderNum));
            }

            points.clear();
            for (int j = 0; j < c; j++) {
                points.push_back((*verts)[detail::Index(surface.firstVert, j)].xyz);
            }

            auto collide = builder.Generate({.width = width, .height = height}, points);
            if (!collide) {
                return std::unexpected(collide.error());
            }

            const ShaderInfo& shader = shaders[static_cast<std::size_t>(surface.shaderNum)];
            surfacePatch[i] = static_cast<int>(map.geometry_.patches.size());
            surfaceIsPatch[i] = true;
            map.geometry_.patches.push_back({.surfaceFlags = shader.surfaceFlags, .contents = shader.contents});
            map.geometry_.patchCollides.push_back(std::move(*collide));
        }
        return {};
    }

    // a leaf's surfaces turned into its patches, in the same order: the others have no collision
    void AppendPatches(detail::Leaf& leaf, std::span<const int> surfaces, const SurfaceList& list, std::string_view owner, std::size_t ownerIndex)
    {
        detail::Geometry& g = map.geometry_;
        leaf.firstPatch = static_cast<int>(g.leafPatches.size());
        leaf.numPatches = 0;
        if (!InRange(list.first, list.count, surfaces.size())) {
            messages->push_back({.level = MessageLevel::WARNING,
                                 .text = fmt::format("{} {} lists surfaces out of the map: {} from {}", owner, ownerIndex, list.count, list.first)});
            return;
        }
        for (int k = 0; k < list.count; k++) {
            const int surface = surfaces[detail::Index(list.first, k)];
            if (!InRange(surface, 1, surfaceIsPatch.size())) {
                messages->push_back({.level = MessageLevel::WARNING, .text = fmt::format("{} {} lists surface {} out of the map", owner, ownerIndex, surface)});
                continue;
            }
            if (surfaceIsPatch[static_cast<std::size_t>(surface)]) {
                g.leafPatches.push_back(surfacePatch[static_cast<std::size_t>(surface)]);
                leaf.numPatches++;
            }
        }
    }

    void LinkPatches()
    {
        detail::Geometry& g = map.geometry_;
        for (std::size_t i = 0; i < g.leafs.size(); i++) {
            AppendPatches(g.leafs[i], leafSurfaces, leafSurfaceList[i], "leaf", i);
        }
        for (std::size_t i = 0; i < g.models.size(); i++) {
            if (!g.models[i].usesTree) {
                AppendPatches(g.models[i].leaf, modelSurfaces, modelSurfaceList[i], "model", i);
            }
        }
    }

    [[nodiscard]] std::expected<void, std::string> Load()
    {
        if (file.size() < sizeof(header)) {
            return std::unexpected(std::string("too short for a header"));
        }
        std::memcpy(&header, file.data(), sizeof(header));
        if (header.version != BSP_VERSION) {
            return std::unexpected(fmt::format("has wrong version number ({} should be {})", header.version, BSP_VERSION));
        }

        // in the engine's order: the leaves before the visibility, which can replace their number of clusters
        for (const auto step :
             {&Loader::LoadShaders, &Loader::LoadLeafs, &Loader::LoadLeafBrushes, &Loader::LoadLeafSurfaces, &Loader::LoadPlanes, &Loader::LoadBrushSides,
              &Loader::LoadBrushes, &Loader::LoadSubmodels, &Loader::LoadNodes, &Loader::LoadEntityString, &Loader::LoadVisibility, &Loader::LoadPatches}) {
            auto loaded = (this->*step)();
            if (!loaded) {
                return loaded;
            }
        }
        LinkPatches();
        detail::BuildPlaneGroups(map.geometry_);
        map.FloodAreaConnections();
        if (options.kind == MapKind::WORLD) {
            map.geometry_.hierarchy = detail::BuildHierarchy(map.geometry_, options.hierarchy);
        }
        return {};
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
    auto result = loader.Load();
    if (!result) {
        loaded.map = std::unexpected(std::move(result.error()));
    }
    else {
        loaded.map = std::move(loader.map);
    }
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

    g.brushes.push_back({.contents = Contents(), .bounds = {}, .firstSide = 0, .numSides = 6, .firstGroup = 0});
    g.leafBrushes.push_back(0);

    detail::Model model;
    model.leaf.firstBrush = 0;
    model.leaf.numBrushes = 1;
    g.models.push_back(model);
    detail::BuildPlaneGroups(g);
}

void BoxModel::SetBounds(const Vec3& mins, const Vec3& maxs) noexcept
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
}

} // namespace collision
