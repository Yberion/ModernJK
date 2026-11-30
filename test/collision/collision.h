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

#include <cstddef>
#include <vector>

// a map's file: a floor (the brush from -512 to 512 in x and y, -64 to 0 in z, under the tree's one node, at z = 0),
// a door (model 1, from 100 to 132 in x, -16 to 16 in y, 0 to 64 in z), a flat patch of 3 by 3 points at z = 200 over
// x and y from 0 to 64, one cluster and one area; the floor's shader has SURF_METALSTEPS
std::vector<std::byte> TestMap();
// the same with its version number changed, or its shaders' lump one byte short
std::vector<std::byte> TestMapWithVersion(int version);
std::vector<std::byte> TestMapWithShortShaders();

void RunLoadTests();
void RunTraceTests();
void RunWorldTests();
void RunDebugTests();
