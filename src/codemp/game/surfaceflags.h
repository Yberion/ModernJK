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

#include <shared/qcommon/q_surfaceflags.h>

inline constexpr int MATERIAL_BITS = 5;
inline constexpr int MATERIAL_MASK = 0x1f; // mask to get the material type

// A surface's material is a number in the low MATERIAL_BITS bits of its flags (an index of the material tables)
[[nodiscard]] inline surfaceMaterial_t SURF_Material(surfaceFlags_t flags)
{
    return static_cast<surfaceMaterial_t>(std::to_underlying(flags) & MATERIAL_MASK);
}
[[nodiscard]] inline surfaceFlags_t SURF_MaterialBits(surfaceMaterial_t material)
{
    return static_cast<surfaceFlags_t>(std::to_underlying(material));
}

// Defined as a macro here so one change will affect all the relevant files

#define MATERIALS                                                                                                                                              \
    "none", "solidwood", "hollowwood", "solidmetal", "hollowmetal", "shortgrass", "longgrass", "dirt", "sand", "gravel", "glass", "concrete", "marble",        \
        "water", "snow", "ice", "flesh", "mud", "bpglass", "dryleaves", "greenleaves", "fabric", "canvas", "rock", "rubber", "plastic", "tiles", "carpet",     \
        "plaster", "shatterglass", "armor", "computer" /* this was missing, see enums above, plus ShaderEd2 pulldown options */
