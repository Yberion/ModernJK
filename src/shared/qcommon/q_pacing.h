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

// q_pacing.h -- when the main loop's next frame starts, for a frame rate limited to one frame per period, on the
// program's clock in nanoseconds, and how long its wait sleeps before it spins (SleepLateness, below). The deadline is the previous one plus the period, so
// that the frames keep the rate exactly (whole milliseconds, 1000 / com_maxfps, made 144 frames a second 166). A frame that starts late, after a long one, is
// caught up by a shorter wait, by at most one period, as Godot's limiter does: after a hitch the frames do not run without a limit to make up the time lost.
#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>

// The length of a frame for a limit of fps frames a second; a limit of 0 or less is none, which keeps the floor of a
// millisecond (a thousand frames a second) the engine always had.
[[nodiscard]] constexpr std::int64_t Com_FramePeriod(int fps) noexcept
{
    constexpr std::int64_t kSecond = 1'000'000'000;
    return fps > 0 ? kSecond / fps : kSecond / 1000;
}

// The deadline of the next frame: deadline is the one the last frame waited for, started the time that frame started
// (at or after its deadline), period the length of a frame now.
[[nodiscard]] constexpr std::int64_t Com_NextFrameDeadline(std::int64_t deadline, std::int64_t started, std::int64_t period) noexcept
{
    return std::max(deadline, started - period) + period;
}

// How late the system's sleep wakes, kept from one wait to the next: the main loop's wait sleeps until its deadline
// less this lateness, then spins over what is left, and spins the whole of a wait shorter than it, so that it wakes on
// time at every frame rate. The lateness depends on the machine and on the moment: Windows' waitable timer of high
// resolution wakes 20 to 60 us late for a while, then anywhere on a grid of 0.5 ms, and back, by itself (the
// development machine); Linux's sleep wakes 50 to 100 us late; SDL_DelayPrecise learns it within one call only, so a
// wait shorter than a millisecond and a half woke up to 0.5 ms late.
// The lateness kept is that of the last 5 to 10 seconds of sleeps: forgotten sooner, each wake on the grid after a
// moment of exact ones came late. The latest sleeps of each span of 5 seconds can be left out (the constructor's
// ignored), where a sleep much later than the others, a few times in a span, is the scheduler's, which the margin does
// not foresee, and not the system's sleep's own. Until a span of sleeps is known the lateness is taken as a
// millisecond.
// A sleep's lateness is counted up to a millisecond: kept whole, a burst of later wakes would have every shorter wait
// spun, none sleeping to bring it down again. So a wait never spins more than a millisecond, and a wait longer than a
// millisecond always sleeps.
// Example:
//     SleepLateness lateness{4};
//     const std::int64_t sleep = lateness.SleepFor(deadline - now); // 0: spin to the deadline
//     ... sleep that long, read the clock: woke ...
//     lateness.Record(sleep, woke - now, woke);
class SleepLateness {
public:
    static constexpr std::size_t kMostIgnored = 4;

    // ignored: how many of the latest sleeps of each span are left out, kMostIgnored at most; 0 keeps every sleep.
    constexpr explicit SleepLateness(std::size_t ignored) noexcept : ignored_(std::min(ignored, kMostIgnored)) {}

    // How long to sleep when left nanoseconds remain to the deadline; 0 when the rest is to be spun.
    [[nodiscard]] constexpr std::int64_t SleepFor(std::int64_t left) const noexcept
    {
        const std::int64_t lateness = Lateness();
        return left > lateness ? left - lateness : 0;
    }

    // A sleep asked for asked nanoseconds lasted lasted and ended at now, on the program's clock: counted, up to kMost,
    // in the span of kSpan now is in. The spans are those of the clock, the first from its origin.
    constexpr void Record(std::int64_t asked, std::int64_t lasted, std::int64_t now) noexcept
    {
        if (const std::int64_t span = now / kSpan; span != span_) {
            previous_ = current_;
            current_.fill(0);
            span_ = span;
        }
        std::int64_t lateness = std::clamp<std::int64_t>(lasted - asked, 0, kMost);
        for (std::int64_t& kept : current_) { // in order, the latest first
            if (lateness > kept) {
                std::swap(lateness, kept);
            }
        }
    }

    // The largest lateness of the sleeps of the span now is in and of the one recorded before it, each less the
    // latest ones it leaves out.
    [[nodiscard]] constexpr std::int64_t Lateness() const noexcept { return std::max(previous_[ignored_], current_[ignored_]); }

private:
    static constexpr std::int64_t kSpan = 5'000'000'000;
    static constexpr std::int64_t kMost = 1'000'000; // the most a sleep's lateness counts, and the lateness until a span is known

    // a span's kMostIgnored + 1 latest sleeps, the latest first: the one after those left out is the span's lateness
    using Latest = std::array<std::int64_t, kMostIgnored + 1>;
    static constexpr Latest kUnknown = [] {
        Latest unknown{};
        unknown.fill(kMost);
        return unknown;
    }();

    Latest previous_ = kUnknown; // the span recorded before the current one
    Latest current_ = kUnknown;  // the current span so far
    std::int64_t span_ = 0;      // the current span's number
    std::size_t ignored_;        // the latest sleeps of a span left out
};
