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

#include <utility>
#include <vector>
#include <map>

#include <shared/ghoul2/skeleton.h>
#include <shared/rd-common/mdx_format.h>
#include <rd-common/tr_types.h>
#include <qcommon/matcomp.h>
#include "G2_gore.h"
#include "G2.h"

struct model_s;

// rww - RAGDOLL_BEGIN
inline constexpr int NUM_G2T_TIME = 2;

// rww - RAGDOLL_END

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

// we save the whole structure here.
struct boneInfo_t {
    int boneNumber;    // what bone are we overriding?
    mdxaBone_t matrix; // details of bone angle overrides - some are pre-done on the server, some in ghoul2
    boneFlags_t flags; // flags for override
    int startFrame;    // start frame for animation
    int endFrame;      // end frame for animation NOTE anim actually ends on endFrame+1
    int startTime;     // time we started this animation
    int pauseTime;     // time we paused this animation - 0 if not paused
    float animSpeed; // speed at which this anim runs. 1.0f means full speed of animation incoming - ie if anim is 20hrtz, we run at 20hrts. If 5hrts, we run at
                     // 5 hrts
    float blendFrame;     // frame PLUS LERP value to blend from
    int blendLerpFrame;   // frame to lerp the blend frame with.
    int blendTime;        // Duration time for blending - used to calc amount each frame of new anim is blended with last frame of the last anim
    int blendStart;       // Time when blending starts - not necessarily the same as startTime since we might start half way through an anim
    int boneBlendTime;    // time for duration of bone angle blend with normal animation
    int boneBlendStart;   // time bone angle blend with normal animation began
    int lastTime;         // this does not go across the network
    mdxaBone_t newMatrix; // This is the lerped matrix that Ghoul2 uses on the client side - does not go across the network

    // rww - RAGDOLL_BEGIN
    int lastTimeUpdated; // if non-zero this is all intialized
    int lastContents;
    vec3_t lastPosition;
    vec3_t velocityEffector;
    vec3_t lastAngles;
    vec3_t minAngles;
    vec3_t maxAngles;
    vec3_t currentAngles;
    vec3_t anglesOffset;
    vec3_t positionOffset;
    float radius;
    float weight; // current radius cubed
    int ragIndex;
    vec3_t velocityRoot; // I am really tired of recomiling the whole game to add a param here
    int ragStartTime;
    int firstTime;
    int firstCollisionTime;
    int restTime;
    ragBoneFlags_t RagFlags;
    int DependentRagIndexMask;
    mdxaBone_t originalTrueBoneMatrix;
    mdxaBone_t parentTrueBoneMatrix;         // figure I will need this sooner or later
    mdxaBone_t parentOriginalTrueBoneMatrix; // figure I will need this sooner or later
    vec3_t originalOrigin;
    vec3_t originalAngles;
    vec3_t lastShotDir;
    mdxaBone_t* basepose;
    mdxaBone_t* baseposeInv;
    mdxaBone_t* baseposeParent;
    mdxaBone_t* baseposeInvParent;
    int parentRawBoneIndex;
    mdxaBone_t ragOverrideMatrix; // figure I will need this sooner or later

    mdxaBone_t extraMatrix; // figure I will need this sooner or later
    vec3_t extraVec1;       // I am really tired of recomiling the whole game to add a param here
    float extraFloat1;
    int extraInt1;

    vec3_t ikPosition;
    float ikSpeed;

    vec3_t epVelocity;   // velocity factor, can be set, and is also maintained by physics based on gravity, mass, etc.
    float epGravFactor;  // gravity factor maintained by bone physics
    int solidCount;      // incremented every time we try to move and are in solid - if we get out of solid, it is reset to 0
    bool physicsSettled; // true when the bone is on ground and finished bouncing, etc. but may still be pushed into solid by other bones
    bool snapped;        // the bone is broken out of standard constraints

    int parentBoneIndex;

    float offsetRotation;

    // user api overrides
    float overGradSpeed;

    vec3_t overGoalSpot;
    bool hasOverGoal;

    mdxaBone_t animFrameMatrix; // matrix for the bone in the desired settling pose -rww
    int hasAnimFrameMatrix;

    int airTime; // base is in air, be more quick and sensitive about collisions
    // rww - RAGDOLL_END

    // the inputs the angles' matrix was last computed from (G2_Set_Bone_Angles) and the matrix they gave: the same inputs
    // give it again, so it is not computed again while the matrix is still that one
    struct anglesInputs_t {
        float angles[3] = {};
        boneFlags_t flags = boneFlags_t::BONE_NONE;
        Eorientations up = {};
        Eorientations left = {};
        Eorientations forward = {};
        int boneNumber = -1;
        const mdxaHeader_t* skeleton = nullptr;
        int generation = -1; // the models' cache's (R_ModelGeneration)
        mdxaBone_t matrix = {};
        bool valid = false;
    } anglesInputs;

    boneInfo_t()
        : boneNumber(-1), flags(boneFlags_t::BONE_NONE), startFrame(0), endFrame(0), startTime(0), pauseTime(0), animSpeed(0), blendFrame(0), blendLerpFrame(0),
          blendTime(0), blendStart(0), boneBlendTime(0), boneBlendStart(0), lastTime(0), RagFlags(ragBoneFlags_t::RAG_NONE)
    {
        Com_Memset(&matrix, 0, sizeof(matrix));
    }
};
// we save from top to boltUsed here. Don't bother saving the position, it gets rebuilt every frame anyway
struct boltInfo_t {
    int boneNumber;               // bone number bolt attaches to
    int surfaceNumber;            // surface number bolt attaches to
    g2SurfaceFlags_t surfaceType; // if we attach to a surface, this tells us if it is an original surface or a generated one - doesn't go across the network
    int boltUsed;                 // nor does this
    mdxaBone_t position;          // this does not go across the network
    boltInfo_t() : boneNumber(-1), surfaceNumber(-1), surfaceType(g2SurfaceFlags_t::G2SURFACEFLAG_NONE), boltUsed(0) {}
};

#ifdef _SOF2
enum class goreEnum_t { PGORE_NONE, PGORE_ARMOR, PGORE_BULLETSMALL, PGORE_BULLETMED, PGORE_BULLETBIG, PGORE_HEGRENADE, PGORE_COUNT };

struct goreEnumShader_t {
    goreEnum_t shaderEnum;
    char shaderName[MAX_QPATH];
};

struct SSkinGoreData {
    vec3_t angles;
    vec3_t position;
    int currentTime;
    int entNum;
    vec3_t rayDirection; // in world space
    vec3_t hitLocation;  // in world space
    vec3_t scale;
    float SSize; // size of splotch in the S texture direction in world units
    float TSize; // size of splotch in the T texture direction in world units
    float theta; // angle to rotate the splotch

    //	qhandle_t		shader;			// handle to shader for gore, this better be rendered after the shader of the underlying surface
    // this shader should also have "clamp" mode, not tiled.
    goreEnum_t shaderEnum; // enum that'll get switched over to the shader's actual handle
};
#endif // _SOF2

typedef std::vector<surfaceInfo_t> surfaceInfo_v;
// a model's bone overrides; its version changes with each change of its entries' bones (an entry added or freed, the
// list resized, cleared, copied or moved), so that what was built from one version (the skeleton's index of each
// bone's override) knows it is stale
class boneInfo_v : public std::vector<boneInfo_t> {
public:
    boneInfo_v() = default;
    boneInfo_v(const boneInfo_v& other) : std::vector<boneInfo_t>(other) {}
    boneInfo_v(boneInfo_v&& other) noexcept : std::vector<boneInfo_t>(std::move(other)) { other.Changed(); }
    boneInfo_v& operator=(const boneInfo_v& other)
    {
        std::vector<boneInfo_t>::operator=(other);
        Changed();
        return *this;
    }
    boneInfo_v& operator=(boneInfo_v&& other) noexcept
    {
        std::vector<boneInfo_t>::operator=(std::move(other));
        Changed();
        other.Changed();
        return *this;
    }
    ~boneInfo_v() = default;

    // an entry's bone changed, or the list's size
    void Changed() { mVersion = NextVersion(); }

    // the list's version, its own among the module's lists
    unsigned long long Version() const { return mVersion; }

    // the place of bone's first entry, -1 for none: the search from the list's start, through an index built again when
    // the list has changed
    int Find(int bone) const
    {
        if (mIndexVersion != mVersion) {
            mIndex.Build(size(), [this](size_t i) { return (*this)[i].boneNumber; });
            mIndexVersion = mVersion;
        }
        return mIndex.Find(bone);
    }

private:
    // every list of the module a version of its own (0 none)
    static unsigned long long NextVersion()
    {
        static unsigned long long last = 0;
        return ++last;
    }
    unsigned long long mVersion = NextVersion();
    mutable ghoul2::OverrideIndex mIndex;
    mutable unsigned long long mIndexVersion = 0;
};
typedef std::vector<boltInfo_t> boltInfo_v;
typedef std::vector<std::pair<int, mdxaBone_t>> mdxaBone_v;

// defines for stuff to go into the mflags
enum class ghoul2Flags_t {
    GHOUL2_NONE = 0,
    GHOUL2_NOCOLLIDE = 0x001,
    GHOUL2_NORENDER = 0x002,
    GHOUL2_NOMODEL = 0x004,
    GHOUL2_NEWORIGIN = 0x008,

    // thiese flags are on the model and correspond to...
    // GHOUL2_RESERVED_FOR_RAGDOLL = 0x0ff0,  // these are not defined here for dependecies sake
    GHOUL2_RAG_STARTED = 0x0010,                // we are actually a ragdoll
    GHOUL2_RAG_PENDING = 0x0100,                // got start death anim but not end death anim
    GHOUL2_RAG_DONE = 0x0200,                   // got end death anim
    GHOUL2_RAG_COLLISION_DURING_DEATH = 0x0400, // ever have gotten a collision (da) event
    GHOUL2_RAG_COLLISION_SLIDE = 0x0800,        // ever have gotten a collision (slide) event
    GHOUL2_RAG_FORCESOLVE = 0x1000,             // api-override, determine if ragdoll should be forced to continue solving even if it thinks it is settled

    GHOUL2_CRAZY_SMOOTH = 0x4000 // hack for smoothing during ugly situations. forgive me.
};
template <> inline constexpr bool enableEnumFlags<ghoul2Flags_t> = true;

class CBoneCache;

// NOTE order in here matters. We save out from mModelindex to mFlags, but not the STL vectors that are at the top or the bottom.
class CGhoul2Info {
public:
    surfaceInfo_v mSlist;
    boltInfo_v mBltlist;
    boneInfo_v mBlist;
    // save from here
    int mModelindex;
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
    ghoul2Flags_t mFlags;           // used for determining whether to do full collision detection against this object
                                    // to here
    size_t* mTransformedVertsArray; // used to create an array of pointers to transformed verts per surface for collision detection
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
    int mModelGeneration; // the models' cache generation the pointers above were set up in (R_ModelGeneration)

    CGhoul2Info()
        : mModelindex(-1), mCustomShader(0), mCustomSkin(0), mModelBoltLink(0), mSurfaceRoot(0), mLodBias(0), mNewOrigin(-1),
#ifdef _G2_GORE
          mGoreSetTag(0),
#endif
          mModel(0), mAnimFrameDefault(0), mSkelFrameNum(-1), mMeshFrameNum(-1), mFlags(ghoul2Flags_t::GHOUL2_NONE), mTransformedVertsArray(nullptr),
          mBoneCache(nullptr), mSkin(0), mValid(false), currentModel(nullptr), currentModelSize(0), animModel(nullptr), currentAnimModelSize(0),
          aHeader(nullptr), mModelGeneration(0)
    {
        mFileName[0] = 0;
    }
};

class CGhoul2Info_v;

// collision detection stuff
inline constexpr int G2_FRONTFACE = 1;
inline constexpr int G2_BACKFACE = 0;

// calling defines for the trace function
enum class EG2_Collision { G2_NOCOLLIDE, G2_COLLIDE, G2_RETURNONHIT };

//====================================================================
