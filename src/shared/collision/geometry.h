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

// geometry.h -- what the collision tests: the brushes and their sides (each with a copy of its plane), the curved patches cut into facets,
// the BSP tree's nodes and leaves, the models (the world and the brush models: doors, movers), and the world's brushes
// and patches in a hierarchy of boxes (hierarchy.h). A map's clip map (collision.h) holds one, the temporary box
// another; the traces and the contents read them (trace.cpp, world.cpp). Every reference is an index into the arrays
// of the same Geometry.

#include "vector.h"

#include <shared/qcommon/q_collision.h>
#include <shared/qcommon/q_plane.h>
#include <shared/qcommon/q_surfaceflags.h>

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

namespace collision {

// a brush or a curved patch of a clip map, by its number: the debug drawing names what it draws by it (debug.h), the
// world's hierarchy lists its leaves' by it, and the tie rule of the traces ranks by it (the brushes first)
struct Primitive {
    enum class Kind {
        BRUSH,
        PATCH,
    };
    Kind kind = Kind::BRUSH;
    int index = 0;

    [[nodiscard]] friend bool operator==(const Primitive&, const Primitive&) noexcept = default;
};

struct HierarchyOptions {
    bool allowAvx2 = true; // false: the SSE2 walk on any processor, for the tools to measure and compare the two
};

} // namespace collision

namespace collision::detail {

// a copy of the side's plane, its type and sign bits; the traces read its normal and distance in double from the
// brush's plane groups, which also hold a turned copy's planes (turn.cpp) unrounded
struct BrushSide {
    cplane_t plane{};                                        // its normal pointing out of the brush
    surfaceFlags_t surfaceFlags = surfaceFlags_t::SURF_NONE; // its shader's
    // a bevel, added for the boxes aligned with the axes: by the map's compiler (its shader noshader), or by a turned
    // copy (turn.cpp), which leaves the compiler's out and adds its own
    bool bevel = false;
};

// a convex volume: the intersection of the half-spaces behind its sides' planes; the map compiler writes the six axial
// sides first, -x, +x, -y, +y, -z, +z, from which its bounds come
struct Brush {
    contentsFlags_t contents = contentsFlags_t::CONTENTS_NONE; // its shader's
    Bounds bounds;
    int firstSide = 0;
    int numSides = 0;
    int firstGroup = 0; // its sides' planes four by four, in Geometry::planeGroups
};

// four sides' planes of a brush, a lane each, as the traces test them four at once (exact.h): the brush's sides in
// their order, the last group's unused lanes zeros; the map's floats held as doubles, which the tests load as they are
// (faster than converting the floats in the registers with clang and GCC, the same with MSVC; 144 bytes a group)
struct PlaneGroup {
    std::array<double, 4> normalX{};
    std::array<double, 4> normalY{};
    std::array<double, 4> normalZ{};
    std::array<double, 4> dist{};
    std::array<std::uint32_t, 4> signbits{}; // the plane's: the box's corner that meets it first
};

// a facet's planes: up to 4 borders, 6 axial bevels and 16 edge bevels
inline constexpr int MAX_FACET_BORDERS = 4 + 6 + 16;

// a plane of a patch as a facet tests it, in 32 bits: its number in PatchCollide::planes, whether the facet tests it
// flipped (its normal pointing into the facet), and its normal's sign bits (the box's corner that reaches it first), so
// that a trace reads the plane's four numbers alone
class FacetPlane {
public:
    static constexpr std::uint32_t MAX_PLANES = std::uint32_t{1} << 28U; // a patch's planes at most

    constexpr FacetPlane() noexcept = default;
    constexpr FacetPlane(std::uint32_t plane, bool inward, std::uint32_t signbits) noexcept
        : bits_((plane << 4U) | (inward ? std::uint32_t{8} : std::uint32_t{0}) | (signbits & 7U))
    {
        assert(plane < MAX_PLANES && signbits < 8);
    }

    [[nodiscard]] constexpr std::size_t Plane() const noexcept { return bits_ >> 4U; }
    [[nodiscard]] constexpr bool Inward() const noexcept { return (bits_ & 8U) != 0; }
    [[nodiscard]] constexpr std::size_t Signbits() const noexcept { return bits_ & 7U; }

private:
    std::uint32_t bits_ = 0;
};

// a triangle or a flat quad of a patch's grid: its surface plane and the planes around it in PatchCollide::borders, the
// grid's borders first, then the bevels for the boxes aligned with the axes, then its back
struct Facet {
    FacetPlane surface;            // never flipped
    std::uint32_t firstBorder = 0; // in PatchCollide::borders
    std::uint8_t numBorders = 0;   // MAX_FACET_BORDERS at most
    std::uint8_t firstBevel = 0;   // the grid's borders before it: 3 or 4
};
static_assert(sizeof(Facet) == 12);

// a node of a patch's hierarchy of its facets' boxes: an inner node's two children at first and first + 1, a leaf's count
// facets from first in PatchCollide::facetOrder
struct FacetNode {
    Bounds bounds; // its facets' polygons' boxes, rounded outward to floats
    std::uint32_t first = 0;
    std::uint32_t count = 0; // 0: an inner node
};

template <typename Real> struct PatchCollide {
    Bounds bounds; // the grid's points, widened by 1 unit, rounded outward to floats
    std::vector<Plane4T<Real>> planes;
    std::vector<Facet> facets;
    std::vector<FacetPlane> borders; // each facet's in a row, in the facets' order
    // the facets' hierarchy, so that a trace tests the facets near it alone; none for a patch of few facets
    std::vector<FacetNode> nodes;
    std::vector<std::uint32_t> facetOrder; // the leaves' facets

    [[nodiscard]] std::span<const FacetPlane> Borders(const Facet& facet) const noexcept
    {
        return std::span(borders).subspan(facet.firstBorder, facet.numBorders);
    }
};

// its facets in Geometry::patchCollides, at the same index
struct Patch {
    surfaceFlags_t surfaceFlags = surfaceFlags_t::SURF_NONE;
    contentsFlags_t contents = contentsFlags_t::CONTENTS_NONE;
};

struct Leaf {
    int cluster = 0; // -1: an opaque leaf, in no cluster
    int area = 0;
    int firstBrush = 0; // in Geometry::leafBrushes
    int numBrushes = 0;
    int firstPatch = 0; // in Geometry::leafPatches
    int numPatches = 0;
};

// with a copy of its plane, as a brush side
struct Node {
    cplane_t plane{};
    std::array<int, 2> children{}; // in front of the plane, behind it: a node, or -1 - a leaf's number
};

// where a model's brushes and patches come from, and how a trace finds them
enum class ModelKind {
    WORLD,        // a map's model 0: the BSP tree's leaves from node 0, traced through the hierarchy; its leaf lists none
    PLACED_WORLD, // a sub-BSP's model 0, a whole map misc_bsp places in another: its leaf's list, traced through the hierarchy
    BRUSH_MODEL,  // a door, a mover: its leaf's list, each brush and patch tested
};

// the world, a sub-BSP's architecture or a brush model
struct Model {
    Bounds bounds; // spread by a unit on each side
    Leaf leaf;
    ModelKind kind = ModelKind::BRUSH_MODEL;
};

// whether the model is traced through its clip map's hierarchy (Geometry::hierarchy)
[[nodiscard]] constexpr bool UsesHierarchy(const Model& model) noexcept
{
    return model.kind != ModelKind::BRUSH_MODEL;
}

// what a child of a hierarchy's node is
enum class ChildKind { // two bits of a child's reference
    EMPTY,             // a node with fewer children than its width
    NODE,
    LEAF,
};

// a child of a hierarchy's node in 32 bits: its kind (2 bits), a leaf's number of primitives (4 bits), the index of the
// node, or of the leaf's first primitive in Hierarchy::primitives (26 bits)
inline constexpr int MAX_LEAF_PRIMITIVES = 15;
inline constexpr std::uint32_t MAX_CHILD_INDEX = (1U << 26U) - 1U;

[[nodiscard]] constexpr std::uint32_t PackChild(ChildKind kind, int count, int index) noexcept
{
    assert(count >= 0 && count <= MAX_LEAF_PRIMITIVES && index >= 0 && static_cast<std::uint32_t>(index) <= MAX_CHILD_INDEX);
    return (static_cast<std::uint32_t>(std::to_underlying(kind)) << 30U) | (static_cast<std::uint32_t>(count) << 26U) | static_cast<std::uint32_t>(index);
}

[[nodiscard]] constexpr ChildKind KindOf(std::uint32_t child) noexcept
{
    return static_cast<ChildKind>(child >> 30U);
}

[[nodiscard]] constexpr int CountOf(std::uint32_t child) noexcept
{
    return static_cast<int>((child >> 26U) & 15U);
}

[[nodiscard]] constexpr int IndexOf(std::uint32_t child) noexcept
{
    return static_cast<int>(child & MAX_CHILD_INDEX);
}

// the children of a node of the world's hierarchy
inline constexpr std::size_t HIERARCHY_WIDTH = 8;

// a node of the world's hierarchy, whole cache lines: its children's boxes, each coordinate of the eight in a row, which
// the traces test four or eight at once, as floats (16-bit coordinates on a grid were measured slower: the tree stays in
// the processor's second-level cache, and decoding them cost more than the memory they save), and its children
struct alignas(64) HierarchyNode {
    std::array<std::array<float, HIERARCHY_WIDTH>, 3> min{}; // per axis x, y, z: the children's lowest coordinates
    std::array<std::array<float, HIERARCHY_WIDTH>, 3> max{}; // and their highest
    std::array<std::uint32_t, HIERARCHY_WIDTH> children{};   // PackChild
    std::array<std::uint32_t, HIERARCHY_WIDTH> unused{};     // the last cache line's rest, written out: MSVC warns of padding added by alignas (C4324)
};
static_assert(sizeof(HierarchyNode) == 32 * HIERARCHY_WIDTH);

// model 0's brushes and patches in a bounding volume hierarchy, each once (hierarchy.h)
struct Hierarchy {
    std::vector<HierarchyNode> nodes;      // node 0 the root; none when there is no primitive, or a coordinate beyond the limit
    std::vector<Primitive> primitives;     // the leaves' primitives, in the tree's order
    std::vector<contentsFlags_t> contents; // each primitive's, beside it: a trace's mask tested without reading the brush
    float magnitude = 0.0f;                // the largest magnitude of the boxes' coordinates
    int depth = 0;                         // the nodes from the root to the deepest leaf
    bool avx2 = false;                     // walked with AVX2: the processor has it, and the options allow it
};

struct Geometry {
    std::vector<BrushSide> sides;
    std::vector<Brush> brushes;
    std::vector<PlaneGroup> planeGroups; // each brush's sides' planes, four by four
    std::vector<int> leafBrushes;        // the brushes of each leaf, in its order
    std::vector<Patch> patches;
    std::vector<PatchCollide<double>> patchCollides; // each patch's facets, beside patches
    std::vector<int> leafPatches;                    // the patches of each leaf, in its order
    std::vector<Node> nodes;
    std::vector<Leaf> leafs;
    std::vector<Model> models;
    Hierarchy hierarchy; // model 0's: the world, or a sub-BSP's architecture
};

// each brush's sides' planes copied four by four into planeGroups (load.cpp), once its sides are read
void BuildPlaneGroups(Geometry& g);

// the index of the k-th element of a list that starts at first, both widened before they are added
[[nodiscard]] constexpr std::size_t Index(int first, int k) noexcept
{
    assert(first >= 0 && k >= 0);
    return static_cast<std::size_t>(first) + static_cast<std::size_t>(k);
}

} // namespace collision::detail
