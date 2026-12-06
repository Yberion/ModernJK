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

#pragma once

// q_heap_allocator.h -- the interface of the space Ghoul2 skins its models into for the traces, one definition for the
// trees: the engine's mini heap (each tree's qcommon/MiniHeap.h) or the storage of a pose kept
// (src/shared/ghoul2/engine/G2_skin_cache.cpp)

class IHeapAllocator {
public:
    virtual ~IHeapAllocator() {}

    virtual void ResetHeap() = 0;
    virtual char* MiniHeapAlloc(int size) = 0;
};
