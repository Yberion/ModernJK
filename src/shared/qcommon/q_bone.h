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

// a bone's 3x4 matrix (its last row 0 0 0 1 implied), as Ghoul2's files, the engines' interfaces and Ghoul2's library
// (src/shared/ghoul2) carry it: one type, so that the library reads the engines' matrices without a copy
#pragma once

typedef struct mdxaBone_s {
    float matrix[3][4];
} mdxaBone_t;
