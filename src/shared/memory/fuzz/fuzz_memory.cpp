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

// The fuzzer of the engines' memory: a sequence of allocations, frees, freed tags and emptied arenas read from the
// input, each allocation filled with a value of its own that must still be there when it is given back. A block given
// twice, or two that overlap, breaks a value; a block given back is no longer held; the figures are checked against the
// fuzzer's own at each step. AddressSanitizer catches a write outside a block, and what the arenas have not given.
//
//     memory_fuzz -max_total_time=120 <corpus folder>

#include <shared/memory/memory.h>
#include <shared/memory/tag.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <span>
#include <vector>

namespace {

using memory::Arena;
using memory::Fill;
using memory::Tag;

enum class Where { ALONE, TOGETHER, LEVEL, RENDERING };

struct Held {
    std::span<std::uint8_t> bytes;
    void* block = nullptr;
    Where where = Where::ALONE;
    std::uint8_t value = 0;
};

void Check(bool condition)
{
    if (!condition) {
        std::abort();
    }
}

bool Intact(const Held& held)
{
    return std::ranges::all_of(held.bytes, [&held](std::uint8_t byte) { return byte == held.value; });
}

// What lies in one place ends together: its values checked, then forgotten
void End(std::vector<Held>& held, Where where)
{
    Check(std::ranges::all_of(held, Intact));
    std::erase_if(held, [where](const Held& one) { return one.where == where; });
}

void Allocate(memory::System& system, std::vector<Held>& held, std::uint8_t step, std::size_t size, std::uint8_t value)
{
    const auto where = static_cast<Where>(step % 4);
    const Fill fill = (step & 4U) != 0 ? Fill::ZERO : Fill::NONE;
    void* block = nullptr;

    switch (where) {
    case Where::ALONE:
        block = system.Allocate(size, Tag::FILESYS, fill);
        break;
    case Where::TOGETHER:
        block = system.Allocate(size, Tag::G_ALLOC, fill);
        break;
    case Where::LEVEL:
        block = system.Allocate(Arena::LEVEL, size, Tag::WORLD, fill);
        break;
    case Where::RENDERING:
        block = system.Allocate(Arena::RENDERING, size, Tag::SHADERS, fill);
        break;
    }

    Check(block != nullptr && std::bit_cast<std::uintptr_t>(block) % memory::ALIGNMENT == 0);
    Check(system.Holds(block, Tag::G_ALLOC) == (where == Where::TOGETHER));
    const std::span<std::uint8_t> bytes(static_cast<std::uint8_t*>(block), size);
    Check(fill == Fill::NONE || std::ranges::all_of(bytes, [](std::uint8_t byte) { return byte == 0; }));
    std::ranges::fill(bytes, value);
    held.push_back({.bytes = bytes, .block = block, .where = where, .value = value});
}

void Free(memory::System& system, std::vector<Held>& held, std::size_t choice)
{
    const auto chosen = held.begin() + static_cast<std::ptrdiff_t>(choice % held.size());
    Check(Intact(*chosen));

    if (chosen->where == Where::ALONE || chosen->where == Where::TOGETHER) {
        Check(system.Free(chosen->block));
        Check(!system.Holds(chosen->block, Tag::G_ALLOC));
        held.erase(chosen);
    }
}

void CheckFigures(const memory::System& system, const std::vector<Held>& held)
{
    std::array<std::size_t, 4> bytes{};
    std::array<std::size_t, 4> blocks{};
    for (const Held& one : held) {
        bytes[static_cast<std::size_t>(one.where)] += one.bytes.size();
        ++blocks[static_cast<std::size_t>(one.where)];
    }

    Check(system.Stats(Tag::FILESYS).bytes == bytes[0] && system.Stats(Tag::FILESYS).blocks == blocks[0]);
    Check(system.Stats(Tag::G_ALLOC).bytes == bytes[1] && system.Stats(Tag::G_ALLOC).blocks == blocks[1]);
    Check(system.Stats(Tag::WORLD).bytes == bytes[2]);
    Check(system.Stats(Tag::SHADERS).bytes == bytes[3]);
    Check(system.Bytes() == bytes[0] + bytes[1] + bytes[2] + bytes[3] && system.Peak() >= system.Bytes());
}

} // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size)
{
    memory::System system;
    std::vector<Held> held;
    std::uint8_t value = 0;
    const std::span<const std::uint8_t> input(data, size);

    // three bytes a step: what to do, then a size (a few of them past an arena's block) or the block chosen
    for (std::size_t i = 0; i + 2 < input.size(); i += 3) {
        const std::uint8_t step = input[i];
        const std::size_t number = (input[i + 1] * std::size_t{256}) + input[i + 2];

        if (step >= 250) {
            switch (step % 3) {
            case 0:
                End(held, Where::TOGETHER);
                system.FreeTag(Tag::G_ALLOC);
                break;
            case 1:
                End(held, Where::LEVEL);
                system.Reset(Arena::LEVEL);
                break;
            default:
                End(held, Where::RENDERING);
                system.Reset(Arena::RENDERING);
                break;
            }
        }
        else if (step < 160) {
            Allocate(system, held, step, step < 8 ? number * 50 : number / 16, ++value);
        }
        else if (!held.empty()) {
            Free(system, held, number);
        }

        CheckFigures(system, held);
    }

    Check(std::ranges::all_of(held, Intact));
    for (const Held& one : held) {
        if (one.where == Where::ALONE) {
            Check(system.Free(one.block));
        }
    }

    return 0;
}
