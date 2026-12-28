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

// frame_times.cpp -- the slices are a ring: a slice's place is its number modulo their count, and the record there is
// emptied when another number takes it.
#include "frame_times.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace client_frame {

namespace {

// a millisecond in nanoseconds
constexpr float kMillisecond = 1'000'000.0F;

// the heights of the graph, and the share of its slices it holds whole: 19 of 20
constexpr std::array kHeights{1.0F, 2.0F, 5.0F, 10.0F, 20.0F, 50.0F, 100.0F};
constexpr std::size_t kHeldSlices = 19;
constexpr std::size_t kOutOfSlices = 20;

} // namespace

float Times::Processor() const noexcept
{
    return Of(FrameShare::Game).value_or(0.0F) + Of(FrameShare::Renderer).value_or(0.0F) + Of(FrameShare::CardWait).value_or(0.0F);
}

float Times::Longest() const noexcept
{
    return std::max(Processor(), Of(FrameShare::Graphics).value_or(0.0F));
}

const FrameTimes::Record* FrameTimes::Find(std::int64_t now, int age) const noexcept
{
    const std::int64_t number = (now / kSliceLength) - age;

    if (number < 0 || age < 0 || age >= kSlices) {
        return nullptr;
    }

    const Record& record = records_[static_cast<std::size_t>(number % kSlices)];
    return record.number == number ? &record : nullptr;
}

void FrameTimes::Add(FrameShare share, Measure image) noexcept
{
    const std::int64_t number = image.at / kSliceLength;
    Record& record = records_[static_cast<std::size_t>(number % kSlices)];

    if (record.number != number) {
        record = {.number = number, .sums = {}};
    }

    Sum& sum = record.sums[PlaceOf(share)];
    sum.time += image.length;
    ++sum.images;
}

Times FrameTimes::Mean(const Sums& sums) noexcept
{
    Times times;

    for (std::size_t share = 0; share < sums.size(); ++share) {
        if (sums[share].images != 0) {
            times.means[share] = static_cast<float>(sums[share].time) / static_cast<float>(sums[share].images) / kMillisecond;
        }
    }

    return times;
}

Times FrameTimes::Slice(std::int64_t now, int age) const noexcept
{
    const Record* const record = Find(now, age);
    return record != nullptr ? Mean(record->sums) : Times{};
}

Summary FrameTimes::Summarize(std::int64_t now) const noexcept
{
    struct Held {
        const Record* record = nullptr;
        float longest = 0.0F;
    };

    std::array<Held, static_cast<std::size_t>(kSlices)> slices{};
    std::size_t count = 0;

    for (int age = 0; age < kSlices; ++age) {
        if (const Record* const record = Find(now, age)) {
            slices[count] = {.record = record, .longest = Mean(record->sums).Longest()};
            ++count;
        }
    }

    if (count == 0) {
        return {.average = {}, .height = kHeights.front()};
    }

    std::ranges::sort(std::span(slices).first(count), {}, &Held::longest);
    const std::span held = std::span(slices).first(((count - 1) * kHeldSlices / kOutOfSlices) + 1);
    Sums sums{};

    for (const Held& slice : held) {
        for (std::size_t share = 0; share < sums.size(); ++share) {
            sums[share].time += slice.record->sums[share].time;
            sums[share].images += slice.record->sums[share].images;
        }
    }

    float height = kHeights.back();

    for (const float candidate : kHeights) {
        if (candidate >= held.back().longest) {
            height = candidate;
            break;
        }
    }

    return {.average = Mean(sums), .height = height};
}

} // namespace client_frame
