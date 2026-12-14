/*
===========================================================================
Copyright (C) 2026, ModernJK contributors

This file is part of the ModernJK source code.

ModernJK is free software; you can redistribute it and/or modify it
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

// G2_bone_list.h -- a model's list of bone overrides and what an override keeps of its angles' matrix, the same in the
// three games: each tree's ghoul2_shared.h includes it once its boneFlags_t and orientations_t are defined, before its
// boneInfo_t
#pragma once

#include <shared/ghoul2/skeleton.h>
#include <shared/qcommon/q_bone.h>
#include <shared/rd-common/mdx_format.h>

#include <cstddef>
#include <utility>
#include <vector>

// the inputs an override's angles' matrix was last computed from (G2_Generate_Matrix_If_Changed) and the matrix they
// gave: the same inputs give it again, so it is not computed again while the matrix is still that one
struct G2AnglesInputs {
    float angles[3] = {};
    boneFlags_t flags = boneFlags_t::BONE_NONE;
    orientations_t up = {};
    orientations_t left = {};
    orientations_t forward = {};
    int boneNumber = -1;
    const mdxaHeader_t* skeleton = nullptr;
    int generation = -1; // the models' cache's (R_ModelGeneration)
    mdxaBone_t matrix = {};
    bool valid = false;
};

// a model's bone overrides; its version changes with each change of its entries' bones (an entry added or freed, the
// list resized, cleared, copied or moved), so that what was built from one version (the skeleton's index of each bone's
// override) knows it is stale. The version is the list's own, counted up from 1: the single player's game module copies
// the lists too, with its own copy of this code, so that a count shared by the lists would be one per module
template <typename Entry> class G2BoneList : public std::vector<Entry> {
public:
    G2BoneList() = default;
    G2BoneList(const G2BoneList& other) : std::vector<Entry>(other) {}
    // the list moved from changes its version, which the vector's move leaves as it was
    // NOLINTNEXTLINE(bugprone-use-after-move)
    G2BoneList(G2BoneList&& other) noexcept : std::vector<Entry>(std::move(other)) { other.Changed(); }
    G2BoneList& operator=(const G2BoneList& other)
    {
        std::vector<Entry>::operator=(other);
        Changed();
        return *this;
    }
    G2BoneList& operator=(G2BoneList&& other) noexcept
    {
        std::vector<Entry>::operator=(std::move(other));
        Changed();
        other.Changed();
        return *this;
    }
    ~G2BoneList() = default;

    // an entry's bone changed, or the list's size
    void Changed() { mVersion++; }

    // the list's version, never one it had before
    unsigned long long Version() const { return mVersion; }

    // the place of bone's first entry, -1 for none: the search from the list's start, through an index built again when
    // the list has changed
    int Find(int bone) const
    {
        if (mIndexVersion != mVersion) {
            mIndex.Build(this->size(), [this](std::size_t i) { return (*this)[i].boneNumber; });
            mIndexVersion = mVersion;
        }
        return mIndex.Find(bone).value_or(-1);
    }

private:
    unsigned long long mVersion = 1;
    mutable ghoul2::OverrideIndex mIndex;
    mutable unsigned long long mIndexVersion = 0;
};
