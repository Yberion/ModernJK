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
#include <optional>
#include <vector>

#include "ghoul2_shared.h"

#include <shared/qcommon/q_libm.h>

#include <shared/ghoul2/tree.h>
#include <shared/ghoul2/vertex.h>

// rww - RAGDOLL_BEGIN
class CRagDollUpdateParams;
// rww - RAGDOLL_END

class IHeapAllocator;

class IGhoul2InfoArray {
public:
    virtual ~IGhoul2InfoArray() {}

    virtual int New() = 0;
    virtual void Delete(int handle) = 0;
    virtual bool IsValid(int handle) const = 0;
    virtual std::vector<CGhoul2Info>& Get(int handle) = 0;
    virtual const std::vector<CGhoul2Info>& Get(int handle) const = 0;
};

IGhoul2InfoArray& TheGhoul2InfoArray();
class CGhoul2Info_v {
    IGhoul2InfoArray& InfoArray() const { return TheGhoul2InfoArray(); }

    void Alloc()
    {
        assert(!mItem); // already alloced
        mItem = InfoArray().New();
        assert(!Array().size());
    }
    void Free()
    {
        if (mItem) {
            assert(InfoArray().IsValid(mItem));
            InfoArray().Delete(mItem);
            mItem = 0;
        }
    }
    std::vector<CGhoul2Info>& Array()
    {
        assert(InfoArray().IsValid(mItem));
        return InfoArray().Get(mItem);
    }
    const std::vector<CGhoul2Info>& Array() const
    {
        assert(InfoArray().IsValid(mItem));
        return InfoArray().Get(mItem);
    }

public:
    int mItem; // dont' be bad and muck with this
    CGhoul2Info_v() { mItem = 0; }
    CGhoul2Info_v(const int item)
    { // be VERY carefull with what you pass in here
        mItem = item;
    }
    ~CGhoul2Info_v()
    {
        Free(); // this had better be taken care of via the clean ghoul2 models call
    }
    void operator=(const CGhoul2Info_v& other) { mItem = other.mItem; }
    void operator=(const int otherItem) // assigning one from the VM side item number
    {
        mItem = otherItem;
    }
    void DeepCopy(const CGhoul2Info_v& other)
    {
        Free();
        if (other.mItem) {
            Alloc();
            Array() = other.Array();
            int i;
            for (i = 0; i < size(); i++) {
                Array()[i].mBoneCache = nullptr;
                Array()[i].mTransformedVertsArray = nullptr;
                Array()[i].mSkelFrameNum = 0;
                Array()[i].mMeshFrameNum = 0;
            }
        }
    }
    // whether idx names one of the instance's models: a game's call may give any int
    [[nodiscard]] bool InRange(int idx) const { return idx >= 0 && idx < size(); }
    CGhoul2Info& operator[](int idx)
    {
        assert(mItem);
        assert(idx >= 0 && idx < size());

        return Array()[idx];
    }
    const CGhoul2Info& operator[](int idx) const
    {
        assert(mItem);
        assert(idx >= 0 && idx < size());

        return Array()[idx];
    }
    void resize(int num)
    {
        assert(num >= 0);
        if (num) {
            if (!mItem) {
                Alloc();
            }
        }
        if (mItem || num) {
            Array().resize(num);
        }
    }
    void clear() { Free(); }
    void push_back(const CGhoul2Info& model)
    {
        if (!mItem) {
            Alloc();
        }
        Array().push_back(model);
    }
    int size() const
    {
        if (!IsValid()) {
            return 0;
        }
        return Array().size();
    }
    bool IsValid() const { return InfoArray().IsValid(mItem); }
    void kill()
    {
        // this scary method zeros the infovector handle without actually freeing it
        // it is used for some places where a copy is made, but we don't want to go through the trouble
        // of making a deep copy
        mItem = 0;
    }
};

void Create_Matrix(const float* angle, mdxaBone_t* matrix);

extern mdxaBone_t worldMatrix;
extern mdxaBone_t worldMatrixInv;

// internal surface calls  G2_surfaces.cpp
bool G2_SetSurfaceOnOff(CGhoul2Info* ghlInfo, surfaceInfo_v& slist, const char* surfaceName, const g2SurfaceFlags_t offFlags);
g2SurfaceFlags_t G2_IsSurfaceOff(CGhoul2Info* ghlInfo, surfaceInfo_v& slist, const char* surfaceName);
bool G2_SetRootSurface(CGhoul2Info_v& ghoul2, const int modelIndex, const char* surfaceName);
int G2_AddSurface(CGhoul2Info* ghoul2, int surfaceNumber, int polyNumber, float BarycentricI, float BarycentricJ, int lod);
bool G2_RemoveSurface(surfaceInfo_v& slist, const int index);
surfaceInfo_t* G2_FindOverrideSurface(int surfaceNum, surfaceInfo_v& surfaceList);
int G2_IsSurfaceLegal(void* mod, const char* surfaceName, g2SurfaceFlags_t* flags);
int G2_GetParentSurface(CGhoul2Info* ghlInfo, const int index);
int G2_GetSurfaceIndex(CGhoul2Info* ghlInfo, const char* surfaceName);
std::optional<g2SurfaceFlags_t> G2_IsSurfaceRendered(CGhoul2Info* ghlInfo, const char* surfaceName, surfaceInfo_v& slist);

// internal bone calls - G2_Bones.cpp
bool G2_Set_Bone_Angles(CGhoul2Info* ghlInfo, boneInfo_v& blist, const char* boneName, const float* angles, const boneFlags_t flags, const Eorientations up,
                        const Eorientations left, const Eorientations forward, qhandle_t* modelList, const int modelIndex, const int blendTime,
                        const int currentTime);
bool G2_Remove_Bone(CGhoul2Info* ghlInfo, boneInfo_v& blist, const char* boneName);
bool G2_Set_Bone_Anim(CGhoul2Info* ghlInfo, boneInfo_v& blist, const char* boneName, const int startFrame, const int endFrame, const boneFlags_t flags,
                      const float animSpeed, const int currentTime, const float setFrame, const int blendTime);
bool G2_Get_Bone_Anim(CGhoul2Info* ghlInfo, boneInfo_v& blist, const char* boneName, const int currentTime, float* currentFrame, int* startFrame, int* endFrame,
                      boneFlags_t* flags, float* retAnimSpeed, qhandle_t* modelList, int modelIndex);
bool G2_Get_Bone_Anim_Range(CGhoul2Info* ghlInfo, boneInfo_v& blist, const char* boneName, int* startFrame, int* endFrame);
bool G2_Pause_Bone_Anim(CGhoul2Info* ghlInfo, boneInfo_v& blist, const char* boneName, const int currentTime);
bool G2_IsPaused(const char* fileName, boneInfo_v& blist, const char* boneName);
bool G2_Stop_Bone_Anim(const char* fileName, boneInfo_v& blist, const char* boneName);
bool G2_Stop_Bone_Angles(const char* fileName, boneInfo_v& blist, const char* boneName);
// rww - RAGDOLL_BEGIN
void G2_Animate_Bone_List(CGhoul2Info_v& ghoul2, const int currentTime, const int index, CRagDollUpdateParams* params);
// rww - RAGDOLL_END
void G2_Init_Bone_List(boneInfo_v& blist, int numBones);
int G2_Find_Bone_In_List(boneInfo_v& blist, const int boneNum);
void G2_RemoveRedundantBoneOverrides(boneInfo_v& blist, int* activeBones);
bool G2_Set_Bone_Angles_Matrix(const char* fileName, boneInfo_v& blist, const char* boneName, const mdxaBone_t& matrix, const boneFlags_t flags,
                               qhandle_t* modelList, const int modelIndex, const int blendTime, const int currentTime);
int G2_Get_Bone_Index(CGhoul2Info* ghoul2, const char* boneName);
bool G2_Set_Bone_Angles_Index(boneInfo_v& blist, const int index, const float* angles, const boneFlags_t flags, const Eorientations yaw,
                              const Eorientations pitch, const Eorientations roll, qhandle_t* modelList, const int modelIndex, const int blendTime,
                              const int currentTime);
bool G2_Set_Bone_Angles_Matrix_Index(boneInfo_v& blist, const int index, const mdxaBone_t& matrix, const boneFlags_t flags, qhandle_t* modelList,
                                     const int modelIndex, const int blendTime, const int currentTime);
bool G2_Stop_Bone_Anim_Index(boneInfo_v& blist, const int index);
bool G2_Stop_Bone_Angles_Index(boneInfo_v& blist, const int index);
bool G2_Set_Bone_Anim_Index(boneInfo_v& blist, const int index, const int startFrame, const int endFrame, const boneFlags_t flags, const float animSpeed,
                            const int currentTime, const float setFrame, const int blendTime, const int numFrames);
bool G2_Get_Bone_Anim_Index(boneInfo_v& blist, const int index, const int currentTime, float* currentFrame, int* startFrame, int* endFrame, boneFlags_t* flags,
                            float* retAnimSpeed, qhandle_t* modelList, int modelIndex);

// misc functions G2_misc.cpp
void G2_List_Model_Surfaces(const char* fileName);
void G2_List_Model_Bones(const char* fileName, int frame);
bool G2_GetAnimFileName(const char* fileName, char** filename);
#ifdef _G2_GORE
void G2_TraceModels(CGhoul2Info_v& ghoul2, vec3_t rayStart, vec3_t rayEnd, CollisionRecord_t* collRecMap, int entNum, EG2_Collision traceFlags, int useLod,
                    float fRadius, float ssize, float tsize, float theta, int shader, SSkinGoreData* gore, bool skipIfLODNotMatch);
#else
void G2_TraceModels(CGhoul2Info_v& ghoul2, vec3_t rayStart, vec3_t rayEnd, CollisionRecord_t* collRecMap, int entNum, EG2_Collision traceFlags, int useLod,
                    float fRadius);
#endif
void TransformAndTranslatePoint(const vec3_t in, vec3_t out, mdxaBone_t* mat);
#ifdef _G2_GORE
void G2_TransformModel(CGhoul2Info_v& ghoul2, const int frameNum, vec3_t scale, IHeapAllocator* G2VertSpace, int useLod, bool ApplyGore);
#else
void G2_TransformModel(CGhoul2Info_v& ghoul2, const int frameNum, vec3_t scale, IHeapAllocator* G2VertSpace, int useLod);
#endif
void G2_GenerateWorldMatrix(const vec3_t angles, const vec3_t origin);
void TransformPoint(const vec3_t in, vec3_t out, mdxaBone_t* mat);
void Inverse_Matrix(mdxaBone_t* src, mdxaBone_t* dest);
void* G2_FindSurface(void* mod, int index, int lod);
int G2_DecideTraceLod(CGhoul2Info& ghoul2, int useLod);
// the level of detail Ghoul2's tests of the traces skin and test: the mesh drawn at a fight's distance
inline constexpr int G2_TRACE_LOD = 0;
// the models skinned for a Ghoul2 test, kept per entity for the pose they were skinned in (G2_skin_cache.cpp)
void G2_TransformModelForTrace(CGhoul2Info_v& ghoul2, const int frameNum, vec3_t scale, IHeapAllocator* G2VertSpace);
void G2_ForgetSkinnedModels(int handle);
// the models an instance holds at most, its first and those copied onto it (G2API_CopySpecificG2Model)
inline constexpr int G2_MAX_INSTANCE_MODELS = 5;
// the model and the bolt the model modelIndex of an instance of modelCount models is bolted to by its link (its
// mModelBoltLink), or none: the model not bolted (-1), or bolted by a link naming no other model of the instance, which a
// game's call (G2API_SetBoltInfo) may give; the bolt is checked against that model's bolts where it is read
// (G2_GetBoltMatrixLow). From the values, so that the skeleton's construction reads the instance no more than it did
struct G2BoltLink {
    int model = -1;
    int bolt = -1;
};
inline std::optional<G2BoltLink> G2_BoltLinkOf(int link, int modelIndex, int modelCount)
{
    if (link == -1) {
        return std::nullopt;
    }
    const int model = (link >> MODEL_SHIFT) & MODEL_AND;
    if (model == modelIndex || model >= modelCount) {
        return std::nullopt;
    }
    return G2BoltLink{.model = model, .bolt = (link >> BOLT_SHIFT) & BOLT_AND};
}
// an animation's frames as an override holds them, any int a call gives (the game's, the ragdoll's, the inverse
// kinematics'): a start out of [0, 100000) is 0, an end out of [1, 100000) is 1, as G2API_SetBoneAnim always took them
inline void G2_BoundAnimFrames(int& startFrame, int& endFrame)
{
    if (endFrame <= 0 || endFrame >= 100000) {
        endFrame = 1;
    }
    if (startFrame < 0 || startFrame >= 100000) {
        startFrame = 0;
    }
}
// a double's whole part toward zero, as its conversion to an int gives it, or fallback beyond an int's range or for a
// NaN, whose conversion C++ leaves undefined (a game's call with a speed of 0 or a frame far beyond its animation)
inline int G2_IntOr(double value, int fallback)
{
    return Q_isnan(value) != 0 || value <= -2147483649.0 || value >= 2147483648.0 ? fallback : static_cast<int>(value);
}
// a model's file read from the disk (G2_file.cpp): a Ghoul2 mesh or animation checked whole, a file named .gla an
// animation; a refused one printed with why
[[nodiscard]] bool G2_CheckFile(const char* name, const void* buffer, long length);
// the triangles' trees of a model's surfaces at G2_TRACE_LOD, by the file's data (G2_triangle_trees.cpp): built when
// the file is read, found for a test, forgotten when the models' cache frees the file
void G2_BuildTriangleTrees(const mdxmHeader_t* mdxm);
const std::vector<ghoul2::TriangleTree>* G2_TriangleTrees(const mdxmHeader_t* mdxm);
void G2_ForgetTriangleTrees(const void* data);
// a surface skinned for the traces: its vertices (FLOATS_PER_VERTEX floats each), then, for a surface with a tree, from
// this many bytes on, its box in that pose (ghoul2::SurfaceBounds, G2_SURFACE_BOUNDS_BYTES) and the tree's boxes
// (ghoul2::TreeBoxes, one per node), refitted at the first test that reaches the surface's box
inline std::size_t G2_SkinnedVerticesBytes(int numVerts)
{
    return ((static_cast<std::size_t>(numVerts) * ghoul2::FLOATS_PER_VERTEX * sizeof(float)) + 15) & ~std::size_t{15};
}
inline constexpr std::size_t G2_SURFACE_BOUNDS_BYTES = (sizeof(ghoul2::SurfaceBounds) + 15) & ~std::size_t{15};
bool G2_SaveGhoul2Models(CGhoul2Info_v& ghoul2, char** buffer, int* size);
void G2_LoadGhoul2Model(CGhoul2Info_v& ghoul2, char* buffer);

// internal bolt calls. G2_bolts.cpp
int G2_Add_Bolt(CGhoul2Info* ghlInfo, boltInfo_v& bltlist, surfaceInfo_v& slist, const char* boneName);
bool G2_Remove_Bolt(boltInfo_v& bltlist, int index);
void G2_Init_Bolt_List(boltInfo_v& bltlist);
int G2_Find_Bolt_Bone_Num(boltInfo_v& bltlist, const int boneNum);
int G2_Find_Bolt_Surface_Num(boltInfo_v& bltlist, const int surfaceNum, const g2SurfaceFlags_t flags);
int G2_Add_Bolt_Surf_Num(CGhoul2Info* ghlInfo, boltInfo_v& bltlist, surfaceInfo_v& slist, const int surfNum);
void G2_RemoveRedundantBolts(boltInfo_v& bltlist, surfaceInfo_v& slist, int* activeSurfaces, int* activeBones);

// API calls - G2_API.cpp
void RestoreGhoul2InfoArray();
void SaveGhoul2InfoArray();

void G2API_SetTime(int currentTime, int clock);
// The models' cache generation: changed whenever a model may be freed, loaded again or its handle change, and at each
// level's load, where the models in use are registered again (tr_model.cpp)
int R_ModelGeneration(void);
int G2API_GetTime(int argTime);

qhandle_t G2API_PrecacheGhoul2Model(const char* fileName);

bool G2API_IsGhoul2InfovValid(CGhoul2Info_v& ghoul2);
int G2API_InitGhoul2Model(CGhoul2Info_v** ghoul2Ptr, const char* fileName, int modelIndex, qhandle_t customSkin = NULL_HANDLE,
                          qhandle_t customShader = NULL_HANDLE, int modelFlags = 0, int lodBias = 0);
bool G2API_SetLodBias(CGhoul2Info* ghlInfo, int lodBias);
bool G2API_SetSkin(CGhoul2Info_v& ghoul2, int modelIndex, qhandle_t customSkin, qhandle_t renderSkin);
bool G2API_SetShader(CGhoul2Info* ghlInfo, qhandle_t customShader);
bool G2API_HasGhoul2ModelOnIndex(CGhoul2Info_v** ghlRemove, const int modelIndex);
bool G2API_RemoveGhoul2Model(CGhoul2Info_v** ghlRemove, const int modelIndex);
bool G2API_RemoveGhoul2Models(CGhoul2Info_v** ghlRemove);
bool G2API_SetSurfaceOnOff(CGhoul2Info_v& ghoul2, const char* surfaceName, const g2SurfaceFlags_t flags);
std::optional<g2SurfaceFlags_t> G2API_GetSurfaceOnOff(CGhoul2Info* ghlInfo, const char* surfaceName);
bool G2API_SetRootSurface(CGhoul2Info_v& ghoul2, const int modelIndex, const char* surfaceName);
bool G2API_RemoveSurface(CGhoul2Info* ghlInfo, const int index);
int G2API_AddSurface(CGhoul2Info* ghlInfo, int surfaceNumber, int polyNumber, float BarycentricI, float BarycentricJ, int lod);
bool G2API_SetBoneAnim(CGhoul2Info_v& ghoul2, const int modelIndex, const char* boneName, const int startFrame, const int endFrame, const boneFlags_t flags,
                       const float animSpeed, const int currentTime, const float setFrame = -1, const int blendTime = -1);
bool G2API_GetBoneAnim(CGhoul2Info_v& ghoul2, int modelIndex, const char* boneName, const int currentTime, float* currentFrame, int* startFrame, int* endFrame,
                       boneFlags_t* flags, float* animSpeed, qhandle_t* modelList);
bool G2API_GetAnimRange(CGhoul2Info* ghlInfo, const char* boneName, int* startFrame, int* endFrame);
bool G2API_PauseBoneAnim(CGhoul2Info* ghlInfo, const char* boneName, const int currentTime);
bool G2API_IsPaused(CGhoul2Info* ghlInfo, const char* boneName);
bool G2API_StopBoneAnim(CGhoul2Info* ghlInfo, const char* boneName);

bool G2API_SetBoneAngles(CGhoul2Info_v& ghoul2, const int modelIndex, const char* boneName, const vec3_t angles, const boneFlags_t flags,
                         const Eorientations up, const Eorientations left, const Eorientations forward, qhandle_t* modelList, int blendTime, int currentTime);

bool G2API_StopBoneAngles(CGhoul2Info* ghlInfo, const char* boneName);
bool G2API_RemoveBone(CGhoul2Info_v& ghoul2, int modelIndex, const char* boneName);
void G2API_AnimateG2Models(CGhoul2Info_v& ghoul2, float speedVar);
bool G2API_RemoveBolt(CGhoul2Info* ghlInfo, const int index);
int G2API_AddBolt(CGhoul2Info_v& ghoul2, const int modelIndex, const char* boneName);
int G2API_AddBoltSurfNum(CGhoul2Info* ghlInfo, const int surfIndex);
void G2API_SetBoltInfo(CGhoul2Info_v& ghoul2, int modelIndex, int boltInfo);
bool G2API_AttachG2Model(CGhoul2Info_v& ghoul2From, int modelFrom, CGhoul2Info_v& ghoul2To, int toBoltIndex, int toModel);
bool G2API_DetachG2Model(CGhoul2Info* ghlInfo);
bool G2API_AttachEnt(int* boltInfo, CGhoul2Info_v& ghoul2, int modelIndex, int toBoltIndex, int entNum, int toModelNum);
void G2API_DetachEnt(int* boltInfo);

bool G2API_GetBoltMatrix(CGhoul2Info_v& ghoul2, const int modelIndex, const int boltIndex, mdxaBone_t* matrix, const vec3_t angles, const vec3_t position,
                         const int frameNum, qhandle_t* modelList, vec3_t scale);

void G2API_ListSurfaces(CGhoul2Info* ghlInfo);
void G2API_ListBones(CGhoul2Info* ghlInfo, int frame);
bool G2API_HaveWeGhoul2Models(CGhoul2Info_v& ghoul2);
void G2API_SetGhoul2ModelIndexes(CGhoul2Info_v& ghoul2, qhandle_t* modelList, qhandle_t* skinList);
bool G2API_SetGhoul2ModelFlags(CGhoul2Info* ghlInfo, const ghoul2Flags_t flags);
ghoul2Flags_t G2API_GetGhoul2ModelFlags(CGhoul2Info* ghlInfo);

bool G2API_GetAnimFileName(CGhoul2Info* ghlInfo, char** filename);
void G2API_CollisionDetect(CollisionRecord_t* collRecMap, CGhoul2Info_v& ghoul2, const vec3_t angles, const vec3_t position, int frameNumber, int entNum,
                           vec3_t rayStart, vec3_t rayEnd, vec3_t scale, IHeapAllocator* G2VertSpace, int traceFlags, float fRadius);

void G2API_GiveMeVectorFromMatrix(mdxaBone_t* boltMatrix, Eorientations flags, vec3_t vec);
int G2API_CopyGhoul2Instance(CGhoul2Info_v& g2From, CGhoul2Info_v& g2To, int modelIndex);
void G2API_CleanGhoul2Models(CGhoul2Info_v** ghoul2Ptr);
int G2API_GetParentSurface(CGhoul2Info* ghlInfo, const int index);
int G2API_GetSurfaceIndex(CGhoul2Info* ghlInfo, const char* surfaceName);
char* G2API_GetSurfaceName(CGhoul2Info_v& ghoul2, int modelIndex, int surfNumber);
char* G2API_GetGLAName(CGhoul2Info_v& ghoul2, int modelIndex);
bool G2API_SetBoneAnglesMatrix(CGhoul2Info* ghlInfo, const char* boneName, const mdxaBone_t& matrix, const boneFlags_t flags, qhandle_t* modelList,
                               int blendTime = 0, int currentTime = 0);
bool G2API_SetNewOrigin(CGhoul2Info_v& ghoul2, const int boltIndex);
int G2API_GetBoneIndex(CGhoul2Info* ghlInfo, const char* boneName);
bool G2API_StopBoneAnglesIndex(CGhoul2Info* ghlInfo, const int index);
bool G2API_StopBoneAnimIndex(CGhoul2Info* ghlInfo, const int index);
bool G2API_SetBoneAnglesIndex(CGhoul2Info* ghlInfo, const int index, const vec3_t angles, const boneFlags_t flags, const Eorientations yaw,
                              const Eorientations pitch, const Eorientations roll, qhandle_t* modelList, int blendTime, int currentTime);
bool G2API_SetBoneAnglesMatrixIndex(CGhoul2Info* ghlInfo, const int index, const mdxaBone_t& matrix, const boneFlags_t flags, qhandle_t* modelList,
                                    int blendTime, int currentTime);
bool G2API_DoesBoneExist(CGhoul2Info_v& ghoul2, int modelIndex, const char* boneName);
bool G2API_SetBoneAnimIndex(CGhoul2Info* ghlInfo, const int index, const int startFrame, const int endFrame, const boneFlags_t flags, const float animSpeed,
                            const int currentTime, const float setFrame, const int blendTime);
bool G2API_SaveGhoul2Models(CGhoul2Info_v& ghoul2, char** buffer, int* size);
void G2API_LoadGhoul2Models(CGhoul2Info_v& ghoul2, char* buffer);
void G2API_LoadSaveCodeDestructGhoul2Info(CGhoul2Info_v& ghoul2);
void G2API_FreeSaveBuffer(char* buffer);
char* G2API_GetAnimFileNameIndex(qhandle_t modelIndex);
std::optional<g2SurfaceFlags_t> G2API_GetSurfaceRenderStatus(CGhoul2Info_v& ghoul2, int modelIndex, const char* surfaceName);
void G2API_CopySpecificG2Model(CGhoul2Info_v& ghoul2From, int modelFrom, CGhoul2Info_v& ghoul2To, int modelTo);
void G2API_DuplicateGhoul2Instance(CGhoul2Info_v& g2From, CGhoul2Info_v** g2To);
void G2API_SetBoltInfo(CGhoul2Info_v& ghoul2, int modelIndex, int boltInfo);

class CRagDollUpdateParams;
class CRagDollParams;

void G2API_AbsurdSmoothing(CGhoul2Info_v& ghoul2, bool status);

void G2API_SetRagDoll(CGhoul2Info_v& ghoul2, CRagDollParams* parms);
void G2API_ResetRagDoll(CGhoul2Info_v& ghoul2);
void G2API_AnimateG2ModelsRag(CGhoul2Info_v& ghoul2, int AcurrentTime, CRagDollUpdateParams* params);

bool G2API_RagPCJConstraint(CGhoul2Info_v& ghoul2, const char* boneName, vec3_t min, vec3_t max);
bool G2API_RagPCJGradientSpeed(CGhoul2Info_v& ghoul2, const char* boneName, const float speed);
bool G2API_RagEffectorGoal(CGhoul2Info_v& ghoul2, const char* boneName, vec3_t pos);
bool G2API_GetRagBonePos(CGhoul2Info_v& ghoul2, const char* boneName, vec3_t pos, vec3_t entAngles, vec3_t entPos, vec3_t entScale);
bool G2API_RagEffectorKick(CGhoul2Info_v& ghoul2, const char* boneName, vec3_t velocity);
bool G2API_RagForceSolve(CGhoul2Info_v& ghoul2, bool force);

bool G2API_SetBoneIKState(CGhoul2Info_v& ghoul2, int time, const char* boneName, sharedEIKMoveState ikState, sharedSetBoneIKStateParams_t* params);
bool G2API_IKMove(CGhoul2Info_v& ghoul2, int time, sharedIKMoveParams_t* params);

extern bool gG2_GBMNoReconstruct;
extern bool gG2_GBMUseSPMethod;
// From tr_ghoul2.cpp
void G2_ConstructGhoulSkeleton(CGhoul2Info_v& ghoul2, const int frameNum, bool checkForNewOrigin, const vec3_t scale);
// whether the model's skeleton is smoothed over the frames (its bones then depend on the frames before)
bool G2_BoneCacheSmoothing(const CGhoul2Info& ghoul2);

bool G2API_SkinlessModel(CGhoul2Info_v& ghoul2, int modelIndex);

#ifdef _G2_GORE
int G2API_GetNumGoreMarks(CGhoul2Info_v& ghoul2, int modelIndex);
void G2API_AddSkinGore(CGhoul2Info_v& ghoul2, SSkinGoreData& gore);
void G2API_ClearSkinGore(CGhoul2Info_v& ghoul2);
#endif // _SOF2

int G2API_Ghoul2Size(CGhoul2Info_v& ghoul2);
void RemoveBoneCache(CBoneCache* boneCache);

const char* G2API_GetModelName(CGhoul2Info_v& ghoul2, int modelIndex);
