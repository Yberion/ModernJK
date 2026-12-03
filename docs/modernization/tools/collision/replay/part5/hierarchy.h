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

#pragma once

// hierarchy.h -- the world's brushes and patches in a bounding volume hierarchy of eight children per node, built once
// when the map is read (load.cpp) and walked by the traces nearest child first (trace.cpp). A node is four cache lines
// of 256 bytes: its children's boxes, each coordinate of the eight in a row, so that the swept box is tested against
// them at once: four at a time with SSE2 on x86-64 and NEON on arm64, the eight in one with AVX2 where the processor has
// it, chosen when the map is read; with no NaN in the lanes, so that every path finds the same children. The tree only
// finds the brushes and patches a trace may hit; their own tests decide, and since a trace's result does not depend on
// the order they are tested in, it depends neither on the tree nor on the path. For example, the children of the root a
// trace enters:
//
//     const SweptBox box{.start = tw.start, .end = tw.end, .extents = tw.size[1]};
//     const RayValues ray = *MakeRay(box, g.hierarchy.magnitude);
//     const ChildHits hits = HitChildren(g.hierarchy.nodes[0], Broadcast(ray), 1.0f); // hits.mask: a bit per child
//
// The tree is built the same on every compiler and system: the same float operations, a stable partition, ties broken
// by the primitives' numbers.

#include "geometry.h"
#include "trace_work.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#if defined(__x86_64__) || defined(_M_X64)
#include <immintrin.h>
#elif defined(__aarch64__) || defined(_M_ARM64)
#include <arm_neon.h>
#else
#error "the collision's hierarchy needs SSE2 or NEON"
#endif

// a function compiled for AVX2 whatever the rest: what GCC and clang inline into it is compiled for it alone, so that
// no copy of a shared function built with AVX2 can reach a processor without it; MSVC compiles AVX2's intrinsics in any
// function. And a walk always inlined into its caller, so that the AVX2 walk's whole body is compiled for AVX2
#if defined(_MSC_VER) && !defined(__clang__)
#define COLLISION_TARGET_AVX2
#define COLLISION_ALWAYS_INLINE __forceinline
#else
#define COLLISION_TARGET_AVX2 [[gnu::target("avx2")]]
#define COLLISION_ALWAYS_INLINE [[gnu::always_inline]] inline
#endif

namespace collision_part5::detail {

// how far beyond a child's box, widened by the swept box's half extents, its test reaches: more than a brush's own
// reach (SURFACE_CLIP_EPSILON, 0.125), and more than the rounding of the test's coordinates, which grows with the
// largest coordinate M of the trace (each subtraction and product a few units in the last place of M: under M * 2^-20
// in all), so the margin is HIERARCHY_MARGIN + M * HIERARCHY_MARGIN_PER_UNIT (1.125 at 65,536 units); no brush a trace
// can hit is left out, a wider test only costs candidates
inline constexpr float HIERARCHY_MARGIN = 1.0f;
inline constexpr float HIERARCHY_MARGIN_PER_UNIT = 0x1p-19f;

// a trace with a coordinate beyond this, or not finite (no game's trace has one), tests every primitive, as the BSP
// walk took both sides of every node then; within it, a move's inverse is a normal float
inline constexpr float HIERARCHY_COORDINATE_LIMIT = 0x1p30f;

// the most pending children of a trace's walk: all but one for each level of nodes, and the root
inline constexpr std::size_t HIERARCHY_STACK = 256;
inline constexpr int HIERARCHY_MAX_DEPTH = static_cast<int>((HIERARCHY_STACK - 1) / (HIERARCHY_WIDTH - 1));

// a move of zero along an axis takes this inverse: a coordinate's difference within 2^31 units times it stays below
// the largest float, so that a slab's test never multiplies zero by an infinity (a NaN)
inline constexpr float INVERSE_LIMIT = 0x1p96f;

// the hierarchy over a map's model 0: the world's, the brushes and patches of its BSP tree (the leaves reached from
// node 0: the file's brush models have leaves of their own, outside it); a sub-BSP's, those its leaf lists
[[nodiscard]] Hierarchy BuildHierarchy(const Geometry& g, const Model& model, const HierarchyOptions& options);

// whether the processor and the system run AVX2's instructions
[[nodiscard]] bool ProcessorHasAvx2() noexcept;

// the segment and the swept box along each axis x, y, z: a child's low side, widened by the reach (the swept box's half
// extent and the margin), is entered at (side + low) * inverse, its high side at (side + high) * inverse
struct RayValues {
    Vec3 low{};     // - the reach - the segment's start
    Vec3 high{};    // the reach - the segment's start
    Vec3 inverse{}; // 1 / the move, at most INVERSE_LIMIT: never infinite
};

// what the walk needs of a trace: the box's centre at the start and at the end, and its corner around the centre (its
// half extents; negative along an axis for a box given with a corner past the other)
struct SweptBox {
    Vec3D start{};
    Vec3D end{};
    Vec3D extents{};
};

// the ray of a trace, for a tree whose boxes' coordinates are of treeMagnitude: its coordinates (its start, its end, its
// box's half extents) rounded to floats, its margin from the largest of them; none when one is beyond
// HIERARCHY_COORDINATE_LIMIT or not finite
[[nodiscard]] std::optional<RayValues> MakeRay(const SweptBox& box, float treeMagnitude) noexcept;

// the children of a node the segment enters: a bit per child (child i: bit i), and where it enters each, as a fraction
// of the trace, below 0 when it starts inside
struct ChildHits {
    unsigned mask = 0;
    std::array<float, HIERARCHY_WIDTH> entry{};
};

#if defined(__x86_64__) || defined(_M_X64)
using Lanes = __m128;
#else
using Lanes = float32x4_t;
#endif

// GCC drops the may_alias attribute of __m128 and __m256 from a template's argument and warns (-Wignored-attributes):
// harmless for the arrays of lanes, which only hold the values the intrinsics load and store
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wignored-attributes"
#endif
// the ray in four lanes
struct NodeRay {
    std::array<Lanes, 3> low{};
    std::array<Lanes, 3> high{};
    std::array<Lanes, 3> inverse{};
};
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic pop
#endif

#if defined(__x86_64__) || defined(_M_X64)

[[nodiscard]] inline NodeRay Broadcast(const RayValues& ray) noexcept
{
    NodeRay lanes;
    for (std::size_t i = 0; i < 3; i++) {
        lanes.low[i] = _mm_set1_ps(ray.low[i]);
        lanes.high[i] = _mm_set1_ps(ray.high[i]);
        lanes.inverse[i] = _mm_set1_ps(ray.inverse[i]);
    }
    return lanes;
}

// the children whose box, widened by the ray's reach, the segment enters at or before limit and leaves at or after its
// start, four at a time, each group's entries written in place; empty children are among them, their kind tells
[[nodiscard]] inline ChildHits HitChildren(const HierarchyNode& node, const NodeRay& ray, float limit) noexcept
{
    ChildHits hits;
    const Lanes limits = _mm_set1_ps(limit);
    for (std::size_t group = 0; group < HIERARCHY_WIDTH; group += 4) {
        Lanes near = _mm_set1_ps(-INVERSE_LIMIT);
        Lanes far = _mm_set1_ps(INVERSE_LIMIT);
        for (std::size_t i = 0; i < 3; i++) {
            const Lanes low = _mm_load_ps(std::span(node.min[i]).subspan(group, 4).data());
            const Lanes high = _mm_load_ps(std::span(node.max[i]).subspan(group, 4).data());
            const Lanes t0 = _mm_mul_ps(_mm_add_ps(low, ray.low[i]), ray.inverse[i]);
            const Lanes t1 = _mm_mul_ps(_mm_add_ps(high, ray.high[i]), ray.inverse[i]);
            near = _mm_max_ps(near, _mm_min_ps(t0, t1));
            far = _mm_min_ps(far, _mm_max_ps(t0, t1));
        }
        const Lanes hit = _mm_and_ps(_mm_and_ps(_mm_cmple_ps(near, far), _mm_cmpge_ps(far, _mm_setzero_ps())), _mm_cmple_ps(near, limits));
        _mm_storeu_ps(std::span(hits.entry).subspan(group, 4).data(), near);
        hits.mask |= static_cast<unsigned>(_mm_movemask_ps(hit)) << group;
    }
    return hits;
}

// the ray in eight lanes
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wignored-attributes" // as for NodeRay
#endif
struct WideRay {
    std::array<__m256, 3> low{};
    std::array<__m256, 3> high{};
    std::array<__m256, 3> inverse{};
};
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic pop
#endif

COLLISION_TARGET_AVX2 [[nodiscard]] inline WideRay BroadcastWide(const RayValues& ray) noexcept
{
    WideRay lanes;
    for (std::size_t i = 0; i < 3; i++) {
        lanes.low[i] = _mm256_set1_ps(ray.low[i]);
        lanes.high[i] = _mm256_set1_ps(ray.high[i]);
        lanes.inverse[i] = _mm256_set1_ps(ray.inverse[i]);
    }
    return lanes;
}

// the same as HitChildren, the eight children in one, with AVX2's instructions: the same operations on each lane
COLLISION_TARGET_AVX2 [[nodiscard]] inline ChildHits HitChildren(const HierarchyNode& node, const WideRay& ray, float limit) noexcept
{
    __m256 near = _mm256_set1_ps(-INVERSE_LIMIT);
    __m256 far = _mm256_set1_ps(INVERSE_LIMIT);
    for (std::size_t i = 0; i < 3; i++) {
        const __m256 t0 = _mm256_mul_ps(_mm256_add_ps(_mm256_load_ps(node.min[i].data()), ray.low[i]), ray.inverse[i]);
        const __m256 t1 = _mm256_mul_ps(_mm256_add_ps(_mm256_load_ps(node.max[i].data()), ray.high[i]), ray.inverse[i]);
        near = _mm256_max_ps(near, _mm256_min_ps(t0, t1));
        far = _mm256_min_ps(far, _mm256_max_ps(t0, t1));
    }
    const __m256 hit = _mm256_and_ps(_mm256_and_ps(_mm256_cmp_ps(near, far, _CMP_LE_OQ), _mm256_cmp_ps(far, _mm256_setzero_ps(), _CMP_GE_OQ)),
                                     _mm256_cmp_ps(near, _mm256_set1_ps(limit), _CMP_LE_OQ));
    ChildHits hits;
    _mm256_storeu_ps(hits.entry.data(), near);
    hits.mask = static_cast<unsigned>(_mm256_movemask_ps(hit));
    return hits;
}

#else

[[nodiscard]] inline NodeRay Broadcast(const RayValues& ray) noexcept
{
    NodeRay lanes;
    for (std::size_t i = 0; i < 3; i++) {
        lanes.low[i] = vdupq_n_f32(ray.low[i]);
        lanes.high[i] = vdupq_n_f32(ray.high[i]);
        lanes.inverse[i] = vdupq_n_f32(ray.inverse[i]);
    }
    return lanes;
}

[[nodiscard]] inline ChildHits HitChildren(const HierarchyNode& node, const NodeRay& ray, float limit) noexcept
{
    ChildHits hits;
    const Lanes limits = vdupq_n_f32(limit);
    constexpr std::array<std::uint32_t, 4> BITS{1, 2, 4, 8};
    for (std::size_t group = 0; group < HIERARCHY_WIDTH; group += 4) {
        Lanes near = vdupq_n_f32(-INVERSE_LIMIT);
        Lanes far = vdupq_n_f32(INVERSE_LIMIT);
        for (std::size_t i = 0; i < 3; i++) {
            const Lanes low = vld1q_f32(std::span(node.min[i]).subspan(group, 4).data());
            const Lanes high = vld1q_f32(std::span(node.max[i]).subspan(group, 4).data());
            const Lanes t0 = vmulq_f32(vaddq_f32(low, ray.low[i]), ray.inverse[i]);
            const Lanes t1 = vmulq_f32(vaddq_f32(high, ray.high[i]), ray.inverse[i]);
            near = vmaxq_f32(near, vminq_f32(t0, t1));
            far = vminq_f32(far, vmaxq_f32(t0, t1));
        }
        const uint32x4_t hit = vandq_u32(vandq_u32(vcleq_f32(near, far), vcgeq_f32(far, vdupq_n_f32(0.0f))), vcleq_f32(near, limits));
        vst1q_f32(std::span(hits.entry).subspan(group, 4).data(), near);
        hits.mask |= vaddvq_u32(vandq_u32(hit, vld1q_u32(BITS.data()))) << group;
    }
    return hits;
}

#endif

} // namespace collision_part5::detail
