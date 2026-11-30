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

// q_plane.h -- a plane of the maps and the collision: one definition for the trees (through q_math.h) and for the
// collision module (src/shared/collision), which includes it without the engine's other headers.

#include <cassert>
#include <cstdint>
#include <utility>

// plane types are used to speed some tests
// 0-2 are axial planes
enum class planeType_t : std::uint8_t { // a byte of cplane_t
    PLANE_X,
    PLANE_Y,
    PLANE_Z,
    PLANE_NON_AXIAL,
};

// the axis of an axial plane, PLANE_X to PLANE_Z: the index of its normal's one component
[[nodiscard]] constexpr int PlaneAxis(planeType_t type)
{
    assert(type < planeType_t::PLANE_NON_AXIAL);
    return std::to_underlying(type);
}

// plane_t structure
typedef struct cplane_s {
    float normal[3]; // a vec3_t
    float dist;
    planeType_t type;      // for fast side tests: 0,1,2 = axial, 3 = nonaxial
    std::uint8_t signbits; // signx + (signy<<1) + (signz<<2), used as lookup during collision
    std::uint8_t pad[2];
} cplane_t;
static_assert(sizeof(cplane_t) == 20);
