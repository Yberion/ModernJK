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

// A skinned surface swept by Ghoul2's test of the traces, and the records written from the contacts found: the three
// games' renderers compile it.

#include <ghoul2/G2_trace.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <new>
#include <span>

// each renderer's (tr_ghoul2.cpp): a bone's matrix in the skeleton, evaluated when first asked
const mdxaBone_t& EvalBoneCache(int index, CBoneCache* boneCache);

namespace {

ghoul2::SurfaceData G2_SurfaceData(const mdxmSurface_t* surface)
{
    const auto numVerts = static_cast<std::size_t>(surface->numVerts);
    const auto* v = (const mdxmVertex_t*)((const byte*)surface + surface->ofsVerts);
    return {.vertices = {v, numVerts},
            .texCoords = {(const mdxmVertexTexCoord_t*)&v[numVerts], numVerts},
            .boneReferences = {(const int*)((const byte*)surface + surface->ofsBoneReferences), static_cast<std::size_t>(surface->numBoneReferences)}};
}

// the vertices deformed by the lerped bones (the library's skinning, the three games')
void G2_SkinTraceSurface(const mdxmSurface_t* surface, const std::array<float, 3>& scale, CBoneCache* boneCache, float* verts)
{
    ghoul2::SkinSurface(G2_SurfaceData(surface), scale, [boneCache](int bone) -> const mdxaBone_t& { return EvalBoneCache(bone, boneCache); },
                        {(ghoul2::SkinnedVertex*)verts, static_cast<std::size_t>(surface->numVerts)});
}

} // namespace

void G2_PrepareTraceSurface(const mdxmSurface_t* surface, const vec3_t scale, CBoneCache* boneCache, char* space, const ghoul2::TriangleTree* tree, bool lazy)
{
    const std::array<float, 3> s{scale[0], scale[1], scale[2]};
    const auto numVerts = static_cast<std::size_t>(surface->numVerts);
    auto* verts = (float*)space;
    if (!tree || tree->Nodes().empty()) {
        G2_SkinTraceSurface(surface, s, boneCache, verts);
        return;
    }
    auto* state = new (space + G2_SkinnedVerticesBytes(surface->numVerts)) G2TraceSurface{.scale = s};
    if (lazy) {
        const auto* header = (const mdxmHeader_t*)((const byte*)surface + surface->ofsHeader);
        const std::vector<ghoul2::SurfaceBoneBoxes>* boxes = G2_SurfaceBoneBoxes(header);
        const ghoul2::SurfaceBoneBoxes* bones = boxes ? &(*boxes)[static_cast<std::size_t>(surface->thisSurfaceIndex)] : nullptr;
        if (bones && bones->convex && !bones->boxes.empty()) {
            state->bounds = ghoul2::BoundSurfaceByBones(*bones, G2_SurfaceData(surface).boneReferences, s,
                                                        [boneCache](int bone) -> const mdxaBone_t& { return EvalBoneCache(bone, boneCache); });
            state->skinned = false;
            return;
        }
    }
    G2_SkinTraceSurface(surface, s, boneCache, verts);
    state->bounds = ghoul2::BoundVertices({(ghoul2::SkinnedVertex*)verts, numVerts});
}

void G2_SweepSurface(const ghoul2::Sweep& sweep, const mdxmSurface_t* surface, float* verts, const std::vector<ghoul2::TriangleTree>* trees, int model,
                     G2TraceContacts& contacts, CBoneCache* boneCache)
{
    const auto* tris = (const mdxmTriangle_t*)((const byte*)surface + surface->ofsTriangles);
    const std::span<const ghoul2::SkinnedVertex> vertices{(const ghoul2::SkinnedVertex*)verts, static_cast<std::size_t>(surface->numVerts)};
    const std::span<const mdxmTriangle_t> triangles{tris, static_cast<std::size_t>(surface->numTriangles)};
    bool nearer = false;
    bool farther = false;
    if (trees) {
        // through the surface's tree, its boxes after the vertices refitted to the pose at the first sweep that may reach
        // the surface's box: before the nearest contact, or anywhere along the sweep for the farthest
        const ghoul2::TriangleTree& tree = (*trees)[static_cast<std::size_t>(surface->thisSurfaceIndex)];
        char* after = (char*)verts + G2_SkinnedVerticesBytes(surface->numVerts);
        auto* state = (G2TraceSurface*)after;
        ghoul2::SurfaceBounds* const bounds = &state->bounds;
        const std::span<ghoul2::TreeBoxes> boxes{(ghoul2::TreeBoxes*)(after + G2_SURFACE_BOUNDS_BYTES), tree.Nodes().size()};
        const double before = contacts.wantFarthest ? 1.0 : contacts.nearest.contact.fraction;
        bool reach = !tree.Nodes().empty() && ghoul2::SweepMayReach(sweep, *bounds, before);
        if (reach && !state->skinned) { // its bones' bound reached: skinned now, its box then its vertices'
            G2_SkinTraceSurface(surface, state->scale, boneCache, verts);
            *bounds = ghoul2::BoundVertices(vertices);
            state->skinned = true;
            reach = ghoul2::SweepMayReach(sweep, *bounds, before);
        }
        if (reach) {
            if (!bounds->refitted) {
                ghoul2::RefitTriangleTree(tree, vertices, triangles, boxes);
                bounds->refitted = true;
            }
            const ghoul2::SurfacePose pose{.nodes = tree.Nodes(), .order = tree.Order(), .boxes = boxes, .vertices = vertices, .triangles = triangles};
            nearer = ghoul2::SweepTree(sweep, pose, contacts.nearest.contact);
            farther = contacts.wantFarthest && ghoul2::SweepTreeFarthest(sweep, pose, contacts.farthest.contact);
        }
    }
    else {
        nearer = ghoul2::SweepTriangles(sweep, vertices, triangles, contacts.nearest.contact);
        farther = contacts.wantFarthest && ghoul2::SweepTrianglesFarthest(sweep, vertices, triangles, contacts.farthest.contact);
    }
    if (nearer) {
        contacts.nearest.surface = surface->thisSurfaceIndex;
        contacts.nearest.model = model;
    }
    if (farther) {
        contacts.farthest.surface = surface->thisSurfaceIndex;
        contacts.farthest.model = model;
    }
}

void G2_WriteTraceRecords(CollisionRecord_t* collRecMap, const G2TraceContacts& contacts, int entNum, const vec3_t rayStart)
{
    if (contacts.nearest.surface < 0) {
        return;
    }
    int used = 0;
    while (used < MAX_G2_COLLISIONS && collRecMap[used].mEntityNum != -1) {
        used++;
    }
    const auto write = [&](const G2SurfaceContact& hit) {
        if (used == MAX_G2_COLLISIONS) {
            return;
        }
        CollisionRecord_t& newCol = collRecMap[used++];
        const ghoul2::Contact& c = hit.contact;
        newCol.mPolyIndex = c.triangle;
        newCol.mEntityNum = entNum;
        newCol.mSurfaceIndex = hit.surface;
        newCol.mModelIndex = hit.model;
        newCol.mFlags = c.frontFace ? G2_FRONTFACE : G2_BACKFACE;
        const vec3_t hitPoint = {c.point[0], c.point[1], c.point[2]};
        vec3_t distVect;
        VectorSubtract(hitPoint, rayStart, distVect);
        newCol.mDistance = VectorLength(distVect);
        TransformAndTranslatePoint(hitPoint, newCol.mCollisionPosition, &worldMatrix);
        const vec3_t normal = {c.normal[0], c.normal[1], c.normal[2]};
        TransformPoint(normal, newCol.mCollisionNormal, &worldMatrix);
        VectorNormalize(newCol.mCollisionNormal);
        newCol.mMaterial = newCol.mLocation = 0;
        newCol.mBarycentricI = c.barycentricI;
        newCol.mBarycentricJ = c.barycentricJ;
        // a contact before the end is never written as the end
        newCol.mFraction = static_cast<float>(c.fraction);
        if (newCol.mFraction == 1.0f && c.fraction < 1.0) {
            newCol.mFraction = Q_nextafterf(1.0f, 0.0f);
        }
    };
    write(contacts.nearest);
    const G2SurfaceContact& far = contacts.farthest;
    if (contacts.wantFarthest && far.surface >= 0 &&
        (far.model != contacts.nearest.model || far.surface != contacts.nearest.surface || far.contact.triangle != contacts.nearest.contact.triangle)) {
        write(far);
    }
    std::stable_sort(collRecMap, collRecMap + used, [](const CollisionRecord_t& a, const CollisionRecord_t& b) { return a.mDistance < b.mDistance; });
}
