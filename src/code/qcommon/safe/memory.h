/*
===========================================================================
Copyright (C) 2015 - 2024, OpenJK contributors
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

// The allocator by which a standard container of the two single players' game modules takes its memory from the engine
// (GenericParser2's lists), compiled by each module against its own game's headers.

#pragma once

#include <game/g_shared.h>

#include <cstddef>
#include <type_traits>

namespace Zone {
/**
Zone Allocator - for use with the STL
*/
template <typename T, memory::Tag tag> struct Allocator {
    Allocator() = default;
    template <typename U> Allocator(const Allocator<U, tag>&) {};
    using value_type = T;
    using is_always_equal = std::true_type;
    T* allocate(std::size_t n) const { return static_cast<T*>(gi.Mem_Allocate(n * sizeof(T), tag, memory::Fill::NONE)); }
    void deallocate(T* mem, std::size_t n) const NOEXCEPT { gi.Mem_Free(mem); }
    template <typename T2, memory::Tag tag2> bool operator==(const Allocator<T2, tag2>&) const NOEXCEPT
    {
        return true; // free works regardless of size and tag
    }
    template <typename T2, memory::Tag tag2> bool operator!=(const Allocator<T2, tag2>&) const NOEXCEPT { return false; }
    // I think the standard guarantees automatic generation of this, but MSVC can't handle it.
    template <typename U> struct rebind {
        using other = Allocator<U, tag>;
    };
};
} // namespace Zone
