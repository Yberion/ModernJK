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
#include <cstddef>
#include <span>

void G2_SweepSurface(const ghoul2::Sweep& sweep, const mdxmSurface_t* surface, float* verts, const std::vector<ghoul2::TriangleTree>* trees, int model,
                     G2TraceContacts& contacts)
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
        auto* bounds = (ghoul2::SurfaceBounds*)after;
        const std::span<ghoul2::TreeBoxes> boxes{(ghoul2::TreeBoxes*)(after + G2_SURFACE_BOUNDS_BYTES), tree.Nodes().size()};
        if (!tree.Nodes().empty() && ghoul2::SweepMayReach(sweep, *bounds, contacts.wantFarthest ? 1.0 : contacts.nearest.contact.fraction)) {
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
