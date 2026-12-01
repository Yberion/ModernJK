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

// trace_work.h -- what a trace computes once and its tests read (trace.cpp, patch.cpp): the box made symmetric around
// its centre, the corner each plane meets first, the box swept; and what a brush's test leaves for the trace.

#include "geometry.h"
#include "vector.h"

#include <array>
#include <cstddef>

namespace collision_part2::detail {

struct TraceWork {
    Vec3 start{}; // the box's centre at the start
    Vec3 end{};
    std::array<Vec3, 2> size{};    // the box's corners around its centre: size[0] = -size[1]
    std::array<Vec3, 8> offsets{}; // [a plane's signbits]: the corner of the box that meets the plane first
    contentsFlags_t contents = contentsFlags_t::CONTENTS_NONE;
    bool isPoint = false;
    Bounds bounds; // the box swept from start to end

    // the brush being tested
    float enterFrac = 0.0f;   // where the box enters it
    float leaveFrac = 0.0f;   // where it leaves it
    std::size_t leadSide = 0; // the side it enters through, in Geometry::sides, once enterFrac is above -1
    bool startout = false;    // the start is in front of a plane: outside the brush
    bool getout = false;      // the end is in front of a plane
};

} // namespace collision_part2::detail
