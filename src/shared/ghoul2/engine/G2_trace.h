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

// G2_trace.h -- Ghoul2's test of the traces, the engine's side the three games' renderers share: the level of detail
// tested, the surfaces' trees of the models read, the models skinned for a test and kept per entity for their pose, a
// surface swept and the records written from its contacts. What differs between the trees is a function of the same
// name in each renderer (G2_SkinModelForTrace, G2_FindSurface, TransformAndTranslatePoint, TransformPoint, worldMatrix)
#pragma once

#include <shared/ghoul2/skin.h>
#include <shared/ghoul2/trace.h>
#include <shared/ghoul2/tree.h>
#include <shared/ghoul2/vertex.h>
#include <shared/qcommon/q_collision_record.h>
#include <shared/qcommon/q_math.h>
#include <shared/rd-common/mdx_format.h>

#include <array>
#include <cstddef>
#include <vector>

class CBoneCache;

class CBoneCache;
class CGhoul2Info_v;
class IHeapAllocator;

// the level of detail Ghoul2's tests of the traces skin and test: the mesh drawn at a fight's distance
inline constexpr int G2_TRACE_LOD = 0;

// the triangles' trees of a model's surfaces at G2_TRACE_LOD, by the file's data (G2_triangle_trees.cpp): built when
// the file is read, found for a test, forgotten when the models' cache frees the file
void G2_BuildTriangleTrees(const mdxmHeader_t* mdxm);
const std::vector<ghoul2::TriangleTree>* G2_TriangleTrees(const mdxmHeader_t* mdxm);
void G2_ForgetTriangleTrees(const void* data);

// the vertices of each surface of the traces' level of detail boxed by the bones they weigh on, in the rest pose
// (ghoul2::BoxVerticesByBone), built with the trees, by the file's data
const std::vector<ghoul2::SurfaceBoneBoxes>* G2_SurfaceBoneBoxes(const mdxmHeader_t* mdxm);

// a surface skinned for the traces: its vertices (ghoul2::SkinnedVertex), then, for a surface with a tree, from
// this many bytes on, its state (G2TraceSurface, G2_SURFACE_BOUNDS_BYTES) and the tree's boxes (ghoul2::TreeBoxes, one
// per node), refitted at the first test that reaches the surface's box
inline std::size_t G2_SkinnedVerticesBytes(int numVerts)
{
    return ((static_cast<std::size_t>(numVerts) * sizeof(ghoul2::SkinnedVertex)) + 15) & ~std::size_t{15};
}
// a traced surface's box in the pose, and whether its vertices are skinned yet: one whose bones' boxes bound it is
// skinned at the first sweep that may reach that bound (the scale it is skinned at kept for then), its box then the
// vertices' own; most sweeps of a body reach a few of its surfaces
struct G2TraceSurface {
    ghoul2::SurfaceBounds bounds;
    bool skinned = true;
    std::array<float, 3> scale{};
};
inline constexpr std::size_t G2_SURFACE_BOUNDS_BYTES = (sizeof(G2TraceSurface) + 15) & ~std::size_t{15};

// a surface prepared for the traces in space, as G2_SkinnedVerticesBytes lays it out: skinned at once, or, for a
// surface with a tree when lazy and its bones' boxes are convex, bounded by them and skinned by G2_SweepSurface at its
// first sweep that may reach that bound; boneCache the model's skeleton in the pose
void G2_PrepareTraceSurface(const mdxmSurface_t* surface, const vec3_t scale, CBoneCache* boneCache, char* space, const ghoul2::TriangleTree* tree, bool lazy);

// the models skinned for a Ghoul2 test, kept per entity for the pose they were skinned in (G2_skin_cache.cpp); each
// renderer's G2_SkinModelForTrace skins them at G2_TRACE_LOD into a heap
void G2_TransformModelForTrace(CGhoul2Info_v& ghoul2, const int frameNum, vec3_t scale);
void G2_SkinModelForTrace(CGhoul2Info_v& ghoul2, const int frameNum, vec3_t scale, IHeapAllocator* G2VertSpace);
void G2_ForgetSkinnedModels(int handle);

// a contact a Ghoul2 test found on a model's surface
struct G2SurfaceContact {
    ghoul2::Contact contact;
    int surface = -1;
    int model = -1;
};

// the contacts a Ghoul2 test keeps over an entity's models: the nearest, and when asked (G2_COLLIDE in the single
// player) the farthest, where the sweep leaves the mesh
struct G2TraceContacts {
    G2SurfaceContact nearest;
    G2SurfaceContact farthest;
    bool wantFarthest = false;
};

// a surface of model model prepared for the traces (G2_PrepareTraceSurface) swept: its vertices verts as
// G2_SkinnedVerticesBytes lays them out, skinned at the first sweep that may reach its bound when they are not yet (from
// boneCache, the model's skeleton in the pose), through its tree where trees (the model's at G2_TRACE_LOD, null at
// another level) gives one, its boxes refitted to the pose at the first sweep that may reach the surface's box; the
// contacts kept
void G2_SweepSurface(const ghoul2::Sweep& sweep, const mdxmSurface_t* surface, float* verts, const std::vector<ghoul2::TriangleTree>* trees, int model,
                     G2TraceContacts& contacts, CBoneCache* boneCache);

// the records of entity entNum's contacts, written into the first empty ones of collRecMap (MAX_G2_COLLISIONS): the
// nearest, then the farthest when it was asked and is another triangle; each with its side, its place and normal in the
// world (worldMatrix; the normal from the model towards where the trace came from, as every trace's), its distance from
// rayStart (in the model's frame) and its fraction along the ray; the records then ordered by their distances, the empty
// ones after them. A record that finds no empty one is left out
void G2_WriteTraceRecords(CollisionRecord_t* collRecMap, const G2TraceContacts& contacts, int entNum, const vec3_t rayStart);
