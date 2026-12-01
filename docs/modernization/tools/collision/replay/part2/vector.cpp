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

// vector.cpp -- the collision's vector operations that are not inline (vector.h): the engine's q_math.cpp ones, the
// same operations in the same order.

#include "vector.h"

#include <shared/qcommon/q_libm.h>

namespace collision_part2::detail {

float Normalize(std::span<float, 3> v) noexcept
{
    const double length = Q_sqrt(ExactSquare(v[0]) + ExactSquare(v[1]) + ExactSquare(v[2]));

    if (length != 0) {
        v[0] = static_cast<float>(static_cast<double>(v[0]) / length);
        v[1] = static_cast<float>(static_cast<double>(v[1]) / length);
        v[2] = static_cast<float>(static_cast<double>(v[2]) / length);
    }

    return static_cast<float>(length);
}

Vec3 Normalized(Vec3View v) noexcept
{
    const double length = Q_sqrt(ExactSquare(v[0]) + ExactSquare(v[1]) + ExactSquare(v[2]));

    if (length == 0) {
        return {};
    }
    return {static_cast<float>(static_cast<double>(v[0]) / length), static_cast<float>(static_cast<double>(v[1]) / length),
            static_cast<float>(static_cast<double>(v[2]) / length)};
}

Axes AngleVectors(Vec3View angles) noexcept
{
    constexpr std::size_t PITCH = 0;
    constexpr std::size_t YAW = 1;
    constexpr std::size_t ROLL = 2;

    // through half turns (degrees / 180): exact at multiples of 90 degrees, one rounding fewer than radians
    float angle = angles[YAW] / 180.0f;
    const float sy = Q_sinpif(angle);
    const float cy = Q_cospif(angle);
    angle = angles[PITCH] / 180.0f;
    const float sp = Q_sinpif(angle);
    const float cp = Q_cospif(angle);
    angle = angles[ROLL] / 180.0f;
    const float sr = Q_sinpif(angle);
    const float cr = Q_cospif(angle);

    Axes axes;
    axes.forward = {cp * cy, cp * sy, -sp};
    axes.right = {((-1.0f * sr * sp * cy) + (-1.0f * cr * -sy)), ((-1.0f * sr * sp * sy) + (-1.0f * cr * cy)), -1.0f * sr * cp};
    axes.up = {((cr * sp * cy) + (-sr * -sy)), ((cr * sp * sy) + (-sr * cy)), cr * cp};
    return axes;
}

planeType_t PlaneTypeForNormal(Vec3View normal) noexcept
{
    if (static_cast<double>(normal[0]) == 1.0) {
        return planeType_t::PLANE_X;
    }
    if (static_cast<double>(normal[1]) == 1.0) {
        return planeType_t::PLANE_Y;
    }
    if (static_cast<double>(normal[2]) == 1.0) {
        return planeType_t::PLANE_Z;
    }

    return planeType_t::PLANE_NON_AXIAL;
}

std::uint8_t SignbitsForNormal(Vec3View normal) noexcept
{
    unsigned bits = 0;
    for (std::size_t j = 0; j < 3; j++) {
        if (normal[j] < 0) {
            bits |= 1U << j;
        }
    }
    return static_cast<std::uint8_t>(bits);
}

BoxSide BoxOnPlaneSide(const Bounds& box, const cplane_t& p) noexcept
{
    const Vec3& mins = box.mins;
    const Vec3& maxs = box.maxs;

    // fast axial cases
    if (p.type < planeType_t::PLANE_NON_AXIAL) {
        const auto axis = static_cast<std::size_t>(PlaneAxis(p.type));
        if (p.dist <= mins[axis]) {
            return BoxSide::FRONT;
        }
        if (p.dist >= maxs[axis]) {
            return BoxSide::BACK;
        }
        return BoxSide::ACROSS;
    }

    // general case
    std::array<float, 2> dist{};
    if (p.signbits < 8) { // >= 8: the original code's default case (dist[0] = dist[1] = 0)
        for (std::size_t i = 0; i < 3; i++) {
            const std::size_t b = (static_cast<unsigned>(p.signbits) >> i) & 1U;
            dist[b] += p.normal[i] * maxs[i];
            dist[b ^ 1U] += p.normal[i] * mins[i];
        }
    }

    const bool front = dist[0] >= p.dist;
    const bool back = dist[1] < p.dist;
    if (front && back) {
        return BoxSide::ACROSS;
    }
    if (front) {
        return BoxSide::FRONT;
    }
    return back ? BoxSide::BACK : BoxSide::NEITHER;
}

} // namespace collision_part2::detail
