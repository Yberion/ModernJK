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

// A Ghoul2 test's sweep against a skinned surface's triangles: a sphere of the trace's radius (0 for a point) moved
// along the segment, its first contact with each triangle exact, in double from the floats: the triangle's face
// reached by the plane moved out by the radius, else its edges (the segment against the cylinder around each) and
// its corners (against the sphere around each), as Jolt Physics casts a sphere against triangles
// (Jolt/Physics/Collision/CastSphereVsTriangles.cpp) after Ericson's Real-Time Collision Detection (5.1.5, the
// closest point of a triangle; 5.3.7, a segment against a cylinder). The nearest contact over all the triangles is
// kept, whatever their number, and on demand the farthest, where the sweep leaves the mesh.
#pragma once

#include "tree.h"
#include "vertex.h"

#include <shared/rd-common/mdx_format.h>

#include <array>
#include <cstdint>
#include <span>

namespace ghoul2 {

// a sphere of radius radius moved from start to end, in the model's frame
struct Sweep {
    std::array<float, 3> start{};
    std::array<float, 3> end{};
    float radius = 0.0f; // below 0 or not a number: a point's (0)
};

// where the sweep first touches the mesh
struct Contact {
    double fraction = 1.0;         // the sphere's centre at the contact, along the sweep (0: it starts there)
    std::array<float, 3> point{};  // the contact, on the triangle
    std::array<float, 3> normal{}; // unit, from the triangle towards the sphere's centre (a point: the face's side it came from)
    int triangle = 0;              // in the surface's triangles
    bool frontFace = true;         // the sweep came from the triangle's front, where its corners turn clockwise (the engines' winding)
    bool held = false;             // a contact is held (none yet: the other members are not one's)
    float barycentricI = 0.0f;     // the weights of the triangle's first and second corners at the contact
    float barycentricJ = 0.0f;
};

// the sweep against a surface's triangles, each three indices of corners in vertices: when one is touched
// before nearest.fraction, or at it with nearest holding no contact yet (held false), nearest becomes that contact; true then.
// Of two triangles touched at the same fraction the one first in the surface's order is kept
bool SweepTriangles(const Sweep& sweep, std::span<const SkinnedVertex> vertices, std::span<const mdxmTriangle_t> triangles, Contact& nearest) noexcept;

// a surface in a pose as the traces through its tree read it: the tree's nodes and order, its boxes refitted to the
// pose, the vertices skinned to it and the triangles
struct SurfacePose {
    std::span<const TreeNode> nodes;
    std::span<const std::uint32_t> order;
    std::span<const TreeBoxes> boxes;
    std::span<const SkinnedVertex> vertices;
    std::span<const mdxmTriangle_t> triangles;
};

// the same sweep through the surface's tree (tree.h) and its boxes refitted to the vertices: SweepTriangles' result to
// the bit, the triangles tested only where the segment meets their boxes widened by the radius and a margin (nearest
// child first, none entered beyond the nearest contact); every triangle tested for a sweep with a coordinate beyond
// 2^30 or not finite
bool SweepTree(const Sweep& sweep, const SurfacePose& surface, Contact& nearest) noexcept;

// the last contact of the sweep with a surface's triangles, where it leaves the mesh: the triangle first touched the
// latest along the sweep. When one is touched after farthest.fraction, or farthest holds no contact yet (triangle -1),
// farthest becomes that contact; true then. Of two triangles touched at the same fraction the one first in the
// surface's order is kept
bool SweepTrianglesFarthest(const Sweep& sweep, std::span<const SkinnedVertex> vertices, std::span<const mdxmTriangle_t> triangles, Contact& farthest) noexcept;

// the same through the surface's tree: SweepTrianglesFarthest's result to the bit, the triangles tested only where the
// segment meets their boxes widened as SweepTree widens them, over the whole sweep
bool SweepTreeFarthest(const Sweep& sweep, const SurfacePose& surface, Contact& farthest) noexcept;

// whether the sweep may touch something within a surface's box before nearest's fraction (or at it): the box widened as
// SweepTree widens its nodes; false only when no triangle within the box can change nearest, so that the surface's
// tree need not be refitted nor swept (for the farthest contact, a nearest of fraction 1: anything along the sweep).
// True for a sweep with a coordinate beyond 2^30 or not finite
[[nodiscard]] bool SweepMayReach(const Sweep& sweep, const SurfaceBounds& bounds, double before) noexcept;

} // namespace ghoul2
