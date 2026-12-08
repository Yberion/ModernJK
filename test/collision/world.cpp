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

// world.cpp -- the queries besides the traces on the test map: the contents of a point, of the door turned; the leaf
// of a point and the leaves of a box; the visible set of a map without visibility; the areas and their doors.

#include "collision.h"

#include <check.h>

#include <shared/collision/collision.h>

#include <array>
#include <cstdint>

namespace {

collision::ClipMap Load()
{
    const std::vector<std::byte> file = TestMap();
    collision::Loaded loaded = collision::ClipMap::Load(file, {});
    return std::move(*loaded.map);
}

void TestContents(const collision::ClipMap& map)
{
    CHECK(map.PointContents({0, 0, -10}, 0) == contentsFlags_t::CONTENTS_SOLID);
    CHECK(map.PointContents({0, 0, 10}, 0) == contentsFlags_t::CONTENTS_NONE);
    // on the floor's top, which is the node's plane too: a point on a brush's face is inside, as for a brush model's
    CHECK(map.PointContents({0, 0, 0}, 0) == contentsFlags_t::CONTENTS_SOLID);
    // the door's model lists its brush itself: a point on its face is inside
    CHECK(map.PointContents({100, 0, 32}, 1) == contentsFlags_t::CONTENTS_SOLID);
    CHECK(map.PointContents({110, 0, 32}, 1) == contentsFlags_t::CONTENTS_SOLID);

    // the door turned half round: at -110 in x, no longer at +110
    const collision::Placement turned{.origin = {}, .angles = {0, 180, 0}};
    collision::TurnedModels copies;
    CHECK(map.TransformedPointContents({-110, 0, 32}, 1, turned, copies) == contentsFlags_t::CONTENTS_SOLID);
    CHECK(map.TransformedPointContents({110, 0, 32}, 1, turned, copies) == contentsFlags_t::CONTENTS_NONE);
}

void TestLeaves(const collision::ClipMap& map)
{
    CHECK_EQUAL(map.PointLeaf({0, 0, 10}), 0);
    CHECK_EQUAL(map.PointLeaf({0, 0, -10}), 1);

    std::array<int, 4> list{};
    const collision::BoxLeafsResult both = map.BoxLeafs({.mins = {-8, -8, -8}, .maxs = {8, 8, 8}}, list);
    CHECK_EQUAL(both.count, 2);
    CHECK_EQUAL(both.lastLeaf, 0); // the last one in a cluster

    // a list too short keeps the last leaf in a cluster
    std::array<int, 0> none{};
    const collision::BoxLeafsResult above = map.BoxLeafs({.mins = {-8, -8, 2}, .maxs = {8, 8, 8}}, none);
    CHECK_EQUAL(above.count, 0);
    CHECK_EQUAL(above.lastLeaf, 0);
}

void TestVisibilityAndAreas(collision::ClipMap& map)
{
    // without visibility, every cluster sees every other: one row of 255
    const std::span<const std::uint8_t> row = map.ClusterVisibility(0);
    CHECK(!row.empty() && row[0] == 255);

    CHECK(map.AreasConnected(0, 0));
    std::array<std::uint8_t, 4> bits{};
    CHECK_EQUAL(map.WriteAreaBits(bits, 0), 1);
    CHECK_EQUAL(bits[0], 1);
    bits = {};
    CHECK_EQUAL(map.WriteAllAreaBits(bits), 1);
    CHECK_EQUAL(bits[0], 255);

    // a door opened then closed twice: closed more often than opened
    CHECK(map.AdjustAreaPortalState(0, 0, true));
    CHECK(map.AdjustAreaPortalState(0, 0, false));
    CHECK(!map.AdjustAreaPortalState(0, 0, false));
    CHECK(map.AreaPortals()[0] == 0);
}

} // namespace

// an entity's clusters 20 to 37 against rows of a map of 64 clusters: visible when the row sees one of them
void TestClusterSet()
{
    collision::ClusterSet set;
    const std::array<int, 4> clusters{37, 20, 29, 20};
    set.Assign(clusters);
    std::array<std::uint8_t, 8> row{};
    CHECK(!set.Meets(row));
    row[29 / 8] = 1U << (29 % 8);
    CHECK(set.Meets(row));
    row = {};
    row[28 / 8] = 1U << (28 % 8); // the byte of 29, another cluster
    row[38 / 8] = 1U << (38 % 8); // the byte of 37, another cluster
    CHECK(!set.Meets(row));
    row[37 / 8] |= 1U << (37 % 8);
    CHECK(set.Meets(row));
    // a row too short for the set's bytes: what it lacks is not visible
    CHECK(!set.Meets(std::span(row).first(4)));

    // assigned again: the old clusters gone
    set.Assign(std::array<int, 1>{3});
    CHECK(!set.Meets(row));
    row[0] = 1U << 3;
    CHECK(set.Meets(row));
    set.Assign({});
    CHECK(!set.Meets(row));
}

void RunWorldTests()
{
    collision::ClipMap map = Load();
    TestContents(map);
    TestLeaves(map);
    TestVisibilityAndAreas(map);
    TestClusterSet();
}
