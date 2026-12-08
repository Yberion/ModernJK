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

// rumble.cpp -- the shakes the game asks of a gamepad (rumble.h): a few of them kept, the strongest run.
#include "rumble.h"

#include <algorithm>
#include <cstdint>

namespace client_input {

// The shake that ends first is the one to lose: it has ended, or it is the closest to its end.
void RumbleMix::Add(Motors strength, std::int64_t end) noexcept
{
    *std::ranges::min_element(shakes_, {}, &Shake::end) = {.strength = strength, .end = end};
}

// The strongest of each motor among the shakes still running.
Motors RumbleMix::At(std::int64_t now) const noexcept
{
    Motors motors;

    for (const Shake& shake : shakes_) {
        if (shake.end > now) {
            motors.low = std::max(motors.low, shake.strength.low);
            motors.high = std::max(motors.high, shake.strength.high);
        }
    }

    return motors;
}

} // namespace client_input
