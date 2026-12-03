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

// trace_work.h -- what a trace computes once and its tests read (exact.h, patch.h), in Real (vector.h): the box made
// symmetric around its centre, the corner each plane meets first, the box swept; and what a brush's test leaves for the
// trace.

#include "geometry.h"
#include "vector.h"

#include <algorithm>
#include <array>
#include <cstddef>

namespace collision_part5::detail {

// a sweep in Real: the game's floats converted (Sweep, collision.h), or a sweep turned into a brush model's frame
template <typename Real> struct SweepT {
    Vec3T<Real> start{};
    Vec3T<Real> end{};
    Vec3T<Real> mins{};
    Vec3T<Real> maxs{};
    contentsFlags_t mask = contentsFlags_t::CONTENTS_NONE;
};

template <typename Real> struct TraceWork {
    Vec3T<Real> start{}; // the box's centre at the start
    Vec3T<Real> end{};
    std::array<Vec3T<Real>, 2> size{}; // the box's corners around its centre: size[0] = -size[1]
    contentsFlags_t contents = contentsFlags_t::CONTENTS_NONE;
    bool isPoint = false;
    BoundsT<Real> bounds; // the box swept from start to end

    // the brush being tested
    Real enterFrac{};         // where the box enters it
    Real leaveFrac{};         // where it leaves it
    std::size_t leadSide = 0; // the side it enters through, in Geometry::sides, once enterFrac is above -1
    bool startout = false;    // the start is in front of a plane: outside the brush
    bool getout = false;      // the end is in front of a plane

    // the corner of the box that meets a plane of these sign bits first: size[1] along a negative component of its
    // normal, size[0] along a positive one (the engine's offsets[signbits], computed when a plane asks for it)
    [[nodiscard]] Vec3T<Real> Corner(std::size_t signbits) const noexcept
    {
        return {size[signbits & 1U][0], size[(signbits >> 1U) & 1U][1], size[(signbits >> 2U) & 1U][2]};
    }
};

// a box of no size, once made symmetric: a point
template <typename Real> [[nodiscard]] bool SizeIsPoint(const TraceWork<Real>& tw) noexcept
{
    return tw.size[0][0] == 0 && tw.size[0][1] == 0 && tw.size[0][2] == 0;
}

// what a trace computes once from its sweep (the game's floats, Sweep, or a SweepT in Real), each value converted to
// Real where it is used: the box made symmetric around its centre, the box swept
template <typename Real, typename S> [[nodiscard]] TraceWork<Real> MakeTraceWork(const S& sweep) noexcept
{
    // each axis in scalars, the work built from them where it is returned: arrays filled here and copied into it would
    // be stored a value at a time and read back by wider loads (GCC), which the processor cannot forward from the stores
    struct Axis {
        Real start{};
        Real end{};
        Real low{};  // size[0]
        Real high{}; // size[1]
        Real mins{}; // the box swept
        Real maxs{};
    };
    const auto axis = [&sweep](std::size_t i) noexcept {
        // adjust so that mins and maxs are always symmetric, which avoids some complications with plane expanding of
        // rotated bmodels
        const auto mins = static_cast<Real>(sweep.mins[i]);
        const auto maxs = static_cast<Real>(sweep.maxs[i]);
        const Real offset = (mins + maxs) * static_cast<Real>(0.5);
        const Real low = mins - offset;
        const Real high = maxs - offset;
        const Real start = static_cast<Real>(sweep.start[i]) + offset;
        const Real end = static_cast<Real>(sweep.end[i]) + offset;
        // calculate bounds: start < end ? start : end and start < end ? end : start to the bit (-0 and a NaN as the
        // condition takes them), in a minimum and a maximum instead of a branch the move's direction decides
        return Axis{.start = start, .end = end, .low = low, .high = high, .mins = std::min(end, start) + low, .maxs = std::max(start, end) + high};
    };
    const Axis x = axis(0);
    const Axis y = axis(1);
    const Axis z = axis(2);

    // a point that does not move is tested as a box that does not move: its patches as boxes; the work written member by
    // member, none cleared first and written again
    const bool point = x.low == 0 && y.low == 0 && z.low == 0;
    return {.start = {x.start, y.start, z.start},
            .end = {x.end, y.end, z.end},
            .size = {{{x.low, y.low, z.low}, {x.high, y.high, z.high}}},
            .contents = sweep.mask,
            .isPoint = point && sweep.start != sweep.end,
            .bounds = {.mins = {x.mins, y.mins, z.mins}, .maxs = {x.maxs, y.maxs, z.maxs}}};
}

} // namespace collision_part5::detail
