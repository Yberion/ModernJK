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

// The tests of src/shared/collision, each part in its file; the map they load is built in memory (map.cpp).
#pragma once

#include <shared/qcommon/q_fileformats.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

// a map's file: a floor (the brush from -512 to 512 in x and y, -64 to 0 in z, under the tree's one node, at z = 0),
// a door (model 1, from 100 to 132 in x, -16 to 16 in y, 0 to 64 in z), a flat patch of 3 by 3 points at z = 200 over
// x and y from 0 to 64, one cluster and one area; the floor's shader has SURF_METALSTEPS; model 0 lists the floor and
// the patch
std::vector<std::byte> TestMap();
// the same with its version number changed, or its shaders' lump one byte short
std::vector<std::byte> TestMapWithVersion(int version);
std::vector<std::byte> TestMapWithShortShaders();
// the same with a 32-bit value of the lump which changed, offset bytes into it (a record's field: its size times its
// number, plus offsetof the field in src/shared/collision/bsp_file.h)
std::vector<std::byte> TestMapWithValue(bspLump_t which, std::size_t offset, std::int32_t value);
// the same with these nodes in place of the one, each on the ground's plane: a child is a node, or -1 - a leaf
using NodeChildren = std::array<std::int32_t, 2>;
std::vector<std::byte> TestMapWithNodes(std::span<const NodeChildren> nodes);
// the same with count models, the world and copies of the door
std::vector<std::byte> TestMapWithModels(int count);
// the same with this visibility lump: its number of clusters, the bytes of a row (both 32 bits), the rows
std::vector<std::byte> TestMapWithVisibility(std::span<const std::uint8_t> lump);

// which side of the patch faces the way a point is stopped from
enum class PatchSide {
    FRONT_UP,
    FRONT_DOWN,
};

// the traces' rules' map: the floor in two brushes meeting at x = 0 (brush 0 west, its shader SURF_METALSTEPS and
// solid; brush 1 east, SURF_NOMARKS and player clip), a box on the floor (brush 2, from 200 to 240 in x, -20 to 20 in
// y, 0 to 40 in z, the metal's), the test map's patch (the metal's) and a player clip slab under its surface by 0.05
// units when its front faces up, over it when its front faces down (brush 3, over x and y from 0 to 64)
std::vector<std::byte> RulesMap(PatchSide slab);

void RunLoadTests();
void RunTraceTests();
void RunWorldTests();
void RunDebugTests();
void RunExactTests();
void RunSectorTests();
