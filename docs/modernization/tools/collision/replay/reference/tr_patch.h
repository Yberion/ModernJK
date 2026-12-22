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

// tr_patch.h -- the multiplayer renderer's patches, for the replay (tr_patch.cpp): its grids of points, subdivided and
// stitched as the renderer builds them when it loads a world.

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <vector>

#include "zone.h"

namespace reference {

struct RendererGrid {
    int width = 0;
    int height = 0;
    std::vector<std::array<float, 3>> points; // row after row
};

// each surface of the map's file: its grid when it is a patch (the drawn ones stitched, one with SURF_NODRAW
// subdivided alone), none for another surface
[[nodiscard]] std::vector<std::optional<RendererGrid>> RendererGrids(std::span<const std::byte> file);

} // namespace reference
