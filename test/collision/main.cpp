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

// The tests of src/shared/collision, the collision of the three games. The traces of real maps are checked by
// replaying recorded and random calls against the engine's code before the library
// (docs/modernization/tools/collision/replay); these check what a small map built in memory makes certain.
// Usage: modernjk_test_collision; prints each failed check, exits with their count.
#include "collision.h"

#include <check.h>

#include <fmt/base.h>

// runs every part and exits with the count of failed checks
int main()
{
    RunLoadTests();
    RunTraceTests();
    RunWorldTests();
    RunDebugTests();
    RunExactTests();

    fmt::println("{} failed check(s)", ::test::failures);
    return ::test::failures;
}
