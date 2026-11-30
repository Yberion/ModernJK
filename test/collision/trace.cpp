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

// trace.cpp -- the traces on the test map: a player's box falling on the floor stops 0.125 units above it, with the
// floor's plane, surface and contents; a box that starts inside the floor is all solid; a point that does not move
// tests whether it is inside; the door's model traced where it is and turned half round; the temporary box; the flat
// patch stops a point from one side only.

#include "collision.h"

#include <check.h>

#include <shared/collision/collision.h>

namespace {

constexpr collision::Vec3 PLAYER_MINS{-15, -15, -24};
constexpr collision::Vec3 PLAYER_MAXS{15, 15, 40};

collision::ClipMap Load()
{
    const std::vector<std::byte> file = TestMap();
    collision::Loaded loaded = collision::ClipMap::Load(file, {});
    return std::move(*loaded.map);
}

void TestBoxFallsOnTheFloor(collision::ClipMap& map)
{
    trace_t trace;
    map.Trace(trace, 0, {.start = {0, 0, 100}, .end = {0, 0, -100}, .mins = PLAYER_MINS, .maxs = PLAYER_MAXS, .mask = contentsFlags_t::CONTENTS_SOLID});

    // the box's bottom (24 under its origin) stops 0.125 above the floor's top, z = 0
    CHECK_CLOSE_FRACTION(trace.fraction, (76.0f - 0.125f) / 200.0f, 1e-6f);
    CHECK_CLOSE_FRACTION(trace.endpos[2], 24.125f, 1e-6f);
    CHECK_EQUAL(trace.plane.normal[2], 1.0f);
    CHECK_EQUAL(trace.plane.dist, 0.0f);
    CHECK(trace.plane.type == planeType_t::PLANE_Z);
    CHECK(trace.surfaceFlags == surfaceFlags_t::SURF_METALSTEPS);
    CHECK(trace.contents == contentsFlags_t::CONTENTS_SOLID);
    CHECK_EQUAL(trace.startsolid, 0);
    CHECK_EQUAL(trace.allsolid, 0);

    // the floor's contents are not in the mask: nothing stops the box
    map.Trace(trace, 0, {.start = {0, 0, 100}, .end = {0, 0, -100}, .mins = PLAYER_MINS, .maxs = PLAYER_MAXS, .mask = contentsFlags_t::CONTENTS_WATER});
    CHECK_EQUAL(trace.fraction, 1.0f);
    CHECK_EQUAL(trace.endpos[2], -100.0f);
}

void TestStartInside(collision::ClipMap& map)
{
    trace_t trace;
    map.Trace(trace, 0, {.start = {0, 0, -10}, .end = {0, 0, -20}, .mask = contentsFlags_t::CONTENTS_SOLID});
    CHECK_EQUAL(trace.startsolid, 1);
    CHECK_EQUAL(trace.allsolid, 1);
    CHECK_EQUAL(trace.fraction, 0.0f);

    // leaving the floor: the start is inside, the end is out
    map.Trace(trace, 0, {.start = {0, 0, -10}, .end = {0, 0, 50}, .mask = contentsFlags_t::CONTENTS_SOLID});
    CHECK_EQUAL(trace.startsolid, 1);
    CHECK_EQUAL(trace.allsolid, 0);
}

void TestPositions(collision::ClipMap& map)
{
    trace_t trace;
    map.Trace(trace, 0, {.start = {0, 0, -10}, .end = {0, 0, -10}, .mask = contentsFlags_t::CONTENTS_SOLID});
    CHECK_EQUAL(trace.allsolid, 1);
    map.Trace(trace, 0, {.start = {0, 0, 10}, .end = {0, 0, 10}, .mask = contentsFlags_t::CONTENTS_SOLID});
    CHECK_EQUAL(trace.allsolid, 0);
    CHECK_EQUAL(trace.fraction, 1.0f);
}

void TestTheDoor(collision::ClipMap& map)
{
    trace_t trace;

    // a point along x meets the door's -x side at x = 100, pulled back by 0.125
    map.TransformedTrace(trace, 1, {.start = {0, 0, 32}, .end = {200, 0, 32}, .mask = contentsFlags_t::CONTENTS_SOLID}, {});
    CHECK_CLOSE_FRACTION(trace.fraction, (100.0f - 0.125f) / 200.0f, 1e-6f);
    CHECK_EQUAL(trace.plane.normal[0], -1.0f);

    // turned half round about its origin, the door is between x = -132 and -100
    const collision::Placement turned{.origin = {}, .angles = {0, 180, 0}};
    map.TransformedTrace(trace, 1, {.start = {0, 0, 32}, .end = {200, 0, 32}, .mask = contentsFlags_t::CONTENTS_SOLID}, turned);
    CHECK_EQUAL(trace.fraction, 1.0f);
    map.TransformedTrace(trace, 1, {.start = {0, 0, 32}, .end = {-200, 0, 32}, .mask = contentsFlags_t::CONTENTS_SOLID}, turned);
    CHECK_CLOSE_FRACTION(trace.fraction, (100.0f - 0.125f) / 200.0f, 1e-5f);
    // the plane hit turned back into the world: the door's -x side faces +x
    CHECK_CLOSE_FRACTION(trace.plane.normal[0], 1.0f, 1e-6f);

    // moved by its origin
    map.TransformedTrace(trace, 1, {.start = {0, 0, 32}, .end = {200, 0, 32}, .mask = contentsFlags_t::CONTENTS_SOLID}, {.origin = {50, 0, 0}});
    CHECK_CLOSE_FRACTION(trace.fraction, (150.0f - 0.125f) / 200.0f, 1e-6f);
}

void TestTheTemporaryBox()
{
    collision::BoxModel box;
    box.SetBounds({-16, -16, -16}, {16, 16, 16});
    CHECK(box.GetBounds().maxs == (collision::Vec3{16, 16, 16}));

    trace_t trace;
    box.Trace(trace, {.start = {-100, 0, 0}, .end = {100, 0, 0}, .mask = contentsFlags_t::CONTENTS_BODY});
    CHECK_CLOSE_FRACTION(trace.fraction, (84.0f - 0.125f) / 200.0f, 1e-6f);
    CHECK(trace.contents == contentsFlags_t::CONTENTS_BODY);
    CHECK(trace.surfaceFlags == surfaceFlags_t::SURF_NONE);
    CHECK_EQUAL(trace.plane.normal[0], -1.0f);

    // a box is placed by its origin, never turned
    box.TransformedTrace(trace, {.start = {-100, 0, 0}, .end = {100, 0, 0}, .mask = contentsFlags_t::CONTENTS_BODY},
                         {.origin = {50, 0, 0}, .angles = {0, 45, 0}});
    CHECK_CLOSE_FRACTION(trace.fraction, (134.0f - 0.125f) / 200.0f, 1e-6f);

    CHECK(box.PointContents({0, 0, 0}) == contentsFlags_t::CONTENTS_BODY);
    CHECK(box.PointContents({20, 0, 0}) == contentsFlags_t::CONTENTS_NONE);
}

void TestThePatchIsOneSided(collision::ClipMap& map)
{
    trace_t down;
    map.Trace(down, 0, {.start = {32, 32, 300}, .end = {32, 32, 100}, .mask = contentsFlags_t::CONTENTS_SOLID});
    trace_t up;
    map.Trace(up, 0, {.start = {32, 32, 100}, .end = {32, 32, 300}, .mask = contentsFlags_t::CONTENTS_SOLID});

    // a point crosses a facet's surface plane once: stopped coming from its front only
    CHECK((down.fraction < 1.0f) != (up.fraction < 1.0f));
    const trace_t& hit = down.fraction < 1.0f ? down : up;
    CHECK_CLOSE_FRACTION(hit.fraction, (100.0f - 0.125f) / 200.0f, 1e-5f);
    CHECK(hit.contents == contentsFlags_t::CONTENTS_SOLID);
}

} // namespace

void RunTraceTests()
{
    collision::ClipMap map = Load();
    TestBoxFallsOnTheFloor(map);
    TestStartInside(map);
    TestPositions(map);
    TestTheDoor(map);
    TestTheTemporaryBox();
    TestThePatchIsOneSided(map);
}
