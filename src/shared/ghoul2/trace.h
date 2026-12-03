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
// kept, whatever their number.
#pragma once

#include <array>
#include <span>

namespace ghoul2 {

// a sphere of radius radius moved from start to end, in the model's frame
struct Sweep {
    std::array<float, 3> start{};
    std::array<float, 3> end{};
    float radius = 0.0f;
};

// where the sweep first touches the mesh
struct Contact {
    double fraction = 1.0;         // the sphere's centre at the contact, along the sweep (0: it starts there)
    std::array<float, 3> point{};  // the contact, on the triangle
    std::array<float, 3> normal{}; // unit, from the triangle towards the sphere's centre (a point: the face's side it came from)
    int triangle = -1;             // in the surface's triangles
    bool frontFace = true;         // the sweep came from the triangle's front, where its corners turn clockwise (the engines' winding)
    float barycentricI = 0.0f;     // the weights of the triangle's first and second corners at the contact
    float barycentricJ = 0.0f;
};

// the sweep against a surface's triangles, each three indices of corners in vertices, FLOATS_PER_VERTEX floats each
// (vertex.h; the file's mdxmTriangle_t, three ints, as they lie): when one is touched
// before nearest.fraction, or at it with nearest holding no contact yet, nearest becomes that contact; true then.
// Of two triangles touched at the same fraction the one first in the surface's order is kept
bool SweepTriangles(const Sweep& sweep, std::span<const float> vertices, std::span<const int> triangles, Contact& nearest) noexcept;

} // namespace ghoul2
