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

// fuzz_mesh.cpp -- libFuzzer target on Ghoul2's test of the traces: each input a surface as its file gives it (vertices
// with any weights and bone references, their texture coordinates, triangles over them), its bones' matrices and the
// model's scale, then sweeps. The surface skinned (SkinSurface), its tree built on the rest pose (BuildTriangleTree, its
// shape checked) and refitted to the skinned pose, and each sweep through the tree compared to the bit with the sweep
// over all the triangles (SweepTree's contract), the farthest contact too (SweepTreeFarthest's), with and without a
// contact found before; a surface whose box no sweep
// may reach (SweepMayReach) checked against the sweep over all its triangles. Every coordinate within the model's size
// or any float the input gives. A difference stops the fuzzer. Example:
//   ghoul2_fuzz_mesh <work folder>

#include "reader.h"

#include <shared/ghoul2/skin.h>
#include <shared/ghoul2/trace.h>
#include <shared/ghoul2/tree.h>
#include <shared/ghoul2/vertex.h>
#include <shared/qcommon/q_bone.h>
#include <shared/qcommon/q_fileformats.h>
#include <shared/qcommon/q_platform.h>
#include <shared/rd-common/mdx_format.h>

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <span>
#include <vector>

namespace {

using ghoul2::fuzz::Fail;
using ghoul2::fuzz::Reader;

bool SameContact(const ghoul2::Contact& a, const ghoul2::Contact& b)
{
    const auto same = [](float x, float y) { return std::bit_cast<std::uint32_t>(x) == std::bit_cast<std::uint32_t>(y); };
    bool equal = std::bit_cast<std::uint64_t>(a.fraction) == std::bit_cast<std::uint64_t>(b.fraction) && a.triangle == b.triangle &&
                 a.frontFace == b.frontFace && a.held == b.held && same(a.barycentricI, b.barycentricI) && same(a.barycentricJ, b.barycentricJ);
    for (std::size_t i = 0; i < 3; i++) {
        equal = equal && same(a.point[i], b.point[i]) && same(a.normal[i], b.normal[i]);
    }
    return equal;
}

// the tree's shape: each node's children after it, each leaf within the triangles' order, every triangle in one leaf
void CheckTree(const ghoul2::TriangleTree& tree, std::size_t triangles)
{
    if (tree.Order().size() != triangles || (triangles == 0) != tree.Nodes().empty()) {
        Fail("the tree's order or nodes do not match its triangles");
    }
    std::vector<int> seen(triangles);
    for (const std::uint32_t t : tree.Order()) {
        if (t >= triangles || seen[t]++ != 0) {
            Fail("a triangle twice or out of the surface in the tree's order");
        }
    }
    std::vector<int> covered(triangles);
    for (std::size_t n = 0; n < tree.Nodes().size(); n++) {
        const ghoul2::TreeNode& node = tree.Nodes()[n];
        if (node.children == 0 || node.children > ghoul2::TREE_WIDTH) {
            Fail("a node without children or with too many");
        }
        for (std::size_t c = 0; c < node.children; c++) {
            if (!node.IsLeaf(c)) {
                if (node.first[c] <= n || node.first[c] >= tree.Nodes().size()) {
                    Fail("a child node before its parent or out of the tree");
                }
                continue;
            }
            if (node.count[c] > ghoul2::TREE_LEAF_TRIANGLES || node.first[c] + node.count[c] > triangles) {
                Fail("a leaf too large or out of the order");
            }
            for (std::uint32_t i = node.first[c]; i < node.first[c] + node.count[c]; i++) {
                if (covered[i]++ != 0) {
                    Fail("a triangle in two leaves");
                }
            }
        }
    }
    for (const int c : covered) {
        if (c != 1) {
            Fail("a triangle in no leaf");
        }
    }
}

} // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size)
{
    Reader in(std::span(data, size));
    const std::uint8_t mode = in.Byte();
    const bool anyCoordinates = (mode & 1U) != 0;
    const bool anyMatrices = (mode & 2U) != 0;
    const auto numVerts = static_cast<std::size_t>(1 + (in.Byte() % 48));
    const auto numBones = static_cast<std::size_t>(1 + (in.Byte() % 8));
    const auto numTriangles = static_cast<std::size_t>(in.Byte() % 64);

    // the surface as its file gives it: any weights, every bone reference (five bits) naming one of the bones
    std::vector<mdxmVertex_t> vertices(numVerts);
    std::vector<mdxmVertexTexCoord_t> texCoords(numVerts);
    for (std::size_t v = 0; v < numVerts; v++) {
        for (float& c : vertices[v].vertCoords) {
            c = in.Within(-32.0f, 32.0f, anyCoordinates);
        }
        vertices[v].uiNmWeightsAndBoneIndexes = in.Word();
        for (byte& w : vertices[v].BoneWeightings) {
            w = in.Byte();
        }
        texCoords[v].texCoords[0] = in.AnyFloat();
        texCoords[v].texCoords[1] = in.AnyFloat();
    }
    std::array<int, 1U << static_cast<unsigned>(iG2_BITS_PER_BONEREF)> references{};
    for (int& r : references) {
        r = static_cast<int>(in.Byte() % numBones);
    }
    std::vector<mdxaBone_t> bones(numBones);
    for (mdxaBone_t& b : bones) {
        b = in.Matrix(2.0f, anyMatrices);
    }
    std::array<float, 3> scale{1.0f, 1.0f, 1.0f};
    if ((mode & 4U) != 0) {
        for (float& s : scale) {
            s = in.Within(0.25f, 4.0f, (mode & 8U) != 0);
        }
    }
    std::vector<mdxmTriangle_t> triangles(numTriangles);
    for (mdxmTriangle_t& t : triangles) {
        for (int& corner : t.indexes) {
            corner = static_cast<int>(in.Byte() % numVerts);
        }
    }

    // skinned, the tree built on the rest pose and refitted to the skinned one
    std::vector<ghoul2::SkinnedVertex> skinned(numVerts);
    const ghoul2::SurfaceData surface{.vertices = vertices, .texCoords = texCoords, .boneReferences = references};
    ghoul2::SkinSurface(surface, scale, [&](int b) -> const mdxaBone_t& { return bones[static_cast<std::size_t>(b)]; }, skinned);
    std::vector<std::array<float, 3>> rest(numVerts);
    for (std::size_t v = 0; v < numVerts; v++) {
        rest[v] = {vertices[v].vertCoords[0], vertices[v].vertCoords[1], vertices[v].vertCoords[2]};
    }
    const ghoul2::TriangleTree tree = ghoul2::BuildTriangleTree(rest, triangles);
    CheckTree(tree, numTriangles);
    std::vector<ghoul2::TreeBoxes> boxes(tree.Nodes().size());
    ghoul2::RefitTriangleTree(tree, skinned, triangles, boxes);
    const ghoul2::SurfaceBounds bounds = ghoul2::BoundVertices(skinned);
    const ghoul2::SurfacePose pose{.nodes = tree.Nodes(), .order = tree.Order(), .boxes = boxes, .vertices = skinned, .triangles = triangles};

    // the sweeps: through the tree as over all the triangles, from no contact and from one found before
    while (!in.Done()) {
        const std::uint8_t kind = in.Byte();
        const bool any = (kind & 1U) != 0;
        ghoul2::Sweep sweep;
        for (std::size_t i = 0; i < 3; i++) {
            sweep.start[i] = in.Within(-48.0f, 48.0f, any);
            sweep.end[i] = in.Within(-48.0f, 48.0f, any);
        }
        switch ((kind >> 1U) % 3) {
        case 0:
            sweep.radius = 0.0f;
            break;
        case 1:
            sweep.radius = in.Within(0.0f, 8.0f, false);
            break;
        default:
            sweep.radius = in.Within(0.0f, 8.0f, any);
            break;
        }
        ghoul2::Contact before;
        if ((kind & 8U) != 0) {
            before.fraction = in.Within(0.0f, 1.0f, false);
            before.held = true;
        }
        ghoul2::Contact all = before;
        ghoul2::Contact through = before;
        const bool hitAll = ghoul2::SweepTriangles(sweep, skinned, triangles, all);
        const bool hitThrough = ghoul2::SweepTree(sweep, pose, through);
        if (hitAll != hitThrough || !SameContact(all, through)) {
            Fail("the sweep through the tree differs from the sweep over all the triangles");
        }
        // a box no sweep may reach hides no contact
        if (!ghoul2::SweepMayReach(sweep, bounds, before.fraction) && hitAll) {
            Fail("a contact within a box no sweep may reach");
        }
        // the farthest contact, from the same contact found before (none when the bit is clear)
        ghoul2::Contact farAll = before;
        ghoul2::Contact farThrough = before;
        if ((kind & 8U) == 0) {
            farAll.held = farThrough.held = false;
        }
        const bool farHitAll = ghoul2::SweepTrianglesFarthest(sweep, skinned, triangles, farAll);
        const bool farHitThrough = ghoul2::SweepTreeFarthest(sweep, pose, farThrough);
        if (farHitAll != farHitThrough || !SameContact(farAll, farThrough)) {
            Fail("the farthest contact through the tree differs from the one over all the triangles");
        }
        if (!ghoul2::SweepMayReach(sweep, bounds, 1.0) && farHitAll) {
            Fail("a farthest contact within a box no sweep may reach");
        }
    }
    return 0;
}
