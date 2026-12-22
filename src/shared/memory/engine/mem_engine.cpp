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

// mem_engine.cpp -- the engine's memory (mem_public.h) over the library (src/shared/memory/memory.h): one System for
// the program, made at its first use, by the main thread; an allocation that fails once the purge (each tree's
// Mem_Purge) has freed what it could prints the tags and stops the program with a fatal error, as the free of what is
// not a block does; the commands zone_stats and zone_details, whose lines the measuring tools read
// (docs/modernization/tools/memory/zone_report.py). The copies of an empty text or of one digit, which most cvars and
// configuration strings hold (a multiplayer server sets 1,700 empty ones at each map), are one shared text each,
// without a block. Each engine compiles it against its own headers.

#include "mem_public.h"

#include <qcommon/qcommon.h>
#include <shared/memory/memory.h>
#include <shared/memory/tag.h>
#include <shared/qcommon/q_fmt.h>
#include <shared/sys/sys_public.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <string_view>

namespace {

constexpr double MEGABYTE = 1024.0 * 1024.0;
constexpr std::array<std::string_view, memory::ARENA_COUNT> ARENA_NAMES = {"LEVEL", "RENDERING"};

// Never destroyed: the destructor of another object of the program, or of a renderer's library still loaded when an
// error ends the program, may free a block after this one's turn would have come
memory::System& Memory()
{
    static auto& system = *new memory::System; // NOLINT(cppcoreguidelines-owning-memory): never destroyed (above)
    return system;
}

// The empty text, then the ten digits, each with its terminating zero
constexpr std::array<std::array<char, 2>, 11> SHORT_TEXTS = {{
    {'\0', '\0'},
    {'0', '\0'},
    {'1', '\0'},
    {'2', '\0'},
    {'3', '\0'},
    {'4', '\0'},
    {'5', '\0'},
    {'6', '\0'},
    {'7', '\0'},
    {'8', '\0'},
    {'9', '\0'},
}};

// The shared text equal to this one, null when there is none
const char* ShortText(std::string_view text)
{
    if (text.empty()) {
        return SHORT_TEXTS.front().data();
    }

    if (text.size() == 1 && text.front() >= '0' && text.front() <= '9') {
        return SHORT_TEXTS[static_cast<std::size_t>(text.front() - '0') + 1].data();
    }

    return nullptr;
}

bool IsShortText(const void* address)
{
    return !std::less<>{}(address, static_cast<const void*>(SHORT_TEXTS.data())) && !std::less<>{}(static_cast<const void*>(&SHORT_TEXTS.back()), address);
}

void ZoneStats()
{
    const memory::System& system = Memory();
    std::size_t blocks = 0;
    for (std::size_t tag = 0; tag < memory::TAG_COUNT; ++tag) {
        blocks += system.Stats(static_cast<memory::Tag>(tag)).blocks;
    }

    Q_Println("The zone is using {} bytes ({:.2f} MB) in {} blocks freed one by one and the arenas", system.Bytes(),
              static_cast<double>(system.Bytes()) / MEGABYTE, blocks);
    Q_Println("The zone peaked at {} bytes ({:.2f} MB)", system.Peak(), static_cast<double>(system.Peak()) / MEGABYTE);
}

// A line per tag that holds bytes or was ever given some, a line per arena, the totals with the clock
void ZoneDetails()
{
    const memory::System& system = Memory();
    std::size_t blocks = 0;
    std::uint64_t allocations = 0;
    for (std::size_t index = 0; index < memory::TAG_COUNT; ++index) {
        const auto tag = static_cast<memory::Tag>(index);
        const memory::TagStats& stats = system.Stats(tag);
        blocks += stats.blocks;
        allocations += stats.allocations;
        if (stats.bytes != 0 || stats.blocks != 0 || stats.allocations != 0) {
            Q_Println("ZONETAG {} bytes={} blocks={} calls={}", memory::Name(tag), stats.bytes, stats.blocks, stats.allocations);
        }
    }

    for (std::size_t index = 0; index < memory::ARENA_COUNT; ++index) {
        Q_Println("ZONEARENA {} reserved={}", ARENA_NAMES[index], system.Reserved(static_cast<memory::Arena>(index)));
    }

    Q_Println("ZONESTATS bytes={} blocks={} peak={} calls={} msec={}", system.Bytes(), blocks, system.Peak(), allocations, Sys_Milliseconds());
    ZoneStats();
}

[[noreturn]] void Failed(std::size_t size, memory::Tag tag)
{
    ZoneDetails();
    Q_Error(errorParm_t::ERR_FATAL, "Mem_Allocate: failed to allocate {} bytes ({})", size, memory::Name(tag));
}

} // namespace

void* Mem_Allocate(std::size_t size, memory::Tag tag, memory::Fill fill)
{
    void* const block = Memory().Allocate(size, tag, fill);
    if (block == nullptr) {
        Failed(size, tag);
    }

    return block;
}

void Mem_Free(void* block)
{
    if (!IsShortText(block) && !Memory().Free(block)) {
        Q_Error(errorParm_t::ERR_FATAL, "Mem_Free: {} is not a block in use (freed twice, or not from Mem_Allocate)", block);
    }
}

void Mem_FreeTag(memory::Tag tag)
{
    Memory().FreeTag(tag);
}

bool Mem_Holds(const void* address, memory::Tag tag)
{
    return Memory().Holds(address, tag);
}

void* Mem_Allocate(memory::Arena arena, std::size_t size, memory::Tag tag, memory::Fill fill)
{
    void* const bytes = Memory().Allocate(arena, size, tag, fill);
    if (bytes == nullptr) {
        Failed(size, tag);
    }

    return bytes;
}

std::size_t Mem_TagBytes(memory::Tag tag)
{
    return Memory().Stats(tag).bytes;
}

char* Mem_CopyString(const char* text)
{
    const std::string_view view(text);
    if (const char* const shared = ShortText(view); shared != nullptr) {
        return const_cast<char*>(shared); // NOLINT(cppcoreguidelines-pro-type-const-cast): a copy is never written over (mem_public.h)
    }

    const std::span<char> copy(static_cast<char*>(Mem_Allocate(view.size() + 1, memory::Tag::SMALL)), view.size() + 1);
    std::ranges::copy(view, copy.begin());
    copy.back() = '\0';
    return copy.data();
}

void Mem_Reset(memory::Arena arena)
{
    Memory().Reset(arena);
}

void Mem_Init()
{
    Memory().SetPurge(Mem_Purge);
    Cmd_AddCommand("zone_stats", ZoneStats, "Prints the memory in use and its peak");
    Cmd_AddCommand("zone_details", ZoneDetails, "Prints the memory in use per tag and per arena");
}

void Mem_Shutdown()
{
    Cmd_RemoveCommand("zone_stats");
    Cmd_RemoveCommand("zone_details");
}
