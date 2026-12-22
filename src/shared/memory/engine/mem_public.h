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

// mem_public.h -- the engines' memory, the same in the three games: src/shared/memory/engine/mem_engine.cpp over the
// library (src/shared/memory/memory.h), which each engine compiles against its own headers, with one function of each
// tree's own (Mem_Purge, its qcommon/mem_engine.cpp). Each renderer defines the allocation functions over its imports
// (ri), so that the code the engines and the renderers share calls one set of names. Each tree's qcommon/qcommon.h
// includes it.
//
//     char* text = static_cast<char*>(Mem_Allocate(length + 1, memory::Tag::FILESYS));
//     Mem_Free(text);
//     auto* nodes = static_cast<mnode_t*>(Mem_Allocate(memory::Arena::LEVEL, size, memory::Tag::WORLD, memory::Fill::ZERO));

#pragma once

#include <shared/memory/tag.h>

#include <cstddef>

// A block freed alone (Mem_Free), or with its tag's blocks (Mem_FreeTag); a fatal error when the memory cannot be had,
// once the purge has freed what it could
[[nodiscard]] void* Mem_Allocate(std::size_t size, memory::Tag tag, memory::Fill fill = memory::Fill::NONE);
// A block of Mem_Allocate or a text of Mem_CopyString; null does nothing, what is neither (a block freed twice, memory of
// an arena) is a fatal error
void Mem_Free(void* block);
// Every block of a tag freed together (memory::FreedTogether)
void Mem_FreeTag(memory::Tag tag);
// Whether an address, any address, is a block in use of a tag freed together (the single player's game asks it of its
// strings, which may be its own blocks or texts it does not own)
[[nodiscard]] bool Mem_Holds(const void* address, memory::Tag tag);
// Memory of an arena, given back by its reset only; a fatal error as Mem_Allocate's
[[nodiscard]] void* Mem_Allocate(memory::Arena arena, std::size_t size, memory::Tag tag, memory::Fill fill = memory::Fill::NONE);
// The bytes a tag holds
[[nodiscard]] std::size_t Mem_TagBytes(memory::Tag tag);
// A copy of a text (memory::Tag::SMALL), freed by Mem_Free, never written over: an empty text or one of a digit is shared
[[nodiscard]] char* Mem_CopyString(const char* text);

// The engine's only:

// An arena emptied: the level's when the server loads a map or none is left, the renderer's when the renderer stops
void Mem_Reset(memory::Arena arena);
// The commands zone_stats and zone_details, the purge
void Mem_Init();
void Mem_Shutdown();
// Each tree's own: frees a cache the engine can load again; true when it freed something. It raises no error that a drop
// to the menu would answer: an allocation is in progress
bool Mem_Purge() noexcept;
