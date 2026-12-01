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

// The tests of src/shared/collision/exact.h and vector.h's roundings: the brushes' plane distances computed two lanes at
// a time in double give the scalar test's bits, for planes and sweeps drawn at random (every sign of the normals, boxes
// and points within the map's size); a fraction just below 1 is never written as 1; a box's sides rounded outward to
// floats stay outside.

#include "collision.h"

#include <check.h>

#include <shared/collision/exact.h>
#include <shared/qcommon/q_rand.h>

#include <array>
#include <cstring>
#include <limits>

namespace {

void TestTheLanesGiveTheScalarBits()
{
    qrand_t rng{};
    Q_RandSeed(&rng, 7);
    const auto range = [&](float low, float high) { return Q_RandFloat(&rng, low, high); };
    int mismatches = 0;
    for (int n = 0; n < 20000; n++) {
        collision::detail::PlaneGroup group;
        for (std::size_t lane = 0; lane < 4; lane++) {
            collision::detail::Vec3D normal{range(-1, 1), range(-1, 1), range(-1, 1)};
            collision::detail::Normalize(normal);
            // a map's plane: floats, held as doubles
            const std::array<float, 3> floats{static_cast<float>(normal[0]), static_cast<float>(normal[1]), static_cast<float>(normal[2])};
            group.normalX[lane] = static_cast<double>(floats[0]);
            group.normalY[lane] = static_cast<double>(floats[1]);
            group.normalZ[lane] = static_cast<double>(floats[2]);
            group.dist[lane] = static_cast<double>(range(-65536, 65536));
            group.signbits[lane] = collision::detail::SignbitsForNormal(floats);
        }
        const float half = range(0, 64);
        const collision::detail::SweepT<double> sweep{.start = {range(-65536, 65536), range(-65536, 65536), range(-65536, 65536)},
                                                      .end = {range(-65536, 65536), range(-65536, 65536), range(-65536, 65536)},
                                                      .mins = {-half, -half, -range(0, 64)},
                                                      .maxs = {half, half, range(0, 64)},
                                                      .mask = contentsFlags_t::CONTENTS_SOLID};
        const collision::detail::TraceWork<double> tw = collision::detail::MakeTraceWork<double>(sweep);
        const collision::detail::PlaneDistances<double> lanes = collision::detail::LaneDistances(group, collision::detail::MakeSweepLanes(tw));
        const collision::detail::PlaneDistances<double> scalar = collision::detail::ScalarDistances(group, tw);
        if (std::memcmp(&lanes, &scalar, sizeof(lanes)) != 0) {
            mismatches++;
        }
    }
    CHECK_EQUAL(mismatches, 0);
}

void TestAFractionBelowOneIsNotOne()
{
    CHECK_EQUAL(collision::detail::TraceFraction(1.0), 1.0f);
    CHECK_EQUAL(collision::detail::TraceFraction(1.0 - 0x1p-40), 0x1.fffffep-1f);
    CHECK_EQUAL(collision::detail::TraceFraction(0.5), 0.5f);
    CHECK_EQUAL(collision::detail::TraceFraction(0.0), 0.0f);
}

void TestTheOutwardRoundings()
{
    const double third = 1.0 / 3.0;
    CHECK(static_cast<double>(collision::detail::FloatDown(third)) <= third);
    CHECK(static_cast<double>(collision::detail::FloatUp(third)) >= third);
    CHECK(collision::detail::FloatUp(third) == collision::detail::NextFloatUp(collision::detail::FloatDown(third)));
    CHECK(static_cast<double>(collision::detail::FloatDown(-third)) <= -third);
    CHECK_EQUAL(collision::detail::FloatDown(2.0), 2.0f);
    CHECK_EQUAL(collision::detail::FloatUp(-2.0), -2.0f);
    CHECK_EQUAL(collision::detail::NextFloatDown(0.0f), -std::numeric_limits<float>::denorm_min());
    CHECK_EQUAL(collision::detail::FloatDown(1e39), std::numeric_limits<float>::max());
}

} // namespace

void RunExactTests()
{
    TestTheLanesGiveTheScalarBits();
    TestAFractionBelowOneIsNotOne();
    TestTheOutwardRoundings();
}
