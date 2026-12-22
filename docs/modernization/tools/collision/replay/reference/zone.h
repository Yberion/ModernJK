/*
===========================================================================
Copyright (C) 2000 - 2013, Raven Software, Inc.
Copyright (C) 2001 - 2013, Activision, Inc.
Copyright (C) 2013 - 2015, OpenJK contributors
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

// zone.h -- the engine's memory as the multiplayer's collision before the library called it (its zone and its hunk),
// which stubs.cpp gives from the C library; the engines have other names since (src/shared/memory/engine/mem_public.h)

#pragma once

enum class ha_pref { h_high, h_low, h_dontcare };

void* Hunk_Alloc(int size, ha_pref preference);

// the tags the files beside this one use
enum class memtag { TAG_BSP, TAG_BSP_DISKIMAGE, TAG_GRIDMESH, TAG_TEMP_WORKSPACE };
typedef memtag memtag_t;

void* Z_Malloc(int iSize, memtag_t eTag, bool bZeroit = false, int iAlign = 4); // return memory NOT zero-filled by default
void Z_Free(void* ptr);
