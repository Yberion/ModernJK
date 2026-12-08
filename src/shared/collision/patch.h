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

// patch.h -- the curved patches: a patch's grid of points as the renderer draws it (grid.h), each quad of the grid a
// facet (one plane) or two (the renderer's two triangles), each facet closed by its border planes and bevels so that a
// box can be swept against it as against a brush. All of it computed in Real from the grid's floats (vector.h): double
// for the games, which the loader generates (load.cpp) and the traces test (exact.h); the definitions are in
// patch_impl.h, instantiated for double in patch.cpp.

#include "collision.h"
#include "geometry.h"
#include "grid.h"
#include "trace_work.h"
#include "winding.h"

#include <cstddef>
#include <expected>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace collision::detail {

// the patch's generation reuses its arrays from one patch to the next of a map
template <typename Real> class PatchBuilder {
public:
    explicit PatchBuilder(std::vector<Message>& messages);
    PatchBuilder(const PatchBuilder&) = delete;
    PatchBuilder& operator=(const PatchBuilder&) = delete;
    PatchBuilder(PatchBuilder&&) = delete;
    PatchBuilder& operator=(PatchBuilder&&) = delete;
    ~PatchBuilder();

    // the facets of a patch's grid (grid.h), the renderer's two triangles of each quad; or why the patch is refused
    [[nodiscard]] std::expected<PatchCollide<Real>, std::string> Generate(const PatchGrid& drawn);
    // a patch turned, each of its planes turned in turnedPlanes at the same index: its facets with their surfaces and
    // the grid's borders turned, their bevels for the boxes aligned with the axes made again, its box from their
    // polygons; or why it failed
    [[nodiscard]] std::expected<PatchCollide<Real>, std::string> Turn(const PatchCollide<Real>& pc, std::span<const Plane4T<Real>> turnedPlanes);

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
// facet's back, last once the facet is generated): the facet itself
template <typename Real> [[nodiscard]] std::expected<Winding<Real>, FacetPolygonError> FacetPolygon(const PatchCollide<Real>& pc, const Facet& facet) noexcept;

// a patch's facet a trace hits: where, through which plane (a point: the facet's surface; a box: the plane entered,
// moved out by the box), and which facet
template <typename Real> struct PatchContact {
    Real fraction = 1;
    Plane4T<Real> plane{};
    std::size_t facet = 0; // in PatchCollide::facets
};

// the box swept against the patch's facets on its own, as if nothing were hit before it, so that its result does not
// depend on what the trace tested first: the nearest facet hit (the first of the facets hit at the same fraction)
template <typename Real>
[[nodiscard]] std::optional<PatchContact<Real>> TraceThroughPatchCollide(const TraceWork<Real>& tw, const PatchCollide<Real>& pc) noexcept;

// whether the box at the start is inside one of the patch's facets
template <typename Real> [[nodiscard]] bool PositionTestInPatchCollide(const TraceWork<Real>& tw, const PatchCollide<Real>& pc) noexcept;

extern template class PatchBuilder<double>;
extern template std::expected<Winding<double>, FacetPolygonError> FacetPolygon(const PatchCollide<double>& pc, const Facet& facet) noexcept;
extern template std::optional<PatchContact<double>> TraceThroughPatchCollide(const TraceWork<double>& tw, const PatchCollide<double>& pc) noexcept;
extern template bool PositionTestInPatchCollide(const TraceWork<double>& tw, const PatchCollide<double>& pc) noexcept;

} // namespace collision::detail
