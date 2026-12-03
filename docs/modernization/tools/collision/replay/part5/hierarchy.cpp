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

// hierarchy.cpp -- the world's hierarchy built (hierarchy.h): the children of a node split directly by the surface area
// heuristic over 32 bins of the primitives' centres, as Embree's builder does (the range split, then the child of the
// largest area split again until the node is full), a leaf where testing its primitives costs less than a node and its
// split; and whether the processor walks it with AVX2.

#include "hierarchy.h"

#if defined(_MSC_VER) && !defined(__clang__)
#include <intrin.h>
#endif

#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <optional>
#include <utility>
#include <vector>

namespace collision_part5::detail {

namespace {

// a leaf holds at most this many primitives; a range is split over this many bins; a primitive's test costs this many
// tests of a node (2 and 8 measured the same as 4 with the three compilers)
constexpr int MAX_LEAF = 8;
constexpr int BINS = 32;
constexpr float PRIMITIVE_COST = 4.0f;
// below this depth a node is split in the middle of its list, so that the depth stays within HIERARCHY_MAX_DEPTH
// whatever the map (24 more levels of halves take 2^24 primitives)
constexpr int MAX_SAH_DEPTH = HIERARCHY_MAX_DEPTH - 24;

// a primitive's box and the centre the splits sort it by
struct Item {
    Bounds bounds;
    Vec3 centre{};
    Primitive primitive;
    contentsFlags_t contents = contentsFlags_t::CONTENTS_NONE;
};

[[nodiscard]] Bounds EmptyBounds() noexcept
{
    constexpr float FAR = std::numeric_limits<float>::max();
    return {.mins = {FAR, FAR, FAR}, .maxs = {-FAR, -FAR, -FAR}};
}

void Grow(Bounds& b, const Bounds& with) noexcept
{
    for (std::size_t i = 0; i < 3; i++) {
        b.mins[i] = std::min(b.mins[i], with.mins[i]);
        b.maxs[i] = std::max(b.maxs[i], with.maxs[i]);
    }
}

void Grow(Bounds& b, const Vec3& point) noexcept
{
    for (std::size_t i = 0; i < 3; i++) {
        b.mins[i] = std::min(b.mins[i], point[i]);
        b.maxs[i] = std::max(b.maxs[i], point[i]);
    }
}

// half a box's surface: what the heuristic weighs a child's chance of being entered by
[[nodiscard]] float HalfArea(const Bounds& b) noexcept
{
    const float dx = b.maxs[0] - b.mins[0];
    const float dy = b.maxs[1] - b.mins[1];
    const float dz = b.maxs[2] - b.mins[2];
    return (dx * dy) + (dy * dz) + (dz * dx);
}

// a range of the items, with the bounds of their boxes and of their centres
struct Range {
    int first = 0;
    int count = 0;
    Bounds bounds;
    Bounds centres;
};

// where a range is split: the axis, the last bin on the left, and the split's cost (each side's primitives times its
// half area)
struct Split {
    std::size_t axis = 0;
    int lastLeftBin = 0;
    float cost = 0.0f;
};

// the bins along an axis: from where, how many per unit
struct Binning {
    std::size_t axis = 0;
    float low = 0.0f;
    float scale = 0.0f;
};

[[nodiscard]] int BinOf(const Item& item, const Binning& binning) noexcept
{
    // the last bin for the centre at the far end, and for an infinity or a NaN, which a crafted map's centres closer than
    // a float's step give (the scale infinite): never converted to an int
    const float bin = (item.centre[binning.axis] - binning.low) * binning.scale;
    return bin < static_cast<float>(BINS - 1) ? static_cast<int>(bin) : BINS - 1;
}

[[nodiscard]] Binning BinningOf(const Bounds& centres, std::size_t axis) noexcept
{
    return {.axis = axis, .low = centres.mins[axis], .scale = static_cast<float>(BINS) / (centres.maxs[axis] - centres.mins[axis])};
}

// a coordinate within HIERARCHY_COORDINATE_LIMIT: false for NaN, as for an infinity
[[nodiscard]] bool WithinLimit(float x) noexcept
{
    return x >= -HIERARCHY_COORDINATE_LIMIT && x <= HIERARCHY_COORDINATE_LIMIT;
}

// the largest magnitude of a box's coordinates; none when one is beyond HIERARCHY_COORDINATE_LIMIT or not finite
[[nodiscard]] std::optional<float> BoxMagnitude(const Bounds& b) noexcept
{
    float magnitude = 0.0f;
    for (std::size_t i = 0; i < 3; i++) {
        if (!WithinLimit(b.mins[i]) || !WithinLimit(b.maxs[i])) {
            return std::nullopt;
        }
        magnitude = std::max({magnitude, b.mins[i] < 0.0f ? -b.mins[i] : b.mins[i], b.maxs[i] < 0.0f ? -b.maxs[i] : b.maxs[i]});
    }
    return magnitude;
}

class Builder {
public:
    explicit Builder(std::vector<Item> items) : items_(std::move(items)) {}

    [[nodiscard]] Hierarchy Build()
    {
        Hierarchy h;
        if (items_.empty()) {
            return h;
        }
        const int count = static_cast<int>(items_.size());
        const std::optional<float> magnitude = BoxMagnitude(RangeOf(0, count).bounds);
        if (!magnitude) {
            // a coordinate beyond the limit or not finite: no node, the traces test every primitive
            h.primitives.reserve(items_.size());
            h.contents.reserve(items_.size());
            for (const Item& item : items_) {
                h.primitives.push_back(item.primitive);
                h.contents.push_back(item.contents);
            }
            return h;
        }
        h.magnitude = *magnitude;
        h.depth = BuildNode(h, RangeOf(0, count), 1);
        assert(h.depth <= HIERARCHY_MAX_DEPTH);

        h.primitives.reserve(items_.size());
        h.contents.reserve(items_.size());
        for (const Item& item : items_) {
            h.primitives.push_back(item.primitive);
            h.contents.push_back(item.contents);
        }
        return h;
    }

private:
    [[nodiscard]] Range RangeOf(int first, int count) const noexcept
    {
        Range r{.first = first, .count = count, .bounds = EmptyBounds(), .centres = EmptyBounds()};
        for (int k = first; k < first + count; k++) {
            const Item& item = items_[static_cast<std::size_t>(k)];
            Grow(r.bounds, item.bounds);
            Grow(r.centres, item.centre);
        }
        return r;
    }

    // the split of the lowest cost over the bins, the first axis and bin on equal costs; none when every centre is at
    // one place
    [[nodiscard]] std::optional<Split> FindSplit(const Range& r) const noexcept
    {
        std::optional<Split> best;
        float bestCost = std::numeric_limits<float>::max();
        for (std::size_t axis = 0; axis < 3; axis++) {
            if (!(r.centres.maxs[axis] - r.centres.mins[axis] > 0.0f)) {
                continue;
            }
            const Binning binning = BinningOf(r.centres, axis);
            std::array<int, BINS> binCount{};
            std::array<Bounds, BINS> binBounds{};
            binBounds.fill(EmptyBounds());
            for (int k = r.first; k < r.first + r.count; k++) {
                const Item& item = items_[static_cast<std::size_t>(k)];
                const auto bin = static_cast<std::size_t>(BinOf(item, binning));
                binCount[bin]++;
                Grow(binBounds[bin], item.bounds);
            }

            // the right side's count and area for each place of the split, from the right
            const auto last = static_cast<std::size_t>(BINS - 1);
            std::array<int, BINS> rightCount{};
            std::array<float, BINS> rightArea{};
            Bounds right = EmptyBounds();
            int rightSum = 0;
            for (std::size_t bin = last; bin > 0; bin--) {
                rightSum += binCount[bin];
                Grow(right, binBounds[bin]);
                rightCount[bin - 1] = rightSum;
                rightArea[bin - 1] = rightSum > 0 ? HalfArea(right) : 0.0f;
            }

            Bounds left = EmptyBounds();
            int leftSum = 0;
            for (std::size_t bin = 0; bin < last; bin++) {
                leftSum += binCount[bin];
                Grow(left, binBounds[bin]);
                if (leftSum == 0 || rightCount[bin] == 0) {
                    continue;
                }
                const float cost = (static_cast<float>(leftSum) * HalfArea(left)) + (static_cast<float>(rightCount[bin]) * rightArea[bin]);
                if (cost < bestCost) {
                    bestCost = cost;
                    best = Split{.axis = axis, .lastLeftBin = static_cast<int>(bin), .cost = cost};
                }
            }
        }
        return best;
    }

    // the items' order once split: those of the left bins first, each side in its former order; where the right starts
    [[nodiscard]] int Partition(const Range& r, const Split& split)
    {
        const Binning binning = BinningOf(r.centres, split.axis);
        const auto begin = items_.begin() + r.first;
        const auto middle = std::stable_partition(begin, begin + r.count, [&](const Item& item) { return BinOf(item, binning) <= split.lastLeftBin; });
        return r.first + static_cast<int>(middle - begin);
    }

    // where the range is split by the heuristic over bins, or in the middle of its list when no split has two sides
    // and below the heuristic's depth
    [[nodiscard]] int Middle(const Range& r, int depth)
    {
        if (depth < MAX_SAH_DEPTH) {
            if (const std::optional<Split> split = FindSplit(r)) {
                const int at = Partition(r, *split);
                if (at > r.first && at < r.first + r.count) {
                    return at;
                }
            }
        }
        return r.first + (r.count / 2);
    }

    // whether a range is a leaf: one primitive; or few enough, and testing them costs less than a
    // node's test and its best split's primitives (the costs in a node's test, the primitives weighted by their share of
    // the range's half area); or past the heuristic's depth, few enough
    [[nodiscard]] bool IsLeaf(const Range& r, int depth) const noexcept
    {
        if (r.count <= 1) {
            return true;
        }
        if (r.count > MAX_LEAF) {
            return false;
        }
        if (depth >= MAX_SAH_DEPTH) {
            return true;
        }
        const std::optional<Split> split = FindSplit(r);
        if (!split) {
            return true; // every centre at one place: no split separates them
        }
        const float area = HalfArea(r.bounds);
        const float leafCost = PRIMITIVE_COST * static_cast<float>(r.count) * area;
        const float splitCost = area + (PRIMITIVE_COST * split->cost);
        return leafCost <= splitCost;
    }

    // the range, which is not a leaf, as a node of HIERARCHY_WIDTH children (Embree's: split, then the child of the
    // largest area split again until the node is full, the first on equal areas); returns the depth of its
    // deepest leaf in nodes
    int BuildNode(Hierarchy& h, const Range& range, int depth)
    {
        std::array<Range, HIERARCHY_WIDTH> children{};
        std::size_t count = 0;
        if (IsLeaf(range, depth)) {
            children[count++] = range; // the whole map a leaf: a root of one child
        }
        else {
            const int middle = Middle(range, depth);
            children[count++] = RangeOf(range.first, middle - range.first);
            children[count++] = RangeOf(middle, range.first + range.count - middle);
        }
        while (count < children.size()) {
            std::optional<std::size_t> open;
            float openArea = -1.0f;
            for (std::size_t k = 0; k < count; k++) {
                if (children[k].count > 1 && HalfArea(children[k].bounds) > openArea) {
                    openArea = HalfArea(children[k].bounds);
                    open = k;
                }
            }
            if (!open) {
                break;
            }
            const Range split = children[*open];
            const int middle = Middle(split, depth);
            children[*open] = RangeOf(split.first, middle - split.first);
            children[count++] = RangeOf(middle, split.first + split.count - middle);
        }

        const auto index = h.nodes.size();
        h.nodes.emplace_back();
        int deepest = 1;
        for (std::size_t lane = 0; lane < children.size(); lane++) {
            if (lane >= count) {
                continue; // EMPTY, the node's zeros
            }
            const Range& child = children[lane];
            SetLane(h.nodes[index], lane, child.bounds);
            if (IsLeaf(child, depth + 1)) {
                h.nodes[index].children[lane] = Child(ChildKind::LEAF, child.count, child.first);
                continue;
            }
            const int sub = static_cast<int>(h.nodes.size());
            const int subDepth = BuildNode(h, child, depth + 1);
            h.nodes[index].children[lane] = Child(ChildKind::NODE, 0, sub); // after the call: the vector may have moved
            deepest = std::max(deepest, subDepth + 1);
        }
        return deepest;
    }

    // the child's box in its lane
    static void SetLane(HierarchyNode& node, std::size_t lane, const Bounds& b) noexcept
    {
        for (std::size_t i = 0; i < 3; i++) {
            node.min[i][lane] = b.mins[i];
            node.max[i][lane] = b.maxs[i];
        }
    }

    [[nodiscard]] static std::uint32_t Child(ChildKind kind, int count, int index) noexcept
    {
        assert(count >= 0 && count <= MAX_LEAF_PRIMITIVES && index >= 0 && static_cast<std::uint32_t>(index) <= MAX_CHILD_INDEX);
        return PackChild(kind, count, index);
    }

    std::vector<Item> items_;
};

} // namespace

Hierarchy BuildHierarchy(const Geometry& g, const Model& model, const HierarchyOptions& options)
{
    std::vector<bool> brushInWorld(g.brushes.size());
    std::vector<bool> patchInWorld(g.patches.size());
    const auto addLeaf = [&](const Leaf& leaf) {
        for (int k = 0; k < leaf.numBrushes; k++) {
            brushInWorld[static_cast<std::size_t>(g.leafBrushes[Index(leaf.firstBrush, k)])] = true;
        }
        for (int k = 0; k < leaf.numPatches; k++) {
            patchInWorld[static_cast<std::size_t>(g.leafPatches[Index(leaf.firstPatch, k)])] = true;
        }
    };
    if (model.kind != ModelKind::WORLD) {
        addLeaf(model.leaf);
    }
    else {
        // the leaves of the world's tree, from node 0
        std::vector<int> pending{0};
        while (!pending.empty()) {
            const int num = pending.back();
            pending.pop_back();
            if (num >= 0) {
                const Node& node = g.nodes[static_cast<std::size_t>(num)];
                pending.push_back(node.children[0]);
                pending.push_back(node.children[1]);
                continue;
            }
            addLeaf(g.leafs[static_cast<std::size_t>(-1 - num)]);
        }
    }

    // the brushes by their numbers, then the patches: the build's order, the same on every system
    std::vector<Item> items;
    const auto add = [&items](const Bounds& bounds, Primitive primitive, contentsFlags_t contents) {
        Item item{.bounds = bounds, .centre = {}, .primitive = primitive, .contents = contents};
        for (std::size_t i = 0; i < 3; i++) {
            item.centre[i] = 0.5f * (bounds.mins[i] + bounds.maxs[i]);
        }
        items.push_back(item);
    };
    for (std::size_t b = 0; b < g.brushes.size(); b++) {
        if (brushInWorld[b]) {
            add(g.brushes[b].bounds, {.kind = Primitive::Kind::BRUSH, .index = static_cast<int>(b)}, g.brushes[b].contents);
        }
    }
    for (std::size_t p = 0; p < g.patches.size(); p++) {
        if (patchInWorld[p]) {
            add(g.patchCollides[p].bounds, {.kind = Primitive::Kind::PATCH, .index = static_cast<int>(p)}, g.patches[p].contents);
        }
    }
    Hierarchy h = Builder(std::move(items)).Build();
    h.avx2 = options.allowAvx2 && ProcessorHasAvx2();
    return h;
}

bool ProcessorHasAvx2() noexcept
{
#if defined(_MSC_VER) && !defined(__clang__)
    // AVX2's leaf 7 present, AVX and the system's saving of its registers (OSXSAVE, then XCR0's bits 1 and 2), AVX2
    std::array<int, 4> r{};
    __cpuid(r.data(), 0);
    if (r[0] < 7) {
        return false;
    }
    __cpuid(r.data(), 1);
    constexpr int OSXSAVE = 1 << 27;
    constexpr int AVX = 1 << 28;
    if ((r[2] & OSXSAVE) == 0 || (r[2] & AVX) == 0 || (_xgetbv(0) & 6U) != 6U) {
        return false;
    }
    __cpuidex(r.data(), 7, 0);
    constexpr int AVX2 = 1 << 5;
    return (r[1] & AVX2) != 0;
#else
#ifdef __x86_64__
    // the compiler's runtime asks the processor and the system (XCR0) as above; it returns an int with GCC, a bool with
    // clang
    return __builtin_cpu_supports("avx2");
#else
    return false; // arm64: NEON's four lanes
#endif
#endif
}

std::optional<RayValues> MakeRay(const SweptBox& box, float treeMagnitude) noexcept
{
    // the ray built where it is returned, one object on every path: a ray filled apart and copied into the optional
    // would be stored a value at a time and read back by wider loads (GCC), which the processor cannot forward
    std::optional<RayValues> ray;

    // the trace's points rounded to floats once (a double beyond the largest float an infinity): one rounding more,
    // under the margin's 2^-19 of the largest coordinate; then, in a straight line, their largest magnitude and whether
    // every one is within the limit (false for a NaN, as for an infinity)
    Vec3 start{};
    Vec3 end{};
    Vec3 size{};
    float magnitude = 0.0f;
    unsigned within = 1;
    for (std::size_t i = 0; i < 3; i++) {
        start[i] = static_cast<float>(box.start[i]);
        end[i] = static_cast<float>(box.end[i]);
        size[i] = static_cast<float>(box.extents[i]);
        for (const float x : {start[i], end[i], size[i]}) {
            // x < 0 ? -x : x to the bit (the sign of -0 and a NaN kept), in one maximum, which GCC does not find from
            // the condition
            const float a = std::max(x, -x);
            within &= static_cast<unsigned>(a <= HIERARCHY_COORDINATE_LIMIT);
            magnitude = std::max(magnitude, a);
        }
    }
    if (within == 0) {
        return ray;
    }

    const float margin = HIERARCHY_MARGIN + (std::max(magnitude, treeMagnitude) * HIERARCHY_MARGIN_PER_UNIT);
    RayValues& values = ray.emplace();
    for (std::size_t i = 0; i < 3; i++) {
        const float move = end[i] - start[i];
        const float inverse = move != 0.0f ? std::clamp(1.0f / move, -INVERSE_LIMIT, INVERSE_LIMIT) : INVERSE_LIMIT;
        // a box given with a corner past the other has a negative half extent: its magnitude is how far it reaches
        const float reach = std::max(size[i], -size[i]) + margin;
        values.low[i] = -reach - start[i];
        values.high[i] = reach - start[i];
        values.inverse[i] = inverse;
    }
    return ray;
}

} // namespace collision_part5::detail
