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

// G2_model.h -- a model's surfaces, bolts, bones, traces and gore marks, the ragdoll and the inverse kinematics, the
// same in the three games' renderers (G2_surfaces.cpp, G2_bolts.cpp, G2_bones.cpp, G2_misc.cpp, G2_gore.cpp, each
// renderer compiling them against its own headers and tr_local.h): each tree's Ghoul2 header includes it once its types
// are given (ghoul2_shared.h, q_shared.h's SSkinGoreData and the inverse kinematics' parameters), and gives its tuning of
// the ragdoll (G2_RAG_*); the functions each tree defines for them after
#pragma once

#include <shared/ghoul2/engine/G2_gore.h>

#include <optional>

class IHeapAllocator;
struct model_s;

// a model's surfaces and their overrides (G2_surfaces.cpp)
const surfaceInfo_t* G2_FindOverrideSurface(int surfaceNum, const surfaceInfo_v& surfaceList);
int G2_IsSurfaceLegal(const model_s* mod_m, const char* surfaceName, g2SurfaceFlags_t* flags);
const mdxmSurface_t* G2_FindSurface(CGhoul2Info* ghlInfo, surfaceInfo_v& slist, const char* surfaceName, int* surfIndex = nullptr);
bool G2_SetSurfaceOnOff(CGhoul2Info* ghlInfo, const char* surfaceName, const g2SurfaceFlags_t offFlags);
void G2_SetSurfaceOnOffFromSkin(CGhoul2Info* ghlInfo, qhandle_t renderSkin);
bool G2_SetRootSurface(CGhoul2Info_v& ghoul2, const int modelIndex, const char* surfaceName);
int G2_GetSurfaceIndex(CGhoul2Info* ghlInfo, const char* surfaceName);
std::optional<g2SurfaceFlags_t> G2_IsSurfaceRendered(CGhoul2Info* ghlInfo, const char* surfaceName, surfaceInfo_v& slist);

// a model's bolts (G2_bolts.cpp)
int G2_Add_Bolt(CGhoul2Info* ghlInfo, boltInfo_v& bltlist, surfaceInfo_v& slist, const char* boneName);
bool G2_Remove_Bolt(boltInfo_v& bltlist, int index);
void G2_Init_Bolt_List(boltInfo_v& bltlist);
void G2_RemoveRedundantBolts(boltInfo_v& bltlist, int* activeSurfaces, int* activeBones);

// a model's bone overrides (their animations, their angles), the ragdoll and the inverse kinematics (G2_bones.cpp)
class CRagDollParams;
class CRagDollUpdateParams;
int G2_Find_Bone(CGhoul2Info* ghlInfo, boneInfo_v& blist, const char* boneName);
int G2_Add_Bone(const model_s* mod, boneInfo_v& blist, const char* boneName);
bool G2_Remove_Bone_Index(boneInfo_v& blist, int index);
bool G2_Remove_Bone(CGhoul2Info* ghlInfo, boneInfo_v& blist, const char* boneName);
int G2_Find_Bone_In_List(boneInfo_v& blist, const int boneNum);
void G2_Init_Bone_List(boneInfo_v& blist, int numBones);
int G2_Get_Bone_Index(CGhoul2Info* ghoul2, const char* boneName, bool bAddIfNotFound);
bool G2_Set_Bone_Angles(CGhoul2Info* ghlInfo, boneInfo_v& blist, const char* boneName, const float* angles, const boneFlags_t flags, const orientations_t up,
                        const orientations_t left, const orientations_t forward, const int blendTime, const int currentTime);
bool G2_Set_Bone_Angles_Index(CGhoul2Info* ghlInfo, boneInfo_v& blist, const int index, const float* angles, const boneFlags_t flags, const orientations_t yaw,
                              const orientations_t pitch, const orientations_t roll, const int blendTime, const int currentTime);
bool G2_Set_Bone_Angles_Matrix(CGhoul2Info* ghlInfo, boneInfo_v& blist, const char* boneName, const mdxaBone_t& matrix, const boneFlags_t flags,
                               const int blendTime, const int currentTime);
bool G2_Set_Bone_Angles_Matrix_Index(boneInfo_v& blist, const int index, const mdxaBone_t& matrix, const boneFlags_t flags, const int blendTime,
                                     const int currentTime);
bool G2_Set_Bone_Anim(CGhoul2Info* ghlInfo, boneInfo_v& blist, const char* boneName, const int startFrame, const int endFrame, const boneFlags_t flags,
                      const float animSpeed, const int currentTime, const float setFrame, const int blendTime);
bool G2_Set_Bone_Anim_Index(boneInfo_v& blist, const int index, const int startFrame, const int endFrame, const boneFlags_t flags, const float animSpeed,
                            const int currentTime, const float setFrame, const int blendTime, int numFrames);
bool G2_Get_Bone_Anim(CGhoul2Info* ghlInfo, boneInfo_v& blist, const char* boneName, const int currentTime, float* currentFrame, int* startFrame, int* endFrame,
                      boneFlags_t* flags, float* retAnimSpeed);
bool G2_Get_Bone_Anim_Index(boneInfo_v& blist, const int index, const int currentTime, float* currentFrame, int* startFrame, int* endFrame, boneFlags_t* flags,
                            float* retAnimSpeed, int numFrames);
bool G2_Get_Bone_Anim_Range(CGhoul2Info* ghlInfo, boneInfo_v& blist, const char* boneName, int* startFrame, int* endFrame);
bool G2_Get_Bone_Anim_Range_Index(boneInfo_v& blist, const int boneIndex, int* startFrame, int* endFrame);
bool G2_Pause_Bone_Anim(CGhoul2Info* ghlInfo, boneInfo_v& blist, const char* boneName, const int currentTime);
bool G2_Pause_Bone_Anim_Index(boneInfo_v& blist, const int boneIndex, const int currentTime, int numFrames);
bool G2_IsPaused(CGhoul2Info* ghlInfo, boneInfo_v& blist, const char* boneName);
bool G2_Stop_Bone_Anim(CGhoul2Info* ghlInfo, boneInfo_v& blist, const char* boneName);
bool G2_Stop_Bone_Anim_Index(boneInfo_v& blist, const int index);
bool G2_Stop_Bone_Angles(CGhoul2Info* ghlInfo, boneInfo_v& blist, const char* boneName);
bool G2_Stop_Bone_Angles_Index(boneInfo_v& blist, const int index);
void G2_Animate_Bone_List(CGhoul2Info_v& ghoul2, const int currentTime, const int index, CRagDollUpdateParams* params);
int G2_Find_Bone_Rag(CGhoul2Info* ghlInfo, boneInfo_v& blist, const char* boneName);
void G2_SetRagDoll(CGhoul2Info_v& ghoul2V, CRagDollParams* parms, int currentTime);
void G2_ResetRagDoll(CGhoul2Info_v& ghoul2V);
bool G2_SetBoneIKState(CGhoul2Info_v& ghoul2, int time, const char* boneName, sharedEIKMoveState ikState, sharedSetBoneIKStateParams_t* params);
bool G2_IKMove(CGhoul2Info_v& ghoul2, int time, sharedIKMoveParams_t* params);

// the models' listings, the traces through the models and the gore marks (G2_misc.cpp)
void G2_List_Model_Surfaces(const char* fileName);
void G2_List_Model_Bones(const char* fileName, int frame);
bool G2_GetAnimFileName(const char* fileName, char** filename);
int G2_DecideTraceLod(CGhoul2Info& ghoul2, int useLod);
void G2_TransformModel(CGhoul2Info_v& ghoul2, const int frameNum, vec3_t scale, IHeapAllocator* G2VertSpace, int useLod, bool ApplyGore,
                       SSkinGoreData* gore = nullptr);
void G2_TraceModels(CGhoul2Info_v& ghoul2, vec3_t rayStart, vec3_t rayEnd, CollisionRecord_t* collRecMap, int entNum, EG2_Collision eG2TraceType, int useLod,
                    float fRadius, float ssize, float tsize, float theta, int shader, SSkinGoreData* gore, bool skipIfLODNotMatch);
void TransformPoint(const vec3_t in, vec3_t out, mdxaBone_t* mat);
void TransformAndTranslatePoint(const vec3_t in, vec3_t out, mdxaBone_t* mat);
void Create_Matrix(const float* angle, mdxaBone_t* matrix);
void Inverse_Matrix(mdxaBone_t* src, mdxaBone_t* dest);
void G2_GenerateWorldMatrix(const vec3_t angles, const vec3_t origin);
void* G2_FindSurface(const model_s* mod, int index, int lod);

// the world matrix of the last test and its inverse; a bolt's matrix in the model's space (tr_ghoul2.cpp)
extern mdxaBone_t worldMatrix;
extern mdxaBone_t worldMatrixInv;
void G2_GetBoltMatrixLow(CGhoul2Info& ghoul2, int boltNum, const vec3_t scale, mdxaBone_t& retMatrix);

// each tree's (G2_API.cpp): a model removed from an instance the caller holds, by the tree's G2API_RemoveGhoul2Model; a
// gore mark's time, the multiplayer's renderer's clock or the single player's gore.currentTime; whether a gore mark is
// made on every model of an instance (cg_g2MarksAllModels) or the first only; the ragdoll's traces, the single player's
// server's, the multiplayer client's cgame's, the dedicated server's world
bool G2_RemoveInstanceModel(CGhoul2Info_v& ghoul2, int modelIndex);
int G2_GoreMarkTime(const SSkinGoreData& gore);
bool G2_GoreMarksAllModels();
void Rag_Trace(trace_t* results, const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, const int passEntityNum,
               const contentsFlags_t contentmask, const EG2_Collision eG2TraceType);
