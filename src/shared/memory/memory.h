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

// The engines' memory: blocks freed one by one, each with a tag for the statistics, taken from the C++ allocation
// functions; the tags whose blocks are freed together keep them in a list, freed whole; and linear arenas for what lives
// as long as a level or the renderer, filled in blocks of 2 MiB and given back whole. Every allocation is aligned to 16
// bytes.
//
//     memory::System memory;
//     void* text = memory.Allocate(length + 1, memory::Tag::FILESYS);    // freed alone: memory.Free(text)
//     void* nodes = memory.Allocate(memory::Arena::LEVEL, size, memory::Tag::HUNK, memory::Fill::ZERO);
//     memory.Reset(memory::Arena::LEVEL);                                 // the level's end: its arena given back
//
// A System is used by one thread, the one that made it (checked in debug builds). It throws nothing: an allocation that
// fails gives a null pointer, after the purge function, when one is set, has freed what it could.

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <thread>
#include <utility>

namespace memory {

// What a block holds, for the statistics; G_ALLOC's blocks are freed together (FreeTag)
enum class Tag {
    SMALL,          // short strings: the cvars', the commands', the key bindings', the configuration strings
    FILESYS,        // the files read whole, the archives' directories, the search paths
    LISTFILES,      // the lists of files
    CLIPBOARD,      // the clipboard's text
    EVENT,          // the console's input lines
    CLIENTS,        // the server's clients and snapshot entities
    DOWNLOAD,       // the server's download windows
    GENERAL,        // the network fields' overrides
    VM,             // the game modules' records
    BOTLIB,         // the bots' library
    ICARUS,         // the scripts
    TEXTPOOL,       // GenericParser2's text in the multiplayer
    GP2,            // GenericParser2 in the single player
    G_ALLOC,        // the single player's game, freed before each game starts
    BSP_DISKIMAGE,  // the map's file
    IMAGE_T,        // the images' records
    MODEL_MD3,      // the models' files
    MODEL_GLM,      //
    MODEL_GLA,      //
    ANIMATION_CFG,  // the animation.cfg files
    GHOUL2,         // the gore's marks, the instances kept across a renderer's start, the vertex space of the traces
    GRIDMESH,       // the curves' grids while a map loads
    POINTCACHE,     // the weather's cache
    AUTOMAP,        // the automap's wireframe
    NEWDEL,         // the loopback's buffers
    TEMP_WORKSPACE, // temporary memory, freed by its caller
    HUNK,           // the arenas' allocations
    COUNT
};

inline constexpr auto TAG_COUNT = static_cast<std::size_t>(std::to_underlying(Tag::COUNT));

// The tag's name, as the statistics print it
[[nodiscard]] std::string_view Name(Tag tag) noexcept;

// Whether a tag's blocks are freed together, which keeps them in a list
[[nodiscard]] constexpr bool FreedTogether(Tag tag) noexcept
{
    return tag == Tag::G_ALLOC;
}

enum class Fill {
    NONE, // the bytes as they come
    ZERO
};

// The arenas, by the lifetime of what they hold
enum class Arena {
    LEVEL,    // freed at each map
    RENDERER, // freed when the renderer starts again
    COUNT
};

inline constexpr auto ARENA_COUNT = static_cast<std::size_t>(std::to_underlying(Arena::COUNT));
inline constexpr std::size_t ALIGNMENT = 16;
inline constexpr std::size_t ARENA_BLOCK = std::size_t{2} * 1024 * 1024; // the bytes an arena takes at a time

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
    // again
    using Purge = bool (*)();

    System() noexcept;
    ~System();
    System(const System&) = delete;
    System& operator=(const System&) = delete;
    System(System&&) = delete;
    System& operator=(System&&) = delete;

    // A block freed alone, by Free, or with its tag's blocks (FreeTag); null when the memory cannot be had
    [[nodiscard]] void* Allocate(std::size_t size, Tag tag, Fill fill = Fill::NONE) noexcept;
    // A block of Allocate; null does nothing
    void Free(void* block) noexcept;
    // Every block of a tag freed together (FreedTogether)
    void FreeTag(Tag tag) noexcept;

    // Memory of an arena, given back by its Reset only; null when the memory cannot be had
    [[nodiscard]] void* Allocate(Arena arena, std::size_t size, Tag tag, Fill fill = Fill::NONE) noexcept;
    void Reset(Arena arena) noexcept;

    void SetPurge(Purge purge) noexcept;

    [[nodiscard]] const TagStats& Stats(Tag tag) const noexcept;
    [[nodiscard]] std::size_t Bytes() const noexcept;               // in use, every tag
    [[nodiscard]] std::size_t Peak() const noexcept;                // Bytes' highest
    [[nodiscard]] std::size_t Reserved(Arena arena) const noexcept; // the bytes its blocks take

private:
    // The bytes at the start of an arena's block that hold the address of the block taken before it
    static constexpr std::size_t LINK_SIZE = ALIGNMENT;

    struct LinearArena {
        std::byte* last = nullptr;                  // the blocks taken, the last first
        std::span<std::byte> current;               // the block being filled
        std::size_t used = 0;                       // of current
        std::size_t reserved = 0;                   // every block's size
        std::array<std::size_t, TAG_COUNT> bytes{}; // per tag, given back at the reset
    };

    [[nodiscard]] void* Take(std::size_t size, Fill fill) noexcept; // tried again after each purge
    void Unlink(Tag tag, std::byte* start) noexcept;
    void FreeList(Tag tag) noexcept;
    [[nodiscard]] std::span<std::byte> NewBlock(LinearArena& arena, std::size_t size) noexcept;
    void Add(Tag tag, std::size_t bytes) noexcept;
    [[nodiscard]] bool OnOwnerThread() const noexcept; // checked by the debug builds' assertions

    std::array<TagStats, TAG_COUNT> stats_{};
    std::array<std::byte*, TAG_COUNT> lists_{}; // the last block of each tag freed together
    std::array<LinearArena, ARENA_COUNT> arenas_{};
    std::size_t bytes_ = 0;
    std::size_t peak_ = 0;
    Purge purge_ = nullptr;
    std::thread::id owner_;
};

} // namespace memory
