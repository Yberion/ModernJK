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
// the BSP tree's nodes and leaves, and the models (the world and the brush models: doors, movers). A map's clip map
// (collision.h) holds one, the temporary box another; the traces and the contents read them (trace.cpp, world.cpp).
// Every reference is an index into the arrays of the same Geometry.

#include "vector.h"

#include <shared/qcommon/q_collision.h>
#include <shared/qcommon/q_plane.h>
#include <shared/qcommon/q_surfaceflags.h>

#include <array>
#include <cstddef>
#include <vector>

namespace collision::detail {

// a copy of the side's plane, so that a brush's test reads its sides one after the other, without a load from the
// planes' array for each
struct BrushSide {
    cplane_t plane{};                                        // its normal pointing out of the brush
    surfaceFlags_t surfaceFlags = surfaceFlags_t::SURF_NONE; // its shader's
};

// a convex volume: the intersection of the half-spaces behind its sides' planes; the map compiler writes the six axial
// sides first, -x, +x, -y, +y, -z, +z, from which its bounds come
struct Brush {
    contentsFlags_t contents = contentsFlags_t::CONTENTS_NONE; // its shader's
    Bounds bounds;
    int firstSide = 0;
    int numSides = 0;
    int checkcount = 0; // the trace that tested it last: a brush listed in several leaves is tested once per trace
};

// a facet's planes: up to 4 borders, 6 axial bevels and 16 edge bevels
inline constexpr int MAX_FACET_BORDERS = 4 + 6 + 16;

struct PatchPlane {
    Plane4 plane{};
    int signbits = 0; // the signs of the normal's components: the box's corner that reaches the plane first
};

// a triangle or a flat quad of a patch's grid: its surface plane and the planes around it
struct Facet {
    int surfacePlane = 0;
    int numBorders = 0;
    std::array<int, MAX_FACET_BORDERS> borderPlanes{};
    std::array<bool, MAX_FACET_BORDERS> borderInward{}; // the plane's normal points into the facet: tested flipped
};

struct PatchCollide {
    Bounds bounds; // the grid's points, widened by 1 unit
    std::vector<PatchPlane> planes;
    std::vector<Facet> facets;
};

struct Patch {
    surfaceFlags_t surfaceFlags = surfaceFlags_t::SURF_NONE;
    contentsFlags_t contents = contentsFlags_t::CONTENTS_NONE;
    PatchCollide collide;
    int checkcount = 0; // as a brush's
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

// the world, traced through the BSP tree from node 0, or a brush model, its brushes and patches listed in its own leaf
struct Model {
    Bounds bounds; // spread by a unit on each side
    Leaf leaf;
    bool usesTree = false;
};

struct Geometry {
    std::vector<BrushSide> sides;
    std::vector<Brush> brushes;
    std::vector<int> leafBrushes; // the brushes of each leaf, in its order
    std::vector<Patch> patches;
    std::vector<int> leafPatches; // the patches of each leaf, in its order
    std::vector<Node> nodes;
    std::vector<Leaf> leafs;
    std::vector<Model> models;
    int checkcount = 0; // incremented by each trace
};

// the index of the k-th element of a list that starts at first, both widened before they are added
[[nodiscard]] constexpr std::size_t Index(int first, int k) noexcept
{
    return static_cast<std::size_t>(first) + static_cast<std::size_t>(k);
}

} // namespace collision::detail
