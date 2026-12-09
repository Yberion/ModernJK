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

// The triangles' trees of the models read (ghoul2::TriangleTree), one per surface of the level of detail the traces
// test, built on the rest pose when a model's file is read and kept as long as the models' cache keeps the file. The
// three games' renderers compile it.

#include <ghoul2/G2_trace.h>

#include <shared/ghoul2/skin.h>
#include <shared/ghoul2/tree.h>
#include <shared/rd-common/mdx_format.h>

#include <array>
#include <cstddef>
#include <unordered_map>
#include <vector>

namespace {

// by the file's data in the models' cache (model_t::mdxm)
std::unordered_map<const void*, std::vector<ghoul2::TriangleTree>> s_trees;
std::unordered_map<const void*, std::vector<ghoul2::SurfaceBoneBoxes>> s_boneBoxes;

} // namespace

void G2_BuildTriangleTrees(const mdxmHeader_t* mdxm)
{
    if (s_trees.contains(mdxm)) {
        return;
    }
    // the level of detail's surfaces, as G2_FindSurface walks to them
    const byte* current = reinterpret_cast<const byte*>(mdxm) + mdxm->ofsLODs;
    for (int l = 0; l < G2_TRACE_LOD; l++) {
        current += reinterpret_cast<const mdxmLOD_t*>(current)->ofsEnd;
    }
    current += sizeof(mdxmLOD_t);
    const auto* indexes = reinterpret_cast<const mdxmLODSurfOffset_t*>(current);

    std::vector<ghoul2::TriangleTree>& trees = s_trees[mdxm];
    trees.resize(static_cast<std::size_t>(mdxm->numSurfaces));
    std::vector<ghoul2::SurfaceBoneBoxes>& boneBoxes = s_boneBoxes[mdxm];
    boneBoxes.resize(static_cast<std::size_t>(mdxm->numSurfaces));
    std::vector<std::array<float, 3>> rest;
    for (int s = 0; s < mdxm->numSurfaces; s++) {
        const auto* surface = reinterpret_cast<const mdxmSurface_t*>(current + indexes->offsets[s]);
        const auto* vertices = reinterpret_cast<const mdxmVertex_t*>(reinterpret_cast<const byte*>(surface) + surface->ofsVerts);
        rest.clear();
        for (int v = 0; v < surface->numVerts; v++) {
            rest.push_back({vertices[v].vertCoords[0], vertices[v].vertCoords[1], vertices[v].vertCoords[2]});
        }
        const auto* triangles = reinterpret_cast<const mdxmTriangle_t*>(reinterpret_cast<const byte*>(surface) + surface->ofsTriangles);
        trees[static_cast<std::size_t>(surface->thisSurfaceIndex)] =
            ghoul2::BuildTriangleTree(rest, {triangles, static_cast<std::size_t>(surface->numTriangles)});
        const auto numVerts = static_cast<std::size_t>(surface->numVerts);
        boneBoxes[static_cast<std::size_t>(surface->thisSurfaceIndex)] =
            ghoul2::BoxVerticesByBone({.vertices = {vertices, numVerts},
                                       .texCoords = {reinterpret_cast<const mdxmVertexTexCoord_t*>(&vertices[numVerts]), numVerts},
                                       .boneReferences = {reinterpret_cast<const int*>(reinterpret_cast<const byte*>(surface) + surface->ofsBoneReferences),
                                                          static_cast<std::size_t>(surface->numBoneReferences)}});
    }
}

const std::vector<ghoul2::SurfaceBoneBoxes>* G2_SurfaceBoneBoxes(const mdxmHeader_t* mdxm)
{
    const auto found = s_boneBoxes.find(mdxm);
    return found != s_boneBoxes.end() ? &found->second : nullptr;
}

const std::vector<ghoul2::TriangleTree>* G2_TriangleTrees(const mdxmHeader_t* mdxm)
{
    const auto found = s_trees.find(mdxm);
    return found != s_trees.end() ? &found->second : nullptr;
}

void G2_ForgetTriangleTrees(const void* data)
{
    s_trees.erase(data);
    s_boneBoxes.erase(data);
}
