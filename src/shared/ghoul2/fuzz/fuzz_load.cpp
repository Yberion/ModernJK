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

// fuzz_load.cpp -- libFuzzer target on the check of Ghoul2's files (file.h), whose files come from any pk3: each input
// checked as an animation, as a mesh and as an MD3 (CheckAnimationFile, CheckMeshFile, CheckMd3File), and a file
// accepted read as the engines read it, through the records the format lays out (the renderers' casts of the file's
// bytes): an animation's bones up their parents and down their children, each frame's bone decompressed (AnimationBone,
// from the spans the renderers give it); a mesh's surfaces' hierarchy down from its roots, each level of detail found
// through the chain of their ends and each surface through its level's table (G2_FindSurface) and one after the other
// (the loaders), its tree built on its rest pose and refitted to it once skinned (G2_BuildTriangleTrees, the traces),
// each bone reference within the file's bones; an MD3's frames, tags and surfaces as its loader and the drawing read
// them. The casts of the bytes and the pointers' arithmetic are the renderers' own reads, on purpose (the exceptions to
// Type.1 and Bounds.1 of the C++ Core Guidelines this target makes). A starting corpus: the game's .glm, .md3 and .gla
// files under 100 KB. A wrong walk stops the fuzzer and names it. Example:
//   ghoul2_fuzz_load -max_len=102400 <work folder> <files' folder>

#include "reader.h"

#include <shared/ghoul2/file.h>
#include <shared/ghoul2/skeleton.h>
#include <shared/ghoul2/skin.h>
#include <shared/ghoul2/tree.h>
#include <shared/ghoul2/vertex.h>
#include <shared/rd-common/mdx_format.h>
#include <shared/qcommon/q_bone.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <span>
#include <string_view>
#include <vector>
#include <algorithm>

namespace {

using ghoul2::fuzz::Fail;

// a record of the file at a byte, as the renderers read it
template <typename T> const T* At(const std::uint8_t* file, std::int64_t at)
{
    return reinterpret_cast<const T*>(file + at);
}

// a bone or a surface of a hierarchy, and its depth below its root (1 at the root)
struct Node {
    int index = 0;
    int depth = 0;
};

// the bones' children from each root, as the ragdoll walks a bone's dependents
int CountBones(const std::uint8_t* file, const mdxaHeader_t* header, Node bone)
{
    if (bone.depth > header->numBones) {
        Fail("the bones' children go deeper than the bones");
    }
    const auto* offsets = At<mdxaSkelOffsets_t>(file, sizeof(mdxaHeader_t));
    const auto* skel = At<mdxaSkel_t>(file, static_cast<std::int64_t>(sizeof(mdxaHeader_t)) + offsets->offsets[bone.index]);
    int count = 1;
    for (int c = 0; c < skel->numChildren; c++) {
        count += CountBones(file, header, {.index = skel->children[c], .depth = bone.depth + 1});
    }
    return count;
}

void ReadAnimation(const std::uint8_t* file)
{
    const auto* header = At<mdxaHeader_t>(file, 0);
    const auto* offsets = At<mdxaSkelOffsets_t>(file, sizeof(mdxaHeader_t));
    int reached = 0;
    for (int bone = 0; bone < header->numBones; bone++) {
        // up the parents, as the skeleton's evaluation asks each bone's parent first
        int steps = 0;
        for (int up = bone; up != -1; up = At<mdxaSkel_t>(file, static_cast<std::int64_t>(sizeof(mdxaHeader_t)) + offsets->offsets[up])->parent) {
            if (++steps > header->numBones) {
                Fail("a bone's parents loop");
            }
        }
        if (At<mdxaSkel_t>(file, static_cast<std::int64_t>(sizeof(mdxaHeader_t)) + offsets->offsets[bone])->parent == -1) {
            reached += CountBones(file, header, {.index = bone, .depth = 1});
        }
    }
    if (reached != header->numBones) {
        Fail("the bones' children from the roots are not every bone once");
    }
    // every frame's bones, from the spans the renderers give the library (G2_Animation)
    const ghoul2::Animation animation{
        .indices = std::span(file + header->ofsFrames, static_cast<std::size_t>(header->numFrames) * static_cast<std::size_t>(header->numBones) * 3),
        .pool = std::span(file + header->ofsCompBonePool, static_cast<std::size_t>(header->ofsEnd - header->ofsCompBonePool)),
        .numBones = header->numBones,
        .numFrames = header->numFrames};
    float sum = 0.0f;
    for (int frame = 0; frame < header->numFrames; frame++) {
        for (int bone = 0; bone < header->numBones; bone++) {
            sum += ghoul2::AnimationBone(animation, frame, bone).matrix[0][3];
        }
    }
    static_cast<void>(sum);
}

// the surfaces' children from a surface, as the renderers walk the hierarchy
int CountSurfaces(const std::uint8_t* file, const mdxmHeader_t* header, Node surface)
{
    if (surface.depth > ghoul2::MAX_SURFACE_DEPTH) {
        Fail("the surfaces' children go deeper than allowed");
    }
    const auto* offsets = At<mdxmHierarchyOffsets_t>(file, sizeof(mdxmHeader_t));
    const auto* info = At<mdxmSurfHierarchy_t>(file, static_cast<std::int64_t>(sizeof(mdxmHeader_t)) + offsets->offsets[surface.index]);
    static_cast<void>(std::string_view(std::begin(info->name), std::ranges::find(info->name, '\0')).ends_with("_off"));
    int count = 1;
    for (int c = 0; c < info->numChildren; c++) {
        count += CountSurfaces(file, header, {.index = info->childIndexes[c], .depth = surface.depth + 1});
    }
    return count;
}

void ReadSurface(const mdxmHeader_t* header, const mdxmSurface_t* surface)
{
    const auto* bytes = reinterpret_cast<const std::uint8_t*>(surface);
    const std::span vertices(reinterpret_cast<const mdxmVertex_t*>(bytes + surface->ofsVerts), static_cast<std::size_t>(surface->numVerts));
    const std::span texCoords(reinterpret_cast<const mdxmVertexTexCoord_t*>(vertices.data() + vertices.size()), vertices.size());
    const std::span references(reinterpret_cast<const int*>(bytes + surface->ofsBoneReferences), static_cast<std::size_t>(surface->numBoneReferences));
    const std::span triangles(reinterpret_cast<const mdxmTriangle_t*>(bytes + surface->ofsTriangles), static_cast<std::size_t>(surface->numTriangles));
    if (reinterpret_cast<const std::uint8_t*>(header) - bytes != surface->ofsHeader) {
        Fail("a surface's header offset does not lead back to the header");
    }

    std::vector<std::array<float, 3>> rest;
    for (const mdxmVertex_t& v : vertices) {
        rest.push_back({v.vertCoords[0], v.vertCoords[1], v.vertCoords[2]});
    }
    const ghoul2::TriangleTree tree = ghoul2::BuildTriangleTree(rest, triangles);

    // skinned by bones each the identity, each bone asked within the file's bones
    const mdxaBone_t identity{{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}}};
    std::vector<ghoul2::SkinnedVertex> skinned(vertices.size());
    const auto bone = [&](int b) -> const mdxaBone_t& {
        if (b < 0 || b >= header->numBones) {
            Fail("a bone reference out of the file's bones");
        }
        return identity;
    };
    ghoul2::SkinSurface({.vertices = vertices, .texCoords = texCoords, .boneReferences = references}, {1.0f, 1.0f, 1.0f}, bone, skinned);
    std::vector<ghoul2::TreeBoxes> boxes(tree.Nodes().size());
    ghoul2::RefitTriangleTree(tree, skinned, triangles, boxes);
    if (!vertices.empty()) {
        static_cast<void>(ghoul2::BoundVertices(skinned));
    }
}

void ReadMesh(const std::uint8_t* file)
{
    const auto* header = At<mdxmHeader_t>(file, 0);
    const auto* offsets = At<mdxmHierarchyOffsets_t>(file, sizeof(mdxmHeader_t));
    int reached = 0;
    for (int s = 0; s < header->numSurfaces; s++) {
        if (At<mdxmSurfHierarchy_t>(file, static_cast<std::int64_t>(sizeof(mdxmHeader_t)) + offsets->offsets[s])->parentIndex == -1) {
            reached += CountSurfaces(file, header, {.index = s, .depth = 1});
        }
    }
    if (reached != header->numSurfaces) {
        Fail("the surfaces' children from the roots are not every surface once");
    }

    // the levels of detail through the chain of their ends; each surface through its level's table and one after the
    // other
    std::int64_t lod = header->ofsLODs;
    for (int l = 0; l < header->numLODs; l++) {
        const auto* indexes = At<mdxmLODSurfOffset_t>(file, lod + static_cast<std::int64_t>(sizeof(mdxmLOD_t)));
        std::int64_t next = lod + static_cast<std::int64_t>(sizeof(mdxmLOD_t)) + (std::int64_t{header->numSurfaces} * 4);
        for (int s = 0; s < header->numSurfaces; s++) {
            const std::int64_t found = lod + static_cast<std::int64_t>(sizeof(mdxmLOD_t)) + indexes->offsets[s];
            if (found != next) {
                Fail("a surface found through its table is not the one after the one before it");
            }
            const auto* surface = At<mdxmSurface_t>(file, found);
            if (surface->thisSurfaceIndex != s) {
                Fail("a surface numbered another");
            }
            ReadSurface(header, surface);
            next += surface->ofsEnd;
        }
        if (lod + At<mdxmLOD_t>(file, lod)->ofsEnd != next) {
            Fail("a level of detail's end is not after its surfaces");
        }
        lod = next;
    }
    if (lod != header->ofsEnd) {
        Fail("the levels of detail do not end the file");
    }
}

// an MD3's records as the renderers read them (Quake III's md3Header_t, md3Surface_t, md3Tag_t)
struct Md3Header {
    std::int32_t ident;
    std::int32_t version;
    std::array<char, 64> name;
    std::int32_t flags;
    std::int32_t numFrames;
    std::int32_t numTags;
    std::int32_t numSurfaces;
    std::int32_t numSkins;
    std::int32_t ofsFrames;
    std::int32_t ofsTags;
    std::int32_t ofsSurfaces;
    std::int32_t ofsEnd;
};
struct Md3Surface {
    std::int32_t ident;
    std::array<char, 64> name;
    std::int32_t flags;
    std::int32_t numFrames;
    std::int32_t numShaders;
    std::int32_t numVerts;
    std::int32_t numTriangles;
    std::int32_t ofsTriangles;
    std::int32_t ofsShaders;
    std::int32_t ofsSt;
    std::int32_t ofsXyzNormals;
    std::int32_t ofsEnd;
};
constexpr std::int64_t MD3_FRAME_BYTES = 56;
constexpr std::int64_t MD3_TAG_BYTES = 112;
constexpr std::int64_t MD3_SHADER_BYTES = 68;

// an MD3 read as the renderers read it: each frame's bounds (R_ModelBounds), each tag's name looked up (R_GetTag), the
// surfaces one after the other (R_LoadMD3), each surface's name and shaders' names, its triangles' corners within its
// vertices, each frame's vertices and the texture coordinates (RB_SurfaceMesh)
void ReadMd3(const std::uint8_t* file)
{
    const auto* header = At<Md3Header>(file, 0);
    float sum = 0.0f;
    for (int frame = 0; frame < header->numFrames; frame++) {
        sum += *At<float>(file, header->ofsFrames + (frame * MD3_FRAME_BYTES));
    }
    std::size_t names = 0;
    for (std::int64_t tag = 0; tag < std::int64_t{header->numFrames} * header->numTags; tag++) {
        names += std::strlen(At<char>(file, header->ofsTags + (tag * MD3_TAG_BYTES)));
    }
    std::int64_t at = header->ofsSurfaces;
    for (int s = 0; s < header->numSurfaces; s++) {
        const auto* surface = At<Md3Surface>(file, at);
        names += std::strlen(surface->name.data());
        for (int shader = 0; shader < surface->numShaders; shader++) {
            names += std::strlen(At<char>(file, at + surface->ofsShaders + (shader * MD3_SHADER_BYTES)));
        }
        for (int corner = 0; corner < surface->numTriangles * 3; corner++) {
            const std::int32_t vertex = *At<std::int32_t>(file, at + surface->ofsTriangles + (std::int64_t{corner} * 4));
            if (vertex < 0 || vertex >= surface->numVerts) {
                Fail("an MD3's triangle names a vertex out of its surface's");
            }
        }
        for (int v = 0; v < surface->numVerts; v++) {
            sum += *At<float>(file, at + surface->ofsSt + (std::int64_t{v} * 8));
            for (int frame = 0; frame < header->numFrames; frame++) {
                sum += static_cast<float>(*At<std::int16_t>(file, at + surface->ofsXyzNormals + (((std::int64_t{frame} * surface->numVerts) + v) * 8)));
            }
        }
        at += surface->ofsEnd;
    }
    static_cast<void>(sum);
    static_cast<void>(names);
}

} // namespace

// one input: a model's file, copied into memory of its size aligned as the engines' file buffers (operator new's
// alignment), so that a read past its end meets AddressSanitizer
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size)
{
    const std::vector<std::uint8_t> copy(data, data + size);
    const std::uint8_t* file = copy.data();
    const std::span<const std::byte> bytes = std::as_bytes(std::span(copy));
    if (ghoul2::CheckAnimationFile(bytes)) {
        ReadAnimation(file);
    }
    if (ghoul2::CheckMeshFile(bytes)) {
        ReadMesh(file);
    }
    if (ghoul2::CheckMd3File(bytes)) {
        ReadMd3(file);
    }
    return 0;
}
