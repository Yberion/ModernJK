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

// reader.h -- the Ghoul2 fuzzers' input, read in order: bytes, words, floats within a range or any float the input
// gives (huge, infinite, not a number, a denormal), zeros once it is used up

#pragma once

#include <shared/qcommon/q_bone.h>

#include <fmt/format.h>

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <span>

namespace ghoul2::fuzz {

class Reader {
public:
    explicit Reader(std::span<const std::uint8_t> input) noexcept : input_(input) {}

    [[nodiscard]] bool Done() const noexcept { return next_ >= input_.size(); }

    [[nodiscard]] std::uint8_t Byte() noexcept { return next_ < input_.size() ? input_[next_++] : 0; }

    [[nodiscard]] std::uint32_t Word() noexcept
    {
        std::uint32_t word = 0;
        for (int i = 0; i < 4; i++) {
            word = (word << 8U) | Byte();
        }
        return word;
    }

    // any float, its bits from the input
    [[nodiscard]] float AnyFloat() noexcept { return std::bit_cast<float>(Word()); }

    // within [low, high], or any float when any is true
    [[nodiscard]] float Within(float low, float high, bool any) noexcept
    {
        if (any) {
            return AnyFloat();
        }
        return low + ((high - low) * (static_cast<float>(Word()) / 4294967295.0f));
    }

    // within [low, high], or any int when any is true
    [[nodiscard]] int IntWithin(int low, int high, bool any) noexcept
    {
        if (any) {
            return std::bit_cast<int>(Word());
        }
        return low + static_cast<int>(Word() % static_cast<std::uint32_t>(high - low + 1));
    }

    // a 3 by 4 matrix, each float within [-range, range] or any float
    [[nodiscard]] mdxaBone_t Matrix(float range, bool any) noexcept
    {
        mdxaBone_t m{};
        for (auto& row : m.matrix) {
            for (float& v : row) {
                v = Within(-range, range, any);
            }
        }
        return m;
    }

private:
    std::span<const std::uint8_t> input_;
    std::size_t next_ = 0;
};

// a property a fuzzer checks broken: told, then the run stopped, so that libFuzzer keeps the input
[[noreturn]] inline void Fail(const char* what)
{
    fmt::println(stderr, "{}", what);
    std::abort();
}

} // namespace ghoul2::fuzz
