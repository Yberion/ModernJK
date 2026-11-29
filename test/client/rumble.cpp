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

// The tests of a gamepad's shakes (src/shared/client/rumble.h): none asked, the motors still; one shake until its
// end; two at once, each motor the strongest; more shakes than are kept, the one that ends first lost.
#include "client.h"

#include <check.h>

#include <shared/client/rumble.h>

#include <cstdint>

namespace {

using client_input::Motors;
using client_input::RumbleMix;

constexpr std::int64_t kMs = 1'000'000;

// one shake, then two at once
void TestShakes()
{
    RumbleMix shakes;
    CHECK(shakes.At(0) == Motors{});

    // an explosion's rumble for a second: there until its end, gone at it
    shakes.Add({.low = 0.8F, .high = 0.0F}, 1000 * kMs);
    CHECK(shakes.At(0) == (Motors{.low = 0.8F, .high = 0.0F}));
    CHECK(shakes.At(999 * kMs) == (Motors{.low = 0.8F, .high = 0.0F}));
    CHECK(shakes.At(1000 * kMs) == Motors{});

    // a shot's buzz during it does not cut it, and a weaker rumble does not lower it
    shakes.Add({.low = 0.0F, .high = 0.4F}, 280 * kMs);
    shakes.Add({.low = 0.3F, .high = 0.1F}, 600 * kMs);
    CHECK(shakes.At(250 * kMs) == (Motors{.low = 0.8F, .high = 0.4F}));
    CHECK(shakes.At(500 * kMs) == (Motors{.low = 0.8F, .high = 0.1F}));
    CHECK(shakes.At(700 * kMs) == (Motors{.low = 0.8F, .high = 0.0F}));
}

// more shakes than are kept: the one that ends first is lost, the longest stays
void TestFull()
{
    RumbleMix shakes;
    shakes.Add({.low = 1.0F, .high = 0.0F}, 5000 * kMs);
    shakes.Add({.low = 0.0F, .high = 0.9F}, 10 * kMs);

    for (int shake = 0; shake < 20; ++shake) {
        shakes.Add({.low = 0.1F, .high = 0.2F}, (100 + shake) * kMs);
    }

    CHECK(shakes.At(5 * kMs) == (Motors{.low = 1.0F, .high = 0.2F}));
    CHECK(shakes.At(200 * kMs) == (Motors{.low = 1.0F, .high = 0.0F}));
}

} // namespace

void RunRumbleTests()
{
    TestShakes();
    TestFull();
}
