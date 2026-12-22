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

// The engines' memory (memory.h). In front of each block freed alone or with its tag lies a 16-byte header: its size, its
// tag, and a mark that says it is in use, which Free and Holds read. An arena takes blocks of ARENA_BLOCK bytes, each
// starting with a link to the one before, and hands out their bytes in order. The blocks of a tag freed together lie in
// an arena of their own, their sizes rounded up to a power of two: one given back is the next given for its size, and the
// address of any of them is within a few blocks of 2 MiB, so that Holds reads no memory but this system's.
//
// The blocks come from std::malloc and std::calloc, not from operator new: std::calloc takes a large zeroed block as the
// system gives it, without writing it, so that its pages take no memory before their owner writes them (the server's
// clients: 0.9 MB for each slot nobody uses).
//
// In a build with AddressSanitizer, what an arena has not given, or has taken back, is marked as such, with a gap behind
// each allocation: a read or a write there is reported as one past an ordinary block.

#include "memory.h"
#include "tag.h"

#include <sanitizer/asan_interface.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <span>
#include <string_view>
#include <thread>
#include <utility>

namespace memory {

namespace {

#ifdef __SANITIZE_ADDRESS__
constexpr std::size_t GAP = ALIGNMENT;
#elifdef __has_feature
#if __has_feature(address_sanitizer)
constexpr std::size_t GAP = ALIGNMENT;
#else
constexpr std::size_t GAP = 0;
#endif
#else
constexpr std::size_t GAP = 0;
#endif

// More than any request: what is added to a size (a header, a link, a gap, its rounding to a power of two) cannot overflow
constexpr std::size_t LARGEST = std::numeric_limits<std::size_t>::max() / 4;

// What the last bytes of a header hold
enum class Mark : std::uint32_t { IN_USE = 0x21436587, GIVEN_BACK = 0x45455246 };

// In front of each block, copied in and out with memcpy
struct alignas(ALIGNMENT) Header {
    std::size_t size = 0;
    Tag tag = Tag::SMALL;
    Mark mark = Mark::IN_USE;
};
static_assert(sizeof(Header) == ALIGNMENT, "a block's header keeps the block aligned");

// At the start of an arena's block: the block taken before it, its own size and the bytes given from it once another is
// filled in its place, this link included in both
struct Link {
    std::byte* previous = nullptr;
    std::size_t size = 0;
    std::size_t used = 0;
};
constexpr std::size_t LINK_SIZE = 2 * ALIGNMENT; // what follows it aligned
static_assert(sizeof(Link) <= LINK_SIZE);

// In a block freed together and given back, behind its header: the next one of its size given back
struct Next {
    std::byte* start = nullptr;
};

template <typename T> T Read(const std::byte* from) noexcept
{
    T value;
    std::memcpy(&value, from, sizeof(value));
    return value;
}

template <typename T> void Write(std::byte* to, const T& value) noexcept
{
    std::memcpy(to, &value, sizeof(value));
}

// The header in front of a block
std::byte* HeaderOf(std::byte* block) noexcept
{
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic): the header lies in front of the block it describes
    return block - sizeof(Header);
}

// The power of two a block freed together takes, its header included; the least has room behind the header for the address
// of the next one given back
constexpr std::size_t PowerOf(std::size_t total) noexcept
{
    constexpr std::size_t SMALLEST = sizeof(Header) + ALIGNMENT;
    return static_cast<std::size_t>(std::bit_width(std::max(total, SMALLEST) - 1));
}

constexpr std::array<std::string_view, TAG_COUNT> NAMES = {
    "SMALL",     "FILESYS",        "LISTFILES",  "CLIPBOARD",     "EVENT",  "CLIENTS",  "DOWNLOAD",       "GENERAL",
    "VM",        "BOTS",           "BOTS_LEVEL", "ICARUS",        "PARSER", "G_ALLOC",  "MAP_FILE",       "IMAGES",
    "MODEL_MD3", "MODEL_GLM",      "MODEL_GLA",  "ANIMATION_CFG", "GHOUL2", "GRIDMESH", "WEATHER",        "AUTOMAP",
    "LOOPBACK",  "TEMP_WORKSPACE", "WORLD",      "SHADERS",       "SKINS",  "MODELS",   "RENDER_BUFFERS",
};
static_assert(std::ranges::none_of(NAMES, [](std::string_view name) { return name.empty(); }), "a name for every tag");

constexpr std::size_t Index(Tag tag) noexcept
{
    return static_cast<std::size_t>(std::to_underlying(tag));
}

constexpr std::size_t Index(Arena arena) noexcept
{
    return static_cast<std::size_t>(std::to_underlying(arena));
}

constexpr std::size_t RoundUp(std::size_t size) noexcept
{
    return (size + ALIGNMENT - 1) & ~(ALIGNMENT - 1);
}

// Given back to the C library, whose blocks they are
void Give(std::byte* block) noexcept
{
    std::free(block); // NOLINT(cppcoreguidelines-no-malloc,cppcoreguidelines-owning-memory): the allocator itself (above)
}

} // namespace

std::string_view Name(Tag tag) noexcept
{
    return tag < Tag::COUNT ? NAMES[Index(tag)] : std::string_view("?");
}

System::System() noexcept : owner_(std::this_thread::get_id()) {}

System::~System()
{
    for (LinearArena& arena : arenas_) {
        Empty(arena);
        ASAN_UNPOISON_MEMORY_REGION(arena.last, arena.reserved);
        Give(arena.last);
    }

    Empty(together_);
    ASAN_UNPOISON_MEMORY_REGION(together_.last, together_.reserved);
    Give(together_.last);
}

void* System::Allocate(std::size_t size, Tag tag, Fill fill) noexcept
{
    assert(OnOwnerThread());
    assert(tag < Tag::COUNT);

    if (size > LARGEST) {
        return nullptr;
    }

    const std::size_t total = sizeof(Header) + size;
    std::byte* const start = FreedTogether(tag) ? TakeTogether(total, fill) : Take(total, fill);
    if (start == nullptr) {
        return nullptr;
    }

    Write(start, Header{.size = size, .tag = tag, .mark = Mark::IN_USE});
    Add(tag, size);
    ++stats_[Index(tag)].blocks;
    return std::span(start, total).subspan(sizeof(Header)).data();
}

bool System::Free(void* block) noexcept
{
    assert(OnOwnerThread());

    if (block == nullptr) {
        return true;
    }

    std::byte* const start = HeaderOf(static_cast<std::byte*>(block));
    auto header = Read<Header>(start);
    if (header.mark != Mark::IN_USE) {
        return false;
    }

    assert(header.tag < Tag::COUNT);
    TagStats& stats = stats_[Index(header.tag)];
    stats.bytes -= header.size;
    --stats.blocks;
    bytes_ -= header.size;

    header.mark = Mark::GIVEN_BACK;
    Write(start, header);

    if (FreedTogether(header.tag)) { // at the head of the blocks of its size given back
        const std::size_t power = PowerOf(sizeof(Header) + header.size);
        ASAN_UNPOISON_MEMORY_REGION(block, sizeof(Next)); // a block may be smaller
        Write(static_cast<std::byte*>(block), Next{.start = free_[power]});
        free_[power] = start;
        ASAN_POISON_MEMORY_REGION(block, (std::size_t{1} << power) - sizeof(Header));
        return true;
    }

    std::atomic_signal_fence(std::memory_order_seq_cst); // the mark written, though nothing of this block is read again
    Give(start);
    return true;
}

void System::FreeTag(Tag tag) noexcept
{
    assert(OnOwnerThread());
    assert(FreedTogether(tag));

    TagStats& stats = stats_[Index(tag)];
    bytes_ -= stats.bytes;
    stats.bytes = 0;
    stats.blocks = 0;
    free_.fill(nullptr);
    Empty(together_);
}

bool System::Holds(const void* address, Tag tag) const noexcept
{
    const auto at = std::bit_cast<std::uintptr_t>(address);

    for (std::byte* block = together_.last; block != nullptr;) {
        const auto link = Read<Link>(block);
        const auto start = std::bit_cast<std::uintptr_t>(block);
        const std::size_t end = block == together_.current.data() ? together_.used : link.used;

        if (at >= start + LINK_SIZE + sizeof(Header) && at < start + end && at % ALIGNMENT == 0) {
            const auto header = Read<Header>(std::span<const std::byte>(block, end).subspan(at - start - sizeof(Header)).data());
            return header.mark == Mark::IN_USE && header.tag == tag;
        }

        block = link.previous;
    }

    return false;
}

void* System::Allocate(Arena arena, std::size_t size, Tag tag, Fill fill) noexcept
{
    assert(OnOwnerThread());
    assert(arena < Arena::COUNT && tag < Tag::COUNT);
    assert(!FreedTogether(tag)); // FreeTag gives back every byte of such a tag, the arena would give its own again

    LinearArena& linear = arenas_[Index(arena)];
    std::byte* const bytes = size > LARGEST ? nullptr : Cut(linear, size, fill);
    if (bytes != nullptr) {
        linear.bytes[Index(tag)] += size;
        Add(tag, size);
    }

    return bytes;
}

void System::Reset(Arena arena) noexcept
{
    assert(OnOwnerThread());

    LinearArena& linear = arenas_[Index(arena)];
    for (std::size_t tag = 0; tag < TAG_COUNT; ++tag) {
        stats_[tag].bytes -= linear.bytes[tag];
        bytes_ -= linear.bytes[tag];
    }

    Empty(linear);
}

void System::SetPurge(Purge purge) noexcept
{
    purge_ = purge;
}

const TagStats& System::Stats(Tag tag) const noexcept
{
    return stats_[Index(tag)];
}

std::size_t System::Bytes() const noexcept
{
    return bytes_;
}

std::size_t System::Peak() const noexcept
{
    return peak_;
}

std::size_t System::Reserved(Arena arena) const noexcept
{
    return arenas_[Index(arena)].reserved;
}

std::byte* System::Take(std::size_t size, Fill fill) noexcept
{
    while (true) {
        // NOLINTNEXTLINE(cppcoreguidelines-no-malloc,cppcoreguidelines-owning-memory): the allocator itself (above)
        auto* const block = static_cast<std::byte*>(fill == Fill::ZERO ? std::calloc(1, size) : std::malloc(size));
        if (block != nullptr) {
            assert(std::bit_cast<std::uintptr_t>(block) % ALIGNMENT == 0); // as each 64-bit C library aligns its blocks
            return block;
        }

        if (purge_ == nullptr || !purge_()) {
            return nullptr;
        }
    }
}

// A block of a tag freed together, header included: one given back of the same power of two, or the next bytes
std::byte* System::TakeTogether(std::size_t size, Fill fill) noexcept
{
    const std::size_t power = PowerOf(size);
    const std::size_t rounded = std::size_t{1} << power;
    std::byte* start = free_[power];

    if (start != nullptr) {
        const std::byte* const next = std::span(start, rounded).subspan(sizeof(Header)).data();
        ASAN_UNPOISON_MEMORY_REGION(next, sizeof(Next));
        free_[power] = Read<Next>(next).start;
    }
    else {
        start = Cut(together_, rounded, Fill::NONE);
        if (start == nullptr) {
            return nullptr;
        }
    }

    ASAN_POISON_MEMORY_REGION(start, rounded);
    ASAN_UNPOISON_MEMORY_REGION(start, size);
    if (fill == Fill::ZERO) {
        std::ranges::fill(std::span(start, size), std::byte{0});
    }

    return start;
}

// The next bytes of an arena, or a block of their own
std::byte* System::Cut(LinearArena& arena, std::size_t size, Fill fill) noexcept
{
    const std::size_t rounded = RoundUp(std::max(size, std::size_t{1})) + GAP; // 0 bytes have an address of their own too

    if (rounded > arena.current.size() - arena.used) {
        if (rounded > LARGE_REQUEST) {
            const std::span<std::byte> own = NewBlock(arena, LINK_SIZE + rounded, fill);
            if (own.empty()) {
                return nullptr;
            }

            std::byte* const bytes = own.subspan(LINK_SIZE).data();
            ASAN_UNPOISON_MEMORY_REGION(bytes, size);
            return bytes;
        }

        const std::span<std::byte> block = NewBlock(arena, ARENA_BLOCK, Fill::NONE);
        if (block.empty()) {
            return nullptr;
        }

        if (!arena.current.empty()) { // left behind, its last bytes never given
            auto link = Read<Link>(arena.current.data());
            link.used = arena.used;
            Write(arena.current.data(), link);
        }

        arena.current = block;
        arena.used = LINK_SIZE;
    }

    const std::span<std::byte> bytes = arena.current.subspan(arena.used, rounded).first(size);
    arena.used += rounded;
    ASAN_UNPOISON_MEMORY_REGION(bytes.data(), bytes.size());
    if (fill == Fill::ZERO) {
        std::ranges::fill(bytes, std::byte{0});
    }

    return bytes.data();
}

// A block more for an arena, its link written
std::span<std::byte> System::NewBlock(LinearArena& arena, std::size_t size, Fill fill) noexcept
{
    std::byte* const start = Take(size, fill);
    if (start == nullptr) {
        return {};
    }

    Write(start, Link{.previous = arena.last, .size = size, .used = size});
    arena.last = start;
    arena.reserved += size;
    const std::span<std::byte> block(start, size);
    ASAN_POISON_MEMORY_REGION(block.subspan(LINK_SIZE).data(), size - LINK_SIZE);
    return block;
}

// An arena's blocks given back but one of ARENA_BLOCK bytes, the next to be filled
void System::Empty(LinearArena& arena) noexcept
{
    std::byte* kept = nullptr;

    for (std::byte* block = arena.last; block != nullptr;) {
        const auto link = Read<Link>(block);
        if (kept == nullptr && link.size == ARENA_BLOCK) {
            kept = block;
        }
        else {
            ASAN_UNPOISON_MEMORY_REGION(block, link.size);
            Give(block);
        }

        block = link.previous;
    }

    arena = LinearArena{};
    if (kept != nullptr) {
        Write(kept, Link{.previous = nullptr, .size = ARENA_BLOCK, .used = ARENA_BLOCK});
        arena.last = kept;
        arena.reserved = ARENA_BLOCK;
        arena.current = std::span(kept, ARENA_BLOCK);
        arena.used = LINK_SIZE;
        ASAN_POISON_MEMORY_REGION(arena.current.subspan(LINK_SIZE).data(), ARENA_BLOCK - LINK_SIZE);
    }
}

void System::Add(Tag tag, std::size_t bytes) noexcept
{
    TagStats& stats = stats_[Index(tag)];
    stats.bytes += bytes;
    ++stats.allocations;
    bytes_ += bytes;
    peak_ = std::max(peak_, bytes_);
}

bool System::OnOwnerThread() const noexcept
{
    return std::this_thread::get_id() == owner_;
}

} // namespace memory
