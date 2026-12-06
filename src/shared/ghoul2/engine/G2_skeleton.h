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

// G2_skeleton.h -- a Ghoul2 skeleton's engine side, the same in the three games' renderers (G2_skeleton.cpp): the bones
// evaluated when first asked in a pose (CBoneCache) by Ghoul2's library (src/shared/ghoul2/skeleton.h), a construction
// with the last one's inputs kept, an override's angles' matrix computed again only when its inputs change. Each tree's
// ghoul2/G2_skeleton.h includes this file after its own Ghoul2 types; what differs between the trees is a function of the
// same name in each renderer (G2_BoneSmoothing, G2_Generate_Matrix, G2_Find_Bone_In_List, R_ModelGeneration)
#pragma once

#include <shared/ghoul2/skeleton.h>

#include <cstring>
#include <vector>

// a render traversal (the client's drawing), each renderer's tr_ghoul2.cpp's
extern bool HackadelicOnClient;

class CTransformBone {
public:
    int touch; // for minimal recalculation
    // rww - RAGDOLL_BEGIN
    int touchRender;
    // rww - RAGDOLL_END
    mdxaBone_t boneMatrix; // final matrix
    int parent;            // only set once

    CTransformBone()
    {
        touch = 0;
        // rww - RAGDOLL_BEGIN
        touchRender = 0;
        // rww - RAGDOLL_END
    }
};

// a bone's frames of animation and blend, the library's
using SBoneCalc = ghoul2::BoneFrames;

// an entry of a model's overrides as a bone's evaluation reads it (G2_OverrideView), its bone and its angles' matrix copied
struct SOverrideInputs {
    int boneNumber;
    ghoul2::BoneOverride view;
    mdxaBone_t angles;
};

void Multiply_3x4Matrix(mdxaBone_t* out, const mdxaBone_t* in2, const mdxaBone_t* in);

class CBoneCache;
void G2_TransformBone(int index, CBoneCache& CB);

class CBoneCache {
    void SetRenderMatrix(CTransformBone* bone) {}

    void EvalLow(int index)
    {
        assert(index >= 0 && index < (int)mBones.size());
        if (mFinalBones[index].touch != mCurrentTouch) {
            // need to evaluate the bone
            assert((mFinalBones[index].parent >= 0 && mFinalBones[index].parent < (int)mFinalBones.size()) || (index == 0 && mFinalBones[index].parent == -1));
            if (mFinalBones[index].parent >= 0) {
                EvalLow(mFinalBones[index].parent); // make sure parent is evaluated
                SBoneCalc& par = mBones[mFinalBones[index].parent];
                mBones[index].newFrame = par.newFrame;
                mBones[index].currentFrame = par.currentFrame;
                mBones[index].backlerp = par.backlerp;
                mBones[index].blendFrame = par.blendFrame;
                mBones[index].blendOldFrame = par.blendOldFrame;
                mBones[index].blendMode = par.blendMode;
                mBones[index].blendLerp = par.blendLerp;
                mBones[index].blendStart = par.blendStart;
            }
            G2_TransformBone(index, *this);
            mFinalBones[index].touch = mCurrentTouch;
        }
    }
    // rww - RAGDOLL_BEGIN
    void SmoothLow(int index)
    {
        if (mSmoothBones[index].touch == mLastTouch) {
            int i;
            float* oldM = &mSmoothBones[index].boneMatrix.matrix[0][0];
            float* newM = &mFinalBones[index].boneMatrix.matrix[0][0];
#if 0 // this is just too slow. I need a better way.
			static float smoothFactor;

			smoothFactor = mSmoothFactor;

			//Special rag smoothing -rww
			if (smoothFactor < 0)
			{ //I need a faster way to do this but I do not want to store more in the bonecache
				static int blistIndex;
				assert(mod);
				assert(rootBoneList);
				blistIndex = G2_Find_Bone_ByNum(mod, *rootBoneList, index);

				assert(blistIndex != -1);

				boneInfo_t &bone = (*rootBoneList)[blistIndex];

				if (bone.flags & boneFlags_t::BONE_ANGLES_RAGDOLL)
				{
					if ((bone.RagFlags & (0x00008)) || //pelvis
                        (bone.RagFlags & (0x00004))) //model_root
					{ //pelvis and root do not smooth much
						smoothFactor = 0.2f;
					}
					else if (bone.solidCount > 4)
					{ //if stuck in solid a lot then snap out quickly
						smoothFactor = 0.1f;
					}
					else
					{ //otherwise smooth a bunch
						smoothFactor = 0.8f;
					}
				}
				else
				{ //not a rag bone
					smoothFactor = 0.3f;
				}
			}
#endif

            for (i = 0; i < 12; i++, oldM++, newM++) {
                *oldM = mSmoothFactor * (*oldM - *newM) + *newM;
            }
        }
        else {
            memcpy(&mSmoothBones[index].boneMatrix, &mFinalBones[index].boneMatrix, sizeof(mdxaBone_t));
        }
        mdxaSkelOffsets_t* offsets = (mdxaSkelOffsets_t*)((byte*)header + sizeof(mdxaHeader_t));
        mdxaSkel_t* skel = (mdxaSkel_t*)((byte*)header + sizeof(mdxaHeader_t) + offsets->offsets[index]);
        mdxaBone_t tempMatrix;
        Multiply_3x4Matrix(&tempMatrix, &mSmoothBones[index].boneMatrix, &skel->BasePoseMat);
        float maxl;
        maxl = VectorLength(&skel->BasePoseMat.matrix[0][0]);
        VectorNormalize(&tempMatrix.matrix[0][0]);
        VectorNormalize(&tempMatrix.matrix[1][0]);
        VectorNormalize(&tempMatrix.matrix[2][0]);

        VectorScale(&tempMatrix.matrix[0][0], maxl, &tempMatrix.matrix[0][0]);
        VectorScale(&tempMatrix.matrix[1][0], maxl, &tempMatrix.matrix[1][0]);
        VectorScale(&tempMatrix.matrix[2][0], maxl, &tempMatrix.matrix[2][0]);
        Multiply_3x4Matrix(&mSmoothBones[index].boneMatrix, &tempMatrix, &skel->BasePoseMatInv);
        mSmoothBones[index].touch = mCurrentTouch;
#ifdef _DEBUG
        for (int i = 0; i < 3; i++) {
            for (int j = 0; j < 4; j++) {
                assert(!Q_isnan(mSmoothBones[index].boneMatrix.matrix[i][j]));
            }
        }
#endif // _DEBUG
    }
    // rww - RAGDOLL_END
public:
    int frameSize;
    const mdxaHeader_t* header;
    const model_s* mod;

    // these are split for better cpu cache behavior
    std::vector<SBoneCalc> mBones;
    std::vector<CTransformBone> mFinalBones;
    std::vector<ghoul2::BlendPoses> mBlends; // each bone's poses during its blends (ghoul2::EvaluateBone)

    std::vector<CTransformBone> mSmoothBones; // for render smoothing
    // vector<mdxaSkel_t *>   mSkels;

    boneInfo_v* rootBoneList;
    mdxaBone_t rootMatrix;
    int incomingTime;

    // the inputs of the last construction outside the client's drawing (G2_TransformGhoulBones): a construction with the
    // same inputs keeps the bones evaluated since, as long as each of them read its override as it was kept
    struct SConstruction {
        bool valid = false;
        int time = 0;
        mdxaBone_t rootMatrix = {};
        const model_s* mod = nullptr;
        const mdxaHeader_t* header = nullptr;
        int generation = 0;
        const boneInfo_v* boneList = nullptr;
        unsigned long long boneListVersion = 0;
        std::vector<SOverrideInputs> overrides; // the list's entries, in its order
    } mLastConstruction;

    int mCurrentTouch;
    // rww - RAGDOLL_BEGIN
    int mCurrentTouchRender;
    int mLastTouch;
    int mLastLastTouch;
    // rww - RAGDOLL_END

    // for render smoothing
    bool mSmoothingActive;
    bool mUnsquash;
    float mSmoothFactor;

    CBoneCache(const model_s* amod, const mdxaHeader_t* aheader) : header(aheader), mod(amod)
    {
        assert(amod);
        assert(aheader);
        mSmoothingActive = false;
        mUnsquash = false;
        mSmoothFactor = 0.0f;

        int numBones = header->numBones;
        mBones.resize(numBones);
        mFinalBones.resize(numBones);
        mBlends.resize(numBones);
        mSmoothBones.resize(numBones);
        //		mSkels.resize(numBones);
        // rww - removed mSkels
        mdxaSkelOffsets_t* offsets;
        mdxaSkel_t* skel;
        offsets = (mdxaSkelOffsets_t*)((byte*)header + sizeof(mdxaHeader_t));

        int i;
        for (i = 0; i < numBones; i++) {
            skel = (mdxaSkel_t*)((byte*)header + sizeof(mdxaHeader_t) + offsets->offsets[i]);
            // mSkels[i]=skel;
            // ditto
            mFinalBones[i].parent = skel->parent;
        }
        mCurrentTouch = 3;
        // rww - RAGDOLL_BEGIN
        mLastTouch = 2;
        mLastLastTouch = 1;
        // rww - RAGDOLL_END
    }

    SBoneCalc& Root()
    {
        assert(mBones.size());
        return mBones[0];
    }
    const mdxaBone_t& EvalUnsmooth(int index)
    {
        EvalLow(index);
        if (mSmoothingActive && mSmoothBones[index].touch) {
            return mSmoothBones[index].boneMatrix;
        }
        return mFinalBones[index].boneMatrix;
    }
    const mdxaBone_t& Eval(int index)
    {
        /*
        bool wasEval=EvalLow(index);
        if (mSmoothingActive)
        {
            if (mSmoothBones[index].touch!=incomingTime||wasEval)
            {
                float dif=float(incomingTime)-float(mSmoothBones[index].touch);
                if (mSmoothBones[index].touch&&dif<300.0f)
                {

                    if (dif<16.0f)  // 60 fps
                    {
                        dif=16.0f;
                    }
                    if (dif>100.0f) // 10 fps
                    {
                        dif=100.0f;
                    }
                    float f=1.0f-Q_powf(1.0f-mSmoothFactor,16.0f/dif);

                    int i;
                    float *oldM=&mSmoothBones[index].boneMatrix.matrix[0][0];
                    float *newM=&mFinalBones[index].boneMatrix.matrix[0][0];
                    for (i=0;i<12;i++,oldM++,newM++)
                    {
                        *oldM=f*(*oldM-*newM)+*newM;
                    }
                    if (mUnsquash)
                    {
                        mdxaBone_t tempMatrix;
                        Multiply_3x4Matrix(&tempMatrix,&mSmoothBones[index].boneMatrix, &mSkels[index]->BasePoseMat);
                        float maxl;
                        maxl=VectorLength(&mSkels[index]->BasePoseMat.matrix[0][0]);
                        VectorNormalize(&tempMatrix.matrix[0][0]);
                        VectorNormalize(&tempMatrix.matrix[1][0]);
                        VectorNormalize(&tempMatrix.matrix[2][0]);

                        VectorScale(&tempMatrix.matrix[0][0],maxl,&tempMatrix.matrix[0][0]);
                        VectorScale(&tempMatrix.matrix[1][0],maxl,&tempMatrix.matrix[1][0]);
                        VectorScale(&tempMatrix.matrix[2][0],maxl,&tempMatrix.matrix[2][0]);
                        Multiply_3x4Matrix(&mSmoothBones[index].boneMatrix,&tempMatrix,&mSkels[index]->BasePoseMatInv);
                    }
                }
                else
                {
                    memcpy(&mSmoothBones[index].boneMatrix,&mFinalBones[index].boneMatrix,sizeof(mdxaBone_t));
                }
                mSmoothBones[index].touch=incomingTime;
            }
            return mSmoothBones[index].boneMatrix;
        }
        return mFinalBones[index].boneMatrix;
        */

        // Hey, this is what sof2 does. Let's try it out.
        assert(index >= 0 && index < (int)mBones.size());
        if (mFinalBones[index].touch != mCurrentTouch) {
            EvalLow(index);
        }
        return mFinalBones[index].boneMatrix;
    }
    // rww - RAGDOLL_BEGIN
    const inline mdxaBone_t& EvalRender(int index)
    {
        assert(index >= 0 && index < (int)mBones.size());
        if (mFinalBones[index].touch != mCurrentTouch) {
            mFinalBones[index].touchRender = mCurrentTouchRender;
            EvalLow(index);
        }
        if (mSmoothingActive) {
            if (mSmoothBones[index].touch != mCurrentTouch) {
                SmoothLow(index);
            }
            return mSmoothBones[index].boneMatrix;
        }
        return mFinalBones[index].boneMatrix;
    }
    // rww - RAGDOLL_END
    // rww - RAGDOLL_BEGIN
    bool WasRendered(int index)
    {
        assert(index >= 0 && index < (int)mBones.size());
        return mFinalBones[index].touchRender == mCurrentTouchRender;
    }
    int GetParent(int index)
    {
        if (index == 0) {
            return -1;
        }
        assert(index >= 0 && index < (int)mBones.size());
        return mFinalBones[index].parent;
    }
    // rww - RAGDOLL_END
};

// a bone's matrix at a frame of the animation
void UnCompressBone(float mat[3][4], int iBoneIndex, const mdxaHeader_t* pMDXAHeader, int iFrame);

// whether the bone's animation still runs, its frames given; an animation neither looping nor frozen that has ended
// animates the bone no more (its flags cleared), its frames not given
bool G2_TimingModel(boneInfo_t& bone, int currentTime, int numFramesInFile, int& currentFrame, int& newFrame, float& lerp);

// a model's skeleton constructed for a time and a root matrix: its bones evaluated when first asked
void G2_TransformGhoulBones(boneInfo_v& rootBoneList, mdxaBone_t& rootMatrix, CGhoul2Info& ghoul2, int time, bool smooth = true);

// an override's angles' matrix (G2_Generate_Matrix), computed again only when its inputs, or the matrix itself, have
// changed since it was last computed: the same inputs give the same bits
void G2_Generate_Matrix_If_Changed(const model_s* mod, const mdxaHeader_t* skeleton, boneInfo_v& blist, int index, const float* angles, boneFlags_t flags,
                                   Eorientations up, Eorientations left, Eorientations forward);

// each renderer's own: the client's smoothing of a skeleton drawn, set at its construction (tr_ghoul2.cpp)
void G2_BoneSmoothing(CBoneCache& cache, const CGhoul2Info& ghoul2, const boneInfo_v& rootBoneList, int time, bool smooth);

// whether the model's skeleton was smoothed over the frames at its last construction: its bones then depend on the
// constructions before, not only on its inputs
inline bool G2_BoneCacheSmoothing(const CGhoul2Info& ghoul2)
{
    return ghoul2.mBoneCache != nullptr && ghoul2.mBoneCache->mSmoothingActive;
}

// each tree's own (G2_bones.cpp)
void G2_Generate_Matrix(const model_s* mod, boneInfo_v& blist, int index, const float* angles, boneFlags_t flags, const Eorientations up,
                        const Eorientations left, const Eorientations forward);
