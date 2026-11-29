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

// The tests of the menus' navigation (src/shared/ui/navigation/navigation.h), on layouts of the games' menus: a column
// of rows beside a column of category buttons (the setup), the arrows staying in the column and crossing to the row at
// a button's height; a grid; buttons overlapping by a unit (the multiplayer's play menu); an arrow with nothing in its
// direction; an item in the band in front against a closer one beside it, up, down and left, and against one not wholly
// past the source; the first item in reading order.
#include "ui.h"

#include <check.h>

#include <shared/ui/navigation/navigation.h>

#include <array>
#include <optional>

namespace {

using menu_navigation::Direction;
using menu_navigation::FirstInReadingOrder;
using menu_navigation::Neighbour;
using menu_navigation::Rect;

// the setup: category buttons on the left (Display, Sound, Options), rows on the right; down from the first row goes to
// the second, not to Sound a little closer on the left; right from Sound to the row at its height; left from a row to
// the button at its height; up from the first row to nothing
void TestSetupColumns()
{
    const std::array<Rect, 6> items{{
        {20, 100, 130, 24},  // 0 Display
        {20, 126, 130, 24},  // 1 Sound
        {20, 152, 130, 24},  // 2 Options
        {250, 100, 200, 18}, // 3 first row
        {250, 128, 200, 18}, // 4 second row
        {250, 156, 200, 18}, // 5 third row
    }};

    CHECK(Neighbour(items[3], Direction::Down, items) == std::optional<std::size_t>(4));
    CHECK(Neighbour(items[4], Direction::Down, items) == std::optional<std::size_t>(5));
    CHECK(Neighbour(items[1], Direction::Right, items) == std::optional<std::size_t>(4));
    CHECK(Neighbour(items[5], Direction::Left, items) == std::optional<std::size_t>(2));
    CHECK(Neighbour(items[3], Direction::Up, items) == std::nullopt);
    CHECK(Neighbour(items[0], Direction::Left, items) == std::nullopt);
    CHECK(Neighbour(items[0], Direction::Down, items) == std::optional<std::size_t>(1));
}

// a grid of 3 by 2 pictures (the profile's portraits): right goes along the row, down to the cell under
void TestGrid()
{
    const std::array<Rect, 6> cells{{
        {30, 224, 64, 64},
        {94, 224, 64, 64},
        {158, 224, 64, 64},
        {30, 288, 64, 64},
        {94, 288, 64, 64},
        {158, 288, 64, 64},
    }};

    CHECK(Neighbour(cells[0], Direction::Right, cells) == std::optional<std::size_t>(1));
    CHECK(Neighbour(cells[1], Direction::Down, cells) == std::optional<std::size_t>(4));
    CHECK(Neighbour(cells[5], Direction::Left, cells) == std::optional<std::size_t>(4));
    CHECK(Neighbour(cells[4], Direction::Up, cells) == std::optional<std::size_t>(1));
    CHECK(Neighbour(cells[2], Direction::Right, cells) == std::nullopt);
}

// the multiplayer's play menu: buttons of 36 units every 35, each overlapping the next by a unit
void TestOverlap()
{
    const std::array<Rect, 3> buttons{{
        {225, 191, 190, 36},
        {225, 226, 190, 36},
        {225, 261, 190, 36},
    }};

    CHECK(Neighbour(buttons[0], Direction::Down, buttons) == std::optional<std::size_t>(1));
    CHECK(Neighbour(buttons[1], Direction::Down, buttons) == std::optional<std::size_t>(2));
    CHECK(Neighbour(buttons[2], Direction::Up, buttons) == std::optional<std::size_t>(1));
    CHECK(Neighbour(buttons[1], Direction::Up, buttons) == std::optional<std::size_t>(0));
}

// the band in front against a closer item beside it: left and right, the band always wins; up and down, it wins only
// while it is closer than the other's far edge, else the weighted distance chooses
void TestBeam()
{
    const Rect from{100, 100, 100, 20};

    // right: one far in the band, one close but above the band: the band
    const std::array<Rect, 2> right{{
        {500, 105, 50, 10},
        {210, 60, 50, 20},
    }};
    CHECK(Neighbour(from, Direction::Right, right) == std::optional<std::size_t>(0));

    // down: one in the band but far (from y 400), one beside the band just under (from y 125 to 145): the near one, the
    // band's item being farther than the other's far edge
    const std::array<Rect, 2> farBeam{{
        {120, 400, 60, 20},
        {210, 125, 50, 20},
    }};
    CHECK(Neighbour(from, Direction::Down, farBeam) == std::optional<std::size_t>(1));

    // down: one in the band just under, one beside it at the same height: the band
    const std::array<Rect, 2> nearBeam{{
        {120, 130, 60, 20},
        {210, 125, 50, 20},
    }};
    CHECK(Neighbour(from, Direction::Down, nearBeam) == std::optional<std::size_t>(0));

    // left: one far in the band, one close but above the band: the band, as to the right
    const std::array<Rect, 2> left{{
        {-300, 105, 50, 10},
        {40, 60, 50, 20},
    }};
    CHECK(Neighbour(from, Direction::Left, left) == std::optional<std::size_t>(0));

    // down: one in the band but far, one beside the band that is not wholly under the source (from y 110): the band
    const std::array<Rect, 2> notPast{{
        {120, 400, 60, 20},
        {210, 110, 50, 40},
    }};
    CHECK(Neighbour(from, Direction::Down, notPast) == std::optional<std::size_t>(0));
}

// the first in reading order: the highest, then the leftmost; none of nothing
void TestReadingOrder()
{
    const std::array<Rect, 4> shown{{
        {250, 128, 200, 18},
        {300, 100, 100, 18},
        {250, 100, 40, 18},
        {20, 156, 130, 24},
    }};
    CHECK(FirstInReadingOrder(shown) == std::optional<std::size_t>(2));
    CHECK(FirstInReadingOrder({}) == std::nullopt);
}

} // namespace

void RunNavigationTests()
{
    TestSetupColumns();
    TestGrid();
    TestOverlap();
    TestBeam();
    TestReadingOrder();
}
