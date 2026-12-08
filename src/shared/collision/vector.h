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

// vector.h -- the collision's vector operations. The map's own data (the brushes' planes, the patches' control points)
// and what the game gives (a trace's points and box) are floats; everything computed from them is computed in a wider
// type, Real: double in the games, __float128 in the replay tool's oracle of precision (oracle.h), each float converted
// exactly where it is used and the result rounded to float once, when a trace is written. The operations keep the
// engine's order (q_math.h): Dot(a, b) is (a[0] * b[0] + a[1] * b[1]) + a[2] * b[2], as DotProduct.

#include <shared/qcommon/q_plane.h>

#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>

namespace collision {

// a point, a direction or a box's corner in the game's units, x y z as the engines' vec3_t
using Vec3 = std::array<float, 3>;

// a box: its lowest corner, its highest corner
struct Bounds {
    Vec3 mins{};
    Vec3 maxs{};
};

} // namespace collision

namespace collision::detail {

using Vec3View = std::span<const float, 3>;

// a point or a direction computed from the floats
template <typename Real> using Vec3T = std::array<Real, 3>;
using Vec3D = Vec3T<double>;

// a plane computed from the floats (a patch's): its normal, then its distance from the origin
template <typename Real> using Plane4T = std::array<Real, 4>;
using Plane4D = Plane4T<double>;

template <typename Real> struct BoundsT {
    Vec3T<Real> mins{};
    Vec3T<Real> maxs{};
};

// b grown to hold with
inline void Grow(Bounds& b, const Bounds& with) noexcept
{
    for (std::size_t i = 0; i < 3; i++) {
        b.mins[i] = std::min(b.mins[i], with.mins[i]);
        b.maxs[i] = std::max(b.maxs[i], with.maxs[i]);
    }
}

// b grown to hold point
inline void Grow(Bounds& b, const Vec3& point) noexcept
{
    for (std::size_t i = 0; i < 3; i++) {
        b.mins[i] = std::min(b.mins[i], point[i]);
        b.maxs[i] = std::max(b.maxs[i], point[i]);
    }
}

// the operations a Real needs beyond + - * / and the comparisons: double's here, a wider type's given by the code that
// uses it
template <typename Real> struct RealMath;

template <> struct RealMath<double> {
    // Q_sqrt (vector.cpp, so that this header needs no engine's header)
    [[nodiscard]] static double Sqrt(double x) noexcept;
    // the sign bit cleared, as fabs
    [[nodiscard]] static double Abs(double x) noexcept { return std::bit_cast<double>(std::bit_cast<std::uint64_t>(x) & ~(std::uint64_t{1} << 63U)); }
};

// three numbers read by index: the game's floats (vec3_t, a std::array) or a Vec3T
template <typename V>
concept Vec3Like = requires(const V& v) {
    v[0];
    v[1];
    v[2];
};

// the three floats of v, or any three numbers, converted to Real
template <typename Real, Vec3Like V> [[nodiscard]] constexpr Vec3T<Real> ToReal(const V& v) noexcept
{
    return {static_cast<Real>(v[0]), static_cast<Real>(v[1]), static_cast<Real>(v[2])};
}

template <typename Real> [[nodiscard]] constexpr Vec3T<Real> Normal(const Plane4T<Real>& plane) noexcept
{
    return {plane[0], plane[1], plane[2]};
}

// (a[0] * b[0] + a[1] * b[1]) + a[2] * b[2] in Real, as DotProduct, each component converted to Real first
template <typename Real, Vec3Like A, Vec3Like B> [[nodiscard]] constexpr Real Dot(const A& a, const B& b) noexcept
{
    return ((static_cast<Real>(a[0]) * static_cast<Real>(b[0])) + (static_cast<Real>(a[1]) * static_cast<Real>(b[1]))) +
           (static_cast<Real>(a[2]) * static_cast<Real>(b[2]));
}

template <typename Real> [[nodiscard]] constexpr Vec3T<Real> Add(const Vec3T<Real>& a, const Vec3T<Real>& b) noexcept
{
    return {a[0] + b[0], a[1] + b[1], a[2] + b[2]};
}

template <typename Real> [[nodiscard]] constexpr Vec3T<Real> Subtract(const Vec3T<Real>& a, const Vec3T<Real>& b) noexcept
{
    return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
}

template <typename Real> [[nodiscard]] constexpr Vec3T<Real> Scale(const Vec3T<Real>& v, Real scale) noexcept
{
    return {v[0] * scale, v[1] * scale, v[2] * scale};
}

// a + scale * b, as VectorMA
template <typename Real> [[nodiscard]] constexpr Vec3T<Real> MultiplyAdd(const Vec3T<Real>& a, Real scale, const Vec3T<Real>& b) noexcept
{
    return {a[0] + (scale * b[0]), a[1] + (scale * b[1]), a[2] + (scale * b[2])};
}

template <typename Real> [[nodiscard]] constexpr Vec3T<Real> Negate(const Vec3T<Real>& v) noexcept
{
    return {-v[0], -v[1], -v[2]};
}

template <typename Real> [[nodiscard]] constexpr Vec3T<Real> Cross(const Vec3T<Real>& a, const Vec3T<Real>& b) noexcept
{
    return {(a[1] * b[2]) - (a[2] * b[1]), (a[2] * b[0]) - (a[0] * b[2]), (a[0] * b[1]) - (a[1] * b[0])};
}

// (x * x + y * y) + z * z, as VectorLengthSquared
template <typename Real> [[nodiscard]] constexpr Real LengthSquared(const Vec3T<Real>& v) noexcept
{
    return ((v[0] * v[0]) + (v[1] * v[1])) + (v[2] * v[2]);
}

// v divided by its length, each component by the length (not times its inverse), as VectorNormalize: a zero vector stays
// as it is; returns the length
template <typename Real> Real Normalize(Vec3T<Real>& v) noexcept
{
    const Real length = RealMath<Real>::Sqrt(LengthSquared(v));
    if (length != 0) {
        v[0] = v[0] / length;
        v[1] = v[1] / length;
        v[2] = v[2] / length;
    }
    return length;
}

// v divided by its length the same way, as VectorNormalize2: a zero vector gives zero
template <typename Real> [[nodiscard]] Vec3T<Real> Normalized(const Vec3T<Real>& v) noexcept
{
    Vec3T<Real> n = v;
    if (Normalize(n) == 0) {
        return {};
    }
    return n;
}

// the signs of the normal's components, as SetPlaneSignbits
template <Vec3Like V> [[nodiscard]] constexpr std::uint8_t SignbitsForNormal(const V& normal) noexcept
{
    unsigned bits = 0;
    for (std::size_t j = 0; j < 3; j++) {
        if (normal[j] < 0) {
            bits |= 1U << j;
        }
    }
    return static_cast<std::uint8_t>(bits);
}

// as PlaneTypeForNormal: PLANE_X to PLANE_Z for a normal along an axis
[[nodiscard]] planeType_t PlaneTypeForNormal(Vec3View normal) noexcept;

// the float next to f towards minus infinity, and towards plus infinity; a NaN stays one, an infinity in that direction
// stays itself
[[nodiscard]] constexpr float NextFloatDown(float f) noexcept
{
    if (f != f || f == -std::numeric_limits<float>::infinity()) {
        return f;
    }
    if (f == 0.0f) {
        return -std::numeric_limits<float>::denorm_min();
    }
    const auto bits = std::bit_cast<std::uint32_t>(f);
    return std::bit_cast<float>(f > 0.0f ? bits - 1U : bits + 1U);
}

[[nodiscard]] constexpr float NextFloatUp(float f) noexcept
{
    return -NextFloatDown(-f);
}

// x rounded to a float no greater than it, and to a float no less than it: a box's sides rounded outward
template <typename Real> [[nodiscard]] constexpr float FloatDown(Real x) noexcept
{
    const auto f = static_cast<float>(x);
    return static_cast<Real>(f) > x ? NextFloatDown(f) : f;
}

template <typename Real> [[nodiscard]] constexpr float FloatUp(Real x) noexcept
{
    const auto f = static_cast<float>(x);
    return static_cast<Real>(f) < x ? NextFloatUp(f) : f;
}

struct Axes {
    Vec3D forward{};
    Vec3D right{};
    Vec3D up{};
};

// the directions of angles in degrees (pitch, yaw, roll), as AngleVectors, in double: through half turns, Q_sinpi and
// Q_cospi, exact at multiples of 90 degrees
[[nodiscard]] Axes AngleVectors(Vec3View angles) noexcept;

// where a box is against a plane, as BoxOnPlaneSide's 1, 2 and 3
enum class BoxSide {
    FRONT,
    BACK,
    ACROSS,
    NEITHER, // the engine's 0, which needs a NaN; its callers take it as across
};

// the box's corners' distances computed in double
[[nodiscard]] BoxSide BoxOnPlaneSide(const Bounds& box, const cplane_t& p) noexcept;

} // namespace collision::detail
