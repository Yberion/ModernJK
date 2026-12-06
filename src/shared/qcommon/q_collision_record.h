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

// q_collision_record.h -- a part of a Ghoul2 model a trace hit, as the engines' Ghoul2 test writes it: one definition
// for the trees. The single player's trace keeps up to MAX_G2_COLLISIONS of them, the empty ones after the others; the
// multiplayer's tests write them into arrays of their own (G2Trace_t).

// the side of its triangle the trace came from (CollisionRecord_t::mFlags): the front, where the corners turn
// clockwise, or the back
inline constexpr int G2_FRONTFACE = 1;
inline constexpr int G2_BACKFACE = 0;

struct CollisionRecord_t {
    float mDistance; // from the trace's start to the contact
    int mEntityNum;  // -1: an empty record
    int mModelIndex;
    int mPolyIndex;
    int mSurfaceIndex;
    float mCollisionPosition[3]; // a vec3_t
    float mCollisionNormal[3];   // a vec3_t
    int mFlags;
    int mMaterial;
    int mLocation;
    float mBarycentricI; // two barycentic coodinates for the hit point
    float mBarycentricJ; // K = 1-I-J
    float mFraction;     // along the ray, the contact (the centre of the sphere of the trace's radius there)
};

// an empty record, after the others in the order of their distances
inline constexpr CollisionRecord_t G2_EMPTY_RECORD{.mDistance = 100000.0f, .mEntityNum = -1};
