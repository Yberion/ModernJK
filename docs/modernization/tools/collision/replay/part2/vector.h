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

// vector.h -- the collision's vector operations: each one the engine's (q_math.h and q_math.cpp, which the library
// does not include) with the same operations in the same order and the same types, and the same functions of
// q_libm.h, so that a result is the same to the bit. They take std::span<const float, 3>, which a Vec3, a vec3_t and
// the first three floats of a patch's plane all give: Dot(plane.normal, start) is DotProduct(plane->normal, start).

#include <shared/qcommon/q_plane.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace collision_part2 {

// a point, a direction or a box's corner in the game's units, x y z as the engines' vec3_t
using Vec3 = std::array<float, 3>;

// a box: its lowest corner, its highest corner
struct Bounds {
    Vec3 mins{};
    Vec3 maxs{};
};

} // namespace collision_part2

namespace collision_part2::detail {

using Vec3View = std::span<const float, 3>;

// a patch's plane: its normal, then its distance from the origin
using Plane4 = std::array<float, 4>;

[[nodiscard]] constexpr Vec3View Normal(const Plane4& plane) noexcept
{
    return std::span<const float, 4>(plane).first<3>();
}

// (a[0] * b[0] + a[1] * b[1]) + a[2] * b[2], as DotProduct
[[nodiscard]] constexpr float Dot(Vec3View a, Vec3View b) noexcept
{
    return (a[0] * b[0]) + (a[1] * b[1]) + (a[2] * b[2]);
}

[[nodiscard]] constexpr Vec3 Add(Vec3View a, Vec3View b) noexcept
{
    return {a[0] + b[0], a[1] + b[1], a[2] + b[2]};
}

[[nodiscard]] constexpr Vec3 Subtract(Vec3View a, Vec3View b) noexcept
{
    return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
}

[[nodiscard]] constexpr Vec3 Scale(Vec3View v, float scale) noexcept
{
    return {v[0] * scale, v[1] * scale, v[2] * scale};
}

// a + scale * b, as VectorMA
[[nodiscard]] constexpr Vec3 MultiplyAdd(Vec3View a, float scale, Vec3View b) noexcept
{
    return {a[0] + (scale * b[0]), a[1] + (scale * b[1]), a[2] + (scale * b[2])};
}

[[nodiscard]] constexpr Vec3 Negate(Vec3View v) noexcept
{
    return {-v[0], -v[1], -v[2]};
}

[[nodiscard]] constexpr Vec3 Cross(Vec3View a, Vec3View b) noexcept
{
    return {(a[1] * b[2]) - (a[2] * b[1]), (a[2] * b[0]) - (a[0] * b[2]), (a[0] * b[1]) - (a[1] * b[0])};
}

// the square of a float, exact in double
[[nodiscard]] constexpr double ExactSquare(float x) noexcept
{
    return static_cast<double>(x) * static_cast<double>(x);
}

// in double, as VectorLengthSquared: the squares of floats are exact there, the sum rounded to float once
[[nodiscard]] constexpr float LengthSquared(Vec3View v) noexcept
{
    return static_cast<float>(ExactSquare(v[0]) + ExactSquare(v[1]) + ExactSquare(v[2]));
}

[[nodiscard]] constexpr Vec3 ToVec3(Vec3View v) noexcept
{
    return {v[0], v[1], v[2]};
}

// the first three floats of v divided by their length, as VectorNormalize: the length in double, each component divided
// by it and rounded to float once; a zero vector stays as it is; returns the length rounded to float
float Normalize(std::span<float, 3> v) noexcept;
// v divided by its length the same way, as VectorNormalize2: a zero vector gives zero
[[nodiscard]] Vec3 Normalized(Vec3View v) noexcept;

struct Axes {
    Vec3 forward{};
    Vec3 right{};
    Vec3 up{};
};

// the directions of angles in degrees (pitch, yaw, roll), as AngleVectors: through half turns, Q_sinpif and Q_cospif
[[nodiscard]] Axes AngleVectors(Vec3View angles) noexcept;

// as PlaneTypeForNormal: PLANE_X to PLANE_Z for a normal along an axis
[[nodiscard]] planeType_t PlaneTypeForNormal(Vec3View normal) noexcept;

// the signs of the normal's components, as SetPlaneSignbits
[[nodiscard]] std::uint8_t SignbitsForNormal(Vec3View normal) noexcept;

// where a box is against a plane, as BoxOnPlaneSide's 1, 2 and 3
enum class BoxSide {
    FRONT,
    BACK,
    ACROSS,
    NEITHER, // the engine's 0, which needs a NaN; its callers take it as across
};

[[nodiscard]] BoxSide BoxOnPlaneSide(const Bounds& box, const cplane_t& p) noexcept;

} // namespace collision_part2::detail
