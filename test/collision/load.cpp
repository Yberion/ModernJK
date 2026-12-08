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

// load.cpp -- the clip map read from a map's file: the test map's models, bounds and entities; a file of another
// version, a file shorter than its header, a lump whose size is not a multiple of its records refused with why; every
// index of the file out of its array, a BSP tree with a loop, a shared node or too deep, too many models, a visibility
// too short, refused with which element names what; the map read as a sub-BSP, traced through its own hierarchy; a
// slick brush not solid with Jedi Outcast's option and solid without it; the contents of every brush and patch; the
// doors' counts between the areas kept, set and closed.

#include "collision.h"

#include <check.h>

#include <shared/collision/bsp_file.h>
#include <shared/collision/collision.h>
#include <shared/collision/oracle.h>

#include <fmt/base.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {

void TestLoadsTheMap()
{
    const std::vector<std::byte> file = TestMap();
    const collision::Loaded loaded = collision::ClipMap::Load(file, {});
    CHECK(loaded.map.has_value());
    if (!loaded.map) {
        return;
    }
    const collision::ClipMap& map = *loaded.map;
    CHECK_EQUAL(map.NumModels(), 2);
    CHECK_EQUAL(map.NumLeafs(), 2);
    CHECK_EQUAL(map.NumAreas(), 1);

    // a model's bounds are spread by a unit on each side
    const collision::Bounds door = map.ModelBounds(1);
    CHECK(door.mins == (collision::Vec3{99, -17, -1}));
    CHECK(door.maxs == (collision::Vec3{133, 17, 65}));
    CHECK(map.ModelContents(1) == contentsFlags_t::CONTENTS_SOLID);
    CHECK(map.ModelContents(0) == contentsFlags_t::CONTENTS_NONE); // the world's model 0 lists nothing

    CHECK(map.EntityString().starts_with("{\n\"classname\" \"worldspawn\""));
    CHECK_EQUAL(map.LeafCluster(0), 0);
    CHECK_EQUAL(map.LeafCluster(1), -1);
}

void TestRefusesOtherVersions()
{
    const std::vector<std::byte> file = TestMapWithVersion(46);
    const collision::Loaded loaded = collision::ClipMap::Load(file, {});
    CHECK(!loaded.map.has_value());
    CHECK(!loaded.map && loaded.map.error() == "has wrong version number (46 should be 1)");
}

void TestRefusesAShortFile()
{
    const std::vector<std::byte> file(100);
    const collision::Loaded loaded = collision::ClipMap::Load(file, {});
    CHECK(!loaded.map && loaded.map.error() == "too short for a header");
}

void TestRefusesAFunnyLump()
{
    const std::vector<std::byte> file = TestMapWithShortShaders();
    const collision::Loaded loaded = collision::ClipMap::Load(file, {});
    CHECK(!loaded.map && loaded.map.error() == "CMod_LoadShaders: funny lump size");
}

// the visibility lump: its number of clusters, the bytes of a row, then rows bytes
std::vector<std::uint8_t> Visibility(std::int32_t numClusters, std::int32_t clusterBytes, std::size_t rows)
{
    std::vector<std::uint8_t> lump(8 + rows, 255);
    std::memcpy(lump.data(), &numClusters, sizeof(numClusters));
    std::memcpy(std::span(lump).subspan(4).data(), &clusterBytes, sizeof(clusterBytes));
    return lump;
}

// a malformed map refused with which element names what, out of which array, whether it is a world or a sub-BSP
void TestRefusesMalformedMaps()
{
    using namespace collision::detail::bsp;
    const auto leaf = [](std::size_t i, std::size_t field) { return (i * sizeof(Leaf)) + field; };
    const auto model = [](std::size_t i, std::size_t field) { return (i * sizeof(Model)) + field; };
    std::vector<NodeChildren> chain;
    for (std::int32_t k = 1; k <= 1024; k++) {
        chain.push_back({k, -2});
    }
    chain.push_back({-1, -2});
    const std::array<NodeChildren, 3> shared{{{1, 2}, {-1, -2}, {1, -2}}};
    const std::array<NodeChildren, 1> loop{{{0, -2}}};

    struct Case {
        std::vector<std::byte> file;
        std::string_view why;
    };
    const std::array<Case, 30> cases{{
        {TestMapWithValue(bspLump_t::LUMP_LEAFS, leaf(1, offsetof(Leaf, numLeafBrushes)), 2), "leaf 1 lists 2 leaf brushes from 0, out of the map's 1"},
        {TestMapWithValue(bspLump_t::LUMP_LEAFS, leaf(0, offsetof(Leaf, firstLeafSurface)), 1), "leaf 0 lists 1 leaf surfaces from 1, out of the map's 1"},
        {TestMapWithValue(bspLump_t::LUMP_LEAFBRUSHES, 0, 2), "leaf brush 0 names brush 2, out of the map's 2"},
        {TestMapWithValue(bspLump_t::LUMP_LEAFSURFACES, 0, 1), "leaf surface 0 names surface 1, out of the map's 1"},
        {TestMapWithValue(bspLump_t::LUMP_LEAFS, leaf(1, offsetof(Leaf, cluster)), -2), "leaf 1 names cluster -2: -1 is none, the others count from 0"},
        {TestMapWithValue(bspLump_t::LUMP_LEAFS, leaf(1, offsetof(Leaf, cluster)), 2'147'483'647),
         "leaf 1 names cluster 2147483647: a map has fewer clusters than its 2 leaves"},
        {TestMapWithValue(bspLump_t::LUMP_LEAFS, leaf(0, offsetof(Leaf, area)), 256),
         "leaf 0 names area 256: the areas go from -1 (none) to 255, as many as a snapshot carries"},
        {TestMapWithValue(bspLump_t::LUMP_LEAFS, leaf(1, offsetof(Leaf, area)), -2),
         "leaf 1 names area -2: the areas go from -1 (none) to 255, as many as a snapshot carries"},
        {TestMapWithValue(bspLump_t::LUMP_NODES, offsetof(Node, planeNum), 13), "node 0 names plane 13, out of the map's 13"},
        {TestMapWithValue(bspLump_t::LUMP_NODES, offsetof(Node, children) + 4, -3), "node 0 names leaf 2, out of the map's 2"},
        {TestMapWithValue(bspLump_t::LUMP_NODES, offsetof(Node, children), 1), "node 0 names node 1, out of the map's 1"},
        {TestMapWithNodes(loop), "node 0 names node 0, the tree's root, as its child"},
        {TestMapWithNodes(shared), "node 1 is the child of node 0 and of node 2"},
        {TestMapWithNodes(chain), "node 1024 lies 1025 nodes deep in the tree, more than 1024"},
        {TestMapWithValue(bspLump_t::LUMP_MODELS, model(1, offsetof(Model, numBrushes)), 2), "model 1 lists 2 brushes from 1, out of the map's 2"},
        {TestMapWithValue(bspLump_t::LUMP_MODELS, model(1, offsetof(Model, numSurfaces)), 1), "model 1 lists 1 surfaces from 1, out of the map's 1"},
        {TestMapWithValue(bspLump_t::LUMP_MODELS, model(0, offsetof(Model, firstBrush)), 2), "model 0 lists 1 brushes from 2, out of the map's 2"},
        {TestMapWithModels(collision::MAX_SUBMODELS + 1), "513 models, more than the 512 a map may have"},
        {TestMapWithVisibility(Visibility(9, 1, 9)), "the visibility's rows of 1 bytes cannot hold 9 clusters"},
        {TestMapWithVisibility(Visibility(2, 1, 1)), "the visibility's 2 rows of 1 bytes need 2 bytes, its lump has 1"},
        {TestMapWithVisibility(Visibility(0, 0, 0)), "leaf 0 names cluster 0, out of the map's 0"},
        {TestMapWithValue(bspLump_t::LUMP_SURFACES, offsetof(Surface, patchWidth), 65536),
         "surface 0 is a patch of 65536 by 3 points: 1024 points at most, no size negative"},
        {TestMapWithValue(bspLump_t::LUMP_SURFACES, offsetof(Surface, firstVert), 1), "surface 0 lists 9 vertices from 1, out of the map's 9"},
        {TestMapWithValue(bspLump_t::LUMP_SURFACES, offsetof(Surface, shaderNum), 2), "surface 0 names shader 2, out of the map's 2"},
        {TestMapWithValue(bspLump_t::LUMP_BRUSHSIDES, offsetof(BrushSide, planeNum), 13), "brush side 0 names plane 13, out of the map's 13"},
        {TestMapWithValue(bspLump_t::LUMP_BRUSHSIDES, offsetof(BrushSide, shaderNum), 2), "brush side 0 names shader 2, out of the map's 2"},
        {TestMapWithValue(bspLump_t::LUMP_BRUSHES, offsetof(Brush, shaderNum), -1), "brush 0 names shader -1, out of the map's 2"},
        {TestMapWithValue(bspLump_t::LUMP_BRUSHES, sizeof(Brush) + offsetof(Brush, numSides), 7), "brush 1 lists 7 sides from 6, out of the map's 12"},
        {TestMapWithValue(bspLump_t::LUMP_BRUSHES, offsetof(Brush, numSides), 5), "brush 0 has 5 sides: the six axial ones come first"},
        {TestMapWithValue(bspLump_t::LUMP_BRUSHSIDES, offsetof(BrushSide, planeNum), 1),
         "brush 0 side 0 lies on the plane (1 0 0): its first six sides, which its bounds are read from, are the axial ones, -x, +x, -y, +y, -z, +z"},
    }};
    for (const Case& c : cases) {
        for (const collision::MapKind kind : {collision::MapKind::WORLD, collision::MapKind::SUB_BSP}) {
            const collision::Loaded loaded = collision::ClipMap::Load(c.file, {.kind = kind, .hierarchy = {}});
            CHECK(!loaded.map && loaded.map.error() == c.why);
            if (loaded.map) {
                fmt::println("loaded, though it should be refused with: {}", c.why);
            }
            else if (loaded.map.error() != c.why) {
                fmt::println("refused with \"{}\", not \"{}\"", loaded.map.error(), c.why);
            }
        }
    }

    // the visibility within its bounds, a row of one byte for one cluster
    const collision::Loaded vised = collision::ClipMap::Load(TestMapWithVisibility(Visibility(1, 1, 1)), {});
    CHECK(vised.map.has_value());
}

// the test map read as a sub-BSP, a map misc_bsp places in another: its model 0 the floor and the patch it lists,
// traced through its own hierarchy, with the results of the same map read as the world
void TestLoadsASubBsp()
{
    const std::vector<std::byte> file = TestMap();
    const collision::Loaded world = collision::ClipMap::Load(file, {});
    const collision::Loaded sub = collision::ClipMap::Load(file, {.kind = collision::MapKind::SUB_BSP, .hierarchy = {}});
    CHECK(world.map && sub.map);
    if (!world.map || !sub.map) {
        return;
    }
    CHECK(sub.map->ModelContents(0) == contentsFlags_t::CONTENTS_SOLID); // the floor's and the patch's
    CHECK(sub.map->PointContents({0, 0, -10}, 0) == contentsFlags_t::CONTENTS_SOLID);

    const collision::Placement turned{.origin = {1000, 0, 0}, .angles = {0, 90, 0}};
    collision::TurnedModels copies;
    for (const float x : {-300.0f, 16.0f, 32.0f, 116.0f}) {
        for (const collision::Sweep& sweep :
             {collision::Sweep{
                  .start = {x, 16, 300}, .end = {x, 24, -100}, .mins = {-15, -15, -24}, .maxs = {15, 15, 40}, .mask = contentsFlags_t::CONTENTS_SOLID},
              collision::Sweep{.start = {x, 32, 300}, .end = {x, 32, 100}, .mask = contentsFlags_t::CONTENTS_SOLID},
              collision::Sweep{.start = {x, 32, -10}, .end = {x, 32, -10}, .mask = contentsFlags_t::CONTENTS_SOLID}}) {
            traceResult_t a;
            traceResult_t b;
            world.map->Trace(a, 0, sweep);
            sub.map->Trace(b, 0, sweep);
            CHECK(std::memcmp(&a, &b, sizeof(traceResult_t)) == 0);

            // placed and turned, by a quarter or an eighth of a turn (its copy's hierarchy over its turned floor and
            // patch): its hierarchy and every primitive tested give the same bytes
            for (const collision::Placement& placement : {turned, collision::Placement{.origin = turned.origin, .angles = {0, 45, 0}}}) {
                traceResult_t placed;
                traceResult_t every;
                sub.map->TransformedTrace(placed, 0, sweep, placement, copies);
                collision::Oracle::TraceEveryPrimitive(*sub.map, every, sweep, placement, copies);
                CHECK(std::memcmp(&placed, &every, sizeof(traceResult_t)) == 0);
            }
        }
    }
}

void TestSlickBrushesNotSolid()
{
    // the floor's shader made slick, its contents kept
    const std::vector<std::byte> file = TestMapWithValue(bspLump_t::LUMP_SHADERS, offsetof(collision::detail::bsp::Shader, surfaceFlags),
                                                         static_cast<std::int32_t>(std::to_underlying(surfaceFlags_t::SURF_SLICK)));
    const collision::Loaded solid = collision::ClipMap::Load(file, {});
    const collision::Loaded water = collision::ClipMap::Load(file, {.kind = collision::MapKind::WORLD, .hierarchy = {}, .slickBrushesNotSolid = true});
    CHECK(solid.map && water.map);
    if (!solid.map || !water.map) {
        return;
    }
    CHECK(solid.map->PointContents({10, 10, -10}, 0) == contentsFlags_t::CONTENTS_SOLID);
    CHECK(water.map->PointContents({10, 10, -10}, 0) == contentsFlags_t::CONTENTS_NONE);
    const collision::Sweep down{.start = {-10, -10, 10}, .end = {-10, -10, -10}, .mins = {}, .maxs = {}, .mask = contentsFlags_t::CONTENTS_SOLID};
    traceResult_t stopped{};
    traceResult_t through{};
    solid.map->Trace(stopped, 0, down);
    water.map->Trace(through, 0, down);
    CHECK(stopped.fraction < 0.5f); // stopped at the floor, short of it by the epsilon
    CHECK(through.fraction == 1.0f);
}

void TestAllContentsAndPortals()
{
    const std::vector<std::byte> file = TestMap();
    collision::Loaded loaded = collision::ClipMap::Load(file, {});
    CHECK(loaded.map.has_value());
    if (!loaded.map) {
        return;
    }
    collision::ClipMap& map = *loaded.map;
    CHECK(map.AllContents() == contentsFlags_t::CONTENTS_SOLID);

    // one area: one count, the doors open from the area to itself
    CHECK_EQUAL(map.AreaPortals().size(), std::size_t{1});
    CHECK_EQUAL(map.AreaPortals()[0], 0);
    CHECK(map.AdjustAreaPortalState(0, 0, true));
    CHECK_EQUAL(map.AreaPortals()[0], 2); // counted both ways
    const std::array<int, 1> saved{5};
    map.SetAreaPortals(saved);
    CHECK_EQUAL(map.AreaPortals()[0], 5);
    CHECK(map.AreasConnected(0, 0));
    map.CloseAreaPortals();
    CHECK_EQUAL(map.AreaPortals()[0], 0);
}

} // namespace

void RunLoadTests()
{
    TestLoadsTheMap();
    TestRefusesOtherVersions();
    TestRefusesAShortFile();
    TestRefusesAFunnyLump();
    TestRefusesMalformedMaps();
    TestLoadsASubBsp();
    TestSlickBrushesNotSolid();
    TestAllContentsAndPortals();
}
