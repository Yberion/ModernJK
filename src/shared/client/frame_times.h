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
// draws. The two work at the same time, each on its own image, unless the processor waits for the card in the middle of
// one: the longer of the two holds the frame rate, so a work moved from the one to the other is a gain only if the
// longer one gets shorter. The processor's time is kept in parts, to tell what a renderer can change from what it
// cannot. The times are kept by slices of real time, not by images, so that the graph covers the same span at every
// frame rate; a slice gives the mean of its images.
// Example: at 125 images a second, 1 ms of game, 1 ms of renderer and 0.5 ms of graphics card for each:
//     times.Add(FrameShare::Game, {.at = now, .length = 1'000'000});
//     times.Add(FrameShare::Renderer, {.at = now, .length = 1'000'000});
//     times.Add(FrameShare::Graphics, {.at = now, .length = 500'000});
//     times.Slice(now, 0).Of(FrameShare::Graphics);  // 0.5, in milliseconds
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>

namespace client_frame {

// What an image's time is made of. The first four follow one another on the processor's main thread; the last is the
// graphics card's own.
enum class FrameShare { Game, Renderer, CardWait, Swap, Graphics, Count };

// A share's place in an array of them all.
[[nodiscard]] constexpr std::size_t PlaceOf(FrameShare share) noexcept
{
    return static_cast<std::size_t>(std::to_underlying(share));
}

inline constexpr std::size_t kShares = PlaceOf(FrameShare::Count);

// An image's time on one share and when it was known, on the client's clock, in nanoseconds. The graphics card's is
// known some images after the processor's.
struct Measure {
    std::int64_t at = 0;
    std::int64_t length = 0;
};

// The mean times of some images, in milliseconds; none where nothing was measured.
struct Times {
    std::array<std::optional<float>, kShares> means{};

    [[nodiscard]] std::optional<float> Of(FrameShare share) const noexcept { return means[PlaceOf(share)]; }

    // The processor's time in the graph: the game, the renderer and its waits for the card. The swap is left out: with
    // the vertical sync it is the wait for the screen.
    [[nodiscard]] float Processor() const noexcept;

    // The longer of the processor's time and the graphics card's.
    [[nodiscard]] float Longest() const noexcept;
};

// The graph's numbers.
struct Summary {
    // the mean of the images of 19 slices of 20, the longest slices left out: a load or a screenshot, an image of tens or
    // thousands of milliseconds, would else hide the others for as long as the graph holds it
    Times average;
    // the graph's height in milliseconds: 1, 2, 5, 10, 20, 50 or 100, the first that holds these slices; a longer one is
    // cut at the top
    float height = 0.0F;
};

// The times of the last images.
class FrameTimes {
public:
    // the slices kept, and how long each is in nanoseconds: 4.8 seconds in all
    static constexpr int kSlices = 96;
    static constexpr std::int64_t kSliceLength = 50'000'000;

    void Add(FrameShare share, Measure image) noexcept;

    // The slice of a time some slices ago, 0 for the one of now.
    [[nodiscard]] Times Slice(std::int64_t now, int age) const noexcept;

    [[nodiscard]] Summary Summarize(std::int64_t now) const noexcept;

private:
    // the images of one share in a slice
    struct Sum {
        std::int64_t time = 0;
        int images = 0;
    };

    using Sums = std::array<Sum, kShares>;

    struct Record {
        // the slice's number since the clock's start, which tells it from an older one at the same place
        std::int64_t number = -1;
        Sums sums{};
    };

    [[nodiscard]] static Times Mean(const Sums& sums) noexcept;
    [[nodiscard]] const Record* Find(std::int64_t now, int age) const noexcept;

    std::array<Record, static_cast<std::size_t>(kSlices)> records_{};
};

} // namespace client_frame
