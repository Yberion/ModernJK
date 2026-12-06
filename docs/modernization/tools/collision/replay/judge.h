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

// judge.h -- the replay's judge of the traces through a turned brush model: each brush of the model as the convex volume
// its own sides enclose (the compiler's bevels left out), turned and moved as the trace places it, closed for the box by
// every plane the separating axis theorem asks for (its faces, the three axes, each of its edges crossed with each axis,
// each on the volume's corners), and swept through the game's own test of a brush's planes, its epsilon included, in
// double: the trace the exact geometry gives, which a library's compiler-like bevels approach. It knows the brushes only: a
// model with patches is not judged.

#include <shared/collision/collision.h>

#include <array>
#include <cstddef>
#include <map>
#include <optional>
#include <utility>
#include <vector>

namespace judge {

using Vec3D = std::array<double, 3>;

// the trace of the exact geometry
struct Exact {
    bool startSolid = false; // the box at the start in a brush
    double fraction = 1;     // where the box stops, 0.125 units in front of the first brush it enters; 1 for none
};

class Judge {
public:
    // none for a model with patches, or with no brush
    [[nodiscard]] std::optional<Exact> Sweep(const collision::ClipMap& map, int model, const collision::Sweep& sweep, const collision::Placement& placement);

private:
    // a brush in its model's frame: its corners, its faces' normals and its edges' directions, from its own sides
    struct Hull {
        std::vector<Vec3D> corners;
        std::vector<Vec3D> normals;
        std::vector<Vec3D> edges;
        contentsFlags_t contents = contentsFlags_t::CONTENTS_NONE;
    };
    struct ModelHulls {
        bool judged = false; // false: it has patches
        std::vector<Hull> hulls;
    };

    [[nodiscard]] const ModelHulls& HullsOf(const collision::ClipMap& map, int model);

    std::map<std::pair<const collision::ClipMap*, int>, ModelHulls> models_;
};

// how far the trace's end is from the exact geometry's along the move, in the game's units; none when they disagree on
// a start in solid
[[nodiscard]] std::optional<double> ContactError(const traceResult_t& trace, const Exact& exact, const collision::Sweep& sweep);

} // namespace judge
