/*
===========================================================================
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

#include "icarus.h"

// leave these two as standard mallocs for the moment, there's something weird happening in ICARUS...
//
void* ICARUS_Malloc(int iSize)
{
    // return gi.Mem_Allocate(iSize, memory::Tag::ICARUS, memory::Fill::NONE);
    // return malloc(iSize);
    return Mem_Allocate(iSize, memory::Tag::ICARUS);
}

void ICARUS_Free(void* pMem)
{
    // gi.Mem_Free(pMem);
    // free(pMem);
    Mem_Free(pMem);
}
