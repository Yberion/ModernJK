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
// bevels found by cutting a polygon as large as the map by its planes (patch.h), and the debug drawing cuts the brushes'
// faces the same way (debug.cpp). Quake 3's operations in their order, in Real (vector.h).

#include "vector.h"

#include <shared/qcommon/q_collision.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>

namespace collision::detail {

template <typename Real> struct Winding {
    std::size_t numPoints = 0;
    std::array<Vec3T<Real>, MAX_POINTS_ON_WINDING + 4> points{}; // a cut adds at most 4 points to the 64 a winding may have
};

// a square of the map's size on the plane; none for a normal without a component
template <typename Real> [[nodiscard]] std::optional<Winding<Real>> BaseWindingForPlane(const Vec3T<Real>& normal, Real dist) noexcept
{
    // find the major axis
    auto max = static_cast<Real>(-MAX_MAP_BOUNDS);
    int x = -1;
    for (int i = 0; i < 3; i++) {
        const Real v = RealMath<Real>::Abs(normal[static_cast<std::size_t>(i)]);
        if (v > max) {
            x = i;
            max = v;
        }
    }
    if (x == -1) {
        return std::nullopt;
    }

    Vec3T<Real> vup{};
    switch (x) {
    case 0:
    case 1:
        vup[2] = 1;
        break;
    default:
        vup[0] = 1;
        break;
    }

    const Real v = Dot<Real>(vup, normal);
    vup = Normalized(MultiplyAdd(vup, -v, normal));

    const Vec3T<Real> org = Scale(normal, dist);
    Vec3T<Real> vright = Cross(vup, normal);

    vup = Scale(vup, static_cast<Real>(MAX_MAP_BOUNDS));
    vright = Scale(vright, static_cast<Real>(MAX_MAP_BOUNDS));

    // project a really big axis aligned box onto the plane
    Winding<Real> w;
    w.points[0] = Add(Subtract(org, vright), vup);
    w.points[1] = Add(Add(org, vright), vup);
    w.points[2] = Subtract(Add(org, vright), vup);
    w.points[3] = Subtract(Subtract(org, vright), vup);
    w.numPoints = 4;
    return w;
}

enum class ChopResult {
    KEPT,           // something is left in front of the plane
    GONE,           // nothing is in front of the plane
    TOO_MANY_POINTS // more than MAX_POINTS_ON_WINDING points left
};

// the part of the winding behind the plane cut away, points within epsilon of the plane kept
template <typename Real> [[nodiscard]] ChopResult ChopWindingInPlace(Winding<Real>& w, const Plane4T<Real>& plane, Real epsilon) noexcept
{
    const Vec3T<Real> normal = Normal(plane);
    const Real dist = plane[3];

    enum class Side {
        FRONT,
        BACK,
        ON,
    };
    // each point's distance and side written before it is read: left uninitialised, for speed (a cut of a brush's side
    // runs for each of its other sides)
    std::array<Real, MAX_POINTS_ON_WINDING + 4> dists; // NOLINT(cppcoreguidelines-pro-type-member-init)
    std::array<Side, MAX_POINTS_ON_WINDING + 4> sides; // NOLINT(cppcoreguidelines-pro-type-member-init)
    int front = 0;
    int back = 0;

    // determine sides for each point
    std::size_t i = 0;
    for (; i < w.numPoints; i++) {
        Real dot = Dot<Real>(w.points[i], normal);
        dot -= dist;
        dists[i] = dot;
        if (dot > epsilon) {
            sides[i] = Side::FRONT;
            front++;
        }
        else if (dot < -epsilon) {
            sides[i] = Side::BACK;
            back++;
        }
        else {
            sides[i] = Side::ON;
        }
    }
    sides[i] = sides[0];
    dists[i] = dists[0];

    if (front == 0) {
        return ChopResult::GONE;
    }
    if (back == 0) {
        return ChopResult::KEPT; // the winding stays the same
    }

    // the points kept, written before they are read and copied back alone, not the whole array
    std::array<Vec3T<Real>, MAX_POINTS_ON_WINDING + 4> points; // NOLINT(cppcoreguidelines-pro-type-member-init)
    std::size_t numPoints = 0;
    for (i = 0; i < w.numPoints; i++) {
        const Vec3T<Real>& p1 = w.points[i];

        if (sides[i] == Side::ON) {
            points[numPoints++] = p1;
            continue;
        }

        if (sides[i] == Side::FRONT) {
            points[numPoints++] = p1;
        }

        if (sides[i + 1] == Side::ON || sides[i + 1] == sides[i]) {
            continue;
        }

        // generate a split point
        const Vec3T<Real>& p2 = w.points[(i + 1) % w.numPoints];

        const Real dot = dists[i] / (dists[i] - dists[i + 1]);
        Vec3T<Real> mid{};
        for (std::size_t j = 0; j < 3; j++) { // avoid round off error when possible
            if (normal[j] == 1) {
                mid[j] = dist;
            }
            else if (normal[j] == -1) {
                mid[j] = -dist;
            }
            else {
                mid[j] = p1[j] + (dot * (p2[j] - p1[j]));
            }
        }

        points[numPoints++] = mid;
    }

    if (numPoints > MAX_POINTS_ON_WINDING) {
        return ChopResult::TOO_MANY_POINTS;
    }
    std::copy_n(points.begin(), numPoints, w.points.begin());
    w.numPoints = numPoints;
    return ChopResult::KEPT;
}

template <typename Real> [[nodiscard]] BoundsT<Real> WindingBounds(const Winding<Real>& w) noexcept
{
    BoundsT<Real> bounds;
    const auto limit = static_cast<Real>(MAX_MAP_BOUNDS);
    bounds.mins = {limit, limit, limit};
    bounds.maxs = {-limit, -limit, -limit};

    for (std::size_t i = 0; i < w.numPoints; i++) {
        for (std::size_t j = 0; j < 3; j++) {
            const Real v = w.points[i][j];
            bounds.mins[j] = std::min(bounds.mins[j], v); // replaced when v < mins[j]
            bounds.maxs[j] = std::max(bounds.maxs[j], v); // replaced when maxs[j] < v
        }
    }
    return bounds;
}

} // namespace collision::detail
