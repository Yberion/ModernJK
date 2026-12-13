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

#include <client/client.h> //FIXME!! EVIL - just include the definitions needed
#include "tr_local.h"
#include <qcommon/qcommon.h>
#include <ghoul2/G2.h>
#include <shared/ghoul2/skeleton.h>

#include <bit>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <ghoul2/g2_local.h>
#include <ghoul2/G2_skeleton.h>
#ifdef _G2_GORE
#include <ghoul2/G2_gore.h>
#endif

#define LL(x) x = LittleLong(x)

// rww - RAGDOLL_BEGIN
#ifdef __linux__
#include <math.h>
#else
#include <float.h>
#endif

// rww - RAGDOLL_END

bool HackadelicOnClient = false; // means this is a render traversal

bool G2_SetupModelPointers(CGhoul2Info* ghlInfo);
bool G2_SetupModelPointers(CGhoul2Info_v& ghoul2);

extern cvar_t* r_Ghoul2AnimSmooth;

const static mdxaBone_t identityMatrix = {{{0.0f, -1.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}}};

// I hate doing this, but this is the simplest way to get this into the routines it needs to be
mdxaBone_t worldMatrix;
mdxaBone_t worldMatrixInv;
#ifdef _G2_GORE
qhandle_t goreShader = -1;
#endif

class CConstructBoneList {
public:
    int surfaceNum;
    int* boneUsedList;
    surfaceInfo_v& rootSList;
    model_t* currentModel;
    boneInfo_v& boneList;

    CConstructBoneList(int initsurfaceNum, int* initboneUsedList, surfaceInfo_v& initrootSList, model_t* initcurrentModel, boneInfo_v& initboneList)
        :

          surfaceNum(initsurfaceNum), boneUsedList(initboneUsedList), rootSList(initrootSList), currentModel(initcurrentModel), boneList(initboneList)
    {
    }
};

void RemoveBoneCache(CBoneCache* boneCache)
{

    delete boneCache;
}

const mdxaBone_t& EvalBoneCache(int index, CBoneCache* boneCache)
{
    assert(boneCache);
    return boneCache->Eval(index);
}

// rww - RAGDOLL_BEGIN
const mdxaHeader_t* G2_GetModA(CGhoul2Info& ghoul2)
{
    if (!ghoul2.mBoneCache) {
        return nullptr;
    }

    CBoneCache& boneCache = *ghoul2.mBoneCache;
    return boneCache.header;
}

int G2_GetBoneDependents(CGhoul2Info& ghoul2, int boneNum, int* tempDependents, int maxDep)
{
    // fixme, these should be precomputed
    if (!ghoul2.mBoneCache || !maxDep) {
        return 0;
    }

    CBoneCache& boneCache = *ghoul2.mBoneCache;
    mdxaSkel_t* skel;
    mdxaSkelOffsets_t* offsets;
    offsets = (mdxaSkelOffsets_t*)((byte*)boneCache.header + sizeof(mdxaHeader_t));
    skel = (mdxaSkel_t*)((byte*)boneCache.header + sizeof(mdxaHeader_t) + offsets->offsets[boneNum]);
    int i;
    int ret = 0;
    for (i = 0; i < skel->numChildren; i++) {
        if (!maxDep) {
            return i; // number added
        }
        *tempDependents = skel->children[i];
        assert(*tempDependents > 0 && *tempDependents < boneCache.header->numBones);
        maxDep--;
        tempDependents++;
        ret++;
    }
    for (i = 0; i < skel->numChildren; i++) {
        int num = G2_GetBoneDependents(ghoul2, skel->children[i], tempDependents, maxDep);
        tempDependents += num;
        ret += num;
        maxDep -= num;
        assert(maxDep >= 0);
        if (!maxDep) {
            break;
        }
    }
    return ret;
}

bool G2_WasBoneRendered(CGhoul2Info& ghoul2, int boneNum)
{
    if (!ghoul2.mBoneCache) {
        return false;
    }
    CBoneCache& boneCache = *ghoul2.mBoneCache;

    return boneCache.WasRendered(boneNum);
}

void G2_GetBoneBasepose(CGhoul2Info& ghoul2, int boneNum, mdxaBone_t*& retBasepose, mdxaBone_t*& retBaseposeInv)
{
    if (!ghoul2.mBoneCache) {
        // yikes
        retBasepose = const_cast<mdxaBone_t*>(&identityMatrix);
        retBaseposeInv = const_cast<mdxaBone_t*>(&identityMatrix);
        return;
    }
    assert(ghoul2.mBoneCache);
    CBoneCache& boneCache = *ghoul2.mBoneCache;
    assert(boneCache.mod);
    assert(boneNum >= 0 && boneNum < boneCache.header->numBones);

    mdxaSkel_t* skel;
    mdxaSkelOffsets_t* offsets;
    offsets = (mdxaSkelOffsets_t*)((byte*)boneCache.header + sizeof(mdxaHeader_t));
    skel = (mdxaSkel_t*)((byte*)boneCache.header + sizeof(mdxaHeader_t) + offsets->offsets[boneNum]);
    retBasepose = &skel->BasePoseMat;
    retBaseposeInv = &skel->BasePoseMatInv;
}

char* G2_GetBoneNameFromSkel(CGhoul2Info& ghoul2, int boneNum)
{
    if (!ghoul2.mBoneCache) {
        return nullptr;
    }
    CBoneCache& boneCache = *ghoul2.mBoneCache;
    assert(boneCache.mod);
    assert(boneNum >= 0 && boneNum < boneCache.header->numBones);

    mdxaSkel_t* skel;
    mdxaSkelOffsets_t* offsets;
    offsets = (mdxaSkelOffsets_t*)((byte*)boneCache.header + sizeof(mdxaHeader_t));
    skel = (mdxaSkel_t*)((byte*)boneCache.header + sizeof(mdxaHeader_t) + offsets->offsets[boneNum]);

    return skel->name;
}

void G2_RagGetBoneBasePoseMatrixLow(CGhoul2Info& ghoul2, int boneNum, mdxaBone_t& boneMatrix, mdxaBone_t& retMatrix, vec3_t scale)
{
    assert(ghoul2.mBoneCache);
    CBoneCache& boneCache = *ghoul2.mBoneCache;
    assert(boneCache.mod);
    assert(boneNum >= 0 && boneNum < boneCache.header->numBones);

    mdxaSkel_t* skel;
    mdxaSkelOffsets_t* offsets;
    offsets = (mdxaSkelOffsets_t*)((byte*)boneCache.header + sizeof(mdxaHeader_t));
    skel = (mdxaSkel_t*)((byte*)boneCache.header + sizeof(mdxaHeader_t) + offsets->offsets[boneNum]);
    Multiply_3x4Matrix(&retMatrix, &boneMatrix, &skel->BasePoseMat);

    if (scale[0]) {
        retMatrix.matrix[0][3] *= scale[0];
    }
    if (scale[1]) {
        retMatrix.matrix[1][3] *= scale[1];
    }
    if (scale[2]) {
        retMatrix.matrix[2][3] *= scale[2];
    }

    VectorNormalize((float*)&retMatrix.matrix[0]);
    VectorNormalize((float*)&retMatrix.matrix[1]);
    VectorNormalize((float*)&retMatrix.matrix[2]);
}

void G2_GetBoneMatrixLow(CGhoul2Info& ghoul2, int boneNum, const vec3_t scale, mdxaBone_t& retMatrix, mdxaBone_t*& retBasepose, mdxaBone_t*& retBaseposeInv)
{
    if (!ghoul2.mBoneCache) {
        retMatrix = identityMatrix;
        // yikes
        retBasepose = const_cast<mdxaBone_t*>(&identityMatrix);
        retBaseposeInv = const_cast<mdxaBone_t*>(&identityMatrix);
        return;
    }
    mdxaBone_t bolt;
    assert(ghoul2.mBoneCache);
    CBoneCache& boneCache = *ghoul2.mBoneCache;
    assert(boneCache.mod);
    assert(boneNum >= 0 && boneNum < boneCache.header->numBones);

    mdxaSkel_t* skel;
    mdxaSkelOffsets_t* offsets;
    offsets = (mdxaSkelOffsets_t*)((byte*)boneCache.header + sizeof(mdxaHeader_t));
    skel = (mdxaSkel_t*)((byte*)boneCache.header + sizeof(mdxaHeader_t) + offsets->offsets[boneNum]);
    Multiply_3x4Matrix(&bolt, (mdxaBone_t*)&boneCache.Eval(boneNum), &skel->BasePoseMat); // DEST FIRST ARG
    retBasepose = &skel->BasePoseMat;
    retBaseposeInv = &skel->BasePoseMatInv;

    if (scale[0]) {
        bolt.matrix[0][3] *= scale[0];
    }
    if (scale[1]) {
        bolt.matrix[1][3] *= scale[1];
    }
    if (scale[2]) {
        bolt.matrix[2][3] *= scale[2];
    }
    VectorNormalize((float*)&bolt.matrix[0]);
    VectorNormalize((float*)&bolt.matrix[1]);
    VectorNormalize((float*)&bolt.matrix[2]);

    Multiply_3x4Matrix(&retMatrix, &worldMatrix, &bolt);

#ifdef _DEBUG
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 4; j++) {
            assert(!Q_isnan(retMatrix.matrix[i][j]));
        }
    }
#endif // _DEBUG
}

int G2_GetParentBoneMatrixLow(CGhoul2Info& ghoul2, int boneNum, const vec3_t scale, mdxaBone_t& retMatrix, mdxaBone_t*& retBasepose,
                              mdxaBone_t*& retBaseposeInv)
{
    int parent = -1;
    if (ghoul2.mBoneCache) {
        CBoneCache& boneCache = *ghoul2.mBoneCache;
        assert(boneCache.mod);
        assert(boneNum >= 0 && boneNum < boneCache.header->numBones);
        parent = boneCache.GetParent(boneNum);
        if (parent < 0 || parent >= boneCache.header->numBones) {
            parent = -1;
            retMatrix = identityMatrix;
            // yikes
            retBasepose = const_cast<mdxaBone_t*>(&identityMatrix);
            retBaseposeInv = const_cast<mdxaBone_t*>(&identityMatrix);
        }
        else {
            G2_GetBoneMatrixLow(ghoul2, parent, scale, retMatrix, retBasepose, retBaseposeInv);
        }
    }
    return parent;
}
// rww - RAGDOLL_END

class CRenderSurface {
public:
    int surfaceNum;
    surfaceInfo_v& rootSList;
    shader_t* cust_shader;
    int fogNum;
    bool personalModel;
    CBoneCache* boneCache;
    renderFxFlags_t renderfx;
    skin_t* skin;
    model_t* currentModel;
    int lod;
    boltInfo_v& boltList;
#ifdef _G2_GORE
    shader_t* gore_shader;
    CGoreSet* gore_set;
#endif

    CRenderSurface(int initsurfaceNum, surfaceInfo_v& initrootSList, shader_t* initcust_shader, int initfogNum, bool initpersonalModel,
                   CBoneCache* initboneCache, renderFxFlags_t initrenderfx, skin_t* initskin, model_t* initcurrentModel, int initlod,
#ifdef _G2_GORE
                   boltInfo_v& initboltList, shader_t* initgore_shader, CGoreSet* initgore_set)
        :
#else
                   boltInfo_v& initboltList)
        :
#endif

          surfaceNum(initsurfaceNum), rootSList(initrootSList), cust_shader(initcust_shader), fogNum(initfogNum), personalModel(initpersonalModel),
          boneCache(initboneCache), renderfx(initrenderfx), skin(initskin), currentModel(initcurrentModel), lod(initlod),
#ifdef _G2_GORE
          boltList(initboltList), gore_shader(initgore_shader), gore_set(initgore_set)
#else
          boltList(initboltList)
#endif
    {
    }
};

#ifdef _G2_GORE
constexpr int MAX_RENDER_SURFACES = 2048;
static CRenderableSurface RSStorage[MAX_RENDER_SURFACES];
static unsigned int NextRS = 0;

CRenderableSurface* AllocRS()
{
    CRenderableSurface* ret = &RSStorage[NextRS];
    ret->Init();
    NextRS++;
    NextRS %= MAX_RENDER_SURFACES;
    return ret;
}
#endif

/*

All bones should be an identity orientation to display the mesh exactly
as it is specified.

For all other frames, the bones represent the transformation from the
orientation of the bone in the base frame to the orientation in this
frame.

*/

//======================================================================
//
// Bone Manipulation code

// basically construct a seperate skeleton with full hierarchy to store a matrix
// off which will give us the desired settling position given the frame in the skeleton
// that should be used -rww
int G2_Add_Bone(const model_t* mod, boneInfo_v& blist, const char* boneName);
int G2_Find_Bone(const model_t* mod, boneInfo_v& blist, const char* boneName);
void G2_RagGetAnimMatrix(CGhoul2Info& ghoul2, const int boneNum, mdxaBone_t& matrix, const int frame)
{
    mdxaBone_t animMatrix;
    mdxaSkel_t* skel;
    mdxaSkel_t* pskel;
    mdxaSkelOffsets_t* offsets;
    int parent;
    int bListIndex;
    int parentBlistIndex;

    assert(ghoul2.mBoneCache);
    assert(ghoul2.animModel);

    offsets = (mdxaSkelOffsets_t*)((byte*)ghoul2.mBoneCache->header + sizeof(mdxaHeader_t));
    skel = (mdxaSkel_t*)((byte*)ghoul2.mBoneCache->header + sizeof(mdxaHeader_t) + offsets->offsets[boneNum]);

    // find/add the bone in the list
    if (!skel->name[0]) {
        bListIndex = -1;
    }
    else {
        bListIndex = G2_Find_Bone(ghoul2.animModel, ghoul2.mBlist, skel->name);
        if (bListIndex == -1) {
            bListIndex = G2_Add_Bone(ghoul2.animModel, ghoul2.mBlist, skel->name);
        }
    }

    assert(bListIndex != -1);

    boneInfo_t& bone = ghoul2.mBlist[bListIndex];

    if (bone.hasAnimFrameMatrix == frame) { // already calculated so just grab it
        matrix = bone.animFrameMatrix;
        return;
    }

    // get the base matrix for the specified frame
    UnCompressBone(animMatrix.matrix, boneNum, ghoul2.mBoneCache->header, frame);

    parent = skel->parent;
    if (boneNum > 0 && parent > -1) {
        // recursively call to assure all parent matrices are set up
        G2_RagGetAnimMatrix(ghoul2, parent, matrix, frame);

        // assign the new skel ptr for our parent
        pskel = (mdxaSkel_t*)((byte*)ghoul2.mBoneCache->header + sizeof(mdxaHeader_t) + offsets->offsets[parent]);

        // taking bone matrix for the skeleton frame and parent's animFrameMatrix into account, determine our final animFrameMatrix
        if (!pskel->name[0]) {
            parentBlistIndex = -1;
        }
        else {
            parentBlistIndex = G2_Find_Bone(ghoul2.animModel, ghoul2.mBlist, pskel->name);
            if (parentBlistIndex == -1) {
                parentBlistIndex = G2_Add_Bone(ghoul2.animModel, ghoul2.mBlist, pskel->name);
            }
        }

        assert(parentBlistIndex != -1);

        boneInfo_t& pbone = ghoul2.mBlist[parentBlistIndex];

        assert(pbone.hasAnimFrameMatrix == frame); // this should have been calc'd in the recursive call

        Multiply_3x4Matrix(&bone.animFrameMatrix, &pbone.animFrameMatrix, &animMatrix);
    }
    else { // root
        Multiply_3x4Matrix(&bone.animFrameMatrix, &ghoul2.mBoneCache->rootMatrix, &animMatrix);
        // bone.animFrameMatrix = ghoul2.mBoneCache->mFinalBones[boneNum].boneMatrix;
        // Maybe use this for the root, so that the orientation is in sync with the current
        // root matrix? However this would require constant recalculation of this base
        // skeleton which I currently do not want.
    }

    // never need to figure it out again
    bone.hasAnimFrameMatrix = frame;

    matrix = bone.animFrameMatrix;
}

// the client's smoothing of a skeleton it draws (r_Ghoul2AnimSmooth), set at the skeleton's construction
void G2_BoneSmoothing(CBoneCache& cache, const CGhoul2Info& ghoul2, const boneInfo_v& rootBoneList, int time, bool smooth)
{
    // master smoothing control
    if (HackadelicOnClient && smooth && !ri.Cvar_VariableIntegerValue("dedicated")) {
        cache.mLastTouch = cache.mLastLastTouch;
        /*
        float val=r_Ghoul2AnimSmooth->value;
        if (smooth&&val>0.0f&&val<1.0f)
        {
        //	if (HackadelicOnClient)
        //	{
                cache.mLastTouch=cache.mLastLastTouch;
        //	}

            cache.mSmoothFactor=val;
            cache.mSmoothingActive=true;
        }
        else
        {
            cache.mSmoothFactor=1.0f;
        }
        */

        // master smoothing control
        float val = r_Ghoul2AnimSmooth->value;
        if (val > 0.0f && val < 1.0f) {
            // if (Any(ghoul2.mFlags&GHOUL2_RESERVED_FOR_RAGDOLL))
#if 1
            if (Any(ghoul2.mFlags & ghoul2Flags_t::GHOUL2_CRAZY_SMOOTH)) {
                val = 0.9f;
            }
            else if (Any(ghoul2.mFlags & ghoul2Flags_t::GHOUL2_RAG_STARTED)) {
                for (size_t k = 0; k < rootBoneList.size(); k++) {
                    const boneInfo_t& bone = rootBoneList[k];
                    if (Any(bone.flags & boneFlags_t::BONE_ANGLES_RAGDOLL)) {
                        if (bone.firstCollisionTime && bone.firstCollisionTime > time - 250 && bone.firstCollisionTime < time) {
                            val = 0.9f; //(val+0.8f)/2.0f;
                        }
                        else if (bone.airTime > time) {
                            val = 0.2f;
                        }
                        else {
                            val = 0.8f;
                        }
                        break;
                    }
                }
            }
#endif

            //			cache.mSmoothFactor=(val + 1.0f-Q_powf(1.0f-val,50.0f/dif))/2.0f;  // meaningless formula
            cache.mSmoothFactor = val; // meaningless formula
            cache.mSmoothingActive = true;
        }
    }
    else {
        cache.mSmoothFactor = 1.0f;
    }
}

constexpr int MDX_TAG_ORIGIN = 2;

//======================================================================
//
// Surface Manipulation code

// build the used bone list so when doing bone transforms we can determine if we need to do it or not
void G2_ConstructUsedBoneList(CConstructBoneList& CBL)
{
    int i, j;
    g2SurfaceFlags_t offFlags = g2SurfaceFlags_t::G2SURFACEFLAG_NONE;

    // back track and get the surfinfo struct for this surface
    const mdxmSurface_t* surface = (mdxmSurface_t*)G2_FindSurface((void*)CBL.currentModel, CBL.surfaceNum, 0);
    const mdxmHierarchyOffsets_t* surfIndexes = (mdxmHierarchyOffsets_t*)((byte*)CBL.currentModel->mdxm + sizeof(mdxmHeader_t));
    const mdxmSurfHierarchy_t* surfInfo = (mdxmSurfHierarchy_t*)((byte*)surfIndexes + surfIndexes->offsets[surface->thisSurfaceIndex]);
    const model_t* mod_a = R_GetModelByHandle(CBL.currentModel->mdxm->animIndex);
    const mdxaSkelOffsets_t* offsets = (mdxaSkelOffsets_t*)((byte*)mod_a->mdxa + sizeof(mdxaHeader_t));
    const mdxaSkel_t *skel, *childSkel;

    // see if we have an override surface in the surface list
    const surfaceInfo_t* surfOverride = G2_FindOverrideSurface(CBL.surfaceNum, CBL.rootSList);

    // really, we should use the default flags for this surface unless it's been overriden
    offFlags = G2_SurfaceFlags(surfInfo);

    // set the off flags if we have some
    if (surfOverride) {
        offFlags = surfOverride->offFlags;
    }

    // if this surface is not off, add it to the shader render list
    if (!Any(offFlags & g2SurfaceFlags_t::G2SURFACEFLAG_OFF)) {
        int* bonesReferenced = (int*)((byte*)surface + surface->ofsBoneReferences);
        // now whip through the bones this surface uses
        for (i = 0; i < surface->numBoneReferences; i++) {
            int iBoneIndex = bonesReferenced[i];
            CBL.boneUsedList[iBoneIndex] = 1;

            // now go and check all the descendant bones attached to this bone and see if any have the always flag on them. If so, activate them
            skel = (mdxaSkel_t*)((byte*)mod_a->mdxa + sizeof(mdxaHeader_t) + offsets->offsets[iBoneIndex]);

            // for every child bone...
            for (j = 0; j < skel->numChildren; j++) {
                // get the skel data struct for each child bone of the referenced bone
                childSkel = (mdxaSkel_t*)((byte*)mod_a->mdxa + sizeof(mdxaHeader_t) + offsets->offsets[skel->children[j]]);

                // does it have the always on flag on?
                if (childSkel->flags & G2BONEFLAG_ALWAYSXFORM) {
                    // yes, make sure it's in the list of bones to be transformed.
                    CBL.boneUsedList[skel->children[j]] = 1;
                }
            }

            // now we need to ensure that the parents of this bone are actually active...
            //
            int iParentBone = skel->parent;
            while (iParentBone != -1) {
                if (CBL.boneUsedList[iParentBone]) // no need to go higher
                    break;
                CBL.boneUsedList[iParentBone] = 1;
                skel = (mdxaSkel_t*)((byte*)mod_a->mdxa + sizeof(mdxaHeader_t) + offsets->offsets[iParentBone]);
                iParentBone = skel->parent;
            }
        }
    }
    else
        // if we are turning off all descendants, then stop this recursion now
        if (Any(offFlags & g2SurfaceFlags_t::G2SURFACEFLAG_NODESCENDANTS)) {
            return;
        }

    // now recursively call for the children
    for (i = 0; i < surfInfo->numChildren; i++) {
        CBL.surfaceNum = surfInfo->childIndexes[i];
        G2_ConstructUsedBoneList(CBL);
    }
}

// sort all the ghoul models in this list so if they go in reference order. This will ensure the bolt on's are attached to the right place
// on the previous model, since it ensures the model being attached to is built and rendered first.

// NOTE!! This assumes at least one model will NOT have a parent. If it does - we are screwed
// (no longer: the models bolted in a loop come last, as models without a parent, so that every model is built)
// returns the instance's count of models, read once (an instance's size asks its table through two virtual calls)
static int G2_Sort_Models(CGhoul2Info_v& ghoul2, int* const modelList, int* const modelCount)
{
    int startPoint, endPoint;
    int i, boltTo, j;

    *modelCount = 0;
    const int models = ghoul2.size();
    int validModels = 0;

    // first walk all the possible ghoul2 models, and stuff the out array with those with no parents
    for (i = 0; i < models; i++) {
        // have a ghoul model here?
        if (ghoul2[i].mModelindex == -1) {
            continue;
        }

        if (!ghoul2[i].mValid) {
            continue;
        }
        validModels++;

        // are we attached to anything? (a link naming no other model of the instance attaches to nothing)
        if (!G2_BoltLinkOf(ghoul2[i].mModelBoltLink, i, models)) {
            // no, insert us first
            modelList[(*modelCount)++] = i;
        }
    }

    startPoint = 0;
    endPoint = *modelCount;

    // now, using that list of parentless models, walk the descendant tree for each of them, inserting the descendents in the list
    while (startPoint != endPoint) {
        for (i = 0; i < models; i++) {
            // have a ghoul model here?
            if (ghoul2[i].mModelindex == -1) {
                continue;
            }

            if (!ghoul2[i].mValid) {
                continue;
            }

            // what does this model think it's attached to?
            if (const std::optional<G2BoltLink> link = G2_BoltLinkOf(ghoul2[i].mModelBoltLink, i, models)) {
                boltTo = link->model;
                // is it any of the models we just added to the list?
                for (j = startPoint; j < endPoint; j++) {
                    // is this my parent model?
                    if (boltTo == modelList[j]) {
                        // yes, insert into list and exit now
                        modelList[(*modelCount)++] = i;
                        break;
                    }
                }
            }
        }
        // update start and end points
        startPoint = endPoint;
        endPoint = *modelCount;
    }

    // the models bolted in a loop, each to another of the loop, never reached from a model without a parent: last (looked
    // for only when a model is missing)
    for (i = 0; *modelCount < validModels && i < models; i++) {
        if (ghoul2[i].mModelindex == -1 || !ghoul2[i].mValid || std::find(modelList, modelList + *modelCount, i) != modelList + *modelCount) {
            continue;
        }
        modelList[(*modelCount)++] = i;
    }
    return models;
}

void* G2_FindSurface_BC(const model_s* mod, int index, int lod)
{
    assert(mod);
    assert(mod->mdxm);

    // point at first lod list
    byte* current = (byte*)((intptr_t)mod->mdxm + (intptr_t)mod->mdxm->ofsLODs);
    int i;

    // walk the lods
    assert(lod >= 0 && lod < mod->mdxm->numLODs);
    for (i = 0; i < lod; i++) {
        mdxmLOD_t* lodData = (mdxmLOD_t*)current;
        current += lodData->ofsEnd;
    }

    // avoid the lod pointer data structure
    current += sizeof(mdxmLOD_t);

    mdxmLODSurfOffset_t* indexes = (mdxmLODSurfOffset_t*)current;
    // we are now looking at the offset array
    assert(index >= 0 && index < mod->mdxm->numSurfaces);
    current += indexes->offsets[index];

    return (void*)current;
}

// #define G2EVALRENDER

// We've come across a surface that's designated as a bolt surface, process it and put it in the appropriate bolt place
void G2_ProcessSurfaceBolt2(CBoneCache& boneCache, const mdxmSurface_t* surface, int boltNum, boltInfo_v& boltList, const surfaceInfo_t* surfInfo,
                            const model_t* mod, mdxaBone_t& retMatrix)
{
    mdxmVertex_t *v, *vert0, *vert1, *vert2;
    matrix3_t axes, sides;
    float pTri[3][3], d;
    int j, k;

    // now there are two types of tag surface - model ones and procedural generated types - lets decide which one we have here.
    if (surfInfo && surfInfo->offFlags == g2SurfaceFlags_t::G2SURFACEFLAG_GENERATED) {
        int surfNumber = surfInfo->genPolySurfaceIndex & 0x0ffff;
        int polyNumber = (surfInfo->genPolySurfaceIndex >> 16) & 0x0ffff;

        // find original surface our original poly was in.
        mdxmSurface_t* originalSurf = (mdxmSurface_t*)G2_FindSurface_BC(mod, surfNumber, surfInfo->genLod);
        mdxmTriangle_t* originalTriangleIndexes = (mdxmTriangle_t*)((byte*)originalSurf + originalSurf->ofsTriangles);

        // get the original polys indexes
        int index0 = originalTriangleIndexes[polyNumber].indexes[0];
        int index1 = originalTriangleIndexes[polyNumber].indexes[1];
        int index2 = originalTriangleIndexes[polyNumber].indexes[2];

        // decide where the original verts are
        vert0 = (mdxmVertex_t*)((byte*)originalSurf + originalSurf->ofsVerts);
        vert0 += index0;

        vert1 = (mdxmVertex_t*)((byte*)originalSurf + originalSurf->ofsVerts);
        vert1 += index1;

        vert2 = (mdxmVertex_t*)((byte*)originalSurf + originalSurf->ofsVerts);
        vert2 += index2;

        // clear out the triangle verts to be
        VectorClear(pTri[0]);
        VectorClear(pTri[1]);
        VectorClear(pTri[2]);
        int* piBoneReferences = (int*)((byte*)originalSurf + originalSurf->ofsBoneReferences);

        //		mdxmWeight_t	*w;

        // now go and transform just the points we need from the surface that was hit originally
        //		w = vert0->weights;
        float fTotalWeight = 0.0f;
        int iNumWeights = G2_GetVertWeights(vert0);
        for (k = 0; k < iNumWeights; k++) {
            int iBoneIndex = G2_GetVertBoneIndex(vert0, k);
            float fBoneWeight = G2_GetVertBoneWeight(vert0, k, fTotalWeight, iNumWeights);

#ifdef G2EVALRENDER
            const mdxaBone_t& bone = boneCache.EvalRender(piBoneReferences[iBoneIndex]);
#else
            const mdxaBone_t& bone = boneCache.Eval(piBoneReferences[iBoneIndex]);
#endif

            pTri[0][0] += fBoneWeight * (DotProduct(bone.matrix[0], vert0->vertCoords) + bone.matrix[0][3]);
            pTri[0][1] += fBoneWeight * (DotProduct(bone.matrix[1], vert0->vertCoords) + bone.matrix[1][3]);
            pTri[0][2] += fBoneWeight * (DotProduct(bone.matrix[2], vert0->vertCoords) + bone.matrix[2][3]);
        }

        //		w = vert1->weights;
        fTotalWeight = 0.0f;
        iNumWeights = G2_GetVertWeights(vert1);
        for (k = 0; k < iNumWeights; k++) {
            int iBoneIndex = G2_GetVertBoneIndex(vert1, k);
            float fBoneWeight = G2_GetVertBoneWeight(vert1, k, fTotalWeight, iNumWeights);

#ifdef G2EVALRENDER
            const mdxaBone_t& bone = boneCache.EvalRender(piBoneReferences[iBoneIndex]);
#else
            const mdxaBone_t& bone = boneCache.Eval(piBoneReferences[iBoneIndex]);
#endif

            pTri[1][0] += fBoneWeight * (DotProduct(bone.matrix[0], vert1->vertCoords) + bone.matrix[0][3]);
            pTri[1][1] += fBoneWeight * (DotProduct(bone.matrix[1], vert1->vertCoords) + bone.matrix[1][3]);
            pTri[1][2] += fBoneWeight * (DotProduct(bone.matrix[2], vert1->vertCoords) + bone.matrix[2][3]);
        }

        //		w = vert2->weights;
        fTotalWeight = 0.0f;
        iNumWeights = G2_GetVertWeights(vert2);
        for (k = 0; k < iNumWeights; k++) {
            int iBoneIndex = G2_GetVertBoneIndex(vert2, k);
            float fBoneWeight = G2_GetVertBoneWeight(vert2, k, fTotalWeight, iNumWeights);

#ifdef G2EVALRENDER
            const mdxaBone_t& bone = boneCache.EvalRender(piBoneReferences[iBoneIndex]);
#else
            const mdxaBone_t& bone = boneCache.Eval(piBoneReferences[iBoneIndex]);
#endif

            pTri[2][0] += fBoneWeight * (DotProduct(bone.matrix[0], vert2->vertCoords) + bone.matrix[0][3]);
            pTri[2][1] += fBoneWeight * (DotProduct(bone.matrix[1], vert2->vertCoords) + bone.matrix[1][3]);
            pTri[2][2] += fBoneWeight * (DotProduct(bone.matrix[2], vert2->vertCoords) + bone.matrix[2][3]);
        }

        vec3_t normal;
        vec3_t up;
        vec3_t right;
        vec3_t vec0, vec1;
        // work out baryCentricK
        float baryCentricK = 1.0 - (surfInfo->genBarycentricI + surfInfo->genBarycentricJ);

        // now we have the model transformed into model space, now generate an origin.
        retMatrix.matrix[0][3] = (pTri[0][0] * surfInfo->genBarycentricI) + (pTri[1][0] * surfInfo->genBarycentricJ) + (pTri[2][0] * baryCentricK);
        retMatrix.matrix[1][3] = (pTri[0][1] * surfInfo->genBarycentricI) + (pTri[1][1] * surfInfo->genBarycentricJ) + (pTri[2][1] * baryCentricK);
        retMatrix.matrix[2][3] = (pTri[0][2] * surfInfo->genBarycentricI) + (pTri[1][2] * surfInfo->genBarycentricJ) + (pTri[2][2] * baryCentricK);

        // generate a normal to this new triangle
        VectorSubtract(pTri[0], pTri[1], vec0);
        VectorSubtract(pTri[2], pTri[1], vec1);

        CrossProduct(vec0, vec1, normal);
        VectorNormalize(normal);

        // forward vector
        retMatrix.matrix[0][0] = normal[0];
        retMatrix.matrix[1][0] = normal[1];
        retMatrix.matrix[2][0] = normal[2];

        // up will be towards point 0 of the original triangle.
        // so lets work it out. Vector is hit point - point 0
        up[0] = retMatrix.matrix[0][3] - pTri[0][0];
        up[1] = retMatrix.matrix[1][3] - pTri[0][1];
        up[2] = retMatrix.matrix[2][3] - pTri[0][2];

        // normalise it
        VectorNormalize(up);

        // that's the up vector
        retMatrix.matrix[0][1] = up[0];
        retMatrix.matrix[1][1] = up[1];
        retMatrix.matrix[2][1] = up[2];

        // right is always straight

        CrossProduct(normal, up, right);
        // that's the up vector
        retMatrix.matrix[0][2] = right[0];
        retMatrix.matrix[1][2] = right[1];
        retMatrix.matrix[2][2] = right[2];
    }
    // no, we are looking at a normal model tag
    else {
        // whip through and actually transform each vertex
        v = (mdxmVertex_t*)((byte*)surface + surface->ofsVerts);
        int* piBoneReferences = (int*)((byte*)surface + surface->ofsBoneReferences);
        for (j = 0; j < 3; j++) {
            // 			mdxmWeight_t	*w;

            VectorClear(pTri[j]);
            //			w = v->weights;

            const int iNumWeights = G2_GetVertWeights(v);

            float fTotalWeight = 0.0f;
            for (k = 0; k < iNumWeights; k++) {
                int iBoneIndex = G2_GetVertBoneIndex(v, k);
                float fBoneWeight = G2_GetVertBoneWeight(v, k, fTotalWeight, iNumWeights);

#ifdef G2EVALRENDER
                const mdxaBone_t& bone = boneCache.EvalRender(piBoneReferences[iBoneIndex]);
#else
                const mdxaBone_t& bone = boneCache.Eval(piBoneReferences[iBoneIndex]);
#endif

                pTri[j][0] += fBoneWeight * (DotProduct(bone.matrix[0], v->vertCoords) + bone.matrix[0][3]);
                pTri[j][1] += fBoneWeight * (DotProduct(bone.matrix[1], v->vertCoords) + bone.matrix[1][3]);
                pTri[j][2] += fBoneWeight * (DotProduct(bone.matrix[2], v->vertCoords) + bone.matrix[2][3]);
            }

            v++; // = (mdxmVertex_t *)&v->weights[/*v->numWeights*/surface->maxVertBoneWeights];
        }

        // clear out used arrays
        memset(axes, 0, sizeof(axes));
        memset(sides, 0, sizeof(sides));

        // work out actual sides of the tag triangle
        for (j = 0; j < 3; j++) {
            sides[j][0] = pTri[(j + 1) % 3][0] - pTri[j][0];
            sides[j][1] = pTri[(j + 1) % 3][1] - pTri[j][1];
            sides[j][2] = pTri[(j + 1) % 3][2] - pTri[j][2];
        }

        // do math trig to work out what the matrix will be from this triangle's translated position
        VectorNormalize2(sides[iG2_TRISIDE_LONGEST], axes[0]);
        VectorNormalize2(sides[iG2_TRISIDE_SHORTEST], axes[1]);

        // project shortest side so that it is exactly 90 degrees to the longer side
        d = DotProduct(axes[0], axes[1]);
        VectorMA(axes[0], -d, axes[1], axes[0]);
        VectorNormalize2(axes[0], axes[0]);

        CrossProduct(sides[iG2_TRISIDE_LONGEST], sides[iG2_TRISIDE_SHORTEST], axes[2]);
        VectorNormalize2(axes[2], axes[2]);

        // set up location in world space of the origin point in out going matrix
        retMatrix.matrix[0][3] = pTri[MDX_TAG_ORIGIN][0];
        retMatrix.matrix[1][3] = pTri[MDX_TAG_ORIGIN][1];
        retMatrix.matrix[2][3] = pTri[MDX_TAG_ORIGIN][2];

        // copy axis to matrix - do some magic to orient minus Y to positive X and so on so bolt on stuff is oriented correctly
        retMatrix.matrix[0][0] = axes[1][0];
        retMatrix.matrix[0][1] = axes[0][0];
        retMatrix.matrix[0][2] = -axes[2][0];

        retMatrix.matrix[1][0] = axes[1][1];
        retMatrix.matrix[1][1] = axes[0][1];
        retMatrix.matrix[1][2] = -axes[2][1];

        retMatrix.matrix[2][0] = axes[1][2];
        retMatrix.matrix[2][1] = axes[0][2];
        retMatrix.matrix[2][2] = -axes[2][2];
    }
}

void G2_GetBoltMatrixLow(CGhoul2Info& ghoul2, int boltNum, const vec3_t scale, mdxaBone_t& retMatrix)
{
    if (!ghoul2.mBoneCache) {
        retMatrix = identityMatrix;
        return;
    }
    assert(ghoul2.mBoneCache);
    CBoneCache& boneCache = *ghoul2.mBoneCache;
    assert(boneCache.mod);
    boltInfo_v& boltList = ghoul2.mBltlist;

    // no bolts, or a bolt a model's link names beyond them
    if (boltNum < 0 || boltNum >= (int)boltList.size()) {
        retMatrix = identityMatrix;
        return;
    }

    assert(boltNum >= 0 && boltNum < (int)boltList.size());
    if (boltList[boltNum].boneNumber >= 0) {
        mdxaSkel_t* skel;
        mdxaSkelOffsets_t* offsets;
        offsets = (mdxaSkelOffsets_t*)((byte*)boneCache.header + sizeof(mdxaHeader_t));
        skel = (mdxaSkel_t*)((byte*)boneCache.header + sizeof(mdxaHeader_t) + offsets->offsets[boltList[boltNum].boneNumber]);
        Multiply_3x4Matrix(&retMatrix, (mdxaBone_t*)&boneCache.EvalUnsmooth(boltList[boltNum].boneNumber), &skel->BasePoseMat);
    }
    else if (boltList[boltNum].surfaceNumber >= 0) {
        const surfaceInfo_t* surfInfo = nullptr;
        {
            for (size_t i = 0; i < ghoul2.mSlist.size(); i++) {
                surfaceInfo_t& t = ghoul2.mSlist[i];
                if (t.surface == boltList[boltNum].surfaceNumber) {
                    surfInfo = &t;
                }
            }
        }
        mdxmSurface_t* surface = nullptr;
        if (!surfInfo) {
            surface = (mdxmSurface_t*)G2_FindSurface_BC(boneCache.mod, boltList[boltNum].surfaceNumber, 0);
        }
        if (!surface && surfInfo && surfInfo->surface < 10000) {
            surface = (mdxmSurface_t*)G2_FindSurface_BC(boneCache.mod, surfInfo->surface, 0);
        }
        G2_ProcessSurfaceBolt2(boneCache, surface, boltNum, boltList, surfInfo, (model_t*)boneCache.mod, retMatrix);
    }
    else {
        // we have a bolt without a bone or surface, not a huge problem but we ought to at least clear the bolt matrix
        retMatrix = identityMatrix;
    }
}

static void RootMatrix(CGhoul2Info_v& ghoul2, int time, const vec3_t scale, mdxaBone_t& retMatrix)
{
    int i;
    for (i = 0; i < ghoul2.size(); i++) {
        if (ghoul2[i].mModelindex != -1 && ghoul2[i].mValid) {
            if (Any(ghoul2[i].mFlags & ghoul2Flags_t::GHOUL2_NEWORIGIN)) {
                mdxaBone_t bolt;
                mdxaBone_t tempMatrix;

                G2_ConstructGhoulSkeleton(ghoul2, time, false, scale);
                G2_GetBoltMatrixLow(ghoul2[i], ghoul2[i].mNewOrigin, scale, bolt);
                tempMatrix.matrix[0][0] = 1.0f;
                tempMatrix.matrix[0][1] = 0.0f;
                tempMatrix.matrix[0][2] = 0.0f;
                tempMatrix.matrix[0][3] = -bolt.matrix[0][3];
                tempMatrix.matrix[1][0] = 0.0f;
                tempMatrix.matrix[1][1] = 1.0f;
                tempMatrix.matrix[1][2] = 0.0f;
                tempMatrix.matrix[1][3] = -bolt.matrix[1][3];
                tempMatrix.matrix[2][0] = 0.0f;
                tempMatrix.matrix[2][1] = 0.0f;
                tempMatrix.matrix[2][2] = 1.0f;
                tempMatrix.matrix[2][3] = -bolt.matrix[2][3];
                //				Inverse_Matrix(&bolt, &tempMatrix);
                Multiply_3x4Matrix(&retMatrix, &tempMatrix, (mdxaBone_t*)&identityMatrix);
                return;
            }
        }
    }
    retMatrix = identityMatrix;
}

/*
==============
R_AddGHOULSurfaces
==============
*/
void R_AddGhoulSurfaces(trRefEntity_t* ent) {}

bool G2_NeedsRecalc(CGhoul2Info* ghlInfo, int frameNum)
{
    G2_SetupModelPointers(ghlInfo);
    // not sure if I still need this test, probably
    if (ghlInfo->mSkelFrameNum != frameNum || !ghlInfo->mBoneCache || ghlInfo->mBoneCache->mod != ghlInfo->currentModel) {
        ghlInfo->mSkelFrameNum = frameNum;
        return true;
    }
    return false;
}

/*
==============
G2_ConstructGhoulSkeleton - builds a complete skeleton for all ghoul models in a CGhoul2Info_v class	- using LOD 0
==============
*/
void G2_ConstructGhoulSkeleton(CGhoul2Info_v& ghoul2, const int frameNum, bool checkForNewOrigin, const vec3_t scale)
{
    int i, j;
    int modelCount;
    mdxaBone_t rootMatrix;

    int modelList[256];
    assert(ghoul2.size() <= 255);
    modelList[255] = 548;

    if (checkForNewOrigin) {
        RootMatrix(ghoul2, frameNum, scale, rootMatrix);
    }
    else {
        rootMatrix = identityMatrix;
    }

    const int models = G2_Sort_Models(ghoul2, modelList, &modelCount);
    assert(modelList[255] == 548);

    for (j = 0; j < modelCount; j++) {
        // get the sorted model to play with
        i = modelList[j];

        if (ghoul2[i].mValid) {
            const std::optional<G2BoltLink> link = j ? G2_BoltLinkOf(ghoul2[i].mModelBoltLink, i, models) : std::nullopt;
            if (link) {
                mdxaBone_t bolt;
                G2_GetBoltMatrixLow(ghoul2[link->model], link->bolt, scale, bolt);
                G2_TransformGhoulBones(ghoul2[i].mBlist, bolt, ghoul2[i], frameNum, checkForNewOrigin);
            }
            else {
                G2_TransformGhoulBones(ghoul2[i].mBlist, rootMatrix, ghoul2[i], frameNum, checkForNewOrigin);
            }
        }
    }
}

/*
=================
R_LoadMDXM - load a Ghoul 2 Mesh file
=================
*/

bool R_LoadMDXM(model_t* mod, void* buffer, const char* mod_name, bool& bAlreadyCached)
{
    int i, l, j;
    mdxmHeader_t *pinmodel, *mdxm;
    mdxmLOD_t* lod;
    mdxmSurface_t* surf;
    int version;
    int size;
    mdxmSurfHierarchy_t* surfInfo;

    pinmodel = (mdxmHeader_t*)buffer;
    //
    // read some fields from the binary, but only LittleLong() them when we know this wasn't an already-cached model...
    //
    version = (pinmodel->version);
    size = (pinmodel->ofsEnd);

    if (!bAlreadyCached) {
        LL(version);
        LL(size);
    }

    if (version != MDXM_VERSION) {
        Q_Println(S_COLOR_YELLOW "R_LoadMDXM: {} has wrong version ({} should be {})", mod_name, version, MDXM_VERSION);
        return false;
    }

    mod->type = modtype_t::MOD_MDXM;
    mod->dataSize += size;

    bool bAlreadyFound = false;
    mdxm = mod->mdxm = (mdxmHeader_t*) // Hunk_Alloc( size );
        RE_RegisterModels_Malloc(size, buffer, mod_name, &bAlreadyFound, memtag::TAG_MODEL_GLM);

    assert(bAlreadyCached == bAlreadyFound);

    if (!bAlreadyFound) {
        // horrible new hackery, if !bAlreadyFound then we've just done a tag-morph, so we need to set the
        //	bool reference passed into this function to true, to tell the caller NOT to do an ri.FS_Freefile since
        //	we've hijacked that memory block...
        //
        // Aaaargh. Kill me now...
        //
        bAlreadyCached = true;
        assert(mdxm == buffer);
        //		memcpy( mdxm, buffer, size );	// and don't do this now, since it's the same thing

        LL(mdxm->ident);
        LL(mdxm->version);
        LL(mdxm->numLODs);
        LL(mdxm->ofsLODs);
        LL(mdxm->numSurfaces);
        LL(mdxm->ofsSurfHierarchy);
        LL(mdxm->ofsEnd);
    }

    // first up, go load in the animation file we need that has the skeletal animation info for this model
    mdxm->animIndex = RE_RegisterModel(Q_Format("{}.gla", mdxm->animName).c_str());

    if (!mdxm->animIndex) {
        Q_Println(S_COLOR_YELLOW "R_LoadMDXM: missing animation file {} for mesh {}", mdxm->animName, mdxm->name);
        return false;
    }

    // the bones its surfaces name, its animation's (an old model's 72 renamed into the new skeleton's), checked at each
    // registration: the animation may come from another pk3 than the mesh the cache keeps
    const bool isAnOldModelFile = mdxm->numBones == 72 && strstr(mdxm->animName, "_humanoid");
    const int bonesNamed = isAnOldModelFile ? G2_OLD_HUMANOID_BONES_NAMED : mdxm->numBones;
    if (!G2_CheckMeshBones("R_LoadMDXM", mod_name, bonesNamed, R_GetModelByHandle(mdxm->animIndex)->mdxa->numBones, mdxm->animName)) {
        return false;
    }

    mod->numLods = mdxm->numLODs - 1; // copy this up to the model for ease of use - it wil get inced after this.

    if (bAlreadyFound) {
        return true; // All done. Stop, go no further, do not LittleLong(), do not pass Go...
    }

    surfInfo = (mdxmSurfHierarchy_t*)((byte*)mdxm + mdxm->ofsSurfHierarchy);
    for (i = 0; i < mdxm->numSurfaces; i++) {
        LL(surfInfo->numChildren);
        LL(surfInfo->parentIndex);

        Q_strlwr(surfInfo->name); // just in case
        if (std::string_view(surfInfo->name).ends_with("_off")) {
            surfInfo->name[strlen(surfInfo->name) - 4] = 0; // remove "_off" from name
        }

        // do all the children indexs
        for (j = 0; j < surfInfo->numChildren; j++) {
            LL(surfInfo->childIndexes[j]);
        }
        surfInfo->shaderIndex = 0;
        RE_RegisterModels_StoreShaderRequest(mod_name, &surfInfo->shader[0], &surfInfo->shaderIndex);

        // find the next surface
        surfInfo = (mdxmSurfHierarchy_t*)((byte*)surfInfo + G2_SurfaceInfoBytes(surfInfo));
    }

    // swap all the LOD's	(we need to do the middle part of this even for intel, because of shader reg and err-check)
    lod = (mdxmLOD_t*)((byte*)mdxm + mdxm->ofsLODs);
    for (l = 0; l < mdxm->numLODs; l++) {
        LL(lod->ofsEnd);
        // swap all the surfaces
        surf = (mdxmSurface_t*)((byte*)lod + sizeof(mdxmLOD_t) + (mdxm->numSurfaces * sizeof(mdxmLODSurfOffset_t)));
        for (i = 0; i < mdxm->numSurfaces; i++) {
            LL(surf->numTriangles);
            LL(surf->ofsTriangles);
            LL(surf->numVerts);
            LL(surf->ofsVerts);
            LL(surf->ofsEnd);
            LL(surf->ofsHeader);
            LL(surf->numBoneReferences);
            LL(surf->ofsBoneReferences);
            //			LL(surf->maxVertBoneWeights);

            // change to surface identifier
            surf->ident = std::to_underlying(surfaceType_t::SF_MDX);
            // register the shaders

            if (isAnOldModelFile) {
                int* boneRef = (int*)((byte*)surf + surf->ofsBoneReferences);
                for (j = 0; j < surf->numBoneReferences; j++) {
                    assert(boneRef[j] >= 0 && boneRef[j] < 72);
                    if (boneRef[j] >= 0 && boneRef[j] < 72) {
                        boneRef[j] = OldToNewRemapTable[boneRef[j]];
                    }
                    else {
                        boneRef[j] = 0;
                    }
                }
            }
            // find the next surface
            surf = (mdxmSurface_t*)((byte*)surf + surf->ofsEnd);
        }
        // find the next LOD
        lod = (mdxmLOD_t*)((byte*)lod + lod->ofsEnd);
    }
    // the triangles' trees of the surfaces the traces test, on the rest pose
    G2_BuildTriangleTrees(mdxm);
    return true;
}

/*
=================
R_LoadMDXA - load a Ghoul 2 animation file
=================
*/
bool R_LoadMDXA(model_t* mod, void* buffer, const char* mod_name, bool& bAlreadyCached)
{

    mdxaHeader_t *pinmodel, *mdxa;
    int version;
    int size;

    pinmodel = (mdxaHeader_t*)buffer;
    //
    // read some fields from the binary, but only LittleLong() them when we know this wasn't an already-cached model...
    //
    version = (pinmodel->version);
    size = (pinmodel->ofsEnd);

    if (!bAlreadyCached) {
        LL(version);
        LL(size);
    }

    if (version != MDXA_VERSION) {
        Q_Println(S_COLOR_YELLOW "R_LoadMDXA: {} has wrong version ({} should be {})", mod_name, version, MDXA_VERSION);
        return false;
    }

    mod->type = modtype_t::MOD_MDXA;
    mod->dataSize += size;

    bool bAlreadyFound = false;

    mdxa = mod->mdxa = (mdxaHeader_t*) // Hunk_Alloc( size );
        RE_RegisterModels_Malloc(size, buffer, mod_name, &bAlreadyFound, memtag::TAG_MODEL_GLA);

    assert(bAlreadyCached == bAlreadyFound); // I should probably eliminate 'bAlreadyFound', but wtf?

    if (!bAlreadyFound) {
        // horrible new hackery, if !bAlreadyFound then we've just done a tag-morph, so we need to set the
        //	bool reference passed into this function to true, to tell the caller NOT to do an ri.FS_Freefile since
        //	we've hijacked that memory block...
        //
        // Aaaargh. Kill me now...
        //
        bAlreadyCached = true;
        assert(mdxa == buffer);
        //		memcpy( mdxa, buffer, size );	// and don't do this now, since it's the same thing
        LL(mdxa->ident);
        LL(mdxa->version);
        LL(mdxa->numFrames);
        LL(mdxa->numBones);
        LL(mdxa->ofsFrames);
        LL(mdxa->ofsEnd);
    }

    if (mdxa->numFrames < 1) {
        Q_Println(S_COLOR_YELLOW "R_LoadMDXA: {} has no frames", mod_name);
        return false;
    }

    if (bAlreadyFound) {
        return true; // All done, stop here, do not LittleLong() etc. Do not pass go...
    }

    return true;
}
