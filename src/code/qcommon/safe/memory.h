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

#pragma once

#ifdef _JK2EXE
#include <qcommon/qcommon.h>
#else
#include <game/g_shared.h>
#endif

#include <type_traits>
#include <memory>

namespace Zone {
namespace detail {
inline void* Malloc(int iSize, memory::Tag eTag, bool bZeroit = false)
{
#ifdef _JK2EXE
    return Mem_Allocate(iSize, eTag, bZeroit ? memory::Fill::ZERO : memory::Fill::NONE);
#else
    return gi.Malloc(iSize, eTag, bZeroit);
#endif
}
inline int Free(void* pvAddress)
{
#ifdef _JK2EXE
    Mem_Free(pvAddress);
    return 0;
#else
    return gi.Free(pvAddress);
#endif
}
} // namespace detail
/**
Zone Deleter - for use with smart pointers.
*/
struct Deleter {
    void operator()(void* memory) const NOEXCEPT { detail::Free(memory); }
};

/**
Zone Allocator - for use with the STL
*/
template <typename T, memory::Tag tag> struct Allocator {
    Allocator() = default;
    template <typename U> Allocator(const Allocator<U, tag>&) {};
    using value_type = T;
    using is_always_equal = std::true_type;
    T* allocate(std::size_t n) const
    {
        void* mem = detail::Malloc(n * sizeof(T), tag);
        return static_cast<T*>(mem);
    }
    void deallocate(T* mem, std::size_t n) const NOEXCEPT { Deleter{}(mem); }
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

template <typename T> using UniquePtr = std::unique_ptr<T, Deleter>;

/**
make_unique using Zone Allocations (with appropriate deleter)
*/
template <typename T, memory::Tag tag, typename... Args> inline UniquePtr<T> make_unique(Args&&... args)
{
    UniquePtr<void> memory(Allocator<T, tag>{}.allocate(1));
    // placement new. may throw, in which case the unique_ptr will take care of freeing the memory.
    T* obj = new (memory) T(std::forward<Args>(args)...);
    memory.release();
    return UniquePtr<T>(obj);
}
} // namespace Zone
