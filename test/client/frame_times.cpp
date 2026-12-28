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

// The tests of the last images' times (src/shared/client/frame_times.h): a slice's mean, one side without the other;
// the average of the graph, each image counting once; the slices older than the graph left out, their places taken by
// new ones; the graph's height, which a few hitches do not change.
#include "client.h"

#include <check.h>

#include <shared/client/frame_times.h>

#include <cstdint>

namespace {

using client_frame::FrameTimes;

constexpr std::int64_t kMs = 1'000'000;

void TestSlices()
{
    FrameTimes times;
    std::int64_t now = 1000 * kMs;
    CHECK(!times.Slice(now, 0).processor);
    CHECK(!times.Average(now).graphics);

    times.AddProcessor({.at = now, .length = 2 * kMs});
    times.AddProcessor({.at = now + kMs, .length = 4 * kMs});
    CHECK_EQUAL(times.Slice(now, 0).processor, 3.0F);
    CHECK(!times.Slice(now, 0).graphics);

    // the next slice: the one before is one slice old
    now += FrameTimes::kSliceLength;
    times.AddProcessor({.at = now, .length = 9 * kMs});
    times.AddGraphics({.at = now, .length = kMs / 2});
    CHECK_EQUAL(times.Slice(now, 0).graphics, 0.5F);
    CHECK_EQUAL(times.Slice(now, 1).processor, 3.0F);
    CHECK(!times.Slice(now, 2).processor);

    // three images, not two slices
    CHECK_EQUAL(times.Average(now).processor, 5.0F);
    CHECK_EQUAL(times.Average(now).graphics, 0.5F);
}

void TestOldSlices()
{
    FrameTimes times;
    const std::int64_t start = 1000 * kMs;
    times.AddProcessor({.at = start, .length = 7 * kMs});

    const std::int64_t last = start + (FrameTimes::kSlices - 1) * FrameTimes::kSliceLength;
    CHECK_EQUAL(times.Slice(last, FrameTimes::kSlices - 1).processor, 7.0F);
    CHECK_EQUAL(times.Average(last).processor, 7.0F);

    // out of the graph, though no image has taken its place
    const std::int64_t after = last + FrameTimes::kSliceLength;
    CHECK(!times.Slice(after, 0).processor);
    CHECK(!times.Slice(after, FrameTimes::kSlices).processor);
    CHECK(!times.Average(after).processor);

    times.AddProcessor({.at = after, .length = kMs});
    CHECK_EQUAL(times.Slice(after, 0).processor, 1.0F);
}

// the graph's height once some slices of one image each have been added, the last ones hitches
float HeightOf(std::int64_t time, int slices, std::int64_t hitch, int hitches)
{
    FrameTimes times;
    std::int64_t now = 1000 * kMs;

    for (int slice = 0; slice < slices; ++slice) {
        now += FrameTimes::kSliceLength;
        times.AddProcessor({.at = now, .length = slice < slices - hitches ? time : hitch});
        times.AddGraphics({.at = now, .length = kMs / 10});
    }

    return times.Height(now);
}

void TestHeight()
{
    CHECK_EQUAL(HeightOf(0, 0, 0, 0), 1.0F);
    CHECK_EQUAL(HeightOf(kMs, 96, 0, 0), 1.0F);
    CHECK_EQUAL(HeightOf(kMs + 100000, 96, 0, 0), 2.0F);
    CHECK_EQUAL(HeightOf(700 * kMs, 96, 0, 0), 100.0F);

    // a load, a screenshot: cut; a game that hitches more than one slice in twenty: shown whole
    CHECK_EQUAL(HeightOf(kMs, 96, 40 * kMs, 4), 1.0F);
    CHECK_EQUAL(HeightOf(kMs, 96, 40 * kMs, 10), 50.0F);
    CHECK_EQUAL(HeightOf(kMs, 1, 0, 0), 1.0F);

    // the graphics card the longer one
    FrameTimes times;
    times.AddProcessor({.at = 1000 * kMs, .length = kMs});
    times.AddGraphics({.at = 1000 * kMs, .length = 6 * kMs});
    CHECK_EQUAL(times.Height(1000 * kMs), 10.0F);
}

} // namespace

void RunFrameTimesTests()
{
    TestSlices();
    TestOldSlices();
    TestHeight();
}
