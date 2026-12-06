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

} // namespace ojk

#endif // OJK_SAVED_GAME_CLASS_ARCHIVERS_INCLUDED
