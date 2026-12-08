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

// A surface's triangles in a tree of boxes, four children per node, built once on the model's rest pose and refitted
// to each pose's skinned vertices (van den Bergen, Efficient collision detection of complex deformable models using
// AABB trees, 1997: the leaves' boxes, then their parents', in one pass), so that a sweep tests only the triangles whose
// boxes it meets (trace.h, SweepTree). The tree only finds the triangles; the sweep's exact test decides, so that the
// result is the one of the sweep over all the triangles, to the bit.
#pragma once

#include "vertex.h"

#include <shared/rd-common/mdx_format.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

namespace ghoul2 {

// four children per node, their boxes tested at once (SSE2, NEON); at most four triangles per leaf, as Jolt Physics'
// meshes for speed (MeshShapeSettings::mMaxTrianglesPerLeaf: "between 4 (for better performance) and 8")
inline constexpr std::size_t TREE_WIDTH = 4;
inline constexpr std::size_t TREE_LEAF_TRIANGLES = 4;

// the deepest a tree goes: below TREE_SPLIT_DEPTH levels a node's triangles are split by their number, which halves
// them at each level (2^32 triangles within 32 levels more)
inline constexpr std::size_t TREE_SPLIT_DEPTH = 24;
inline constexpr std::size_t TREE_MAX_DEPTH = TREE_SPLIT_DEPTH + 32;

// a node: each child a node (first is its index) or a leaf (count triangles from first in the tree's order)
struct TreeNode {
    std::array<std::uint32_t, TREE_WIDTH> first{};
    std::array<std::uint8_t, TREE_WIDTH> count{}; // a leaf's triangles
    std::uint8_t children = 0;                    // the children used, from the first
    std::uint8_t leaves = 0;                      // bit c: child c a leaf

    [[nodiscard]] constexpr bool IsLeaf(std::size_t c) const noexcept { return ((static_cast<unsigned>(leaves) >> c) & 1U) != 0; }
};
static_assert(sizeof(TreeNode) == 24);

// a node's children's boxes in one pose, each coordinate of the four in a row; the children not used take the first's
struct TreeBoxes {
    std::array<std::array<float, TREE_WIDTH>, 3> min{};
    std::array<std::array<float, TREE_WIDTH>, 3> max{};
};

// the tree of triangles (three indices of corners in positions each), built on positions by the surface area
// heuristic over 32 bins of the triangles' centres, the same tree on every compiler and system
class TriangleTree;
[[nodiscard]] TriangleTree BuildTriangleTree(std::span<const std::array<float, 3>> positions, std::span<const mdxmTriangle_t> triangles);

// a surface's tree: the root first, each node before its children; no node for a surface without triangles (as made
// empty). Its nodes and order are BuildTriangleTree's, which keeps them consistent
class TriangleTree {
public:
    TriangleTree() = default;

    [[nodiscard]] std::span<const TreeNode> Nodes() const noexcept { return nodes_; }
    // the surface's triangles in the leaves' order
    [[nodiscard]] std::span<const std::uint32_t> Order() const noexcept { return order_; }

private:
    TriangleTree(std::vector<TreeNode> nodes, std::vector<std::uint32_t> order) noexcept : nodes_(std::move(nodes)), order_(std::move(order)) {}

    std::vector<TreeNode> nodes_;
    std::vector<std::uint32_t> order_;

    friend TriangleTree BuildTriangleTree(std::span<const std::array<float, 3>> positions, std::span<const mdxmTriangle_t> triangles);
};

// the tree's boxes in one pose, one per node, from the vertices as skinned
void RefitTriangleTree(const TriangleTree& tree, std::span<const SkinnedVertex> vertices, std::span<const mdxmTriangle_t> triangles,
                       std::span<TreeBoxes> boxes) noexcept;

// a surface's box in one pose, which holds its triangles, and whether its tree's boxes were refitted to that pose yet:
// the tree is refitted only for a sweep that may reach the box (trace.h, SweepMayReach)
struct SurfaceBounds {
    std::array<float, 3> min{};
    std::array<float, 3> max{};
    bool refitted = false;
};

// the box of the vertices (at least one), the tree not refitted yet
[[nodiscard]] SurfaceBounds BoundVertices(std::span<const SkinnedVertex> vertices) noexcept;

} // namespace ghoul2
