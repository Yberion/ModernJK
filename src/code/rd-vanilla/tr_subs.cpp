/*
===========================================================================
Copyright (C) 1999 - 2005, Id Software, Inc.
Copyright (C) 2000 - 2013, Raven Software, Inc.
Copyright (C) 2001 - 2013, Activision, Inc.
Copyright (C) 2005 - 2015, ioquake3 contributors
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

#include <server/exe_headers.h>

// tr_subs.cpp - common function replacements for modular renderer
#include "tr_local.h"

// the renderer's messages and errors, formatted by the engine (q_fmt.h)
void Q_VPrint(printLevel_t level, lineEnd_t end, fmt::string_view fmt, fmt::format_args args)
{
    ri.Print(level, end, fmt, args);
}

void Q_VError(errorParm_t code, fmt::string_view fmt, fmt::format_args args)
{
    ri.Error(code, fmt, args);
}

// the engine's memory, through the imports
void* Mem_Allocate(std::size_t size, memory::Tag tag, memory::Fill fill)
{
    return ri.Mem_Allocate(size, tag, fill);
}

void* Mem_Allocate(memory::Arena arena, std::size_t size, memory::Tag tag, memory::Fill fill)
{
    return ri.Mem_AllocateInArena(arena, size, tag, fill);
}

void Mem_Free(void* block)
{
    ri.Mem_Free(block);
}

std::size_t Mem_TagBytes(memory::Tag tag)
{
    return ri.Mem_TagBytes(tag);
}
