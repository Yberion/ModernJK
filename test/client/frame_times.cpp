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

// The tests of the last images' times (src/shared/client/frame_times.h): a slice's mean, one share without the others;
// the processor's time in the graph, the swap left out; the average, each image counting once; the slices older than the
// graph left out, their places taken by new ones; the graph's height and the average, which a load does not change.
#include "client.h"

#include <check.h>

#include <shared/client/frame_times.h>

#include <cstdint>

namespace {

using client_frame::FrameShare;
using client_frame::FrameTimes;
using client_frame::Summary;
using client_frame::Times;

constexpr std::int64_t kMs = 1'000'000;

void TestSlices()
{
    FrameTimes times;
    std::int64_t now = 1000 * kMs;
    CHECK(!times.Slice(now, 0).Of(FrameShare::Game));
    CHECK(!times.Summarize(now).average.Of(FrameShare::Graphics));

    times.Add(FrameShare::Game, {.at = now, .length = 2 * kMs});
    times.Add(FrameShare::Game, {.at = now + kMs, .length = 4 * kMs});
    CHECK_EQUAL(times.Slice(now, 0).Of(FrameShare::Game), 3.0F);
    CHECK(!times.Slice(now, 0).Of(FrameShare::Renderer));

    // the next slice: the one before is one slice old
    now += FrameTimes::kSliceLength;
    times.Add(FrameShare::Game, {.at = now, .length = 9 * kMs});
    times.Add(FrameShare::Graphics, {.at = now, .length = kMs / 2});
    CHECK_EQUAL(times.Slice(now, 0).Of(FrameShare::Graphics), 0.5F);
    CHECK_EQUAL(times.Slice(now, 1).Of(FrameShare::Game), 3.0F);
    CHECK(!times.Slice(now, 2).Of(FrameShare::Game));
}

void TestProcessor()
{
    FrameTimes times;
    times.Add(FrameShare::Game, {.at = 0, .length = 1 * kMs});
    times.Add(FrameShare::Renderer, {.at = 0, .length = 2 * kMs});
    times.Add(FrameShare::CardWait, {.at = 0, .length = 4 * kMs});
    times.Add(FrameShare::Swap, {.at = 0, .length = 16 * kMs});
    times.Add(FrameShare::Graphics, {.at = 0, .length = 5 * kMs});
    const Times slice = times.Slice(0, 0);
    CHECK_EQUAL(slice.Processor(), 7.0F);
    CHECK_EQUAL(slice.Longest(), 7.0F);
    CHECK_EQUAL(slice.Of(FrameShare::Swap), 16.0F);

    times.Add(FrameShare::Graphics, {.at = 0, .length = 15 * kMs});
    CHECK_EQUAL(times.Slice(0, 0).Longest(), 10.0F);
    CHECK_EQUAL(Times{}.Longest(), 0.0F);
}

void TestOldSlices()
{
    FrameTimes times;
    const std::int64_t start = 1000 * kMs;
    times.Add(FrameShare::Game, {.at = start, .length = 7 * kMs});

    const std::int64_t last = start + (FrameTimes::kSlices - 1) * FrameTimes::kSliceLength;
    CHECK_EQUAL(times.Slice(last, FrameTimes::kSlices - 1).Of(FrameShare::Game), 7.0F);
    CHECK_EQUAL(times.Summarize(last).average.Of(FrameShare::Game), 7.0F);

    // out of the graph, though no image has taken its place
    const std::int64_t after = last + FrameTimes::kSliceLength;
    CHECK(!times.Slice(after, 0).Of(FrameShare::Game));
    CHECK(!times.Slice(after, FrameTimes::kSlices).Of(FrameShare::Game));
    CHECK(!times.Summarize(after).average.Of(FrameShare::Game));

    times.Add(FrameShare::Game, {.at = after, .length = kMs});
    CHECK_EQUAL(times.Slice(after, 0).Of(FrameShare::Game), 1.0F);
}

// the graph's numbers once some slices have been added, two images each, the last ones hitches of one image
Summary SummaryOf(std::int64_t time, int slices, std::int64_t hitch, int hitches)
{
    FrameTimes times;
    std::int64_t now = 1000 * kMs;

    for (int slice = 0; slice < slices; ++slice) {
        now += FrameTimes::kSliceLength;

        if (slice < slices - hitches) {
            times.Add(FrameShare::Game, {.at = now, .length = time});
            times.Add(FrameShare::Game, {.at = now, .length = time});
        }
        else {
            times.Add(FrameShare::Game, {.at = now, .length = hitch});
        }

        times.Add(FrameShare::Graphics, {.at = now, .length = kMs / 10});
    }

    return times.Summarize(now);
}

void TestSummary()
{
    CHECK_EQUAL(SummaryOf(0, 0, 0, 0).height, 1.0F);
    CHECK_EQUAL(SummaryOf(kMs, 96, 0, 0).height, 1.0F);
    CHECK_EQUAL(SummaryOf(kMs + 100000, 96, 0, 0).height, 2.0F);
    CHECK_EQUAL(SummaryOf(700 * kMs, 96, 0, 0).height, 100.0F);
    CHECK_EQUAL(SummaryOf(kMs, 1, 0, 0).height, 1.0F);

    // a load of three seconds: neither the height nor the average hold it, from the second slice after it
    const Summary load = SummaryOf(kMs, 3, 3000 * kMs, 1);
    CHECK_EQUAL(load.height, 1.0F);
    CHECK_EQUAL(load.average.Of(FrameShare::Game), 1.0F);
    CHECK_EQUAL(SummaryOf(kMs, 96, 40 * kMs, 4).average.Of(FrameShare::Game), 1.0F);

    // a game that hitches more than one slice in twenty: in both
    const Summary hitching = SummaryOf(kMs, 96, 40 * kMs, 10);
    CHECK_EQUAL(hitching.height, 50.0F);
    CHECK(hitching.average.Of(FrameShare::Game) > 1.5F);

    // each image counts once, not each slice: three images of 1, 1 and 4 ms, and a longer slice left out
    FrameTimes times;
    times.Add(FrameShare::Game, {.at = 0, .length = kMs});
    times.Add(FrameShare::Game, {.at = 0, .length = kMs});
    times.Add(FrameShare::Game, {.at = FrameTimes::kSliceLength, .length = 4 * kMs});
    times.Add(FrameShare::Game, {.at = 2 * FrameTimes::kSliceLength, .length = 30 * kMs});
    CHECK_EQUAL(times.Summarize(2 * FrameTimes::kSliceLength).average.Of(FrameShare::Game), 2.0F);
}

} // namespace

void RunFrameTimesTests()
{
    TestSlices();
    TestProcessor();
    TestOldSlices();
    TestSummary();
}
