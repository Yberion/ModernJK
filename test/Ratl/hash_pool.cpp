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

// The tests of src/code/Ratl/hash_pool_vs.h, the pool of the single player games' names: a name found again under its
// handle, the empty one's handle 0, a name whose hash is 0 not taken for it, a full pool refused with an error and what
// it holds kept.
// Usage: modernjk_test_ratl; prints each failed check, exits with their count.
#include <shared/qcommon/q_fmt.h>
#include <shared/qcommon/q_string.h>

#include <check.h>

#include <fmt/format.h>

#include <memory>
#include <stdexcept>
#include <string>

enum class errorParm_t { ERR_DROP };

void Q_VError(errorParm_t /*code*/, fmt::string_view fmt, fmt::format_args args)
{
    throw std::runtime_error(fmt::vformat(fmt, args));
}

#include <code/Ratl/hash_pool_vs.h>

namespace {

constexpr int BYTES = 256;
constexpr int HANDLES = 1024;
using Pool = ratl::hash_pool<BYTES, HANDLES>;

int Handle(Pool& pool, const std::string& name)
{
    return pool.get_handle(name.c_str(), static_cast<int>(name.size()) + 1);
}

std::string Name(const Pool& pool, int handle)
{
    return static_cast<const char*>(pool[handle]);
}

void TestNames()
{
    const auto pool = std::make_unique<Pool>();
    CHECK(pool->empty());
    CHECK_EQUAL(Handle(*pool, ""), 0);
    CHECK(pool->empty());

    const int kyle = Handle(*pool, "kyle");
    const int jan = Handle(*pool, "jan");
    CHECK_NE(kyle, 0);
    CHECK_NE(kyle, jan);
    CHECK_EQUAL(Handle(*pool, "kyle"), kyle);
    CHECK_EQUAL(Name(*pool, kyle), "kyle");
    CHECK_EQUAL(Name(*pool, jan), "jan");
    CHECK_EQUAL(Name(*pool, 0), "");
}

// two characters a and b hash to 119 a + 120 b
void TestHashOfZero()
{
    const auto pool = std::make_unique<Pool>();
    int found = 0;
    for (char a = '!'; a < '~'; ++a) {
        for (char b = '!'; b < '~'; ++b) {
            if ((a * 119 + b * 120) % HANDLES == 0 && found < 8) {
                const std::string name{a, b};
                const int handle = Handle(*pool, name);
                CHECK_NE(handle, 0);
                CHECK_EQUAL(Name(*pool, handle), name);
                ++found;
            }
        }
    }
    CHECK_NE(found, 0);
}

void TestFull()
{
    const auto pool = std::make_unique<Pool>();
    const int first = Handle(*pool, "first");
    while (!pool->full(8)) {
        Handle(*pool, fmt::format("name{:03}", pool->size())); // 8 bytes each
    }
    const int size = pool->size();
    CHECK_THROW(Handle(*pool, "another"), std::runtime_error);
    CHECK_EQUAL(pool->size(), size);
    CHECK_EQUAL(Handle(*pool, "first"), first);
    CHECK_EQUAL(Name(*pool, first), "first");
}

} // namespace

int main()
{
    TestNames();
    TestHashOfZero();
    TestFull();
    fmt::println("{} failed check(s)", ::test::failures);
    return ::test::failures;
}
