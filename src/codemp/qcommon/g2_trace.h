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

// The Ghoul2 test of a trace that met an entity's box, written once for the server (SV_ClipMoveToEntities, the saber's
// G_G2TraceCollide) and the client (the cgame's traces): which entity's model is tested, with what radius, and what
// the trace becomes from the model's record
#pragma once

#include "q_shared.h"

// whether a trace asked with flags tests the model of an entity: with G2TRFLAG_DOGHOULTRACE, a body (EF_DEAD) only
// with G2TRFLAG_HITCORPSES as well
[[nodiscard]] inline bool G2_TraceTestsModel(g2TraceFlags_t flags, bool dead)
{
    return Any(flags & g2TraceFlags_t::G2TRFLAG_DOGHOULTRACE) && (Any(flags & g2TraceFlags_t::G2TRFLAG_HITCORPSES) || !dead);
}

// the radius the model is tested with: half the width of the trace's box (none for a point), at least 1 with
// G2TRFLAG_THICK
[[nodiscard]] inline float G2_TraceRadius(const vec3_t mins, const vec3_t maxs, g2TraceFlags_t flags)
{
    float radius = 0.0f;
    if (mins && maxs && (mins[0] || maxs[0])) {
        radius = (maxs[0] - mins[0]) / 2.0f;
    }
    if (Any(flags & g2TraceFlags_t::G2TRFLAG_THICK) && radius < 1.0f) {
        radius = 1.0f;
    }
    return radius;
}

// the trace takes the model's contact: its point, its normal (towards where the trace came from), its fraction, the
// plane through the point, and with G2TRFLAG_GETSURFINDEX the surface's index for the entity the trace names
inline void G2_TraceTakeContact(trace_t& trace, const CollisionRecord_t& hit, g2TraceFlags_t flags)
{
    VectorCopy(hit.mCollisionPosition, trace.endpos);
    VectorCopy(hit.mCollisionNormal, trace.plane.normal);
    trace.fraction = hit.mFraction;
    trace.plane.dist = DotProduct(trace.plane.normal, trace.endpos);
    trace.plane.type = PlaneTypeForNormal(trace.plane.normal);
    SetPlaneSignbits(&trace.plane);
    if (Any(flags & g2TraceFlags_t::G2TRFLAG_GETSURFINDEX) && trace.entityNum == hit.mEntityNum) {
        Trace_SetG2SurfaceIndex(trace, hit.mSurfaceIndex);
    }
}

// a trace through the entities, after the model of entity entityNum was tested (hit, its record): the trace takes the
// contact when the model was touched nearer than what the trace had before the entity (before), true then; else the
// trace before the entity stays, the caller restoring the rest of its state
[[nodiscard]] inline bool G2_TraceTakeHit(trace_t& trace, const trace_t& before, const CollisionRecord_t& hit, int entityNum, g2TraceFlags_t flags)
{
    if (hit.mEntityNum != entityNum || hit.mFraction >= before.fraction) {
        trace = before;
        return false;
    }
    G2_TraceTakeContact(trace, hit, flags);
    return true;
}
