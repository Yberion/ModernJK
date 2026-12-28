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

// frame_times.h -- how long the processor and the graphics card work on each image, kept for the graph cl_frameGraph
// draws. The two work at the same time, each on its own image: the longer of the two sets the frame rate, so a work
// moved from the one to the other is a gain only if the longer one gets shorter. The times are kept by slices of real
// time, not by images, so that the graph covers the same span at every frame rate; a slice gives the mean of its images.
// Example: at 125 images a second, the processor working 2 ms on each and the graphics card 0.5:
//     times.AddProcessor({.at = now, .length = 2'000'000});
//     times.AddGraphics({.at = now, .length = 500'000});
//     times.Slice(now, 0);  // processor 2.0, graphics 0.5, in milliseconds
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace client_frame {

// An image's time and when it was known, on the client's clock, in nanoseconds. The graphics card's is known some
// images after the processor's.
struct Measure {
    std::int64_t at = 0;
    std::int64_t length = 0;
};

// The mean times of some images, in milliseconds; none where nothing was measured.
struct Times {
    std::optional<float> processor;
    std::optional<float> graphics;
};

// The times of the last images.
class FrameTimes {
public:
    // the slices kept, and how long each is in nanoseconds: 4.8 seconds in all
    static constexpr int kSlices = 96;
    static constexpr std::int64_t kSliceLength = 50'000'000;

    // An image's time on each side.
    void AddProcessor(Measure image) noexcept;
    void AddGraphics(Measure image) noexcept;

    // The slice of a time some slices ago, 0 for the one of now.
    [[nodiscard]] Times Slice(std::int64_t now, int age) const noexcept;

    // All the slices kept, each image counting once.
    [[nodiscard]] Times Average(std::int64_t now) const noexcept;

    // The graph's height in milliseconds: 1, 2, 5, 10, 20, 50 or 100, the first that holds 19 slices of 20. A hitch is
    // cut at the top rather than leaving the rest of the graph flat.
    [[nodiscard]] float Height(std::int64_t now) const noexcept;

private:
    // the images of one side in a slice
    struct Sum {
        std::int64_t time = 0;
        int images = 0;
    };

    struct Record {
        // the slice's number since the clock's start, which tells it from an older one at the same place
        std::int64_t number = -1;
        Sum processor;
        Sum graphics;
    };

    [[nodiscard]] Record& Current(std::int64_t now) noexcept;
    [[nodiscard]] const Record* Find(std::int64_t now, int age) const noexcept;

    std::array<Record, static_cast<std::size_t>(kSlices)> records_{};
};

} // namespace client_frame
