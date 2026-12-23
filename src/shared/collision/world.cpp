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

// world.cpp -- what a clip map tells besides the traces (collision.h): the leaf of a point and the leaves of a box,
// the contents of a point (the world's through its hierarchy), the potentially visible sets of the clusters, and the
// areas the doors connect, which decide what a snapshot carries and what a sound reaches.

#include "collision.h"
#include "exact.h"
#include "hierarchy.h"
#include "geometry.h"
#include "vector.h"

#include <shared/qcommon/q_enum.h>
#include <shared/qcommon/q_plane.h>
#include <shared/qcommon/q_surfaceflags.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace collision {

namespace detail {

namespace {

// the leaf of a point: down the tree, in front of a node's plane or on it, behind it when its distance, computed in
// double, is below zero (the renderer's R_PointInLeaf takes the same side)
[[nodiscard]] int PointLeaf(const Geometry& g, const Vec3& p) noexcept
{
    int num = 0;
    while (num >= 0) {
        const Node& node = g.nodes[static_cast<std::size_t>(num)];
        const cplane_t& plane = node.plane;

        double d = 0;
        if (plane.type < planeType_t::PLANE_NON_AXIAL) {
            d = static_cast<double>(p[static_cast<std::size_t>(PlaneAxis(plane.type))]) - static_cast<double>(plane.dist);
        }
        else {
            d = Dot<double>(plane.normal, p) - static_cast<double>(plane.dist);
        }
        num = d < 0 ? node.children[1] : node.children[0];
    }

    return -1 - num;
}

// a point, each coordinate in the two lanes of a double
struct PointLanes {
#if defined(__x86_64__) || defined(_M_X64)
    __m128d x{};
    __m128d y{};
    __m128d z{};
#else
    float64x2_t x{};
    float64x2_t y{};
    float64x2_t z{};
#endif
};

// what the walk calls is always inlined into it, so that the AVX2 walk compiles it with AVX2's encoding: an SSE function
// called from it would run with the upper halves of the registers in use, which some processors pay for at each
// instruction
[[nodiscard]] COLLISION_ALWAYS_INLINE PointLanes BroadcastPoint(const Vec3D& p) noexcept
{
#if defined(__x86_64__) || defined(_M_X64)
    return {.x = _mm_set1_pd(p[0]), .y = _mm_set1_pd(p[1]), .z = _mm_set1_pd(p[2])};
#else
    return {.x = vdupq_n_f64(p[0]), .y = vdupq_n_f64(p[1]), .z = vdupq_n_f64(p[2])};
#endif
}

// whether the point is in the brush: behind or on each of its sides' planes, four sides at once (Geometry::planeGroups,
// whose unused lanes, zeros, are never in front), two by two in double, each lane exact.h's InBrush,
// (x0 * y0 + x1 * y1) + x2 * y2 compared with the plane's distance
[[nodiscard]] COLLISION_ALWAYS_INLINE bool InBrush(const Geometry& g, const Brush& b, const PointLanes& p) noexcept
{
    for (int k = 0; k < (b.numSides + 3) / 4; k++) {
        const PlaneGroup& group = g.planeGroups[Index(b.firstGroup, k)];
#if defined(__x86_64__) || defined(_M_X64)
        for (std::size_t half = 0; half < 2; half++) {
            const auto at = [half](const std::array<double, 4>& v) noexcept { return _mm_loadu_pd(std::span(v).subspan(half * 2, 2).data()); };
            const __m128d d =
                _mm_add_pd(_mm_add_pd(_mm_mul_pd(p.x, at(group.normalX)), _mm_mul_pd(p.y, at(group.normalY))), _mm_mul_pd(p.z, at(group.normalZ)));
            if (_mm_movemask_pd(_mm_cmpgt_pd(d, at(group.dist))) != 0) {
                return false;
            }
        }
#else
        for (std::size_t half = 0; half < 2; half++) {
            const auto at = [half](const std::array<double, 4>& v) noexcept { return vld1q_f64(std::span(v).subspan(half * 2, 2).data()); };
            const float64x2_t d = vaddq_f64(vaddq_f64(vmulq_f64(p.x, at(group.normalX)), vmulq_f64(p.y, at(group.normalY))), vmulq_f64(p.z, at(group.normalZ)));
            if (vmaxvq_u32(vreinterpretq_u32_u64(vcgtq_f64(d, at(group.dist)))) != 0) {
                return false;
            }
        }
#endif
    }
    return true;
}

// the contents of the brushes that hold the point among the count primitives of the world's hierarchy from first
[[nodiscard]] COLLISION_ALWAYS_INLINE contentsFlags_t LeafContents(const Geometry& g, const PointLanes& p, std::size_t first, std::size_t count) noexcept
{
    const Hierarchy& h = g.hierarchy;
    auto contents = contentsFlags_t::CONTENTS_NONE;
    for (std::size_t k = first; k < first + count; k++) {
        const Primitive primitive = h.primitives[k];
        if (primitive.kind == Primitive::Kind::BRUSH) {
            const Brush& b = g.brushes[static_cast<std::size_t>(primitive.index)];
            if (InBrush(g, b, p)) {
                contents |= b.contents;
            }
        }
    }
    return contents;
}

// the walk down the hierarchy to the leaves whose box, widened by the margin, holds the point, the nodes tested by the
// ray given (SSE2 or NEON's four lanes, or AVX2's eight)
template <typename Ray> COLLISION_ALWAYS_INLINE contentsFlags_t WalkPointContents(const Geometry& g, const Vec3D& p, const Ray& ray) noexcept
{
    const Hierarchy& h = g.hierarchy;
    const PointLanes point = BroadcastPoint(p);
    auto contents = contentsFlags_t::CONTENTS_NONE;
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-member-init): 1 KB written before it is read, not cleared at each call
    std::array<std::uint32_t, HIERARCHY_STACK> stack;
    std::size_t top = 0;
    stack[top++] = PackChild(ChildKind::NODE, 0, 0);
    while (top > 0) {
        const std::uint32_t child = stack[--top];
        if (KindOf(child) == ChildKind::LEAF) {
            contents |= LeafContents(g, point, static_cast<std::size_t>(IndexOf(child)), static_cast<std::size_t>(CountOf(child)));
            continue;
        }
        const HierarchyNode& node = h.nodes[static_cast<std::size_t>(IndexOf(child))];
        for (unsigned mask = HitChildren(node, ray, 1.0f).mask; mask != 0; mask &= mask - 1) {
            const std::uint32_t hit = node.children[static_cast<std::size_t>(std::countr_zero(mask))];
            if (KindOf(hit) != ChildKind::EMPTY) {
                assert(top < stack.size());
                stack[top++] = hit;
            }
        }
    }
    return contents;
}

#if defined(__x86_64__) || defined(_M_X64)
// the walk with AVX2's eight lanes, on a processor that has them (Hierarchy::avx2)
COLLISION_TARGET_AVX2 [[nodiscard]] contentsFlags_t WalkPointContentsAvx2(const Geometry& g, const Vec3D& p, const RayValues& ray) noexcept
{
    return WalkPointContents(g, p, BroadcastWide(ray));
}
#endif

// the contents of the world's brushes that hold the point, found through the hierarchy: the leaves whose box, widened
// by the margin, holds it (a brush whose box does not hold it is in front of one of its axial sides); the patches have
// no volume and count for nothing, as in the BSP's leaf
[[nodiscard]] contentsFlags_t WorldPointContents(const Geometry& g, const Vec3D& p) noexcept
{
    const Hierarchy& h = g.hierarchy;
    const std::optional<RayValues> ray = MakeRay({.start = p, .end = p, .extents = {}}, h.magnitude);
    if (!ray || h.nodes.empty()) {
        // a coordinate that is not finite or beyond the limit, or no node: every brush
        return LeafContents(g, BroadcastPoint(p), 0, h.primitives.size());
    }

#if defined(__x86_64__) || defined(_M_X64)
    if (h.avx2) {
        return WalkPointContentsAvx2(g, p, *ray);
    }
#endif
    return WalkPointContents(g, p, Broadcast(*ray));
}

[[nodiscard]] contentsFlags_t PointContents(const Geometry& g, const Model& model, const Vec3D& p) noexcept
{
    if (UsesHierarchy(model)) {
        return WorldPointContents(g, p);
    }

    const PointLanes point = BroadcastPoint(p);
    auto contents = contentsFlags_t::CONTENTS_NONE;
    for (int k = 0; k < model.leaf.numBrushes; k++) {
        const Brush& b = g.brushes[static_cast<std::size_t>(g.leafBrushes[Index(model.leaf.firstBrush, k)])];
        if (InBrush(g, b, point)) {
            contents |= b.contents;
        }
    }
    return contents;
}

struct LeafList {
    std::span<int> list;
    int count = 0;
    Bounds bounds;
    int lastLeaf = 0; // the last leaf in a cluster, kept when the list is full
};

void StoreLeaf(const Geometry& g, LeafList& ll, int nodenum) noexcept
{
    const int leafNum = -1 - nodenum;

    // store the lastLeaf even if the list is overflowed
    if (g.leafs[static_cast<std::size_t>(leafNum)].cluster != -1) {
        ll.lastLeaf = leafNum;
    }

    if (static_cast<std::size_t>(ll.count) >= ll.list.size()) {
        return;
    }
    ll.list[static_cast<std::size_t>(ll.count++)] = leafNum;
}

void BoxLeafs(const Geometry& g, LeafList& ll, int nodenum) noexcept
{
    while (true) {
        if (nodenum < 0) {
            StoreLeaf(g, ll, nodenum);
            return;
        }

        const Node& node = g.nodes[static_cast<std::size_t>(nodenum)];
        const BoxSide s = BoxOnPlaneSide(ll.bounds, node.plane);
        if (s == BoxSide::FRONT) {
            nodenum = node.children[0];
        }
        else if (s == BoxSide::BACK) {
            nodenum = node.children[1];
        }
        else {
            // go down both
            BoxLeafs(g, ll, node.children[0]);
            nodenum = node.children[1];
        }
    }
}

[[nodiscard]] contentsFlags_t ModelContents(const Geometry& g, const Model& model) noexcept
{
    auto contents = contentsFlags_t::CONTENTS_NONE;
    for (int i = 0; i < model.leaf.numBrushes; i++) {
        contents |= g.brushes[static_cast<std::size_t>(g.leafBrushes[Index(model.leaf.firstBrush, i)])].contents;
    }
    for (int i = 0; i < model.leaf.numPatches; i++) {
        contents |= g.patches[static_cast<std::size_t>(g.leafPatches[Index(model.leaf.firstPatch, i)])].contents;
    }
    return contents;
}

} // namespace

} // namespace detail

Bounds ClipMap::ModelBounds(int model) const noexcept
{
    assert(model >= 0 && model < NumModels());
    return geometry_.models[static_cast<std::size_t>(model)].bounds;
}

contentsFlags_t ClipMap::ModelContents(int model) const noexcept
{
    assert(model >= 0 && model < NumModels());
    return detail::ModelContents(geometry_, geometry_.models[static_cast<std::size_t>(model)]);
}

contentsFlags_t ClipMap::PointContents(const Vec3& point, int model) const noexcept
{
    assert(model >= 0 && model < NumModels());
    return detail::PointContents(geometry_, geometry_.models[static_cast<std::size_t>(model)], detail::ToReal<double>(point));
}

contentsFlags_t ClipMap::TransformedPointContents(const Vec3& point, int model, const Placement& placement, TurnedModels& turned) const
{
    assert(model >= 0 && model < NumModels());
    if (detail::IsTurned(placement.angles)) {
        if (!turned.MayReach(*this, model, {.start = point, .end = point}, placement)) {
            return contentsFlags_t::CONTENTS_NONE;
        }
        return turned.Get(*this, model, placement.angles).PointContents(point, placement.origin);
    }
    return detail::PointContents(geometry_, geometry_.models[static_cast<std::size_t>(model)], detail::ToPlacedFrame<double>(point, placement.origin));
}

contentsFlags_t TurnedModel::PointContents(const Vec3& point, const Vec3& origin) const noexcept
{
    return detail::PointContents(geometry_, geometry_.models[0], detail::ToPlacedFrame<double>(point, origin));
}

int ClipMap::PointLeaf(const Vec3& point) const noexcept
{
    return detail::PointLeaf(geometry_, point);
}

BoxLeafsResult ClipMap::BoxLeafs(const Bounds& box, std::span<int> list) const noexcept
{
    detail::LeafList ll{.list = list, .count = 0, .bounds = box, .lastLeaf = 0};
    detail::BoxLeafs(geometry_, ll, 0);
    return {.count = ll.count, .lastLeaf = ll.lastLeaf};
}

int ClipMap::LeafCluster(int leaf) const noexcept
{
    assert(leaf >= 0 && leaf < NumLeafs());
    return geometry_.leafs[static_cast<std::size_t>(leaf)].cluster;
}

int ClipMap::LeafArea(int leaf) const noexcept
{
    assert(leaf >= 0 && leaf < NumLeafs());
    return geometry_.leafs[static_cast<std::size_t>(leaf)].area;
}

void ClusterSet::Assign(std::span<const int> clusters)
{
    bits_.clear();
    if (clusters.empty()) {
        return;
    }
    const auto [low, high] = std::ranges::minmax(clusters);
    assert(low >= 0);
    first_ = static_cast<std::size_t>(low) / 8;
    bits_.resize((static_cast<std::size_t>(high) / 8) - first_ + 1);
    for (const int cluster : clusters) {
        const auto c = static_cast<std::size_t>(cluster);
        bits_[(c / 8) - first_] |= static_cast<std::uint8_t>(1U << (c % 8));
    }
}

bool ClusterSet::Meets(std::span<const std::uint8_t> row) const noexcept
{
    for (std::size_t i = 0; i < bits_.size() && first_ + i < row.size(); i++) {
        if ((bits_[i] & row[first_ + i]) != 0) {
            return true;
        }
    }
    return false;
}

std::span<const std::uint8_t> ClipMap::ClusterVisibility(int cluster) const noexcept
{
    if (cluster < 0 || cluster >= numClusters_ || !vised_) {
        return visibility_;
    }

    const auto offset = static_cast<std::size_t>(cluster) * static_cast<std::size_t>(clusterBytes_);
    return std::span(visibility_).subspan(std::min(offset, visibility_.size()));
}

void ClipMap::FloodArea(AreaFlood flood) noexcept
{
    const int areaNum = flood.area;
    const int floodnum = flood.number;
    Area& area = areas_[static_cast<std::size_t>(areaNum)];

    if (area.floodvalid == floodvalid_) {
        // the doors are counted between two areas both ways, so a flood reaches each area of its region once
        assert(area.floodnum == floodnum);
        return;
    }

    area.floodnum = floodnum;
    area.floodvalid = floodvalid_;
    const int numAreas = NumAreas();
    for (int i = 0; i < numAreas; i++) {
        if (areaPortals_[(static_cast<std::size_t>(areaNum) * static_cast<std::size_t>(numAreas)) + static_cast<std::size_t>(i)] > 0) {
            FloodArea({.area = i, .number = floodnum});
        }
    }
}

void ClipMap::FloodAreaConnections() noexcept
{
    // all current floods are now invalid
    floodvalid_++;
    int floodnum = 0;

    const int numAreas = NumAreas();
    for (int i = 0; i < numAreas; i++) {
        if (areas_[static_cast<std::size_t>(i)].floodvalid == floodvalid_) {
            continue; // already flooded into
        }
        floodnum++;
        FloodArea({.area = i, .number = floodnum});
    }
}

bool ClipMap::AdjustAreaPortalState(int area1, int area2, bool open) noexcept
{
    assert(area1 >= 0 && area2 >= 0 && area1 < NumAreas() && area2 < NumAreas());
    const auto n = static_cast<std::size_t>(NumAreas());
    int& forward = areaPortals_[(static_cast<std::size_t>(area1) * n) + static_cast<std::size_t>(area2)];
    int& backward = areaPortals_[(static_cast<std::size_t>(area2) * n) + static_cast<std::size_t>(area1)];

    if (open) {
        forward++;
        backward++;
    }
    else {
        if (backward <= 0) {
            return false; // closed more often than opened: the counts left as they are
        }
        forward--;
        backward--;
    }

    FloodAreaConnections();
    return true;
}

void ClipMap::SetAreaPortals(std::span<const int> counts) noexcept
{
    assert(counts.size() == areaPortals_.size());
    std::copy_n(counts.begin(), std::min(counts.size(), areaPortals_.size()), areaPortals_.begin());
    FloodAreaConnections();
}

void ClipMap::CloseAreaPortals() noexcept
{
    std::ranges::fill(areaPortals_, 0);
    FloodAreaConnections();
}

contentsFlags_t ClipMap::AllContents() const noexcept
{
    contentsFlags_t contents = contentsFlags_t::CONTENTS_NONE;
    for (const detail::Brush& brush : geometry_.brushes) {
        contents |= brush.contents;
    }
    for (const detail::Patch& patch : geometry_.patches) {
        contents |= patch.contents;
    }
    return contents;
}

bool ClipMap::AreasConnected(int area1, int area2) const noexcept
{
    assert(area1 >= 0 && area2 >= 0 && area1 < NumAreas() && area2 < NumAreas());
    return areas_[static_cast<std::size_t>(area1)].floodnum == areas_[static_cast<std::size_t>(area2)].floodnum;
}

int ClipMap::WriteAreaBits(std::span<std::uint8_t> buffer, int area) const noexcept
{
    const int numAreas = NumAreas();
    const int bytes = (numAreas + 7) / 8;
    assert(buffer.size() >= static_cast<std::size_t>(bytes));
    assert(area >= 0 && area < numAreas);

    const int floodnum = areas_[static_cast<std::size_t>(area)].floodnum;
    for (int i = 0; i < numAreas; i++) {
        if (areas_[static_cast<std::size_t>(i)].floodnum == floodnum) {
            buffer[static_cast<std::size_t>(i / 8)] |= static_cast<std::uint8_t>(1U << static_cast<unsigned>(i % 8));
        }
    }
    return bytes;
}

int ClipMap::WriteAllAreaBits(std::span<std::uint8_t> buffer) const noexcept
{
    const int bytes = (NumAreas() + 7) / 8;
    assert(buffer.size() >= static_cast<std::size_t>(bytes));
    std::fill_n(buffer.begin(), bytes, std::uint8_t{255});
    return bytes;
}

contentsFlags_t BoxModel::PointContents(const Vec3& point) const noexcept
{
    return detail::PointContents(geometry_, geometry_.models[0], detail::ToReal<double>(point));
}

contentsFlags_t BoxModel::TransformedPointContents(const Vec3& point, const Placement& placement) const noexcept
{
    return detail::PointContents(geometry_, geometry_.models[0], detail::ToPlacedFrame<double>(point, placement.origin));
}

} // namespace collision
