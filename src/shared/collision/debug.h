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

#pragma once

// debug.h -- the collision drawn for debugging: every brush side and every patch facet of a clip map as a polygon,
// built once when the drawing is turned on and freed when it is turned off, so that nothing of it exists or runs
// otherwise; and what a trace hit, named by its brush or patch and its face. The engine's part draws them
// (engine/cm_engine.cpp). For example, the faces of the world around the view:
//
//     const collision::DebugMesh mesh = collision::DebugMesh::Build(world, file);
//     std::vector<collision::Primitive> near;
//     world.Primitives(0, {.mins = view - 512, .maxs = view + 512}, contentsFlags_t::CONTENTS_ALL, near);
//     for (const collision::Primitive primitive : near) {
//         for (const collision::DebugMesh::Face& face : mesh.Faces(primitive)) {
//             draw(mesh.Points(face)); // a convex polygon, its points in order around face.normal
//         }
//     }

#include "collision.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace collision {

class DebugMesh {
public:
    // a brush side's polygon, or a patch facet's: its points are in the model's frame
    struct Face {
        std::uint32_t firstPoint = 0;
        std::uint32_t numPoints = 0;
        Vec3 normal{};             // out of the brush, or the side of the facet the patch is hit from
        float dist = 0.0f;         // the plane's distance from the origin
        int number = 0;            // the side's in its brush, the facet's in its patch
        std::optional<int> shader; // ShaderName's index; none when the file does not say
    };

    // what a trace hit: its brush or patch, and the face on the trace's plane when one is
    struct Hit {
        Primitive primitive;
        const Face* face = nullptr;
    };

    DebugMesh() = default;

    // every brush side and patch facet of the map as a polygon (a side cut by the planes of its brush's other sides, a
    // facet's surface cut by its borders); file: the map's file the clip map was read from, for the shaders' names,
    // which the clip map does not keep (none when it is empty or does not match)
    [[nodiscard]] static DebugMesh Build(const ClipMap& map, std::span<const std::byte> file);

    [[nodiscard]] std::span<const Face> Faces(Primitive primitive) const noexcept;
    [[nodiscard]] std::span<const Vec3> Points(const Face& face) const noexcept;
    [[nodiscard]] std::string_view ShaderName(std::optional<int> shader) const noexcept;
    [[nodiscard]] std::size_t NumFaces() const noexcept { return faces_.size(); }
    // the memory the polygons take
    [[nodiscard]] std::size_t Bytes() const noexcept;

    // the brush or patch of a model a trace through it hit, and its face: among the primitives near the trace's end,
    // those with a face on the trace's plane (the same normal and distance, which a trace copies), the one whose face
    // is nearest the end; none when the trace hit nothing or no face lies on its plane (a bevel)
    [[nodiscard]] std::optional<Hit> FindHit(const ClipMap& map, int model, const traceResult_t& trace, contentsFlags_t mask) const;

private:
    void AddBrush(const detail::Geometry& g, const detail::Brush& brush, std::span<const std::optional<int>> sideShaders);
    void AddPatch(const detail::PatchCollide<double>& pc, std::optional<int> shader);

    std::vector<Vec3> points_;
    std::vector<Face> faces_;
    std::vector<std::uint32_t> brushFirstFace_; // one more than the brushes: a brush's faces end where the next's start
    std::vector<std::uint32_t> patchFirstFace_; // the same for the patches
    std::vector<std::string> shaders_;
};

} // namespace collision
