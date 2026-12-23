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

// G2_skeleton.cpp -- a Ghoul2 skeleton's engine side, the same in the three games' renderers, each compiling it against
// its own headers (ghoul2/G2_skeleton.h): the bones evaluated by Ghoul2's library, the overrides read through the
// library's view of them, a construction with the last one's inputs kept, an override's angles' matrix kept for the same
// inputs
#include <ghoul2/G2_skeleton.h>
#include <tr_local.h>

#include <bit>
#include <cstdint>
#include <cstring>
#include <optional>
#include <span>
#include <utility>

// nasty little matrix multiply going on here..
// out = in2 * in: Ghoul2's library's product (src/shared/ghoul2/skeleton.h), the bits of the scalar code before
void Multiply_3x4Matrix(mdxaBone_t* out, const mdxaBone_t* in2, const mdxaBone_t* in)
{
    *out = ghoul2::MultiplyBones(*in2, *in);
}

// a skeleton's animation as Ghoul2's library reads it, its file checked whole when it was read (ghoul2::CheckAnimationFile)
static ghoul2::Animation G2_Animation(const mdxaHeader_t* header)
{
    const std::uint8_t* const file = (const std::uint8_t*)header;
    return {.indices = std::span<const std::uint8_t>(file + header->ofsFrames, (size_t)header->numFrames * (size_t)header->numBones * ghoul2::BONE_INDEX_BYTES),
            .pool = std::span<const std::uint8_t>(file + header->ofsCompBonePool, (size_t)(header->ofsEnd - header->ofsCompBonePool)),
            .numBones = header->numBones,
            .numFrames = header->numFrames};
}

// a bone's matrix at a frame of the animation; a frame out of the animation reads its first, as the evaluation reads one
// (the ragdoll's settle frame is the game's)
void UnCompressBone(float mat[3][4], int iBoneIndex, const mdxaHeader_t* pMDXAHeader, int iFrame)
{
    const int frame = iFrame >= 0 && iFrame < pMDXAHeader->numFrames ? iFrame : 0;
    const mdxaBone_t bone = ghoul2::AnimationBone(G2_Animation(pMDXAHeader), frame, iBoneIndex);
    memcpy(mat, bone.matrix, sizeof(bone.matrix));
}

// a bone's override as Ghoul2's library reads it
static ghoul2::BoneOverride G2_OverrideView(const boneInfo_t& bone)
{
    ghoul2::BoneOverride view;
    view.flags = static_cast<ghoul2::OverrideFlags>(std::to_underlying(bone.flags & (boneFlags_t::BONE_ANGLES_TOTAL | boneFlags_t::BONE_ANIM_TOTAL)));
    view.startFrame = bone.startFrame;
    view.endFrame = bone.endFrame;
    view.startTime = bone.startTime;
    view.pauseTime = bone.pauseTime;
    if (bone.pauseTime != 0) { // the engines' 0: running
        view.flags = view.flags | ghoul2::OverrideFlags::AnimPaused;
    }
    view.animSpeed = bone.animSpeed;
    view.blendFrame = bone.blendFrame;
    view.blendLerpFrame = bone.blendLerpFrame;
    view.blendTime = bone.blendTime;
    view.blendStart = bone.blendStart;
    // the client draws with the matrix it lerps, the server evaluates the one it was given
    view.angles = HackadelicOnClient ? &bone.newMatrix : &bone.matrix;
    view.anglesBlendTime = bone.boneBlendTime;
    view.anglesBlendStart = bone.boneBlendStart;
    return view;
}

// whether the bone's animation still runs, its frames given; an animation neither looping nor frozen that has ended
// animates the bone no more (its flags cleared), its frames not given
bool G2_TimingModel(boneInfo_t& bone, int currentTime, int /*numFramesInFile*/, int& currentFrame, int& newFrame, float& lerp)
{
    if (const std::optional<ghoul2::AnimationFrames> timed = ghoul2::TimeAnimation(G2_OverrideView(bone), currentTime)) {
        currentFrame = timed->current;
        newFrame = timed->next;
        lerp = timed->lerp;
        return true;
    }
    bone.flags &= ~(boneFlags_t::BONE_ANIM_TOTAL);
    return false;
}

// the library's flags carry the engines' values
static_assert(std::cmp_equal(std::to_underlying(boneFlags_t::BONE_ANGLES_PREMULT), std::to_underlying(ghoul2::OverrideFlags::AnglesPreMultiply)));
static_assert(std::cmp_equal(std::to_underlying(boneFlags_t::BONE_ANGLES_POSTMULT), std::to_underlying(ghoul2::OverrideFlags::AnglesPostMultiply)));
static_assert(std::cmp_equal(std::to_underlying(boneFlags_t::BONE_ANGLES_REPLACE), std::to_underlying(ghoul2::OverrideFlags::AnglesReplace)));
static_assert(std::cmp_equal(std::to_underlying(boneFlags_t::BONE_ANIM_OVERRIDE), std::to_underlying(ghoul2::OverrideFlags::AnimOverride)));
static_assert(std::cmp_equal(std::to_underlying(boneFlags_t::BONE_ANIM_OVERRIDE_LOOP), std::to_underlying(ghoul2::OverrideFlags::AnimOverrideLoop)));
static_assert(std::cmp_equal(std::to_underlying(boneFlags_t::BONE_ANIM_OVERRIDE_FREEZE), std::to_underlying(ghoul2::OverrideFlags::AnimOverrideFreeze)));
static_assert(std::cmp_equal(std::to_underlying(boneFlags_t::BONE_ANIM_BLEND), std::to_underlying(ghoul2::OverrideFlags::AnimBlend)));

// the view's twelve members and its pointer, each compared in G2_SameOverride: a member added changes this size
static_assert(sizeof(ghoul2::BoneOverride) == 12 * 4 + sizeof(const mdxaBone_t*));

// a float's bits: -0 and +0 differ and a NaN equals itself, as the evaluation's results would
static std::uint32_t G2_Bits(float f)
{
    return std::bit_cast<std::uint32_t>(f);
}

// whether two matrices hold the same bits, their twelve floats compared where they lie, without a branch
static bool G2_SameMatrix(const mdxaBone_t& a, const mdxaBone_t& b)
{
    std::uint32_t different = 0;
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 4; j++) {
            different |= G2_Bits(a.matrix[i][j]) ^ G2_Bits(b.matrix[i][j]);
        }
    }
    return different == 0;
}

// whether a bone's evaluation reads the entry as it was kept: the same bits, member by member, so that the view stays in
// registers (written to memory a member at a time and read back by wider words, it would stall the processor); in each
// caller, which GCC left calling it at every bone evaluated
Q_ALWAYS_INLINE static bool G2_SameOverride(const SOverrideInputs& kept, const boneInfo_t& bone)
{
    const ghoul2::BoneOverride view = G2_OverrideView(bone);
    const ghoul2::BoneOverride& k = kept.view;
    return view.flags == k.flags && view.startFrame == k.startFrame && view.endFrame == k.endFrame && view.startTime == k.startTime &&
           view.pauseTime == k.pauseTime && G2_Bits(view.animSpeed) == G2_Bits(k.animSpeed) && G2_Bits(view.blendFrame) == G2_Bits(k.blendFrame) &&
           view.blendLerpFrame == k.blendLerpFrame && view.blendTime == k.blendTime && view.blendStart == k.blendStart && view.angles == k.angles &&
           view.anglesBlendTime == k.anglesBlendTime && view.anglesBlendStart == k.anglesBlendStart && G2_SameMatrix(*view.angles, kept.angles);
}

// whether a construction reads what the last one kept: the time, the root matrix, the model and its animation, and each
// entry of the overrides, its bone too (a list made again where another was may count its versions to the same)
static bool G2_SameConstruction(const CBoneCache::SConstruction& last, const boneInfo_v& boneList, const mdxaBone_t& rootMatrix, const CGhoul2Info& ghoul2,
                                int time)
{
    if (!last.valid || last.time != time || last.mod != ghoul2.currentModel || last.header != ghoul2.aHeader || last.generation != R_ModelGeneration() ||
        last.boneList != &boneList || last.boneListVersion != boneList.Version() || last.overrides.size() != boneList.size() ||
        !G2_SameMatrix(last.rootMatrix, rootMatrix)) {
        return false;
    }
    for (size_t i = 0; i < boneList.size(); i++) {
        if (last.overrides[i].boneNumber != boneList[i].boneNumber || !G2_SameOverride(last.overrides[i], boneList[i])) {
            return false;
        }
    }
    return true;
}

// a construction's inputs kept for the next, outside the client's drawing
static void G2_KeepConstruction(CBoneCache::SConstruction& last, const boneInfo_v& boneList, const mdxaBone_t& rootMatrix, const CGhoul2Info& ghoul2, int time)
{
    last.valid = !HackadelicOnClient;
    if (!last.valid) {
        return;
    }
    last.time = time;
    last.rootMatrix = rootMatrix;
    last.mod = ghoul2.currentModel;
    last.header = ghoul2.aHeader;
    last.generation = R_ModelGeneration();
    last.boneList = &boneList;
    last.boneListVersion = boneList.Version();
    last.overrides.resize(boneList.size());
    for (size_t i = 0; i < boneList.size(); i++) {
        last.overrides[i].boneNumber = boneList[i].boneNumber;
        last.overrides[i].view = G2_OverrideView(boneList[i]);
        last.overrides[i].angles = *last.overrides[i].view.angles;
    }
}

// a bone of the skeleton evaluated by Ghoul2's library (src/shared/ghoul2/skeleton.h), its override read as it is now
void G2_TransformBone(int child, CBoneCache& BC)
{
    SBoneCalc& TB = BC.mBones[child];
    boneInfo_v& boneList = *BC.rootBoneList;
    const int boneListIndex = G2_Find_Bone_In_List(boneList, child);
    boneInfo_t* const bone = boneListIndex != -1 ? &boneList[boneListIndex] : nullptr;

    // a bone evaluated with an override other than the one the last construction kept: its bones can no longer be kept
    CBoneCache::SConstruction& last = BC.mLastConstruction;
    if (last.valid && (boneList.Version() != last.boneListVersion || (bone && !G2_SameOverride(last.overrides[boneListIndex], *bone)))) {
        last.valid = false;
    }

    ghoul2::BoneOverride boneOverride;
    const mdxaSkelOffsets_t* offsets = (const mdxaSkelOffsets_t*)((const byte*)BC.header + sizeof(mdxaHeader_t));
    const mdxaSkel_t* skel = (const mdxaSkel_t*)((const byte*)BC.header + sizeof(mdxaHeader_t) + offsets->offsets[child]);
    ghoul2::BoneInputs inputs{.bone = child,
                              .time = BC.incomingTime,
                              .root = &BC.rootMatrix,
                              .basePose = &skel->BasePoseMat,
                              .basePoseInverse = &skel->BasePoseMatInv,
                              .blend = &BC.mBlends[child]};
    if (bone) {
        boneOverride = G2_OverrideView(*bone);
        inputs.override = &boneOverride;
    }
    const int parent = BC.mFinalBones[child].parent;
    inputs.parent = parent >= 0 ? &BC.mFinalBones[parent].boneMatrix : nullptr;
    inputs.parentBlend = parent >= 0 ? &BC.mBlends[parent] : nullptr;
    inputs.previous = &BC.mFinalBones[child].boneMatrix;
    const ghoul2::BoneResult result = ghoul2::EvaluateBone(inputs, G2_Animation(BC.header), TB);
    if (result.animationEnded) {
        bone->flags &= ~(boneFlags_t::BONE_ANIM_TOTAL);
    }
    BC.mFinalBones[child].boneMatrix = result.matrix;
}

void G2_CopyPose(CGhoul2Info& to, const CGhoul2Info& from)
{
    if (&to == &from) { // a model's pose onto itself: nothing changes
        return;
    }
    if (to.mGoreSetTag) { // the model's own marks, which the pose's copy does not keep
        DeleteGoreSet(to.mGoreSetTag);
        to.mGoreSetTag = 0;
    }
    CBoneCache* const cache = to.mBoneCache;
    to = from;
    to.mBoneCache = cache;
    to.mTransformedVertsArray = nullptr; // skinned again at its first test
    to.mMeshFrameNum = 0;
    to.mGoreSetTag = 0;
    if (!from.mBoneCache) {
        if (to.mBoneCache) {
            to.mBoneCache->mLastConstruction.valid = false;
        }
        return;
    }
    if (to.mBoneCache) {
        *to.mBoneCache = *from.mBoneCache;
    }
    else {
        to.mBoneCache = new CBoneCache(*from.mBoneCache);
    }
    to.mBoneCache->rootBoneList = &to.mBlist;
    CBoneCache::SConstruction& last = to.mBoneCache->mLastConstruction;
    last.valid = last.valid && last.boneList == &from.mBlist && last.boneListVersion == from.mBlist.Version();
    last.boneList = &to.mBlist;
    last.boneListVersion = to.mBlist.Version();
}

// start the recursive hirearchial bone transform and lerp process for this model
void G2_TransformGhoulBones(boneInfo_v& rootBoneList, mdxaBone_t& rootMatrix, CGhoul2Info& ghoul2, int time, bool smooth)
{

    /*
    model_t			*currentModel;
    model_t			*animModel;
    mdxaHeader_t	*aHeader;

    //currentModel = R_GetModelByHandle(RE_RegisterModel(ghoul2.mFileName));
    currentModel = R_GetModelByHandle(ghoul2.mModel);
    assert(currentModel);
    assert(currentModel->mdxm);

    animModel =  R_GetModelByHandle(currentModel->mdxm->animIndex);
    assert(animModel);
    aHeader = animModel->mdxa;
    assert(aHeader);
    */
    const model_s* currentModel = ghoul2.currentModel;
    const mdxaHeader_t* aHeader = ghoul2.aHeader;

    assert(ghoul2.aHeader);
    assert(ghoul2.currentModel);
    if (!aHeader->numBones) {
        assert(0); // this would be strange
        return;
    }
    // a cache of another skeleton made again (a pose copied onto another model from a model without one leaves the
    // model's own: its bones' tables the old skeleton's)
    if (ghoul2.mBoneCache && ghoul2.mBoneCache->mBones.size() != static_cast<size_t>(aHeader->numBones)) {
        RemoveBoneCache(ghoul2.mBoneCache);
        ghoul2.mBoneCache = nullptr;
    }
    if (!ghoul2.mBoneCache) {
        ghoul2.mBoneCache = new CBoneCache(currentModel, aHeader);
    }
    ghoul2.mBoneCache->mod = currentModel;
    ghoul2.mBoneCache->header = aHeader;

    ghoul2.mBoneCache->mSmoothingActive = false;
    G2_BoneSmoothing(*ghoul2.mBoneCache, ghoul2, rootBoneList, time, smooth);

    // a construction with the last one's inputs keeps the bones evaluated since: evaluated again, they would give the same
    // bits (the client's drawing evaluates them again, its smoothing untouched)
    CBoneCache::SConstruction& last = ghoul2.mBoneCache->mLastConstruction;
    if (!HackadelicOnClient && G2_SameConstruction(last, rootBoneList, rootMatrix, ghoul2, time)) {
        return;
    }

    ghoul2.mBoneCache->mCurrentTouch++;

    // rww - RAGDOLL_BEGIN
    if (HackadelicOnClient) {
        ghoul2.mBoneCache->mLastLastTouch = ghoul2.mBoneCache->mCurrentTouch;
        ghoul2.mBoneCache->mCurrentTouchRender = ghoul2.mBoneCache->mCurrentTouch;
    }
    else {
        ghoul2.mBoneCache->mCurrentTouchRender = 0;
    }
    // rww - RAGDOLL_END

    ghoul2.mBoneCache->frameSize = 0; // can be deleted in new G2 format	//(size_t)( &((mdxaFrame_t *)0)->boneIndexes[ ghoul2.aHeader->numBones ] );

    ghoul2.mBoneCache->rootBoneList = &rootBoneList;
    ghoul2.mBoneCache->rootMatrix = rootMatrix;
    ghoul2.mBoneCache->incomingTime = time;

    SBoneCalc& TB = ghoul2.mBoneCache->Root();
    TB.newFrame = 0;
    TB.currentFrame = 0;
    TB.backlerp = 0.0f;
    TB.blendFrame = 0;
    TB.blendOldFrame = 0;
    TB.blendMode = false;
    TB.blendLerp = 0;

    G2_KeepConstruction(last, rootBoneList, rootMatrix, ghoul2, time);
}

void G2_Generate_Matrix_If_Changed(const model_s* mod, const mdxaHeader_t* skeleton, boneInfo_v& blist, int index, const float* angles, boneFlags_t flags,
                                   orientations_t up, orientations_t left, orientations_t forward)
{
    boneInfo_t& bone = blist[index];
    G2AnglesInputs& last = bone.anglesInputs;
    const bool same = last.valid && !memcmp(last.angles, angles, sizeof(last.angles)) && last.flags == flags && last.up == up && last.left == left &&
                      last.forward == forward && last.boneNumber == bone.boneNumber && last.skeleton == skeleton && last.generation == R_ModelGeneration() &&
                      !memcmp(&last.matrix, &bone.matrix, sizeof(mdxaBone_t));
    if (same) {
        memcpy(&bone.newMatrix, &bone.matrix, sizeof(mdxaBone_t)); // what G2_Generate_Matrix ends with
        return;
    }
    G2_Generate_Matrix(mod, blist, index, angles, flags, up, left, forward);
    memcpy(last.angles, angles, sizeof(last.angles));
    last.flags = flags;
    last.up = up;
    last.left = left;
    last.forward = forward;
    last.boneNumber = bone.boneNumber;
    last.skeleton = skeleton;
    last.generation = R_ModelGeneration();
    last.matrix = bone.matrix;
    last.valid = true;
}

//=====================================================================================================================
// a skeleton's construction for a time and its readings: the bones' matrices, a bolt's, the ragdoll's

bool HackadelicOnClient = false; // means this is a render traversal

extern cvar_t* r_Ghoul2AnimSmooth;

const static mdxaBone_t identityMatrix = {{{0.0f, -1.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}}};

// I hate doing this, but this is the simplest way to get this into the routines it needs to be
mdxaBone_t worldMatrix;
mdxaBone_t worldMatrixInv;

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
    Multiply_3x4Matrix(&bolt, &boneCache.Eval(boneNum), &skel->BasePoseMat); // DEST FIRST ARG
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
// basically construct a seperate skeleton with full hierarchy to store a matrix
// off which will give us the desired settling position given the frame in the skeleton
// that should be used -rww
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
        bListIndex = G2_Find_Bone(&ghoul2, ghoul2.mBlist, skel->name);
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
            parentBlistIndex = G2_Find_Bone(&ghoul2, ghoul2.mBlist, pskel->name);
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

// the client's smoothing of a skeleton it draws (r_Ghoul2AnimSmooth), set at the skeleton's construction: the drawing's
// only, so that a bolt asked outside the drawing is at the pose of the time asked, not at the bones last drawn
// smoothed
void G2_BoneSmoothing(CBoneCache& cache, const CGhoul2Info& ghoul2, const boneInfo_v& rootBoneList, int time, bool smooth)
{
    // master smoothing control: the setting read by the drawing only (a renderer that never draws never reads it)
    float val = 0.0f;
    if (HackadelicOnClient && smooth) {
        val = r_Ghoul2AnimSmooth->value;
    }
    if (val > 0.0f && val < 1.0f) {
        cache.mLastTouch = cache.mLastLastTouch;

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

        cache.mSmoothFactor = val;
        cache.mSmoothingActive = true;
    }
    else {
        cache.mSmoothFactor = 1.0f;
    }
}

constexpr int MDX_TAG_ORIGIN = 2;

// the models in their skeletons' construction order, each after the model it is bolted to; the models bolted in a loop
// come last, as models without a parent, so that every model is built
// returns the instance's count of models, read once (an instance's size asks its table through two virtual calls)
int G2_Sort_Models(CGhoul2Info_v& ghoul2, int* const modelList, int* const modelCount)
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

// We've come across a surface that's designated as a bolt surface, process it and put it in the appropriate bolt place
void G2_ProcessSurfaceBolt2(CBoneCache& boneCache, const mdxmSurface_t* surface, int boltNum, boltInfo_v& boltList, const model_t* mod, mdxaBone_t& retMatrix)
{
    mdxmVertex_t* v;
    matrix3_t axes, sides;
    float pTri[3][3], d;
    int j, k;

    // the model's tag surface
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

            const mdxaBone_t& bone = boneCache.Eval(piBoneReferences[iBoneIndex]);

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
    // a bolt a model's link or new origin names beyond the model's bolts: none
    if (boltNum < 0 || boltNum >= (int)boltList.size()) {
        retMatrix = identityMatrix;
        return;
    }
    if (boltList[boltNum].boneNumber >= 0) {
        mdxaSkel_t* skel;
        mdxaSkelOffsets_t* offsets;
        offsets = (mdxaSkelOffsets_t*)((byte*)boneCache.header + sizeof(mdxaHeader_t));
        skel = (mdxaSkel_t*)((byte*)boneCache.header + sizeof(mdxaHeader_t) + offsets->offsets[boltList[boltNum].boneNumber]);
        // the exact bone, in the drawing too, as a surface tag's: a model bolted to it is smoothed by its own skeleton,
        // which then follows its parent's drawn bone (the same factor), and its bones are exact outside the drawing
        Multiply_3x4Matrix(&retMatrix, &boneCache.Eval(boltList[boltNum].boneNumber), &skel->BasePoseMat);
    }
    else if (boltList[boltNum].surfaceNumber >= 0) {
        const mdxmSurface_t* surface = (mdxmSurface_t*)G2_FindSurface(boneCache.mod, boltList[boltNum].surfaceNumber, 0);
        // the bolt's triangle its surface's first three vertices: a surface of fewer (a mod's file) gives none
        if (surface && surface->numVerts >= 3) {
            G2_ProcessSurfaceBolt2(boneCache, surface, boltNum, boltList, (model_t*)boneCache.mod, retMatrix);
        }
        else {
            retMatrix = identityMatrix;
        }
    }
    else {
        // we have a bolt without a bone or surface, not a huge problem but we ought to at least clear the bolt matrix
        retMatrix = identityMatrix;
    }
}

void RootMatrix(CGhoul2Info_v& ghoul2, int time, const vec3_t scale, mdxaBone_t& retMatrix)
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

bool G2_NeedsRecalc(CGhoul2Info* ghlInfo, int frameNum)
{
    G2_SetupModelPointers(ghlInfo);
    // a cache whose bone list is not the model's own was set up before the model's record moved (a model added to the
    // instance grows its vector): its bones, evaluated on demand, would read the list of before, freed; so would they
    // the animation's file of before a restart of the renderer whose library stayed loaded
    if (ghlInfo->mSkelFrameNum != frameNum || !ghlInfo->mBoneCache || ghlInfo->mBoneCache->mod != ghlInfo->currentModel ||
        ghlInfo->mBoneCache->header != ghlInfo->aHeader || ghlInfo->mBoneCache->rootBoneList != &ghlInfo->mBlist) {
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

    int modelList[G2_MAX_INSTANCE_MODELS];
    assert(ghoul2.size() <= G2_MAX_INSTANCE_MODELS);

    if (checkForNewOrigin) {
        RootMatrix(ghoul2, frameNum, scale, rootMatrix);
    }
    else {
        rootMatrix = identityMatrix;
    }

    const int models = G2_Sort_Models(ghoul2, modelList, &modelCount);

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
