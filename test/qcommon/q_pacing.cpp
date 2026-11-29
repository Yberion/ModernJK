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

// The tests of src/shared/qcommon/q_pacing.h: the frame's length for a limit; the deadlines kept at the period
// whatever the lateness of each wake; a late frame caught up by at most one period; ten seconds of frames lasting ten
// seconds; the wait's sleep short of the deadline by the system's lateness of the last seconds of sleeps.
// Usage: modernjk_test_pacing; prints each failed check, exits with their count.
#include <shared/qcommon/q_pacing.h>

#include <check.h>

#include <fmt/base.h>

#include <cstdint>

namespace {

constexpr std::int64_t kMillisecond = 1'000'000;
constexpr std::int64_t kSecond = 1'000'000'000;

void TestPeriod()
{
    CHECK_EQUAL(Com_FramePeriod(125), 8 * kMillisecond);
    CHECK_EQUAL(Com_FramePeriod(144), 6'944'444);
    CHECK_EQUAL(Com_FramePeriod(333), 3'003'003);
    CHECK_EQUAL(Com_FramePeriod(0), kMillisecond);
    CHECK_EQUAL(Com_FramePeriod(-5), kMillisecond);
}

// a wake later than its deadline does not move the next one
void TestLateWakeNotCarried()
{
    constexpr std::int64_t period = 8 * kMillisecond;
    std::int64_t deadline = Com_NextFrameDeadline(0, 0, period);
    CHECK_EQUAL(deadline, period);
    for (int frame = 2; frame <= 10; ++frame) {
        deadline = Com_NextFrameDeadline(deadline, deadline + 300000, period); // each wake 0.3 ms late
        CHECK_EQUAL(deadline, frame * period);
    }
}

// a frame that starts late is caught up by a shorter wait, by at most one period
void TestCatchUp()
{
    constexpr std::int64_t period = 10 * kMillisecond;
    // started 5 ms late (a frame of 15 ms before it): the next deadline stays on the period
    CHECK_EQUAL(Com_NextFrameDeadline(20 * kMillisecond, 25 * kMillisecond, period), 30 * kMillisecond);
    // started 30 ms late: the next frame starts at once, one frame to catch up, then the period again
    std::int64_t deadline = Com_NextFrameDeadline(20 * kMillisecond, 50 * kMillisecond, period);
    CHECK_EQUAL(deadline, 50 * kMillisecond);
    deadline = Com_NextFrameDeadline(deadline, 50 * kMillisecond, period);
    CHECK_EQUAL(deadline, 60 * kMillisecond);
}

// a limit that changes (the window losing the focus) takes the new period from the last frame's start
void TestPeriodChange()
{
    const std::int64_t deadline = Com_NextFrameDeadline(80 * kMillisecond, 80 * kMillisecond, Com_FramePeriod(30));
    CHECK_EQUAL(deadline, 80 * kMillisecond + 33'333'333);
    CHECK_EQUAL(Com_NextFrameDeadline(deadline, deadline, Com_FramePeriod(125)), deadline + 8 * kMillisecond);
}

// the deadline of ten seconds of frames, each woken 0.2 ms late
std::int64_t TenSecondsOfFrames(int fps)
{
    const std::int64_t period = Com_FramePeriod(fps);
    std::int64_t deadline = 0;
    for (int frame = 0; frame < fps * 10; ++frame) {
        deadline = Com_NextFrameDeadline(deadline, deadline + 200000, period);
    }
    return deadline;
}

// ten seconds of frames last ten seconds, less under a nanosecond per frame (the period is cut to the nanosecond)
void TestRate()
{
    for (const int fps : {100, 125, 144, 165, 240, 333}) {
        const std::int64_t deadline = TenSecondsOfFrames(fps);
        CHECK(deadline <= 10 * kSecond);
        CHECK(deadline > 10 * kSecond - std::int64_t{fps} * 10);
    }
}

// count sleeps of a millisecond that each woke late nanoseconds late, a millisecond apart from at
void Sleeps(SleepLateness& lateness, std::int64_t count, std::int64_t late, std::int64_t at)
{
    for (std::int64_t sleep = 0; sleep < count; ++sleep) {
        lateness.Record(kMillisecond, kMillisecond + late, at + sleep * kMillisecond);
    }
}

// the wait's sleep: a millisecond short of the deadline until a span of 5 s of sleeps is known, then the lateness of
// the current span and of the one before, each less its four latest sleeps, or none left out; a wait shorter than it spun whole; a
// sleep that lasted less than asked counted as on time; a sleep more than a millisecond late counted as a millisecond
// late
void TestSleepLateness()
{
    constexpr std::int64_t kGrid = 507000; // Windows' grid of 0.5 ms
    SleepLateness lateness{4};
    CHECK_EQUAL(lateness.SleepFor(5 * kMillisecond), 4 * kMillisecond);
    Sleeps(lateness, 10, kGrid, 1 * kSecond);
    Sleeps(lateness, 10, kGrid, 6 * kSecond);
    CHECK_EQUAL(lateness.Lateness(), kMillisecond); // the first span, where the sleeps began, not known whole
    Sleeps(lateness, 10, kGrid, 11 * kSecond);
    CHECK_EQUAL(lateness.Lateness(), kGrid);
    CHECK_EQUAL(lateness.SleepFor(5 * kMillisecond), 5 * kMillisecond - kGrid);
    CHECK_EQUAL(lateness.SleepFor(400000), 0);

    // sleeps that wake on time for a moment do not bring it down: the next one on the grid would come late
    Sleeps(lateness, 300, 30000, 12 * kSecond);
    CHECK_EQUAL(lateness.Lateness(), kGrid);

    // four sleeps much later in a span are the scheduler's, left out; a fifth makes it the system's lateness
    Sleeps(lateness, 10, 100000, 16 * kSecond);
    Sleeps(lateness, 4, 800000, 17 * kSecond);
    CHECK_EQUAL(lateness.Lateness(), kGrid); // the span before's
    Sleeps(lateness, 1, 800000, 18 * kSecond);
    CHECK_EQUAL(lateness.Lateness(), 800000);
    Sleeps(lateness, 10, 100000, 21 * kSecond);
    CHECK_EQUAL(lateness.Lateness(), 800000); // the span before's
    Sleeps(lateness, 10, 100000, 26 * kSecond);
    CHECK_EQUAL(lateness.Lateness(), 100000);

    Sleeps(lateness, 10, -50, 31 * kSecond);
    Sleeps(lateness, 10, -50, 36 * kSecond);
    CHECK_EQUAL(lateness.Lateness(), 0);
    CHECK_EQUAL(lateness.SleepFor(kMillisecond), kMillisecond);

    Sleeps(lateness, 5, 6 * kMillisecond, 37 * kSecond); // wakes 6 ms late: each counted a millisecond
    CHECK_EQUAL(lateness.Lateness(), kMillisecond);
    CHECK_EQUAL(lateness.SleepFor(2 * kMillisecond), kMillisecond); // a wait longer than a millisecond still sleeps

    // with no sleep left out, one sleep much later is kept at once, for its span and the next
    SleepLateness every{0};
    Sleeps(every, 10, kGrid, 1 * kSecond);
    Sleeps(every, 10, kGrid, 6 * kSecond);
    Sleeps(every, 10, kGrid, 11 * kSecond);
    CHECK_EQUAL(every.Lateness(), kGrid);
    Sleeps(every, 1, 800000, 12 * kSecond);
    CHECK_EQUAL(every.Lateness(), 800000);
    Sleeps(every, 10, 100000, 16 * kSecond);
    CHECK_EQUAL(every.Lateness(), 800000);
    Sleeps(every, 10, 100000, 21 * kSecond);
    CHECK_EQUAL(every.Lateness(), 100000);
}

} // namespace

int main()
{
    TestPeriod();
    TestLateWakeNotCarried();
    TestCatchUp();
    TestPeriodChange();
    TestRate();
    TestSleepLateness();
    fmt::println("{} failed check(s)", ::test::failures);
    return ::test::failures;
}
