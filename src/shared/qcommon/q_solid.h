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

// q_solid.h -- entityState_t::solid, what a client knows of an entity's shape for its prediction: one definition for
// the trees that share it.

// if entityState->solid == SOLID_BMODEL, modelindex is an inline model number
inline constexpr int SOLID_BMODEL = 0xffffff;

// a solid box's mins and maxs as solid carries them, x and y taken as equal and symmetric: the half width along x and
// y (1 to 255), the depth under the origin (0 to 255) and the height above it plus 32 (1 to 255), each the whole part of
// the float, clamped; never 0 (the half width is at least 1) nor SOLID_BMODEL
[[nodiscard]] inline int EncodeSolidBox(const float* mins, const float* maxs)
{
    const auto clamped = [](float value, int low) {
        const int whole = static_cast<int>(value);
        return whole < low ? low : whole > 255 ? 255 : whole;
    };
    const int x = clamped(maxs[0], 1);
    const int zd = clamped(-mins[2], 0);
    const int zu = clamped(maxs[2] + 32, 1);
    const int solid = (zu << 16) | (zd << 8) | x;
    return solid == SOLID_BMODEL ? (zu << 16) | (zd << 8) | (x - 1) : solid;
}

// the box a solid box's solid stands for
inline void DecodeSolidBox(int solid, float* mins, float* maxs)
{
    const int x = solid & 255;
    const int zd = (solid >> 8) & 255;
    const int zu = ((solid >> 16) & 255) - 32;
    mins[0] = mins[1] = static_cast<float>(-x);
    maxs[0] = maxs[1] = static_cast<float>(x);
    mins[2] = static_cast<float>(-zd);
    maxs[2] = static_cast<float>(zu);
}
