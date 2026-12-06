/*
===========================================================================
Copyright (C) 1999 - 2005, Id Software, Inc.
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

// q_trace_merge.h -- the entities' traces merged into the world's, as the servers' SV_ClipMoveToEntities and the
// clients' CG_ClipMoveToEntities merge them in the three games: one definition for the trees. The caller traces each
// entity in the order of their numbers and gives the merge each trace with what it tells besides (traceDetails_t). The
// nearest hit is kept, and an earlier start in solid; the entity named is the one the box starts deepest in (a contact
// at the start is the nearest), else the nearest hit, of those hit at the same fraction the one whose face holds the
// box's centre there, the lowest number only when the geometry does not part them; once the box is all in solid,
// nothing changes but the contents of what it starts in. For example:
//
//     TraceMerge<trace_t> merge(clip.trace, clip.startContents, testsModels);
//     for (const int number : entitiesInTheirOrder) {
//         CM_TransformedBoxTrace(&trace, start, end, mins, maxs, model, mask, origin, angles, &details);
//         if (!merge.Add(trace, details, number)) {
//             continue; // all in solid already: the entity's contents alone were taken
//         }
//         if (trace.entityNum == number) {
//             // its box hit nearest or holding the start: its model tested, merge.Restore() when it is missed
//         }
//     }
//     merge.NameStartEntity();

#include "q_limits.h"
#include "q_trace.h"

#include <algorithm>
#include <cstddef>
#include <span>

// the entities a trace may touch put in the order of their numbers, as the client tests them (an insertion sort for the
// short lists, about two entities on average, cheaper than std::sort's dispatch)
inline void SortEntityNumbers(std::span<int> entities) noexcept
{
    constexpr std::size_t SHORT_LIST = 16;
    if (entities.size() > SHORT_LIST) {
        std::sort(entities.begin(), entities.end());
        return;
    }
    for (std::size_t k = 1; k < entities.size(); k++) {
        const int entity = entities[k];
        std::size_t j = k;
        for (; j > 0 && entities[j - 1] > entity; j--) {
            entities[j] = entities[j - 1];
        }
        entities[j] = entity;
    }
}

// Trace: the tree's trace_t (traceResult_t, or a structure derived from it), copied whole
template <typename Trace> class TraceMerge {
public:
    // merged: the world's trace, which the entities' are merged into; startContents: the contents of what the world's
    // box starts in, the entities' added; keepBefore: the trace and the merge's state kept before each entity, so that
    // a model's test can give them back (Restore)
    TraceMerge(Trace& merged, contentsFlags_t& startContents, bool keepBefore) noexcept
        : merged_(merged), startContents_(startContents), keepBefore_(keepBefore)
    {
    }

    // an entity's trace: the contents of what its box starts in taken, then the trace merged unless the merged one is
    // all in solid (false then); trace.entityNum is the entity when its box is hit nearest or holds the start, else
    // ENTITYNUM_NONE, so that a model is tested only for an entity whose box the trace hit
    bool Add(Trace& trace, const traceDetails_t& details, int entity) noexcept
    {
        trace.entityNum = ENTITYNUM_NONE;

        // the contents of every entity the box starts in, and the one it starts deepest in, whatever the order they
        // are tested in; once the box is all in solid, nothing else of the trace can change
        startContents_ |= details.startContents;
        const State entry = state_;
        if (trace.startsolid && (state_.startEntity == ENTITYNUM_NONE || details.startDepth > state_.startDepth)) {
            state_.startEntity = entity;
            state_.startDepth = details.startDepth;
        }
        if (merged_.allsolid) {
            return false;
        }

        if (keepBefore_) {
            before_ = merged_;
            beforeState_ = entry;
        }

        if (trace.allsolid) {
            merged_.allsolid = 1;
            trace.entityNum = static_cast<short>(entity);
        }
        else if (trace.startsolid) {
            merged_.startsolid = 1;
            trace.entityNum = static_cast<short>(entity);
            merged_.entityNum = static_cast<short>(entity);
        }

        // nearer, or at the same place with its face holding the box's centre where the nearest entity's does not
        const bool nearer = trace.fraction < merged_.fraction;
        const bool heldTie = !nearer && state_.entityHit && trace.fraction < 1 && trace.fraction == merged_.fraction && details.faceHolds && !state_.bestHolds;
        if (nearer || heldTie) {
            // an earlier start in solid kept
            const bool startedSolid = merged_.startsolid != 0;
            trace.entityNum = static_cast<short>(entity);
            merged_ = trace;
            merged_.startsolid = (merged_.startsolid != 0 || startedSolid) ? 1 : 0;
            state_.entityHit = true;
            state_.bestHolds = details.faceHolds;
        }
        return true;
    }

    // the merged trace before the last entity added, kept when keepBefore is set
    [[nodiscard]] const Trace& Before() const noexcept { return before_; }

    // the merged trace and the merge's state given back as they were before the last entity added (keepBefore set):
    // its model was missed
    void Restore() noexcept
    {
        merged_ = before_;
        state_ = beforeState_;
    }

    // after the last entity: the entity the box starts deepest in named, when it starts in one
    void NameStartEntity() noexcept
    {
        if (state_.startEntity != ENTITYNUM_NONE) {
            merged_.entityNum = static_cast<short>(state_.startEntity);
        }
    }

private:
    struct State {
        int startEntity = ENTITYNUM_NONE; // the entity the box starts deepest in
        double startDepth = 0;
        bool entityHit = false; // the merged trace's fraction and plane are an entity's
        bool bestHolds = false; // that entity's face holds the box's centre
    };

    Trace& merged_;
    contentsFlags_t& startContents_;
    bool keepBefore_;
    State state_;
    Trace before_{};
    State beforeState_;
};
