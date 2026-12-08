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

#pragma once

// oracle.h -- what the collision's tools and tests check the traces against: the world traced with every brush and
// patch tested, without the hierarchy, which must give the hierarchy's result to the byte (no hit lost by its culling,
// no result that depends on the order); and each primitive's own result, which tells why a trace differs from the
// engine's before the hierarchy (a tie, a start in solid, a nearer hit the BSP walk missed). For example:
//
//     traceResult_t everything;
//     collision::TurnedModels turned;
//     collision::Oracle::TraceEveryPrimitive(world, everything, sweep); // the same bytes as world.Trace(trace, 0, sweep)
//     for (const collision::PrimitiveTrace& one : collision::Oracle::EachPrimitive(world, 0, sweep, std::nullopt, turned)) {
//         // one.trace.fraction: where one.primitive alone stops the sweep
//     }

#include "collision.h"

#include <optional>
#include <vector>

namespace collision {

// a brush's or a patch's own result for a trace
struct PrimitiveTrace {
    Primitive primitive;
    traceResult_t trace{};
};

struct Oracle {
    // model 0's trace (the world, or a sub-BSP's architecture) with every brush and patch tested, in the reverse of the
    // hierarchy's order
    static void TraceEveryPrimitive(const ClipMap& map, traceResult_t& trace, const Sweep& sweep) noexcept;
    // the same through model 0 placed and turned, as ClipMap::TransformedTrace (a turned model through turned's copy)
    static void TraceEveryPrimitive(const ClipMap& map, traceResult_t& trace, const Sweep& sweep, const Placement& placement, TurnedModels& turned);
    // each brush and patch of a model that the sweep hits or starts in, tested alone, by its number in the map; through
    // the model placed and turned when a placement is given, as ClipMap::TransformedTrace
    [[nodiscard]] static std::vector<PrimitiveTrace> EachPrimitive(const ClipMap& map, int model, const Sweep& sweep, const std::optional<Placement>& placement,
                                                                   TurnedModels& turned);
    // the world's brushes and patches the hierarchy finds for the sweep with no contact to stop it: every one the sweep
    // may hit, whatever the precision of their tests, so that the oracle of precision tests those alone
    [[nodiscard]] static std::vector<Primitive> Candidates(const ClipMap& map, const Sweep& sweep);
    // what the traces test, for the replay tool's oracle of precision, which tests it in a wider type than double
    [[nodiscard]] static const detail::Geometry& GeometryOf(const ClipMap& map) noexcept { return map.geometry_; }
    [[nodiscard]] static const detail::Geometry& GeometryOf(const BoxModel& box) noexcept { return box.geometry_; }
    // a turned model's copy, its primitives by their numbers in the copy, and back by the map's
    [[nodiscard]] static const detail::Geometry& GeometryOf(const TurnedModel& copy) noexcept { return copy.geometry_; }
    [[nodiscard]] static Primitive Original(const TurnedModel& copy, Primitive copied) noexcept { return copy.Original(copied); }
};

} // namespace collision
