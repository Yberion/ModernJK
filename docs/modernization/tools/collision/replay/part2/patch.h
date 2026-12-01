/*
===========================================================================
Copyright (C) 1999 - 2005, Id Software, Inc.
Copyright (C) 2000 - 2013, Raven Software, Inc.
Copyright (C) 2001 - 2013, Activision, Inc.
Copyright (C) 2013 - 2015, OpenJK contributors
Copyright (C) 2026, ModernJK contributors

This file is part of the OpenJK source code.

OpenJK is free software; you can redistribute it and/or modify it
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

// patch.h -- the curved patches: a patch's control points subdivided into a grid of points on the curve (never more
// than 16 units from it), each quad of the grid a facet (one plane) or two (two triangles), each facet closed by its
// border planes and bevels so that a box can be swept against it as against a brush. The loader generates them
// (load.cpp), the traces test them (trace.cpp).

#include "collision.h"
#include "geometry.h"
#include "trace_work.h"
#include "winding.h"

#include <cstddef>
#include <expected>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace collision_part2::detail {

// a patch's control points, row after row
struct GridSize {
    int width = 0;
    int height = 0;
};

// the patch's generation reuses its arrays from one patch to the next of a map
class PatchBuilder {
public:
    explicit PatchBuilder(std::vector<Message>& messages);
    PatchBuilder(const PatchBuilder&) = delete;
    PatchBuilder& operator=(const PatchBuilder&) = delete;
    PatchBuilder(PatchBuilder&&) = delete;
    PatchBuilder& operator=(PatchBuilder&&) = delete;
    ~PatchBuilder();

    // the facets of a patch of size control points; or why the patch is refused
    [[nodiscard]] std::expected<PatchCollide, std::string> Generate(GridSize size, std::span<const Vec3> points);

private:
    struct Work;
    std::unique_ptr<Work> work_;
};

enum class FacetPolygonError {
    NO_AXIS,         // the surface's normal has no component
    OPEN,            // a border is missing (-1)
    TOO_MANY_POINTS, // a cut left more than MAX_POINTS_ON_WINDING points
    GONE,            // the borders cut everything away
};

// a facet's surface plane as a polygon of the map's size, cut by its borders in their order but its surface plane (the
// facet's back, last once the facet is generated): the facet itself; the planes are its patch's
[[nodiscard]] std::expected<Winding, FacetPolygonError> FacetPolygon(std::span<const PatchPlane> planes, const Facet& facet) noexcept;

// a patch's facet a trace hits: where, through which plane (a point: the facet's surface; a box: the plane entered,
// moved out by the box), and which facet
struct PatchContact {
    float fraction = 1.0f;
    Plane4 plane{};
    std::size_t facet = 0; // in PatchCollide::facets
};

// the box swept against the patch's facets on its own, as if nothing were hit before it, so that its result does not
// depend on what the trace tested first: the nearest facet hit (the first of the facets hit at the same fraction)
[[nodiscard]] std::optional<PatchContact> TraceThroughPatchCollide(const TraceWork& tw, const PatchCollide& pc) noexcept;

// whether the box at the start is inside one of the patch's facets
[[nodiscard]] bool PositionTestInPatchCollide(const TraceWork& tw, const PatchCollide& pc) noexcept;

} // namespace collision_part2::detail
