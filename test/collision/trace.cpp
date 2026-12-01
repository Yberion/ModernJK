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
// patch stops a point from one side only. On the rules' map: a box on the seam of two floor brushes takes the one
// under its centre, the lower number on the seam itself; a box that starts in a brush and hits another at fraction 0
// starts in solid; a patch hit nearer than a brush is kept though its surface is crossed after the brush's hit, with
// its plane's own type and sign bits; the hierarchy gives the bytes of every primitive tested.

#include "collision.h"

#include <check.h>

#include <shared/collision/collision.h>
#include <shared/collision/oracle.h>

#include <cstring>
#include <optional>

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

collision::ClipMap LoadRules(PatchSide slab)
{
    const std::vector<std::byte> file = RulesMap(slab);
    collision::Loaded loaded = collision::ClipMap::Load(file, {});
    return std::move(*loaded.map);
}

constexpr contentsFlags_t SOLID_OR_CLIP = contentsFlags_t::CONTENTS_SOLID | contentsFlags_t::CONTENTS_PLAYERCLIP;

// a box falling on the seam of the floor's two brushes hits both at the same fraction: the brush whose top holds the
// box's centre gives the surface and the contents, the lower number when the centre is on the seam
void TestTheTieRule()
{
    const collision::ClipMap map = LoadRules(PatchSide::FRONT_UP);
    const auto fall = [&](float x) {
        trace_t trace;
        map.Trace(trace, 0, {.start = {x, 0, 100}, .end = {x, 0, -100}, .mins = PLAYER_MINS, .maxs = PLAYER_MAXS, .mask = SOLID_OR_CLIP});
        CHECK_CLOSE_FRACTION(trace.fraction, (76.0f - 0.125f) / 200.0f, 1e-6f);
        return trace;
    };
    const trace_t west = fall(-8);
    CHECK(west.surfaceFlags == surfaceFlags_t::SURF_METALSTEPS);
    CHECK(west.contents == contentsFlags_t::CONTENTS_SOLID);
    const trace_t east = fall(8);
    CHECK(east.surfaceFlags == surfaceFlags_t::SURF_NOMARKS);
    CHECK(east.contents == contentsFlags_t::CONTENTS_PLAYERCLIP);
    const trace_t seam = fall(0);
    CHECK(seam.surfaceFlags == surfaceFlags_t::SURF_METALSTEPS);

    // a point hits one brush only
    trace_t point;
    map.Trace(point, 0, {.start = {8, 0, 100}, .end = {8, 0, -100}, .mask = SOLID_OR_CLIP});
    CHECK(point.surfaceFlags == surfaceFlags_t::SURF_NOMARKS);
}

// a box starting in the box on the floor, its bottom 0.1 above the floor, moving down until it is out of the box: the
// floor (the east brush) is hit at fraction 0, and the box still starts in solid, whichever is tested first
void TestStartInSolidIsComplete()
{
    const collision::ClipMap map = LoadRules(PatchSide::FRONT_UP);
    trace_t trace;
    map.Trace(trace, 0, {.start = {220, 0, 24.1f}, .end = {220, 0, -30}, .mins = {-4, -4, -24}, .maxs = {4, 4, 4}, .mask = SOLID_OR_CLIP});
    CHECK_EQUAL(trace.fraction, 0.0f);
    CHECK_EQUAL(trace.startsolid, 1);
    CHECK_EQUAL(trace.allsolid, 0);
    CHECK_EQUAL(trace.plane.normal[2], 1.0f);
    CHECK(trace.contents == contentsFlags_t::CONTENTS_PLAYERCLIP);

    // still in the box at the end: all in solid, the floor's hit at fraction 0 still reported
    map.Trace(trace, 0, {.start = {220, 0, 24.1f}, .end = {220, 0, 14.1f}, .mins = {-4, -4, -24}, .maxs = {4, 4, 4}, .mask = SOLID_OR_CLIP});
    CHECK_EQUAL(trace.allsolid, 1);
    CHECK_EQUAL(trace.plane.normal[2], 1.0f);
}

// a point coming at the patch's front, with a slab past its surface by 0.05: the patch's hit, 0.125 before its
// surface, is nearer than the slab's, though its surface is crossed after the slab's hit
void TestThePatchBeforeTheSlab()
{
    // the side the patch stops a point from, told with the slab left out of the mask
    trace_t down;
    LoadRules(PatchSide::FRONT_UP).Trace(down, 0, {.start = {32, 32, 300}, .end = {32, 32, 100}, .mask = contentsFlags_t::CONTENTS_SOLID});
    const PatchSide side = down.fraction < 1.0f ? PatchSide::FRONT_UP : PatchSide::FRONT_DOWN;
    const collision::ClipMap map = LoadRules(side);
    const float from = side == PatchSide::FRONT_UP ? 300.0f : 100.0f;
    const float to = side == PatchSide::FRONT_UP ? 100.0f : 300.0f;

    trace_t trace;
    map.Trace(trace, 0, {.start = {32, 32, from}, .end = {32, 32, to}, .mask = SOLID_OR_CLIP});
    CHECK_CLOSE_FRACTION(trace.fraction, (100.0f - 0.125f) / 200.0f, 1e-5f);
    CHECK(trace.contents == contentsFlags_t::CONTENTS_SOLID);
    CHECK(trace.surfaceFlags == surfaceFlags_t::SURF_METALSTEPS);
    // the patch's plane with its own type and sign bits
    CHECK(trace.plane.type == (trace.plane.normal[2] == 1.0f ? planeType_t::PLANE_Z : planeType_t::PLANE_NON_AXIAL));
    CHECK_EQUAL(trace.plane.signbits, trace.plane.normal[2] < 0.0f ? 4 : 0);
}

// the hierarchy's trace and every primitive tested give the same bytes
void TestTheOracle()
{
    const collision::ClipMap map = LoadRules(PatchSide::FRONT_UP);
    for (const float x : {-300.0f, -8.0f, 0.0f, 8.0f, 32.0f, 220.0f}) {
        const collision::Sweep sweep{.start = {x, 24, 300}, .end = {x, 8, -100}, .mins = PLAYER_MINS, .maxs = PLAYER_MAXS, .mask = SOLID_OR_CLIP};
        trace_t hierarchy;
        trace_t every;
        map.Trace(hierarchy, 0, sweep);
        collision::Oracle::TraceEveryPrimitive(map, every, sweep);
        CHECK(std::memcmp(&hierarchy, &every, sizeof(trace_t)) == 0);
    }
    // the floor's two brushes under a box on the seam, each hit at the same fraction
    const std::vector<collision::PrimitiveTrace> each = collision::Oracle::EachPrimitive(
        map, 0, {.start = {0, 0, 100}, .end = {0, 0, -100}, .mins = PLAYER_MINS, .maxs = PLAYER_MAXS, .mask = SOLID_OR_CLIP}, std::nullopt);
    CHECK_EQUAL(each.size(), std::size_t{2});
    CHECK(each.size() == 2 && each[0].trace.fraction == each[1].trace.fraction);
}

// the SSE2 walk forced and the default one (AVX2 where the processor has it) give the same bytes
void TestTheTwoWalks()
{
    const std::vector<std::byte> file = RulesMap(PatchSide::FRONT_UP);
    const collision::Loaded sse2 = collision::ClipMap::Load(file, {.kind = collision::MapKind::WORLD, .hierarchy = {.allowAvx2 = false}});
    const collision::Loaded best = collision::ClipMap::Load(file, {});
    for (const float x : {-300.0f, -8.0f, 0.0f, 8.0f, 32.0f, 220.0f}) {
        for (const collision::Sweep& sweep :
             {collision::Sweep{.start = {x, 24, 300}, .end = {x, 8, -100}, .mins = PLAYER_MINS, .maxs = PLAYER_MAXS, .mask = SOLID_OR_CLIP},
              collision::Sweep{.start = {x, 32, 300}, .end = {x, 32, 100}, .mask = SOLID_OR_CLIP}}) {
            trace_t a;
            trace_t b;
            sse2.map->Trace(a, 0, sweep);
            best.map->Trace(b, 0, sweep);
            CHECK(std::memcmp(&a, &b, sizeof(trace_t)) == 0);
        }
        CHECK(sse2.map->PointContents({x, 0, -10}, 0) == best.map->PointContents({x, 0, -10}, 0));
    }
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
    TestTheTieRule();
    TestStartInSolidIsComplete();
    TestThePatchBeforeTheSlab();
    TestTheOracle();
    TestTheTwoWalks();
}
