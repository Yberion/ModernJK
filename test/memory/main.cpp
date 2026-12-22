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

// The tests of src/shared/memory: the blocks freed one by one and their figures, what is not a block refused, the
// blocks of a tag freed together (given again, told from any other address, freed whole), the arenas (filled in order,
// a large request apart, one block kept at the reset), the zero fill over memory used before, the alignment, the purge
// called after a failed allocation, the sizes refused at once.

#include <check.h>

#include <shared/memory/memory.h>

#include <fmt/base.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <vector>

namespace {

using memory::Arena;
using memory::Fill;
using memory::Tag;

// The address kept where the optimizer must write it: it removes an allocation whose result is only compared to null
void* Kept(void* pointer)
{
    static void* volatile kept;
    kept = pointer;
    return kept;
}

bool Aligned(const void* pointer)
{
    return reinterpret_cast<std::uintptr_t>(pointer) % memory::ALIGNMENT == 0;
}

bool Zero(const void* pointer, std::size_t size)
{
    const std::span<const unsigned char> bytes(static_cast<const unsigned char*>(pointer), size);
    return std::ranges::all_of(bytes, [](unsigned char byte) { return byte == 0; });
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
    CHECK(system.Free(a));
    CHECK_EQUAL(stats.bytes, 28U);
    CHECK_EQUAL(stats.blocks, 1U);
    CHECK_EQUAL(stats.allocations, 2U);
    CHECK_EQUAL(system.Peak(), 128U);

    CHECK(system.Free(b));
    CHECK(system.Free(nullptr));
    CHECK_EQUAL(system.Bytes(), 0U);
    CHECK_EQUAL(stats.blocks, 0U);

    // an empty block is a block: its own address, freed as the others
    void* const empty = system.Allocate(0, Tag::SMALL);
    CHECK(empty != nullptr);
    CHECK_EQUAL(system.Stats(Tag::SMALL).blocks, 1U);
    CHECK(system.Free(empty));
    CHECK_EQUAL(system.Stats(Tag::SMALL).blocks, 0U);

    // what the system did not give: refused, nothing counted
    alignas(memory::ALIGNMENT) std::array<unsigned char, 64> foreign{};
    CHECK(!system.Free(&foreign[32]));
    CHECK_EQUAL(system.Bytes(), 0U);
}

void CheckFreedTogether()
{
    memory::System system;
    std::vector<void*> blocks;
    bool right = true;
    for (int i = 0; i < 1000; ++i) {
        blocks.push_back(system.Allocate(64, Tag::G_ALLOC));
        right = right && blocks.back() != nullptr && Aligned(blocks.back());
        std::memset(blocks.back(), 0xCD, 64);
    }

    CHECK(right);
    CHECK(std::ranges::all_of(blocks, [&system](const void* block) { return system.Holds(block, Tag::G_ALLOC); }));

    // any other address is none of them: a text of the program, a number, the inside of a block, another tag's block
    static constexpr std::array<char, 8> TEXT = {"classn"};
    void* const other = system.Allocate(10, Tag::SMALL);
    CHECK(!system.Holds(TEXT.data(), Tag::G_ALLOC));
    CHECK(!system.Holds(nullptr, Tag::G_ALLOC));
    CHECK(!system.Holds(reinterpret_cast<const void*>(std::uintptr_t{0x12345678}), Tag::G_ALLOC));
    CHECK(!system.Holds(static_cast<const char*>(blocks[3]) + 1, Tag::G_ALLOC));
    CHECK(!system.Holds(static_cast<const char*>(blocks[3]) + 32, Tag::G_ALLOC));
    CHECK(!system.Holds(other, Tag::G_ALLOC));

    // blocks given back alone: no longer held, refused a second time, given again for their size, the last first
    CHECK(system.Free(blocks[1]));
    CHECK(system.Free(blocks[500]));
    CHECK(!system.Holds(blocks[500], Tag::G_ALLOC));
    CHECK(!system.Free(blocks[500]));

    const memory::TagStats& stats = system.Stats(Tag::G_ALLOC);
    CHECK_EQUAL(stats.blocks, 998U);
    CHECK_EQUAL(stats.bytes, 63872U);

    void* const again = system.Allocate(100, Tag::G_ALLOC, Fill::ZERO); // the same power of two with its header
    CHECK(again == blocks[500]);
    CHECK(Zero(again, 100));
    CHECK(system.Holds(again, Tag::G_ALLOC));
    CHECK(system.Allocate(48, Tag::G_ALLOC) != blocks[1]); // a smaller power of two
    CHECK(system.Allocate(64, Tag::G_ALLOC) == blocks[1]);
    void* const large = system.Allocate(3'000'000, Tag::G_ALLOC, Fill::ZERO);
    CHECK(large != nullptr && Aligned(large) && Zero(large, 3'000'000) && system.Holds(large, Tag::G_ALLOC));

    system.FreeTag(Tag::G_ALLOC);
    CHECK_EQUAL(stats.blocks, 0U);
    CHECK_EQUAL(stats.bytes, 0U);
    CHECK_EQUAL(stats.allocations, 1004U);
    CHECK_EQUAL(system.Bytes(), 10U); // the other tag's block stays
    CHECK(!system.Holds(blocks[0], Tag::G_ALLOC));
    CHECK(!system.Holds(large, Tag::G_ALLOC));

    void* const next = system.Allocate(16, Tag::G_ALLOC, Fill::ZERO); // the first of a new life, over what was written
    CHECK(next != nullptr && Aligned(next) && Zero(next, 16));
    CHECK_EQUAL(stats.blocks, 1U);
    CHECK(system.Free(next));
    CHECK_EQUAL(stats.blocks, 0U);
    system.FreeTag(Tag::G_ALLOC); // no block left
    CHECK(system.Free(other));
}

void CheckArenas()
{
    memory::System system;
    CHECK(system.Allocate(Arena::LEVEL, 0, Tag::WORLD) != nullptr); // 0 bytes, before anything else

    bool aligned = true;
    for (int i = 0; i < 100000; ++i) {
        void* const bytes = system.Allocate(Arena::LEVEL, 40, Tag::WORLD);
        aligned = aligned && bytes != nullptr && Aligned(bytes);
        std::memset(bytes, 0xEF, 40);
    }

    CHECK(aligned);
    // 48 bytes each once aligned: three blocks of 2 MiB, one more with the gaps of AddressSanitizer's builds
    const std::size_t filled = system.Reserved(Arena::LEVEL);
    CHECK(filled == 3 * memory::ARENA_BLOCK || filled == 4 * memory::ARENA_BLOCK);
    CHECK_EQUAL(system.Stats(Tag::WORLD).bytes, 4'000'000U);
    CHECK_EQUAL(system.Stats(Tag::WORLD).allocations, 100001U);
    CHECK_EQUAL(system.Stats(Tag::WORLD).blocks, 0U);

    // larger than a block: one of its own, the one being filled kept
    void* const large = system.Allocate(Arena::LEVEL, 5'000'000, Tag::WORLD, Fill::ZERO);
    CHECK(large != nullptr && Aligned(large) && Zero(large, 5'000'000));
    const std::size_t apart = system.Reserved(Arena::LEVEL);
    CHECK(apart >= filled + 5'000'000 && apart < filled + 5'000'100);
    CHECK(system.Allocate(Arena::LEVEL, 16, Tag::WORLD) != nullptr);
    CHECK_EQUAL(system.Reserved(Arena::LEVEL), apart);

    // the other arena apart: a large request that the block being filled has no room for takes its own block, a small one
    // the next block
    CHECK(system.Allocate(Arena::RENDERING, 1'900'000, Tag::WORLD) != nullptr); // no block yet: its own
    CHECK(system.Allocate(Arena::RENDERING, 1'900'000 - memory::LARGE_REQUEST, Tag::WORLD) != nullptr);
    CHECK(system.Allocate(Arena::RENDERING, 100, Tag::WORLD) != nullptr);
    CHECK(system.Reserved(Arena::RENDERING) < 3'800'000 + memory::ARENA_BLOCK);

    system.Reset(Arena::RENDERING);
    system.Reset(Arena::LEVEL);
    CHECK_EQUAL(system.Reserved(Arena::LEVEL), memory::ARENA_BLOCK); // one kept for what comes next
    CHECK_EQUAL(system.Stats(Tag::WORLD).bytes, 0U);
    CHECK_EQUAL(system.Bytes(), 0U);

    void* const next = system.Allocate(Arena::LEVEL, 1000, Tag::WORLD, Fill::ZERO); // over what was written
    CHECK(next != nullptr && Zero(next, 1000));
    CHECK_EQUAL(system.Reserved(Arena::LEVEL), memory::ARENA_BLOCK);
}

int purges = 0;

bool PurgeOnce() noexcept
{
    ++purges;
    return purges == 1; // something freed the first time, nothing after
}

memory::System* purged = nullptr;
void* cached = nullptr;

// a purge that frees a block and takes another, while an allocation is in progress
bool PurgeCache() noexcept
{
    if (cached == nullptr) {
        return false;
    }

    const bool freed = purged->Free(cached) && purged->Allocate(Arena::LEVEL, 100, Tag::WORLD) != nullptr;
    cached = nullptr;
    return freed;
}

void CheckPurge()
{
    constexpr std::size_t LARGEST = std::numeric_limits<std::size_t>::max();
    constexpr std::size_t TOO_LARGE = LARGEST / 8; // no machine gives it
    memory::System system;
    system.SetPurge(&PurgeOnce);

    CHECK(Kept(system.Allocate(TOO_LARGE, Tag::TEMP_WORKSPACE)) == nullptr);
    CHECK_EQUAL(purges, 2);
    CHECK_EQUAL(system.Stats(Tag::TEMP_WORKSPACE).allocations, 0U);

    // a size its header or its rounding would overflow: refused at once
    purges = 0;
    CHECK(system.Allocate(LARGEST, Tag::TEMP_WORKSPACE) == nullptr);
    CHECK(system.Allocate(LARGEST / 2, Tag::G_ALLOC) == nullptr);
    CHECK(system.Allocate(Arena::LEVEL, LARGEST, Tag::WORLD) == nullptr);
    CHECK_EQUAL(purges, 0);
    CHECK_EQUAL(system.Reserved(Arena::LEVEL), 0U);

    // an arena's request that fails keeps the block being filled
    CHECK(system.Allocate(Arena::LEVEL, 16, Tag::WORLD) != nullptr);
    CHECK(Kept(system.Allocate(Arena::LEVEL, TOO_LARGE, Tag::WORLD)) == nullptr);
    CHECK(system.Allocate(Arena::LEVEL, 16, Tag::WORLD) != nullptr);
    CHECK_EQUAL(system.Reserved(Arena::LEVEL), memory::ARENA_BLOCK);
    CHECK_EQUAL(system.Stats(Tag::WORLD).bytes, 32U);

    purged = &system;
    cached = Kept(system.Allocate(1000, Tag::IMAGES));
    system.SetPurge(&PurgeCache);
    CHECK(Kept(system.Allocate(TOO_LARGE, Tag::G_ALLOC)) == nullptr);
    CHECK_EQUAL(system.Stats(Tag::IMAGES).bytes, 0U);
    CHECK_EQUAL(system.Stats(Tag::WORLD).bytes, 132U);
    CHECK_EQUAL(system.Bytes(), 132U);
}

void CheckNames()
{
    bool named = true;
    for (int tag = 0; tag < static_cast<int>(memory::TAG_COUNT); ++tag) {
        named = named && !memory::Name(static_cast<Tag>(tag)).empty();
    }

    CHECK(named);
    CHECK(memory::Name(Tag::SMALL) == "SMALL");
    CHECK(memory::Name(Tag::G_ALLOC) == "G_ALLOC");
    CHECK(memory::Name(Tag::WORLD) == "WORLD");
    CHECK(memory::Name(Tag::RENDER_BUFFERS) == "RENDER_BUFFERS");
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
