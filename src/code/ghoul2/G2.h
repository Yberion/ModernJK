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
#if !defined(G2_H_INC)
#define G2_H_INC

// defines to setup the
#include <shared/qcommon/q_renderer.h>

#include <shared/ghoul2/engine/G2_calls.h>
#include <shared/ghoul2/engine/G2_file.h>
#include <shared/ghoul2/engine/G2_trace.h>

// rww - RAGDOLL_BEGIN
class CRagDollUpdateParams;
// rww - RAGDOLL_END

struct model_s;

// a model's surfaces, bolts, bones, traces and gore marks, the ragdoll and the inverse kinematics, the three games'
// (G2_surfaces.cpp, G2_bolts.cpp, G2_bones.cpp, G2_misc.cpp)
#include <shared/ghoul2/engine/G2_model.h>

// the ragdoll's tuning, the single player's (G2_bones.cpp): the passes a body spends in a wall before its joints move
// freely, its iterations the same when it falls fast, a bone in a near vertical wall pushing the body off it (the game's
// EffectorCollision)
inline constexpr int G2_RAG_SOLID_PASSES = 16;
inline constexpr bool G2_RAG_FALL_DOUBLES_ITERATIONS = false;
inline constexpr bool G2_RAG_PUSHED_OFF_WALLS = true;

// the humanoid skeleton of the game's animations, Jedi Academy's 53 bones or Jedi Outcast's 72: a mesh of the other
// game's has its bones renamed into it when it loads (G2_load.cpp)
#ifdef JK2_MODE
inline constexpr int G2_GAME_HUMANOID_BONES = 72;
#else
inline constexpr int G2_GAME_HUMANOID_BONES = 53;
#endif

// whether the drawing skins its models with their bones smoothed (r_Ghoul2AnimSmooth): Jedi Outcast's draws them exact
#ifdef JK2_MODE
inline constexpr bool G2_DRAWING_SMOOTHS = false;
#else
inline constexpr bool G2_DRAWING_SMOOTHS = true;
#endif

// the saved games' models (G2_save.cpp), the game's calls
void G2_SaveGhoul2Models(CGhoul2Info_v& ghoul2);
void G2_LoadGhoul2Model(CGhoul2Info_v& ghoul2, char* buffer);
void G2API_SaveGhoul2Models(CGhoul2Info_v& ghoul2);
void G2API_LoadGhoul2Models(CGhoul2Info_v& ghoul2, char* buffer);
void G2API_LoadSaveCodeDestructGhoul2Info(CGhoul2Info_v& ghoul2);

// From G2_skeleton.cpp
void G2_ConstructGhoulSkeleton(CGhoul2Info_v& ghoul2, const int frameNum, bool checkForNewOrigin, const vec3_t scale);
void G2_GetBoltMatrixLow(CGhoul2Info& ghoul2, int boltNum, const vec3_t scale, mdxaBone_t& retMatrix);
bool G2_TimingModel(boneInfo_t& bone, int time, int numFramesInFile, int& currentFrame, int& newFrame, float& lerp);

#endif // G2_H_INC