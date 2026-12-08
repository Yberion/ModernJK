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

// exact.h -- the traces' exact tests, in Real (vector.h): each brush tested plane by plane and each patch facet by facet
// (patch.h), each on its own from the whole move; the nearest kept by a rule that does not depend on the order they come
// in (Nearest): of those hit at the same fraction, the one whose face holds the swept box's centre there, then the
// brushes before the patches, then the lowest number; the box starts in solid when it starts in any of them. The result
// is rounded to floats once, when the trace is written. Instantiated for double by the games (trace.cpp, which finds
// the world's primitives through its hierarchy, world.cpp, turn.cpp), the brushes' planes four at once in SIMD, each
// lane the scalar test's operations; the replay tool's oracle of precision
// (docs/modernization/tools/collision/replay/precision.h) instantiates a copy of these tests for __float128, every
// primitive tested.

#include "collision.h"
#include "geometry.h"
#include "patch.h"
#include "trace_work.h"
#include "vector.h"

#include <shared/qcommon/q_collision.h>
#include <shared/qcommon/q_enum.h>
#include <shared/qcommon/q_trace.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <type_traits>
#include <ranges>

#if defined(__x86_64__) || defined(_M_X64)
#include <immintrin.h>
#elif defined(__aarch64__) || defined(_M_ARM64)
#include <arm_neon.h>
#endif

namespace collision::detail {

// what a trace in Real tests: the geometry's brushes, and its patches' facets in Real, at the patches' indices
template <typename Real> struct Shapes {
    Shapes(const Geometry& geometry, std::span<const PatchCollide<Real>> patchCollides) noexcept : g(geometry), patches(patchCollides) {}
    Shapes(const Shapes&) = delete;
    Shapes(Shapes&&) = delete;
    Shapes& operator=(const Shapes&) = delete;
    Shapes& operator=(Shapes&&) = delete;
    ~Shapes() = default;

    const Geometry& g;
    std::span<const PatchCollide<Real>> patches;
};

// the sweep the game gives, in Real
template <typename Real> [[nodiscard]] SweepT<Real> ToSweep(const Sweep& sweep) noexcept
{
    return {.start = ToReal<Real>(sweep.start),
            .end = ToReal<Real>(sweep.end),
            .mins = ToReal<Real>(sweep.mins),
            .maxs = ToReal<Real>(sweep.maxs),
            .mask = sweep.mask};
}

template <typename Real> [[nodiscard]] bool BoxMissesBrush(const TraceWork<Real>& tw, const Brush& brush) noexcept
{
    for (std::size_t i = 0; i < 3; i++) {
        if (tw.bounds.mins[i] > static_cast<Real>(brush.bounds.maxs[i]) || tw.bounds.maxs[i] < static_cast<Real>(brush.bounds.mins[i])) {
            return true;
        }
    }
    return false;
}

// whether one of the brush's axial sides leaves the swept box in front of the whole brush, as PlaneCollision finds it:
// the start in front of the side and the end the epsilon or more in front, or no nearer than the start. A trace stops
// SURFACE_CLIP_EPSILON before a side, so a brush whose box the swept box does not reach can still stop it; a test of
// the boxes alone would leave such a brush out, and with a margin of the epsilon would test the floor under every
// player standing still, 0.125 above it. The distances are the plane test's to the bit: an axial side's plane is the
// bound (the bounds are read from those sides), and the products by its normal's zeros add nothing
//     dist = plane.dist - DotProduct(offsets[plane.signbits], plane.normal)
//     d1 = DotProduct(start, plane.normal) - dist, d2 = DotProduct(end, plane.normal) - dist
template <typename Real> [[nodiscard]] bool SweepMissesBrush(const TraceWork<Real>& tw, const Brush& brush) noexcept
{
    const auto epsilon = static_cast<Real>(SURFACE_CLIP_EPSILON);
    const auto outside = [epsilon](Real d1, Real d2) noexcept { return (d1 > 0) && ((d2 >= epsilon) || (d2 >= d1)); };
    for (std::size_t i = 0; i < 3; i++) {
        // the side facing +axis, moved out by the box's low corner
        const Real high = static_cast<Real>(brush.bounds.maxs[i]) - tw.size[0][i];
        // the side facing -axis, its distance -mins, moved out by the high corner along -axis
        const Real low = static_cast<Real>(-brush.bounds.mins[i]) - (-tw.size[1][i]);
        if (outside(tw.start[i] - high, tw.end[i] - high) || outside(-tw.start[i] - low, -tw.end[i] - low)) {
            return true;
        }
    }
    return false;
}

// the plane of the brush's side i (its normal, then its distance) and its sign bits, from its plane group: the map's
// floats as doubles, or a turned copy's planes unrounded
struct SidePlane {
    Plane4D plane{};
    std::uint32_t signbits = 0;
};

[[nodiscard]] inline SidePlane SidePlaneOf(const Geometry& g, const Brush& brush, int i) noexcept
{
    const PlaneGroup& group = g.planeGroups[Index(brush.firstGroup, i / 4)];
    const auto lane = static_cast<std::size_t>(i % 4);
    return {.plane = {group.normalX[lane], group.normalY[lane], group.normalZ[lane], group.dist[lane]}, .signbits = group.signbits[lane]};
}

// whether the box at the start is inside the brush: behind every plane past its six axial ones, each moved out by the
// box (the axial ones are its bounds)
template <typename Real> [[nodiscard]] bool BoxInBrush(const TraceWork<Real>& tw, const Geometry& g, const Brush& brush) noexcept
{
    if (brush.numSides == 0 || BoxMissesBrush(tw, brush)) {
        return false;
    }

    // the first six planes are the axial planes, so we only need to test the remainder
    for (int i = 6; i < brush.numSides; i++) {
        const SidePlane side = SidePlaneOf(g, brush, i);
        const Plane4D& plane = side.plane;

        // adjust the plane distance appropriately for mins/maxs
        const Real dist = static_cast<Real>(plane[3]) - Dot<Real>(tw.Corner(side.signbits), plane);

        const Real d1 = Dot<Real>(tw.start, plane) - dist;

        // if completely in front of face, no intersection
        if (d1 > 0) {
            return false;
        }
    }
    return true;
}

// whether the point is in the brush: behind or on each of its sides' planes (Geometry::planeGroups, whose unused lanes,
// zeros, are never in front)
template <typename Real> [[nodiscard]] bool InBrush(const Geometry& g, const Brush& b, const Vec3T<Real>& p) noexcept
{
    for (int k = 0; k < (b.numSides + 3) / 4; k++) {
        const PlaneGroup& group = g.planeGroups[Index(b.firstGroup, k)];
        for (std::size_t lane = 0; lane < 4; lane++) {
            const std::array<double, 3> normal{group.normalX[lane], group.normalY[lane], group.normalZ[lane]};
            if (Dot<Real>(p, normal) > static_cast<Real>(group.dist[lane])) {
                return false;
            }
        }
    }
    return true;
}

// the distances of the swept box's start and end in front of four planes of a brush, each plane moved out by the box's
// corner that meets it first: for each lane, the operations of the engine's plane test, in its order,
//     dist = plane.dist - DotProduct(offsets[plane.signbits], plane.normal)
//     d1 = DotProduct(start, plane.normal) - dist, d2 = DotProduct(end, plane.normal) - dist
// each DotProduct (x0 * y0 + x1 * y1) + x2 * y2
template <typename Real> struct PlaneDistances {
    std::array<Real, 4> start{};
    std::array<Real, 4> end{};
};

template <typename Real> [[nodiscard]] PlaneDistances<Real> ScalarDistances(const PlaneGroup& group, const TraceWork<Real>& tw) noexcept
{
    PlaneDistances<Real> d;
    for (std::size_t lane = 0; lane < 4; lane++) {
        const std::array<double, 3> normal{group.normalX[lane], group.normalY[lane], group.normalZ[lane]};
        const Real dist = static_cast<Real>(group.dist[lane]) - Dot<Real>(tw.Corner(group.signbits[lane]), normal);
        d.start[lane] = Dot<Real>(tw.start, normal) - dist;
        d.end[lane] = Dot<Real>(tw.end, normal) - dist;
    }
    return d;
}

// the same in double, two lanes at a time (SSE2, NEON; AVX2's four were measured no faster with GCC, slower with MSVC)
#if defined(__x86_64__) || defined(_M_X64)

// GCC drops the may_alias attribute of __m128d from a template's argument and warns (-Wignored-attributes): harmless
// for arrays of lanes, which only hold the values the intrinsics load and store (as hierarchy.h's NodeRay)
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wignored-attributes"
#endif
struct SweepLanes {
    std::array<__m128d, 3> start{};
    std::array<__m128d, 3> end{};
    std::array<__m128d, 3> low{};  // the box's corner of a positive normal's component: size[0]
    std::array<__m128d, 3> high{}; // of a negative one: size[1]
};
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic pop
#endif

[[nodiscard]] inline SweepLanes MakeSweepLanes(const TraceWork<double>& tw) noexcept
{
    SweepLanes lanes;
    for (std::size_t i = 0; i < 3; i++) {
        lanes.start[i] = _mm_set1_pd(tw.start[i]);
        lanes.end[i] = _mm_set1_pd(tw.end[i]);
        lanes.low[i] = _mm_set1_pd(tw.size[0][i]);
        lanes.high[i] = _mm_set1_pd(tw.size[1][i]);
    }
    return lanes;
}

[[nodiscard]] inline PlaneDistances<double> LaneDistances(const PlaneGroup& group, const SweepLanes& lanes) noexcept
{
    const auto signbits4 = std::bit_cast<__m128i>(group.signbits);
    PlaneDistances<double> d;
    for (std::size_t half = 0; half < 2; half++) {
        // lanes 0 and 1, then 2 and 3; a lane's sign bits in both 32-bit halves of its 64
        const auto at = [half](const std::array<double, 4>& v) noexcept { return _mm_loadu_pd(std::span(v).subspan(half * 2, 2).data()); };
        const __m128d nx = at(group.normalX);
        const __m128d ny = at(group.normalY);
        const __m128d nz = at(group.normalZ);
        const __m128i signbits = half == 0 ? _mm_unpacklo_epi32(signbits4, signbits4) : _mm_unpackhi_epi32(signbits4, signbits4);
        // the corner's component i: size[1] where the plane's sign bit i is set, size[0] elsewhere
        const auto corner = [&](std::size_t i) noexcept {
            const __m128i bit = _mm_set1_epi32(static_cast<int>(1U << i));
            const __m128d negative = _mm_castsi128_pd(_mm_cmpeq_epi32(_mm_and_si128(signbits, bit), bit));
            return _mm_or_pd(_mm_and_pd(negative, lanes.high[i]), _mm_andnot_pd(negative, lanes.low[i]));
        };
        const __m128d offset = _mm_add_pd(_mm_add_pd(_mm_mul_pd(corner(0), nx), _mm_mul_pd(corner(1), ny)), _mm_mul_pd(corner(2), nz));
        const __m128d dist = _mm_sub_pd(at(group.dist), offset);
        const __m128d d1 =
            _mm_sub_pd(_mm_add_pd(_mm_add_pd(_mm_mul_pd(lanes.start[0], nx), _mm_mul_pd(lanes.start[1], ny)), _mm_mul_pd(lanes.start[2], nz)), dist);
        const __m128d d2 = _mm_sub_pd(_mm_add_pd(_mm_add_pd(_mm_mul_pd(lanes.end[0], nx), _mm_mul_pd(lanes.end[1], ny)), _mm_mul_pd(lanes.end[2], nz)), dist);
        _mm_storeu_pd(std::span(d.start).subspan(half * 2, 2).data(), d1);
        _mm_storeu_pd(std::span(d.end).subspan(half * 2, 2).data(), d2);
    }
    return d;
}

#else

struct SweepLanes {
    std::array<float64x2_t, 3> start{};
    std::array<float64x2_t, 3> end{};
    std::array<float64x2_t, 3> low{};  // the box's corner of a positive normal's component: size[0]
    std::array<float64x2_t, 3> high{}; // of a negative one: size[1]
};

[[nodiscard]] inline SweepLanes MakeSweepLanes(const TraceWork<double>& tw) noexcept
{
    SweepLanes lanes;
    for (std::size_t i = 0; i < 3; i++) {
        lanes.start[i] = vdupq_n_f64(tw.start[i]);
        lanes.end[i] = vdupq_n_f64(tw.end[i]);
        lanes.low[i] = vdupq_n_f64(tw.size[0][i]);
        lanes.high[i] = vdupq_n_f64(tw.size[1][i]);
    }
    return lanes;
}

[[nodiscard]] inline PlaneDistances<double> LaneDistances(const PlaneGroup& group, const SweepLanes& lanes) noexcept
{
    const uint32x4_t signbits4 = vld1q_u32(group.signbits.data());
    PlaneDistances<double> d;
    for (std::size_t half = 0; half < 2; half++) {
        // lanes 0 and 1, then 2 and 3
        const auto at = [half](const std::array<double, 4>& v) noexcept { return vld1q_f64(std::span(v).subspan(half * 2, 2).data()); };
        const float64x2_t nx = at(group.normalX);
        const float64x2_t ny = at(group.normalY);
        const float64x2_t nz = at(group.normalZ);
        const uint64x2_t signbits = half == 0 ? vmovl_u32(vget_low_u32(signbits4)) : vmovl_high_u32(signbits4);
        // the corner's component i: size[1] where the plane's sign bit i is set, size[0] elsewhere
        const auto corner = [&](std::size_t i) noexcept {
            const uint64x2_t negative = vtstq_u64(signbits, vdupq_n_u64(std::uint64_t{1} << i));
            return vbslq_f64(negative, lanes.high[i], lanes.low[i]);
        };
        const float64x2_t offset = vaddq_f64(vaddq_f64(vmulq_f64(corner(0), nx), vmulq_f64(corner(1), ny)), vmulq_f64(corner(2), nz));
        const float64x2_t dist = vsubq_f64(at(group.dist), offset);
        const float64x2_t d1 =
            vsubq_f64(vaddq_f64(vaddq_f64(vmulq_f64(lanes.start[0], nx), vmulq_f64(lanes.start[1], ny)), vmulq_f64(lanes.start[2], nz)), dist);
        const float64x2_t d2 = vsubq_f64(vaddq_f64(vaddq_f64(vmulq_f64(lanes.end[0], nx), vmulq_f64(lanes.end[1], ny)), vmulq_f64(lanes.end[2], nz)), dist);
        vst1q_f64(std::span(d.start).subspan(half * 2, 2).data(), d1);
        vst1q_f64(std::span(d.end).subspan(half * 2, 2).data(), d2);
    }
    return d;
}

#endif

// what a brush's planes tested so far tell of the box swept through it
template <typename Real> struct BrushCrossing {
    Real enterFrac = -1;      // where the box enters it
    Real leaveFrac = 1;       // where it leaves it
    std::size_t leadSide = 0; // the side it enters through, in Geometry::sides, once enterFrac is above -1
    bool startout = false;    // the start is in front of a plane: outside the brush
    bool getout = false;      // the end is in front of a plane
};

// false when the box misses the whole brush (in front of this plane all the way); d1 and d2: the start's and the end's
// distances in front of the plane moved out by the box
template <typename Real> [[nodiscard]] bool PlaneCollision(BrushCrossing<Real>& crossing, std::size_t sideIndex, Real d1, Real d2) noexcept
{
    const auto epsilon = static_cast<Real>(SURFACE_CLIP_EPSILON);
    if (d2 > 0) {
        // endpoint is not in solid
        crossing.getout = true;
    }
    if (d1 > 0) {
        // startpoint is not in solid
        crossing.startout = true;
    }

    // if completely in front of face, no intersection with the entire brush
    if ((d1 > 0) && ((d2 >= epsilon) || (d2 >= d1))) {
        return false;
    }

    // if it doesn't cross the plane, the plane isn't relevant
    if ((d1 <= 0) && (d2 <= 0)) {
        return true;
    }

    // crosses face; the fraction compared before it is divided, as Jedi Academy's multiplayer did
    if (d1 > d2) { // enter
        Real f = d1 - epsilon;
        if (f < 0) {
            f = 0;
            if (f > crossing.enterFrac) {
                crossing.enterFrac = f;
                crossing.leadSide = sideIndex;
            }
        }
        else if (f > crossing.enterFrac * (d1 - d2)) {
            crossing.enterFrac = f / (d1 - d2);
            crossing.leadSide = sideIndex;
        }
    }
    else { // leave
        Real f = d1 + epsilon;
        if (f < (d1 - d2)) {
            f = 1;
            crossing.leaveFrac = std::min(crossing.leaveFrac, f);
        }
        else if (f > crossing.leaveFrac * (d1 - d2)) {
            crossing.leaveFrac = f / (d1 - d2);
        }
    }
    return true;
}

// where the box enters a brush: the fraction and the side
template <typename Real> struct BrushEntry {
    Real fraction = 1;
    std::size_t side = 0; // in Geometry::sides
};

// what a brush's test finds: whether the box starts in it, how deep (the least distance it would move to leave it),
// whether it stays in it the whole way, where it enters it
template <typename Real> struct BrushContact {
    bool startSolid = false;
    bool allSolid = false;
    Real startDepth = 0;
    std::optional<BrushEntry<Real>> entry;
};

// the brush's planes against the trace: the latest time the trace crosses a plane towards the interior and the
// earliest time it crosses one towards the exterior
template <typename Real> [[nodiscard]] BrushContact<Real> TestBrush(const TraceWork<Real>& tw, const Geometry& g, const Brush& brush) noexcept
{
    if (brush.numSides == 0 || SweepMissesBrush(tw, brush)) {
        return {};
    }

    BrushCrossing<Real> crossing;
    const auto testGroups = [&](std::invocable<std::size_t> auto distances) noexcept {
        for (int first = 0; first < brush.numSides; first += 4) {
            const PlaneDistances<Real> d = distances(Index(brush.firstGroup, first / 4));
            const int count = std::min(4, brush.numSides - first);
            for (int k = 0; k < count; k++) {
                const auto lane = static_cast<std::size_t>(k);
                if (!PlaneCollision(crossing, Index(brush.firstSide, first + k), d.start[lane], d.end[lane])) {
                    return false;
                }
            }
        }
        return true;
    };
    // the depth the start lies in the brush: the least of its distances behind the planes moved out by the box, the
    // planes' distances computed again (a brush the box starts in is rare)
    const auto depthWith = [&](std::invocable<std::size_t> auto distances) noexcept {
        Real nearest = 0;
        for (int first = 0; first < brush.numSides; first += 4) {
            const PlaneDistances<Real> d = distances(Index(brush.firstGroup, first / 4));
            const int count = std::min(4, brush.numSides - first);
            for (int k = 0; k < count; k++) {
                const Real start = d.start[static_cast<std::size_t>(k)];
                nearest = first == 0 && k == 0 ? start : std::max(nearest, start);
            }
        }
        return -nearest;
    };
    bool outside = false; // in front of a plane all the way
    Real depth = 0;
    if constexpr (std::is_same_v<Real, double>) {
        const SweepLanes lanes = MakeSweepLanes(tw);
        const auto distances = [&](std::size_t k) noexcept { return LaneDistances(g.planeGroups[k], lanes); };
        outside = !testGroups(distances);
        if (!outside && !crossing.startout) {
            depth = depthWith(distances);
        }
    }
    else {
        const auto distances = [&](std::size_t k) noexcept { return ScalarDistances(g.planeGroups[k], tw); };
        outside = !testGroups(distances);
        if (!outside && !crossing.startout) {
            depth = depthWith(distances);
        }
    }
    if (outside) {
        return {};
    }

    // all planes have been checked, and the trace was not completely outside the brush
    if (!crossing.startout) {
        // original point was inside brush, the end too when it never got out
        return {.startSolid = true, .allSolid = !crossing.getout, .startDepth = depth, .entry = std::nullopt};
    }
    if ((crossing.enterFrac < crossing.leaveFrac) && (crossing.enterFrac > -1)) {
        return {.startSolid = false,
                .allSolid = false,
                .startDepth = 0,
                .entry = BrushEntry<Real>{.fraction = std::max(crossing.enterFrac, static_cast<Real>(0)), .side = crossing.leadSide}};
    }
    return {};
}

// a primitive hit at a fraction, and what the trace reports of it
template <typename Real> struct Contact {
    Real fraction = 1;
    Primitive primitive;
    Plane4T<Real> plane{}; // the plane hit: a brush's side, a patch's plane moved out by the box
    planeType_t type = planeType_t::PLANE_X;
    std::uint8_t signbits = 0;
    surfaceFlags_t surfaceFlags = surfaceFlags_t::SURF_NONE;
    contentsFlags_t contents = contentsFlags_t::CONTENTS_NONE;
    std::size_t face = 0; // the side entered, in Geometry::sides; or the facet, in the patch's facets
};

// the swept box's centre at fraction, projected onto the plane
template <typename Real> [[nodiscard]] Vec3T<Real> ContactPoint(const TraceWork<Real>& tw, Real fraction, const Vec3T<Real>& normal, Real dist) noexcept
{
    Vec3T<Real> centre{};
    for (std::size_t i = 0; i < 3; i++) {
        centre[i] = tw.start[i] + (fraction * (tw.end[i] - tw.start[i]));
    }
    const Real distance = Dot<Real>(centre, normal) - dist;
    return {centre[0] - (distance * normal[0]), centre[1] - (distance * normal[1]), centre[2] - (distance * normal[2])};
}

// whether the contact's face holds the swept box's centre there: the point behind or on every other side of the
// brush, or every border of the facet but its back, without a tolerance (a point on a seam is held by both faces)
template <typename Real> [[nodiscard]] bool FaceHolds(const TraceWork<Real>& tw, const Shapes<Real>& s, const Contact<Real>& c) noexcept
{
    const Geometry& g = s.g;
    const auto index = static_cast<std::size_t>(c.primitive.index);
    if (c.primitive.kind == Primitive::Kind::BRUSH) {
        const Brush& brush = g.brushes[index];
        const auto faceSide = static_cast<int>(c.face - static_cast<std::size_t>(brush.firstSide));
        const Plane4D face = SidePlaneOf(g, brush, faceSide).plane;
        const Vec3T<Real> point = ContactPoint(tw, c.fraction, ToReal<Real>(face), static_cast<Real>(face[3]));
        for (int i = 0; i < brush.numSides; i++) {
            if (i == faceSide) {
                continue;
            }
            const Plane4D plane = SidePlaneOf(g, brush, i).plane;
            if (Dot<Real>(point, plane) - static_cast<Real>(plane[3]) > 0) {
                return false;
            }
        }
        return true;
    }

    const PatchCollide<Real>& pc = s.patches[index];
    const Facet& facet = pc.facets[c.face];
    const Plane4T<Real>& surface = pc.planes[facet.surface.Plane()];
    const Vec3T<Real> point = ContactPoint(tw, c.fraction, Normal(surface), surface[3]);
    return std::ranges::all_of(pc.Borders(facet), [&](const FacetPlane border) {
        if (border.Plane() == facet.surface.Plane()) {
            return true; // the facet's back
        }
        const Plane4T<Real>& plane = pc.planes[border.Plane()];
        const Real distance = Dot<Real>(point, plane) - plane[3];
        // a border's normal points out of the facet unless it is marked inward
        return !(border.Inward() ? distance < 0 : distance > 0);
    });
}

// whether a contact ranks before another at the same fraction: its face holds the point, then a brush before a
// patch, then the lower number
[[nodiscard]] inline bool RanksBefore(bool holds, Primitive primitive, bool otherHolds, Primitive other) noexcept
{
    if (holds != otherHolds) {
        return holds;
    }
    if (primitive.kind != other.kind) {
        return primitive.kind == Primitive::Kind::BRUSH;
    }
    return primitive.index < other.index;
}

// what a trace found, in Real, before it is written in floats
template <typename Real> struct TraceResult {
    bool startSolid = false;
    bool allSolid = false;
    Real fraction = 1;
    std::optional<Contact<Real>> hit;                          // the contact at fraction, if any
    contentsFlags_t contents = contentsFlags_t::CONTENTS_NONE; // those of every brush and patch the box starts in
    bool faceHolds = false;                                    // the hit's face test, when the caller asks for it
    Real startDepth = 0;                                       // the deepest the box starts in a brush
};

// a trace's fraction rounded to the nearest float, never 1 below it: a contact is never written as the whole move
template <typename Real> [[nodiscard]] float TraceFraction(Real fraction) noexcept
{
    const auto f = static_cast<float>(fraction);
    return f == 1.0f && fraction < 1 ? NextFloatDown(1.0f) : f;
}

// a trace's flags and its nearest contact, the same whatever the order its primitives are offered in. Two contacts are
// at the same place when their fractions give the same float, the precision the trace is written in: the rule decides
// between them, so that a patch laid on a brush's face, which its generation in Real moves by 10^-12 units one way or
// the other, is not chosen by that rounding; and since a fraction gives one float, the places part the contacts
// whatever their order
template <typename Real> class Nearest {
public:
    // the fraction beyond which no primitive can change the result: 0 once the box is all in solid, else the float
    // past the nearest place, kept as the hierarchy's nodes test it
    [[nodiscard]] float Bound() const noexcept { return bound_; }

    // a primitive's flags, and its contents and depth when the box starts in it: the contents of everything the box is
    // inside, the deepest it is in one
    void AddSolid(bool startSolid, bool allSolid, contentsFlags_t contents, Real depth = 0) noexcept
    {
        startSolid_ = startSolid_ || startSolid;
        allSolid_ = allSolid_ || allSolid;
        if (startSolid) {
            startContents_ |= contents;
            startDepth_ = std::max(startDepth_, depth);
        }
        if (allSolid_) {
            bound_ = 0.0f;
        }
    }

    void Offer(const TraceWork<Real>& tw, const Shapes<Real>& s, const Contact<Real>& c) noexcept
    {
        // the whole move or beyond (a rounding of huge coordinates), or NaN: the trace goes the entire distance, as the
        // engine's test against the trace's fraction of 1 refused it
        if (!(c.fraction < 1)) {
            return;
        }
        const float place = TraceFraction(c.fraction);
        if (!best_ || place < bestPlace_) {
            best_ = c;
            bestPlace_ = place;
            bestHolds_.reset();
            if (!allSolid_) {
                bound_ = NextFloatUp(place);
            }
            return;
        }
        if (place > bestPlace_) {
            return;
        }

        // a tie: the rule, its face test computed for the nearest once
        if (!bestHolds_) {
            bestHolds_ = FaceHolds(tw, s, *best_);
        }
        const bool holds = FaceHolds(tw, s, c);
        if (RanksBefore(holds, c.primitive, *bestHolds_, best_->primitive)) {
            best_ = c;
            bestHolds_ = holds;
        }
    }

    // the flags, the fraction (0 when all in solid, else the nearest contact's) and, when the nearest contact is at it,
    // what was hit
    [[nodiscard]] TraceResult<Real> Result() const noexcept
    {
        TraceResult<Real> r{.startSolid = startSolid_,
                            .allSolid = allSolid_,
                            .fraction = 1,
                            .hit = std::nullopt,
                            .contents = startContents_,
                            .faceHolds = false,
                            .startDepth = startDepth_};
        if (allSolid_) {
            r.fraction = 0;
            if (best_ && bestPlace_ == 0.0f) {
                r.hit = best_;
            }
        }
        else if (best_) {
            r.fraction = best_->fraction;
            r.hit = best_;
        }
        return r;
    }

    // whether the nearest contact's face holds the swept box's centre there (the tie rule's test)
    [[nodiscard]] bool BestHolds(const TraceWork<Real>& tw, const Shapes<Real>& s) const noexcept
    {
        return best_ && (bestHolds_ ? *bestHolds_ : FaceHolds(tw, s, *best_));
    }

private:
    std::optional<Contact<Real>> best_;
    float bestPlace_ = 1.0f;        // its fraction as the trace writes it
    float bound_ = 1.0f;            // Bound()
    std::optional<bool> bestHolds_; // its face test, once a tie needs it
    bool startSolid_ = false;
    bool allSolid_ = false;
    contentsFlags_t startContents_ = contentsFlags_t::CONTENTS_NONE; // AddSolid()
    Real startDepth_ = 0;                                            // AddSolid()
};

// a brush or a patch tested on its own and offered to the nearest
template <typename Real> void TestPrimitive(const TraceWork<Real>& tw, Nearest<Real>& nearest, const Shapes<Real>& s, Primitive primitive) noexcept
{
    const Geometry& g = s.g;
    const auto index = static_cast<std::size_t>(primitive.index);
    if (primitive.kind == Primitive::Kind::BRUSH) {
        const Brush& brush = g.brushes[index];
        if (!Any(brush.contents & tw.contents)) {
            return;
        }
        const BrushContact<Real> c = TestBrush(tw, g, brush);
        nearest.AddSolid(c.startSolid, c.allSolid, brush.contents, c.startDepth);
        if (c.entry) {
            const BrushSide& side = g.sides[c.entry->side];
            const Plane4D plane = SidePlaneOf(g, brush, static_cast<int>(c.entry->side - static_cast<std::size_t>(brush.firstSide))).plane;
            nearest.Offer(tw, s,
                          {.fraction = c.entry->fraction,
                           .primitive = primitive,
                           .plane = {static_cast<Real>(plane[0]), static_cast<Real>(plane[1]), static_cast<Real>(plane[2]), static_cast<Real>(plane[3])},
                           .type = side.plane.type,
                           .signbits = side.plane.signbits,
                           .surfaceFlags = side.surfaceFlags,
                           .contents = brush.contents,
                           .face = c.entry->side});
        }
        return;
    }

    const Patch& patch = g.patches[index];
    if (!Any(patch.contents & tw.contents)) {
        return;
    }
    // a box that does not move crosses no plane: it starts in the patch when it lies across one of its facets
    if (tw.start == tw.end) {
        if (PositionTestInPatchCollide(tw, s.patches[index])) {
            nearest.AddSolid(true, true, patch.contents);
        }
        return;
    }
    if (const std::optional<PatchContact<Real>> c = TraceThroughPatchCollide(tw, s.patches[index])) {
        // its plane's type and sign bits from its normal as the trace reports it, in floats
        const Vec3 normal{static_cast<float>(c->plane[0]), static_cast<float>(c->plane[1]), static_cast<float>(c->plane[2])};
        nearest.Offer(tw, s,
                      {.fraction = c->fraction,
                       .primitive = primitive,
                       .plane = c->plane,
                       .type = PlaneTypeForNormal(normal),
                       .signbits = SignbitsForNormal(normal),
                       .surfaceFlags = patch.surfaceFlags,
                       .contents = patch.contents,
                       .face = c->facet});
    }
}

// a brush model's brushes and patches, all of them: no stop at a hit at fraction 0, which would hide a later one the
// box starts in
template <typename Real> void TraceThroughLeaf(const TraceWork<Real>& tw, Nearest<Real>& nearest, const Shapes<Real>& s, const Leaf& leaf) noexcept
{
    const Geometry& g = s.g;
    for (int k = 0; k < leaf.numBrushes; k++) {
        TestPrimitive(tw, nearest, s, {.kind = Primitive::Kind::BRUSH, .index = g.leafBrushes[Index(leaf.firstBrush, k)]});
    }
    for (int k = 0; k < leaf.numPatches; k++) {
        TestPrimitive(tw, nearest, s, {.kind = Primitive::Kind::PATCH, .index = g.leafPatches[Index(leaf.firstPatch, k)]});
    }
}

// the world's brushes and patches, every one, in the reverse of the hierarchy's order: the oracle the hierarchy is
// checked against
template <typename Real> void TraceEveryPrimitive(const TraceWork<Real>& tw, Nearest<Real>& nearest, const Shapes<Real>& s) noexcept
{
    const std::vector<Primitive>& primitives = s.g.hierarchy.primitives;
    for (const Primitive primitive : std::views::reverse(primitives)) {
        TestPrimitive(tw, nearest, s, primitive);
    }
}

// a brush model's position test: in solid with the contents of every brush and patch of its list that holds the box
template <typename Real> [[nodiscard]] TraceResult<Real> TestInLeaf(const TraceWork<Real>& tw, const Shapes<Real>& s, const Leaf& leaf) noexcept
{
    const Geometry& g = s.g;
    auto contents = contentsFlags_t::CONTENTS_NONE; // not none once one holds the box: its contents meet the mask
    Real depth = 0;                                 // the deepest the box is in one, as a sweep finds it

    // test box position against all brushes in the leaf
    for (int k = 0; k < leaf.numBrushes; k++) {
        const Brush& b = g.brushes[static_cast<std::size_t>(g.leafBrushes[Index(leaf.firstBrush, k)])];
        if (Any(b.contents & tw.contents) && BoxInBrush(tw, g, b)) {
            contents |= b.contents;
            depth = std::max(depth, TestBrush(tw, g, b).startDepth);
        }
    }

    // test against all patches
    for (int k = 0; k < leaf.numPatches; k++) {
        const auto p = static_cast<std::size_t>(g.leafPatches[Index(leaf.firstPatch, k)]);
        if (Any(g.patches[p].contents & tw.contents) && PositionTestInPatchCollide(tw, s.patches[p])) {
            contents |= g.patches[p].contents;
        }
    }
    if (contents == contentsFlags_t::CONTENTS_NONE) {
        return {};
    }
    return {.startSolid = true, .allSolid = true, .fraction = 0, .hit = std::nullopt, .contents = contents, .faceHolds = false, .startDepth = depth};
}

// a point that does not move: a brush model's position test
template <typename Real, SweepLike S> [[nodiscard]] bool IsPositionTest(const TraceWork<Real>& tw, const S& sweep) noexcept
{
    return SizeIsPoint(tw) && sweep.start == sweep.end;
}

// a sweep through a model: its brushes and patches, or the world's found by walkWorld(tw, nearest); the hit's face test
// when details are asked for
template <typename Real, SweepLike S, std::invocable<const TraceWork<Real>&, Nearest<Real>&> WalkWorld>
[[nodiscard]] TraceResult<Real> TraceModel(const Shapes<Real>& s, const Model& model, const S& sweep, WalkWorld walkWorld, bool details = false) noexcept
{
    const TraceWork<Real> tw = MakeTraceWork<Real>(sweep);
    if (!UsesHierarchy(model) && IsPositionTest(tw, sweep)) {
        return TestInLeaf(tw, s, model.leaf);
    }
    Nearest<Real> nearest;
    if (!UsesHierarchy(model)) {
        TraceThroughLeaf(tw, nearest, s, model.leaf);
    }
    else {
        walkWorld(tw, nearest);
    }
    TraceResult<Real> r = nearest.Result();
    if (details && r.hit) {
        r.faceHolds = nearest.BestHolds(tw, s);
    }
    return r;
}

// the result written in floats: endpos from the original, unmodified start and end and the fraction in Real; for a
// model placed at origin, the plane hit written in the world's frame
template <typename Real> void WriteTrace(traceResult_t& trace, const TraceResult<Real>& r, const Sweep& sweep, const Vec3* origin = nullptr) noexcept
{
    trace = traceResult_t{};
    trace.startsolid = r.startSolid ? 1 : 0;
    trace.allsolid = r.allSolid ? 1 : 0;
    trace.fraction = TraceFraction(r.fraction);
    trace.contents = r.contents;
    if (r.hit) {
        const Contact<Real>& c = *r.hit;
        const Vec3T<Real> normal = Normal(c.plane);
        trace.plane.normal[0] = static_cast<float>(normal[0]);
        trace.plane.normal[1] = static_cast<float>(normal[1]);
        trace.plane.normal[2] = static_cast<float>(normal[2]);
        // normal . (x - origin) = the plane's distance in the model's frame; moved, the plane keeps its normal, so its
        // type and sign bits, those of its normal in floats
        trace.plane.dist = static_cast<float>(origin == nullptr ? c.plane[3] : c.plane[3] + Dot<Real>(normal, *origin));
        trace.plane.type = c.type;
        trace.plane.signbits = c.signbits;
        trace.surfaceFlags = c.surfaceFlags;
        trace.contents = r.contents | c.contents;
    }

    if (r.fraction == 1) {
        trace.endpos[0] = sweep.end[0];
        trace.endpos[1] = sweep.end[1];
        trace.endpos[2] = sweep.end[2];
    }
    else {
        for (std::size_t i = 0; i < 3; i++) {
            const auto start = static_cast<Real>(sweep.start[i]);
            trace.endpos[i] = static_cast<float>(start + (r.fraction * (static_cast<Real>(sweep.end[i]) - start)));
        }
    }

    // If allsolid is set (was entirely inside something solid), the plane is not valid. If fraction == 1.0, we never
    // hit anything, and thus the plane is not valid. Otherwise, the normal on the plane should have unit length.
    assert(trace.allsolid != 0 || r.fraction == 1 || !r.hit || Dot<double>(trace.plane.normal, trace.plane.normal) > 0.9999);
}

// whether a model placed with these angles is turned: traced through its copy turned to the world's axes (turn.cpp)
[[nodiscard]] inline bool IsTurned(const Vec3& angles) noexcept
{
    return angles[0] != 0 || angles[1] != 0 || angles[2] != 0;
}

// a sweep through a model placed at origin, not turned: traceInModel(the sweep in the model's frame) gives the result;
// details, when given, what the trace tells besides traceResult_t
template <typename Real, std::invocable<const SweepT<Real>&> TraceInModel>
void PlacedTrace(traceResult_t& trace, const Sweep& sweep, const Vec3& origin, TraceInModel traceInModel, traceDetails_t* details = nullptr) noexcept
{
    // adjust so that mins and maxs are always symmetric, which avoids some complications with plane expanding
    SweepT<Real> local{.start = {}, .end = {}, .mins = {}, .maxs = {}, .mask = sweep.mask};
    for (std::size_t i = 0; i < 3; i++) {
        const auto mins = static_cast<Real>(sweep.mins[i]);
        const auto maxs = static_cast<Real>(sweep.maxs[i]);
        const Real offset = (mins + maxs) * static_cast<Real>(0.5);
        local.mins[i] = mins - offset;
        local.maxs[i] = maxs - offset;
        // subtract origin offset
        local.start[i] = (static_cast<Real>(sweep.start[i]) + offset) - static_cast<Real>(origin[i]);
        local.end[i] = (static_cast<Real>(sweep.end[i]) + offset) - static_cast<Real>(origin[i]);
    }

    // sweep the box through the model; the collision plane moved by the origin, and endpos computed again from the
    // original start and end, since the model's frame has an offset
    const TraceResult<Real> r = traceInModel(local);
    WriteTrace(trace, r, sweep, &origin);
    if (details != nullptr) {
        *details = {.startContents = r.contents, .faceHolds = r.faceHolds, .startDepth = static_cast<double>(r.startDepth)};
    }
}

// the point in the frame of a model placed at origin
template <typename Real> [[nodiscard]] Vec3T<Real> ToPlacedFrame(const Vec3& p, const Vec3& origin) noexcept
{
    return Subtract(ToReal<Real>(p), ToReal<Real>(origin));
}

// the contents of a brush model's brushes that hold the point
template <typename Real> [[nodiscard]] contentsFlags_t LeafPointContents(const Geometry& g, const Leaf& leaf, const Vec3T<Real>& p) noexcept
{
    auto contents = contentsFlags_t::CONTENTS_NONE;
    for (int k = 0; k < leaf.numBrushes; k++) {
        const Brush& b = g.brushes[static_cast<std::size_t>(g.leafBrushes[Index(leaf.firstBrush, k)])];
        if (InBrush(g, b, p)) {
            contents |= b.contents;
        }
    }
    return contents;
}

} // namespace collision::detail
