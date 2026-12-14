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

// The engines' memory (memory.h), on the C++ allocation functions (::operator new without exceptions, aligned to 16
// bytes on the three compilers' 64-bit targets): a block freed alone carries a 16-byte header, its size and its tag,
// which Free reads to keep the tag's figures; a block of a tag freed together has two more links in front of its
// header, the tag's blocks in a list that FreeTag walks; an arena takes blocks of ARENA_BLOCK bytes, each linked to the
// one before by its first 16 bytes, hands out their bytes in order, and gives them all back at its reset.

#include "memory.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstring>
#include <limits>
#include <new>
#include <span>
#include <string_view>
#include <thread>
#include <utility>

namespace memory {

namespace {

// In front of each block freed alone, copied in and out with memcpy
struct alignas(ALIGNMENT) Header {
    std::size_t size = 0;
    Tag tag = Tag::SMALL;
};
static_assert(sizeof(Header) == ALIGNMENT, "a block's header keeps the block aligned");
static_assert(__STDCPP_DEFAULT_NEW_ALIGNMENT__ >= ALIGNMENT, "the allocation functions align to 16 bytes");

// In front of the header of a block of a tag freed together: its neighbours in the tag's list
struct Links {
    std::byte* previous = nullptr;
    std::byte* next = nullptr;
};
static_assert(sizeof(Links) == ALIGNMENT, "a block's links keep the block aligned");

Links ReadLinks(const std::byte* start) noexcept
{
    Links links;
    std::memcpy(&links, start, sizeof(links));
    return links;
}

void WriteLinks(std::byte* start, const Links& links) noexcept
{
    std::memcpy(start, &links, sizeof(links));
}

// The bytes in front of a block of the tag
constexpr std::size_t Front(Tag tag) noexcept
{
    return FreedTogether(tag) ? sizeof(Links) + sizeof(Header) : sizeof(Header);
}

constexpr std::array<std::string_view, TAG_COUNT> NAMES = {
    "SMALL",     "FILESYS",       "LISTFILES", "CLIPBOARD", "EVENT",      "CLIENTS",       "DOWNLOAD", "GENERAL",        "VM",
    "BOTLIB",    "ICARUS",        "TEXTPOOL",  "GP2",       "G_ALLOC",    "BSP_DISKIMAGE", "IMAGE_T",  "MODEL_MD3",      "MODEL_GLM",
    "MODEL_GLA", "ANIMATION_CFG", "GHOUL2",    "GRIDMESH",  "POINTCACHE", "AUTOMAP",       "NEWDEL",   "TEMP_WORKSPACE", "HUNK",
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

} // namespace

std::string_view Name(Tag tag) noexcept
{
    return tag < Tag::COUNT ? NAMES[Index(tag)] : std::string_view("?");
}

System::System() noexcept : owner_(std::this_thread::get_id()) {}

System::~System()
{
    for (const Arena arena : {Arena::LEVEL, Arena::RENDERER}) {
        Reset(arena);
    }

    for (std::size_t tag = 0; tag < TAG_COUNT; ++tag) {
        if (lists_[tag] != nullptr) {
            FreeList(static_cast<Tag>(tag));
        }
    }
}

void* System::Allocate(std::size_t size, Tag tag, Fill fill) noexcept
{
    assert(OnOwnerThread());
    assert(tag < Tag::COUNT);

    const std::size_t front = Front(tag);
    if (size > std::numeric_limits<std::size_t>::max() - front) {
        return nullptr;
    }

    const std::size_t total = front + size;
    auto* const start = static_cast<std::byte*>(Take(total, fill));
    if (start == nullptr) {
        return nullptr;
    }

    const std::span<std::byte> block(start, total);
    if (FreedTogether(tag)) { // at the head of the tag's list
        std::byte*& last = lists_[Index(tag)];
        WriteLinks(start, Links{.previous = nullptr, .next = last});
        if (last != nullptr) {
            Links links = ReadLinks(last);
            links.previous = start;
            WriteLinks(last, links);
        }
        last = start;
    }

    const Header header{.size = size, .tag = tag};
    std::memcpy(block.subspan(front - sizeof(Header)).data(), &header, sizeof(header));
    Add(tag, size);
    ++stats_[Index(tag)].blocks;
    return block.subspan(front).data();
}

void System::Free(void* block) noexcept
{
    assert(OnOwnerThread());

    if (block == nullptr) {
        return;
    }

    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic): the header lies in front of the block it describes
    std::byte* start = static_cast<std::byte*>(block) - sizeof(Header);
    Header header;
    std::memcpy(&header, start, sizeof(header));

    TagStats& stats = stats_[Index(header.tag)];
    stats.bytes -= header.size;
    --stats.blocks;
    bytes_ -= header.size;

    if (FreedTogether(header.tag)) {
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic): the links lie in front of the header
        start -= sizeof(Links);
        Unlink(header.tag, start);
    }

    ::operator delete(start);
}

void System::FreeTag(Tag tag) noexcept
{
    assert(OnOwnerThread());
    assert(FreedTogether(tag));

    FreeList(tag);

    TagStats& stats = stats_[Index(tag)];
    bytes_ -= stats.bytes;
    stats.bytes = 0;
    stats.blocks = 0;
}

void* System::Allocate(Arena arena, std::size_t size, Tag tag, Fill fill) noexcept
{
    assert(OnOwnerThread());
    assert(arena < Arena::COUNT && tag < Tag::COUNT);

    if (size > std::numeric_limits<std::size_t>::max() - LINK_SIZE - ALIGNMENT) {
        return nullptr;
    }

    LinearArena& linear = arenas_[Index(arena)];
    const std::size_t rounded = RoundUp(size);
    std::span<std::byte> bytes;

    if (rounded > ARENA_BLOCK - LINK_SIZE) { // a block of its own, the one being filled kept
        bytes = NewBlock(linear, LINK_SIZE + rounded);
        if (bytes.empty()) {
            return nullptr;
        }
    }
    else {
        if (rounded > linear.current.size() - linear.used) { // the rest of the block left unused
            linear.current = NewBlock(linear, ARENA_BLOCK);
            linear.used = 0;
            if (linear.current.empty()) {
                return nullptr;
            }
        }

        bytes = linear.current.subspan(linear.used, rounded);
        linear.used += rounded;
    }

    if (fill == Fill::ZERO) {
        std::ranges::fill(bytes.first(size), std::byte{0});
    }

    linear.bytes[Index(tag)] += size;
    Add(tag, size);
    return bytes.data();
}

void System::Reset(Arena arena) noexcept
{
    assert(OnOwnerThread());

    LinearArena& linear = arenas_[Index(arena)];
    for (std::byte* block = linear.last; block != nullptr;) {
        std::array<std::byte, sizeof(std::byte*)> link{};
        std::ranges::copy(std::span<const std::byte>(block, link.size()), link.begin());
        ::operator delete(block);
        block = std::bit_cast<std::byte*>(link);
    }

    for (std::size_t tag = 0; tag < TAG_COUNT; ++tag) {
        stats_[tag].bytes -= linear.bytes[tag];
        bytes_ -= linear.bytes[tag];
    }

    linear = LinearArena{};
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

void* System::Take(std::size_t size, Fill fill) noexcept
{
    while (true) {
        void* const block = ::operator new(size, std::nothrow);
        if (block != nullptr) {
            if (fill == Fill::ZERO) {
                std::ranges::fill(std::span<std::byte>(static_cast<std::byte*>(block), size), std::byte{0});
            }

            return block;
        }

        if (purge_ == nullptr || !purge_()) {
            return nullptr;
        }
    }
}

void System::Unlink(Tag tag, std::byte* start) noexcept
{
    const Links links = ReadLinks(start);
    if (links.previous != nullptr) {
        Links previous = ReadLinks(links.previous);
        previous.next = links.next;
        WriteLinks(links.previous, previous);
    }
    else {
        lists_[Index(tag)] = links.next;
    }

    if (links.next != nullptr) {
        Links next = ReadLinks(links.next);
        next.previous = links.previous;
        WriteLinks(links.next, next);
    }
}

void System::FreeList(Tag tag) noexcept
{
    std::byte*& last = lists_[Index(tag)];
    for (std::byte* start = last; start != nullptr;) {
        std::byte* const next = ReadLinks(start).next;
        ::operator delete(start);
        start = next;
    }

    last = nullptr;
}

std::span<std::byte> System::NewBlock(LinearArena& arena, std::size_t size) noexcept
{
    auto* const start = static_cast<std::byte*>(Take(size, Fill::NONE));
    if (start == nullptr) {
        return {};
    }

    const std::span<std::byte> block(start, size);
    std::ranges::copy(std::bit_cast<std::array<std::byte, sizeof(std::byte*)>>(arena.last), block.begin());
    arena.last = start;
    arena.reserved += size;
    return block.subspan(LINK_SIZE);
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
