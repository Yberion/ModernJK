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
#include <optional>
#include <span>

namespace client_frame {

namespace {

// a millisecond in nanoseconds
constexpr float kMillisecond = 1'000'000.0F;

// the heights of the graph, and the share of its slices it holds whole: 19 of 20
constexpr std::array kHeights{1.0F, 2.0F, 5.0F, 10.0F, 20.0F, 50.0F, 100.0F};
constexpr std::size_t kHeldSlices = 19;
constexpr std::size_t kOutOfSlices = 20;

// The mean of some images' times in milliseconds, or none without an image.
std::optional<float> Mean(std::int64_t time, int images) noexcept
{
    if (images == 0) {
        return std::nullopt;
    }

    return static_cast<float>(time) / static_cast<float>(images) / kMillisecond;
}

} // namespace

FrameTimes::Record& FrameTimes::Current(std::int64_t now) noexcept
{
    const std::int64_t number = now / kSliceLength;
    Record& record = records_[static_cast<std::size_t>(number % kSlices)];

    if (record.number != number) {
        record = {.number = number, .processor = {}, .graphics = {}};
    }

    return record;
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

void FrameTimes::AddProcessor(Measure image) noexcept
{
    Sum& sum = Current(image.at).processor;
    sum.time += image.length;
    ++sum.images;
}

void FrameTimes::AddGraphics(Measure image) noexcept
{
    Sum& sum = Current(image.at).graphics;
    sum.time += image.length;
    ++sum.images;
}

Times FrameTimes::Slice(std::int64_t now, int age) const noexcept
{
    const Record* const record = Find(now, age);

    if (record == nullptr) {
        return {};
    }

    return {.processor = Mean(record->processor.time, record->processor.images), .graphics = Mean(record->graphics.time, record->graphics.images)};
}

Times FrameTimes::Average(std::int64_t now) const noexcept
{
    Sum processor;
    Sum graphics;

    for (int age = 0; age < kSlices; ++age) {
        if (const Record* const record = Find(now, age)) {
            processor.time += record->processor.time;
            processor.images += record->processor.images;
            graphics.time += record->graphics.time;
            graphics.images += record->graphics.images;
        }
    }

    return {.processor = Mean(processor.time, processor.images), .graphics = Mean(graphics.time, graphics.images)};
}

float FrameTimes::Height(std::int64_t now) const noexcept
{
    // the longer of the two times of each slice that has one
    std::array<float, static_cast<std::size_t>(kSlices)> longest{};
    std::size_t count = 0;

    for (int age = 0; age < kSlices; ++age) {
        const Times slice = Slice(now, age);

        if (slice.processor || slice.graphics) {
            longest[count] = std::max(slice.processor.value_or(0.0F), slice.graphics.value_or(0.0F));
            ++count;
        }
    }

    if (count == 0) {
        return kHeights.front();
    }

    const std::span held = std::span(longest).first(count);
    std::ranges::sort(held);
    const float needed = held[(count - 1) * kHeldSlices / kOutOfSlices];

    for (const float height : kHeights) {
        if (height >= needed) {
            return height;
        }
    }

    return kHeights.back();
}

} // namespace client_frame
