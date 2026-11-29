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

// stick.h -- a gamepad's stick as the game reads it, the same in the three games (stick.cpp): the dead zone around its
// centre, where a stick at rest never sits exactly, and the curve that gives fine moves near the centre. Both work on
// the stick's length, so no direction is favoured, and neither depends on time: the same place of the stick gives the
// same result.
// Example: a stick pushed a quarter of the way to the right, with a dead zone of 0.15 and the quadratic curve:
//     const client_input::Stick read = client_input::DeadZone({.x = 0.25F, .y = 0.0F}, {.inner = 0.15F, .outer = 0.95F}); // x 0.125
//     const client_input::Stick look = client_input::Respond(read, client_input::StickCurve::Quadratic); // x 0.0156
#pragma once

namespace client_input {

// A stick's place: each axis from -1 to 1, to the right and down.
struct Stick {
    float x = 0.0F;
    float y = 0.0F;
};

// How a stick's length becomes a speed: as it is, squared or cubed. The higher ones give a slower start and the same
// full speed.
enum class StickCurve { Linear, Quadratic, Cubic };

// A stick's two dead zones, as lengths: the inner one around its centre, where a stick at rest never sits exactly,
// and the outer one from which it counts as pushed fully, short of its end, which a worn stick no longer reaches.
struct DeadZones {
    float inner = 0.0F;
    float outer = 1.0F;
};

// The stick without its dead zones: nothing while its length is at most the inner one, its full length of 1 from
// the outer one on, and in between the length from 0 to 1, in the stick's own direction. The inner one is taken
// between 0 and 0.9, the outer one above it.
[[nodiscard]] Stick DeadZone(Stick raw, DeadZones zones) noexcept;

// The stick with its length under a curve, in its own direction; a length above 1 is taken as 1.
[[nodiscard]] Stick Respond(Stick stick, StickCurve curve) noexcept;

// The stick taken onto an axis when it is close to it, its length kept: its shorter axis is dropped while it is at
// most a share of the longer one (0.27 is 15 degrees either side of the axis). The game chooses some moves by the
// movement's axes alone (a saber's level slash asks for a movement to the side and none forward), which a thumb
// never gives exactly.
[[nodiscard]] Stick SnapToAxes(Stick stick, float share) noexcept;

// The stick with its longest axis as long as the stick itself, in its own direction: the game takes a movement's
// speed from its longest axis, so a stick pushed fully on a diagonal, 0.71 on each axis, would move at 0.71 of the
// full speed; made 1 on each axis, it moves at the full speed, as two keys held do.
[[nodiscard]] Stick ToSquare(Stick stick) noexcept;

// An axis as a command's movement carries it: from -127 to 127, to the nearest.
[[nodiscard]] int CommandMove(float axis) noexcept;

// Where an axis read as a key (a trigger as a button, a stick as the menus' arrows) is pressed, and where it is
// released: lower, so that an axis resting at the threshold does not flicker.
struct Thresholds {
    float press = 0.0F;
    float release = 0.0F;
};

// Whether an axis read as a key is held: from the press threshold on, and once held until it comes back under the
// release one.
[[nodiscard]] bool HeldPast(float value, bool held, Thresholds thresholds) noexcept;

} // namespace client_input
