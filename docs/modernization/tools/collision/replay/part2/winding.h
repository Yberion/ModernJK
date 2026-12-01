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

// winding.h -- a convex polygon on a plane: a patch's facet is checked (closed by its borders, not too large) and its
// bevels found by cutting a polygon as large as the map by its planes (patch.cpp).

#include "vector.h"

#include <shared/qcommon/q_collision.h>

#include <array>
#include <cstddef>
#include <optional>

namespace collision_part2::detail {

struct Winding {
    std::size_t numPoints = 0;
    std::array<Vec3, MAX_POINTS_ON_WINDING + 4> points{}; // a cut adds at most 4 points to the 64 a winding may have
};

// a square of the map's size on the plane; none for a normal without a component
[[nodiscard]] std::optional<Winding> BaseWindingForPlane(Vec3View normal, float dist) noexcept;

enum class ChopResult {
    KEPT,           // something is left in front of the plane
    GONE,           // nothing is in front of the plane
    TOO_MANY_POINTS // more than MAX_POINTS_ON_WINDING points left
};

// the part of the winding behind the plane cut away, points within epsilon of the plane kept
[[nodiscard]] ChopResult ChopWindingInPlace(Winding& w, const Plane4& plane, float epsilon) noexcept;

[[nodiscard]] Bounds WindingBounds(const Winding& w) noexcept;

} // namespace collision_part2::detail
