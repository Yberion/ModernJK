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

// trace.cpp -- the traces (collision.h): a box swept against the world's brushes and patches its hierarchy finds
// (hierarchy.h), or against a brush model's, listed in its leaf; each brush tested plane by plane and each patch facet
// by facet. The tests' arithmetic is Quake 3's and Jedi Academy's, to the bit: each conversion to double is written
// where the engine's code had it implicitly (SURFACE_CLIP_EPSILON is a double, as 1.0 and 0.5), in the same order.
// Each brush and patch is tested on its own, from the whole move, and the trace keeps the nearest by a rule that does
// not depend on the order they come in (Nearest): of those hit at the same fraction, the one whose face holds the
// swept box's centre there, then the brushes before the patches, then the lowest number; the box starts in solid when
// it starts in any of them.

#include "collision.h"
#include "hierarchy.h"
#include "oracle.h"
#include "patch.h"
#include "trace_work.h"

#include <shared/qcommon/q_enum.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace collision_part2 {

namespace detail {

namespace {

[[nodiscard]] bool BoxMissesBrush(const TraceWork& tw, const Brush& brush) noexcept
{
    return tw.bounds.mins[0] > brush.bounds.maxs[0] || tw.bounds.mins[1] > brush.bounds.maxs[1] || tw.bounds.mins[2] > brush.bounds.maxs[2] ||
           tw.bounds.maxs[0] < brush.bounds.mins[0] || tw.bounds.maxs[1] < brush.bounds.mins[1] || tw.bounds.maxs[2] < brush.bounds.mins[2];
}

[[nodiscard]] const cplane_t& SidePlane(const Geometry& g, const Brush& brush, int i) noexcept
{
    return g.sides[Index(brush.firstSide, i)].plane;
}

void TestBoxInBrush(const TraceWork& tw, traceResult_t& trace, const Geometry& g, const Brush& brush) noexcept
{
    if (brush.numSides == 0) {
        return;
    }

    // special test for axial
    if (BoxMissesBrush(tw, brush)) {
        return;
    }

    // the first six planes are the axial planes, so we only need to test the remainder
    for (int i = 6; i < brush.numSides; i++) {
        const cplane_t& plane = SidePlane(g, brush, i);

        // adjust the plane distance appropriately for mins/maxs
        const float dist = plane.dist - Dot(tw.offsets[plane.signbits], plane.normal);

        const float d1 = Dot(tw.start, plane.normal) - dist;

        // if completely in front of face, no intersection
        if (d1 > 0) {
            return;
        }
    }

    // inside this brush
    trace.allsolid = 1;
    trace.startsolid = 1;
    trace.fraction = 0;
    trace.contents = brush.contents;
}

// a brush model's position test: the first brush or patch of its list that holds the box
void TestInLeaf(const TraceWork& tw, traceResult_t& trace, const Geometry& g, const Leaf& leaf) noexcept
{
    // test box position against all brushes in the leaf
    for (int k = 0; k < leaf.numBrushes; k++) {
        const Brush& b = g.brushes[static_cast<std::size_t>(g.leafBrushes[Index(leaf.firstBrush, k)])];
        if (!Any(b.contents & tw.contents)) {
            continue;
        }

        TestBoxInBrush(tw, trace, g, b);
        if (trace.allsolid != 0) {
            return;
        }
    }

    // test against all patches
    for (int k = 0; k < leaf.numPatches; k++) {
        const Patch& patch = g.patches[static_cast<std::size_t>(g.leafPatches[Index(leaf.firstPatch, k)])];
        if (!Any(patch.contents & tw.contents)) {
            continue;
        }

        if (PositionTestInPatchCollide(tw, patch.collide)) {
            trace.allsolid = 1;
            trace.startsolid = 1;
            trace.fraction = 0;
            trace.contents = patch.contents;
            return;
        }
    }
}

// the distances of the swept box's start and end in front of four planes of a brush, each plane moved out by the
// box's corner that meets it first: for each lane, the operations of the engine's plane test, in its order,
//     dist = plane.dist - DotProduct(offsets[plane.signbits], plane.normal)
//     d1 = DotProduct(start, plane.normal) - dist, d2 = DotProduct(end, plane.normal) - dist
// each DotProduct (x0 * y0 + x1 * y1) + x2 * y2, so that every lane is the scalar test's result to the bit
struct PlaneDistances {
    std::array<float, 4> start{};
    std::array<float, 4> end{};
};

// the trace's vectors, each coordinate in the four lanes
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wignored-attributes" // as for NodeRay (hierarchy.h)
#endif
struct SweepLanes {
    std::array<Lanes, 3> start{};
    std::array<Lanes, 3> end{};
    std::array<Lanes, 3> low{};  // the box's corner of a positive normal's component: size[0]
    std::array<Lanes, 3> high{}; // of a negative one: size[1]
};
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic pop
#endif

#if defined(__x86_64__) || defined(_M_X64)

[[nodiscard]] SweepLanes MakeSweepLanes(const TraceWork& tw) noexcept
{
    SweepLanes lanes;
    for (std::size_t i = 0; i < 3; i++) {
        lanes.start[i] = _mm_set1_ps(tw.start[i]);
        lanes.end[i] = _mm_set1_ps(tw.end[i]);
        lanes.low[i] = _mm_set1_ps(tw.size[0][i]);
        lanes.high[i] = _mm_set1_ps(tw.size[1][i]);
    }
    return lanes;
}

[[nodiscard]] PlaneDistances Distances(const PlaneGroup& group, const SweepLanes& lanes) noexcept
{
    const Lanes nx = _mm_loadu_ps(group.normalX.data());
    const Lanes ny = _mm_loadu_ps(group.normalY.data());
    const Lanes nz = _mm_loadu_ps(group.normalZ.data());
    const auto signbits = std::bit_cast<__m128i>(group.signbits);
    // the corner's component i: size[1] where the plane's sign bit i is set, size[0] elsewhere
    const auto corner = [&](std::size_t i) noexcept {
        const __m128i bit = _mm_set1_epi32(static_cast<int>(1U << i));
        const Lanes negative = _mm_castsi128_ps(_mm_cmpeq_epi32(_mm_and_si128(signbits, bit), bit));
        return _mm_or_ps(_mm_and_ps(negative, lanes.high[i]), _mm_andnot_ps(negative, lanes.low[i]));
    };
    const Lanes offset = _mm_add_ps(_mm_add_ps(_mm_mul_ps(corner(0), nx), _mm_mul_ps(corner(1), ny)), _mm_mul_ps(corner(2), nz));
    const Lanes dist = _mm_sub_ps(_mm_loadu_ps(group.dist.data()), offset);
    const Lanes d1 = _mm_sub_ps(_mm_add_ps(_mm_add_ps(_mm_mul_ps(lanes.start[0], nx), _mm_mul_ps(lanes.start[1], ny)), _mm_mul_ps(lanes.start[2], nz)), dist);
    const Lanes d2 = _mm_sub_ps(_mm_add_ps(_mm_add_ps(_mm_mul_ps(lanes.end[0], nx), _mm_mul_ps(lanes.end[1], ny)), _mm_mul_ps(lanes.end[2], nz)), dist);
    PlaneDistances d;
    _mm_storeu_ps(d.start.data(), d1);
    _mm_storeu_ps(d.end.data(), d2);
    return d;
}

#else

[[nodiscard]] SweepLanes MakeSweepLanes(const TraceWork& tw) noexcept
{
    SweepLanes lanes;
    for (std::size_t i = 0; i < 3; i++) {
        lanes.start[i] = vdupq_n_f32(tw.start[i]);
        lanes.end[i] = vdupq_n_f32(tw.end[i]);
        lanes.low[i] = vdupq_n_f32(tw.size[0][i]);
        lanes.high[i] = vdupq_n_f32(tw.size[1][i]);
    }
    return lanes;
}

[[nodiscard]] PlaneDistances Distances(const PlaneGroup& group, const SweepLanes& lanes) noexcept
{
    const Lanes nx = vld1q_f32(group.normalX.data());
    const Lanes ny = vld1q_f32(group.normalY.data());
    const Lanes nz = vld1q_f32(group.normalZ.data());
    const uint32x4_t signbits = vld1q_u32(group.signbits.data());
    // the corner's component i: size[1] where the plane's sign bit i is set, size[0] elsewhere
    const auto corner = [&](std::size_t i) noexcept {
        const uint32x4_t negative = vtstq_u32(signbits, vdupq_n_u32(1U << i));
        return vbslq_f32(negative, lanes.high[i], lanes.low[i]);
    };
    const Lanes offset = vaddq_f32(vaddq_f32(vmulq_f32(corner(0), nx), vmulq_f32(corner(1), ny)), vmulq_f32(corner(2), nz));
    const Lanes dist = vsubq_f32(vld1q_f32(group.dist.data()), offset);
    const Lanes d1 = vsubq_f32(vaddq_f32(vaddq_f32(vmulq_f32(lanes.start[0], nx), vmulq_f32(lanes.start[1], ny)), vmulq_f32(lanes.start[2], nz)), dist);
    const Lanes d2 = vsubq_f32(vaddq_f32(vaddq_f32(vmulq_f32(lanes.end[0], nx), vmulq_f32(lanes.end[1], ny)), vmulq_f32(lanes.end[2], nz)), dist);
    PlaneDistances d;
    vst1q_f32(d.start.data(), d1);
    vst1q_f32(d.end.data(), d2);
    return d;
}

#endif

// false when the box misses the whole brush (in front of this plane all the way); d1 and d2: the start's and the end's
// distances in front of the plane moved out by the box (Distances)
[[nodiscard]] bool PlaneCollision(TraceWork& tw, std::size_t sideIndex, float d1, float d2) noexcept
{
    if (d2 > 0.0f) {
        // endpoint is not in solid
        tw.getout = true;
    }
    if (d1 > 0.0f) {
        // startpoint is not in solid
        tw.startout = true;
    }

    // if completely in front of face, no intersection with the entire brush
    if ((d1 > 0.0f) && ((static_cast<double>(d2) >= SURFACE_CLIP_EPSILON) || (d2 >= d1))) {
        return false;
    }

    // if it doesn't cross the plane, the plane isn't relevant
    if ((d1 <= 0.0f) && (d2 <= 0.0f)) {
        return true;
    }

    // crosses face; the fraction compared before it is divided, as Jedi Academy's multiplayer did
    if (d1 > d2) { // enter
        auto f = static_cast<float>(static_cast<double>(d1) - SURFACE_CLIP_EPSILON);
        if (f < 0.0f) {
            f = 0.0f;
            if (f > tw.enterFrac) {
                tw.enterFrac = f;
                tw.leadSide = sideIndex;
            }
        }
        else if (f > tw.enterFrac * (d1 - d2)) {
            tw.enterFrac = f / (d1 - d2);
            tw.leadSide = sideIndex;
        }
    }
    else { // leave
        auto f = static_cast<float>(static_cast<double>(d1) + SURFACE_CLIP_EPSILON);
        if (f < (d1 - d2)) {
            f = 1.0f;
            tw.leaveFrac = std::min(tw.leaveFrac, f);
        }
        else if (f > tw.leaveFrac * (d1 - d2)) {
            tw.leaveFrac = f / (d1 - d2);
        }
    }
    return true;
}

// where the box enters a brush: the fraction and the side
struct BrushEntry {
    float fraction = 1.0f;
    std::size_t side = 0; // in Geometry::sides
};

// what a brush's test finds: whether the box starts in it, whether it stays in it the whole way, where it enters it
struct BrushContact {
    bool startSolid = false;
    bool allSolid = false;
    std::optional<BrushEntry> entry;
};

// the brush's planes against the trace: the latest time the trace crosses a plane towards the interior and the
// earliest time it crosses one towards the exterior
[[nodiscard]] BrushContact TestBrush(TraceWork& tw, const Geometry& g, const Brush& brush) noexcept
{
    tw.enterFrac = -1.0f;
    tw.leaveFrac = 1.0f;

    if (brush.numSides == 0 || BoxMissesBrush(tw, brush)) {
        return {};
    }

    tw.getout = false;
    tw.startout = false;
    const SweepLanes lanes = MakeSweepLanes(tw);
    for (int first = 0; first < brush.numSides; first += 4) {
        const PlaneDistances d = Distances(g.planeGroups[Index(brush.firstGroup, first / 4)], lanes);
        const int count = std::min(4, brush.numSides - first);
        for (int k = 0; k < count; k++) {
            const auto lane = static_cast<std::size_t>(k);
            if (!PlaneCollision(tw, Index(brush.firstSide, first + k), d.start[lane], d.end[lane])) {
                return {};
            }
        }
    }

    // all planes have been checked, and the trace was not completely outside the brush
    if (!tw.startout) {
        // original point was inside brush, the end too when it never got out
        return {.startSolid = true, .allSolid = !tw.getout, .entry = std::nullopt};
    }
    if ((tw.enterFrac < tw.leaveFrac) && (tw.enterFrac > -1.0f)) {
        return {.startSolid = false, .allSolid = false, .entry = BrushEntry{.fraction = std::max(tw.enterFrac, 0.0f), .side = tw.leadSide}};
    }
    return {};
}

// a primitive hit at a fraction, and what the trace reports of it
struct Contact {
    float fraction = 1.0f;
    Primitive primitive;
    cplane_t plane{};
    surfaceFlags_t surfaceFlags = surfaceFlags_t::SURF_NONE;
    contentsFlags_t contents = contentsFlags_t::CONTENTS_NONE;
    std::size_t face = 0; // the side entered, in Geometry::sides; or the facet, in the patch's facets
};

// the swept box's centre at fraction, projected onto the plane
[[nodiscard]] Vec3 ContactPoint(const TraceWork& tw, float fraction, Vec3View normal, float dist) noexcept
{
    Vec3 centre{};
    for (std::size_t i = 0; i < 3; i++) {
        centre[i] = tw.start[i] + (fraction * (tw.end[i] - tw.start[i]));
    }
    const float distance = Dot(centre, normal) - dist;
    return {centre[0] - (distance * normal[0]), centre[1] - (distance * normal[1]), centre[2] - (distance * normal[2])};
}

// whether the contact's face holds the swept box's centre there: the point behind or on every other side of the
// brush, or every border of the facet but its back, without a tolerance (a point on a seam is held by both faces)
[[nodiscard]] bool FaceHolds(const TraceWork& tw, const Geometry& g, const Contact& c) noexcept
{
    const auto index = static_cast<std::size_t>(c.primitive.index);
    if (c.primitive.kind == Primitive::Kind::BRUSH) {
        const Brush& brush = g.brushes[index];
        const cplane_t& face = g.sides[c.face].plane;
        const Vec3 point = ContactPoint(tw, c.fraction, face.normal, face.dist);
        for (int i = 0; i < brush.numSides; i++) {
            const std::size_t side = Index(brush.firstSide, i);
            if (side == c.face) {
                continue;
            }
            const cplane_t& plane = g.sides[side].plane;
            if (Dot(point, plane.normal) - plane.dist > 0.0f) {
                return false;
            }
        }
        return true;
    }

    const PatchCollide& pc = g.patches[index].collide;
    const Facet& facet = pc.facets[c.face];
    const Plane4& surface = pc.planes[static_cast<std::size_t>(facet.surfacePlane)].plane;
    const Vec3 point = ContactPoint(tw, c.fraction, Normal(surface), surface[3]);
    for (int j = 0; j < facet.numBorders; j++) {
        const int border = facet.borderPlanes[static_cast<std::size_t>(j)];
        if (border == facet.surfacePlane) {
            continue; // the facet's back
        }
        const Plane4& plane = pc.planes[static_cast<std::size_t>(border)].plane;
        const float distance = Dot(point, Normal(plane)) - plane[3];
        // a border's normal points out of the facet unless it is marked inward
        if (facet.borderInward[static_cast<std::size_t>(j)] ? distance < 0.0f : distance > 0.0f) {
            return false;
        }
    }
    return true;
}

// whether a contact ranks before another at the same fraction: its face holds the point, then a brush before a
// patch, then the lower number
[[nodiscard]] bool RanksBefore(bool holds, Primitive primitive, bool otherHolds, Primitive other) noexcept
{
    if (holds != otherHolds) {
        return holds;
    }
    if (primitive.kind != other.kind) {
        return primitive.kind == Primitive::Kind::BRUSH;
    }
    return primitive.index < other.index;
}

// a trace's flags and its nearest contact, the same whatever the order its primitives are offered in
class Nearest {
public:
    // the fraction beyond which no primitive can change the result: 0 once the box is all in solid
    [[nodiscard]] float Bound() const noexcept
    {
        if (allSolid_) {
            return 0.0f;
        }
        return best_ ? best_->fraction : 1.0f;
    }

    void AddSolid(bool startSolid, bool allSolid) noexcept
    {
        startSolid_ = startSolid_ || startSolid;
        allSolid_ = allSolid_ || allSolid;
    }

    void Offer(const TraceWork& tw, const Geometry& g, const Contact& c) noexcept
    {
        // the whole move or beyond (a rounding of huge coordinates), or NaN: the trace goes the entire distance, as the
        // engine's test against the trace's fraction of 1 refused it
        if (!(c.fraction < 1.0f)) {
            return;
        }
        if (!best_ || c.fraction < best_->fraction) {
            best_ = c;
            bestHolds_.reset();
            return;
        }
        if (c.fraction > best_->fraction) {
            return;
        }

        // a tie: the rule, its face test computed for the nearest once
        if (!bestHolds_) {
            bestHolds_ = FaceHolds(tw, g, *best_);
        }
        const bool holds = FaceHolds(tw, g, c);
        if (RanksBefore(holds, c.primitive, *bestHolds_, best_->primitive)) {
            best_ = c;
            bestHolds_ = holds;
        }
    }

    // the flags, the fraction and, when the nearest contact is at it, what was hit
    void Write(traceResult_t& trace) const noexcept
    {
        trace.startsolid = startSolid_ ? 1 : 0;
        trace.allsolid = allSolid_ ? 1 : 0;
        trace.fraction = Bound();
        if (best_ && best_->fraction == trace.fraction) {
            trace.plane = best_->plane;
            trace.surfaceFlags = best_->surfaceFlags;
            trace.contents = best_->contents;
        }
    }

private:
    std::optional<Contact> best_;
    std::optional<bool> bestHolds_; // its face test, once a tie needs it
    bool startSolid_ = false;
    bool allSolid_ = false;
};

// a patch's plane as the trace reports it, its type and sign bits from its normal
[[nodiscard]] cplane_t ToPlane(const Plane4& p) noexcept
{
    cplane_t plane{};
    plane.normal[0] = p[0];
    plane.normal[1] = p[1];
    plane.normal[2] = p[2];
    plane.dist = p[3];
    plane.type = PlaneTypeForNormal(Normal(p));
    plane.signbits = SignbitsForNormal(Normal(p));
    return plane;
}

// a brush or a patch tested on its own and offered to the nearest
void TestPrimitive(TraceWork& tw, Nearest& nearest, const Geometry& g, Primitive primitive) noexcept
{
    const auto index = static_cast<std::size_t>(primitive.index);
    if (primitive.kind == Primitive::Kind::BRUSH) {
        const Brush& brush = g.brushes[index];
        if (!Any(brush.contents & tw.contents)) {
            return;
        }
        const BrushContact c = TestBrush(tw, g, brush);
        nearest.AddSolid(c.startSolid, c.allSolid);
        if (c.entry) {
            const BrushSide& side = g.sides[c.entry->side];
            nearest.Offer(tw, g,
                          {.fraction = c.entry->fraction,
                           .primitive = primitive,
                           .plane = side.plane,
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
    if (const std::optional<PatchContact> c = TraceThroughPatchCollide(tw, patch.collide)) {
        nearest.Offer(tw, g,
                      {.fraction = c->fraction,
                       .primitive = primitive,
                       .plane = ToPlane(c->plane),
                       .surfaceFlags = patch.surfaceFlags,
                       .contents = patch.contents,
                       .face = c->facet});
    }
}

// a brush model's brushes and patches, all of them: no stop at a hit at fraction 0, which would hide a later one the
// box starts in
void TraceThroughLeaf(TraceWork& tw, Nearest& nearest, const Geometry& g, const Leaf& leaf) noexcept
{
    for (int k = 0; k < leaf.numBrushes; k++) {
        TestPrimitive(tw, nearest, g, {.kind = Primitive::Kind::BRUSH, .index = g.leafBrushes[Index(leaf.firstBrush, k)]});
    }
    for (int k = 0; k < leaf.numPatches; k++) {
        TestPrimitive(tw, nearest, g, {.kind = Primitive::Kind::PATCH, .index = g.leafPatches[Index(leaf.firstPatch, k)]});
    }
}

// a child of a node the walk has still to visit, and where the segment enters it; written before it is read
struct Pending {
    int first;
    int count;
    float entry;
    ChildKind kind;
};

[[nodiscard]] Pending PendingChild(std::uint32_t child, float entry) noexcept
{
    return {.first = IndexOf(child), .count = CountOf(child), .entry = entry, .kind = KindOf(child)};
}

// the world's brushes and patches the segment may hit, through the hierarchy, the nearest child first; a child the
// segment enters beyond the nearest contact is skipped (at it, it is still visited: a tie, or a start in solid)
// the walk itself, the nodes tested by the ray given (SSE2 or NEON's four lanes, or AVX2's eight)
template <typename Ray> COLLISION_ALWAYS_INLINE void WalkHierarchy(TraceWork& tw, Nearest& nearest, const Geometry& g, const Ray& ray) noexcept
{
    const Hierarchy& h = g.hierarchy;
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-member-init): 4 KB written before they are read, not cleared at each trace
    std::array<Pending, HIERARCHY_STACK> stack;
    std::size_t top = 0;
    Pending current{.first = 0, .count = 0, .entry = -INVERSE_LIMIT, .kind = ChildKind::NODE};
    while (true) {
        if (current.kind == ChildKind::LEAF) {
            for (int k = current.first; k < current.first + current.count; k++) {
                // the mask tested on the contents beside the leaf's list first: a primitive out of it is never read
                if (Any(h.contents[static_cast<std::size_t>(k)] & tw.contents)) {
                    TestPrimitive(tw, nearest, g, h.primitives[static_cast<std::size_t>(k)]);
                }
            }
        }
        else {
            const HierarchyNode& node = h.nodes[static_cast<std::size_t>(current.first)];
            const ChildHits hits = HitChildren(node, ray, nearest.Bound());

            // the children entered, nearest first, the lanes' order on equal entries
            std::array<std::size_t, HIERARCHY_WIDTH> order{};
            std::size_t count = 0;
            for (unsigned mask = hits.mask; mask != 0; mask &= mask - 1) {
                const auto lane = static_cast<std::size_t>(std::countr_zero(mask));
                if (KindOf(node.children[lane]) == ChildKind::EMPTY) {
                    continue;
                }
                std::size_t at = count++;
                while (at > 0 && hits.entry[order[at - 1]] > hits.entry[lane]) {
                    order[at] = order[at - 1];
                    at--;
                }
                order[at] = lane;
            }

            // the nearest taken at once (entered by the bound it was tested against); the others pushed, the farthest
            // first, so that the nearer is taken first
            if (count > 0) {
                while (count > 1) {
                    const std::size_t lane = order[--count];
                    assert(top < stack.size());
                    stack[top++] = PendingChild(node.children[lane], hits.entry[lane]);
                }
                current = PendingChild(node.children[order[0]], hits.entry[order[0]]);
                continue;
            }
        }

        // the next pending child the segment enters by the nearest contact, if any
        bool found = false;
        while (top > 0) {
            current = stack[--top];
            if (current.entry <= nearest.Bound()) {
                found = true;
                break;
            }
        }
        if (!found) {
            return;
        }
    }
}

#if defined(__x86_64__) || defined(_M_X64)
// the walk with AVX2's eight lanes, on a processor that has them (Hierarchy::avx2)
COLLISION_TARGET_AVX2 void WalkHierarchyAvx2(TraceWork& tw, Nearest& nearest, const Geometry& g, const RayValues& ray) noexcept
{
    WalkHierarchy(tw, nearest, g, BroadcastWide(ray));
}
#endif

void TraceThroughHierarchy(TraceWork& tw, Nearest& nearest, const Geometry& g) noexcept
{
    const Hierarchy& h = g.hierarchy;

    // a coordinate of the trace or of the map that is not finite, or beyond the limit (no node then): every primitive,
    // as the BSP walk took both sides of every node then
    const std::optional<float> magnitude = Magnitude(tw);
    if (!magnitude || h.nodes.empty()) {
        for (const Primitive primitive : h.primitives) {
            TestPrimitive(tw, nearest, g, primitive);
        }
        return;
    }

    const RayValues ray = MakeRay(tw, *magnitude, h.magnitude);
#if defined(__x86_64__) || defined(_M_X64)
    if (h.avx2) {
        WalkHierarchyAvx2(tw, nearest, g, ray);
        return;
    }
#endif
    WalkHierarchy(tw, nearest, g, Broadcast(ray));
}

// a box of no size, once made symmetric: a point
[[nodiscard]] bool SizeIsPoint(const TraceWork& tw) noexcept
{
    return tw.size[0][0] == 0 && tw.size[0][1] == 0 && tw.size[0][2] == 0;
}

// what a trace computes once from its sweep: the box made symmetric around its centre, the corners, the box swept
[[nodiscard]] TraceWork MakeTraceWork(const Sweep& sweep) noexcept
{
    TraceWork tw;
    tw.contents = sweep.mask;

    // adjust so that mins and maxs are always symmetric, which avoids some complications with plane expanding of
    // rotated bmodels
    for (std::size_t i = 0; i < 3; i++) {
        const auto offset = static_cast<float>(static_cast<double>(sweep.mins[i] + sweep.maxs[i]) * 0.5);
        tw.size[0][i] = sweep.mins[i] - offset;
        tw.size[1][i] = sweep.maxs[i] - offset;
        tw.start[i] = sweep.start[i] + offset;
        tw.end[i] = sweep.end[i] + offset;
    }

    // tw.offsets[signbits] = vector to the appropriate corner from the origin
    for (std::size_t signbits = 0; signbits < 8; signbits++) {
        for (std::size_t i = 0; i < 3; i++) {
            tw.offsets[signbits][i] = tw.size[(signbits >> i) & 1U][i];
        }
    }

    // calculate bounds
    for (std::size_t i = 0; i < 3; i++) {
        if (tw.start[i] < tw.end[i]) {
            tw.bounds.mins[i] = tw.start[i] + tw.size[0][i];
            tw.bounds.maxs[i] = tw.end[i] + tw.size[1][i];
        }
        else {
            tw.bounds.mins[i] = tw.end[i] + tw.size[0][i];
            tw.bounds.maxs[i] = tw.start[i] + tw.size[1][i];
        }
    }

    // a point that does not move is tested as a box that does not move: its patches as boxes
    tw.isPoint = SizeIsPoint(tw) && sweep.start != sweep.end;
    return tw;
}

// a point that does not move: a brush model's position test
[[nodiscard]] bool IsPositionTest(const TraceWork& tw, const Sweep& sweep) noexcept
{
    return SizeIsPoint(tw) && sweep.start == sweep.end;
}

// endpos from the original, unmodified start and end
void FinishTrace(traceResult_t& trace, const Sweep& sweep) noexcept
{
    if (trace.fraction == 1) {
        trace.endpos[0] = sweep.end[0];
        trace.endpos[1] = sweep.end[1];
        trace.endpos[2] = sweep.end[2];
    }
    else {
        for (std::size_t i = 0; i < 3; i++) {
            trace.endpos[i] = sweep.start[i] + (trace.fraction * (sweep.end[i] - sweep.start[i]));
        }
    }

    // If allsolid is set (was entirely inside something solid), the plane is not valid. If fraction == 1.0, we never
    // hit anything, and thus the plane is not valid. Otherwise, the normal on the plane should have unit length.
    assert(trace.allsolid != 0 || trace.fraction == 1.0f || LengthSquared(trace.plane.normal) > 0.9999f);
}

// how the world's brushes and patches are found
enum class Walk {
    HIERARCHY,
    EVERY_PRIMITIVE, // all of them, in the reverse of the tree's order: the oracle the hierarchy is checked against
};

void Trace(const Geometry& g, traceResult_t& trace, const Model& model, const Sweep& sweep, Walk walk) noexcept
{
    TraceWork tw = MakeTraceWork(sweep);
    trace = traceResult_t{};
    trace.fraction = 1; // assume it goes the entire distance until shown otherwise

    if (!model.usesTree && IsPositionTest(tw, sweep)) {
        TestInLeaf(tw, trace, g, model.leaf);
    }
    else {
        Nearest nearest;
        if (!model.usesTree) {
            TraceThroughLeaf(tw, nearest, g, model.leaf);
        }
        else if (walk == Walk::HIERARCHY) {
            TraceThroughHierarchy(tw, nearest, g);
        }
        else {
            for (auto it = g.hierarchy.primitives.rbegin(); it != g.hierarchy.primitives.rend(); ++it) {
                TestPrimitive(tw, nearest, g, *it);
            }
        }
        nearest.Write(trace);
    }
    FinishTrace(trace, sweep);
}

[[nodiscard]] Vec3 Rotated(const std::array<Vec3, 3>& matrix, const Vec3& v) noexcept
{
    return {Dot(matrix[0], v), Dot(matrix[1], v), Dot(matrix[2], v)};
}

// a sweep through a model placed and turned: traceInModel(trace, the sweep in the model's frame) does the trace;
// mayRotate is false for the temporary box, which is never turned
template <typename TraceInModel>
void TransformedTrace(traceResult_t& trace, bool mayRotate, const Sweep& sweep, const Placement& placement, TraceInModel traceInModel) noexcept
{
    const Vec3& mins = sweep.mins;
    const Vec3& maxs = sweep.maxs;

    // adjust so that mins and maxs are always symmetric, which avoids some complications with plane expanding of
    // rotated bmodels
    Sweep local{.start = {}, .end = {}, .mins = {}, .maxs = {}, .mask = sweep.mask};
    for (std::size_t i = 0; i < 3; i++) {
        const auto offset = static_cast<float>(static_cast<double>(mins[i] + maxs[i]) * 0.5);
        local.mins[i] = mins[i] - offset;
        local.maxs[i] = maxs[i] - offset;
        local.start[i] = sweep.start[i] + offset;
        local.end[i] = sweep.end[i] + offset;
    }

    // subtract origin offset
    local.start = Subtract(local.start, placement.origin);
    local.end = Subtract(local.end, placement.origin);

    // rotate start and end into the model's frame of reference
    const Vec3& angles = placement.angles;
    const bool rotated = mayRotate && (angles[0] != 0 || angles[1] != 0 || angles[2] != 0);

    std::array<Vec3, 3> matrix{};
    if (rotated) {
        // rotation on the trace line (start-end) instead of rotating the bmodel. This is still incorrect for bounding
        // boxes because the actual bounding box that is swept through the model is not rotated. We cannot rotate the
        // bounding box or the bmodel because that would make all the brush bevels invalid.
        const Axes axes = AngleVectors(angles);
        matrix = {axes.forward, Negate(axes.right), axes.up};
        local.start = Rotated(matrix, local.start);
        local.end = Rotated(matrix, local.end);
    }

    // sweep the box through the model
    traceInModel(trace, local);

    // if the bmodel was rotated and there was a collision
    if (rotated && trace.fraction != 1.0f) {
        // rotation of the bmodel's collision plane: by the transpose
        const std::array<Vec3, 3> transpose{
            {{matrix[0][0], matrix[1][0], matrix[2][0]}, {matrix[0][1], matrix[1][1], matrix[2][1]}, {matrix[0][2], matrix[1][2], matrix[2][2]}}};
        const Vec3 normal = Rotated(transpose, ToVec3(trace.plane.normal));
        trace.plane.normal[0] = normal[0];
        trace.plane.normal[1] = normal[1];
        trace.plane.normal[2] = normal[2];
    }

    // re-calculate the end position of the trace because the trace.endpos calculated by Trace could be rotated and
    // have an offset
    for (std::size_t i = 0; i < 3; i++) {
        trace.endpos[i] = sweep.start[i] + (trace.fraction * (sweep.end[i] - sweep.start[i]));
    }
}

// a model's brushes and patches: the world's, or a brush model's list
[[nodiscard]] std::vector<Primitive> PrimitivesOf(const Geometry& g, const Model& model)
{
    if (model.usesTree) {
        return g.hierarchy.primitives;
    }
    std::vector<Primitive> list;
    list.reserve(static_cast<std::size_t>(model.leaf.numBrushes) + static_cast<std::size_t>(model.leaf.numPatches));
    for (int k = 0; k < model.leaf.numBrushes; k++) {
        list.push_back({.kind = Primitive::Kind::BRUSH, .index = g.leafBrushes[Index(model.leaf.firstBrush, k)]});
    }
    for (int k = 0; k < model.leaf.numPatches; k++) {
        list.push_back({.kind = Primitive::Kind::PATCH, .index = g.leafPatches[Index(model.leaf.firstPatch, k)]});
    }
    return list;
}

// one primitive's own trace, as if the model held it alone; tw is the sweep's
void TraceOne(const Geometry& g, traceResult_t& trace, Primitive primitive, TraceWork& tw, const Sweep& sweep) noexcept
{
    trace = traceResult_t{};
    Nearest nearest;
    TestPrimitive(tw, nearest, g, primitive);
    nearest.Write(trace);
    FinishTrace(trace, sweep);
}

[[nodiscard]] bool SameSweep(const Sweep& a, const Sweep& b) noexcept
{
    return a.start == b.start && a.end == b.end && a.mins == b.mins && a.maxs == b.maxs && a.mask == b.mask;
}

} // namespace

} // namespace detail

void ClipMap::Trace(traceResult_t& trace, int model, const Sweep& sweep) const noexcept
{
    assert(model >= 0 && model < NumModels());
    detail::Trace(geometry_, trace, geometry_.models[static_cast<std::size_t>(model)], sweep, detail::Walk::HIERARCHY);
}

void ClipMap::TransformedTrace(traceResult_t& trace, int model, const Sweep& sweep, const Placement& placement) const noexcept
{
    assert(model >= 0 && model < NumModels());
    const detail::Model& m = geometry_.models[static_cast<std::size_t>(model)];
    detail::TransformedTrace(trace, true, sweep, placement,
                             [&](traceResult_t& out, const Sweep& local) { detail::Trace(geometry_, out, m, local, detail::Walk::HIERARCHY); });
}

void BoxModel::Trace(traceResult_t& trace, const Sweep& sweep) const noexcept
{
    detail::Trace(geometry_, trace, geometry_.models[0], sweep, detail::Walk::HIERARCHY);
}

void BoxModel::TransformedTrace(traceResult_t& trace, const Sweep& sweep, const Placement& placement) const noexcept
{
    detail::TransformedTrace(trace, false, sweep, placement, [&](traceResult_t& out, const Sweep& local) {
        detail::Trace(geometry_, out, geometry_.models[0], local, detail::Walk::HIERARCHY);
    });
}

void Oracle::TraceEveryPrimitive(const ClipMap& map, traceResult_t& trace, const Sweep& sweep) noexcept
{
    detail::Trace(map.geometry_, trace, map.geometry_.models[0], sweep, detail::Walk::EVERY_PRIMITIVE);
}

std::vector<PrimitiveTrace> Oracle::EachPrimitive(const ClipMap& map, int model, const Sweep& sweep, const std::optional<Placement>& placement)
{
    assert(model >= 0 && model < map.NumModels());
    const detail::Geometry& g = map.geometry_;
    std::vector<PrimitiveTrace> hit;
    // the sweep's work, made once for every primitive (the sweep in the model's frame is the same for each)
    std::optional<Sweep> worked;
    detail::TraceWork tw;
    const auto traceOne = [&](traceResult_t& out, Primitive primitive, const Sweep& local) {
        if (!worked || !detail::SameSweep(*worked, local)) {
            worked = local;
            tw = detail::MakeTraceWork(local);
        }
        detail::TraceOne(g, out, primitive, tw, local);
    };
    for (const Primitive primitive : detail::PrimitivesOf(g, g.models[static_cast<std::size_t>(model)])) {
        traceResult_t trace{};
        if (placement) {
            detail::TransformedTrace(trace, true, sweep, *placement, [&](traceResult_t& out, const Sweep& local) { traceOne(out, primitive, local); });
        }
        else {
            traceOne(trace, primitive, sweep);
        }
        if (trace.fraction < 1.0f || trace.startsolid != 0) {
            hit.push_back({.primitive = primitive, .trace = trace});
        }
    }
    return hit;
}

} // namespace collision_part2
