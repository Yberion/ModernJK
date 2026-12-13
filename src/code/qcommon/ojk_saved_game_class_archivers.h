/*
===========================================================================
Copyright (C) 2016, OpenJK contributors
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

//
// Saved game specialized archivers
//

#ifndef OJK_SAVED_GAME_CLASS_ARCHIVERS_INCLUDED
#define OJK_SAVED_GAME_CLASS_ARCHIVERS_INCLUDED

#include <shared/qcommon/q_collision_record.h>
#include <shared/qcommon/q_math.h>
#include "ojk_saved_game_helper_fwd.h"
#include "q_shared.h" // the Ghoul2 records (code/game/ghoul2_shared.h)

namespace ojk {

template <> class SavedGameClassArchiver<cplane_t> {
public:
    static constexpr bool is_implemented = true;

    static void sg_export(SavedGameHelper& saved_game, const cplane_t& instance)
    {
        saved_game.write<float>(instance.normal);
        saved_game.write<float>(instance.dist);
        saved_game.write<uint8_t>(instance.type);
        saved_game.write<uint8_t>(instance.signbits);
        saved_game.write<uint8_t>(instance.pad);
    }

    static void sg_import(SavedGameHelper& saved_game, cplane_t& instance)
    {
        saved_game.read<float>(instance.normal);
        saved_game.read<float>(instance.dist);
        saved_game.read<uint8_t>(instance.type);
        saved_game.read<uint8_t>(instance.signbits);
        saved_game.read<uint8_t>(instance.pad);
    }
};

template <> class SavedGameClassArchiver<mdxaBone_t> {
public:
    static constexpr bool is_implemented = true;

    static void sg_export(SavedGameHelper& saved_game, const mdxaBone_t& instance) { saved_game.write<float>(instance.matrix); }

    static void sg_import(SavedGameHelper& saved_game, mdxaBone_t& instance) { saved_game.read<float>(instance.matrix); }
};

template <> class SavedGameClassArchiver<CollisionRecord_t> {
public:
    static constexpr bool is_implemented = true;

    static void sg_export(SavedGameHelper& saved_game, const CollisionRecord_t& instance)
    {
        saved_game.write<float>(instance.mDistance);
        saved_game.write<int32_t>(instance.mEntityNum);
        saved_game.write<int32_t>(instance.mModelIndex);
        saved_game.write<int32_t>(instance.mPolyIndex);
        saved_game.write<int32_t>(instance.mSurfaceIndex);
        saved_game.write<float>(instance.mCollisionPosition);
        saved_game.write<float>(instance.mCollisionNormal);
        saved_game.write<int32_t>(instance.mFlags);
        saved_game.write<int32_t>(instance.mMaterial);
        saved_game.write<int32_t>(instance.mLocation);
        saved_game.write<float>(instance.mBarycentricI);
        saved_game.write<float>(instance.mBarycentricJ);
        saved_game.write<float>(instance.mFraction);
    }

    static void sg_import(SavedGameHelper& saved_game, CollisionRecord_t& instance)
    {
        saved_game.read<float>(instance.mDistance);
        saved_game.read<int32_t>(instance.mEntityNum);
        saved_game.read<int32_t>(instance.mModelIndex);
        saved_game.read<int32_t>(instance.mPolyIndex);
        saved_game.read<int32_t>(instance.mSurfaceIndex);
        saved_game.read<float>(instance.mCollisionPosition);
        saved_game.read<float>(instance.mCollisionNormal);
        saved_game.read<int32_t>(instance.mFlags);
        saved_game.read<int32_t>(instance.mMaterial);
        saved_game.read<int32_t>(instance.mLocation);
        saved_game.read<float>(instance.mBarycentricI);
        saved_game.read<float>(instance.mBarycentricJ);
        saved_game.read<float>(instance.mFraction);
    }
};

// the Ghoul2 records (src/shared/ghoul2/engine/G2_types.h), as the single player's saved games hold them
template <> class SavedGameClassArchiver<surfaceInfo_t> {
public:
    static constexpr bool is_implemented = true;

    static void sg_export(SavedGameHelper& saved_game, const surfaceInfo_t& instance)
    {
        saved_game.write<int32_t>(instance.offFlags);
        saved_game.write<int32_t>(instance.surface);
        // the place of a generated surface, which no game makes
        const float noBarycentric = 0.0f;
        const int32_t noSurface = 0;
        saved_game.write<float>(noBarycentric);
        saved_game.write<float>(noBarycentric);
        saved_game.write<int32_t>(noSurface);
        saved_game.write<int32_t>(noSurface);
    }

    static void sg_import(SavedGameHelper& saved_game, surfaceInfo_t& instance)
    {
        saved_game.read<int32_t>(instance.offFlags);
        saved_game.read<int32_t>(instance.surface);
        // the place of a generated surface, which no game makes
        float barycentric = 0.0f;
        int32_t surface = 0;
        saved_game.read<float>(barycentric);
        saved_game.read<float>(barycentric);
        saved_game.read<int32_t>(surface);
        saved_game.read<int32_t>(surface);
    }
};

// anglesInputs not saved: a game loaded computes its matrices again
template <> class SavedGameClassArchiver<boneInfo_t> {
public:
    static constexpr bool is_implemented = true;

    static void sg_export(SavedGameHelper& saved_game, const boneInfo_t& instance)
    {
        saved_game.write<int32_t>(instance.boneNumber);
        saved_game.write<>(instance.matrix);
        saved_game.write<int32_t>(instance.flags);
        saved_game.write<int32_t>(instance.startFrame);
        saved_game.write<int32_t>(instance.endFrame);
        saved_game.write<int32_t>(instance.startTime);
        saved_game.write<int32_t>(instance.pauseTime);
        saved_game.write<float>(instance.animSpeed);
        saved_game.write<float>(instance.blendFrame);
        saved_game.write<int32_t>(instance.blendLerpFrame);
        saved_game.write<int32_t>(instance.blendTime);
        saved_game.write<int32_t>(instance.blendStart);
        saved_game.write<int32_t>(instance.boneBlendTime);
        saved_game.write<int32_t>(instance.boneBlendStart);
        saved_game.write(instance.newMatrix);

#ifndef JK2_MODE
        saved_game.write<int32_t>(instance.lastTimeUpdated);
        saved_game.write<int32_t>(instance.lastContents);
        saved_game.write<float>(instance.lastPosition);
        saved_game.write<float>(instance.velocityEffector);
        saved_game.write<float>(instance.lastAngles);
        saved_game.write<float>(instance.minAngles);
        saved_game.write<float>(instance.maxAngles);
        saved_game.write<float>(instance.currentAngles);
        saved_game.write<float>(instance.anglesOffset);
        saved_game.write<float>(instance.positionOffset);
        saved_game.write<float>(instance.radius);
        saved_game.write<float>(instance.weight);
        saved_game.write<int32_t>(instance.ragIndex);
        saved_game.write<float>(instance.velocityRoot);
        saved_game.write<int32_t>(instance.ragStartTime);
        saved_game.write<int32_t>(instance.firstTime);
        saved_game.write<int32_t>(instance.firstCollisionTime);
        saved_game.write<int32_t>(instance.restTime);
        saved_game.write<int32_t>(instance.RagFlags);
        saved_game.write<int32_t>(instance.DependentRagIndexMask);
        saved_game.write<>(instance.originalTrueBoneMatrix);
        saved_game.write<>(instance.parentTrueBoneMatrix);
        saved_game.write<>(instance.parentOriginalTrueBoneMatrix);
        saved_game.write<float>(instance.originalOrigin);
        saved_game.write<float>(instance.originalAngles);
        saved_game.write<float>(instance.lastShotDir);
        saved_game.write<int32_t>(instance.basepose);
        saved_game.write<int32_t>(instance.baseposeInv);
        saved_game.write<int32_t>(instance.baseposeParent);
        saved_game.write<int32_t>(instance.baseposeInvParent);
        saved_game.write<int32_t>(instance.parentRawBoneIndex);
        saved_game.write<>(instance.ragOverrideMatrix);
        saved_game.write<>(instance.extraMatrix);
        saved_game.write<float>(instance.extraVec1);
        saved_game.write<float>(instance.extraFloat1);
        saved_game.write<int32_t>(instance.extraInt1);
        saved_game.write<float>(instance.ikPosition);
        saved_game.write<float>(instance.ikSpeed);
        saved_game.write<float>(instance.epVelocity);
        saved_game.write<float>(instance.epGravFactor);
        saved_game.write<int32_t>(instance.solidCount);
        saved_game.write<int8_t>(instance.physicsSettled);
        saved_game.write<int8_t>(instance.snapped);
        saved_game.skip(2);
        saved_game.write<int32_t>(instance.parentBoneIndex);
        saved_game.write<float>(instance.offsetRotation);
        saved_game.write<float>(instance.overGradSpeed);
        saved_game.write<float>(instance.overGoalSpot);
        saved_game.write<int8_t>(instance.hasOverGoal);
        saved_game.skip(3);
        saved_game.write<>(instance.animFrameMatrix);
        saved_game.write<int32_t>(instance.hasAnimFrameMatrix);
        saved_game.write<int32_t>(instance.airTime);
#endif // !JK2_MODE
    }

    static void sg_import(SavedGameHelper& saved_game, boneInfo_t& instance)
    {
        saved_game.read<int32_t>(instance.boneNumber);
        saved_game.read<>(instance.matrix);
        saved_game.read<int32_t>(instance.flags);
        saved_game.read<int32_t>(instance.startFrame);
        saved_game.read<int32_t>(instance.endFrame);
        saved_game.read<int32_t>(instance.startTime);
        saved_game.read<int32_t>(instance.pauseTime);
        saved_game.read<float>(instance.animSpeed);
        saved_game.read<float>(instance.blendFrame);
        saved_game.read<int32_t>(instance.blendLerpFrame);
        saved_game.read<int32_t>(instance.blendTime);
        saved_game.read<int32_t>(instance.blendStart);
        saved_game.read<int32_t>(instance.boneBlendTime);
        saved_game.read<int32_t>(instance.boneBlendStart);
        saved_game.read(instance.newMatrix);

#ifndef JK2_MODE
        saved_game.read<int32_t>(instance.lastTimeUpdated);
        saved_game.read<int32_t>(instance.lastContents);
        saved_game.read<float>(instance.lastPosition);
        saved_game.read<float>(instance.velocityEffector);
        saved_game.read<float>(instance.lastAngles);
        saved_game.read<float>(instance.minAngles);
        saved_game.read<float>(instance.maxAngles);
        saved_game.read<float>(instance.currentAngles);
        saved_game.read<float>(instance.anglesOffset);
        saved_game.read<float>(instance.positionOffset);
        saved_game.read<float>(instance.radius);
        saved_game.read<float>(instance.weight);
        saved_game.read<int32_t>(instance.ragIndex);
        saved_game.read<float>(instance.velocityRoot);
        saved_game.read<int32_t>(instance.ragStartTime);
        saved_game.read<int32_t>(instance.firstTime);
        saved_game.read<int32_t>(instance.firstCollisionTime);
        saved_game.read<int32_t>(instance.restTime);
        saved_game.read<int32_t>(instance.RagFlags);
        saved_game.read<int32_t>(instance.DependentRagIndexMask);
        saved_game.read<>(instance.originalTrueBoneMatrix);
        saved_game.read<>(instance.parentTrueBoneMatrix);
        saved_game.read<>(instance.parentOriginalTrueBoneMatrix);
        saved_game.read<float>(instance.originalOrigin);
        saved_game.read<float>(instance.originalAngles);
        saved_game.read<float>(instance.lastShotDir);
        saved_game.read<int32_t>(instance.basepose);
        saved_game.read<int32_t>(instance.baseposeInv);
        saved_game.read<int32_t>(instance.baseposeParent);
        saved_game.read<int32_t>(instance.baseposeInvParent);
        saved_game.read<int32_t>(instance.parentRawBoneIndex);
        saved_game.read<>(instance.ragOverrideMatrix);
        saved_game.read<>(instance.extraMatrix);
        saved_game.read<float>(instance.extraVec1);
        saved_game.read<float>(instance.extraFloat1);
        saved_game.read<int32_t>(instance.extraInt1);
        saved_game.read<float>(instance.ikPosition);
        saved_game.read<float>(instance.ikSpeed);
        saved_game.read<float>(instance.epVelocity);
        saved_game.read<float>(instance.epGravFactor);
        saved_game.read<int32_t>(instance.solidCount);
        saved_game.read<int8_t>(instance.physicsSettled);
        saved_game.read<int8_t>(instance.snapped);
        saved_game.skip(2);
        saved_game.read<int32_t>(instance.parentBoneIndex);
        saved_game.read<float>(instance.offsetRotation);
        saved_game.read<float>(instance.overGradSpeed);
        saved_game.read<float>(instance.overGoalSpot);
        saved_game.read<int8_t>(instance.hasOverGoal);
        saved_game.skip(3);
        saved_game.read<>(instance.animFrameMatrix);
        saved_game.read<int32_t>(instance.hasAnimFrameMatrix);
        saved_game.read<int32_t>(instance.airTime);
#endif // JK2_MODE
    }
};

template <> class SavedGameClassArchiver<boltInfo_t> {
public:
    static constexpr bool is_implemented = true;

    static void sg_export(SavedGameHelper& saved_game, const boltInfo_t& instance)
    {
        saved_game.write<int32_t>(instance.boneNumber);
        saved_game.write<int32_t>(instance.surfaceNumber);
        // the type of the surface of a bolt on a surface's number, which no game makes
        const int32_t surfaceType = 0;
        saved_game.write<int32_t>(surfaceType);
        saved_game.write<int32_t>(instance.boltUsed);
    }

    static void sg_import(SavedGameHelper& saved_game, boltInfo_t& instance)
    {
        saved_game.read<int32_t>(instance.boneNumber);
        saved_game.read<int32_t>(instance.surfaceNumber);
        // the type of the surface of a bolt on a surface's number, which no game makes
        int32_t surfaceType = 0;
        saved_game.read<int32_t>(surfaceType);
        saved_game.read<int32_t>(instance.boltUsed);
    }
};

template <> class SavedGameClassArchiver<CGhoul2Info> {
public:
    static constexpr bool is_implemented = true;

    static void sg_export(SavedGameHelper& saved_game, const CGhoul2Info& instance)
    {
        saved_game.write<int32_t>(instance.mModelindex);

#ifndef JK2_MODE
        saved_game.write<int32_t>(instance.animModelIndexOffset);
#endif // !JK2_MODE

        saved_game.write<int32_t>(instance.mCustomShader);
        saved_game.write<int32_t>(instance.mCustomSkin);
        saved_game.write<int32_t>(instance.mModelBoltLink);
        saved_game.write<int32_t>(instance.mSurfaceRoot);
        saved_game.write<int32_t>(instance.mLodBias);
        saved_game.write<int32_t>(instance.mNewOrigin);

#ifndef JK2_MODE
        saved_game.write<int32_t>(instance.mGoreSetTag);
#endif // !JK2_MODE

        saved_game.write<int32_t>(instance.mModel);
        saved_game.write<int8_t>(instance.mFileName);
        saved_game.write<int32_t>(instance.mAnimFrameDefault);
        saved_game.write<int32_t>(instance.mSkelFrameNum);
        saved_game.write<int32_t>(instance.mMeshFrameNum);
        saved_game.write<int32_t>(instance.mFlags);
    }

    static void sg_import(SavedGameHelper& saved_game, CGhoul2Info& instance)
    {
        saved_game.read<int32_t>(instance.mModelindex);

#ifndef JK2_MODE
        saved_game.read<int32_t>(instance.animModelIndexOffset);
#endif // !JK2_MODE

        saved_game.read<int32_t>(instance.mCustomShader);
        saved_game.read<int32_t>(instance.mCustomSkin);
        saved_game.read<int32_t>(instance.mModelBoltLink);
        saved_game.read<int32_t>(instance.mSurfaceRoot);
        saved_game.read<int32_t>(instance.mLodBias);
        saved_game.read<int32_t>(instance.mNewOrigin);

#ifndef JK2_MODE
        saved_game.read<int32_t>(instance.mGoreSetTag);
#endif // !JK2_MODE

        saved_game.read<int32_t>(instance.mModel);
        saved_game.read<int8_t>(instance.mFileName);
        saved_game.read<int32_t>(instance.mAnimFrameDefault);
        saved_game.read<int32_t>(instance.mSkelFrameNum);
        saved_game.read<int32_t>(instance.mMeshFrameNum);
        saved_game.read<int32_t>(instance.mFlags);
    }
};

// an entity's instance: its handle written where the entity's record holds it, and read without being kept, the loaded
// entity's instance made again from its models (G2API_LoadGhoul2Models)
template <> class SavedGameClassArchiver<CGhoul2Info_v> {
public:
    static constexpr bool is_implemented = true;

    static void sg_export(SavedGameHelper& saved_game, const CGhoul2Info_v& instance) { saved_game.write<int32_t>(instance.Handle()); }

    static void sg_import(SavedGameHelper& saved_game, CGhoul2Info_v& /*instance*/)
    {
        int32_t handle = 0;
        saved_game.read<int32_t>(handle);
    }
};

} // namespace ojk

#endif // OJK_SAVED_GAME_CLASS_ARCHIVERS_INCLUDED
