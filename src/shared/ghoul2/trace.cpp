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

#include "trace.h"

#include "vertex.h"

#include <cmath>
#include <cstddef>
#include <optional>
#include <utility>

namespace ghoul2 {

namespace {

using Vec = std::array<double, 3>;

[[nodiscard]] constexpr Vec Sub(const Vec& a, const Vec& b) noexcept
{
    return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
}

[[nodiscard]] constexpr Vec Add(const Vec& a, const Vec& b) noexcept
{
    return {a[0] + b[0], a[1] + b[1], a[2] + b[2]};
}

[[nodiscard]] constexpr Vec Scale(const Vec& a, double s) noexcept
{
    return {a[0] * s, a[1] * s, a[2] * s};
}

[[nodiscard]] constexpr double Dot(const Vec& a, const Vec& b) noexcept
{
    return (a[0] * b[0]) + (a[1] * b[1]) + (a[2] * b[2]);
}

[[nodiscard]] constexpr Vec Cross(const Vec& a, const Vec& b) noexcept
{
    return {(a[1] * b[2]) - (a[2] * b[1]), (a[2] * b[0]) - (a[0] * b[2]), (a[0] * b[1]) - (a[1] * b[0])};
}

[[nodiscard]] Vec ToVec(std::span<const float> v) noexcept
{
    return {static_cast<double>(v[0]), static_cast<double>(v[1]), static_cast<double>(v[2])};
}

[[nodiscard]] Vec ToVec(const std::array<float, 3>& v) noexcept
{
    return {static_cast<double>(v[0]), static_cast<double>(v[1]), static_cast<double>(v[2])};
}

// the point of triangle a b c nearest p, with the weights of a and b there (Ericson, Real-Time Collision Detection
// 5.1.5, ClosestPtPointTriangle)
struct Closest {
    Vec point{};
    double u = 0; // weight of a
    double v = 0; // weight of b
};

[[nodiscard]] Closest ClosestOnTriangle(const Vec& p, const Vec& a, const Vec& b, const Vec& c) noexcept
{
    const Vec ab = Sub(b, a);
    const Vec ac = Sub(c, a);
    const Vec ap = Sub(p, a);
    const double d1 = Dot(ab, ap);
    const double d2 = Dot(ac, ap);
    if (d1 <= 0 && d2 <= 0) {
        return {.point = a, .u = 1, .v = 0};
    }
    const Vec bp = Sub(p, b);
    const double d3 = Dot(ab, bp);
    const double d4 = Dot(ac, bp);
    if (d3 >= 0 && d4 <= d3) {
        return {.point = b, .u = 0, .v = 1};
    }
    const double vc = (d1 * d4) - (d3 * d2);
    if (vc <= 0 && d1 >= 0 && d3 <= 0) {
        const double t = d1 / (d1 - d3);
        return {.point = Add(a, Scale(ab, t)), .u = 1 - t, .v = t};
    }
    const Vec cp = Sub(p, c);
    const double d5 = Dot(ab, cp);
    const double d6 = Dot(ac, cp);
    if (d6 >= 0 && d5 <= d6) {
        return {.point = c, .u = 0, .v = 0};
    }
    const double vb = (d5 * d2) - (d1 * d6);
    if (vb <= 0 && d2 >= 0 && d6 <= 0) {
        const double t = d2 / (d2 - d6);
        return {.point = Add(a, Scale(ac, t)), .u = 1 - t, .v = 0};
    }
    const double va = (d3 * d6) - (d5 * d4);
    if (va <= 0 && (d4 - d3) >= 0 && (d5 - d6) >= 0) {
        const double t = (d4 - d3) / ((d4 - d3) + (d5 - d6));
        return {.point = Add(b, Scale(Sub(c, b), t)), .u = 0, .v = 1 - t};
    }
    const double sum = va + vb + vc;
    if (!(sum > 0)) {
        // a triangle without area: the nearest of its edges' points
        const auto onSegment = [&p](const Vec& from, const Vec& to) noexcept {
            const Vec e = Sub(to, from);
            const double ee = Dot(e, e);
            const double t = ee > 0 ? std::fmin(std::fmax(Dot(Sub(p, from), e) / ee, 0.0), 1.0) : 0.0;
            return std::pair{Add(from, Scale(e, t)), t};
        };
        const auto [pab, tab] = onSegment(a, b);
        const auto [pbc, tbc] = onSegment(b, c);
        const auto [pca, tca] = onSegment(c, a);
        Closest best{.point = pab, .u = 1 - tab, .v = tab};
        const auto distance = [&p](const Vec& q) noexcept { return Dot(Sub(p, q), Sub(p, q)); };
        if (distance(pbc) < distance(best.point)) {
            best = {.point = pbc, .u = 0, .v = 1 - tbc};
        }
        if (distance(pca) < distance(best.point)) {
            best = {.point = pca, .u = tca, .v = 0};
        }
        return best;
    }
    const double v = vb / sum;
    const double w = vc / sum;
    return {.point = Add(a, Add(Scale(ab, v), Scale(ac, w))), .u = 1 - v - w, .v = v};
}

// the first time in [0, 1] the point s + t d is at distance r of the segment p0 p1's line, its foot within the
// segment (Ericson 5.3.7, the cylinder without its caps, which the corners' spheres replace)
[[nodiscard]] std::optional<double> SegmentAgainstCylinder(const Vec& s, const Vec& d, const Vec& p0, const Vec& p1, double r) noexcept
{
    const Vec n = Sub(p1, p0);
    const Vec m = Sub(s, p0);
    const double nn = Dot(n, n);
    const double nd = Dot(n, d);
    const double mn = Dot(m, n);
    const double a = (nn * Dot(d, d)) - (nd * nd);
    if (!(a > 0)) {
        return std::nullopt; // along the edge's line: its corners decide
    }
    const double b = (nn * Dot(m, d)) - (mn * nd);
    const double c = (nn * Dot(m, m)) - (mn * mn) - (r * r * nn);
    const double disc = (b * b) - (a * c);
    if (disc < 0) {
        return std::nullopt;
    }
    const double t = (-b - std::sqrt(disc)) / a;
    if (t < 0 || t > 1) {
        return std::nullopt;
    }
    const double along = mn + (t * nd);
    if (along < 0 || along > nn) {
        return std::nullopt;
    }
    return t;
}

// the first time in [0, 1] the point s + t d is at distance r of p
[[nodiscard]] std::optional<double> SegmentAgainstSphere(const Vec& s, const Vec& d, const Vec& p, double r) noexcept
{
    const Vec m = Sub(s, p);
    const double a = Dot(d, d);
    if (!(a > 0)) {
        return std::nullopt;
    }
    const double b = Dot(m, d);
    const double c = Dot(m, m) - (r * r);
    const double disc = (b * b) - (a * c);
    if (disc < 0) {
        return std::nullopt;
    }
    const double t = (-b - std::sqrt(disc)) / a;
    if (t < 0 || t > 1) {
        return std::nullopt;
    }
    return t;
}

// the first contact time of the sweep with triangle a b c, if any
[[nodiscard]] std::optional<double> FirstContact(const Vec& s, const Vec& d, double r, const Vec& a, const Vec& b, const Vec& c) noexcept
{
    // the start already touching the triangle (within the radius of its plane first, the cheaper test)
    const auto touchesAtStart = [&] noexcept {
        const Vec gap = Sub(s, ClosestOnTriangle(s, a, b, c).point);
        return Dot(gap, gap) <= r * r;
    };
    const Vec cross = Cross(Sub(b, a), Sub(c, a));
    const double area = std::sqrt(Dot(cross, cross));
    if (!(area > 0) && touchesAtStart()) {
        return 0.0;
    }
    if (area > 0) {
        const Vec n = Scale(cross, 1 / area);
        const double startDistance = Dot(n, Sub(s, a));
        if (std::abs(startDistance) <= r && touchesAtStart()) {
            return 0.0;
        }
        // the face: the plane moved out by the radius towards the start, approached and crossed with the contact
        // within the triangle (on the inner side of each edge, as the engines' segment test)
        const double nd = Dot(n, d);
        const double side = startDistance >= 0 ? r : -r;
        if (startDistance >= 0 ? nd < 0 : nd > 0) {
            const double t = (side - startDistance) / nd;
            if (t >= 0 && t <= 1) {
                const Vec p = Sub(Add(s, Scale(d, t)), Scale(n, side));
                if (Dot(Cross(Sub(b, a), Sub(p, a)), n) >= 0 && Dot(Cross(Sub(c, b), Sub(p, b)), n) >= 0 && Dot(Cross(Sub(a, c), Sub(p, c)), n) >= 0) {
                    return t;
                }
            }
        }
    }
    if (!(r > 0)) {
        return std::nullopt; // a point touches a triangle by its face alone
    }
    std::optional<double> first;
    const auto keep = [&first](std::optional<double> t) noexcept {
        if (t && (!first || *t < *first)) {
            first = t;
        }
    };
    keep(SegmentAgainstCylinder(s, d, a, b, r));
    keep(SegmentAgainstCylinder(s, d, b, c, r));
    keep(SegmentAgainstCylinder(s, d, c, a, r));
    keep(SegmentAgainstSphere(s, d, a, r));
    keep(SegmentAgainstSphere(s, d, b, r));
    keep(SegmentAgainstSphere(s, d, c, r));
    return first;
}

} // namespace

bool SweepTriangles(const Sweep& sweep, std::span<const float> vertices, std::span<const int> triangles, Contact& nearest) noexcept
{
    const Vec s = ToVec(sweep.start);
    const Vec d = Sub(ToVec(sweep.end), s);
    const auto r = static_cast<double>(sweep.radius);
    bool found = false;
    for (std::size_t k = 0; k < triangles.size() / 3; k++) {
        const auto corner = [&](std::size_t i) noexcept {
            return ToVec(vertices.subspan(static_cast<std::size_t>(triangles[(k * 3) + i]) * FLOATS_PER_VERTEX, 3));
        };
        const Vec a = corner(0);
        const Vec b = corner(1);
        const Vec c = corner(2);
        const std::optional<double> t = FirstContact(s, d, r, a, b, c);
        if (!t || *t > nearest.fraction || (*t == nearest.fraction && nearest.triangle >= 0)) {
            continue;
        }
        // the contact: the triangle's point nearest the sphere's centre there
        const Vec centre = Add(s, Scale(d, *t));
        const Closest q = ClosestOnTriangle(centre, a, b, c);
        const Vec cross = Cross(Sub(b, a), Sub(c, a));
        const bool front = Dot(cross, Sub(s, a)) < 0;
        Vec normal = Sub(centre, q.point);
        double length = std::sqrt(Dot(normal, normal));
        if (!(length > 0)) {
            // a point on the face, or a degenerate triangle: the face's side the sweep came from
            normal = front ? Scale(cross, -1) : cross;
            length = std::sqrt(Dot(normal, normal));
        }
        if (!(length > 0)) {
            normal = Scale(d, -1);
            length = std::sqrt(Dot(normal, normal));
        }
        nearest = Contact{.fraction = *t,
                          .point = {static_cast<float>(q.point[0]), static_cast<float>(q.point[1]), static_cast<float>(q.point[2])},
                          .normal = {static_cast<float>(normal[0] / length), static_cast<float>(normal[1] / length), static_cast<float>(normal[2] / length)},
                          .triangle = static_cast<int>(k),
                          .frontFace = front,
                          .barycentricI = static_cast<float>(q.u),
                          .barycentricJ = static_cast<float>(q.v)};
        found = true;
    }
    return found;
}

} // namespace ghoul2
