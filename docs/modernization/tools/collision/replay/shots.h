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

// shots.h -- the replay's count of the shots that cross a curved patch's drawn surface without its collision stopping
// them. Segments are drawn onto the drawn triangles of every solid patch of the world (the renderer's subdivision of the
// patch at its default, r_subdivisions 4, every row and column kept as near the eye), aimed at their front, and each is
// traced as a point through the world by the library and by the engine's code before it. A segment the collision lets
// past the drawn surface is classed by how deep it went below it: within the patch's own approximation (its facets are
// chords of the curve, as far from the drawn triangles as the subdivision allows), or deeper: a hole.

#include <shared/collision/collision.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>

namespace shots {

// a trace through the world by another collision code: the engine's before the library
using WorldTrace = std::function<void(traceResult_t& trace, const collision::Sweep& sweep)>;

// the counts for the map, printed; segments spread over the patches by their drawn area, 64 at least for each patch;
// 0, or 1 when the map's file cannot be read again
int CountPatchShots(std::span<const std::byte> file, const collision::ClipMap& map, const WorldTrace& reference, std::size_t segments, std::uint64_t seed);

// each patch's grid the library makes (its subdivision and its stitching) against the renderer's own code's, to the bit;
// 0 when every one is the same
int ComparePatchGrids(std::span<const std::byte> file);

// one segment told in full: both traces, each primitive's own, the drawn and the facets' crossings, and the drawn points
// of each patch crossed with their distance from the facets
int DescribePatchShot(std::span<const std::byte> file, const collision::ClipMap& map, const WorldTrace& reference, const collision::Vec3& start,
                      const collision::Vec3& end);

} // namespace shots
