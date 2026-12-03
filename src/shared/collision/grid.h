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

// grid.h -- a curved patch's points as the multiplayer's renderer draws them: its control points subdivided until the
// curve is within 4 units of the lines between its points (R_SubdividePatchToGrid at r_subdivisions' default), then the
// drawn patches of a map stitched where a neighbour's edge has a point theirs lacks (R_StitchAllPatches), in floats with
// the engine's arithmetic, so that the collision's facets are the triangles drawn near the eye (patch.h).

#include "vector.h"

#include <cstddef>
#include <span>
#include <vector>

namespace collision::detail {

// the renderer's largest grid a side: it stops subdividing and stitching there
inline constexpr int MAX_DRAWN_GRID_SIZE = 65;

struct PatchGrid {
    int width = 0;            // columns
    int height = 0;           // rows
    std::vector<Vec3> points; // row after row
    // the group of detail the stitching keeps to: patches of the same group share their origin and radius exactly
    Vec3 lodOrigin{};
    float lodRadius = 0;
    bool stitched = false; // the renderer's lodStitched

    [[nodiscard]] Vec3& At(int row, int column) noexcept { return points[Index(row, column)]; }
    [[nodiscard]] const Vec3& At(int row, int column) const noexcept { return points[Index(row, column)]; }

private:
    [[nodiscard]] std::size_t Index(int row, int column) const noexcept
    {
        return (static_cast<std::size_t>(row) * static_cast<std::size_t>(width)) + static_cast<std::size_t>(column);
    }
};

// a patch of width by height control points (row after row, odd, 3 to MAX_DRAWN_GRID_SIZE each way) subdivided
[[nodiscard]] PatchGrid SubdivideToGrid(int width, int height, std::span<const Vec3> points);
// its group of detail from the box the map's compiler wrote for it (its surface's lightmapVecs[0] and [1])
void SetDetailGroup(PatchGrid& grid, const Vec3& low, const Vec3& high) noexcept;
// a map's drawn patches, in the order of its surfaces, stitched
void StitchGrids(std::span<PatchGrid* const> grids);

} // namespace collision::detail
