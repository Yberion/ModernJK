/*
===========================================================================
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

#pragma once

// defines to setup the

#include <cstddef>
#include <vector>

#include "ghoul2_shared.h"

#include <shared/ghoul2/engine/G2_calls.h>
#include <shared/ghoul2/engine/G2_file.h>
#include <shared/ghoul2/engine/G2_trace.h>

// rww - RAGDOLL_BEGIN
class CRagDollUpdateParams;
// rww - RAGDOLL_END

class IHeapAllocator;

// a model's surfaces, bolts, bones, traces and gore marks, the ragdoll and the inverse kinematics, the three games'
// (G2_surfaces.cpp, G2_bolts.cpp, G2_bones.cpp, G2_misc.cpp)
#include <shared/ghoul2/engine/G2_model.h>

// the ragdoll's tuning, the multiplayer's (G2_bones.cpp): the passes a body spends in a wall before its joints move
// freely, its iterations doubled when it falls more than 100 units, no push off a wall (the body drawn where the server's
// is hit)
inline constexpr int G2_RAG_SOLID_PASSES = 32;
inline constexpr bool G2_RAG_FALL_DOUBLES_ITERATIONS = true;
inline constexpr bool G2_RAG_PUSHED_OFF_WALLS = false;

// the humanoid skeleton of the game's animations, Jedi Academy's 53 bones: a mesh of Jedi Outcast's 72 has its bones
// renamed into it when it loads (G2_load.cpp)
inline constexpr int G2_GAME_HUMANOID_BONES = 53;

// whether the drawing skins its models with their bones smoothed (r_Ghoul2AnimSmooth)
inline constexpr bool G2_DRAWING_SMOOTHS = true;

// The models' cache generation: changed whenever a model may be freed, loaded again or its handle change, and at each
// level's load, where the models in use are registered again (tr_model.cpp)
int R_ModelGeneration(void);

// From G2_skeleton.cpp
void G2_ConstructGhoulSkeleton(CGhoul2Info_v& ghoul2, const int frameNum, bool checkForNewOrigin, const vec3_t scale);
