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

// rumble.h -- the shakes the game asks of a gamepad, the same in the three games (rumble.cpp). A gamepad's motors take
// one strength at a time, and a new one replaces the one before: the shakes still running are kept here, and the
// motors run the strongest of them, each motor apart, so that a shot's short buzz does not cut an explosion's long
// rumble.
// Example: an explosion shakes for a second, a shot fired 200 ms later buzzes for 80 ms:
//     shakes.Add({.low = 0.8F, .high = 0.0F}, now + 1'000'000'000);
//     shakes.Add({.low = 0.0F, .high = 0.4F}, now + 280'000'000);
//     shakes.At(now + 250'000'000); // low 0.8, high 0.4
//     shakes.At(now + 500'000'000); // low 0.8, high 0
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace client_input {

// The strength of a gamepad's two motors, each from 0, still, to 1: the heavy one (a low rumble) and the light one (a
// high buzz).
struct Motors {
    float low = 0.0F;
    float high = 0.0F;

    friend bool operator==(const Motors&, const Motors&) = default;
};

// The shakes that have not ended.
class RumbleMix {
public:
    // A shake that lasts until a time, in nanoseconds on the client's clock. It takes the place of the shake that ends
    // first, one that has ended when there is one.
    void Add(Motors strength, std::int64_t end) noexcept;

    // The motors at a time: each the strongest of the shakes that end after it.
    [[nodiscard]] Motors At(std::int64_t now) const noexcept;

private:
    struct Shake {
        Motors strength;
        std::int64_t end = 0;
    };

    // more shakes at once than the game asks: its sources are few and their shakes short
    static constexpr std::size_t kShakes = 8;
    std::array<Shake, kShakes> shakes_{};
};

} // namespace client_input
