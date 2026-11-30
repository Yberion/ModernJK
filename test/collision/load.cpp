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
// version, a file shorter than its header, a lump whose size is not a multiple of its records refused with why.

#include "collision.h"

#include <check.h>

#include <shared/collision/collision.h>

#include <string>
#include <string_view>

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

} // namespace

void RunLoadTests()
{
    TestLoadsTheMap();
    TestRefusesOtherVersions();
    TestRefusesAShortFile();
    TestRefusesAFunnyLump();
}
