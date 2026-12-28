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

// The tests of src/shared/cgame/cg_frame_rate.h: a steady rate shown as it is at every frame, on a clock of whole
// milliseconds; a new rate shown once the old frames are out of the count; a stop of the game counted.
// Usage: modernjk_test_frame_rate; prints each failed check, exits with their count.
#include <shared/cgame/cg_frame_rate.h>

#include <check.h>

#include <fmt/base.h>

#include <cstdint>

namespace {

constexpr std::int64_t kSecond = 1'000'000'000;

// Draws frames at a rate for some seconds, from a time in nanoseconds that it moves on: how many frames of the last of
// these seconds showed another rate.
int WrongFrames(cg_frame_rate::Counter& counter, std::int64_t& time, int rate, int seconds)
{
    int wrong = 0;

    for (int frame = 0; frame < rate * seconds; ++frame) {
        time += kSecond / rate;
        const int shown = counter.OnFrame(static_cast<int>(time / 1'000'000));

        if (frame >= rate * (seconds - 1) && shown != rate) {
            ++wrong;
        }
    }

    return wrong;
}

void TestSteadyRates()
{
    for (const int rate : {30, 60, 85, 100, 125, 144, 165, 240, 333}) {
        cg_frame_rate::Counter counter;
        std::int64_t time = 5 * kSecond;
        CHECK_EQUAL(counter.OnFrame(static_cast<int>(time / 1'000'000)), 0);
        CHECK_EQUAL(WrongFrames(counter, time, rate, 10), 0);
    }
}

void TestRateChanged()
{
    cg_frame_rate::Counter counter;
    std::int64_t time = 0;
    CHECK_EQUAL(WrongFrames(counter, time, 144, 3), 0);
    CHECK_EQUAL(WrongFrames(counter, time, 60, 3), 0);

    // the game stops for a second: counted, then out of the count
    time += kSecond;
    CHECK(counter.OnFrame(static_cast<int>(time / 1'000'000)) < 40);
    CHECK_EQUAL(WrongFrames(counter, time, 60, 3), 0);
}

} // namespace

int main()
{
    TestSteadyRates();
    TestRateChanged();

    fmt::println("{} failed check(s)", ::test::failures);
    return ::test::failures;
}
