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

#include "trace.h"

#include "vertex.h"
#include "tree.h"

#include <shared/qcommon/q_libm.h>
#include <shared/rd-common/mdx_format.h>

#include <algorithm>
#include <bit>
#include <cassert>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <utility>
#include <array>
#include <span>

#if defined(__x86_64__) || defined(_M_X64)
#include <immintrin.h>
#elif defined(__aarch64__) || defined(_M_ARM64)
#include <arm_neon.h>
#else
#error "Ghoul2's triangles' tree needs SSE2 or NEON"
#endif

namespace ghoul2 {

namespace {

using Vec = std::array<double, 3>;
using Triangle = std::array<Vec, 3>; // its corners a b c

// the sweep in double: a sphere of radius r whose centre moves from s to s + d
struct SweptSphere {
    Vec s{};
    Vec d{};
    double r = 0;
};

[[nodiscard]] constexpr Vec Sub(const Vec& a, const Vec& b) noexcept
{
    return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
}

[[nodiscard]] constexpr Vec Add(const Vec& a, const Vec& b) noexcept
{
    return {a[0] + b[0], a[1] + b[1], a[2] + b[2]};
}

[[nodiscard]] constexpr Vec Scale(const Vec& a, double s) noexcept
{
    return {a[0] * s, a[1] * s, a[2] * s};
}

[[nodiscard]] constexpr double Dot(const Vec& a, const Vec& b) noexcept
{
    return (a[0] * b[0]) + (a[1] * b[1]) + (a[2] * b[2]);
}

[[nodiscard]] constexpr Vec Cross(const Vec& a, const Vec& b) noexcept
{
    return {(a[1] * b[2]) - (a[2] * b[1]), (a[2] * b[0]) - (a[0] * b[2]), (a[0] * b[1]) - (a[1] * b[0])};
}

[[nodiscard]] Vec ToVec(std::array<float, 3> v) noexcept
{
    return {static_cast<double>(v[0]), static_cast<double>(v[1]), static_cast<double>(v[2])};
}

// the point of triangle a b c nearest p, with the weights of a and b there (Ericson, Real-Time Collision Detection
// 5.1.5, ClosestPtPointTriangle)
struct Closest {
    Vec point{};
    double u = 0; // weight of a
    double v = 0; // weight of b
};

[[nodiscard]] Closest ClosestOnTriangle(const Vec& p, const Vec& a, const Vec& b, const Vec& c) noexcept
{
    const Vec ab = Sub(b, a);
    const Vec ac = Sub(c, a);
    const Vec ap = Sub(p, a);
    const double d1 = Dot(ab, ap);
    const double d2 = Dot(ac, ap);
    if (d1 <= 0 && d2 <= 0) {
        return {.point = a, .u = 1, .v = 0};
    }
    const Vec bp = Sub(p, b);
    const double d3 = Dot(ab, bp);
    const double d4 = Dot(ac, bp);
    if (d3 >= 0 && d4 <= d3) {
        return {.point = b, .u = 0, .v = 1};
    }
    const double vc = (d1 * d4) - (d3 * d2);
    if (vc <= 0 && d1 >= 0 && d3 <= 0) {
        const double t = d1 / (d1 - d3);
        return {.point = Add(a, Scale(ab, t)), .u = 1 - t, .v = t};
    }
    const Vec cp = Sub(p, c);
    const double d5 = Dot(ab, cp);
    const double d6 = Dot(ac, cp);
    if (d6 >= 0 && d5 <= d6) {
        return {.point = c, .u = 0, .v = 0};
    }
    const double vb = (d5 * d2) - (d1 * d6);
    if (vb <= 0 && d2 >= 0 && d6 <= 0) {
        const double t = d2 / (d2 - d6);
        return {.point = Add(a, Scale(ac, t)), .u = 1 - t, .v = 0};
    }
    const double va = (d3 * d6) - (d5 * d4);
    if (va <= 0 && (d4 - d3) >= 0 && (d5 - d6) >= 0) {
        const double t = (d4 - d3) / ((d4 - d3) + (d5 - d6));
        return {.point = Add(b, Scale(Sub(c, b), t)), .u = 0, .v = 1 - t};
    }
    const double sum = va + vb + vc;
    if (!(sum > 0)) {
        // a triangle without area: the nearest of its edges' points
        const auto onSegment = [&p](const Vec& from, const Vec& to) noexcept {
            const Vec e = Sub(to, from);
            const double ee = Dot(e, e);
            const double t = ee > 0 ? Q_fmin(Q_fmax(Dot(Sub(p, from), e) / ee, 0.0), 1.0) : 0.0;
            return std::pair{Add(from, Scale(e, t)), t};
        };
        const auto [pab, tab] = onSegment(a, b);
        const auto [pbc, tbc] = onSegment(b, c);
        const auto [pca, tca] = onSegment(c, a);
        Closest best{.point = pab, .u = 1 - tab, .v = tab};
        const auto distance = [&p](const Vec& q) noexcept { return Dot(Sub(p, q), Sub(p, q)); };
        if (distance(pbc) < distance(best.point)) {
            best = {.point = pbc, .u = 0, .v = 1 - tbc};
        }
        if (distance(pca) < distance(best.point)) {
            best = {.point = pca, .u = tca, .v = 0};
        }
        return best;
    }
    const double v = vb / sum;
    const double w = vc / sum;
    return {.point = Add(a, Add(Scale(ab, v), Scale(ac, w))), .u = 1 - v - w, .v = v};
}

// the first time in [0, 1] the point s + t d is at distance r of the line of the triangle's edge from corner p0 to the
// next, p1, its foot within the edge (Ericson 5.3.7, the cylinder without its caps, which the corners' spheres replace)
[[nodiscard]] std::optional<double> SegmentAgainstCylinder(const SweptSphere& sphere, const Triangle& corners, std::size_t edge) noexcept
{
    const auto& [s, d, r] = sphere;
    const Vec& p0 = corners[edge];
    const Vec& p1 = corners[(edge + 1) % 3];
    const Vec n = Sub(p1, p0);
    const Vec m = Sub(s, p0);
    const double nn = Dot(n, n);
    const double nd = Dot(n, d);
    const double mn = Dot(m, n);
    const double a = (nn * Dot(d, d)) - (nd * nd);
    if (!(a > 0)) {
        return std::nullopt; // along the edge's line: its corners decide
    }
    const double b = (nn * Dot(m, d)) - (mn * nd);
    const double c = (nn * Dot(m, m)) - (mn * mn) - (r * r * nn);
    const double disc = (b * b) - (a * c);
    if (!(disc >= 0)) { // negative, or not a number (a corner not a number)
        return std::nullopt;
    }
    const double t = (-b - Q_sqrt(disc)) / a;
    if (Q_isnan(t) != 0 || t < 0 || t > 1) {
        return std::nullopt;
    }
    const double along = mn + (t * nd);
    if (Q_isnan(along) != 0 || along < 0 || along > nn) {
        return std::nullopt;
    }
    return t;
}

// the first time in [0, 1] the point s + t d is at distance r of p
[[nodiscard]] std::optional<double> SegmentAgainstSphere(const SweptSphere& sphere, const Vec& p) noexcept
{
    const auto& [s, d, r] = sphere;
    const Vec m = Sub(s, p);
    const double a = Dot(d, d);
    if (!(a > 0)) {
        return std::nullopt;
    }
    const double b = Dot(m, d);
    const double c = Dot(m, m) - (r * r);
    const double disc = (b * b) - (a * c);
    if (!(disc >= 0)) { // negative, or not a number (a corner not a number)
        return std::nullopt;
    }
    const double t = (-b - Q_sqrt(disc)) / a;
    if (Q_isnan(t) != 0 || t < 0 || t > 1) {
        return std::nullopt;
    }
    return t;
}

// whether p lies within the box of a b c, widened by a margin for p's rounding: a sliver's edge tests can all pass by
// their rounding for a point on its long edges' line far beyond it, which its box excludes
[[nodiscard]] bool WithinTriangleBox(const Vec& p, const Triangle& corners) noexcept
{
    const auto& [a, b, c] = corners;
    for (std::size_t i = 0; i < 3; i++) {
        const double lo = std::min({a[i], b[i], c[i]});
        const double hi = std::max({a[i], b[i], c[i]});
        const double margin = 1e-9 * std::max({Q_fabs(lo), Q_fabs(hi), Q_fabs(p[i]), 1.0});
        if (p[i] < lo - margin || p[i] > hi + margin) {
            return false;
        }
    }
    return true;
}

// the first contact time of the sweep with triangle a b c, if any
[[nodiscard]] std::optional<double> FirstContact(const SweptSphere& sphere, const Triangle& corners) noexcept
{
    const auto& [s, d, r] = sphere;
    const auto& [a, b, c] = corners;
    // the start already touching the triangle (within the radius of its plane first, the cheaper test)
    const auto touchesAtStart = [&] noexcept {
        const Vec gap = Sub(s, ClosestOnTriangle(s, a, b, c).point);
        return Dot(gap, gap) <= r * r;
    };
    const Vec cross = Cross(Sub(b, a), Sub(c, a));
    const double area = Q_sqrt(Dot(cross, cross));
    if (!(area > 0) && touchesAtStart()) {
        return 0.0;
    }
    if (area > 0) {
        const Vec n = Scale(cross, 1 / area);
        const double startDistance = Dot(n, Sub(s, a));
        if (Q_fabs(startDistance) <= r && touchesAtStart()) {
            return 0.0;
        }
        // the face: the plane moved out by the radius towards the start, approached and crossed with the contact
        // within the triangle (on the inner side of each edge, as the engines' segment test)
        const double nd = Dot(n, d);
        const double side = startDistance >= 0 ? r : -r;
        if (startDistance >= 0 ? nd < 0 : nd > 0) {
            const double t = (side - startDistance) / nd;
            if (t >= 0 && t <= 1) {
                const Vec p = Sub(Add(s, Scale(d, t)), Scale(n, side));
                if (Dot(Cross(Sub(b, a), Sub(p, a)), n) >= 0 && Dot(Cross(Sub(c, b), Sub(p, b)), n) >= 0 && Dot(Cross(Sub(a, c), Sub(p, c)), n) >= 0 &&
                    WithinTriangleBox(p, corners)) {
                    return t;
                }
            }
        }
    }
    if (!(r > 0)) {
        return std::nullopt; // a point touches a triangle by its face alone
    }
    std::optional<double> first;
    const auto keep = [&first](std::optional<double> t) noexcept {
        if (t && (!first || *t < *first)) {
            first = t;
        }
    };
    keep(SegmentAgainstCylinder(sphere, corners, 0));
    keep(SegmentAgainstCylinder(sphere, corners, 1));
    keep(SegmentAgainstCylinder(sphere, corners, 2));
    keep(SegmentAgainstSphere(sphere, a));
    keep(SegmentAgainstSphere(sphere, b));
    keep(SegmentAgainstSphere(sphere, c));
    return first;
}

// the sweep's radius, 0 for one below 0 or not a number, the triangles' test and the boxes' alike
[[nodiscard]] float RadiusOf(const Sweep& sweep) noexcept
{
    return sweep.radius > 0.0f ? sweep.radius : 0.0f;
}

// the sweep in double, and the surface it is tested against
struct SweepInput {
    SweptSphere sphere;
    std::span<const SkinnedVertex> vertices;
    std::span<const mdxmTriangle_t> triangles;

    SweepInput(const Sweep& sweep, std::span<const SkinnedVertex> v, std::span<const mdxmTriangle_t> t) noexcept
        : sphere{.s = ToVec(sweep.start), .d = Sub(ToVec(sweep.end), ToVec(sweep.start)), .r = static_cast<double>(RadiusOf(sweep))}, vertices(v), triangles(t)
    {
    }

    // the corners of triangle k
    [[nodiscard]] Triangle Corners(std::size_t k) const noexcept
    {
        const auto corner = [this, k](std::size_t i) noexcept { return ToVec(vertices[static_cast<std::size_t>(triangles[k].indexes[i])].position); };
        return {corner(0), corner(1), corner(2)};
    }
};

// the contact of the sweep with triangle k at time t: the triangle's point nearest the sphere's centre there
[[nodiscard]] Contact MakeContact(const SweepInput& in, std::size_t k, const Triangle& corners, double t) noexcept
{
    const auto& [a, b, c] = corners;
    const Vec centre = Add(in.sphere.s, Scale(in.sphere.d, t));
    const Closest q = ClosestOnTriangle(centre, a, b, c);
    const Vec cross = Cross(Sub(b, a), Sub(c, a));
    const bool front = Dot(cross, Sub(in.sphere.s, a)) < 0;
    Vec normal = Sub(centre, q.point);
    double length = Q_sqrt(Dot(normal, normal));
    if (!(length > 0)) {
        // a point on the face, or a degenerate triangle: the face's side the sweep came from
        normal = front ? Scale(cross, -1) : cross;
        length = Q_sqrt(Dot(normal, normal));
    }
    if (!(length > 0)) {
        normal = Scale(in.sphere.d, -1);
        length = Q_sqrt(Dot(normal, normal));
    }
    return Contact{.fraction = t,
                   .point = {static_cast<float>(q.point[0]), static_cast<float>(q.point[1]), static_cast<float>(q.point[2])},
                   .normal = {static_cast<float>(normal[0] / length), static_cast<float>(normal[1] / length), static_cast<float>(normal[2] / length)},
                   .triangle = static_cast<int>(k),
                   .frontFace = front,
                   .held = true,
                   .barycentricI = static_cast<float>(q.u),
                   .barycentricJ = static_cast<float>(q.v)};
}

// the boxes' test: the segment against a box widened by the sweep's radius and a margin beyond the floats' rounding of
// the test's coordinates, which grows with their largest magnitude M (each subtraction and product a few units in the
// last place of M: under M * 2^-19 in all); the exact test, in double from the same floats, then decides, so that no
// triangle it touches is left out
constexpr float TREE_MARGIN = 0x1p-10f;
constexpr float TREE_MARGIN_PER_UNIT = 0x1p-19f;
constexpr float TREE_COORDINATE_LIMIT = 0x1p30f;

// a move of zero along an axis takes this inverse: a coordinate's difference within 2^31 units times it stays below the
// largest float, so that a slab's test never multiplies zero by an infinity (a NaN)
constexpr float INVERSE_LIMIT = 0x1p96f;

// the segment along each axis: a box's low side, widened, entered at (side + low) * inverse, its high side at
// (side + high) * inverse
struct BoxRay {
    std::array<float, 3> low{};
    std::array<float, 3> high{};
    std::array<float, 3> inverse{};
};

// the children of a node whose box the segment enters at or before limit and leaves at or after its start: a bit per
// child, and where it enters each, four at a time, with no NaN in the lanes
struct ChildHits {
    unsigned mask = 0;
    std::array<float, TREE_WIDTH> entry{};
};

#if defined(__x86_64__) || defined(_M_X64)

[[nodiscard]] ChildHits HitChildren(const TreeBoxes& boxes, const BoxRay& ray, float limit) noexcept
{
    __m128 near = _mm_set1_ps(-INVERSE_LIMIT);
    __m128 far = _mm_set1_ps(INVERSE_LIMIT);
    for (std::size_t i = 0; i < 3; i++) {
        const __m128 inverse = _mm_set1_ps(ray.inverse[i]);
        const __m128 t0 = _mm_mul_ps(_mm_add_ps(_mm_loadu_ps(boxes.min[i].data()), _mm_set1_ps(ray.low[i])), inverse);
        const __m128 t1 = _mm_mul_ps(_mm_add_ps(_mm_loadu_ps(boxes.max[i].data()), _mm_set1_ps(ray.high[i])), inverse);
        near = _mm_max_ps(near, _mm_min_ps(t0, t1));
        far = _mm_min_ps(far, _mm_max_ps(t0, t1));
    }
    const __m128 hit = _mm_and_ps(_mm_and_ps(_mm_cmple_ps(near, far), _mm_cmpge_ps(far, _mm_setzero_ps())), _mm_cmple_ps(near, _mm_set1_ps(limit)));
    ChildHits hits;
    _mm_storeu_ps(hits.entry.data(), near);
    hits.mask = static_cast<unsigned>(_mm_movemask_ps(hit));
    return hits;
}

#else

[[nodiscard]] ChildHits HitChildren(const TreeBoxes& boxes, const BoxRay& ray, float limit) noexcept
{
    float32x4_t near = vdupq_n_f32(-INVERSE_LIMIT);
    float32x4_t far = vdupq_n_f32(INVERSE_LIMIT);
    for (std::size_t i = 0; i < 3; i++) {
        const float32x4_t inverse = vdupq_n_f32(ray.inverse[i]);
        const float32x4_t t0 = vmulq_f32(vaddq_f32(vld1q_f32(boxes.min[i].data()), vdupq_n_f32(ray.low[i])), inverse);
        const float32x4_t t1 = vmulq_f32(vaddq_f32(vld1q_f32(boxes.max[i].data()), vdupq_n_f32(ray.high[i])), inverse);
        near = vmaxq_f32(near, vminq_f32(t0, t1));
        far = vminq_f32(far, vmaxq_f32(t0, t1));
    }
    const uint32x4_t hit = vandq_u32(vandq_u32(vcleq_f32(near, far), vcgeq_f32(far, vdupq_n_f32(0.0f))), vcleq_f32(near, vdupq_n_f32(limit)));
    constexpr std::array<std::uint32_t, 4> BITS{1, 2, 4, 8};
    ChildHits hits;
    vst1q_f32(hits.entry.data(), near);
    hits.mask = vaddvq_u32(vandq_u32(hit, vld1q_u32(BITS.data())));
    return hits;
}

#endif

// the smallest float at or above x, so that a child entered at the nearest contact's fraction is not left out
[[nodiscard]] float FloatAtOrAbove(double x) noexcept
{
    const auto f = static_cast<float>(x);
    return static_cast<double>(f) < x ? Q_nextafterf(f, std::numeric_limits<float>::infinity()) : f;
}

// x < 0 ? -x : x, and whether it is within the limit (false for a NaN, as for an infinity)
[[nodiscard]] bool Within(float x, float& magnitude) noexcept
{
    const float a = std::max(x, -x);
    magnitude = std::max(magnitude, a);
    return a <= TREE_COORDINATE_LIMIT;
}

// the segment's ray for the boxes within a node's (the root's, or a surface's box in every lane): the margin from the
// largest magnitude of the sweep's and the node's coordinates; none when one of them is beyond TREE_COORDINATE_LIMIT or
// not finite
[[nodiscard]] std::optional<BoxRay> MakeBoxRay(const Sweep& sweep, const TreeBoxes& node) noexcept
{
    float magnitude = 0.0f;
    const float radius = RadiusOf(sweep);
    bool within = Within(radius, magnitude);
    for (std::size_t i = 0; i < 3; i++) {
        within = Within(sweep.start[i], magnitude) && within;
        within = Within(sweep.end[i], magnitude) && within;
        for (std::size_t c = 0; c < TREE_WIDTH; c++) {
            within = Within(node.min[i][c], magnitude) && within;
            within = Within(node.max[i][c], magnitude) && within;
        }
    }
    if (!within) {
        return std::nullopt;
    }
    const float reach = radius + TREE_MARGIN + (magnitude * TREE_MARGIN_PER_UNIT);
    BoxRay ray;
    for (std::size_t i = 0; i < 3; i++) {
        const float move = sweep.end[i] - sweep.start[i];
        ray.inverse[i] = move != 0.0f ? std::clamp(1.0f / move, -INVERSE_LIMIT, INVERSE_LIMIT) : INVERSE_LIMIT;
        ray.low[i] = -reach - sweep.start[i];
        ray.high[i] = reach - sweep.start[i];
    }
    return ray;
}

// the tree's leaves whose boxes the segment enters at or before limit(), nearest first, none entered beyond it:
// visit(k) for each of their triangles k in the leaves' order (limit() read again after each)
template <std::invocable<> Limit, std::invocable<std::size_t> Visit>
void WalkTree(const SurfacePose& surface, const BoxRay& ray, const Limit& limit, const Visit& visit) noexcept
{
    // the pending children, the nearest on top: a node's index or a leaf's triangles, where the segment enters it; at
    // most all but one of each level's children and the root
    struct Pending {
        std::uint32_t first;
        std::uint8_t count;
        bool leaf;
        float entry;
    };
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-member-init): each entry written whole before it is read, not cleared at each sweep
    std::array<Pending, ((TREE_WIDTH - 1) * (TREE_MAX_DEPTH + 1)) + 1> stack;
    std::size_t top = 0;
    stack[top++] = {.first = 0, .count = 0, .leaf = false, .entry = -INVERSE_LIMIT};
    while (top > 0) {
        const Pending p = stack[--top];
        if (p.entry > limit()) {
            continue;
        }
        if (p.leaf) {
            for (std::size_t j = p.first; j < p.first + p.count; j++) {
                visit(static_cast<std::size_t>(surface.order[j]));
            }
            continue;
        }
        const TreeNode& node = surface.nodes[p.first];
        const ChildHits hits = HitChildren(surface.boxes[p.first], ray, limit());
        unsigned mask = hits.mask & ((1U << node.children) - 1U);
        // the children entered, the farthest pushed first
        std::array<std::size_t, TREE_WIDTH> entered{};
        std::size_t n = 0;
        while (mask != 0) {
            const auto c = static_cast<std::size_t>(std::countr_zero(mask));
            mask &= mask - 1U;
            std::size_t at = n++;
            while (at > 0 && hits.entry[entered[at - 1]] < hits.entry[c]) {
                entered[at] = entered[at - 1];
                at--;
            }
            entered[at] = c;
        }
        for (std::size_t e = 0; e < n; e++) {
            const std::size_t c = entered[e];
            assert(top < stack.size()); // the tree's depth bounded by TREE_MAX_DEPTH
            stack[top++] = {.first = node.first[c], .count = node.count[c], .leaf = node.IsLeaf(c), .entry = hits.entry[c]};
        }
    }
}

} // namespace

bool SweepMayReach(const Sweep& sweep, const SurfaceBounds& bounds, double before) noexcept
{
    // the box in every lane, the nodes' own test
    TreeBoxes box;
    for (std::size_t i = 0; i < 3; i++) {
        box.min[i].fill(bounds.min[i]);
        box.max[i].fill(bounds.max[i]);
    }
    const std::optional<BoxRay> ray = MakeBoxRay(sweep, box);
    if (!ray) {
        return true;
    }
    return (HitChildren(box, *ray, FloatAtOrAbove(before)).mask & 1U) != 0;
}

bool SweepTriangles(const Sweep& sweep, std::span<const SkinnedVertex> vertices, std::span<const mdxmTriangle_t> triangles, Contact& nearest) noexcept
{
    const SweepInput in(sweep, vertices, triangles);
    bool found = false;
    for (std::size_t k = 0; k < triangles.size(); k++) {
        const Triangle corners = in.Corners(k);
        const std::optional<double> t = FirstContact(in.sphere, corners);
        if (!t || *t > nearest.fraction || (*t == nearest.fraction && nearest.held)) {
            continue;
        }
        nearest = MakeContact(in, k, corners, *t);
        found = true;
    }
    return found;
}

bool SweepTree(const Sweep& sweep, const SurfacePose& surface, Contact& nearest) noexcept
{
    assert(surface.boxes.size() >= surface.nodes.size());
    if (surface.nodes.empty()) {
        return false;
    }
    // the root's boxes for the margin, their coordinates checked with the sweep's (the unused children the first's)
    const std::optional<BoxRay> made = MakeBoxRay(sweep, surface.boxes[0]);
    if (!made) {
        return SweepTriangles(sweep, surface.vertices, surface.triangles, nearest);
    }
    const BoxRay& ray = *made;

    const SweepInput in(sweep, surface.vertices, surface.triangles);
    bool found = false;
    float limit = FloatAtOrAbove(nearest.fraction);
    WalkTree(
        surface, ray, [&limit] noexcept { return limit; },
        [&](std::size_t k) noexcept {
            const Triangle corners = in.Corners(k);
            const std::optional<double> t = FirstContact(in.sphere, corners);
            // SweepTriangles' rule whatever the order: nearer, or as near and the first in the surface's order
            // (before the one found here, or the first at all when there was no contact yet)
            const bool beforeTheOneFoundHere = found && std::cmp_less(k, nearest.triangle);
            if (!t || *t > nearest.fraction || (*t == nearest.fraction && nearest.held && !beforeTheOneFoundHere)) {
                return;
            }
            nearest = MakeContact(in, k, corners, *t);
            found = true;
            limit = FloatAtOrAbove(nearest.fraction);
        });
    return found;
}

bool SweepTrianglesFarthest(const Sweep& sweep, std::span<const SkinnedVertex> vertices, std::span<const mdxmTriangle_t> triangles, Contact& farthest) noexcept
{
    const SweepInput in(sweep, vertices, triangles);
    bool found = false;
    for (std::size_t k = 0; k < triangles.size(); k++) {
        const Triangle corners = in.Corners(k);
        const std::optional<double> t = FirstContact(in.sphere, corners);
        if (!t || (farthest.held && *t <= farthest.fraction)) {
            continue;
        }
        farthest = MakeContact(in, k, corners, *t);
        found = true;
    }
    return found;
}

bool SweepTreeFarthest(const Sweep& sweep, const SurfacePose& surface, Contact& farthest) noexcept
{
    assert(surface.boxes.size() >= surface.nodes.size());
    if (surface.nodes.empty()) {
        return false;
    }
    const std::optional<BoxRay> made = MakeBoxRay(sweep, surface.boxes[0]);
    if (!made) {
        return SweepTrianglesFarthest(sweep, surface.vertices, surface.triangles, farthest);
    }

    const SweepInput in(sweep, surface.vertices, surface.triangles);
    bool found = false;
    // every box the segment enters along the whole sweep
    WalkTree(
        surface, *made, [] noexcept { return 1.0f; },
        [&](std::size_t k) noexcept {
            const Triangle corners = in.Corners(k);
            const std::optional<double> t = FirstContact(in.sphere, corners);
            // SweepTrianglesFarthest's rule whatever the order: farther, or as far and the first in the surface's
            // order (before the one found here)
            const bool beforeTheOneFoundHere = found && std::cmp_less(k, farthest.triangle);
            if (!t || (farthest.held && (*t < farthest.fraction || (*t == farthest.fraction && !beforeTheOneFoundHere)))) {
                return;
            }
            farthest = MakeContact(in, k, corners, *t);
            found = true;
        });
    return found;
}

} // namespace ghoul2
