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

// G2_trace.h -- the single player's Ghoul2 types, then the engine's side of Ghoul2's test of the traces the three games
// share
#pragma once

#include <ghoul2/G2_skeleton.h>
#include <shared/qcommon/q_heap_allocator.h>

#include <shared/ghoul2/engine/G2_trace.h>

// the model's place in the world of the last test (G2_GenerateWorldMatrix, G2_skeleton.cpp)
extern mdxaBone_t worldMatrix;
