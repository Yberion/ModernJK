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
// (hierarchy.h), or against a brush model's, listed in its leaf, by the exact tests of exact.h in double.

#include "collision.h"
#include "exact.h"
#include "hierarchy.h"
#include "oracle.h"
#include "trace_work.h"
#include "geometry.h"
#include "vector.h"

#include <shared/qcommon/q_enum.h>
#include <shared/qcommon/q_surfaceflags.h>
#include <shared/qcommon/q_trace.h>

#include <array>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace collision {

namespace detail {

namespace {

[[nodiscard]] Shapes<double> ShapesOf(const Geometry& g) noexcept
{
    return {g, g.patchCollides};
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
// segment enters beyond the nearest contact is skipped (at it, it is still visited: a tie, or a start in solid); the
// nodes' floats tested against the contact's fraction rounded up, so that a child entered at it is never skipped
// the walk itself, the nodes tested by the ray given (SSE2 or NEON's four lanes, or AVX2's eight)
template <typename Ray>
COLLISION_ALWAYS_INLINE void WalkHierarchy(const TraceWork<double>& tw, Nearest<double>& nearest, const Shapes<double>& s, const Ray& ray) noexcept
{
    const Hierarchy& h = s.g.hierarchy;
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-member-init): 4 KB written before they are read, not cleared at each trace
    std::array<Pending, HIERARCHY_STACK> stack;
    std::size_t top = 0;
    Pending current{.first = 0, .count = 0, .entry = -INVERSE_LIMIT, .kind = ChildKind::NODE};
    while (true) {
        if (current.kind == ChildKind::LEAF) {
            for (int k = current.first; k < current.first + current.count; k++) {
                // the mask tested on the contents beside the leaf's list first: a primitive out of it is never read
                if (Any(h.contents[static_cast<std::size_t>(k)] & tw.contents)) {
                    TestPrimitive(tw, nearest, s, h.primitives[static_cast<std::size_t>(k)]);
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
COLLISION_TARGET_AVX2 void WalkHierarchyAvx2(const TraceWork<double>& tw, Nearest<double>& nearest, const Shapes<double>& s, const RayValues& ray) noexcept
{
    WalkHierarchy(tw, nearest, s, BroadcastWide(ray));
}
#endif

void TraceThroughHierarchy(const TraceWork<double>& tw, Nearest<double>& nearest, const Shapes<double>& s) noexcept
{
    const Hierarchy& h = s.g.hierarchy;

    // a coordinate of the trace or of the map that is not finite, or beyond the limit (no node then): every primitive,
    // as the BSP walk took both sides of every node then
    const std::optional<RayValues> ray = MakeRay({.start = tw.start, .end = tw.end, .extents = tw.size[1]}, h.magnitude);
    if (!ray || h.nodes.empty()) {
        for (const Primitive primitive : h.primitives) {
            TestPrimitive(tw, nearest, s, primitive);
        }
        return;
    }

#if defined(__x86_64__) || defined(_M_X64)
    if (h.avx2) {
        WalkHierarchyAvx2(tw, nearest, s, *ray);
        return;
    }
#endif
    WalkHierarchy(tw, nearest, s, Broadcast(*ray));
}

// the world's primitives in the leaves the segment enters, no contact stopping it (the SSE2 or NEON walk)
[[nodiscard]] std::vector<Primitive> Candidates(const Geometry& g, const Sweep& sweep)
{
    const Hierarchy& h = g.hierarchy;
    const TraceWork<double> tw = MakeTraceWork<double>(sweep);
    const std::optional<RayValues> values = MakeRay({.start = tw.start, .end = tw.end, .extents = tw.size[1]}, h.magnitude);
    if (!values || h.nodes.empty()) {
        return h.primitives;
    }
    const NodeRay ray = Broadcast(*values);
    std::vector<Primitive> found;
    std::vector<std::uint32_t> pending{PackChild(ChildKind::NODE, 0, 0)};
    while (!pending.empty()) {
        const std::uint32_t child = pending.back();
        pending.pop_back();
        if (KindOf(child) == ChildKind::LEAF) {
            for (int k = IndexOf(child); k < IndexOf(child) + CountOf(child); k++) {
                found.push_back(h.primitives[static_cast<std::size_t>(k)]);
            }
            continue;
        }
        const HierarchyNode& node = h.nodes[static_cast<std::size_t>(IndexOf(child))];
        for (unsigned mask = HitChildren(node, ray, 1.0f).mask; mask != 0; mask &= mask - 1) {
            const std::uint32_t hit = node.children[static_cast<std::size_t>(std::countr_zero(mask))];
            if (KindOf(hit) != ChildKind::EMPTY) {
                pending.push_back(hit);
            }
        }
    }
    return found;
}

// how the world's brushes and patches are found
enum class Walk {
    HIERARCHY,
    EVERY_PRIMITIVE, // all of them, in the reverse of the tree's order: the oracle the hierarchy is checked against
};

// sweep: the game's floats, or a sweep turned into a model's frame
// details: the hit's face test computed, for a caller that asks for the trace's details
template <SweepLike S>
[[nodiscard]] TraceResult<double> TraceInModel(const Geometry& g, const Model& model, const S& sweep, Walk walk, bool details = false) noexcept
{
    const Shapes<double> s = ShapesOf(g);
    return TraceModel(
        s, model, sweep,
        [&](const TraceWork<double>& tw, Nearest<double>& nearest) {
            if (walk == Walk::HIERARCHY) {
                TraceThroughHierarchy(tw, nearest, s);
            }
            else {
                TraceEveryPrimitive(tw, nearest, s);
            }
        },
        details);
}

void Trace(const Geometry& g, traceResult_t& trace, const Model& model, const Sweep& sweep, Walk walk, traceDetails_t* details = nullptr) noexcept
{
    const TraceResult<double> r = TraceInModel(g, model, sweep, walk, details != nullptr);
    WriteTrace(trace, r, sweep);
    if (details != nullptr) {
        *details = {.startContents = r.contents, .faceHolds = r.faceHolds, .startDepth = r.startDepth};
    }
}

// a model's brushes and patches: the world's, or a brush model's list
[[nodiscard]] std::vector<Primitive> PrimitivesOf(const Geometry& g, const Model& model)
{
    if (UsesHierarchy(model)) {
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

[[nodiscard]] bool SameSweep(const SweepT<double>& a, const SweepT<double>& b) noexcept
{
    return a.start == b.start && a.end == b.end && a.mins == b.mins && a.maxs == b.maxs && a.mask == b.mask;
}

} // namespace

} // namespace detail

void ClipMap::Trace(traceResult_t& trace, int model, const Sweep& sweep, traceDetails_t* details) const noexcept
{
    assert(model >= 0 && model < NumModels());
    detail::Trace(geometry_, trace, geometry_.models[static_cast<std::size_t>(model)], sweep, detail::Walk::HIERARCHY, details);
}

void ClipMap::Trace(traceResult_t& trace, int model, const Sweep& sweep, contentsFlags_t& startContents) const noexcept
{
    assert(model >= 0 && model < NumModels());
    const detail::TraceResult<double> r = detail::TraceInModel(geometry_, geometry_.models[static_cast<std::size_t>(model)], sweep, detail::Walk::HIERARCHY);
    detail::WriteTrace(trace, r, sweep);
    startContents = r.contents;
}

void ClipMap::TransformedTrace(traceResult_t& trace, int model, const Sweep& sweep, const Placement& placement, TurnedModels& turned,
                               traceDetails_t* details) const
{
    assert(model >= 0 && model < NumModels());
    if (detail::IsTurned(placement.angles)) {
        if (turned.MayReach(*this, model, sweep, placement)) {
            turned.Get(*this, model, placement.angles).Trace(trace, sweep, placement.origin, details);
        }
        else { // a miss, as its copy would give
            detail::PlacedTrace<double>(trace, sweep, placement.origin, [](const detail::SweepT<double>&) { return detail::TraceResult<double>{}; }, details);
        }
        return;
    }
    const detail::Model& m = geometry_.models[static_cast<std::size_t>(model)];
    detail::PlacedTrace<double>(
        trace, sweep, placement.origin,
        [&](const detail::SweepT<double>& local) { return detail::TraceInModel(geometry_, m, local, detail::Walk::HIERARCHY, details != nullptr); }, details);
}

void TurnedModel::Trace(traceResult_t& trace, const Sweep& sweep, const Vec3& origin, traceDetails_t* details) const noexcept
{
    const detail::Model& m = geometry_.models[0];
    detail::PlacedTrace<double>(
        trace, sweep, origin,
        [&](const detail::SweepT<double>& local) { return detail::TraceInModel(geometry_, m, local, detail::Walk::HIERARCHY, details != nullptr); }, details);
}

void BoxModel::Trace(traceResult_t& trace, const Sweep& sweep, traceDetails_t* details) const noexcept
{
    detail::Trace(geometry_, trace, geometry_.models[0], sweep, detail::Walk::HIERARCHY, details);
}

void BoxModel::TransformedTrace(traceResult_t& trace, const Sweep& sweep, const Placement& placement, traceDetails_t* details) const noexcept
{
    detail::PlacedTrace<double>(
        trace, sweep, placement.origin,
        [&](const detail::SweepT<double>& local) {
            return detail::TraceInModel(geometry_, geometry_.models[0], local, detail::Walk::HIERARCHY, details != nullptr);
        },
        details);
}

void Oracle::TraceEveryPrimitive(const ClipMap& map, traceResult_t& trace, const Sweep& sweep) noexcept
{
    detail::Trace(map.geometry_, trace, map.geometry_.models[0], sweep, detail::Walk::EVERY_PRIMITIVE);
}

void Oracle::TraceEveryPrimitive(const ClipMap& map, traceResult_t& trace, const Sweep& sweep, const Placement& placement, TurnedModels& turned)
{
    const detail::Geometry& g = detail::IsTurned(placement.angles) ? turned.Get(map, 0, placement.angles).geometry_ : map.geometry_;
    detail::PlacedTrace<double>(trace, sweep, placement.origin, [&](const detail::SweepT<double>& local) {
        return detail::TraceInModel(g, g.models[0], local, detail::Walk::EVERY_PRIMITIVE);
    });
}

std::vector<Primitive> Oracle::Candidates(const ClipMap& map, const Sweep& sweep)
{
    return detail::Candidates(map.geometry_, sweep);
}

std::vector<PrimitiveTrace> Oracle::EachPrimitive(const ClipMap& map, int model, const Sweep& sweep, const std::optional<Placement>& placement,
                                                  TurnedModels& turned)
{
    assert(model >= 0 && model < map.NumModels());
    // a turned model's copy: its primitives in their order, numbered back by the map's
    const TurnedModel* copy = placement && detail::IsTurned(placement->angles) ? &turned.Get(map, model, placement->angles) : nullptr;
    const detail::Geometry& g = copy != nullptr ? copy->geometry_ : map.geometry_;
    const int traced = copy != nullptr ? 0 : model;
    const detail::Shapes<double> s = detail::ShapesOf(g);
    std::vector<PrimitiveTrace> hit;
    // the sweep's work, made once for every primitive (the sweep in the model's frame is the same for each)
    std::optional<detail::SweepT<double>> worked;
    detail::TraceWork<double> tw;
    const auto traceOne = [&](Primitive primitive, const detail::SweepT<double>& local) {
        if (!worked || !detail::SameSweep(*worked, local)) {
            worked = local;
            tw = detail::MakeTraceWork<double>(local);
        }
        detail::Nearest<double> nearest;
        detail::TestPrimitive(tw, nearest, s, primitive);
        return nearest.Result();
    };
    for (const Primitive primitive : detail::PrimitivesOf(g, g.models[static_cast<std::size_t>(traced)])) {
        traceResult_t trace{};
        if (placement) {
            detail::PlacedTrace<double>(trace, sweep, placement->origin, [&](const detail::SweepT<double>& local) { return traceOne(primitive, local); });
        }
        else {
            detail::WriteTrace(trace, traceOne(primitive, detail::ToSweep<double>(sweep)), sweep);
        }
        if (trace.fraction < 1.0f || trace.startsolid != 0) {
            hit.push_back({.primitive = copy != nullptr ? copy->Original(primitive) : primitive, .trace = trace});
        }
    }
    return hit;
}

} // namespace collision
