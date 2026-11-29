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

#include <chrono>
#include <cstdint>

namespace {

using std::chrono::nanoseconds;
using namespace std::chrono_literals;

void TestPeriod()
{
    CHECK_EQUAL(Com_FramePeriod(125), 8ms);
    CHECK_EQUAL(Com_FramePeriod(144), 6'944'444ns);
    CHECK_EQUAL(Com_FramePeriod(333), 3'003'003ns);
    CHECK_EQUAL(Com_FramePeriod(0), 1ms);
    CHECK_EQUAL(Com_FramePeriod(-5), 1ms);
}

// a wake later than its deadline does not move the next one
void TestLateWakeNotCarried()
{
    constexpr nanoseconds period = 8ms;
    nanoseconds deadline = Com_NextFrameDeadline({}, period);
    CHECK_EQUAL(deadline, period);
    for (int frame = 2; frame <= 10; ++frame) {
        deadline = Com_NextFrameDeadline({.deadline = deadline, .started = deadline + 300us}, period); // each wake 0.3 ms late
        CHECK_EQUAL(deadline, frame * period);
    }
}

// a frame that starts late is caught up by a shorter wait, by at most one period
void TestCatchUp()
{
    constexpr nanoseconds period = 10ms;
    // started 5 ms late (a frame of 15 ms before it): the next deadline stays on the period
    CHECK_EQUAL(Com_NextFrameDeadline({.deadline = 20ms, .started = 25ms}, period), 30ms);
    // started 30 ms late: the next frame starts at once, one frame to catch up, then the period again
    nanoseconds deadline = Com_NextFrameDeadline({.deadline = 20ms, .started = 50ms}, period);
    CHECK_EQUAL(deadline, 50ms);
    deadline = Com_NextFrameDeadline({.deadline = deadline, .started = 50ms}, period);
    CHECK_EQUAL(deadline, 60ms);
}

// a limit that changes (the window losing the focus) takes the new period from the last frame's start
void TestPeriodChange()
{
    const nanoseconds deadline = Com_NextFrameDeadline({.deadline = 80ms, .started = 80ms}, Com_FramePeriod(30));
    CHECK_EQUAL(deadline, 80ms + 33'333'333ns);
    CHECK_EQUAL(Com_NextFrameDeadline({.deadline = deadline, .started = deadline}, Com_FramePeriod(125)), deadline + 8ms);
}

// the deadline of ten seconds of frames, each woken 0.2 ms late
nanoseconds TenSecondsOfFrames(int fps)
{
    const nanoseconds period = Com_FramePeriod(fps);
    nanoseconds deadline{};
    for (int frame = 0; frame < fps * 10; ++frame) {
        deadline = Com_NextFrameDeadline({.deadline = deadline, .started = deadline + 200us}, period);
    }
    return deadline;
}

// ten seconds of frames last ten seconds, less under a nanosecond per frame (the period is cut to the nanosecond)
void TestRate()
{
    for (const int fps : {100, 125, 144, 165, 240, 333}) {
        const nanoseconds deadline = TenSecondsOfFrames(fps);
        CHECK(deadline <= 10s);
        CHECK(deadline > 10s - nanoseconds{std::int64_t{fps} * 10});
    }
}

// count sleeps of a millisecond that each woke late nanoseconds late, a millisecond apart from at
void Sleeps(SleepLateness& lateness, std::int64_t count, nanoseconds late, nanoseconds at)
{
    for (std::int64_t sleep = 0; sleep < count; ++sleep) {
        lateness.Record({.asked = 1ms, .lasted = 1ms + late, .end = at + (sleep * 1ms)});
    }
}

// the wait's sleep: a millisecond short of the deadline until a span of 5 s of sleeps is known, then the lateness of
// the current span and of the one before, each less its four latest sleeps, or none left out; a wait shorter than it spun whole; a
// sleep that lasted less than asked counted as on time; a sleep more than a millisecond late counted as a millisecond
// late
void TestSleepLateness()
{
    constexpr nanoseconds kGrid = 507us; // Windows' grid of 0.5 ms
    SleepLateness lateness{4};
    CHECK_EQUAL(lateness.SleepFor(5ms), 4ms);
    Sleeps(lateness, 10, kGrid, 1s);
    Sleeps(lateness, 10, kGrid, 6s);
    CHECK_EQUAL(lateness.Lateness(), 1ms); // the first span, where the sleeps began, not known whole
    Sleeps(lateness, 10, kGrid, 11s);
    CHECK_EQUAL(lateness.Lateness(), kGrid);
    CHECK_EQUAL(lateness.SleepFor(5ms), 5ms - kGrid);
    CHECK_EQUAL(lateness.SleepFor(400us), 0ns);

    // sleeps that wake on time for a moment do not bring it down: the next one on the grid would come late
    Sleeps(lateness, 300, 30us, 12s);
    CHECK_EQUAL(lateness.Lateness(), kGrid);

    // four sleeps much later in a span are the scheduler's, left out; a fifth makes it the system's lateness
    Sleeps(lateness, 10, 100us, 16s);
    Sleeps(lateness, 4, 800us, 17s);
    CHECK_EQUAL(lateness.Lateness(), kGrid); // the span before's
    Sleeps(lateness, 1, 800us, 18s);
    CHECK_EQUAL(lateness.Lateness(), 800us);
    Sleeps(lateness, 10, 100us, 21s);
    CHECK_EQUAL(lateness.Lateness(), 800us); // the span before's
    Sleeps(lateness, 10, 100us, 26s);
    CHECK_EQUAL(lateness.Lateness(), 100us);

    Sleeps(lateness, 10, -50ns, 31s);
    Sleeps(lateness, 10, -50ns, 36s);
    CHECK_EQUAL(lateness.Lateness(), 0ns);
    CHECK_EQUAL(lateness.SleepFor(1ms), 1ms);

    Sleeps(lateness, 5, 6ms, 37s); // wakes 6 ms late: each counted a millisecond
    CHECK_EQUAL(lateness.Lateness(), 1ms);
    CHECK_EQUAL(lateness.SleepFor(2ms), 1ms); // a wait longer than a millisecond still sleeps

    // with no sleep left out, one sleep much later is kept at once, for its span and the next
    SleepLateness every{0};
    Sleeps(every, 10, kGrid, 1s);
    Sleeps(every, 10, kGrid, 6s);
    Sleeps(every, 10, kGrid, 11s);
    CHECK_EQUAL(every.Lateness(), kGrid);
    Sleeps(every, 1, 800us, 12s);
    CHECK_EQUAL(every.Lateness(), 800us);
    Sleeps(every, 10, 100us, 16s);
    CHECK_EQUAL(every.Lateness(), 800us);
    Sleeps(every, 10, 100us, 21s);
    CHECK_EQUAL(every.Lateness(), 100us);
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
