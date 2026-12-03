/*
===========================================================================
Copyright (C) 1999 - 2005, Id Software, Inc.
Copyright (C) 2000 - 2013, Raven Software, Inc.
Copyright (C) 2001 - 2013, Activision, Inc.
Copyright (C) 2013 - 2015, OpenJK contributors
Copyright (C) 2026, ModernJK contributors

This file is part of the OpenJK source code.

OpenJK is free software; you can redistribute it and/or modify it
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

// patch_impl.h -- the curved patches' definitions (patch.h): their facets generated from the control points, and the box
// and the point swept against them, Quake 3's operations in their order, computed in Real from the control points'
// floats (vector.h). Included by patch.cpp, which instantiates them for double, and by the replay tool's oracle of
// precision.
//
// Issues for collision against curved surfaces, as Quake 3's code lists them: surface edges need to be handled
// differently than surface planes; plane expansion causes raw surfaces to expand past the expanded bounding box; the
// position test of a volume against a surface is tricky, and of a point not well defined, since the surface has no
// volume. It may misbehave with meshes whose rows or columns degenerate only a few triangles; completely degenerate
// rows and columns are handled.

#include "patch.h"

#include "winding.h"

#include <fmt/format.h>

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <utility>

namespace collision_part5::detail {

namespace patching {

inline constexpr int MAX_GRID_SIZE = 129;
inline constexpr double POINT_EPSILON = 0.1;
// a plane this close to one already found is replaced by it: id's values, which OpenJK widened to 0.00015 and 0.0235
// because the float arithmetic of SSE split planes the x87 builds found equal, which the generation in double does not
inline constexpr double NORMAL_EPSILON = 0.0001;
inline constexpr double DIST_EPSILON = 0.02;
inline constexpr double NO_INTERSECTION = 99999;
// the points of a cut within this distance of its plane are kept on it (the engine's float 0.1)
inline constexpr float CUT_EPSILON = 0.1f;

enum class PlaneSide {
    FRONT,
    BACK,
    ON,
};

// the triangle's plane, none when it is degenerate; the normal points out of the clock for clockwise ordered points
template <typename Real> [[nodiscard]] std::optional<Plane4T<Real>> PlaneFromPoints(const Vec3T<Real>& a, const Vec3T<Real>& b, const Vec3T<Real>& c) noexcept
{
    const Vec3T<Real> d1 = Subtract(b, a);
    const Vec3T<Real> d2 = Subtract(c, a);
    Vec3T<Real> normal = Cross(d2, d1);
    if (Normalize(normal) == 0) {
        return std::nullopt;
    }
    return Plane4T<Real>{normal[0], normal[1], normal[2], Dot<Real>(a, normal)};
}

// whether the quadratic curve is not flat enough for the collision
template <typename Real> [[nodiscard]] bool NeedsSubdivision(const Vec3T<Real>& a, const Vec3T<Real>& b, const Vec3T<Real>& c) noexcept
{
    const auto half = static_cast<Real>(0.5);
    Vec3T<Real> cmid{};
    Vec3T<Real> lmid{};

    // calculate the linear midpoint
    for (std::size_t i = 0; i < 3; i++) {
        lmid[i] = half * (a[i] + c[i]);
    }

    // calculate the exact curve midpoint
    for (std::size_t i = 0; i < 3; i++) {
        cmid[i] = half * ((half * (a[i] + b[i])) + (half * (b[i] + c[i])));
    }

    // see if the curve is far enough away from the linear mid
    const Real dist = LengthSquared(Subtract(cmid, lmid));
    return dist >= static_cast<Real>(SUBDIVIDE_DISTANCE * SUBDIVIDE_DISTANCE);
}

template <typename Real> [[nodiscard]] bool ComparePoints(const Vec3T<Real>& a, const Vec3T<Real>& b) noexcept
{
    const auto epsilon = static_cast<Real>(POINT_EPSILON);
    for (std::size_t i = 0; i < 3; i++) {
        const Real d = a[i] - b[i];
        if (d < -epsilon || d > epsilon) {
            return false;
        }
    }
    return true;
}

enum class PlaneMatch {
    DIFFERENT,
    SAME,
    FLIPPED, // the same plane facing the other way
};

template <typename Real> [[nodiscard]] bool Close(const Plane4T<Real>& a, const Plane4T<Real>& b) noexcept
{
    const auto normalEpsilon = static_cast<Real>(NORMAL_EPSILON);
    return RealMath<Real>::Abs(a[0] - b[0]) < normalEpsilon && RealMath<Real>::Abs(a[1] - b[1]) < normalEpsilon &&
           RealMath<Real>::Abs(a[2] - b[2]) < normalEpsilon && RealMath<Real>::Abs(a[3] - b[3]) < static_cast<Real>(DIST_EPSILON);
}

template <typename Real> [[nodiscard]] PlaneMatch PlaneEqual(const PatchPlane<Real>& p, const Plane4T<Real>& plane) noexcept
{
    if (Close(p.plane, plane)) {
        return PlaneMatch::SAME;
    }

    const Plane4T<Real> invplane{-plane[0], -plane[1], -plane[2], -plane[3]};

    if (Close(p.plane, invplane)) {
        return PlaneMatch::FLIPPED;
    }

    return PlaneMatch::DIFFERENT;
}

// a plane of the patch's list, and whether it faces the other way than the plane looked for
struct FoundPlane {
    int plane = 0;
    bool flipped = false;
};

template <typename Real> void SnapVector(Vec3T<Real>& normal) noexcept
{
    const auto epsilon = static_cast<Real>(NORMAL_EPSILON);
    for (std::size_t i = 0; i < 3; i++) {
        if (RealMath<Real>::Abs(normal[i] - 1) < epsilon) {
            normal = {};
            normal[i] = 1;
            break;
        }
        if (RealMath<Real>::Abs(normal[i] - -1) < epsilon) {
            normal = {};
            normal[i] = -1;
            break;
        }
    }
}

// a plane with its normal turned: 0 - x, as the engine's VectorSubtract(vec3_origin, plane, plane) (not -x: a zero
// keeps its sign)
template <typename Real> [[nodiscard]] Plane4T<Real> Flipped(const Plane4T<Real>& plane) noexcept
{
    return {0 - plane[0], 0 - plane[1], 0 - plane[2], -plane[3]};
}

} // namespace patching

template <typename Real> std::expected<Winding<Real>, FacetPolygonError> FacetPolygon(std::span<const PatchPlane<Real>> planes, const Facet& facet) noexcept
{
    const Plane4T<Real>& surface = planes[static_cast<std::size_t>(facet.surfacePlane)].plane;
    std::optional<Winding<Real>> w = BaseWindingForPlane(Normal(surface), surface[3]);
    if (!w) {
        return std::unexpected(FacetPolygonError::NO_AXIS);
    }
    for (int j = 0; j < facet.numBorders; j++) {
        const int border = facet.borderPlanes[static_cast<std::size_t>(j)];
        if (border == -1) {
            return std::unexpected(FacetPolygonError::OPEN);
        }
        if (border == facet.surfacePlane) {
            continue;
        }
        // a border's normal points out of the facet unless it is marked inward
        Plane4T<Real> plane = planes[static_cast<std::size_t>(border)].plane;
        if (!facet.borderInward[static_cast<std::size_t>(j)]) {
            plane = patching::Flipped(plane);
        }

        const ChopResult chopped = ChopWindingInPlace(*w, plane, static_cast<Real>(patching::CUT_EPSILON));
        if (chopped == ChopResult::TOO_MANY_POINTS) {
            return std::unexpected(FacetPolygonError::TOO_MANY_POINTS);
        }
        if (chopped == ChopResult::GONE) {
            return std::unexpected(FacetPolygonError::GONE); // winding was completely chopped away
        }
    }
    return *w;
}

template <typename Real> struct PatchBuilder<Real>::Work {
    using Point = Vec3T<Real>;
    static constexpr int MAX_GRID_SIZE = patching::MAX_GRID_SIZE;

    explicit Work(std::vector<Message>& messages_) : messages(&messages_) {}

    // the grid's points, [column][row], a column every MAX_GRID_SIZE points
    struct Grid {
        int width = 0;
        int height = 0;
        bool wrapWidth = false;
        bool wrapHeight = false;
        std::vector<Point> points = std::vector<Point>(static_cast<std::size_t>(MAX_GRID_SIZE) * MAX_GRID_SIZE);

        [[nodiscard]] Point& At(int i, int j) noexcept { return points[(static_cast<std::size_t>(i) * MAX_GRID_SIZE) + static_cast<std::size_t>(j)]; }
    };

    std::vector<Message>* messages; // not null
    Grid grid;
    // the planes of the grid's two triangles of each quad, [column][row][triangle]: -1 for a degenerate triangle
    std::vector<int> gridPlanes = std::vector<int>(static_cast<std::size_t>(MAX_GRID_SIZE) * MAX_GRID_SIZE * 2);
    std::vector<PatchPlane<Real>> planes;
    std::vector<Facet> facets;
    std::string error; // set by the first failure; the generation then ends and the patch is refused

    [[nodiscard]] int& GridPlane(int i, int j, int tri) noexcept
    {
        return gridPlanes[((((static_cast<std::size_t>(i) * MAX_GRID_SIZE) + static_cast<std::size_t>(j)) * 2) + static_cast<std::size_t>(tri))];
    }

    void Fail(std::string text)
    {
        if (error.empty()) {
            error = std::move(text);
        }
    }

    // the message goes into the load's list, which the work does not own
    void Say(MessageLevel level, std::string text) const { messages->push_back({.level = level, .text = std::move(text)}); }

    // the curve a, b, c cut in two: the middle of a and b, the curve's middle, the middle of b and c
    [[nodiscard]] static std::array<Point, 3> Subdivide(const Point& a, const Point& b, const Point& c) noexcept
    {
        const auto half = static_cast<Real>(0.5);
        std::array<Point, 3> out{};
        for (std::size_t i = 0; i < 3; i++) {
            out[0][i] = half * (a[i] + b[i]);
            out[2][i] = half * (b[i] + c[i]);
            out[1][i] = half * (out[0][i] + out[2][i]);
        }
        return out;
    }

    // swaps the rows and columns in place
    void TransposeGrid() noexcept
    {
        if (grid.width > grid.height) {
            for (int i = 0; i < grid.height; i++) {
                for (int j = i + 1; j < grid.width; j++) {
                    if (j < grid.height) {
                        std::swap(grid.At(i, j), grid.At(j, i));
                    }
                    else {
                        grid.At(i, j) = grid.At(j, i);
                    }
                }
            }
        }
        else {
            for (int i = 0; i < grid.width; i++) {
                for (int j = i + 1; j < grid.height; j++) {
                    if (j < grid.width) {
                        std::swap(grid.At(j, i), grid.At(i, j));
                    }
                    else {
                        grid.At(j, i) = grid.At(i, j);
                    }
                }
            }
        }

        std::swap(grid.width, grid.height);
        std::swap(grid.wrapWidth, grid.wrapHeight);
    }

    // wrapWidth set when the left and right columns are equal
    void SetGridWrapWidth() noexcept
    {
        const auto epsilon = static_cast<Real>(WRAP_POINT_EPSILON);
        int i = 0;
        for (; i < grid.height; i++) {
            std::size_t j = 0;
            for (; j < 3; j++) {
                const Real d = grid.At(0, i)[j] - grid.At(grid.width - 1, i)[j];
                if (d < -epsilon || d > epsilon) {
                    break;
                }
            }
            if (j != 3) {
                break;
            }
        }
        grid.wrapWidth = i == grid.height;
    }

    // columns added as necessary to the grid until all the approximating points are within SUBDIVIDE_DISTANCE from
    // the true curve
    void SubdivideGridColumns()
    {
        for (int i = 0; i < grid.width - 2;) {
            // grid.At(i, x) is an interpolating control point, grid.At(i + 1, x) an approximating one, grid.At(i + 2, x)
            // an interpolating one

            // first see if we can collapse the approximating column away
            int j = 0;
            for (; j < grid.height; j++) {
                if (patching::NeedsSubdivision(grid.At(i, j), grid.At(i + 1, j), grid.At(i + 2, j))) {
                    break;
                }
            }
            if (j == grid.height) {
                // all of the points were close enough to the linear midpoints that we can collapse the entire column
                // away
                for (j = 0; j < grid.height; j++) {
                    // remove the column
                    for (int k = i + 2; k < grid.width; k++) {
                        grid.At(k - 1, j) = grid.At(k, j);
                    }
                }

                grid.width--;

                // go to the next curve segment
                i++;
                continue;
            }

            // we need to subdivide the curve
            if (grid.width + 2 > MAX_GRID_SIZE) {
                Fail(fmt::format("CM_SubdivideGridColumns: more than {} columns", MAX_GRID_SIZE));
                return;
            }
            for (j = 0; j < grid.height; j++) {
                // save the control points now
                const Point prev = grid.At(i, j);
                const Point mid = grid.At(i + 1, j);
                const Point next = grid.At(i + 2, j);

                // make room for two additional columns in the grid: column i + 1 will be replaced, column i + 2 will
                // become i + 4; i + 1, i + 2 and i + 3 will be generated
                for (int k = grid.width - 1; k > i + 1; k--) {
                    grid.At(k + 2, j) = grid.At(k, j);
                }

                // generate the subdivided points
                const std::array<Point, 3> subdivided = Subdivide(prev, mid, next);
                grid.At(i + 1, j) = subdivided[0];
                grid.At(i + 2, j) = subdivided[1];
                grid.At(i + 3, j) = subdivided[2];
            }

            grid.width += 2;

            // the new approximating point at i + 1 may need to be removed or subdivided farther, so don't advance i
        }
    }

    // identical columns removed
    void RemoveDegenerateColumns() noexcept
    {
        for (int i = 0; i < grid.width - 1; i++) {
            int j = 0;
            for (; j < grid.height; j++) {
                if (!patching::ComparePoints(grid.At(i, j), grid.At(i + 1, j))) {
                    break;
                }
            }

            if (j != grid.height) {
                continue; // not degenerate
            }

            for (j = 0; j < grid.height; j++) {
                // remove the column
                for (int k = i + 2; k < grid.width; k++) {
                    grid.At(k - 1, j) = grid.At(k, j);
                }
            }
            grid.width--;

            // check against the next column
            i--;
        }
    }

    [[nodiscard]] patching::FoundPlane FindPlane2(const Plane4T<Real>& plane)
    {
        // see if the points are close enough to an existing plane
        for (std::size_t i = 0; i < planes.size(); i++) {
            const patching::PlaneMatch match = patching::PlaneEqual(planes[i], plane);
            if (match != patching::PlaneMatch::DIFFERENT) {
                return {.plane = static_cast<int>(i), .flipped = match == patching::PlaneMatch::FLIPPED};
            }
        }

        // add a new plane
        if (planes.size() == MAX_PATCH_PLANES) {
            Fail(fmt::format("CM_FindPlane2: MAX_PATCH_PLANES ({})", MAX_PATCH_PLANES));
            return {.plane = 0, .flipped = false};
        }

        planes.push_back({.plane = plane, .signbits = SignbitsForNormal(plane)});
        return {.plane = static_cast<int>(planes.size()) - 1, .flipped = false};
    }

    // whether the point is within PLANE_TRI_EPSILON of the plane
    [[nodiscard]] static bool OnPlane(const Point& p, const Plane4T<Real>& plane) noexcept
    {
        const auto epsilon = static_cast<Real>(PLANE_TRI_EPSILON);
        const Real d = Dot<Real>(p, plane) - plane[3];
        return !(d < -epsilon || d > epsilon);
    }

    [[nodiscard]] int FindPlane(const Point& p1, const Point& p2, const Point& p3)
    {
        const std::optional<Plane4T<Real>> found = patching::PlaneFromPoints(p1, p2, p3);
        if (!found) {
            return -1;
        }
        const Plane4T<Real>& plane = *found;

        // see if the points are close enough to an existing plane
        for (std::size_t i = 0; i < planes.size(); i++) {
            const Plane4T<Real>& existing = planes[i].plane;
            if (Dot<Real>(plane, existing) < 0) {
                continue; // allow backwards planes?
            }

            if (!OnPlane(p1, existing) || !OnPlane(p2, existing) || !OnPlane(p3, existing)) {
                continue;
            }

            // found it
            return static_cast<int>(i);
        }

        // add a new plane
        if (planes.size() == MAX_PATCH_PLANES) {
            Fail(fmt::format("CM_FindPlane: MAX_PATCH_PLANES ({})", MAX_PATCH_PLANES));
            return -1;
        }

        planes.push_back({.plane = plane, .signbits = SignbitsForNormal(plane)});
        return static_cast<int>(planes.size()) - 1;
    }

    [[nodiscard]] patching::PlaneSide PointOnPlaneSide(const Point& p, int planeNum) const noexcept
    {
        if (planeNum == -1) {
            return patching::PlaneSide::ON;
        }
        const Plane4T<Real>& plane = planes[static_cast<std::size_t>(planeNum)].plane;

        const Real d = Dot<Real>(p, plane) - plane[3];

        if (d > static_cast<Real>(PLANE_TRI_EPSILON)) {
            return patching::PlaneSide::FRONT;
        }

        if (d < -static_cast<Real>(PLANE_TRI_EPSILON)) {
            return patching::PlaneSide::BACK;
        }

        return patching::PlaneSide::ON;
    }

    // a triangle's plane, the other triangle's when it is degenerate: -1 when both are (should never happen)
    [[nodiscard]] int ResolvedGridPlane(int i, int j, int tri) noexcept
    {
        int p = GridPlane(i, j, tri);
        if (p != -1) {
            return p;
        }
        p = GridPlane(i, j, tri == 0 ? 1 : 0);
        if (p != -1) {
            return p;
        }
        return -1;
    }

    // the plane through an edge of the quad i, j, perpendicular to the triangle beside it (k: 0 top, 1 right, 2 bottom,
    // 3 left, 4 the diagonal out of triangle 0, 5 out of triangle 1)
    [[nodiscard]] int EdgePlaneNum(int i, int j, int k)
    {
        Point p1{};
        Point p2{};
        int p = -1;
        bool forward = true; // the plane through p1, p2, up; else p2, p1, up

        switch (k) {
        case 0: // top border
            p1 = grid.At(i, j);
            p2 = grid.At(i + 1, j);
            p = ResolvedGridPlane(i, j, 0);
            break;
        case 2: // bottom border
            p1 = grid.At(i, j + 1);
            p2 = grid.At(i + 1, j + 1);
            p = ResolvedGridPlane(i, j, 1);
            forward = false;
            break;
        case 3: // left border
            p1 = grid.At(i, j);
            p2 = grid.At(i, j + 1);
            p = ResolvedGridPlane(i, j, 1);
            forward = false;
            break;
        case 1: // right border
            p1 = grid.At(i + 1, j);
            p2 = grid.At(i + 1, j + 1);
            p = ResolvedGridPlane(i, j, 0);
            break;
        case 4: // diagonal out of triangle 0
            p1 = grid.At(i + 1, j + 1);
            p2 = grid.At(i, j);
            p = ResolvedGridPlane(i, j, 0);
            break;
        default: // 5: diagonal out of triangle 1
            assert(k == 5);
            p1 = grid.At(i, j);
            p2 = grid.At(i + 1, j + 1);
            p = ResolvedGridPlane(i, j, 1);
            break;
        }
        if (p == -1) {
            return -1;
        }
        const Point up = MultiplyAdd(p1, static_cast<Real>(4), Normal(planes[static_cast<std::size_t>(p)].plane));
        return forward ? FindPlane(p1, p2, up) : FindPlane(p2, p1, up);
    }

    // which: -1 the quad's facet, 0 its first triangle, 1 its second
    void SetBorderInward(Facet& facet, int i, int j, int which)
    {
        std::array<Point, 4> points{};
        int numPoints = 0;

        switch (which) {
        case -1:
            points[0] = grid.At(i, j);
            points[1] = grid.At(i + 1, j);
            points[2] = grid.At(i + 1, j + 1);
            points[3] = grid.At(i, j + 1);
            numPoints = 4;
            break;
        case 0:
            points[0] = grid.At(i, j);
            points[1] = grid.At(i + 1, j);
            points[2] = grid.At(i + 1, j + 1);
            numPoints = 3;
            break;
        default:
            assert(which == 1);
            points[0] = grid.At(i + 1, j + 1);
            points[1] = grid.At(i, j + 1);
            points[2] = grid.At(i, j);
            numPoints = 3;
            break;
        }

        for (int k = 0; k < facet.numBorders; k++) {
            int front = 0;
            int back = 0;

            for (int l = 0; l < numPoints; l++) {
                const patching::PlaneSide side = PointOnPlaneSide(points[static_cast<std::size_t>(l)], facet.borderPlanes[static_cast<std::size_t>(k)]);
                if (side == patching::PlaneSide::FRONT) {
                    front++;
                }
                if (side == patching::PlaneSide::BACK) {
                    back++;
                }
            }

            if (front != 0 && back == 0) {
                facet.borderInward[static_cast<std::size_t>(k)] = true;
            }
            else if (back != 0 && front == 0) {
                facet.borderInward[static_cast<std::size_t>(k)] = false;
            }
            else if (front == 0 && back == 0) {
                // flat side border
                facet.borderPlanes[static_cast<std::size_t>(k)] = -1;
            }
            else {
                // bisecting side border
                Say(MessageLevel::DEVELOPER, "WARNING: CM_SetBorderInward: mixed plane sides");
                facet.borderInward[static_cast<std::size_t>(k)] = false;
            }
        }
    }

    // the facet's polygon (FacetPolygon); none when it was cut away, or a failure of the generation
    [[nodiscard]] std::optional<Winding<Real>> FacetWinding(const Facet& facet)
    {
        std::expected<Winding<Real>, FacetPolygonError> w = FacetPolygon<Real>(planes, facet);
        if (w) {
            return *w;
        }
        if (w.error() == FacetPolygonError::NO_AXIS) {
            Fail("BaseWindingForPlane: no axis found");
        }
        else if (w.error() == FacetPolygonError::TOO_MANY_POINTS) {
            Fail("ClipWinding: MAX_POINTS_ON_WINDING");
        }
        return std::nullopt;
    }

    // false when the facet isn't bounded by its borders
    [[nodiscard]] bool ValidateFacet(const Facet& facet)
    {
        if (facet.surfacePlane == -1) {
            return false;
        }

        const std::optional<Winding<Real>> w = FacetWinding(facet);
        if (!w) {
            return false;
        }

        // see if the facet is unreasonably large
        const auto limit = static_cast<Real>(MAX_MAP_BOUNDS);
        const BoundsT<Real> bounds = WindingBounds(*w);
        for (std::size_t j = 0; j < 3; j++) {
            if (bounds.maxs[j] - bounds.mins[j] > limit) {
                return false; // we must be missing a plane
            }
            if (bounds.mins[j] >= limit) {
                return false;
            }
            if (bounds.maxs[j] <= -limit) {
                return false;
            }
        }
        return true; // winding is fine
    }

    // a border plane added after the facet's, or a message when the facet has as many as it can hold (ioquake3 refuses
    // the plane there; the engine wrote past the facet's arrays)
    [[nodiscard]] bool RoomForBorder(const Facet& facet) const
    {
        if (facet.numBorders >= MAX_FACET_BORDERS) {
            Say(MessageLevel::ERROR, "too many bevels");
            return false;
        }
        return true;
    }

    // whether the plane is the facet's surface or already one of its borders
    [[nodiscard]] bool HasPlane(const Facet& facet, const Plane4T<Real>& plane) const noexcept
    {
        if (patching::PlaneEqual(planes[static_cast<std::size_t>(facet.surfacePlane)], plane) != patching::PlaneMatch::DIFFERENT) {
            return true;
        }
        for (int i = 0; i < facet.numBorders; i++) {
            if (patching::PlaneEqual(planes[static_cast<std::size_t>(facet.borderPlanes[static_cast<std::size_t>(i)])], plane) !=
                patching::PlaneMatch::DIFFERENT) {
                return true;
            }
        }
        return false;
    }

    void AddFacetBevels(Facet& facet)
    {
        const std::optional<Winding<Real>> found = FacetWinding(facet);
        if (!found) {
            return;
        }
        const Winding<Real>& w = *found;

        const BoundsT<Real> bounds = WindingBounds(w);

        // add the axial planes
        for (std::size_t axis = 0; axis < 3; axis++) {
            for (int dir = -1; dir <= 1; dir += 2) {
                Plane4T<Real> plane{};
                plane[axis] = static_cast<Real>(dir);
                if (dir == 1) {
                    plane[3] = bounds.maxs[axis];
                }
                else {
                    plane[3] = -bounds.mins[axis];
                }
                // if it's the surface plane, or the plane is already present
                if (HasPlane(facet, plane)) {
                    continue;
                }
                if (!RoomForBorder(facet)) {
                    continue;
                }
                const auto n = static_cast<std::size_t>(facet.numBorders);
                const patching::FoundPlane bevel = FindPlane2(plane);
                facet.borderPlanes[n] = bevel.plane;
                facet.borderInward[n] = bevel.flipped;
                facet.numBorders++;
            }
        }

        // add the edge bevels: test the non-axial plane edges
        for (std::size_t j = 0; j < w.numPoints; j++) {
            const std::size_t next = (j + 1) % w.numPoints;
            Point vec = Subtract(w.points[j], w.points[next]);
            // if it's a degenerate edge
            if (Normalize(vec) < static_cast<Real>(0.5)) {
                continue;
            }
            patching::SnapVector(vec);
            std::size_t k = 0;
            for (; k < 3; k++) {
                if (vec[k] == -1 || vec[k] == 1) {
                    break; // axial
                }
            }
            if (k < 3) {
                continue; // only test non-axial edges
            }

            // try the six possible slanted axials from this edge
            for (std::size_t axis = 0; axis < 3; axis++) {
                for (int dir = -1; dir <= 1; dir += 2) {
                    // construct a plane
                    Point vec2{};
                    vec2[axis] = static_cast<Real>(dir);
                    Point normal = Cross(vec, vec2);
                    if (Normalize(normal) < static_cast<Real>(0.5)) {
                        continue;
                    }
                    const Plane4T<Real> plane{normal[0], normal[1], normal[2], Dot<Real>(w.points[j], normal)};

                    // if all the points of the facet winding are behind this plane, it is a proper edge bevel
                    std::size_t l = 0;
                    for (; l < w.numPoints; l++) {
                        const Real d = Dot<Real>(w.points[l], normal) - plane[3];
                        if (d > static_cast<Real>(0.1)) {
                            break; // point in front
                        }
                    }
                    if (l < w.numPoints) {
                        continue;
                    }

                    // if it's the surface plane, or the plane is already present
                    if (HasPlane(facet, plane)) {
                        continue;
                    }
                    if (!RoomForBorder(facet)) {
                        continue;
                    }
                    const auto n = static_cast<std::size_t>(facet.numBorders);
                    const patching::FoundPlane bevel = FindPlane2(plane);
                    facet.borderPlanes[n] = bevel.plane;

                    for (std::size_t m = 0; m < n; m++) {
                        if (facet.borderPlanes[n] == facet.borderPlanes[m]) {
                            Say(MessageLevel::WARNING, "bevel plane already used");
                        }
                    }

                    facet.borderInward[n] = bevel.flipped;

                    Winding<Real> w2 = w;
                    Plane4T<Real> newplane = planes[static_cast<std::size_t>(facet.borderPlanes[n])].plane;
                    if (!facet.borderInward[n]) {
                        newplane = {-newplane[0], -newplane[1], -newplane[2], -newplane[3]};
                    }
                    const ChopResult chopped = ChopWindingInPlace(w2, newplane, static_cast<Real>(patching::CUT_EPSILON));
                    if (chopped == ChopResult::TOO_MANY_POINTS) {
                        Fail("ClipWinding: MAX_POINTS_ON_WINDING");
                        return;
                    }
                    if (chopped == ChopResult::GONE) {
                        Say(MessageLevel::DEVELOPER, "WARNING: CM_AddFacetBevels... invalid bevel");
                        continue;
                    }

                    facet.numBorders++;
                }
            }
        }

        // add opposite plane
        if (!RoomForBorder(facet)) {
            return;
        }
        const auto n = static_cast<std::size_t>(facet.numBorders);
        facet.borderPlanes[n] = facet.surfacePlane;
        facet.borderInward[n] = true;
        facet.numBorders++;
    }

    // a facet checked and closed by its bevels, kept when it is valid; false when the patch has as many as it can hold
    [[nodiscard]] bool AddFacet(Facet& facet)
    {
        if (ValidateFacet(facet)) {
            AddFacetBevels(facet);
            facets.push_back(facet);
        }
        return error.empty();
    }

    // a border: the plane of the neighbouring triangle, or the edge's own plane when there is none or it is the
    // triangle's own
    [[nodiscard]] int Border(int neighbour, int own, int i, int j, int edgeK)
    {
        if (neighbour == -1 || neighbour == own) {
            return EdgePlaneNum(i, j, edgeK);
        }
        return neighbour;
    }

    void PatchCollideFromGrid(PatchCollide<Real>& pf)
    {
        planes.clear();
        facets.clear();

        // find the planes for each triangle of the grid
        for (int i = 0; i < grid.width - 1; i++) {
            for (int j = 0; j < grid.height - 1; j++) {
                GridPlane(i, j, 0) = FindPlane(grid.At(i, j), grid.At(i + 1, j), grid.At(i + 1, j + 1));
                GridPlane(i, j, 1) = FindPlane(grid.At(i + 1, j + 1), grid.At(i, j + 1), grid.At(i, j));
            }
        }
        if (!error.empty()) {
            return;
        }

        // create the borders for each facet
        for (int i = 0; i < grid.width - 1; i++) {
            for (int j = 0; j < grid.height - 1; j++) {
                const int plane0 = GridPlane(i, j, 0);
                const int plane1 = GridPlane(i, j, 1);

                int top = -1;
                if (j > 0) {
                    top = GridPlane(i, j - 1, 1);
                }
                else if (grid.wrapHeight) {
                    top = GridPlane(i, grid.height - 2, 1);
                }
                top = Border(top, plane0, i, j, 0);

                int bottom = -1;
                if (j < grid.height - 2) {
                    bottom = GridPlane(i, j + 1, 0);
                }
                else if (grid.wrapHeight) {
                    bottom = GridPlane(i, 0, 0);
                }
                bottom = Border(bottom, plane1, i, j, 2);

                int left = -1;
                if (i > 0) {
                    left = GridPlane(i - 1, j, 0);
                }
                else if (grid.wrapWidth) {
                    left = GridPlane(grid.width - 2, j, 0);
                }
                left = Border(left, plane1, i, j, 3);

                int right = -1;
                if (i < grid.width - 2) {
                    right = GridPlane(i + 1, j, 1);
                }
                else if (grid.wrapWidth) {
                    right = GridPlane(0, j, 1);
                }
                right = Border(right, plane0, i, j, 1);

                if (!error.empty()) {
                    return;
                }
                if (facets.size() == MAX_FACETS) {
                    Fail("MAX_FACETS");
                    return;
                }

                Facet facet;
                if (plane0 == plane1) {
                    if (plane0 == -1) {
                        continue; // degenerate
                    }
                    facet.surfacePlane = plane0;
                    facet.numBorders = 4;
                    facet.borderPlanes[0] = top;
                    facet.borderPlanes[1] = right;
                    facet.borderPlanes[2] = bottom;
                    facet.borderPlanes[3] = left;
                    SetBorderInward(facet, i, j, -1);
                    if (!AddFacet(facet)) {
                        return;
                    }
                }
                else {
                    // two separate triangles
                    facet.surfacePlane = plane0;
                    facet.numBorders = 3;
                    facet.borderPlanes[0] = top;
                    facet.borderPlanes[1] = right;
                    facet.borderPlanes[2] = plane1;
                    if (facet.borderPlanes[2] == -1) {
                        facet.borderPlanes[2] = bottom;
                        if (facet.borderPlanes[2] == -1) {
                            facet.borderPlanes[2] = EdgePlaneNum(i, j, 4);
                        }
                    }
                    SetBorderInward(facet, i, j, 0);
                    if (!AddFacet(facet)) {
                        return;
                    }

                    if (facets.size() == MAX_FACETS) {
                        Fail("MAX_FACETS");
                        return;
                    }
                    facet = Facet{};

                    facet.surfacePlane = plane1;
                    facet.numBorders = 3;
                    facet.borderPlanes[0] = bottom;
                    facet.borderPlanes[1] = left;
                    facet.borderPlanes[2] = plane0;
                    if (facet.borderPlanes[2] == -1) {
                        facet.borderPlanes[2] = top;
                        if (facet.borderPlanes[2] == -1) {
                            facet.borderPlanes[2] = EdgePlaneNum(i, j, 5);
                        }
                    }
                    SetBorderInward(facet, i, j, 1);
                    if (!AddFacet(facet)) {
                        return;
                    }
                }
            }
        }

        // copy the results out
        pf.planes = planes;
        pf.facets = facets;
    }
};

template <typename Real> PatchBuilder<Real>::PatchBuilder(std::vector<Message>& messages) : work_(std::make_unique<Work>(messages)) {}

template <typename Real> PatchBuilder<Real>::~PatchBuilder() = default;

template <typename Real> std::expected<PatchCollide<Real>, std::string> PatchBuilder<Real>::Generate(GridSize size, std::span<const Vec3> points)
{
    constexpr int MAX_GRID_SIZE = patching::MAX_GRID_SIZE;
    const int width = size.width;
    const int height = size.height;
    Work& work = *work_;
    work.error.clear();

    if (width <= 2 || height <= 2) {
        return std::unexpected(fmt::format("CM_GeneratePatchFacets: bad parameters: ({}, {})", width, height));
    }

    if (width % 2 == 0 || height % 2 == 0) {
        return std::unexpected(std::string("CM_GeneratePatchFacets: even sizes are invalid for quadratic meshes"));
    }

    if (width > MAX_GRID_SIZE || height > MAX_GRID_SIZE) {
        return std::unexpected(std::string("CM_GeneratePatchFacets: source is > MAX_GRID_SIZE"));
    }

    // build a grid
    typename Work::Grid& grid = work.grid;
    grid.width = width;
    grid.height = height;
    grid.wrapWidth = false;
    grid.wrapHeight = false;
    for (int i = 0; i < width; i++) {
        for (int j = 0; j < height; j++) {
            grid.At(i, j) = ToReal<Real>(points[(static_cast<std::size_t>(j) * static_cast<std::size_t>(width)) + static_cast<std::size_t>(i)]);
        }
    }

    // subdivide the grid
    work.SetGridWrapWidth();
    work.SubdivideGridColumns();
    work.RemoveDegenerateColumns();

    work.TransposeGrid();

    work.SetGridWrapWidth();
    work.SubdivideGridColumns();
    work.RemoveDegenerateColumns();
    if (!work.error.empty()) {
        return std::unexpected(work.error);
    }

    // we now have a grid of points exactly on the curve; the approximate surface defined by these points will be
    // collided against
    BoundsT<Real> bounds;
    bounds.mins = {100000, 100000, 100000};
    bounds.maxs = {-100000, -100000, -100000};
    for (int i = 0; i < grid.width; i++) {
        for (int j = 0; j < grid.height; j++) {
            const Vec3T<Real>& v = grid.At(i, j);
            for (std::size_t k = 0; k < 3; k++) {
                bounds.mins[k] = std::min(bounds.mins[k], v[k]); // replaced when v[k] < mins[k]
                bounds.maxs[k] = std::max(bounds.maxs[k], v[k]); // replaced when maxs[k] < v[k]
            }
        }
    }

    // generate a bsp tree for the surface
    PatchCollide<Real> pf;
    work.PatchCollideFromGrid(pf);
    if (!work.error.empty()) {
        return std::unexpected(work.error);
    }

    // expand by one unit for epsilon purposes, rounded outward to floats
    for (std::size_t k = 0; k < 3; k++) {
        pf.bounds.mins[k] = FloatDown(bounds.mins[k] - 1);
        pf.bounds.maxs[k] = FloatUp(bounds.maxs[k] + 1);
    }

    return pf;
}

namespace patching {

// a point swept against the facets: their surfaces have no volume, so each plane is crossed once
template <typename Real>
[[nodiscard]] std::optional<PatchContact<Real>> TracePointThroughPatchCollide(const TraceWork<Real>& tw, const PatchCollide<Real>& pc) noexcept
{
    // every plane is written before it is read: left uninitialised, for speed (two arrays of MAX_PATCH_PLANES)
    std::array<bool, MAX_PATCH_PLANES> frontFacing;  // NOLINT(cppcoreguidelines-pro-type-member-init)
    std::array<Real, MAX_PATCH_PLANES> intersection; // NOLINT(cppcoreguidelines-pro-type-member-init)
    const auto noIntersection = static_cast<Real>(NO_INTERSECTION);

    // determine the trace's relationship to all planes
    for (std::size_t i = 0; i < pc.planes.size(); i++) {
        const PatchPlane<Real>& plane = pc.planes[i];
        const Real offset = Dot<Real>(tw.Corner(static_cast<std::size_t>(plane.signbits)), plane.plane);
        const Real d1 = Dot<Real>(tw.start, plane.plane) - plane.plane[3] + offset;
        const Real d2 = Dot<Real>(tw.end, plane.plane) - plane.plane[3] + offset;
        frontFacing[i] = !(d1 <= 0); // as the engine's test, a NaN in front
        if (d1 == d2) {
            intersection[i] = noIntersection;
        }
        else {
            intersection[i] = d1 / (d1 - d2);
            if (intersection[i] <= 0) {
                intersection[i] = noIntersection;
            }
        }
    }

    // see if any of the surface planes are intersected; the nearest facet hit so far, from the whole move
    std::optional<PatchContact<Real>> contact;
    Real fraction = 1;
    for (std::size_t f = 0; f < pc.facets.size(); f++) {
        const Facet& facet = pc.facets[f];
        const auto surface = static_cast<std::size_t>(facet.surfacePlane);
        if (!frontFacing[surface]) {
            continue;
        }
        const Real intersect = intersection[surface];
        if (intersect < 0) {
            continue; // surface is behind the starting point
        }
        if (intersect > fraction) {
            continue; // already hit something closer
        }
        int j = 0;
        for (; j < facet.numBorders; j++) {
            const auto k = static_cast<std::size_t>(facet.borderPlanes[static_cast<std::size_t>(j)]);
            if (frontFacing[k] != facet.borderInward[static_cast<std::size_t>(j)]) {
                if (intersection[k] > intersect) {
                    break;
                }
            }
            else {
                if (intersection[k] < intersect) {
                    break;
                }
            }
        }
        if (j == facet.numBorders) {
            // we hit this facet
            const PatchPlane<Real>& plane = pc.planes[surface];

            // calculate intersection with a slight pushoff
            const Real offset = Dot<Real>(tw.Corner(static_cast<std::size_t>(plane.signbits)), plane.plane);
            const Real d1 = Dot<Real>(tw.start, plane.plane) - plane.plane[3] + offset;
            const Real d2 = Dot<Real>(tw.end, plane.plane) - plane.plane[3] + offset;
            fraction = (d1 - static_cast<Real>(SURFACE_CLIP_EPSILON)) / (d1 - d2);

            fraction = std::max(fraction, static_cast<Real>(0)); // 0 when below

            contact = PatchContact<Real>{.fraction = fraction, .plane = plane.plane, .facet = f};
        }
    }
    return contact;
}

// false when the segment is in front of the plane: it misses the whole facet
template <typename Real>
[[nodiscard]] bool CheckFacetPlane(const Plane4T<Real>& plane, const Vec3T<Real>& start, const Vec3T<Real>& end, Real& enterFrac, Real& leaveFrac,
                                   bool& hit) noexcept
{
    const auto epsilon = static_cast<Real>(SURFACE_CLIP_EPSILON);
    hit = false;

    const Real d1 = Dot<Real>(start, plane) - plane[3];
    const Real d2 = Dot<Real>(end, plane) - plane[3];

    // if completely in front of face, no intersection with the entire facet
    if (d1 > 0 && (d2 >= epsilon || d2 >= d1)) {
        return false;
    }

    // if it doesn't cross the plane, the plane isn't relevant
    if (d1 <= 0 && d2 <= 0) {
        return true;
    }

    // crosses face
    if (d1 > d2) { // enter
        const Real f = std::max((d1 - epsilon) / (d1 - d2), static_cast<Real>(0));
        // always favor previous plane hits and thus also the surface plane hit
        if (f > enterFrac) {
            enterFrac = f;
            hit = true;
        }
    }
    else { // leave
        const Real f = std::min((d1 + epsilon) / (d1 - d2), static_cast<Real>(1));
        leaveFrac = std::min(leaveFrac, f);
    }
    return true;
}

// a border plane of the facet facing out of it, moved out by the box: this works even though the plane might be
// flipped because the box is centered
template <typename Real> [[nodiscard]] Plane4T<Real> BorderPlane(const TraceWork<Real>& tw, const PatchPlane<Real>& border, bool inward) noexcept
{
    Plane4T<Real> plane = border.plane;
    if (inward) {
        plane = {-border.plane[0], -border.plane[1], -border.plane[2], -border.plane[3]};
    }
    const Real borderOffset = Dot<Real>(tw.Corner(static_cast<std::size_t>(border.signbits)), plane);
    plane[3] = plane[3] + RealMath<Real>::Abs(borderOffset);
    return plane;
}

} // namespace patching

template <typename Real> std::optional<PatchContact<Real>> TraceThroughPatchCollide(const TraceWork<Real>& tw, const PatchCollide<Real>& pc) noexcept
{
    for (std::size_t i = 0; i < 3; i++) {
        if (tw.bounds.mins[i] > static_cast<Real>(pc.bounds.maxs[i]) || tw.bounds.maxs[i] < static_cast<Real>(pc.bounds.mins[i])) {
            return std::nullopt;
        }
    }

    if (tw.isPoint) {
        return patching::TracePointThroughPatchCollide(tw, pc);
    }

    // the plane of the last facet's hit: a facet hit through no plane of its own keeps it
    Plane4T<Real> bestplane{};
    // the nearest facet hit so far, from the whole move
    std::optional<PatchContact<Real>> contact;
    Real fraction = 1;
    for (std::size_t f = 0; f < pc.facets.size(); f++) {
        const Facet& facet = pc.facets[f];
        Real enterFrac = -1;
        Real leaveFrac = 1;
        int hitnum = -1;
        bool hit = false;

        const PatchPlane<Real>& surface = pc.planes[static_cast<std::size_t>(facet.surfacePlane)];
        Plane4T<Real> plane = surface.plane;
        const Real offset = Dot<Real>(tw.Corner(static_cast<std::size_t>(surface.signbits)), plane);
        plane[3] -= offset;

        if (!patching::CheckFacetPlane(plane, tw.start, tw.end, enterFrac, leaveFrac, hit)) {
            continue;
        }
        if (hit) {
            bestplane = plane;
        }

        int j = 0;
        for (; j < facet.numBorders; j++) {
            const PatchPlane<Real>& border = pc.planes[static_cast<std::size_t>(facet.borderPlanes[static_cast<std::size_t>(j)])];
            plane = patching::BorderPlane(tw, border, facet.borderInward[static_cast<std::size_t>(j)]);

            if (!patching::CheckFacetPlane(plane, tw.start, tw.end, enterFrac, leaveFrac, hit)) {
                break;
            }
            if (hit) {
                hitnum = j;
                bestplane = plane;
            }
        }
        if (j < facet.numBorders) {
            continue;
        }
        // never clip against the back side
        if (hitnum == facet.numBorders - 1) {
            continue;
        }

        if (enterFrac < leaveFrac && enterFrac >= 0 && enterFrac < fraction) {
            fraction = enterFrac;
            contact = PatchContact<Real>{.fraction = enterFrac, .plane = bestplane, .facet = f};
        }
    }
    return contact;
}

template <typename Real> bool PositionTestInPatchCollide(const TraceWork<Real>& tw, const PatchCollide<Real>& pc) noexcept
{
    if (tw.isPoint) {
        return false;
    }

    for (const Facet& facet : pc.facets) {
        const PatchPlane<Real>& surface = pc.planes[static_cast<std::size_t>(facet.surfacePlane)];
        Plane4T<Real> plane = surface.plane;
        const Real offset = Dot<Real>(tw.Corner(static_cast<std::size_t>(surface.signbits)), plane);
        plane[3] -= offset;

        if (Dot<Real>(plane, tw.start) - plane[3] > 0) {
            continue;
        }

        int j = 0;
        for (; j < facet.numBorders; j++) {
            const PatchPlane<Real>& border = pc.planes[static_cast<std::size_t>(facet.borderPlanes[static_cast<std::size_t>(j)])];
            plane = patching::BorderPlane(tw, border, facet.borderInward[static_cast<std::size_t>(j)]);

            if (Dot<Real>(plane, tw.start) - plane[3] > 0) {
                break;
            }
        }
        if (j < facet.numBorders) {
            continue;
        }
        // inside this patch facet
        return true;
    }

    return false;
}

} // namespace collision_part5::detail
