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

// G2_API.h -- the Ghoul2 calls the engines make for their games (G2_API.cpp), the same in the three games' renderers:
// a call naming a model takes the instance and the model's index in it, checked there; a call depending on the time
// takes its caller's. Each tree's Ghoul2 header includes it after G2_model.h.
#pragma once

#include <optional>

class CRagDollParams;
class CRagDollUpdateParams;

// the instances' array, kept over a renderer's restart where the engine allows it
void RestoreGhoul2InfoArray();
void SaveGhoul2InfoArray();

// a model's pointers into the models' cache set up (its mesh and its animation): false for a free index, a model that
// does not load or whose animation is not one
bool G2_SetupModelPointers(CGhoul2Info_v& ghoul2); // true if any model is set up
bool G2_SetupModelPointers(CGhoul2Info* ghlInfo);

// the instances and their models
qhandle_t G2API_PrecacheGhoul2Model(const char* fileName);
int G2API_InitGhoul2Model(CGhoul2Info_v& ghoul2, const char* fileName, int modelIndex, qhandle_t customSkin = NULL_HANDLE, qhandle_t customShader = NULL_HANDLE,
                          int modelFlags = 0, int lodBias = 0);
bool G2API_HasGhoul2ModelOnIndex(CGhoul2Info_v& ghoul2, const int modelIndex);
bool G2API_RemoveGhoul2Model(CGhoul2Info_v& ghoul2, const int modelIndex);
bool G2API_RemoveGhoul2Models(CGhoul2Info_v& ghoul2);
void G2API_CleanGhoul2Models(CGhoul2Info_v& ghoul2);
bool G2API_HaveWeGhoul2Models(CGhoul2Info_v& ghoul2);
bool G2API_IsGhoul2InfovValid(CGhoul2Info_v& ghoul2);
int G2API_InstanceHandle(CGhoul2Info_v& ghoul2);
int G2API_Ghoul2Size(CGhoul2Info_v& ghoul2);
const char* G2API_GetModelName(CGhoul2Info_v& ghoul2, int modelIndex);
void G2API_CopyGhoul2Instance(CGhoul2Info_v& ghoul2From, CGhoul2Info_v& ghoul2To, int modelIndex = -1);
void G2API_CopySpecificG2Model(CGhoul2Info_v& ghoul2From, int modelFrom, CGhoul2Info_v& ghoul2To, int modelTo);
bool G2API_CopyGhoul2Pose(CGhoul2Info_v& g2From, CGhoul2Info_v& g2To);
void G2API_SetGhoul2ModelIndexes(CGhoul2Info_v& ghoul2, qhandle_t* modelList, qhandle_t* skinList);
void G2API_AbsurdSmoothing(CGhoul2Info_v& ghoul2, bool status);
bool G2API_SkinlessModel(CGhoul2Info_v& ghoul2, int modelIndex);

// a model's skin and surfaces
bool G2API_SetSkin(CGhoul2Info_v& ghoul2, int modelIndex, qhandle_t customSkin, qhandle_t renderSkin = 0);
bool G2API_SetSurfaceOnOff(CGhoul2Info_v& ghoul2, int modelIndex, const char* surfaceName, const g2SurfaceFlags_t flags);
bool G2API_SetRootSurface(CGhoul2Info_v& ghoul2, const int modelIndex, const char* surfaceName);
std::optional<g2SurfaceFlags_t> G2API_GetSurfaceRenderStatus(CGhoul2Info_v& ghoul2, int modelIndex, const char* surfaceName);
char* G2API_GetSurfaceName(CGhoul2Info_v& ghoul2, int modelIndex, int surfNumber);
void G2API_ListSurfaces(CGhoul2Info_v& ghoul2, int modelIndex);

// a model's bones and animations
bool G2API_SetBoneAnim(CGhoul2Info_v& ghoul2, const int modelIndex, const char* boneName, const int startFrame, const int endFrame, const boneFlags_t flags,
                       const float animSpeed, const int currentTime, const float setFrame = -1, const int blendTime = -1);
bool G2API_SetBoneAnimIndex(CGhoul2Info_v& ghoul2, const int modelIndex, const int index, const int startFrame, const int endFrame, const boneFlags_t flags,
                            const float animSpeed, const int currentTime, const float setFrame, const int blendTime);
bool G2API_GetBoneAnim(CGhoul2Info_v& ghoul2, const int modelIndex, const char* boneName, const int currentTime, float* currentFrame, int* startFrame,
                       int* endFrame, boneFlags_t* flags, float* animSpeed, qhandle_t* modelList);
bool G2API_GetBoneAnimIndex(CGhoul2Info_v& ghoul2, const int modelIndex, const int iBoneIndex, const int currentTime, float* currentFrame, int* startFrame,
                            int* endFrame, boneFlags_t* flags, float* animSpeed, qhandle_t* modelList);
bool G2API_GetAnimRange(CGhoul2Info_v& ghoul2, const int modelIndex, const char* boneName, int* startFrame, int* endFrame);
bool G2API_GetAnimRangeIndex(CGhoul2Info_v& ghoul2, const int modelIndex, const int boneIndex, int* startFrame, int* endFrame);
bool G2API_PauseBoneAnim(CGhoul2Info_v& ghoul2, const int modelIndex, const char* boneName, const int currentTime);
bool G2API_PauseBoneAnimIndex(CGhoul2Info_v& ghoul2, const int modelIndex, const int boneIndex, const int currentTime);
bool G2API_StopBoneAnim(CGhoul2Info_v& ghoul2, const int modelIndex, const char* boneName);
bool G2API_StopBoneAnimIndex(CGhoul2Info_v& ghoul2, const int modelIndex, const int index);
bool G2API_SetBoneAngles(CGhoul2Info_v& ghoul2, const int modelIndex, const char* boneName, const vec3_t angles, const boneFlags_t flags,
                         const orientations_t up, const orientations_t left, const orientations_t forward, qhandle_t* modelList, int blendTime = 0,
                         int currentTime = 0);
bool G2API_SetBoneAnglesIndex(CGhoul2Info_v& ghoul2, const int modelIndex, const int index, const vec3_t angles, const boneFlags_t flags,
                              const orientations_t yaw, const orientations_t pitch, const orientations_t roll, qhandle_t* modelList, int blendTime,
                              int currentTime);
bool G2API_RemoveBone(CGhoul2Info_v& ghoul2, const int modelIndex, const char* boneName);
int G2API_GetBoneIndex(CGhoul2Info_v& ghoul2, const int modelIndex, const char* boneName, bool bAddIfNotFound);
bool G2API_SetAnimIndex(CGhoul2Info_v& ghoul2, const int modelIndex, const int index);
int G2API_GetAnimIndex(CGhoul2Info_v& ghoul2, const int modelIndex);
char* G2API_GetGLAName(CGhoul2Info_v& ghoul2, const int modelIndex);
const char* G2API_GetAnimFileNameIndex(qhandle_t modelIndex);
const char* G2API_GetAnimFileInternalNameIndex(qhandle_t modelIndex);
void G2API_ListBones(CGhoul2Info_v& ghoul2, int modelIndex, int frame);

// the ragdoll and the inverse kinematics
void G2API_SetRagDoll(CGhoul2Info_v& ghoul2, CRagDollParams* parms, int currentTime);
void G2API_ResetRagDoll(CGhoul2Info_v& ghoul2);
void G2API_AnimateG2Models(CGhoul2Info_v& ghoul2, int currentTime, CRagDollUpdateParams* params);
bool G2API_RagPCJConstraint(CGhoul2Info_v& ghoul2, const char* boneName, vec3_t min, vec3_t max);
bool G2API_RagPCJGradientSpeed(CGhoul2Info_v& ghoul2, const char* boneName, const float speed);
bool G2API_RagEffectorGoal(CGhoul2Info_v& ghoul2, const char* boneName, vec3_t pos);
bool G2API_RagEffectorKick(CGhoul2Info_v& ghoul2, const char* boneName, vec3_t velocity);
bool G2API_RagForceSolve(CGhoul2Info_v& ghoul2, bool force);
bool G2API_SetBoneIKState(CGhoul2Info_v& ghoul2, int time, const char* boneName, sharedEIKMoveState ikState, sharedSetBoneIKStateParams_t* params);
bool G2API_IKMove(CGhoul2Info_v& ghoul2, int time, sharedIKMoveParams_t* params);

// the bolts
int G2API_AddBolt(CGhoul2Info_v& ghoul2, const int modelIndex, const char* boneName);
bool G2API_AttachG2Model(CGhoul2Info_v& ghoul2From, int modelFrom, CGhoul2Info_v& ghoul2To, int toBoltIndex, int toModel);
void G2API_SetBoltInfo(CGhoul2Info_v& ghoul2, int modelIndex, int boltInfo);
bool G2API_AttachEnt(int* boltInfo, CGhoul2Info_v& ghoul2, int modelIndex, int toBoltIndex, int entNum, int toModelNum);
bool G2API_SetNewOrigin(CGhoul2Info_v& ghoul2, const int modelIndex, const int boltIndex);
bool G2API_GetBoltMatrix(CGhoul2Info_v& ghoul2, const int modelIndex, const int boltIndex, mdxaBone_t* matrix, const vec3_t angles, const vec3_t position,
                         const int frameNum, qhandle_t* modelList, const vec3_t scale, g2BoltAxes_t axes);
void G2API_GiveMeVectorFromMatrix(mdxaBone_t& boltMatrix, orientations_t flags, vec3_t& vec);

// the traces and the gore marks
void G2API_CollisionDetect(CollisionRecord_t* collRecMap, CGhoul2Info_v& ghoul2, const vec3_t angles, const vec3_t position, int frameNumber, int entNum,
                           vec3_t rayStart, vec3_t rayEnd, vec3_t scale, EG2_Collision eG2TraceType, float fRadius);
int G2API_GetNumGoreMarks(CGhoul2Info_v& ghoul2, int modelIndex);
void G2API_AddSkinGore(CGhoul2Info_v& ghoul2, SSkinGoreData& gore);
void G2API_ClearSkinGore(CGhoul2Info_v& ghoul2);

// each tree's (its tr_ghoul2.cpp): a model registered for an instance, by the listen server's registration where the
// multiplayer's game asks it; the memory of the instances kept over a renderer's restart, the engine's (PD_Store holds
// it, PD_Load gives it back)
qhandle_t G2_RegisterModel(const char* fileName);
void* G2_PersistentMalloc(size_t size);
void G2_PersistentFree(const void* data);
