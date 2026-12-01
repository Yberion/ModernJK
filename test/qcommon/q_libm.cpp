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

// The tests of src/shared/qcommon/q_libm.h's Q_sinpi and Q_cospi: exact at every multiple of a quarter turn, negative
// angles and integers past 2^52 included; a NaN for a NaN or an infinity; within a few units in the last place of the
// float functions Q_sinpif and Q_cospif, correctly rounded, at the floats of [-4, 4] by steps of 1/64.
// Usage: modernjk_test_libm; prints each failed check, exits with their count.
#include <shared/qcommon/q_libm.h>

#include <check.h>

#include <fmt/base.h>

#include <limits>

namespace {

void TestQuarterTurns()
{
    for (int k = -16; k <= 16; k++) {
        const double x = 0.5 * k;
        const int quarter = ((k % 4) + 4) % 4;
        constexpr double SIN[4] = {0.0, 1.0, 0.0, -1.0}; // NOLINT(cppcoreguidelines-avoid-c-arrays,modernize-avoid-c-arrays)
        constexpr double COS[4] = {1.0, 0.0, -1.0, 0.0}; // NOLINT(cppcoreguidelines-avoid-c-arrays,modernize-avoid-c-arrays)
        CHECK_EQUAL(Q_sinpi(x), SIN[quarter]);
        CHECK_EQUAL(Q_cospi(x), COS[quarter]);
    }
    // integers whose double has no room for a half: odd and even, then past 2^53, all even
    CHECK_EQUAL(Q_cospi(0x1p52 + 1.0), -1.0);
    CHECK_EQUAL(Q_cospi(0x1p52 + 2.0), 1.0);
    CHECK_EQUAL(Q_cospi(-(0x1p52 + 1.0)), -1.0);
    CHECK_EQUAL(Q_sinpi(0x1p52 + 1.0), 0.0);
    CHECK_EQUAL(Q_cospi(0x1p60), 1.0);
    CHECK_EQUAL(Q_sinpi(0x1p60), 0.0);
    // 2^51 + 0.5: a quarter turn past an even integer's
    CHECK_EQUAL(Q_sinpi(0x1p51 + 0.5), 1.0);
}

void TestNotFinite()
{
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double infinity = std::numeric_limits<double>::infinity();
    CHECK(Q_isnan(Q_sinpi(nan)) != 0);
    CHECK(Q_isnan(Q_cospi(nan)) != 0);
    CHECK(Q_isnan(Q_sinpi(infinity)) != 0);
    CHECK(Q_isnan(Q_cospi(-infinity)) != 0);
}

void TestAgainstTheFloatFunctions()
{
    for (int k = -256; k <= 256; k++) {
        const float x = static_cast<float>(k) / 64.0f;
        const double sinError = Q_fabs(Q_sinpi(static_cast<double>(x)) - static_cast<double>(Q_sinpif(x)));
        const double cosError = Q_fabs(Q_cospi(static_cast<double>(x)) - static_cast<double>(Q_cospif(x)));
        // the float functions are within half a float's last place of the true value: under 2^-24 for values below 1
        CHECK(sinError <= 0x1p-24);
        CHECK(cosError <= 0x1p-24);
    }
}

} // namespace

int main()
{
    TestQuarterTurns();
    TestNotFinite();
    TestAgainstTheFloatFunctions();
    fmt::println("{} failed check(s)", ::test::failures);
    return ::test::failures;
}
