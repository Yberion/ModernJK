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

// trace.cpp -- the traces (collision.h): a box swept through the BSP tree's leaves, or a brush model's, and tested
// against each brush plane by plane and each patch facet by facet. The arithmetic is Quake 3's and Jedi Academy's, to
// the bit: each conversion to double is written where the engine's code had it implicitly (SURFACE_CLIP_EPSILON is a
// double, as 1.0 and 0.5), in the same order; the results depend on the order the brushes are visited too (the first
// of two hit at the same fraction is kept, the first hit at fraction 0 ends a leaf).

#include "collision.h"
#include "patch.h"
#include "trace_work.h"

#include <shared/qcommon/q_enum.h>

#include <algorithm>
#include <cassert>
#include <cstddef>

namespace collision {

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

void TestBoxInBrush(const TraceWork& tw, trace_t& trace, const Geometry& g, const Brush& brush) noexcept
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

void TestInLeaf(const TraceWork& tw, trace_t& trace, Geometry& g, const Leaf& leaf) noexcept
{
    // test box position against all brushes in the leaf
    for (int k = 0; k < leaf.numBrushes; k++) {
        Brush& b = g.brushes[static_cast<std::size_t>(g.leafBrushes[Index(leaf.firstBrush, k)])];
        if (b.checkcount == g.checkcount) {
            continue; // already checked this brush in another leaf
        }
        b.checkcount = g.checkcount;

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
        Patch& patch = g.patches[static_cast<std::size_t>(g.leafPatches[Index(leaf.firstPatch, k)])];
        if (patch.checkcount == g.checkcount) {
            continue; // already checked this patch in another leaf
        }
        patch.checkcount = g.checkcount;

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

void TraceThroughPatch(const TraceWork& tw, trace_t& trace, const Patch& patch) noexcept
{
    const float oldFrac = trace.fraction;

    TraceThroughPatchCollide(tw, trace, patch.collide);

    if (trace.fraction < oldFrac) {
        trace.surfaceFlags = patch.surfaceFlags;
        trace.contents = patch.contents;
    }
}

// false when the box misses the whole brush (in front of this plane all the way)
[[nodiscard]] bool PlaneCollision(TraceWork& tw, const BrushSide& side) noexcept
{
    const cplane_t& plane = side.plane;

    // adjust the plane distance appropriately for mins/maxs
    const float dist = plane.dist - Dot(tw.offsets[plane.signbits], plane.normal);

    const float d1 = Dot(tw.start, plane.normal) - dist;
    const float d2 = Dot(tw.end, plane.normal) - dist;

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
                tw.clipplane = &plane;
                tw.leadside = &side;
            }
        }
        else if (f > tw.enterFrac * (d1 - d2)) {
            tw.enterFrac = f / (d1 - d2);
            tw.clipplane = &plane;
            tw.leadside = &side;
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

void TraceThroughBrush(TraceWork& tw, trace_t& trace, const Geometry& g, const Brush& brush) noexcept
{
    tw.enterFrac = -1.0f;
    tw.leaveFrac = 1.0f;
    tw.clipplane = nullptr;

    if (brush.numSides == 0) {
        return;
    }

    if (BoxMissesBrush(tw, brush)) {
        return;
    }

    tw.getout = false;
    tw.startout = false;
    tw.leadside = nullptr;

    // compare the trace against all planes of the brush: find the latest time the trace crosses a plane towards the
    // interior and the earliest time the trace crosses a plane towards the exterior
    for (int i = 0; i < brush.numSides; i++) {
        if (!PlaneCollision(tw, g.sides[Index(brush.firstSide, i)])) {
            return;
        }
    }

    // all planes have been checked, and the trace was not completely outside the brush
    if (!tw.startout) {
        // original point was inside brush
        trace.startsolid = 1;
        if (!tw.getout) {
            trace.allsolid = 1;
            trace.fraction = 0.0f;
        }
        tw.enterFrac = 0.0f;
        return;
    }

    if ((tw.enterFrac < tw.leaveFrac) && (tw.enterFrac > -1.0f) && (tw.enterFrac < trace.fraction)) {
        tw.enterFrac = std::max(tw.enterFrac, 0.0f);
        trace.fraction = tw.enterFrac;
        trace.plane = *tw.clipplane;
        trace.surfaceFlags = tw.leadside->surfaceFlags;
        trace.contents = brush.contents;
    }
}

void TraceThroughLeaf(TraceWork& tw, trace_t& trace, Geometry& g, const Leaf& leaf) noexcept
{
    // trace line against all brushes in the leaf
    for (int k = 0; k < leaf.numBrushes; k++) {
        Brush& b = g.brushes[static_cast<std::size_t>(g.leafBrushes[Index(leaf.firstBrush, k)])];
        if (b.checkcount == g.checkcount) {
            continue; // already checked this brush in another leaf
        }
        b.checkcount = g.checkcount;

        if (!Any(b.contents & tw.contents)) {
            continue;
        }

        TraceThroughBrush(tw, trace, g, b);

        if (trace.fraction == 0) {
            return;
        }
    }

    // trace line against all patches in the leaf
    for (int k = 0; k < leaf.numPatches; k++) {
        Patch& patch = g.patches[static_cast<std::size_t>(g.leafPatches[Index(leaf.firstPatch, k)])];
        if (patch.checkcount == g.checkcount) {
            continue; // already checked this patch in another leaf
        }
        patch.checkcount = g.checkcount;

        if (!Any(patch.contents & tw.contents)) {
            continue;
        }

        TraceThroughPatch(tw, trace, patch);
        if (trace.fraction == 0) {
            return;
        }
    }
}

// all the leaves the segment p1 to p2 (fractions p1f to p2f of the trace) touches, nearest first. A point visits
// them exactly in order; a larger box can hit something in a later leaf with a smaller fraction.
void TraceThroughTree(TraceWork& tw, trace_t& trace, Geometry& g, int num, float p1f, float p2f, const Vec3& p1, const Vec3& p2) noexcept
{
    if (trace.fraction <= p1f) {
        return; // already hit something nearer
    }

    // if < 0, we are in a leaf node
    if (num < 0) {
        TraceThroughLeaf(tw, trace, g, g.leafs[static_cast<std::size_t>(-1 - num)]);
        return;
    }

    // find the point distances to the separating plane and the offset for the size of the box
    const Node& node = g.nodes[static_cast<std::size_t>(num)];
    const cplane_t& plane = node.plane;

    float t1 = 0;
    float t2 = 0;
    float offset = 0;
    if (plane.type < planeType_t::PLANE_NON_AXIAL) {
        const auto axis = static_cast<std::size_t>(PlaneAxis(plane.type));
        t1 = p1[axis] - plane.dist;
        t2 = p2[axis] - plane.dist;
        offset = tw.extents[axis];
    }
    else {
        t1 = Dot(plane.normal, p1) - plane.dist;
        t2 = Dot(plane.normal, p2) - plane.dist;
        // a box takes both sides of a slanted plane within 2048 units: Quake 3's choice, kept for its order of leaves
        offset = tw.isPoint ? 0.0f : 2048.0f;
    }

    // see which sides we need to consider
    if (t1 >= offset + 1 && t2 >= offset + 1) {
        TraceThroughTree(tw, trace, g, node.children[0], p1f, p2f, p1, p2);
        return;
    }
    if (t1 < -offset - 1 && t2 < -offset - 1) {
        TraceThroughTree(tw, trace, g, node.children[1], p1f, p2f, p1, p2);
        return;
    }

    // put the crosspoint SURFACE_CLIP_EPSILON pixels on the near side
    int side = 0;
    float frac = 0;
    float frac2 = 0;
    if (t1 < t2) {
        const auto idist = static_cast<float>(1.0 / static_cast<double>(t1 - t2));
        side = 1;
        frac2 = static_cast<float>((static_cast<double>(t1 + offset) + SURFACE_CLIP_EPSILON) * static_cast<double>(idist));
        frac = static_cast<float>((static_cast<double>(t1 - offset) + SURFACE_CLIP_EPSILON) * static_cast<double>(idist));
    }
    else if (t1 > t2) {
        const auto idist = static_cast<float>(1.0 / static_cast<double>(t1 - t2));
        side = 0;
        frac2 = static_cast<float>((static_cast<double>(t1 - offset) - SURFACE_CLIP_EPSILON) * static_cast<double>(idist));
        frac = static_cast<float>((static_cast<double>(t1 + offset) + SURFACE_CLIP_EPSILON) * static_cast<double>(idist));
    }
    else {
        side = 0;
        frac = 1;
        frac2 = 0;
    }

    // move up to the node: frac kept within [0, 1]
    frac = std::min(std::max(frac, 0.0f), 1.0f);

    float midf = p1f + ((p2f - p1f) * frac);

    Vec3 mid{p1[0] + (frac * (p2[0] - p1[0])), p1[1] + (frac * (p2[1] - p1[1])), p1[2] + (frac * (p2[2] - p1[2]))};

    TraceThroughTree(tw, trace, g, node.children[static_cast<std::size_t>(side)], p1f, midf, p1, mid);

    // go past the node: frac2 kept within [0, 1]
    frac2 = std::min(std::max(frac2, 0.0f), 1.0f);

    midf = p1f + ((p2f - p1f) * frac2);

    mid = {p1[0] + (frac2 * (p2[0] - p1[0])), p1[1] + (frac2 * (p2[1] - p1[1])), p1[2] + (frac2 * (p2[2] - p1[2]))};

    TraceThroughTree(tw, trace, g, node.children[static_cast<std::size_t>(1 - side)], midf, p2f, mid, p2);
}

void Trace(Geometry& g, trace_t& trace, const Model& model, const Vec3& start, const Vec3& end, const Vec3& mins, const Vec3& maxs,
           contentsFlags_t mask) noexcept
{
    g.checkcount++; // for multi-check avoidance

    // fill in a default trace
    TraceWork tw;
    trace = trace_t{};
    trace.fraction = 1; // assume it goes the entire distance until shown otherwise

    // set basic parms
    tw.contents = mask;

    // adjust so that mins and maxs are always symmetric, which avoids some complications with plane expanding of
    // rotated bmodels
    for (std::size_t i = 0; i < 3; i++) {
        const auto offset = static_cast<float>(static_cast<double>(mins[i] + maxs[i]) * 0.5);
        tw.size[0][i] = mins[i] - offset;
        tw.size[1][i] = maxs[i] - offset;
        tw.start[i] = start[i] + offset;
        tw.end[i] = end[i] + offset;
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

    const bool sizeIsPoint = tw.size[0][0] == 0 && tw.size[0][1] == 0 && tw.size[0][2] == 0;

    // check for position test special case: a point that does not move (the world through the tree, without the
    // point's own case: a slanted plane takes both sides within 2048 units)
    if (start[0] == end[0] && start[1] == end[1] && start[2] == end[2] && sizeIsPoint) {
        if (!model.usesTree) {
            TestInLeaf(tw, trace, g, model.leaf);
        }
        else {
            TraceThroughTree(tw, trace, g, 0, 0, 1, tw.start, tw.end);
        }
    }
    else {
        // check for point special case
        tw.isPoint = sizeIsPoint;
        tw.extents = sizeIsPoint ? Vec3{} : tw.size[1];

        // general sweeping through world
        if (!model.usesTree) {
            TraceThroughLeaf(tw, trace, g, model.leaf);
        }
        else {
            TraceThroughTree(tw, trace, g, 0, 0, 1, tw.start, tw.end);
        }
    }

    // generate endpos from the original, unmodified start/end
    if (trace.fraction == 1) {
        trace.endpos[0] = end[0];
        trace.endpos[1] = end[1];
        trace.endpos[2] = end[2];
    }
    else {
        for (std::size_t i = 0; i < 3; i++) {
            trace.endpos[i] = start[i] + (trace.fraction * (end[i] - start[i]));
        }
    }

    // If allsolid is set (was entirely inside something solid), the plane is not valid. If fraction == 1.0, we never
    // hit anything, and thus the plane is not valid. Otherwise, the normal on the plane should have unit length.
    assert(trace.allsolid != 0 || trace.fraction == 1.0f || LengthSquared(trace.plane.normal) > 0.9999f);
}

[[nodiscard]] Vec3 Rotated(const std::array<Vec3, 3>& matrix, const Vec3& v) noexcept
{
    return {Dot(matrix[0], v), Dot(matrix[1], v), Dot(matrix[2], v)};
}

// mayRotate: false for the temporary box, which is never turned
void TransformedTrace(Geometry& g, trace_t& trace, const Model& model, bool mayRotate, const Sweep& sweep, const Placement& placement) noexcept
{
    const Vec3& mins = sweep.mins;
    const Vec3& maxs = sweep.maxs;

    // adjust so that mins and maxs are always symmetric, which avoids some complications with plane expanding of
    // rotated bmodels
    std::array<Vec3, 2> symetricSize{};
    Vec3 startL{};
    Vec3 endL{};
    for (std::size_t i = 0; i < 3; i++) {
        const auto offset = static_cast<float>(static_cast<double>(mins[i] + maxs[i]) * 0.5);
        symetricSize[0][i] = mins[i] - offset;
        symetricSize[1][i] = maxs[i] - offset;
        startL[i] = sweep.start[i] + offset;
        endL[i] = sweep.end[i] + offset;
    }

    // subtract origin offset
    startL = Subtract(startL, placement.origin);
    endL = Subtract(endL, placement.origin);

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
        startL = Rotated(matrix, startL);
        endL = Rotated(matrix, endL);
    }

    // sweep the box through the model
    Trace(g, trace, model, startL, endL, symetricSize[0], symetricSize[1], sweep.mask);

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

} // namespace

} // namespace detail

void ClipMap::Trace(trace_t& trace, int model, const Sweep& sweep) noexcept
{
    assert(model >= 0 && model < NumModels());
    detail::Trace(geometry_, trace, geometry_.models[static_cast<std::size_t>(model)], sweep.start, sweep.end, sweep.mins, sweep.maxs, sweep.mask);
}

void ClipMap::TransformedTrace(trace_t& trace, int model, const Sweep& sweep, const Placement& placement) noexcept
{
    assert(model >= 0 && model < NumModels());
    detail::TransformedTrace(geometry_, trace, geometry_.models[static_cast<std::size_t>(model)], true, sweep, placement);
}

void BoxModel::Trace(trace_t& trace, const Sweep& sweep) noexcept
{
    detail::Trace(geometry_, trace, geometry_.models[0], sweep.start, sweep.end, sweep.mins, sweep.maxs, sweep.mask);
}

void BoxModel::TransformedTrace(trace_t& trace, const Sweep& sweep, const Placement& placement) noexcept
{
    detail::TransformedTrace(geometry_, trace, geometry_.models[0], false, sweep, placement);
}

} // namespace collision
