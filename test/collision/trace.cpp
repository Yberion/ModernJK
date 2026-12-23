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
// tests whether it is inside; the door's model traced where it is and turned half round; turned 45 degrees, a box meets
// its corner exactly, through its copy turned to the world's axes, and its copies are kept by angles, and a sweep far from it gives what they give; the
// temporary box; the flat patch stops a point from one side only, and a point starting on one of its borders by the side it moves to. On the rules' map: a box
// on the seam of two floor brushes takes the one under its centre, the lower number on the seam itself; a box that starts in a brush and hits another at
// fraction 0 starts in solid; a patch hit nearer than a brush is kept though its surface is crossed after the brush's hit, with its plane's own type and sign
// bits; the hierarchy gives the bytes of every primitive tested.

#include "collision.h"

#include <check.h>

#include <shared/collision/collision.h>
#include <shared/collision/oracle.h>

#include <cstring>
#include <limits>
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
    traceResult_t trace;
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
    traceResult_t trace;
    map.Trace(trace, 0, {.start = {0, 0, -10}, .end = {0, 0, -20}, .mask = contentsFlags_t::CONTENTS_SOLID});
    CHECK_EQUAL(trace.startsolid, 1);
    CHECK_EQUAL(trace.allsolid, 1);
    CHECK_EQUAL(trace.fraction, 0.0f);

    // leaving the floor: the start is inside, the end is out, and nothing is hit: the contents are the floor's
    map.Trace(trace, 0, {.start = {0, 0, -10}, .end = {0, 0, 50}, .mask = contentsFlags_t::CONTENTS_SOLID});
    CHECK_EQUAL(trace.startsolid, 1);
    CHECK_EQUAL(trace.allsolid, 0);
    CHECK_EQUAL(trace.fraction, 1.0f);
    CHECK(trace.contents == contentsFlags_t::CONTENTS_SOLID);
}

void TestPositions(collision::ClipMap& map)
{
    traceResult_t trace;
    map.Trace(trace, 0, {.start = {0, 0, -10}, .end = {0, 0, -10}, .mask = contentsFlags_t::CONTENTS_SOLID});
    CHECK_EQUAL(trace.allsolid, 1);
    map.Trace(trace, 0, {.start = {0, 0, 10}, .end = {0, 0, 10}, .mask = contentsFlags_t::CONTENTS_SOLID});
    CHECK_EQUAL(trace.allsolid, 0);
    CHECK_EQUAL(trace.fraction, 1.0f);
}

// a box that does not move, across the patch's surface (z = 200): it starts in the patch; above it, it does not
void TestABoxStandingInThePatch(collision::ClipMap& map)
{
    traceResult_t trace;
    map.Trace(trace, 0, {.start = {32, 32, 200}, .end = {32, 32, 200}, .mins = {-4, -4, -4}, .maxs = {4, 4, 4}, .mask = contentsFlags_t::CONTENTS_SOLID});
    CHECK_EQUAL(trace.startsolid, 1);
    CHECK_EQUAL(trace.allsolid, 1);
    CHECK_EQUAL(trace.fraction, 0.0f);
    CHECK(trace.contents == contentsFlags_t::CONTENTS_SOLID);

    map.Trace(trace, 0, {.start = {32, 32, 210}, .end = {32, 32, 210}, .mins = {-4, -4, -4}, .maxs = {4, 4, 4}, .mask = contentsFlags_t::CONTENTS_SOLID});
    CHECK_EQUAL(trace.startsolid, 0);
    CHECK_EQUAL(trace.fraction, 1.0f);
}

void TestTheDoor(collision::ClipMap& map)
{
    traceResult_t trace;
    collision::TurnedModels copies;

    // a point along x meets the door's -x side at x = 100, pulled back by 0.125
    map.TransformedTrace(trace, 1, {.start = {0, 0, 32}, .end = {200, 0, 32}, .mask = contentsFlags_t::CONTENTS_SOLID}, {}, copies);
    CHECK_CLOSE_FRACTION(trace.fraction, (100.0f - 0.125f) / 200.0f, 1e-6f);
    CHECK_EQUAL(trace.plane.normal[0], -1.0f);

    // turned half round about its origin, the door is between x = -132 and -100
    const collision::Placement turned{.origin = {}, .angles = {0, 180, 0}};
    map.TransformedTrace(trace, 1, {.start = {0, 0, 32}, .end = {200, 0, 32}, .mask = contentsFlags_t::CONTENTS_SOLID}, turned, copies);
    CHECK_EQUAL(trace.fraction, 1.0f);
    map.TransformedTrace(trace, 1, {.start = {0, 0, 32}, .end = {-200, 0, 32}, .mask = contentsFlags_t::CONTENTS_SOLID}, turned, copies);
    CHECK_CLOSE_FRACTION(trace.fraction, (100.0f - 0.125f) / 200.0f, 1e-5f);
    // the plane hit turned back into the world: the door's -x side faces +x, at x = -100
    CHECK_CLOSE_FRACTION(trace.plane.normal[0], 1.0f, 1e-6f);
    CHECK_EQUAL(trace.plane.dist, -100.0f);
    CHECK(trace.plane.type == planeType_t::PLANE_X);
    CHECK_EQUAL(trace.plane.signbits, 0);

    // moved by its origin: its -x side at x = 150 in the world (a normal of -1 is not axial for PlaneTypeForNormal)
    map.TransformedTrace(trace, 1, {.start = {0, 0, 32}, .end = {200, 0, 32}, .mask = contentsFlags_t::CONTENTS_SOLID}, {.origin = {50, 0, 0}}, copies);
    CHECK_CLOSE_FRACTION(trace.fraction, (150.0f - 0.125f) / 200.0f, 1e-6f);
    CHECK_EQUAL(trace.plane.dist, -150.0f);
    CHECK(trace.plane.type == planeType_t::PLANE_NON_AXIAL);
    CHECK_EQUAL(trace.plane.signbits, 1);
}

// the door turned 45 degrees about its origin, a corner (x, y) of its frame at (c x - s y, s x + c y): a box of 16 units
// moving along x at y = 82 meets its west corner, from (100, 16), at x = 84 cos 45 = 59.397, with its east face, on the
// copy's axial bevel; swept unturned in the door's frame, as Quake 3 did, the box was a diamond in the world's, which
// met the door's slanted face 3.34 units sooner
void TestTheTurnedDoor(const collision::ClipMap& map)
{
    collision::TurnedModels copies;
    const collision::Placement turned{.origin = {}, .angles = {0, 45, 0}};
    constexpr double WEST = 84.0 * 0.70710678118654752;
    traceResult_t trace;
    map.TransformedTrace(trace, 1,
                         {.start = {0, 82, 32}, .end = {100, 82, 32}, .mins = {-8, -8, -8}, .maxs = {8, 8, 8}, .mask = contentsFlags_t::CONTENTS_SOLID}, turned,
                         copies);
    CHECK_CLOSE_FRACTION(trace.fraction, static_cast<float>((WEST - 8.0 - 0.125) / 100.0), 1e-6f);
    CHECK_EQUAL(trace.plane.normal[0], -1.0f);
    CHECK_EQUAL(trace.plane.normal[1], 0.0f);
    CHECK_CLOSE_FRACTION(trace.plane.dist, static_cast<float>(-WEST), 1e-6f);
    CHECK_EQUAL(trace.startsolid, 0);

    // moved by its origin too: the same contact, 1000 units along x
    traceResult_t moved;
    map.TransformedTrace(moved, 1,
                         {.start = {1000, 82, 32}, .end = {1100, 82, 32}, .mins = {-8, -8, -8}, .maxs = {8, 8, 8}, .mask = contentsFlags_t::CONTENTS_SOLID},
                         {.origin = {1000, 0, 0}, .angles = turned.angles}, copies);
    CHECK_EQUAL(moved.fraction, trace.fraction);
    CHECK_CLOSE_FRACTION(moved.plane.dist, static_cast<float>(-(1000.0 + WEST)), 1e-6f);

    // a point along the door's turned slanted face, from its centre's side: stopped by the face, not a bevel
    map.TransformedTrace(trace, 1, {.start = {0, 0, 32}, .end = {82.0f, 82.0f, 32}, .mask = contentsFlags_t::CONTENTS_SOLID}, turned, copies);
    CHECK(trace.fraction < 1.0f);
    CHECK_CLOSE_FRACTION(trace.plane.normal[0], -0.70710678f, 1e-6f);
    CHECK_CLOSE_FRACTION(trace.plane.normal[1], -0.70710678f, 1e-6f);

    // its contents where it is turned, not where it stands in its frame
    CHECK(map.TransformedPointContents({82, 82, 32}, 1, turned, copies) == contentsFlags_t::CONTENTS_SOLID);
    CHECK(map.TransformedPointContents({116, 0, 32}, 1, turned, copies) == contentsFlags_t::CONTENTS_NONE);

    // a copy per angles, kept: the same angles give the same copy, -0 another (its planes' zeros take its sign)
    const collision::TurnedModel& copy = copies.Get(map, 1, turned.angles);
    CHECK(&copies.Get(map, 1, {0, 45, 0}) == &copy);
    CHECK(&copies.Get(map, 1, {-0.0f, 45, 0}) != &copy);
    CHECK(copy.Messages().empty());
}

// a sweep far from a turned model gives what its copy gives, to the bit, without asking for one: boxes and points swept
// around the door at several angles, some of which only graze the cube it turns in
void TestFarFromATurnedModel(const collision::ClipMap& map)
{
    collision::TurnedModels copies;
    int far = 0;
    int near = 0;
    for (const collision::Vec3& angles : {collision::Vec3{0, 45, 0}, collision::Vec3{30, 200, 0}, collision::Vec3{-75, 10, 60}}) {
        for (int i = 0; i < 4096; i++) {
            const auto at = [&](int digit) { return static_cast<float>(((i >> (2 * digit)) & 3) - 1) * 110.0f; }; // -110, 0, 110, 220
            const float half = static_cast<float>(i % 3) * 8.0f;
            const collision::Sweep sweep{.start = {500 + at(0), at(1), at(2)},
                                         .end = {500 + at(3), at(4), at(5)},
                                         .mins = {-half, -half, -half},
                                         .maxs = {half, half, half},
                                         .mask = contentsFlags_t::CONTENTS_SOLID};
            const collision::Placement placement{.origin = {500, 0, 0}, .angles = angles};
            traceResult_t trace;
            traceResult_t copied;
            traceDetails_t details;
            traceDetails_t copiedDetails;
            map.TransformedTrace(trace, 1, sweep, placement, copies, &details);
            copies.Get(map, 1, angles).Trace(copied, sweep, placement.origin, &copiedDetails);
            CHECK(std::memcmp(&trace, &copied, sizeof(trace)) == 0);
            CHECK(details.startContents == copiedDetails.startContents && details.faceHolds == copiedDetails.faceHolds &&
                  details.startDepth == copiedDetails.startDepth);
            CHECK(map.TransformedPointContents(sweep.end, 1, placement, copies) == copies.Get(map, 1, angles).PointContents(sweep.end, placement.origin));
            (copies.MayReach(map, 1, sweep, placement) ? near : far)++;
        }
    }
    CHECK(far > 0 && near > 0);

    // a place or an angle that is no number is not told far: the copy decides
    const collision::Vec3 nowhere{std::numeric_limits<float>::quiet_NaN(), 5000, 5000};
    CHECK(copies.MayReach(map, 1, {.start = nowhere, .end = {5000, 5000, 5000}}, {}));
    CHECK(copies.MayReach(map, 1, {.start = {5000, 5000, 5000}, .end = nowhere}, {}));
    CHECK(copies.MayReach(map, 1, {.start = {5000, 5000, 5000}, .end = {5000, 5000, 5000}}, {.origin = {}, .angles = nowhere}));
}

void TestTheTemporaryBox()
{
    collision::BoxModel box;
    box.SetBounds({-16, -16, -16}, {16, 16, 16});
    CHECK(box.GetBounds().maxs == (collision::Vec3{16, 16, 16}));

    traceResult_t trace;
    box.Trace(trace, {.start = {-100, 0, 0}, .end = {100, 0, 0}, .mask = contentsFlags_t::CONTENTS_BODY});
    CHECK_CLOSE_FRACTION(trace.fraction, (84.0f - 0.125f) / 200.0f, 1e-6f);
    CHECK(trace.contents == contentsFlags_t::CONTENTS_BODY);
    CHECK(trace.surfaceFlags == surfaceFlags_t::SURF_NONE);
    CHECK_EQUAL(trace.plane.normal[0], -1.0f);

    // a box is placed by its origin, never turned
    box.TransformedTrace(trace, {.start = {-100, 0, 0}, .end = {100, 0, 0}, .mask = contentsFlags_t::CONTENTS_BODY},
                         {.origin = {50, 0, 0}, .angles = {0, 45, 0}});
    CHECK_CLOSE_FRACTION(trace.fraction, (134.0f - 0.125f) / 200.0f, 1e-6f);
    // its -x side in the world's frame: x = 34
    CHECK_EQUAL(trace.plane.dist, -34.0f);

    CHECK(box.PointContents({0, 0, 0}) == contentsFlags_t::CONTENTS_BODY);
    CHECK(box.PointContents({20, 0, 0}) == contentsFlags_t::CONTENTS_NONE);

    // with the contents of the entity it stands for: a mask without them passes through it, what it holds is them
    box.SetBounds({-16, -16, -16}, {16, 16, 16}, contentsFlags_t::CONTENTS_SOLID);
    CHECK(box.Contents() == contentsFlags_t::CONTENTS_SOLID);
    box.Trace(trace, {.start = {-100, 0, 0}, .end = {100, 0, 0}, .mask = contentsFlags_t::CONTENTS_BODY});
    CHECK_EQUAL(trace.fraction, 1.0f);
    box.Trace(trace, {.start = {-100, 0, 0}, .end = {100, 0, 0}, .mask = contentsFlags_t::CONTENTS_SOLID});
    CHECK_CLOSE_FRACTION(trace.fraction, (84.0f - 0.125f) / 200.0f, 1e-6f);
    CHECK(trace.contents == contentsFlags_t::CONTENTS_SOLID);
    CHECK(box.PointContents({0, 0, 0}) == contentsFlags_t::CONTENTS_SOLID);
}

// what a trace tells besides traceResult_t: how deep the box starts (the least distance it would move to leave), through a
// sweep and through a point at rest's position test, and whether the face hit holds the box's centre there
void TestTheTraceDetails(collision::ClipMap& map)
{
    traceResult_t trace;
    traceDetails_t details;
    // a point 10 units under the floor's top (z = 0), a sweep through the world's hierarchy
    map.Trace(trace, 0, {.start = {0, 0, -10}, .end = {0, 0, -20}, .mask = contentsFlags_t::CONTENTS_SOLID}, &details);
    CHECK(trace.startsolid != 0);
    CHECK_EQUAL(details.startDepth, 10.0);
    CHECK(details.startContents == contentsFlags_t::CONTENTS_SOLID);
    // the start's contents alone: the same trace and contents
    traceResult_t alone;
    auto startContents = contentsFlags_t::CONTENTS_NONE;
    map.Trace(alone, 0, {.start = {0, 0, -10}, .end = {0, 0, -20}, .mask = contentsFlags_t::CONTENTS_SOLID}, startContents);
    CHECK(std::memcmp(&alone, &trace, sizeof(traceResult_t)) == 0);
    CHECK(startContents == contentsFlags_t::CONTENTS_SOLID);
    // the door (model 1, from 100 to 132 in x, -16 to 16 in y, 0 to 64 in z): a point at rest in its middle, 16 units
    // from its sides along x and y, through the position test of a brush model
    map.Trace(trace, 1, {.start = {116, 0, 32}, .end = {116, 0, 32}, .mask = contentsFlags_t::CONTENTS_SOLID}, &details);
    CHECK(trace.startsolid != 0);
    CHECK_EQUAL(details.startDepth, 16.0);
    // a box of 4 there, moving: 18 units, the distance its centre moves before the box no longer overlaps the door
    map.Trace(trace, 1, {.start = {116, 0, 32}, .end = {117, 0, 32}, .mins = {-2, -2, -2}, .maxs = {2, 2, 2}, .mask = contentsFlags_t::CONTENTS_SOLID},
              &details);
    CHECK_EQUAL(details.startDepth, 18.0);
    // none: 0
    map.Trace(trace, 1, {.start = {50, 0, 32}, .end = {60, 0, 32}, .mask = contentsFlags_t::CONTENTS_SOLID}, &details);
    CHECK(trace.startsolid == 0 && details.startDepth == 0.0);

    // a box hitting the door's -x face: its centre over the face (y = 0), then beside it (y = 20, the box still meeting it)
    map.Trace(trace, 1, {.start = {60, 0, 32}, .end = {120, 0, 32}, .mins = {-8, -8, -8}, .maxs = {8, 8, 8}, .mask = contentsFlags_t::CONTENTS_SOLID},
              &details);
    CHECK(trace.fraction < 1.0f);
    CHECK(details.faceHolds);
    map.Trace(trace, 1, {.start = {60, 20, 32}, .end = {120, 20, 32}, .mins = {-8, -8, -8}, .maxs = {8, 8, 8}, .mask = contentsFlags_t::CONTENTS_SOLID},
              &details);
    CHECK(trace.fraction < 1.0f);
    CHECK(!details.faceHolds);
}

void TestThePatchIsOneSided(collision::ClipMap& map)
{
    traceResult_t down;
    map.Trace(down, 0, {.start = {32, 32, 300}, .end = {32, 32, 100}, .mask = contentsFlags_t::CONTENTS_SOLID});
    traceResult_t up;
    map.Trace(up, 0, {.start = {32, 32, 100}, .end = {32, 32, 300}, .mask = contentsFlags_t::CONTENTS_SOLID});

    // a point crosses a facet's surface plane once: stopped coming from its front only
    CHECK((down.fraction < 1.0f) != (up.fraction < 1.0f));
    const traceResult_t& hit = down.fraction < 1.0f ? down : up;
    CHECK_CLOSE_FRACTION(hit.fraction, (100.0f - 0.125f) / 200.0f, 1e-5f);
    CHECK(hit.contents == contentsFlags_t::CONTENTS_SOLID);
}

// a point starting exactly on the plane of one of the patch's borders is on the side it moves to: moving into the
// patch, it is stopped by it; moving out of it, it passes beside it
void TestAPointStartingOnABorder(collision::ClipMap& map)
{
    traceResult_t down;
    map.Trace(down, 0, {.start = {32, 32, 300}, .end = {32, 32, 100}, .mask = contentsFlags_t::CONTENTS_SOLID});
    const float from = down.fraction < 1.0f ? 300.0f : 100.0f;
    const float to = 400.0f - from;
    // a point on each border, and the way into the patch: the surface crossed halfway, 16 units in, or half a unit out,
    // within the unit the patch's box is widened by
    struct Border {
        float x = 0;
        float y = 0;
        float inX = 0;
        float inY = 0;
    };
    for (const Border& b : {Border{.x = 0, .y = 32, .inX = 32, .inY = 0}, Border{.x = 64, .y = 32, .inX = -32, .inY = 0},
                            Border{.x = 32, .y = 0, .inX = 0, .inY = 32}, Border{.x = 32, .y = 64, .inX = 0, .inY = -32}}) {
        traceResult_t in;
        map.Trace(in, 0, {.start = {b.x, b.y, from}, .end = {b.x + b.inX, b.y + b.inY, to}, .mask = contentsFlags_t::CONTENTS_SOLID});
        CHECK_CLOSE_FRACTION(in.fraction, (100.0f - 0.125f) / 200.0f, 1e-5f);
        traceResult_t out;
        map.Trace(out, 0, {.start = {b.x, b.y, from}, .end = {b.x - (b.inX / 32), b.y - (b.inY / 32), to}, .mask = contentsFlags_t::CONTENTS_SOLID});
        CHECK_EQUAL(out.fraction, 1.0f);
    }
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
        traceResult_t trace;
        map.Trace(trace, 0, {.start = {x, 0, 100}, .end = {x, 0, -100}, .mins = PLAYER_MINS, .maxs = PLAYER_MAXS, .mask = SOLID_OR_CLIP});
        CHECK_CLOSE_FRACTION(trace.fraction, (76.0f - 0.125f) / 200.0f, 1e-6f);
        return trace;
    };
    const traceResult_t west = fall(-8);
    CHECK(west.surfaceFlags == surfaceFlags_t::SURF_METALSTEPS);
    CHECK(west.contents == contentsFlags_t::CONTENTS_SOLID);
    const traceResult_t east = fall(8);
    CHECK(east.surfaceFlags == surfaceFlags_t::SURF_NOMARKS);
    CHECK(east.contents == contentsFlags_t::CONTENTS_PLAYERCLIP);
    const traceResult_t seam = fall(0);
    CHECK(seam.surfaceFlags == surfaceFlags_t::SURF_METALSTEPS);

    // a point hits one brush only
    traceResult_t point;
    map.Trace(point, 0, {.start = {8, 0, 100}, .end = {8, 0, -100}, .mask = SOLID_OR_CLIP});
    CHECK(point.surfaceFlags == surfaceFlags_t::SURF_NOMARKS);
}

// a box starting in the box on the floor, its bottom 0.1 above the floor, moving down until it is out of the box: the
// floor (the east brush) is hit at fraction 0, and the box still starts in solid, whichever is tested first; its
// contents are the floor's with those of the box it starts in
void TestStartInSolidIsComplete()
{
    const collision::ClipMap map = LoadRules(PatchSide::FRONT_UP);
    traceResult_t trace;
    map.Trace(trace, 0, {.start = {220, 0, 24.1f}, .end = {220, 0, -30}, .mins = {-4, -4, -24}, .maxs = {4, 4, 4}, .mask = SOLID_OR_CLIP});
    CHECK_EQUAL(trace.fraction, 0.0f);
    CHECK_EQUAL(trace.startsolid, 1);
    CHECK_EQUAL(trace.allsolid, 0);
    CHECK_EQUAL(trace.plane.normal[2], 1.0f);
    CHECK(trace.contents == (contentsFlags_t::CONTENTS_PLAYERCLIP | contentsFlags_t::CONTENTS_SOLID));

    // still in the box at the end: all in solid, the floor's hit at fraction 0 still reported
    map.Trace(trace, 0, {.start = {220, 0, 24.1f}, .end = {220, 0, 14.1f}, .mins = {-4, -4, -24}, .maxs = {4, 4, 4}, .mask = SOLID_OR_CLIP});
    CHECK_EQUAL(trace.allsolid, 1);
    CHECK_EQUAL(trace.plane.normal[2], 1.0f);
}

// a move ending 0.1 short of the box on the floor (x = 200), its box not reaching the brush's: still stopped 0.125
// before the brush's side, as everywhere else
void TestABrushWithinTheEpsilon()
{
    const collision::ClipMap map = LoadRules(PatchSide::FRONT_UP);
    traceResult_t trace;
    map.Trace(trace, 0, {.start = {100, 0, 20}, .end = {199.9f, 0, 20}, .mask = SOLID_OR_CLIP});
    CHECK(trace.fraction < 1.0f);
    CHECK_CLOSE_FRACTION(trace.endpos[0], 199.875f, 1e-4f);
    CHECK_EQUAL(trace.plane.normal[0], -1.0f);

    map.Trace(trace, 0, {.start = {90, 0, 20}, .end = {189.9f, 0, 20}, .mins = {-10, -4, -4}, .maxs = {10, 4, 4}, .mask = SOLID_OR_CLIP});
    CHECK(trace.fraction < 1.0f);
    CHECK_CLOSE_FRACTION(trace.endpos[0], 189.875f, 1e-4f);

    // farther than the epsilon, or moving along the side: not stopped
    map.Trace(trace, 0, {.start = {100, 0, 20}, .end = {199.8f, 0, 20}, .mask = SOLID_OR_CLIP});
    CHECK_EQUAL(trace.fraction, 1.0f);
    map.Trace(trace, 0, {.start = {199.9f, -100, 20}, .end = {199.9f, 100, 20}, .mask = SOLID_OR_CLIP});
    CHECK_EQUAL(trace.fraction, 1.0f);
}

// a point coming at the patch's front, with a slab past its surface by 0.05: the patch's hit, 0.125 before its
// surface, is nearer than the slab's, though its surface is crossed after the slab's hit
void TestThePatchBeforeTheSlab()
{
    // the side the patch stops a point from, told with the slab left out of the mask
    traceResult_t down;
    LoadRules(PatchSide::FRONT_UP).Trace(down, 0, {.start = {32, 32, 300}, .end = {32, 32, 100}, .mask = contentsFlags_t::CONTENTS_SOLID});
    const PatchSide side = down.fraction < 1.0f ? PatchSide::FRONT_UP : PatchSide::FRONT_DOWN;
    const collision::ClipMap map = LoadRules(side);
    const float from = side == PatchSide::FRONT_UP ? 300.0f : 100.0f;
    const float to = side == PatchSide::FRONT_UP ? 100.0f : 300.0f;

    traceResult_t trace;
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
        traceResult_t hierarchy;
        traceResult_t every;
        map.Trace(hierarchy, 0, sweep);
        collision::Oracle::TraceEveryPrimitive(map, every, sweep);
        CHECK(std::memcmp(&hierarchy, &every, sizeof(traceResult_t)) == 0);
    }
    // the floor's two brushes under a box on the seam, each hit at the same fraction
    collision::TurnedModels copies;
    const std::vector<collision::PrimitiveTrace> each = collision::Oracle::EachPrimitive(
        map, 0, {.start = {0, 0, 100}, .end = {0, 0, -100}, .mins = PLAYER_MINS, .maxs = PLAYER_MAXS, .mask = SOLID_OR_CLIP}, std::nullopt, copies);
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
            traceResult_t a;
            traceResult_t b;
            sse2.map->Trace(a, 0, sweep);
            best.map->Trace(b, 0, sweep);
            CHECK(std::memcmp(&a, &b, sizeof(traceResult_t)) == 0);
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
    TestABoxStandingInThePatch(map);
    TestTheDoor(map);
    TestTheTurnedDoor(map);
    TestFarFromATurnedModel(map);
    TestTheTemporaryBox();
    TestTheTraceDetails(map);
    TestThePatchIsOneSided(map);
    TestAPointStartingOnABorder(map);
    TestTheTieRule();
    TestStartInSolidIsComplete();
    TestABrushWithinTheEpsilon();
    TestThePatchBeforeTheSlab();
    TestTheOracle();
    TestTheTwoWalks();
}
