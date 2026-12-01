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

// map.cpp -- the tests' map (collision.h), its lumps written as the map compiler writes them: the records of
// src/shared/collision/bsp_file.h, one lump after the other behind the header.

#include "collision.h"

#include <shared/collision/bsp_file.h>
#include <shared/qcommon/q_surfaceflags.h>

#include <array>
#include <cstring>
#include <span>
#include <string_view>

namespace {

using namespace collision::detail::bsp;

constexpr auto SOLID = static_cast<std::uint32_t>(contentsFlags_t::CONTENTS_SOLID);

template <typename T> void Append(std::vector<std::byte>& lump, const T& record)
{
    const auto bytes = std::as_bytes(std::span(&record, 1));
    lump.insert(lump.end(), bytes.begin(), bytes.end());
}

Shader MakeShader(std::string_view name, std::uint32_t surfaceFlags, std::uint32_t contents)
{
    Shader shader;
    std::memcpy(shader.shader.data(), name.data(), name.size());
    shader.surfaceFlags = surfaceFlags;
    shader.contentFlags = contents;
    return shader;
}

// a box's six planes in the map compiler's order, -x, +x, -y, +y, -z, +z, their normals out of the box
void AppendBoxPlanes(std::vector<std::byte>& lump, std::array<float, 3> mins, std::array<float, 3> maxs)
{
    for (std::size_t axis = 0; axis < 3; axis++) {
        Plane negative;
        negative.normal[axis] = -1;
        negative.dist = -mins[axis];
        Append(lump, negative);
        Plane positive;
        positive.normal[axis] = 1;
        positive.dist = maxs[axis];
        Append(lump, positive);
    }
}

// what the tests change in the test map
struct Changes {
    int version = BSP_VERSION;
    bool shortShaders = false;
    std::vector<NodeChildren> nodes;      // each on the ground's plane; none: the one node
    int models = 2;                       // the world, then the door as many times as needed
    std::vector<std::uint8_t> visibility; // the lump as it is; none: no visibility
};

std::vector<std::byte> Build(const Changes& changes)
{
    const int version = changes.version;
    const bool shortShaders = changes.shortShaders;
    std::array<std::vector<std::byte>, std::to_underlying(bspLump_t::HEADER_LUMPS)> lumps;
    const auto lump = [&](bspLump_t which) -> std::vector<std::byte>& { return lumps[static_cast<std::size_t>(std::to_underlying(which))]; };

    const std::string_view entities = "{\n\"classname\" \"worldspawn\"\n}\n";
    for (const char c : entities) {
        Append(lump(bspLump_t::LUMP_ENTITIES), c);
    }
    Append(lump(bspLump_t::LUMP_ENTITIES), '\0');

    Append(lump(bspLump_t::LUMP_SHADERS), MakeShader("textures/floor", static_cast<std::uint32_t>(surfaceFlags_t::SURF_METALSTEPS), SOLID));
    Append(lump(bspLump_t::LUMP_SHADERS), MakeShader("textures/door", 0, SOLID));
    if (shortShaders) {
        lump(bspLump_t::LUMP_SHADERS).pop_back();
    }

    // planes 0 to 5: the floor's; 6 to 11: the door's; 12: the node's, z = 0
    AppendBoxPlanes(lump(bspLump_t::LUMP_PLANES), {-512, -512, -64}, {512, 512, 0});
    AppendBoxPlanes(lump(bspLump_t::LUMP_PLANES), {100, -16, 0}, {132, 16, 64});
    Plane ground;
    ground.normal = {0, 0, 1};
    Append(lump(bspLump_t::LUMP_PLANES), ground);

    // the node: leaf 0 above the ground, leaf 1 below it
    for (const NodeChildren& children : changes.nodes.empty() ? std::vector<NodeChildren>{NodeChildren{-1, -2}} : changes.nodes) {
        Node node;
        node.planeNum = 12;
        node.children = children;
        Append(lump(bspLump_t::LUMP_NODES), node);
    }

    Leaf above;
    above.firstLeafSurface = 0;
    above.numLeafSurfaces = 1; // the patch
    Append(lump(bspLump_t::LUMP_LEAFS), above);
    Leaf below;
    below.cluster = -1;
    below.firstLeafBrush = 0;
    below.numLeafBrushes = 1; // the floor
    Append(lump(bspLump_t::LUMP_LEAFS), below);
    Append(lump(bspLump_t::LUMP_LEAFBRUSHES), std::int32_t{0});
    Append(lump(bspLump_t::LUMP_LEAFSURFACES), std::int32_t{0});

    for (std::int32_t i = 0; i < 12; i++) {
        BrushSide side;
        side.planeNum = i;
        side.shaderNum = i < 6 ? 0 : 1;
        Append(lump(bspLump_t::LUMP_BRUSHSIDES), side);
    }
    Append(lump(bspLump_t::LUMP_BRUSHES), Brush{.firstSide = 0, .numSides = 6, .shaderNum = 0});
    Append(lump(bspLump_t::LUMP_BRUSHES), Brush{.firstSide = 6, .numSides = 6, .shaderNum = 1});

    // the world lists its brush and patch, as the map compiler writes them; a world's clip map reads its tree's
    Model world;
    world.mins = {-512, -512, -64};
    world.maxs = {512, 512, 264};
    world.numBrushes = 1;
    world.numSurfaces = 1;
    Append(lump(bspLump_t::LUMP_MODELS), world);
    Model door;
    door.mins = {100, -16, 0};
    door.maxs = {132, 16, 64};
    door.firstBrush = 1;
    door.numBrushes = 1;
    door.firstSurface = 1; // no surface: past the patch
    for (int i = 1; i < changes.models; i++) {
        Append(lump(bspLump_t::LUMP_MODELS), door);
    }

    for (const std::uint8_t byte : changes.visibility) {
        Append(lump(bspLump_t::LUMP_VISIBILITY), byte);
    }

    // the patch: 3 by 3 control points, row after row, flat
    Surface patch;
    patch.surfaceType = SurfaceType::PATCH;
    patch.patchWidth = 3;
    patch.patchHeight = 3;
    patch.numVerts = 9;
    Append(lump(bspLump_t::LUMP_SURFACES), patch);
    for (int row = 0; row < 3; row++) {
        for (int column = 0; column < 3; column++) {
            DrawVert vertex;
            vertex.xyz = {static_cast<float>(column * 32), static_cast<float>(row * 32), 200};
            Append(lump(bspLump_t::LUMP_DRAWVERTS), vertex);
        }
    }

    Header header;
    std::memcpy(&header.ident, "RBSP", 4);
    header.version = version;
    std::vector<std::byte> file(sizeof(Header));
    for (std::size_t i = 0; i < lumps.size(); i++) {
        header.lumps[i] = {.fileofs = static_cast<std::int32_t>(file.size()), .filelen = static_cast<std::int32_t>(lumps[i].size())};
        file.insert(file.end(), lumps[i].begin(), lumps[i].end());
    }
    std::memcpy(file.data(), &header, sizeof(header));
    return file;
}

// a box brush of the rules' map
struct BoxBrush {
    std::array<float, 3> mins{};
    std::array<float, 3> maxs{};
    std::int32_t shader = 0;
};

std::vector<std::byte> BuildRules(PatchSide slab)
{
    std::array<std::vector<std::byte>, std::to_underlying(bspLump_t::HEADER_LUMPS)> lumps;
    const auto lump = [&](bspLump_t which) -> std::vector<std::byte>& { return lumps[static_cast<std::size_t>(std::to_underlying(which))]; };

    Append(lump(bspLump_t::LUMP_ENTITIES), '\0');
    Append(lump(bspLump_t::LUMP_SHADERS), MakeShader("textures/metal", static_cast<std::uint32_t>(surfaceFlags_t::SURF_METALSTEPS), SOLID));
    Append(lump(bspLump_t::LUMP_SHADERS), MakeShader("textures/nomarks", static_cast<std::uint32_t>(surfaceFlags_t::SURF_NOMARKS),
                                                     static_cast<std::uint32_t>(contentsFlags_t::CONTENTS_PLAYERCLIP)));

    // 0: the floor's west half, 1: its east half, 2: a box on the floor, 3: a slab just past the patch's surface
    const std::array<BoxBrush, 4> brushes{
        {{.mins = {-512, -512, -64}, .maxs = {0, 512, 0}, .shader = 0},
         {.mins = {0, -512, -64}, .maxs = {512, 512, 0}, .shader = 1},
         {.mins = {200, -20, 0}, .maxs = {240, 20, 40}, .shader = 0},
         {.mins = {0, 0, slab == PatchSide::FRONT_UP ? 190.0f : 200.05f}, .maxs = {64, 64, slab == PatchSide::FRONT_UP ? 199.95f : 210.0f}, .shader = 1}}};
    for (std::size_t b = 0; b < brushes.size(); b++) {
        AppendBoxPlanes(lump(bspLump_t::LUMP_PLANES), brushes[b].mins, brushes[b].maxs);
        for (std::int32_t i = 0; i < 6; i++) {
            BrushSide side;
            side.planeNum = static_cast<std::int32_t>(b * 6) + i;
            side.shaderNum = brushes[b].shader;
            Append(lump(bspLump_t::LUMP_BRUSHSIDES), side);
        }
        Append(lump(bspLump_t::LUMP_BRUSHES), Brush{.firstSide = static_cast<std::int32_t>(b * 6), .numSides = 6, .shaderNum = brushes[b].shader});
        Append(lump(bspLump_t::LUMP_LEAFBRUSHES), static_cast<std::int32_t>(b));
    }

    // the node far below: everything in leaf 0, in front of it
    Plane below;
    below.normal = {0, 0, 1};
    below.dist = -1000;
    Append(lump(bspLump_t::LUMP_PLANES), below);
    Node node;
    node.planeNum = static_cast<std::int32_t>(brushes.size() * 6);
    node.children = {-1, -2};
    Append(lump(bspLump_t::LUMP_NODES), node);
    Leaf front;
    front.numLeafBrushes = static_cast<std::int32_t>(brushes.size());
    front.numLeafSurfaces = 1;
    Append(lump(bspLump_t::LUMP_LEAFS), front);
    Leaf back;
    back.cluster = -1;
    Append(lump(bspLump_t::LUMP_LEAFS), back);
    Append(lump(bspLump_t::LUMP_LEAFSURFACES), std::int32_t{0});

    Model world;
    world.mins = {-512, -512, -64};
    world.maxs = {512, 512, 264};
    world.numBrushes = static_cast<std::int32_t>(brushes.size());
    Append(lump(bspLump_t::LUMP_MODELS), world);

    // the test map's patch: 3 by 3 points at z = 200 over x and y from 0 to 64, the metal's shader
    Surface patch;
    patch.surfaceType = SurfaceType::PATCH;
    patch.patchWidth = 3;
    patch.patchHeight = 3;
    patch.numVerts = 9;
    Append(lump(bspLump_t::LUMP_SURFACES), patch);
    for (int row = 0; row < 3; row++) {
        for (int column = 0; column < 3; column++) {
            DrawVert vertex;
            vertex.xyz = {static_cast<float>(column * 32), static_cast<float>(row * 32), 200};
            Append(lump(bspLump_t::LUMP_DRAWVERTS), vertex);
        }
    }

    Header header;
    std::memcpy(&header.ident, "RBSP", 4);
    header.version = BSP_VERSION;
    std::vector<std::byte> file(sizeof(Header));
    for (std::size_t i = 0; i < lumps.size(); i++) {
        header.lumps[i] = {.fileofs = static_cast<std::int32_t>(file.size()), .filelen = static_cast<std::int32_t>(lumps[i].size())};
        file.insert(file.end(), lumps[i].begin(), lumps[i].end());
    }
    std::memcpy(file.data(), &header, sizeof(header));
    return file;
}

} // namespace

std::vector<std::byte> RulesMap(PatchSide slab)
{
    return BuildRules(slab);
}

std::vector<std::byte> TestMap()
{
    return Build({});
}

std::vector<std::byte> TestMapWithVersion(int version)
{
    return Build({.version = version});
}

std::vector<std::byte> TestMapWithShortShaders()
{
    return Build({.shortShaders = true});
}

std::vector<std::byte> TestMapWithValue(bspLump_t which, std::size_t offset, std::int32_t value)
{
    std::vector<std::byte> file = Build({});
    Header header;
    std::memcpy(&header, file.data(), sizeof(header));
    const Lump& lump = header.lumps[static_cast<std::size_t>(std::to_underlying(which))];
    std::memcpy(std::span(file).subspan(static_cast<std::size_t>(lump.fileofs) + offset, sizeof(value)).data(), &value, sizeof(value));
    return file;
}

std::vector<std::byte> TestMapWithNodes(std::span<const NodeChildren> nodes)
{
    return Build({.nodes = {nodes.begin(), nodes.end()}});
}

std::vector<std::byte> TestMapWithModels(int count)
{
    return Build({.models = count});
}

std::vector<std::byte> TestMapWithVisibility(std::span<const std::uint8_t> lump)
{
    return Build({.visibility = {lump.begin(), lump.end()}});
}
