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

// tree.cpp -- a surface's triangles' tree built (the children of a node split by the surface area heuristic over 32 bins
// of the triangles' centres, the child with the most triangles split again until the node has four, as the world's
// hierarchy does: src/shared/collision/hierarchy.cpp) and refitted to a pose

#include "tree.h"

#include "vertex.h"

#include <shared/rd-common/mdx_format.h>

#include <algorithm>
#include <limits>
#include <utility>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace ghoul2 {

namespace {

constexpr std::size_t BINS = 32;

using Point = std::array<float, 3>;

struct Bounds {
    Point lo{std::numeric_limits<float>::max(), std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
    Point hi{std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest()};
};

void Grow(Bounds& b, Point p) noexcept
{
    for (std::size_t i = 0; i < 3; i++) {
        b.lo[i] = std::min(b.lo[i], p[i]);
        b.hi[i] = std::max(b.hi[i], p[i]);
    }
}

void Grow(Bounds& b, const Bounds& with) noexcept
{
    Grow(b, with.lo);
    Grow(b, with.hi);
}

// half a box's surface, what the heuristic weighs a child's chance of being entered by; 0 for no box
[[nodiscard]] float HalfArea(const Bounds& b) noexcept
{
    if (b.lo[0] > b.hi[0]) {
        return 0.0f;
    }
    const float x = b.hi[0] - b.lo[0];
    const float y = b.hi[1] - b.lo[1];
    const float z = b.hi[2] - b.lo[2];
    return (x * y) + (y * z) + (z * x);
}

// a triangle's box, the centre the splits sort it by, its number in the surface
struct Item {
    Bounds box;
    Point centre{};
    std::uint32_t triangle = 0;
};

// a range of the items
struct Range {
    std::size_t begin = 0;
    std::size_t end = 0;
    [[nodiscard]] std::size_t Size() const noexcept { return end - begin; }
};

// the bins along an axis: from where, how many per unit
struct Binning {
    float from = 0.0f;
    float scale = 0.0f;
    // the first bin for a centre below the range or not a number, the last beyond it: no conversion of a float out of
    // a size's range, which C++ leaves undefined
    [[nodiscard]] std::size_t Bin(float x) const noexcept
    {
        const float place = (x - from) * scale;
        if (!(place >= 0.0f)) {
            return 0;
        }
        return place < static_cast<float>(BINS - 1) ? static_cast<std::size_t>(place) : BINS - 1;
    }
};

class Builder {
public:
    explicit Builder(std::vector<Item> items) : items_(std::move(items)) {}

    // the tree's nodes and order
    struct Built {
        std::vector<TreeNode> nodes;
        std::vector<std::uint32_t> order;
    };

    Built Build()
    {
        if (!items_.empty()) {
            Node({.begin = 0, .end = items_.size()}, 0);
        }
        return std::move(built_);
    }

private:
    // where a range is split: by the heuristic's least cost (each side's triangles times its half area, the first axis
    // and bin of equal costs), both sides holding some; at its middle when no axis parts the centres or the tree is
    // deep. The items moved by a stable partition
    std::size_t Split(const Range& range, std::size_t depth)
    {
        const std::size_t middle = range.begin + (range.Size() / 2);
        if (depth >= TREE_SPLIT_DEPTH) {
            return middle;
        }
        Bounds centres;
        for (std::size_t i = range.begin; i < range.end; i++) {
            Grow(centres, items_[i].centre);
        }
        float bestCost = std::numeric_limits<float>::max();
        std::size_t bestAxis = 3;
        std::size_t bestBin = 0;
        Binning bestBinning;
        for (std::size_t axis = 0; axis < 3; axis++) {
            const float extent = centres.hi[axis] - centres.lo[axis];
            if (!(extent > 0.0f)) {
                continue;
            }
            const Binning binning{.from = centres.lo[axis], .scale = static_cast<float>(BINS) / extent};
            std::array<std::size_t, BINS> counts{};
            std::array<Bounds, BINS> boxes{};
            for (std::size_t i = range.begin; i < range.end; i++) {
                const std::size_t bin = binning.Bin(items_[i].centre[axis]);
                counts[bin]++;
                Grow(boxes[bin], items_[i].box);
            }
            // the right sides' counts and areas, from the last bin down
            std::array<std::size_t, BINS> rightCounts{};
            std::array<float, BINS> rightAreas{};
            Bounds right;
            std::size_t rightCount = 0;
            for (std::size_t bin = BINS; bin-- > 1;) {
                Grow(right, boxes[bin]);
                rightCount += counts[bin];
                rightCounts[bin] = rightCount;
                rightAreas[bin] = HalfArea(right);
            }
            Bounds left;
            std::size_t leftCount = 0;
            for (std::size_t bin = 0; bin + 1 < BINS; bin++) {
                Grow(left, boxes[bin]);
                leftCount += counts[bin];
                if (leftCount == 0 || rightCounts[bin + 1] == 0) {
                    continue;
                }
                const float cost = (static_cast<float>(leftCount) * HalfArea(left)) + (static_cast<float>(rightCounts[bin + 1]) * rightAreas[bin + 1]);
                if (cost < bestCost) {
                    bestCost = cost;
                    bestAxis = axis;
                    bestBin = bin;
                    bestBinning = binning;
                }
            }
        }
        if (bestAxis == 3) {
            return middle;
        }
        const auto first = items_.begin() + static_cast<std::ptrdiff_t>(range.begin);
        const auto last = items_.begin() + static_cast<std::ptrdiff_t>(range.end);
        const auto cut = std::stable_partition(first, last, [&](const Item& item) noexcept { return bestBinning.Bin(item.centre[bestAxis]) <= bestBin; });
        return static_cast<std::size_t>(cut - items_.begin());
    }

    // a node over the range and its children, the node before them; its index
    std::uint32_t Node(const Range& range, std::size_t depth)
    {
        const auto index = static_cast<std::uint32_t>(built_.nodes.size());
        built_.nodes.emplace_back();
        std::array<Range, TREE_WIDTH> children{};
        children[0] = range;
        std::size_t used = 1;
        while (used < TREE_WIDTH) {
            // the child with the most triangles, beyond a leaf's, split again
            std::size_t widest = TREE_WIDTH;
            for (std::size_t c = 0; c < used; c++) {
                if (children[c].Size() > TREE_LEAF_TRIANGLES && (widest == TREE_WIDTH || children[c].Size() > children[widest].Size())) {
                    widest = c;
                }
            }
            if (widest == TREE_WIDTH) {
                break;
            }
            const Range whole = children[widest];
            const std::size_t cut = Split(whole, depth);
            for (std::size_t c = used; c > widest + 1; c--) {
                children[c] = children[c - 1];
            }
            children[widest] = {.begin = whole.begin, .end = cut};
            children[widest + 1] = {.begin = cut, .end = whole.end};
            used++;
        }
        for (std::size_t c = 0; c < used; c++) {
            const Range& child = children[c];
            if (child.Size() <= TREE_LEAF_TRIANGLES) {
                built_.nodes[index].first[c] = static_cast<std::uint32_t>(built_.order.size());
                built_.nodes[index].count[c] = static_cast<std::uint8_t>(child.Size());
                built_.nodes[index].leaves = static_cast<std::uint8_t>(built_.nodes[index].leaves | (1U << c));
                for (std::size_t i = child.begin; i < child.end; i++) {
                    built_.order.push_back(items_[i].triangle);
                }
            }
            else {
                const std::uint32_t node = Node(child, depth + 1);
                built_.nodes[index].first[c] = node;
            }
        }
        built_.nodes[index].children = static_cast<std::uint8_t>(used);
        return index;
    }

    std::vector<Item> items_;
    Built built_;
};

} // namespace

TriangleTree BuildTriangleTree(std::span<const std::array<float, 3>> positions, std::span<const mdxmTriangle_t> triangles)
{
    std::vector<Item> items(triangles.size());
    for (std::size_t k = 0; k < items.size(); k++) {
        Item& item = items[k];
        for (const int corner : triangles[k].indexes) {
            Grow(item.box, positions[static_cast<std::size_t>(corner)]);
        }
        for (std::size_t i = 0; i < 3; i++) {
            item.centre[i] = (item.box.lo[i] + item.box.hi[i]) * 0.5f;
        }
        item.triangle = static_cast<std::uint32_t>(k);
    }
    Builder::Built built = Builder(std::move(items)).Build();
    return {std::move(built.nodes), std::move(built.order)};
}

namespace {

// an empty box for the refits, grown by Grow with a coordinate not a number left out (std::min and std::max keep their
// first argument when the second is not a number): from its infinities, the same bits as from the first coordinate for
// coordinates that are numbers
constexpr Bounds EMPTY_BOX{.lo = {std::numeric_limits<float>::infinity(), std::numeric_limits<float>::infinity(), std::numeric_limits<float>::infinity()},
                           .hi = {-std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity()}};

} // namespace

SurfaceBounds BoundVertices(std::span<const SkinnedVertex> vertices) noexcept
{
    Bounds grown = EMPTY_BOX;
    for (const SkinnedVertex& v : vertices) {
        Grow(grown, v.position);
    }
    return {.min = grown.lo, .max = grown.hi};
}

void RefitTriangleTree(const TriangleTree& tree, std::span<const SkinnedVertex> vertices, std::span<const mdxmTriangle_t> triangles,
                       std::span<TreeBoxes> boxes) noexcept
{
    assert(boxes.size() >= tree.Nodes().size());
    // the children after their node: from the last node up, each child's box is ready when its node is refitted
    for (std::size_t n = tree.Nodes().size(); n-- > 0;) {
        const TreeNode& node = tree.Nodes()[n];
        TreeBoxes& b = boxes[n];
        for (std::size_t c = 0; c < node.children; c++) {
            Point lo{};
            Point hi{};
            if (!node.IsLeaf(c)) {
                const TreeBoxes& child = boxes[node.first[c]];
                const std::size_t lanes = tree.Nodes()[node.first[c]].children;
                for (std::size_t i = 0; i < 3; i++) {
                    lo[i] = child.min[i][0];
                    hi[i] = child.max[i][0];
                    for (std::size_t l = 1; l < lanes; l++) {
                        lo[i] = std::min(lo[i], child.min[i][l]);
                        hi[i] = std::max(hi[i], child.max[i][l]);
                    }
                }
            }
            else {
                Bounds grown = EMPTY_BOX;
                for (std::size_t j = node.first[c]; j < node.first[c] + node.count[c]; j++) {
                    const std::size_t k = tree.Order()[j];
                    for (const int corner : triangles[k].indexes) {
                        Grow(grown, vertices[static_cast<std::size_t>(corner)].position);
                    }
                }
                lo = grown.lo;
                hi = grown.hi;
            }
            for (std::size_t i = 0; i < 3; i++) {
                b.min[i][c] = lo[i];
                b.max[i][c] = hi[i];
            }
        }
        // the children not used: the first's box, numbers in every lane, which the walk's mask leaves out
        for (std::size_t c = node.children; c < TREE_WIDTH; c++) {
            for (std::size_t i = 0; i < 3; i++) {
                b.min[i][c] = b.min[i][0];
                b.max[i][c] = b.max[i][0];
            }
        }
    }
}

} // namespace ghoul2
