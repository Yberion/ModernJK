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

#include "vertex.h"

#include <shared/rd-common/mdx_format.h>

#include <array>
#include <cassert>
#include <concepts>
#include <cstddef>
#include <span>

namespace ghoul2 {

// a surface as its file stores it
struct SurfaceData {
    std::span<const mdxmVertex_t> vertices;
    std::span<const mdxmVertexTexCoord_t> texCoords; // one per vertex
    std::span<const int> boneReferences;             // the model's bones the vertices' weights name, by their place here
};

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
