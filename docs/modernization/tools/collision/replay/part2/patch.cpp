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

// patch.cpp -- the curved patches (patch.h): their facets generated from the control points, and the box and the
// point swept against them. The arithmetic is Quake 3's, to the bit: each conversion to double is written where the
// engine's code had it implicitly (a float times 0.5, a float compared with a double constant), in the same order.
//
// Issues for collision against curved surfaces, as Quake 3's code lists them: surface edges need to be handled
// differently than surface planes; plane expansion causes raw surfaces to expand past the expanded bounding box; the
// position test of a volume against a surface is tricky, and of a point not well defined, since the surface has no
// volume. It may misbehave with meshes whose rows or columns degenerate only a few triangles; completely degenerate
// rows and columns are handled.

#include "patch.h"

#include "winding.h"

#include <fmt/format.h>
#include <shared/qcommon/q_libm.h>

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <utility>

namespace collision_part2::detail {

namespace {

constexpr int MAX_GRID_SIZE = 129;
constexpr double POINT_EPSILON = 0.1;
constexpr double NORMAL_EPSILON = 0.00015;
constexpr double DIST_EPSILON = 0.0235;
constexpr float NO_INTERSECTION = 99999;

// a float compared with one of the double constants above: the comparison is made in double, as the engine's was
[[nodiscard]] constexpr double Widened(float x) noexcept
{
    return static_cast<double>(x);
}

enum class PlaneSide {
    FRONT,
    BACK,
    ON,
};

enum class Edge {
    TOP,
    RIGHT,
    BOTTOM,
    LEFT,
};

// the triangle's plane, none when it is degenerate; the normal points out of the clock for clockwise ordered points
[[nodiscard]] std::optional<Plane4> PlaneFromPoints(Vec3View a, Vec3View b, Vec3View c) noexcept
{
    const Vec3 d1 = Subtract(b, a);
    const Vec3 d2 = Subtract(c, a);
    const Vec3 normal = Cross(d2, d1);
    Plane4 plane{normal[0], normal[1], normal[2], 0.0f};
    if (Normalize(std::span<float, 4>(plane).first<3>()) == 0) {
        return std::nullopt;
    }

    plane[3] = Dot(a, Normal(plane));
    return plane;
}

// whether the quadratic curve is not flat enough for the collision
[[nodiscard]] bool NeedsSubdivision(Vec3View a, Vec3View b, Vec3View c) noexcept
{
    Vec3 cmid{};
    Vec3 lmid{};

    // calculate the linear midpoint
    for (std::size_t i = 0; i < 3; i++) {
        lmid[i] = static_cast<float>(0.5 * static_cast<double>(a[i] + c[i]));
    }

    // calculate the exact curve midpoint
    for (std::size_t i = 0; i < 3; i++) {
        cmid[i] = static_cast<float>(0.5 * ((0.5 * static_cast<double>(a[i] + b[i])) + (0.5 * static_cast<double>(b[i] + c[i]))));
    }

    // see if the curve is far enough away from the linear mid
    const float dist = LengthSquared(Subtract(cmid, lmid));
    return dist >= SUBDIVIDE_DISTANCE * SUBDIVIDE_DISTANCE;
}

[[nodiscard]] bool ComparePoints(Vec3View a, Vec3View b) noexcept
{
    for (std::size_t i = 0; i < 3; i++) {
        const float d = a[i] - b[i];
        if (static_cast<double>(d) < -POINT_EPSILON || static_cast<double>(d) > POINT_EPSILON) {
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

[[nodiscard]] PlaneMatch PlaneEqual(const PatchPlane& p, const Plane4& plane) noexcept
{
    if (Widened(Q_fabsf(p.plane[0] - plane[0])) < NORMAL_EPSILON && Widened(Q_fabsf(p.plane[1] - plane[1])) < NORMAL_EPSILON &&
        Widened(Q_fabsf(p.plane[2] - plane[2])) < NORMAL_EPSILON && Widened(Q_fabsf(p.plane[3] - plane[3])) < DIST_EPSILON) {
        return PlaneMatch::SAME;
    }

    const Plane4 invplane{-plane[0], -plane[1], -plane[2], -plane[3]};

    if (Widened(Q_fabsf(p.plane[0] - invplane[0])) < NORMAL_EPSILON && Widened(Q_fabsf(p.plane[1] - invplane[1])) < NORMAL_EPSILON &&
        Widened(Q_fabsf(p.plane[2] - invplane[2])) < NORMAL_EPSILON && Widened(Q_fabsf(p.plane[3] - invplane[3])) < DIST_EPSILON) {
        return PlaneMatch::FLIPPED;
    }

    return PlaneMatch::DIFFERENT;
}

// a plane of the patch's list, and whether it faces the other way than the plane looked for
struct FoundPlane {
    int plane = 0;
    bool flipped = false;
};

void SnapVector(Vec3& normal) noexcept
{
    for (std::size_t i = 0; i < 3; i++) {
        if (Widened(Q_fabsf(normal[i] - 1)) < NORMAL_EPSILON) {
            normal = {};
            normal[i] = 1;
            break;
        }
        if (Widened(Q_fabsf(normal[i] - -1)) < NORMAL_EPSILON) {
            normal = {};
            normal[i] = -1;
            break;
        }
    }
}

// a plane with its normal turned: 0 - x, as the engine's VectorSubtract(vec3_origin, plane, plane) (not -x: a zero
// keeps its sign)
[[nodiscard]] Plane4 Flipped(const Plane4& plane) noexcept
{
    return {0.0f - plane[0], 0.0f - plane[1], 0.0f - plane[2], -plane[3]};
}

// the points of a cut within this distance of its plane are kept on it
constexpr float CUT_EPSILON = 0.1f;

} // namespace

std::expected<Winding, FacetPolygonError> FacetPolygon(std::span<const PatchPlane> planes, const Facet& facet) noexcept
{
    const Plane4& surface = planes[static_cast<std::size_t>(facet.surfacePlane)].plane;
    std::optional<Winding> w = BaseWindingForPlane(Normal(surface), surface[3]);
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
        Plane4 plane = planes[static_cast<std::size_t>(border)].plane;
        if (!facet.borderInward[static_cast<std::size_t>(j)]) {
            plane = Flipped(plane);
        }

        const ChopResult chopped = ChopWindingInPlace(*w, plane, CUT_EPSILON);
        if (chopped == ChopResult::TOO_MANY_POINTS) {
            return std::unexpected(FacetPolygonError::TOO_MANY_POINTS);
        }
        if (chopped == ChopResult::GONE) {
            return std::unexpected(FacetPolygonError::GONE); // winding was completely chopped away
        }
    }
    return *w;
}

struct PatchBuilder::Work {
    explicit Work(std::vector<Message>& messages_) : messages(&messages_) {}

    // the grid's points, [column][row], a column every MAX_GRID_SIZE points
    struct Grid {
        int width = 0;
        int height = 0;
        bool wrapWidth = false;
        bool wrapHeight = false;
        std::vector<Vec3> points = std::vector<Vec3>(static_cast<std::size_t>(MAX_GRID_SIZE) * MAX_GRID_SIZE);

        [[nodiscard]] Vec3& At(int i, int j) noexcept { return points[(static_cast<std::size_t>(i) * MAX_GRID_SIZE) + static_cast<std::size_t>(j)]; }
    };

    std::vector<Message>* messages; // not null
    Grid grid;
    // the planes of the grid's two triangles of each quad, [column][row][triangle]: -1 for a degenerate triangle
    std::vector<int> gridPlanes = std::vector<int>(static_cast<std::size_t>(MAX_GRID_SIZE) * MAX_GRID_SIZE * 2);
    std::vector<PatchPlane> planes;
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
    [[nodiscard]] static std::array<Vec3, 3> Subdivide(Vec3View a, Vec3View b, Vec3View c) noexcept
    {
        std::array<Vec3, 3> out{};
        for (std::size_t i = 0; i < 3; i++) {
            out[0][i] = static_cast<float>(0.5 * static_cast<double>(a[i] + b[i]));
            out[2][i] = static_cast<float>(0.5 * static_cast<double>(b[i] + c[i]));
            out[1][i] = static_cast<float>(0.5 * static_cast<double>(out[0][i] + out[2][i]));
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
        int i = 0;
        for (; i < grid.height; i++) {
            std::size_t j = 0;
            for (; j < 3; j++) {
                const float d = grid.At(0, i)[j] - grid.At(grid.width - 1, i)[j];
                if (static_cast<double>(d) < -WRAP_POINT_EPSILON || static_cast<double>(d) > WRAP_POINT_EPSILON) {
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
                if (NeedsSubdivision(grid.At(i, j), grid.At(i + 1, j), grid.At(i + 2, j))) {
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
                const Vec3 prev = grid.At(i, j);
                const Vec3 mid = grid.At(i + 1, j);
                const Vec3 next = grid.At(i + 2, j);

                // make room for two additional columns in the grid: column i + 1 will be replaced, column i + 2 will
                // become i + 4; i + 1, i + 2 and i + 3 will be generated
                for (int k = grid.width - 1; k > i + 1; k--) {
                    grid.At(k + 2, j) = grid.At(k, j);
                }

                // generate the subdivided points
                const std::array<Vec3, 3> subdivided = Subdivide(prev, mid, next);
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
                if (!ComparePoints(grid.At(i, j), grid.At(i + 1, j))) {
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

    [[nodiscard]] FoundPlane FindPlane2(const Plane4& plane)
    {
        // see if the points are close enough to an existing plane
        for (std::size_t i = 0; i < planes.size(); i++) {
            const PlaneMatch match = PlaneEqual(planes[i], plane);
            if (match != PlaneMatch::DIFFERENT) {
                return {.plane = static_cast<int>(i), .flipped = match == PlaneMatch::FLIPPED};
            }
        }

        // add a new plane
        if (planes.size() == MAX_PATCH_PLANES) {
            Fail(fmt::format("CM_FindPlane2: MAX_PATCH_PLANES ({})", MAX_PATCH_PLANES));
            return {.plane = 0, .flipped = false};
        }

        planes.push_back({.plane = plane, .signbits = SignbitsForNormal(Normal(plane))});
        return {.plane = static_cast<int>(planes.size()) - 1, .flipped = false};
    }

    [[nodiscard]] int FindPlane(Vec3View p1, Vec3View p2, Vec3View p3)
    {
        const std::optional<Plane4> found = PlaneFromPoints(p1, p2, p3);
        if (!found) {
            return -1;
        }
        const Plane4& plane = *found;

        // see if the points are close enough to an existing plane
        for (std::size_t i = 0; i < planes.size(); i++) {
            const Plane4& existing = planes[i].plane;
            if (Dot(Normal(plane), Normal(existing)) < 0) {
                continue; // allow backwards planes?
            }

            float d = Dot(p1, Normal(existing)) - existing[3];
            if (static_cast<double>(d) < -PLANE_TRI_EPSILON || static_cast<double>(d) > PLANE_TRI_EPSILON) {
                continue;
            }

            d = Dot(p2, Normal(existing)) - existing[3];
            if (static_cast<double>(d) < -PLANE_TRI_EPSILON || static_cast<double>(d) > PLANE_TRI_EPSILON) {
                continue;
            }

            d = Dot(p3, Normal(existing)) - existing[3];
            if (static_cast<double>(d) < -PLANE_TRI_EPSILON || static_cast<double>(d) > PLANE_TRI_EPSILON) {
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

        planes.push_back({.plane = plane, .signbits = SignbitsForNormal(Normal(plane))});
        return static_cast<int>(planes.size()) - 1;
    }

    [[nodiscard]] PlaneSide PointOnPlaneSide(Vec3View p, int planeNum) const noexcept
    {
        if (planeNum == -1) {
            return PlaneSide::ON;
        }
        const Plane4& plane = planes[static_cast<std::size_t>(planeNum)].plane;

        const float d = Dot(p, Normal(plane)) - plane[3];

        if (static_cast<double>(d) > PLANE_TRI_EPSILON) {
            return PlaneSide::FRONT;
        }

        if (static_cast<double>(d) < -PLANE_TRI_EPSILON) {
            return PlaneSide::BACK;
        }

        return PlaneSide::ON;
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
        Vec3 p1{};
        Vec3 p2{};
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
        const Vec3 up = MultiplyAdd(p1, 4, Normal(planes[static_cast<std::size_t>(p)].plane));
        return forward ? FindPlane(p1, p2, up) : FindPlane(p2, p1, up);
    }

    // which: -1 the quad's facet, 0 its first triangle, 1 its second
    void SetBorderInward(Facet& facet, int i, int j, int which)
    {
        std::array<Vec3, 4> points{};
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
                const PlaneSide side = PointOnPlaneSide(points[static_cast<std::size_t>(l)], facet.borderPlanes[static_cast<std::size_t>(k)]);
                if (side == PlaneSide::FRONT) {
                    front++;
                }
                if (side == PlaneSide::BACK) {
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
    [[nodiscard]] std::optional<Winding> FacetWinding(const Facet& facet)
    {
        std::expected<Winding, FacetPolygonError> w = FacetPolygon(planes, facet);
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

        const std::optional<Winding> w = FacetWinding(facet);
        if (!w) {
            return false;
        }

        // see if the facet is unreasonably large
        const Bounds bounds = WindingBounds(*w);
        for (std::size_t j = 0; j < 3; j++) {
            if (bounds.maxs[j] - bounds.mins[j] > MAX_MAP_BOUNDS) {
                return false; // we must be missing a plane
            }
            if (bounds.mins[j] >= MAX_MAP_BOUNDS) {
                return false;
            }
            if (bounds.maxs[j] <= -MAX_MAP_BOUNDS) {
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

    void AddFacetBevels(Facet& facet)
    {
        const std::optional<Winding> found = FacetWinding(facet);
        if (!found) {
            return;
        }
        const Winding& w = *found;

        const Bounds bounds = WindingBounds(w);

        // add the axial planes
        for (std::size_t axis = 0; axis < 3; axis++) {
            for (int dir = -1; dir <= 1; dir += 2) {
                Plane4 plane{};
                plane[axis] = static_cast<float>(dir);
                if (dir == 1) {
                    plane[3] = bounds.maxs[axis];
                }
                else {
                    plane[3] = -bounds.mins[axis];
                }
                // if it's the surface plane
                if (PlaneEqual(planes[static_cast<std::size_t>(facet.surfacePlane)], plane) != PlaneMatch::DIFFERENT) {
                    continue;
                }
                // see if the plane is already present
                int i = 0;
                for (; i < facet.numBorders; i++) {
                    if (PlaneEqual(planes[static_cast<std::size_t>(facet.borderPlanes[static_cast<std::size_t>(i)])], plane) != PlaneMatch::DIFFERENT) {
                        break;
                    }
                }

                if (i == facet.numBorders) {
                    if (!RoomForBorder(facet)) {
                        continue;
                    }
                    const auto n = static_cast<std::size_t>(facet.numBorders);
                    const FoundPlane bevel = FindPlane2(plane);
                    facet.borderPlanes[n] = bevel.plane;
                    facet.borderInward[n] = bevel.flipped;
                    facet.numBorders++;
                }
            }
        }

        // add the edge bevels: test the non-axial plane edges
        for (std::size_t j = 0; j < w.numPoints; j++) {
            const std::size_t next = (j + 1) % w.numPoints;
            Vec3 vec = Subtract(w.points[j], w.points[next]);
            // if it's a degenerate edge
            if (static_cast<double>(Normalize(vec)) < 0.5) {
                continue;
            }
            SnapVector(vec);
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
                    Vec3 vec2{};
                    vec2[axis] = static_cast<float>(dir);
                    const Vec3 normal = Cross(vec, vec2);
                    Plane4 plane{normal[0], normal[1], normal[2], 0.0f};
                    if (static_cast<double>(Normalize(std::span<float, 4>(plane).first<3>())) < 0.5) {
                        continue;
                    }
                    plane[3] = Dot(w.points[j], Normal(plane));

                    // if all the points of the facet winding are behind this plane, it is a proper edge bevel
                    std::size_t l = 0;
                    for (; l < w.numPoints; l++) {
                        const float d = Dot(w.points[l], Normal(plane)) - plane[3];
                        if (static_cast<double>(d) > 0.1) {
                            break; // point in front
                        }
                    }
                    if (l < w.numPoints) {
                        continue;
                    }

                    // if it's the surface plane
                    if (PlaneEqual(planes[static_cast<std::size_t>(facet.surfacePlane)], plane) != PlaneMatch::DIFFERENT) {
                        continue;
                    }
                    // see if the plane is already present
                    int i = 0;
                    for (; i < facet.numBorders; i++) {
                        if (PlaneEqual(planes[static_cast<std::size_t>(facet.borderPlanes[static_cast<std::size_t>(i)])], plane) != PlaneMatch::DIFFERENT) {
                            break;
                        }
                    }

                    if (i == facet.numBorders) {
                        if (!RoomForBorder(facet)) {
                            continue;
                        }
                        const auto n = static_cast<std::size_t>(facet.numBorders);
                        const FoundPlane bevel = FindPlane2(plane);
                        facet.borderPlanes[n] = bevel.plane;

                        for (std::size_t m = 0; m < n; m++) {
                            if (facet.borderPlanes[n] == facet.borderPlanes[m]) {
                                Say(MessageLevel::WARNING, "bevel plane already used");
                            }
                        }

                        facet.borderInward[n] = bevel.flipped;

                        Winding w2 = w;
                        Plane4 newplane = planes[static_cast<std::size_t>(facet.borderPlanes[n])].plane;
                        if (!facet.borderInward[n]) {
                            newplane = {-newplane[0], -newplane[1], -newplane[2], -newplane[3]};
                        }
                        const ChopResult chopped = ChopWindingInPlace(w2, newplane, CUT_EPSILON);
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

    void PatchCollideFromGrid(PatchCollide& pf)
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

PatchBuilder::PatchBuilder(std::vector<Message>& messages) : work_(std::make_unique<Work>(messages)) {}

PatchBuilder::~PatchBuilder() = default;

std::expected<PatchCollide, std::string> PatchBuilder::Generate(GridSize size, std::span<const Vec3> points)
{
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
    Work::Grid& grid = work.grid;
    grid.width = width;
    grid.height = height;
    grid.wrapWidth = false;
    grid.wrapHeight = false;
    for (int i = 0; i < width; i++) {
        for (int j = 0; j < height; j++) {
            grid.At(i, j) = points[(static_cast<std::size_t>(j) * static_cast<std::size_t>(width)) + static_cast<std::size_t>(i)];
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
    PatchCollide pf;
    pf.bounds.mins = {100000, 100000, 100000};
    pf.bounds.maxs = {-100000, -100000, -100000};
    for (int i = 0; i < grid.width; i++) {
        for (int j = 0; j < grid.height; j++) {
            const Vec3& v = grid.At(i, j);
            for (std::size_t k = 0; k < 3; k++) {
                pf.bounds.mins[k] = std::min(pf.bounds.mins[k], v[k]); // replaced when v[k] < mins[k]
                pf.bounds.maxs[k] = std::max(pf.bounds.maxs[k], v[k]); // replaced when maxs[k] < v[k]
            }
        }
    }

    // generate a bsp tree for the surface
    work.PatchCollideFromGrid(pf);
    if (!work.error.empty()) {
        return std::unexpected(work.error);
    }

    // expand by one unit for epsilon purposes
    pf.bounds.mins[0] -= 1;
    pf.bounds.mins[1] -= 1;
    pf.bounds.mins[2] -= 1;

    pf.bounds.maxs[0] += 1;
    pf.bounds.maxs[1] += 1;
    pf.bounds.maxs[2] += 1;

    return pf;
}

namespace {

// a point swept against the facets: their surfaces have no volume, so each plane is crossed once
[[nodiscard]] std::optional<PatchContact> TracePointThroughPatchCollide(const TraceWork& tw, const PatchCollide& pc) noexcept
{
    // every plane is written before it is read: left uninitialised, for speed (two arrays of MAX_PATCH_PLANES)
    std::array<bool, MAX_PATCH_PLANES> frontFacing;   // NOLINT(cppcoreguidelines-pro-type-member-init)
    std::array<float, MAX_PATCH_PLANES> intersection; // NOLINT(cppcoreguidelines-pro-type-member-init)

    // determine the trace's relationship to all planes
    for (std::size_t i = 0; i < pc.planes.size(); i++) {
        const PatchPlane& plane = pc.planes[i];
        const float offset = Dot(tw.offsets[static_cast<std::size_t>(plane.signbits)], Normal(plane.plane));
        const float d1 = Dot(tw.start, Normal(plane.plane)) - plane.plane[3] + offset;
        const float d2 = Dot(tw.end, Normal(plane.plane)) - plane.plane[3] + offset;
        frontFacing[i] = !(d1 <= 0); // as the engine's test, a NaN in front
        if (d1 == d2) {
            intersection[i] = NO_INTERSECTION;
        }
        else {
            intersection[i] = d1 / (d1 - d2);
            if (intersection[i] <= 0) {
                intersection[i] = NO_INTERSECTION;
            }
        }
    }

    // see if any of the surface planes are intersected; the nearest facet hit so far, from the whole move
    std::optional<PatchContact> contact;
    float fraction = 1.0f;
    for (std::size_t f = 0; f < pc.facets.size(); f++) {
        const Facet& facet = pc.facets[f];
        const auto surface = static_cast<std::size_t>(facet.surfacePlane);
        if (!frontFacing[surface]) {
            continue;
        }
        const float intersect = intersection[surface];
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
            const PatchPlane& plane = pc.planes[surface];

            // calculate intersection with a slight pushoff
            const float offset = Dot(tw.offsets[static_cast<std::size_t>(plane.signbits)], Normal(plane.plane));
            const float d1 = Dot(tw.start, Normal(plane.plane)) - plane.plane[3] + offset;
            const float d2 = Dot(tw.end, Normal(plane.plane)) - plane.plane[3] + offset;
            fraction = static_cast<float>((static_cast<double>(d1) - SURFACE_CLIP_EPSILON) / static_cast<double>(d1 - d2));

            fraction = std::max(fraction, 0.0f); // 0 when below

            contact = PatchContact{.fraction = fraction, .plane = plane.plane, .facet = f};
        }
    }
    return contact;
}

// false when the segment is in front of the plane: it misses the whole facet
[[nodiscard]] bool CheckFacetPlane(const Plane4& plane, Vec3View start, Vec3View end, float& enterFrac, float& leaveFrac, bool& hit) noexcept
{
    hit = false;

    const float d1 = Dot(start, Normal(plane)) - plane[3];
    const float d2 = Dot(end, Normal(plane)) - plane[3];

    // if completely in front of face, no intersection with the entire facet
    if (d1 > 0 && (static_cast<double>(d2) >= SURFACE_CLIP_EPSILON || d2 >= d1)) {
        return false;
    }

    // if it doesn't cross the plane, the plane isn't relevant
    if (d1 <= 0 && d2 <= 0) {
        return true;
    }

    // crosses face
    if (d1 > d2) { // enter
        const float f = std::max(static_cast<float>((static_cast<double>(d1) - SURFACE_CLIP_EPSILON) / static_cast<double>(d1 - d2)), 0.0f);
        // always favor previous plane hits and thus also the surface plane hit
        if (f > enterFrac) {
            enterFrac = f;
            hit = true;
        }
    }
    else { // leave
        const float f = std::min(static_cast<float>((static_cast<double>(d1) + SURFACE_CLIP_EPSILON) / static_cast<double>(d1 - d2)), 1.0f);
        leaveFrac = std::min(leaveFrac, f);
    }
    return true;
}

} // namespace

std::optional<PatchContact> TraceThroughPatchCollide(const TraceWork& tw, const PatchCollide& pc) noexcept
{
    for (std::size_t i = 0; i < 3; i++) {
        if (tw.bounds.mins[i] > pc.bounds.maxs[i] || tw.bounds.maxs[i] < pc.bounds.mins[i]) {
            return std::nullopt;
        }
    }

    if (tw.isPoint) {
        return TracePointThroughPatchCollide(tw, pc);
    }

    // the plane of the last facet's hit: a facet hit through no plane of its own keeps it
    Plane4 bestplane{};
    // the nearest facet hit so far, from the whole move
    std::optional<PatchContact> contact;
    float fraction = 1.0f;
    for (std::size_t f = 0; f < pc.facets.size(); f++) {
        const Facet& facet = pc.facets[f];
        float enterFrac = -1.0f;
        float leaveFrac = 1.0f;
        int hitnum = -1;
        bool hit = false;

        const PatchPlane& surface = pc.planes[static_cast<std::size_t>(facet.surfacePlane)];
        Plane4 plane = surface.plane;
        const float offset = Dot(tw.offsets[static_cast<std::size_t>(surface.signbits)], Normal(plane));
        plane[3] -= offset;

        if (!CheckFacetPlane(plane, tw.start, tw.end, enterFrac, leaveFrac, hit)) {
            continue;
        }
        if (hit) {
            bestplane = plane;
        }

        int j = 0;
        for (; j < facet.numBorders; j++) {
            const PatchPlane& border = pc.planes[static_cast<std::size_t>(facet.borderPlanes[static_cast<std::size_t>(j)])];
            if (facet.borderInward[static_cast<std::size_t>(j)]) {
                plane = {-border.plane[0], -border.plane[1], -border.plane[2], -border.plane[3]};
            }
            else {
                plane = border.plane;
            }
            // this works even though the plane might be flipped because the box is centered
            const float borderOffset = Dot(tw.offsets[static_cast<std::size_t>(border.signbits)], Normal(plane));
            plane[3] = static_cast<float>(static_cast<double>(plane[3]) + Q_fabs(static_cast<double>(borderOffset)));

            if (!CheckFacetPlane(plane, tw.start, tw.end, enterFrac, leaveFrac, hit)) {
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
            contact = PatchContact{.fraction = enterFrac, .plane = bestplane, .facet = f};
        }
    }
    return contact;
}

bool PositionTestInPatchCollide(const TraceWork& tw, const PatchCollide& pc) noexcept
{
    if (tw.isPoint) {
        return false;
    }

    for (const Facet& facet : pc.facets) {
        const PatchPlane& surface = pc.planes[static_cast<std::size_t>(facet.surfacePlane)];
        Plane4 plane = surface.plane;
        const float offset = Dot(tw.offsets[static_cast<std::size_t>(surface.signbits)], Normal(plane));
        plane[3] -= offset;

        if (Dot(Normal(plane), tw.start) - plane[3] > 0.0f) {
            continue;
        }

        int j = 0;
        for (; j < facet.numBorders; j++) {
            const PatchPlane& border = pc.planes[static_cast<std::size_t>(facet.borderPlanes[static_cast<std::size_t>(j)])];
            if (facet.borderInward[static_cast<std::size_t>(j)]) {
                plane = {-border.plane[0], -border.plane[1], -border.plane[2], -border.plane[3]};
            }
            else {
                plane = border.plane;
            }
            // this works even though the plane might be flipped because the box is centered
            const float borderOffset = Dot(tw.offsets[static_cast<std::size_t>(border.signbits)], Normal(plane));
            plane[3] = static_cast<float>(static_cast<double>(plane[3]) + Q_fabs(static_cast<double>(borderOffset)));

            if (Dot(Normal(plane), tw.start) - plane[3] > 0.0f) {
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

} // namespace collision_part2::detail
