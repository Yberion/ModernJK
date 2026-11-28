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

// The tests of src/shared/ui, the menus' code that needs no engine.
// Usage: modernjk_test_ui; prints each failed check, exits with their count.
#include "ui.h"

#include <check.h>

#include <fmt/base.h>

// runs every part and exits with the count of failed checks
int main()
{
    RunNavigationTests();

    fmt::println("{} failed check(s)", ::test::failures);
    return ::test::failures;
}
