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
// Its times are std::chrono::nanoseconds: a length, or an instant as the time since the program's clock's origin
// (Sys_Nanoseconds); the engine converts its own at the call.
#pragma once

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <utility>

// The length of a frame for a limit of fps frames a second; a limit of 0 or less is none, which keeps the floor of a
// millisecond (a thousand frames a second) the engine always had.
[[nodiscard]] constexpr std::chrono::nanoseconds Com_FramePeriod(int fps) noexcept
{
    constexpr std::chrono::nanoseconds kSecond = std::chrono::seconds{1};
    return fps > 0 ? kSecond / fps : std::chrono::milliseconds{1};
}

// The last frame: the deadline it waited for, and the time it started (at or after its deadline).
struct LastFrame {
    std::chrono::nanoseconds deadline{};
    std::chrono::nanoseconds started{};
};

// The deadline of the next frame after the last one, period the length of a frame now.
[[nodiscard]] constexpr std::chrono::nanoseconds Com_NextFrameDeadline(const LastFrame& last, std::chrono::nanoseconds period) noexcept
{
    return std::max(last.deadline, last.started - period) + period;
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
//     const std::chrono::nanoseconds sleep = lateness.SleepFor(deadline - now); // 0: spin to the deadline
//     ... sleep that long, read the clock: woke ...
//     lateness.Record({.asked = sleep, .lasted = woke - now, .end = woke});
class SleepLateness {
public:
    static constexpr std::size_t kMostIgnored = 4;

    // A sleep: how long it was asked for, how long it lasted, and when it ended, on the program's clock.
    struct Sleep {
        std::chrono::nanoseconds asked{};
        std::chrono::nanoseconds lasted{};
        std::chrono::nanoseconds end{};
    };

    // ignored: how many of the latest sleeps of each span are left out, kMostIgnored at most; 0 keeps every sleep.
    constexpr explicit SleepLateness(std::size_t ignored) noexcept : ignored_(std::min(ignored, kMostIgnored)) {}

    // How long to sleep when left remains to the deadline; 0 when the rest is to be spun.
    [[nodiscard]] constexpr std::chrono::nanoseconds SleepFor(std::chrono::nanoseconds left) const noexcept
    {
        const std::chrono::nanoseconds lateness = Lateness();
        return left > lateness ? left - lateness : std::chrono::nanoseconds{0};
    }

    // A sleep counted, its lateness up to kMost, in the span of kSpan its end is in. The spans are those of the clock,
    // the first from its origin.
    constexpr void Record(const Sleep& sleep) noexcept
    {
        if (const std::int64_t span = sleep.end / kSpan; span != span_) {
            previous_ = current_;
            current_.fill(std::chrono::nanoseconds{0});
            span_ = span;
        }
        std::chrono::nanoseconds lateness = std::clamp(sleep.lasted - sleep.asked, std::chrono::nanoseconds{0}, kMost);
        for (std::chrono::nanoseconds& kept : current_) { // in order, the latest first
            if (lateness > kept) {
                std::swap(lateness, kept);
            }
        }
    }

    // The largest lateness of the sleeps of the span now is in and of the one recorded before it, each less the
    // latest ones it leaves out.
    [[nodiscard]] constexpr std::chrono::nanoseconds Lateness() const noexcept { return std::max(previous_[ignored_], current_[ignored_]); }

private:
    static constexpr std::chrono::nanoseconds kSpan = std::chrono::seconds{5};
    static constexpr std::chrono::nanoseconds kMost =
        std::chrono::milliseconds{1}; // the most a sleep's lateness counts, and the lateness until a span is known

    // a span's kMostIgnored + 1 latest sleeps, the latest first: the one after those left out is the span's lateness
    using Latest = std::array<std::chrono::nanoseconds, kMostIgnored + 1>;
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
