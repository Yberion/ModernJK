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

// stick.cpp -- a gamepad's stick as the game reads it (stick.h): the scaled radial dead zone and the response curve.
// Its square root is LLVM libc's, as in the project's other libraries that need no engine.
#include "stick.h"

#include <shared/libc_common.h>
#include <src/__support/FPUtil/sqrt.h>

#include <algorithm>

namespace client_input {

namespace {

// the widest inner dead zone taken, and the least the outer one is above it
constexpr float kWidestInner = 0.9F;
constexpr float kLeastBand = 0.01F;
// a command's movement at its end
constexpr float kCommandEnd = 127.0F;

// A stick's length.
float Length(Stick stick) noexcept
{
    return LIBC_NAMESPACE::fputil::sqrt<float>((stick.x * stick.x) + (stick.y * stick.y));
}

} // namespace

// The scaled radial dead zone: the length is cut, then stretched over what is left, so the stick starts from 0 at the
// zone's edge instead of jumping to the zone's size.
Stick DeadZone(Stick raw, DeadZones zones) noexcept
{
    const float from = std::clamp(zones.inner, 0.0F, kWidestInner);
    const float to = std::max(zones.outer, from + kLeastBand);
    const float length = Length(raw);

    if (length <= from) {
        return {};
    }

    const float scale = std::min((length - from) / (to - from), 1.0F) / length;
    return {.x = raw.x * scale, .y = raw.y * scale};
}

// The length to its power is the stick times the length to one power less.
Stick Respond(Stick stick, StickCurve curve) noexcept
{
    const float length = Length(stick);

    if (length == 0.0F) {
        return {};
    }

    const float capped = std::min(length, 1.0F);
    float scale = capped / length;

    if (curve != StickCurve::Linear) {
        scale *= capped;
    }

    if (curve == StickCurve::Cubic) {
        scale *= capped;
    }

    return {.x = stick.x * scale, .y = stick.y * scale};
}

// The longer axis takes the stick's whole length, with its own sign.
Stick SnapToAxes(Stick stick, float share) noexcept
{
    const float wide = std::max(stick.x, -stick.x);
    const float tall = std::max(stick.y, -stick.y);
    const float length = Length(stick);

    if (tall <= wide * share) {
        return {.x = stick.x < 0.0F ? -length : length, .y = 0.0F};
    }

    if (wide <= tall * share) {
        return {.x = 0.0F, .y = stick.y < 0.0F ? -length : length};
    }

    return stick;
}

// The stick's length over its longest axis is what stretches a circle to its square.
Stick ToSquare(Stick stick) noexcept
{
    const float longest = std::max({stick.x, -stick.x, stick.y, -stick.y});

    if (longest == 0.0F) {
        return {};
    }

    const float scale = Length(stick) / longest;
    return {.x = stick.x * scale, .y = stick.y * scale};
}

// Rounded away from zero at the half, then kept in a command's range.
int CommandMove(float axis) noexcept
{
    const float scaled = std::clamp(axis, -1.0F, 1.0F) * kCommandEnd;
    return static_cast<int>(scaled < 0.0F ? scaled - 0.5F : scaled + 0.5F);
}

// Two thresholds: the higher one to press, the lower one to release.
bool HeldPast(float value, bool held, Thresholds thresholds) noexcept
{
    return value >= (held ? thresholds.release : thresholds.press);
}

} // namespace client_input
