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

// cg_frame_rate.h -- the frames a second cg_drawFPS shows, the same in the three games: the frames counted over the
// last eight tenths of a second or so, divided by the time they took. The clock gives whole milliseconds, a seventh of a
// frame at 144 frames a second: read at the two ends of that time only, its rounding is one part in 800, so that a
// steady rate is shown as it is.
// Example: at each frame drawn, the clock in milliseconds:
//     static cg_frame_rate::Counter counter;
//     const int fps = counter.OnFrame(cgi_Milliseconds()); // 144
#pragma once

#include <array>
#include <cstddef>

namespace cg_frame_rate {

// how often the rate is counted again, in milliseconds: often enough to follow the game, seldom enough to be read
inline constexpr int kInterval = 50;
// how many of these times the frames are counted over
inline constexpr std::size_t kIntervals = 16;

// The frames drawn, counted as they are.
class Counter {
public:
    // A frame drawn at a time in milliseconds: the frames a second, 0 until the first interval has passed.
    [[nodiscard]] int OnFrame(int now) noexcept
    {
        ++frames_;
        const Mark& last = marks_[(count_ + marks_.size() - 1) % marks_.size()];

        if (count_ != 0 && now - last.time < kInterval) {
            return rate_;
        }

        // the oldest mark kept, which this one replaces once they are all taken
        const Mark oldest = count_ < marks_.size() ? marks_.front() : marks_[count_ % marks_.size()];
        marks_[count_ % marks_.size()] = {.time = now, .frames = frames_};

        if (count_ != 0) {
            const int elapsed = now - oldest.time;
            rate_ = ((frames_ - oldest.frames) * 1000 + elapsed / 2) / elapsed;
        }

        ++count_;
        return rate_;
    }

private:
    // when an interval began, and the frames drawn until then
    struct Mark {
        int time = 0;
        int frames = 0;
    };

    std::array<Mark, kIntervals> marks_{};
    // the marks made since the start; the frames drawn since the start; the rate shown
    std::size_t count_ = 0;
    int frames_ = 0;
    int rate_ = 0;
};

} // namespace cg_frame_rate
