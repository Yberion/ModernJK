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

// The tests of src/shared/memory: the blocks freed one by one and their figures, a tag's blocks freed together, the
// arenas' blocks (filled in order, a large request apart, the reset), the zero fill and the alignment, the purge
// called after a failed allocation, the sizes refused at once.

#include <check.h>

#include <shared/memory/memory.h>

#include <fmt/base.h>

#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <vector>

namespace {

using memory::Arena;
using memory::Fill;
using memory::Tag;

bool Aligned(const void* pointer)
{
    return reinterpret_cast<std::uintptr_t>(pointer) % memory::ALIGNMENT == 0;
}

bool Zero(const void* pointer, std::size_t size)
{
    const std::span<const unsigned char> bytes(static_cast<const unsigned char*>(pointer), size);
    for (const unsigned char byte : bytes) {
        if (byte != 0) {
            return false;
        }
    }

    return true;
}

void CheckBlocks()
{
    memory::System system;
    void* const a = system.Allocate(100, Tag::FILESYS);
    void* const b = system.Allocate(28, Tag::FILESYS, Fill::ZERO);
    CHECK(a != nullptr && b != nullptr);
    CHECK(Aligned(a) && Aligned(b));
    CHECK(Zero(b, 28));

    const memory::TagStats& stats = system.Stats(Tag::FILESYS);
    CHECK_EQUAL(stats.bytes, 128U);
    CHECK_EQUAL(stats.blocks, 2U);
    CHECK_EQUAL(stats.allocations, 2U);
    CHECK_EQUAL(system.Bytes(), 128U);

    std::memset(a, 0xAB, 100);
    system.Free(a);
    CHECK_EQUAL(stats.bytes, 28U);
    CHECK_EQUAL(stats.blocks, 1U);
    CHECK_EQUAL(stats.allocations, 2U);
    CHECK_EQUAL(system.Peak(), 128U);

    system.Free(b);
    system.Free(nullptr);
    CHECK_EQUAL(system.Bytes(), 0U);
    CHECK_EQUAL(stats.blocks, 0U);

    // an empty block is a block: its own address, freed as the others
    void* const empty = system.Allocate(0, Tag::SMALL);
    CHECK(empty != nullptr);
    CHECK_EQUAL(system.Stats(Tag::SMALL).blocks, 1U);
    system.Free(empty);
    CHECK_EQUAL(system.Stats(Tag::SMALL).blocks, 0U);
}

void CheckFreedTogether()
{
    memory::System system;
    std::vector<void*> blocks;
    bool aligned = true;
    for (int i = 0; i < 1000; ++i) {
        blocks.push_back(system.Allocate(64, Tag::G_ALLOC));
        aligned = aligned && blocks.back() != nullptr && Aligned(blocks.back());
    }

    CHECK(aligned);
    // blocks of the tag freed alone before the rest: the list's tail (the first made), its head (the last), its middle
    system.Free(blocks.front());
    system.Free(blocks.back());
    system.Free(blocks[500]);
    void* const other = system.Allocate(10, Tag::SMALL);

    const memory::TagStats& stats = system.Stats(Tag::G_ALLOC);
    CHECK_EQUAL(stats.blocks, 997U);
    CHECK_EQUAL(stats.bytes, 63808U);

    system.FreeTag(Tag::G_ALLOC);
    CHECK_EQUAL(stats.blocks, 0U);
    CHECK_EQUAL(stats.bytes, 0U);
    CHECK_EQUAL(stats.allocations, 1000U);
    CHECK_EQUAL(system.Bytes(), 10U); // the other tag's block stays

    void* const again = system.Allocate(16, Tag::G_ALLOC, Fill::ZERO); // a new list
    CHECK(again != nullptr && Aligned(again) && Zero(again, 16));
    CHECK_EQUAL(stats.blocks, 1U);
    system.Free(again);
    CHECK_EQUAL(stats.blocks, 0U);
    system.FreeTag(Tag::G_ALLOC); // an empty list
    system.Free(other);
}

void CheckArenas()
{
    memory::System system;
    bool aligned = true;
    for (int i = 0; i < 100000; ++i) {
        void* const bytes = system.Allocate(Arena::LEVEL, 40, Tag::HUNK);
        aligned = aligned && bytes != nullptr && Aligned(bytes);
    }

    CHECK(aligned);
    // 48 bytes each once aligned, 43,690 in a block of 2 MiB less its link: three blocks
    CHECK_EQUAL(system.Reserved(Arena::LEVEL), 3 * memory::ARENA_BLOCK);
    CHECK_EQUAL(system.Stats(Tag::HUNK).bytes, 4'000'000U);
    CHECK_EQUAL(system.Stats(Tag::HUNK).allocations, 100000U);
    CHECK_EQUAL(system.Stats(Tag::HUNK).blocks, 0U);

    // larger than a block: a block of its own, the one being filled kept
    void* const large = system.Allocate(Arena::LEVEL, 5'000'000, Tag::HUNK, Fill::ZERO);
    CHECK(large != nullptr && Aligned(large) && Zero(large, 5'000'000));
    CHECK_EQUAL(system.Reserved(Arena::LEVEL), 3 * memory::ARENA_BLOCK + memory::ALIGNMENT + 5'000'000);
    void* const small = system.Allocate(Arena::LEVEL, 16, Tag::HUNK);
    CHECK(small != nullptr);
    CHECK_EQUAL(system.Reserved(Arena::LEVEL), 3 * memory::ARENA_BLOCK + memory::ALIGNMENT + 5'000'000);

    // the other arena apart
    CHECK(system.Allocate(Arena::RENDERER, 100, Tag::HUNK) != nullptr);
    CHECK_EQUAL(system.Reserved(Arena::RENDERER), memory::ARENA_BLOCK);

    system.Reset(Arena::LEVEL);
    CHECK_EQUAL(system.Reserved(Arena::LEVEL), 0U);
    CHECK_EQUAL(system.Stats(Tag::HUNK).bytes, 100U);
    CHECK_EQUAL(system.Bytes(), 100U);
    CHECK_EQUAL(system.Peak(), 9'000'116U); // 4,000,000 + 5,000,000 + 16 in the level's arena, 100 in the renderer's

    void* const next = system.Allocate(Arena::LEVEL, 8, Tag::HUNK, Fill::ZERO);
    CHECK(next != nullptr && Zero(next, 8));
    CHECK_EQUAL(system.Reserved(Arena::LEVEL), memory::ARENA_BLOCK);
}

int purges = 0;

bool PurgeOnce()
{
    ++purges;
    return purges == 1; // something freed the first time, nothing after
}

void CheckPurge()
{
    constexpr std::size_t largest = std::numeric_limits<std::size_t>::max();
    memory::System system;
    system.SetPurge(&PurgeOnce);

    // a size no machine gives: mimalloc refuses it, the purge is called until it frees nothing
    CHECK(system.Allocate(largest / 2, Tag::TEMP_WORKSPACE) == nullptr);
    CHECK_EQUAL(purges, 2);
    CHECK_EQUAL(system.Stats(Tag::TEMP_WORKSPACE).allocations, 0U);

    // a size the header would overflow: refused at once
    purges = 0;
    CHECK(system.Allocate(largest, Tag::TEMP_WORKSPACE) == nullptr);
    CHECK(system.Allocate(Arena::LEVEL, largest, Tag::HUNK) == nullptr);
    CHECK_EQUAL(purges, 0);
    CHECK_EQUAL(system.Reserved(Arena::LEVEL), 0U);
}

void CheckNames()
{
    bool named = true;
    for (int tag = 0; tag < static_cast<int>(memory::TAG_COUNT); ++tag) {
        named = named && !memory::Name(static_cast<Tag>(tag)).empty();
    }

    CHECK(named);
    CHECK(memory::Name(Tag::G_ALLOC) == "G_ALLOC");
    CHECK(memory::Name(Tag::HUNK) == "HUNK");
}

} // namespace

int main()
{
    CheckBlocks();
    CheckFreedTogether();
    CheckArenas();
    CheckPurge();
    CheckNames();

    if (test::failures != 0) {
        fmt::println("{} check(s) failed", test::failures);
    }

    return test::failures;
}
