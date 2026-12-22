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

// The engines' memory: blocks freed one by one, each with a tag for the statistics, taken from the C library; the blocks
// of a tag freed together, given again as they come back and freed whole; and linear arenas for what lives as long as a
// level or the renderer, filled in blocks of 2 MiB and emptied whole. Every allocation is aligned to 16 bytes.
//
//     memory::System memory;
//     void* text = memory.Allocate(length + 1, memory::Tag::FILESYS);    // freed alone: memory.Free(text)
//     void* nodes = memory.Allocate(memory::Arena::LEVEL, size, memory::Tag::WORLD, memory::Fill::ZERO);
//     memory.Reset(memory::Arena::LEVEL);                                 // the level's end: its arena emptied
//
// A System is used by one thread, the one that made it (checked in debug builds). It throws nothing: an allocation that
// cannot be had gives a null pointer, once the purge function, when one is set, has freed what it could; a size no
// machine gives is refused at once. The tags, the fill and the arenas: tag.h.

#pragma once

#include "tag.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <thread>

namespace memory {

inline constexpr std::size_t ALIGNMENT = 16;
inline constexpr std::size_t ARENA_BLOCK = std::size_t{2} * 1024 * 1024; // the bytes an arena takes at a time
// Over this, an arena's request that the block being filled has no room for takes a block of its own: that block goes on
// being filled, where its end would be lost
inline constexpr std::size_t LARGE_REQUEST = std::size_t{256} * 1024;

// A tag's figures: its bytes and blocks in use (the bytes asked for, without the headers), and its allocations since
// the System was made
struct TagStats {
    std::size_t bytes = 0;
    std::size_t blocks = 0;
    std::uint64_t allocations = 0;
};

class System {
public:
    // Frees what it can (caches the program can load again); true when it freed something, and the allocation is tried
    // again. It may allocate and free, not empty an arena
    using Purge = bool (*)() noexcept;

    System() noexcept;
    // The arenas and the blocks freed together given back; a block of another tag stays its owner's
    ~System();
    System(const System&) = delete;
    System& operator=(const System&) = delete;
    System(System&&) = delete;
    System& operator=(System&&) = delete;

    // A block freed alone, by Free, or with its tag's blocks (FreeTag); of 0 bytes too
    [[nodiscard]] void* Allocate(std::size_t size, Tag tag, Fill fill = Fill::NONE) noexcept;
    // A block of Allocate; null does nothing. False, and nothing done, when what lies in front of the address is not the
    // header of a block in use: memory of an arena, of another allocator, most of the blocks freed twice
    [[nodiscard]] bool Free(void* block) noexcept;
    // Every block of a tag freed together (FreedTogether)
    void FreeTag(Tag tag) noexcept;
    // Whether any address, one this system never gave included, is a block in use of a tag freed together
    [[nodiscard]] bool Holds(const void* address, Tag tag) const noexcept;

    // Memory of an arena, given back by its Reset only
    [[nodiscard]] void* Allocate(Arena arena, std::size_t size, Tag tag, Fill fill = Fill::NONE) noexcept;
    // Empties an arena; it keeps one block of 2 MiB for what comes next, the others are given back
    void Reset(Arena arena) noexcept;

    void SetPurge(Purge purge) noexcept;

    [[nodiscard]] const TagStats& Stats(Tag tag) const noexcept;
    [[nodiscard]] std::size_t Bytes() const noexcept;               // in use, every tag
    [[nodiscard]] std::size_t Peak() const noexcept;                // Bytes' highest
    [[nodiscard]] std::size_t Reserved(Arena arena) const noexcept; // the bytes its blocks take

private:
    struct LinearArena {
        std::byte* last = nullptr;                  // the blocks taken, the last first
        std::span<std::byte> current;               // the block being filled, its link included
        std::size_t used = 0;                       // of current, its link included
        std::size_t reserved = 0;                   // every block's size
        std::array<std::size_t, TAG_COUNT> bytes{}; // per tag, given back at the reset
    };

    [[nodiscard]] std::byte* Take(std::size_t size, Fill fill) noexcept; // tried again after each purge
    [[nodiscard]] std::byte* TakeTogether(std::size_t size, Fill fill) noexcept;
    [[nodiscard]] std::byte* Cut(LinearArena& arena, std::size_t size, Fill fill) noexcept;
    [[nodiscard]] std::span<std::byte> NewBlock(LinearArena& arena, std::size_t size, Fill fill) noexcept;
    static void Empty(LinearArena& arena) noexcept;
    void Add(Tag tag, std::size_t bytes) noexcept;
    [[nodiscard]] bool OnOwnerThread() const noexcept; // checked by the debug builds' assertions

    std::array<TagStats, TAG_COUNT> stats_{};
    std::array<LinearArena, ARENA_COUNT> arenas_{};
    LinearArena together_{};                                                  // where the blocks freed together lie
    std::array<std::byte*, std::numeric_limits<std::size_t>::digits> free_{}; // those given back, by their size's power of two
    std::size_t bytes_ = 0;
    std::size_t peak_ = 0;
    Purge purge_ = nullptr;
    std::thread::id owner_;
};

} // namespace memory
