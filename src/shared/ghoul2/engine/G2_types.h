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

// G2_types.h -- the Ghoul2 instances and their models' records, one definition for the three games: each tree's
// ghoul2_shared.h includes it once its q_shared.h has given qhandle_t and MAX_QPATH. The single player's saved games
// of the records: ojk_saved_game_class_archivers.h
#pragma once

#include <cassert>
#include <cstdint>
#include <vector>

#include <shared/qcommon/q_collision_record.h>
#include <shared/qcommon/q_ghoul2flags.h>
#include <shared/qcommon/q_math.h>
#include <shared/rd-common/mdx_format.h>

// the instances the renderer holds at most, and the bits of a handle that name one (the rest count its reuses): a game
// past it stops (ERR_FATAL)
inline constexpr int MAX_G2_MODELS = 1024;
inline constexpr int G2_MODEL_BITS = 10;
inline constexpr int G2_INDEX_MASK = MAX_G2_MODELS - 1;
static_assert(MAX_G2_MODELS == 1 << G2_MODEL_BITS);
// the models an instance holds at most, its first and those added to it (G2API_InitGhoul2Model, the multiplayer's
// G2API_CopySpecificG2Model): the skeletons' construction lists them in 32 entries on the stack (G2_Sort_Models)
inline constexpr int G2_MAX_INSTANCE_MODELS = 8;

//===================================================================
//
//   G H O U L  I I  D E F I N E S
//
// we save the whole surfaceInfo_t struct
struct surfaceInfo_t {
    g2SurfaceFlags_t offFlags; // what the flags are for this model
    int surface;           // index into array held inside the model definition of pointers to the actual surface data loaded in - used by both client and game
    float genBarycentricJ; // point 0 barycentric coors
    float genBarycentricI; // point 1 barycentric coors - point 2 is 1 - point0 - point1
    int genPolySurfaceIndex; // used to point back to the original surface and poly if this is a generated surface
    int genLod;              // used to determine original lod of original surface and poly hit location

    surfaceInfo_t() : offFlags(g2SurfaceFlags_t::G2SURFACEFLAG_NONE), surface(0), genBarycentricJ(0), genBarycentricI(0), genPolySurfaceIndex(0), genLod(0) {}
};

#include <shared/ghoul2/engine/G2_bone_list.h>

// we save the whole structure here.
struct boneInfo_t {
    int boneNumber{};    // what bone are we overriding?
    mdxaBone_t matrix{}; // details of bone angle overrides - some are pre-done on the server, some in ghoul2
    boneFlags_t flags{}; // flags for override
    int startFrame{};    // start frame for animation
    int endFrame{};      // end frame for animation NOTE anim actually ends on endFrame+1
    int startTime{};     // time we started this animation
    int pauseTime{};     // time we paused this animation - 0 if not paused
    float animSpeed{};  // speed at which this anim runs. 1.0f means full speed of animation incoming - ie if anim is 20hrtz, we run at 20hrts. If 5hrts, we run
                        // at 5 hrts
    float blendFrame{}; // frame PLUS LERP value to blend from
    int blendLerpFrame{};   // frame to lerp the blend frame with.
    int blendTime{};        // Duration time for blending - used to calc amount each frame of new anim is blended with last frame of the last anim
    int blendStart{};       // Time when blending starts - not necessarily the same as startTime since we might start half way through an anim
    int boneBlendTime{};    // time for duration of bone angle blend with normal animation
    int boneBlendStart{};   // time bone angle blend with normal animation began
    mdxaBone_t newMatrix{}; // This is the lerped matrix that Ghoul2 uses on the client side - does not go across the network

    // rww - RAGDOLL_BEGIN
    int lastTimeUpdated{}; // if non-zero this is all intialized
    int lastContents{};
    vec3_t lastPosition{};
    vec3_t velocityEffector{};
    vec3_t lastAngles{};
    vec3_t minAngles{};
    vec3_t maxAngles{};
    vec3_t currentAngles{};
    vec3_t anglesOffset{};
    vec3_t positionOffset{};
    float radius{};
    float weight{}; // current radius cubed
    int ragIndex{};
    vec3_t velocityRoot{}; // I am really tired of recomiling the whole game to add a param here
    int ragStartTime{};
    int firstTime{};
    int firstCollisionTime{};
    int restTime{};
    ragBoneFlags_t RagFlags{};
    int DependentRagIndexMask{};
    mdxaBone_t originalTrueBoneMatrix{};
    mdxaBone_t parentTrueBoneMatrix{};         // figure I will need this sooner or later
    mdxaBone_t parentOriginalTrueBoneMatrix{}; // figure I will need this sooner or later
    vec3_t originalOrigin{};
    vec3_t originalAngles{};
    vec3_t lastShotDir{};
    mdxaBone_t* basepose{};
    mdxaBone_t* baseposeInv{};
    mdxaBone_t* baseposeParent{};
    mdxaBone_t* baseposeInvParent{};
    int parentRawBoneIndex{};
    mdxaBone_t ragOverrideMatrix{}; // figure I will need this sooner or later

    mdxaBone_t extraMatrix{}; // figure I will need this sooner or later
    vec3_t extraVec1{};       // I am really tired of recomiling the whole game to add a param here
    float extraFloat1{};
    int extraInt1{};

    vec3_t ikPosition{};
    float ikSpeed{};

    // new ragdoll stuff -rww
    vec3_t epVelocity{};   // velocity factor, can be set, and is also maintained by physics based on gravity, mass, etc.
    float epGravFactor{};  // gravity factor maintained by bone physics
    int solidCount{};      // incremented every time we try to move and are in solid - if we get out of solid, it is reset to 0
    bool physicsSettled{}; // true when the bone is on ground and finished bouncing, etc. but may still be pushed into solid by other bones
    bool snapped{};        // the bone is broken out of standard constraints

    int parentBoneIndex{};

    float offsetRotation{};

    // user api overrides
    float overGradSpeed{};

    vec3_t overGoalSpot{};
    bool hasOverGoal{};

    mdxaBone_t animFrameMatrix{}; // matrix for the bone in the desired settling pose -rww
    int hasAnimFrameMatrix{};

    int airTime{}; // base is in air, be more quick and sensitive about collisions
    // rww - RAGDOLL_END

    G2AnglesInputs anglesInputs{}; // not saved: a game loaded computes its matrices again

    boneInfo_t()
        : boneNumber(-1), flags(boneFlags_t::BONE_NONE), startFrame(0), endFrame(0), startTime(0), pauseTime(0), animSpeed(0), blendFrame(0), blendLerpFrame(0),
          blendTime(0), blendStart(0), boneBlendTime(0), boneBlendStart(0), RagFlags(ragBoneFlags_t::RAG_NONE)
    {
    }
};
// we save from top to boltUsed here.
struct boltInfo_t {
    int boneNumber;               // bone number bolt attaches to
    int surfaceNumber;            // surface number bolt attaches to
    g2SurfaceFlags_t surfaceType; // if we attach to a surface, this tells us if it is an original surface or a generated one - doesn't go across the network
    int boltUsed;                 // nor does this
    boltInfo_t() : boneNumber(-1), surfaceNumber(-1), surfaceType(g2SurfaceFlags_t::G2SURFACEFLAG_NONE), boltUsed(0) {}
};

typedef std::vector<surfaceInfo_t> surfaceInfo_v;
using boneInfo_v = G2BoneList<boneInfo_t>;
typedef std::vector<boltInfo_t> boltInfo_v;

class CBoneCache;
struct model_s;

// NOTE order in here matters. We save out from mModelindex to mFlags, but not the STL vectors that are at the top or the bottom.
class CGhoul2Info {
public:
    surfaceInfo_v mSlist;
    boltInfo_v mBltlist;
    boneInfo_v mBlist;
    // save from here
    int mModelindex;
    int animModelIndexOffset; // the level's humanoid animation, after the model's own (the single player's G2API_SetAnimIndex)
    qhandle_t mCustomShader;
    qhandle_t mCustomSkin;
    int mModelBoltLink;
    int mSurfaceRoot;
    int mLodBias;
    int mNewOrigin; // this contains the bolt index of the new origin for this model
#ifdef _G2_GORE
    int mGoreSetTag;
#endif
    qhandle_t mModel; // this and the next entries do NOT go across the network. They are for gameside access ONLY
    char mFileName[MAX_QPATH];
    int mAnimFrameDefault;
    int mSkelFrameNum;
    int mMeshFrameNum;
    ghoul2Flags_t mFlags;             // used for determining whether to do full collision detection against this object
                                      // to here
    intptr_t* mTransformedVertsArray; // used to create an array of pointers to transformed verts per surface for collision detection
    CBoneCache* mBoneCache;
    int mSkin;

    // these occasionally are not valid (like after a vid_restart)
    // call the questionably efficient G2_SetupModelPointers(this) to insure validity
    bool mValid; // all the below are proper and valid
    const model_s* currentModel;
    int currentModelSize;
    const model_s* animModel;
    int currentAnimModelSize;
    const mdxaHeader_t* aHeader;
    int mSetupGeneration; // the renderer's models (R_ModelGeneration) the above were set up under, 0 when not since its file or
                          // its animation file's offset (animModelIndexOffset) was set

    CGhoul2Info()
        : mModelindex(-1), animModelIndexOffset(0), mCustomShader(0), mCustomSkin(0), mModelBoltLink(0), mSurfaceRoot(0), mLodBias(0), mNewOrigin(-1),
#ifdef _G2_GORE
          mGoreSetTag(0),
#endif
          mModel(0), mAnimFrameDefault(0), mSkelFrameNum(-1), mMeshFrameNum(-1), mFlags(ghoul2Flags_t::GHOUL2_NONE), mTransformedVertsArray(nullptr),
          mBoneCache(nullptr), mSkin(0), mValid(false), currentModel(nullptr), currentModelSize(0), animModel(nullptr), currentAnimModelSize(0),
          aHeader(nullptr), mSetupGeneration(0)
    {
        mFileName[0] = 0;
    }
};

// the renderer's instances, each a list of models known by a handle
class IGhoul2InfoArray {
public:
    virtual ~IGhoul2InfoArray() {}

    virtual int New() = 0;
    virtual void Delete(int handle) = 0;
    virtual bool IsValid(int handle) const = 0;
    virtual std::vector<CGhoul2Info>& Get(int handle) = 0;
    virtual const std::vector<CGhoul2Info>& Get(int handle) const = 0;
};

// the renderer's instances as each module reaches them, by a name of its own: the renderer's, the single player's
// engine's (through the renderer) and its game's (through the engine)
#ifdef RENDERER
IGhoul2InfoArray& TheGhoul2InfoArray();
#elif _JK2EXE
IGhoul2InfoArray& _TheGhoul2InfoArray();
#else
IGhoul2InfoArray& TheGameGhoul2InfoArray();
#endif

// an instance: the handle of its list of models in the renderer, 0 for none
class CGhoul2Info_v {
    int mItem;

    IGhoul2InfoArray& InfoArray() const
    {
#ifdef RENDERER
        return TheGhoul2InfoArray();
#elif _JK2EXE
        return _TheGhoul2InfoArray();
#else
        return TheGameGhoul2InfoArray();
#endif
    }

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
    CGhoul2Info_v() { mItem = 0; }
    // the handle of the models' list, 0 for none
    [[nodiscard]] int Handle() const { return mItem; }
    ~CGhoul2Info_v()
    {
        Free(); // this had better be taken care of via the clean ghoul2 models call
    }
    void operator=(const CGhoul2Info_v& other) { mItem = other.mItem; }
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
        return static_cast<int>(Array().size());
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

// calling defines for the trace function
enum class EG2_Collision { G2_NOCOLLIDE, G2_COLLIDE, G2_RETURNONHIT };

//====================================================================
