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

// precision.h -- the replay's oracle of precision: the collision's exact tests as they were at part 5's end
// (part5/exact.h, part5/patch_impl.h, before part 6's decided fixes) computed in __float128, 113 bits of mantissa,
// every brush and patch tested and each patch generated again from the file's control points, the result rounded to
// floats as the library rounds its double one. Where part 5's double results differ from part 2's floats, it tells
// which of the two the more precise computation gives.
// A brush model's turn is the library's matrix in double (q_libm.h has no 128-bit sine). Built with a 128-bit float
// only (clang and GCC on x86-64): MSVC's replay is compared with theirs byte for byte instead.

#include "part5/collision.h"

#include <cstddef>
#include <memory>
#include <span>
#include <vector>

namespace precision {

class Oracle {
public:
    // the map's patches generated in __float128; none without a 128-bit float, or when a patch the library generated
    // fails (the message printed)
    [[nodiscard]] static std::unique_ptr<Oracle> Make(const collision_part5::ClipMap& map, std::span<const std::byte> file);

    Oracle(const Oracle&) = delete;
    Oracle& operator=(const Oracle&) = delete;
    Oracle(Oracle&&) = delete;
    Oracle& operator=(Oracle&&) = delete;
    ~Oracle();

    // as ClipMap's and BoxModel's, each primitive tested
    void Trace(traceResult_t& trace, int model, const collision_part5::Sweep& sweep) const noexcept;
    void TransformedTrace(traceResult_t& trace, int model, const collision_part5::Sweep& sweep, const collision_part5::Placement& placement) const noexcept;
    [[nodiscard]] contentsFlags_t PointContents(const collision_part5::Vec3& point, int model) const noexcept;
    [[nodiscard]] contentsFlags_t TransformedPointContents(const collision_part5::Vec3& point, int model,
                                                           const collision_part5::Placement& placement) const noexcept;
    static void BoxTrace(const collision_part5::BoxModel& box, traceResult_t& trace, const collision_part5::Sweep& sweep) noexcept;
    static void BoxTransformedTrace(const collision_part5::BoxModel& box, traceResult_t& trace, const collision_part5::Sweep& sweep,
                                    const collision_part5::Placement& placement) noexcept;
    [[nodiscard]] static contentsFlags_t BoxTransformedPointContents(const collision_part5::BoxModel& box, const collision_part5::Vec3& point,
                                                                     const collision_part5::Placement& placement) noexcept;

    // each patch's planes and facets, in the map's order
    struct PatchSize {
        std::size_t planes = 0;
        std::size_t facets = 0;
    };
    [[nodiscard]] std::vector<PatchSize> PatchSizes() const;

    // each world primitive the sweep may hit, its contact in double and in __float128, printed (the replay's --call)
    void Describe(const collision_part5::Sweep& sweep) const;

private:
    struct Data;
    explicit Oracle(std::unique_ptr<Data> data) noexcept;
    std::unique_ptr<Data> data_;
};

} // namespace precision
