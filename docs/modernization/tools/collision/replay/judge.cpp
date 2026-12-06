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

#include "judge.h"

#include <shared/collision/oracle.h>

#include <algorithm>
#include <cmath>
#include <limits>

namespace judge {

namespace {

// a corner is on a plane within this distance (the planes are the map's floats, their corners solved in double)
constexpr double ON_PLANE = 1e-3;
constexpr double SAME_CORNER = 1e-4;

[[nodiscard]] double Dot(const Vec3D& a, const Vec3D& b) noexcept
{
    return (a[0] * b[0]) + (a[1] * b[1]) + (a[2] * b[2]);
}

[[nodiscard]] Vec3D Cross(const Vec3D& a, const Vec3D& b) noexcept
{
    return {(a[1] * b[2]) - (a[2] * b[1]), (a[2] * b[0]) - (a[0] * b[2]), (a[0] * b[1]) - (a[1] * b[0])};
}

[[nodiscard]] double Determinant(const Vec3D& a, const Vec3D& b, const Vec3D& c) noexcept
{
    return Dot(a, Cross(b, c));
}

struct Plane {
    Vec3D normal{};
    double dist = 0;
};

// the point on three planes, none when two are parallel
[[nodiscard]] std::optional<Vec3D> Meet(const Plane& a, const Plane& b, const Plane& c) noexcept
{
    const double det = Determinant(a.normal, b.normal, c.normal);
    if (std::abs(det) < 1e-9) {
        return std::nullopt;
    }
    // Cramer's rule on the rows a, b, c
    const Vec3D bc = Cross(b.normal, c.normal);
    const Vec3D ca = Cross(c.normal, a.normal);
    const Vec3D ab = Cross(a.normal, b.normal);
    Vec3D p{};
    for (std::size_t i = 0; i < 3; i++) {
        p[i] = ((a.dist * bc[i]) + (b.dist * ca[i]) + (c.dist * ab[i])) / det;
    }
    return p;
}

} // namespace

const Judge::ModelHulls& Judge::HullsOf(const collision::ClipMap& map, int model)
{
    auto [it, added] = models_.try_emplace({&map, model});
    ModelHulls& out = it->second;
    if (!added) {
        return out;
    }
    const collision::detail::Geometry& g = collision::Oracle::GeometryOf(map);
    const collision::detail::Model& m = g.models[static_cast<std::size_t>(model)];
    if (m.leaf.numPatches != 0 || collision::detail::UsesHierarchy(m)) {
        return out;
    }
    out.judged = true;
    for (int k = 0; k < m.leaf.numBrushes; k++) {
        const collision::detail::Brush& brush = g.brushes[static_cast<std::size_t>(g.leafBrushes[collision::detail::Index(m.leaf.firstBrush, k)])];
        std::vector<Plane> planes;
        for (int i = 0; i < brush.numSides; i++) {
            const collision::detail::BrushSide& side = g.sides[collision::detail::Index(brush.firstSide, i)];
            if (!side.bevel) {
                planes.push_back({.normal = collision::detail::ToReal<double>(side.plane.normal), .dist = static_cast<double>(side.plane.dist)});
            }
        }
        Hull hull;
        hull.contents = brush.contents;
        for (std::size_t a = 0; a < planes.size(); a++) {
            for (std::size_t b = a + 1; b < planes.size(); b++) {
                for (std::size_t c = b + 1; c < planes.size(); c++) {
                    const std::optional<Vec3D> p = Meet(planes[a], planes[b], planes[c]);
                    if (!p || std::ranges::any_of(planes, [&](const Plane& q) { return Dot(q.normal, *p) - q.dist > ON_PLANE; })) {
                        continue;
                    }
                    if (std::ranges::none_of(hull.corners, [&](const Vec3D& q) {
                            return std::abs(q[0] - (*p)[0]) < SAME_CORNER && std::abs(q[1] - (*p)[1]) < SAME_CORNER && std::abs(q[2] - (*p)[2]) < SAME_CORNER;
                        })) {
                        hull.corners.push_back(*p);
                    }
                }
            }
        }
        if (hull.corners.size() < 4) {
            continue; // no volume
        }
        for (const Plane& p : planes) {
            hull.normals.push_back(p.normal);
        }
        // an edge: two corners on two planes
        for (std::size_t i = 0; i < hull.corners.size(); i++) {
            for (std::size_t j = i + 1; j < hull.corners.size(); j++) {
                const auto on = std::ranges::count_if(planes, [&](const Plane& q) {
                    return std::abs(Dot(q.normal, hull.corners[i]) - q.dist) < ON_PLANE && std::abs(Dot(q.normal, hull.corners[j]) - q.dist) < ON_PLANE;
                });
                if (on >= 2) {
                    hull.edges.push_back(
                        {hull.corners[i][0] - hull.corners[j][0], hull.corners[i][1] - hull.corners[j][1], hull.corners[i][2] - hull.corners[j][2]});
                }
            }
        }
        out.hulls.push_back(std::move(hull));
    }
    return out;
}

std::optional<Exact> Judge::Sweep(const collision::ClipMap& map, int model, const collision::Sweep& sweep, const collision::Placement& placement)
{
    const ModelHulls& hulls = HullsOf(map, model);
    if (!hulls.judged || hulls.hulls.empty()) {
        return std::nullopt;
    }

    // the model's frame turned back: a point m of it is at origin + back m, back the transpose of (forward, -right, up)
    const collision::detail::Axes axes = collision::detail::AngleVectors(placement.angles);
    const std::array<Vec3D, 3> into{axes.forward, Vec3D{-axes.right[0], -axes.right[1], -axes.right[2]}, axes.up};
    const auto turn = [&](const Vec3D& v) {
        return Vec3D{(into[0][0] * v[0]) + (into[1][0] * v[1]) + (into[2][0] * v[2]), (into[0][1] * v[0]) + (into[1][1] * v[1]) + (into[2][1] * v[2]),
                     (into[0][2] * v[0]) + (into[1][2] * v[1]) + (into[2][2] * v[2])};
    };
    const Vec3D origin = collision::detail::ToReal<double>(placement.origin);
    const Vec3D start = collision::detail::ToReal<double>(sweep.start);
    const Vec3D move = collision::detail::Subtract(collision::detail::ToReal<double>(sweep.end), collision::detail::ToReal<double>(sweep.start));

    Exact exact;
    for (const Hull& hull : hulls.hulls) {
        if (!Any(hull.contents & sweep.mask)) {
            continue;
        }
        std::vector<Vec3D> corners;
        for (const Vec3D& c : hull.corners) {
            const Vec3D t = turn(c);
            corners.push_back({origin[0] + t[0], origin[1] + t[1], origin[2] + t[2]});
        }
        std::vector<Vec3D> tests{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
        for (const Vec3D& n : hull.normals) {
            tests.push_back(turn(n));
        }
        for (const Vec3D& e : hull.edges) {
            const Vec3D edge = turn(e);
            for (const Vec3D& axis : {Vec3D{1, 0, 0}, Vec3D{0, 1, 0}, Vec3D{0, 0, 1}}) {
                tests.push_back(Cross(edge, axis));
            }
        }

        // each axis's two planes on the volume's corners, moved out by the box: the start's and the end's distances in
        // front, through the game's test of a brush's planes (exact.h's PlaneCollision), its epsilon included
        constexpr double EPSILON = 0.125;
        double enterFrac = -1;
        double leaveFrac = 1;
        bool startout = false;
        bool getout = false;
        bool missed = false;
        const auto plane = [&](double d1, double d2) {
            getout = getout || d2 > 0;
            startout = startout || d1 > 0;
            if (d1 > 0 && (d2 >= EPSILON || d2 >= d1)) {
                missed = true; // in front of the plane all the way
                return;
            }
            if (d1 <= 0 && d2 <= 0) {
                return;
            }
            if (d1 > d2) { // enter
                const double f = d1 - EPSILON;
                if (f < 0) {
                    enterFrac = std::max(enterFrac, 0.0);
                }
                else if (f > enterFrac * (d1 - d2)) {
                    enterFrac = f / (d1 - d2);
                }
            }
            else { // leave
                const double f = d1 + EPSILON;
                if (f < (d1 - d2)) {
                    leaveFrac = std::min(leaveFrac, 1.0);
                }
                else if (f > leaveFrac * (d1 - d2)) {
                    leaveFrac = f / (d1 - d2);
                }
            }
        };
        for (Vec3D a : tests) {
            const double length = std::sqrt(Dot(a, a));
            if (length < 1e-6 || missed) {
                continue;
            }
            a = {a[0] / length, a[1] / length, a[2] / length};
            double low = std::numeric_limits<double>::infinity();
            double high = -std::numeric_limits<double>::infinity();
            for (const Vec3D& c : corners) {
                low = std::min(low, Dot(c, a));
                high = std::max(high, Dot(c, a));
            }
            // the box's corners' lowest and highest along the axis
            double boxLow = 0;
            double boxHigh = 0;
            for (std::size_t i = 0; i < 3; i++) {
                const double x = static_cast<double>(sweep.mins[i]) * a[i];
                const double y = static_cast<double>(sweep.maxs[i]) * a[i];
                boxLow += std::min(x, y);
                boxHigh += std::max(x, y);
            }
            const double s = Dot(start, a);
            const double v = Dot(move, a);
            // the plane facing +a at high, and the one facing -a at low
            plane(s + boxLow - high, s + v + boxLow - high);
            plane(low - (s + boxHigh), low - (s + v + boxHigh));
        }
        if (missed) {
            continue;
        }
        if (!startout) {
            exact.startSolid = true;
            continue;
        }
        if (enterFrac < leaveFrac && enterFrac > -1) {
            exact.fraction = std::min(exact.fraction, std::max(enterFrac, 0.0));
        }
    }
    return exact;
}

std::optional<double> ContactError(const traceResult_t& trace, const Exact& exact, const collision::Sweep& sweep)
{
    if ((trace.startsolid != 0) != exact.startSolid) {
        return std::nullopt;
    }
    if (exact.startSolid) {
        return 0.0;
    }
    const Vec3D move = collision::detail::Subtract(collision::detail::ToReal<double>(sweep.end), collision::detail::ToReal<double>(sweep.start));
    return std::abs(static_cast<double>(trace.fraction) - exact.fraction) * std::sqrt(Dot(move, move));
}

} // namespace judge
