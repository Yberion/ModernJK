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

// A Ghoul2 model's surface skinned for its traces: each vertex moved by the bones that weigh on it, as the engines'
// R_TransformEachSurface moved it, in floats, to the bit (its normals, which no trace reads, are not computed)
#pragma once

#include "tree.h"
#include "vertex.h"

#include <shared/qcommon/q_libm.h>
#include <shared/rd-common/mdx_format.h>

#include <algorithm>
#include <array>
#include <cassert>
#include <concepts>
#include <cstddef>
#include <limits>
#include <span>
#include <utility>
#include <vector>

namespace ghoul2 {

// a surface as its file stores it
struct SurfaceData {
    std::span<const mdxmVertex_t> vertices;
    std::span<const mdxmVertexTexCoord_t> texCoords; // one per vertex
    std::span<const int> boneReferences;             // the model's bones the vertices' weights name, by their place here
};

// a surface's vertices in the rest pose boxed by the bones they weigh on: for each bone, the box of the vertices that weigh
// on it; convex when every vertex's weights lie in [0, 1] (they sum to 1), so that a skinned vertex lies within the
// boxes of its bones as the bones move them (BoundSurfaceByBones)
struct BoneBox {
    std::size_t reference = 0; // the bone, by its place in the surface's references
    std::array<float, 3> center{};
    std::array<float, 3> extent{}; // half its size along each axis
};
struct SurfaceBoneBoxes {
    std::vector<BoneBox> boxes;
    bool convex = false;
};

[[nodiscard]] inline SurfaceBoneBoxes BoxVerticesByBone(const SurfaceData& surface)
{
    SurfaceBoneBoxes result;
    result.convex = !surface.vertices.empty();
    std::vector<std::array<float, 3>> lo(surface.boneReferences.size(),
                                         {std::numeric_limits<float>::max(), std::numeric_limits<float>::max(), std::numeric_limits<float>::max()});
    std::vector<std::array<float, 3>> hi(surface.boneReferences.size(),
                                         {std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest()});
    for (const mdxmVertex_t& v : surface.vertices) {
        const int weights = G2_GetVertWeights(&v);
        float total = 0.0f;
        for (int k = 0; k < weights; k++) {
            const auto reference = static_cast<std::size_t>(G2_GetVertBoneIndex(&v, k));
            const float weight = G2_GetVertBoneWeight(&v, k, total, weights);
            if (reference >= lo.size() || Q_isnan(static_cast<double>(weight)) != 0 || weight < 0.0f || weight > 1.0f) {
                result.convex = false;
                continue;
            }
            for (std::size_t c = 0; c < 3; c++) {
                lo[reference][c] = std::min(lo[reference][c], v.vertCoords[c]);
                hi[reference][c] = std::max(hi[reference][c], v.vertCoords[c]);
            }
        }
    }
    for (std::size_t r = 0; r < lo.size(); r++) {
        if (lo[r][0] > hi[r][0]) {
            continue; // no vertex weighs on it
        }
        BoneBox box{.reference = r};
        for (std::size_t c = 0; c < 3; c++) {
            box.center[c] = 0.5f * (lo[r][c] + hi[r][c]);
            box.extent[c] = 0.5f * (hi[r][c] - lo[r][c]);
        }
        result.boxes.push_back(box);
    }
    return result;
}

// a box holding the surface's vertices skinned in the pose bone(b) gives and scaled (SkinSurface), from its bones' boxes
// alone (convex ones): each box moved by its bone's matrix, which takes a box to a box it holds exactly, then their union,
// grown by a margin over the floats' rounding; the tree not refitted
template <std::invocable<int> BoneOf>
[[nodiscard]] SurfaceBounds BoundSurfaceByBones(const SurfaceBoneBoxes& bones, std::span<const int> boneReferences, std::array<float, 3> scale,
                                                const BoneOf& bone) noexcept
{
    assert(bones.convex && !bones.boxes.empty());
    SurfaceBounds bounds;
    bounds.min = {std::numeric_limits<float>::max(), std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
    bounds.max = {std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest()};
    for (const BoneBox& box : bones.boxes) {
        assert(box.reference < boneReferences.size()); // the boxes and the references of the same surface
        const mdxaBone_t& m = bone(boneReferences[box.reference]);
        for (std::size_t c = 0; c < 3; c++) {
            const float center = (m.matrix[c][0] * box.center[0]) + (m.matrix[c][1] * box.center[1]) + (m.matrix[c][2] * box.center[2]) + m.matrix[c][3];
            const float extent =
                (Q_fabsf(m.matrix[c][0]) * box.extent[0]) + (Q_fabsf(m.matrix[c][1]) * box.extent[1]) + (Q_fabsf(m.matrix[c][2]) * box.extent[2]);
            bounds.min[c] = std::min(bounds.min[c], center - extent);
            bounds.max[c] = std::max(bounds.max[c], center + extent);
        }
    }
    for (std::size_t c = 0; c < 3; c++) {
        float lo = bounds.min[c] * scale[c];
        float hi = bounds.max[c] * scale[c];
        if (lo > hi) {
            std::swap(lo, hi);
        }
        const float margin = 0.01f + (1e-5f * std::max(Q_fabsf(lo), Q_fabsf(hi)));
        bounds.min[c] = lo - margin;
        bounds.max[c] = hi + margin;
    }
    return bounds;
}

// the surface's vertices skinned and scaled into out (at least one per vertex);
// bone(b) gives the matrix of the model's bone b, which the caller may evaluate when it is first asked
template <std::invocable<int> BoneOf>
void SkinSurface(const SurfaceData& surface, std::array<float, 3> scale, const BoneOf& bone, std::span<SkinnedVertex> out) noexcept
{
    assert(out.size() >= surface.vertices.size() && surface.texCoords.size() >= surface.vertices.size());
    // a scale of 1 multiplies nothing, as the engine skipped it
    const bool scaled = scale[0] != 1.0f || scale[1] != 1.0f || scale[2] != 1.0f;
    for (std::size_t j = 0; j < surface.vertices.size(); j++) {
        const mdxmVertex_t& v = surface.vertices[j];
        std::array<float, 3> position{};
        const int weights = G2_GetVertWeights(&v);
        float total = 0.0f;
        for (int k = 0; k < weights; k++) {
            const auto reference = static_cast<std::size_t>(G2_GetVertBoneIndex(&v, k));
            assert(reference < surface.boneReferences.size());
            const float weight = G2_GetVertBoneWeight(&v, k, total, weights);
            const mdxaBone_t& m = bone(surface.boneReferences[reference]);
            for (std::size_t c = 0; c < 3; c++) {
                position[c] +=
                    weight * ((m.matrix[c][0] * v.vertCoords[0]) + (m.matrix[c][1] * v.vertCoords[1]) + (m.matrix[c][2] * v.vertCoords[2]) + m.matrix[c][3]);
            }
        }
        SkinnedVertex& skinned = out[j];
        for (std::size_t c = 0; c < 3; c++) {
            skinned.position[c] = scaled ? position[c] * scale[c] : position[c];
        }
        // the texture coordinates, for the hit's location
        skinned.texCoords = {surface.texCoords[j].texCoords[0], surface.texCoords[j].texCoords[1]};
    }
}

} // namespace ghoul2
