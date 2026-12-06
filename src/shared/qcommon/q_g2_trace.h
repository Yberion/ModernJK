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

// q_g2_trace.h -- what a trace takes from a Ghoul2 test's contact, one definition for the trees; the rules around it
// are each tree's (the multiplayer's server and cgame: codemp/qcommon/g2_trace.h; the single player's server:
// SV_ClipMoveToEntities)
#pragma once

#include "q_collision_record.h"
#include "q_math.h"
#include "q_trace.h"

// the trace takes the model's contact: its point, its normal (towards where the trace came from), its fraction, the
// plane through the point
inline void G2_TraceTakeContactPlace(traceResult_t& trace, const CollisionRecord_t& hit)
{
    VectorCopy(hit.mCollisionPosition, trace.endpos);
    VectorCopy(hit.mCollisionNormal, trace.plane.normal);
    trace.fraction = hit.mFraction;
    trace.plane.dist = DotProduct(trace.plane.normal, trace.endpos);
    trace.plane.type = PlaneTypeForNormal(trace.plane.normal);
    SetPlaneSignbits(&trace.plane);
}
