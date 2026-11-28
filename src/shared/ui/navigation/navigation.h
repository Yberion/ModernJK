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

// navigation.h -- where the keyboard's arrows take the focus in a menu, the same in the three games (navigation.cpp):
// from the item that has the focus to the closest item in the arrow's direction, by Android's FocusFinder rule, which
// prefers an item in the band in front of the focused one, so that up and down stay in a column of rows; and the
// first item a menu shows, in reading order. Functions of rectangles only, in the menus' 640 by 480.
// Example: down from the setup's first row goes to the row under it, not to a category's button a little closer on
// the left:
//     const auto next = menu_navigation::Neighbour(focused, menu_navigation::Direction::Down, others);
//     if (next) { /* the focus to others' item *next */ }
#pragma once

#include <cstddef>
#include <optional>
#include <span>

namespace menu_navigation {

// An item's rectangle: its left and top edges, its width and height.
struct Rect {
    float x = 0;
    float y = 0;
    float w = 0;
    float h = 0;
};

// An arrow's direction on the screen.
enum class Direction {
    Left,
    Up,
    Right,
    Down,
};

// The item an arrow gives the focus to, from the rectangle that has it, among the candidates' rectangles: an item lies
// in the direction when its far edge is beyond the focused one's and its near edge is not behind it; one in the band
// in front (overlapping the focused rectangle across the direction) wins over one outside it, up and down only while
// it is closer than the other's far edge; else the smallest 13 x the distance in the direction squared + the distance
// between the centres across it squared. None when no candidate lies in the direction.
[[nodiscard]] std::optional<std::size_t> Neighbour(const Rect& from, Direction direction, std::span<const Rect> candidates) noexcept;

// The first rectangle in reading order: the highest, then the leftmost; none when there is none.
[[nodiscard]] std::optional<std::size_t> FirstInReadingOrder(std::span<const Rect> rects) noexcept;

} // namespace menu_navigation
