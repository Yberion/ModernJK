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

// navigation.cpp -- the arrows' rule of navigation.h, Android's FocusFinder (frameworks/base,
// core/java/android/view/FocusFinder.java: isCandidate, beamsOverlap, beamBeats, isBetterCandidate and their distances)
// on the menus' rectangles; the first item in reading order.
#include "navigation.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <span>

namespace menu_navigation {
namespace {

// A rectangle by its four edges, as FocusFinder reads them.
struct Edges {
    float left;
    float top;
    float right;
    float bottom;
};

Edges EdgesOf(const Rect& r) noexcept
{
    return {.left = r.x, .top = r.y, .right = r.x + r.w, .bottom = r.y + r.h};
}

bool IsHorizontal(Direction direction) noexcept
{
    return direction == Direction::Left || direction == Direction::Right;
}

// whether the destination lies in the direction: its far edge beyond the source's, its near edge not behind it
bool IsCandidate(const Edges& src, const Edges& dest, Direction direction) noexcept
{
    switch (direction) {
    case Direction::Left:
        return (src.right > dest.right || src.left >= dest.right) && src.left > dest.left;
    case Direction::Right:
        return (src.left < dest.left || src.right <= dest.left) && src.right < dest.right;
    case Direction::Up:
        return (src.bottom > dest.bottom || src.top >= dest.bottom) && src.top > dest.top;
    case Direction::Down:
        return (src.top < dest.top || src.bottom <= dest.top) && src.bottom < dest.bottom;
    }
    return false;
}

// whether a rectangle overlaps the band's across the direction: it lies in the band in front of it
bool BeamsOverlap(Direction direction, const Edges& band, const Edges& rect) noexcept
{
    if (IsHorizontal(direction)) {
        return rect.bottom > band.top && rect.top < band.bottom;
    }
    return rect.right > band.left && rect.left < band.right;
}

// whether the destination lies entirely in the direction, past the source's edge
bool IsToDirectionOf(Direction direction, const Edges& src, const Edges& dest) noexcept
{
    switch (direction) {
    case Direction::Left:
        return src.left >= dest.right;
    case Direction::Right:
        return src.right <= dest.left;
    case Direction::Up:
        return src.top >= dest.bottom;
    case Direction::Down:
        return src.bottom <= dest.top;
    }
    return false;
}

// from the source's edge in the direction to the destination's near edge, 0 when they overlap
float MajorAxisDistance(Direction direction, const Edges& src, const Edges& dest) noexcept
{
    float raw = 0;
    switch (direction) {
    case Direction::Left:
        raw = src.left - dest.right;
        break;
    case Direction::Right:
        raw = dest.left - src.right;
        break;
    case Direction::Up:
        raw = src.top - dest.bottom;
        break;
    case Direction::Down:
        raw = dest.top - src.bottom;
        break;
    }
    return std::max(0.0f, raw);
}

// from the source's edge in the direction to the destination's far edge, at least 1
float MajorAxisDistanceToFarEdge(Direction direction, const Edges& src, const Edges& dest) noexcept
{
    float raw = 0;
    switch (direction) {
    case Direction::Left:
        raw = src.left - dest.left;
        break;
    case Direction::Right:
        raw = dest.right - src.right;
        break;
    case Direction::Up:
        raw = src.top - dest.top;
        break;
    case Direction::Down:
        raw = dest.bottom - src.bottom;
        break;
    }
    return std::max(1.0f, raw);
}

// between the two centres across the direction
float MinorAxisDistance(Direction direction, const Edges& src, const Edges& dest) noexcept
{
    if (IsHorizontal(direction)) {
        return std::abs(((src.top + src.bottom) / 2) - ((dest.top + dest.bottom) / 2));
    }
    return std::abs(((src.left + src.right) / 2) - ((dest.left + dest.right) / 2));
}

// the distance in the direction weighted 13 times its square, plus the square of the distance across it
float WeightedDistance(Direction direction, const Edges& src, const Edges& dest) noexcept
{
    const float major = MajorAxisDistance(direction, src, dest);
    const float minor = MinorAxisDistance(direction, src, dest);
    return (13 * major * major) + (minor * minor);
}

// whether a candidate wins over another by lying in the source's band while the other does not
bool BeamBeats(Direction direction, const Edges& src, const Edges& candidate, const Edges& other) noexcept
{
    const bool candidateInBeam = BeamsOverlap(direction, src, candidate);
    const bool otherInBeam = BeamsOverlap(direction, src, other);
    if (otherInBeam || !candidateInBeam) {
        return false;
    }
    // the other is not wholly past the source: the candidate in the band wins
    if (!IsToDirectionOf(direction, src, other)) {
        return true;
    }
    // left and right: the band always wins
    if (IsHorizontal(direction)) {
        return true;
    }
    // up and down: only while the candidate is closer than the other's far edge
    return MajorAxisDistance(direction, src, candidate) < MajorAxisDistanceToFarEdge(direction, src, other);
}

// whether the first rectangle is a better place for the focus than the second
bool IsBetterCandidate(Direction direction, const Edges& src, const Edges& first, const Edges& second) noexcept
{
    if (!IsCandidate(src, first, direction)) {
        return false;
    }
    if (!IsCandidate(src, second, direction)) {
        return true;
    }
    if (BeamBeats(direction, src, first, second)) {
        return true;
    }
    if (BeamBeats(direction, src, second, first)) {
        return false;
    }
    return WeightedDistance(direction, src, first) < WeightedDistance(direction, src, second);
}

} // namespace

std::optional<std::size_t> Neighbour(const Rect& from, Direction direction, std::span<const Rect> candidates) noexcept
{
    const Edges src = EdgesOf(from);
    std::optional<std::size_t> best;
    for (std::size_t i = 0; i < candidates.size(); ++i) {
        const Edges candidate = EdgesOf(candidates[i]);
        if (!IsCandidate(src, candidate, direction)) {
            continue;
        }
        if (!best || IsBetterCandidate(direction, src, candidate, EdgesOf(candidates[*best]))) {
            best = i;
        }
    }
    return best;
}

std::optional<std::size_t> FirstInReadingOrder(std::span<const Rect> rects) noexcept
{
    std::optional<std::size_t> first;
    for (std::size_t i = 0; i < rects.size(); ++i) {
        if (!first || rects[i].y < rects[*first].y || (rects[i].y == rects[*first].y && rects[i].x < rects[*first].x)) {
            first = i;
        }
    }
    return first;
}

} // namespace menu_navigation
