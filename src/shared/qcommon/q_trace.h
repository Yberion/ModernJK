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

// q_trace.h -- the result of a trace, a box swept through the world: one definition for the trees and for the collision
// module (src/shared/collision), which writes it. The multiplayer's trace_t is this structure; the single player's
// derives from it and adds its Ghoul2 records, which the collision never writes.

#include "q_plane.h"
#include "q_surfaceflags.h"

#include <cstdint>

// the fraction from which the games' tests of a free place (G_CheckInSolid) count a trace as having reached its end:
// Raven's tolerance, about 7e-5 units of a move of 24, so that a box that ends a rounding inside the distance the traces
// keep from a face is not taken as stuck
inline constexpr double TRACE_REACHED_END = 0.99999713;

// a trace is returned when a box is swept through the world
struct traceResult_t {
    std::uint8_t allsolid;   // if true, plane is not valid
    std::uint8_t startsolid; // if true, the initial point was in a solid area
    short entityNum;         // entity the contacted sirface is a part of

    float fraction;              // time completed, 1.0 = didn't hit anything
    float endpos[3];             // final position (a vec3_t)
    cplane_t plane;              // surface normal at impact, transformed to world space
    surfaceFlags_t surfaceFlags; // surface hit
    contentsFlags_t contents;    // contents on other side of surface hit
    /*
    Ghoul2 Insert Start
    */
    // rww - removed this for now, it's just wasting space in the trace structure.
    //	CollisionRecord_t G2CollisionMap[MAX_G2_COLLISIONS];	// map that describes all of the parts of ghoul2 models that got hit
    /*
    Ghoul2 Insert End
    */
};
static_assert(sizeof(traceResult_t) == 48);

// what a trace tells besides traceResult_t, for a caller that merges several traces (the entities' clipping): the contents of
// everything the box starts in; whether the face of the nearest contact holds the swept box's centre there, the rule
// for contacts at the same place; and how deep the box starts in the brushes that hold it, the deepest, the distance it
// would move to leave one (0 when it starts in none, or only in a patch, or as a point at rest)
struct traceDetails_t {
    contentsFlags_t startContents = contentsFlags_t::CONTENTS_NONE;
    bool faceHolds = false;
    double startDepth = 0;
};
