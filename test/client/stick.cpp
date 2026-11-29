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

// The tests of a gamepad's stick (src/shared/client/stick.h): the dead zone (nothing inside it, 0 at its edge, the
// full length from the outer one on, the direction kept on a diagonal, the same length in every direction, its bounds
// taken in their limits); the curves (the length as it is, squared, cubed, a length above 1 as 1, the stick at rest);
// a command's movement (the full speed on a diagonal, the values a command carries); a stick read as a key (pressed at the higher threshold, released under the
// lower one).
#include "client.h"

#include <check.h>

#include <shared/client/stick.h>

namespace {

using client_input::CommandMove;
using client_input::DeadZone;
using client_input::HeldPast;
using client_input::Respond;
using client_input::SnapToAxes;
using client_input::Stick;
using client_input::StickCurve;
using client_input::ToSquare;

// whether two values are equal to a millionth
bool Near(float a, float b)
{
    const float difference = a - b;
    return difference < 0.000001F && difference > -0.000001F;
}

// the dead zone: by the stick's length, stretched over what is left
void TestDeadZone()
{
    // inside it, and at its edge
    CHECK(DeadZone({.x = 0.1F, .y = 0.1F}, {.inner = 0.15F, .outer = 0.95F}).x == 0.0F);
    CHECK(DeadZone({.x = 0.15F, .y = 0.0F}, {.inner = 0.15F, .outer = 0.95F}).x == 0.0F);
    CHECK(DeadZone({}, {.inner = 0.15F, .outer = 0.95F}).y == 0.0F);

    // just past it the stick starts from 0, not from the zone's size
    CHECK(Near(DeadZone({.x = 0.25F, .y = 0.0F}, {.inner = 0.15F, .outer = 0.95F}).x, 0.125F));
    CHECK(Near(DeadZone({.x = 0.0F, .y = -0.55F}, {.inner = 0.15F, .outer = 0.95F}).y, -0.5F));

    // from the outer zone on, the full length
    CHECK(Near(DeadZone({.x = 0.95F, .y = 0.0F}, {.inner = 0.15F, .outer = 0.95F}).x, 1.0F));
    CHECK(Near(DeadZone({.x = -1.0F, .y = 0.0F}, {.inner = 0.15F, .outer = 0.95F}).x, -1.0F));

    // a diagonal keeps its direction and has the length of an axis pushed as far: a square stick's corner is 1 long
    const Stick diagonal = DeadZone({.x = 0.3F, .y = 0.4F}, {.inner = 0.1F, .outer = 0.9F});
    CHECK(Near(diagonal.x, 0.3F));
    CHECK(Near(diagonal.y, 0.4F));
    const Stick corner = DeadZone({.x = 1.0F, .y = 1.0F}, {.inner = 0.15F, .outer = 0.95F});
    CHECK(Near((corner.x * corner.x) + (corner.y * corner.y), 1.0F));

    // no dead zone at all, and bounds out of their limits
    CHECK(Near(DeadZone({.x = 0.5F, .y = 0.0F}, {.inner = 0.0F, .outer = 1.0F}).x, 0.5F));
    CHECK(DeadZone({.x = 0.5F, .y = 0.0F}, {.inner = 5.0F, .outer = 0.0F}).x == 0.0F);
    CHECK(Near(DeadZone({.x = 1.0F, .y = 0.0F}, {.inner = 5.0F, .outer = 0.0F}).x, 1.0F));
    CHECK(Near(DeadZone({.x = 0.5F, .y = 0.0F}, {.inner = -1.0F, .outer = 1.0F}).x, 0.5F));
}

// the curves: on the length, in the stick's direction
void TestCurves()
{
    CHECK(Near(Respond({.x = 0.5F, .y = 0.0F}, StickCurve::Linear).x, 0.5F));
    CHECK(Near(Respond({.x = 0.5F, .y = 0.0F}, StickCurve::Quadratic).x, 0.25F));
    CHECK(Near(Respond({.x = 0.0F, .y = -0.5F}, StickCurve::Cubic).y, -0.125F));

    // the full length stays the full length under every curve
    CHECK(Near(Respond({.x = -1.0F, .y = 0.0F}, StickCurve::Quadratic).x, -1.0F));
    CHECK(Near(Respond({.x = 0.0F, .y = 1.0F}, StickCurve::Cubic).y, 1.0F));

    // a diagonal of length 0.5 squared is one of length 0.25, in the same direction
    const Stick diagonal = Respond({.x = 0.3F, .y = 0.4F}, StickCurve::Quadratic);
    CHECK(Near(diagonal.x, 0.15F));
    CHECK(Near(diagonal.y, 0.2F));

    // a length above 1 is 1; the stick at rest stays at rest
    CHECK(Near(Respond({.x = 2.0F, .y = 0.0F}, StickCurve::Linear).x, 1.0F));
    CHECK(Near(Respond({.x = 2.0F, .y = 0.0F}, StickCurve::Cubic).x, 1.0F));
    CHECK(Respond({}, StickCurve::Quadratic).x == 0.0F);
}

// a command's movement: the full speed on a diagonal, the direction kept, the values a command carries
void TestMove()
{
    const Stick diagonal = ToSquare({.x = 0.70710678F, .y = -0.70710678F});
    CHECK(Near(diagonal.x, 1.0F));
    CHECK(Near(diagonal.y, -1.0F));

    // an axis alone is unchanged; half a push on a diagonal is half the speed on each axis
    CHECK(Near(ToSquare({.x = 0.0F, .y = 0.6F}).y, 0.6F));
    const Stick half = ToSquare({.x = 0.3F, .y = 0.4F});
    CHECK(Near(half.y, 0.5F));
    CHECK(Near(half.x, 0.375F));
    CHECK(ToSquare({}).x == 0.0F);

    CHECK_EQUAL(CommandMove(1.0F), 127);
    CHECK_EQUAL(CommandMove(-1.0F), -127);
    CHECK_EQUAL(CommandMove(0.5F), 64);
    CHECK_EQUAL(CommandMove(-0.5F), -64);
    CHECK_EQUAL(CommandMove(0.003F), 0);
    CHECK_EQUAL(CommandMove(3.0F), 127);
}

// the stick taken to an axis close by: within the share, the shorter axis dropped and the length kept; outside it,
// the stick as it is
void TestSnap()
{
    // 0.1 up on 0.8 to the left is within 15 degrees of the level: fully to the left, as long
    const Stick left = SnapToAxes({.x = -0.8F, .y = -0.1F}, 0.27F);
    CHECK(left.y == 0.0F);
    CHECK(Near(left.x * left.x, 0.65F));
    CHECK(left.x < 0.0F);

    const Stick down = SnapToAxes({.x = 0.05F, .y = 0.5F}, 0.27F);
    CHECK(down.x == 0.0F);
    CHECK(down.y > 0.5F && down.y < 0.51F);

    // a diagonal stays a diagonal; the stick at rest stays at rest; no share, no snap
    const Stick diagonal = SnapToAxes({.x = 0.5F, .y = 0.4F}, 0.27F);
    CHECK(diagonal.x == 0.5F && diagonal.y == 0.4F);
    CHECK(SnapToAxes({}, 0.27F).x == 0.0F);
    CHECK(SnapToAxes({.x = 0.8F, .y = 0.1F}, 0.0F).y == 0.1F);
}

// a stick or a trigger read as a key
void TestHeld()
{
    CHECK(!HeldPast(0.49F, false, {.press = 0.5F, .release = 0.4F}));
    CHECK(HeldPast(0.5F, false, {.press = 0.5F, .release = 0.4F}));
    CHECK(HeldPast(0.45F, true, {.press = 0.5F, .release = 0.4F}));
    CHECK(!HeldPast(0.39F, true, {.press = 0.5F, .release = 0.4F}));
    CHECK(!HeldPast(-1.0F, false, {.press = 0.5F, .release = 0.4F}));
}

} // namespace

void RunStickTests()
{
    TestDeadZone();
    TestCurves();
    TestMove();
    TestSnap();
    TestHeld();
}
