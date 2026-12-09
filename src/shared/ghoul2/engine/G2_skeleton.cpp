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

// start the recursive hirearchial bone transform and lerp process for this model
void G2_CopyPose(CGhoul2Info& to, const CGhoul2Info& from)
{
    CBoneCache* const cache = to.mBoneCache;
    to = from;
    to.mBoneCache = cache;
    to.mTransformedVertsArray = nullptr; // skinned again at its first test
    to.mMeshFrameNum = 0;
#ifdef _G2_GORE
    to.mGoreSetTag = 0;
#endif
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

void G2_TransformGhoulBones(boneInfo_v& rootBoneList, mdxaBone_t& rootMatrix, CGhoul2Info& ghoul2, int time, bool smooth)
{
#ifdef G2_PERFORMANCE_ANALYSIS
    extern int G2PerformanceCounter_G2_TransformGhoulBones;
    G2PerformanceCounter_G2_TransformGhoulBones++;
#endif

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
    if (!ghoul2.mBoneCache) {
        ghoul2.mBoneCache = new CBoneCache(currentModel, aHeader);

#ifdef _FULL_G2_LEAK_CHECKING
        g_Ghoul2Allocations += sizeof(*ghoul2.mBoneCache);
#endif
    }
    ghoul2.mBoneCache->mod = currentModel;
    ghoul2.mBoneCache->header = aHeader;
    assert(ghoul2.mBoneCache->mBones.size() == (unsigned)aHeader->numBones);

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
