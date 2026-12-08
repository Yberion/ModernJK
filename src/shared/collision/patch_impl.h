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

// patch_impl.h -- the curved patches' definitions (patch.h): their facets generated from the renderer's grid of points
// (grid.h), and the box and the point swept against them, Quake 3's operations in their order, computed in Real from the
// grid's floats (vector.h). Included by patch.cpp, which instantiates them for double.
//
// Issues for collision against curved surfaces, as Quake 3's code lists them: surface edges need to be handled
// differently than surface planes; plane expansion causes raw surfaces to expand past the expanded bounding box; the
// position test of a volume against a surface is tricky, and of a point not well defined, since the surface has no
// volume. It may misbehave with meshes whose rows or columns degenerate only a few triangles; completely degenerate
// rows and columns are handled.

#include "patch.h"

#include "winding.h"

#include <shared/qcommon/q_libm.h>

#include <fmt/format.h>

#include <algorithm>
#include <bit>
#include <cassert>
#include <concepts>
#include <cstdint>
#include <cstddef>
#include <limits>
#include <ranges>
#include <unordered_map>
#include <utility>

namespace collision::detail {

namespace patching {

// a grid's facets at most, two triangles a quad of the largest grid, and its planes at most, each facet's surface and
// borders: limits a patch never reaches, as its grid never passes the renderer's largest
inline constexpr std::size_t MAX_PATCH_FACETS = static_cast<std::size_t>(MAX_DRAWN_GRID_SIZE - 1) * (MAX_DRAWN_GRID_SIZE - 1) * 2;
inline constexpr std::size_t MAX_PATCH_PLANE_COUNT = MAX_PATCH_FACETS * (MAX_FACET_BORDERS + 1);

// The generation's tolerances, at the scale of the floats the grid's points are made of (their last bits at the maps'
// coordinates are a few thousandths of a unit): Quake 3's (0.1 for a point on a plane and a polygon's cut, 0.0001 and
// 0.02 for two planes taken for one) were made for facets within 16 units of the curve; on the renderer's finer
// triangles they drop facets and let a bevel cut into one.
// a point this close to a plane is on it: a triangle's points on a plane found before, a facet's points on a border
inline constexpr double PLANE_EPSILON = 0.0001;
// two planes this close are one: the same plane computed from other points (a facet's edge from its two ends)
inline constexpr double NORMAL_EPSILON = 1e-9;
inline constexpr double DIST_EPSILON = 1e-6;
// the points of a cut within this distance of its plane are kept on it; a bevel taken with no point farther in front
inline constexpr float CUT_EPSILON = 0.0001f;
inline constexpr double BEVEL_EPSILON = 0.0001;
// the first and last columns (rows) of a grid this close are one: the grid wraps around
inline constexpr double WRAP_EPSILON = 0.01;
// a neighbouring triangle's plane bounds a facet only when it holds their edge's ends this closely
inline constexpr double EDGE_EPSILON = 1e-6;
// an edge's direction this close to an axis is taken for the axis: the compiler's rule for a facet's bevels
inline constexpr double AXIS_EPSILON = 0.0001;
// an edge's plane through its two ends and a third point this far up the triangle's normal from the first
inline constexpr double EDGE_PLANE_RISE = 4;
// a facet's edge shorter than this makes no bevel, nor an edge whose cross product with an axis is shorter (within
// 30 degrees of it)
inline constexpr double BEVEL_MIN_LENGTH = 0.5;
inline constexpr double NO_INTERSECTION = 99999;

// a patch's hierarchy of facets: leaves of this many facets at most, none for a patch of no more than FACETS_ALONE; a
// trace's candidates held in a list of CANDIDATES, every facet tested past it
inline constexpr std::uint32_t FACET_LEAF_SIZE = 4;
inline constexpr std::size_t FACETS_ALONE = 8;
inline constexpr std::size_t CANDIDATES = 128;
inline constexpr std::size_t FACET_STACK = 64;
// the boxes of the facets a trace may meet widened: a box meets a facet's planes within SURFACE_CLIP_EPSILON, and the
// rounding of its tests
inline constexpr double FACET_PAD = 0.01;

enum class PlaneSide {
    FRONT,
    BACK,
    ON,
};

// the triangle's plane, none when it is degenerate; the normal points out of the clock for clockwise ordered points
template <typename Real> [[nodiscard]] std::optional<Plane4T<Real>> PlaneFromPoints(const std::array<Vec3T<Real>, 3>& points) noexcept
{
    const auto& [a, b, c] = points;
    const Vec3T<Real> d1 = Subtract(b, a);
    const Vec3T<Real> d2 = Subtract(c, a);
    Vec3T<Real> normal = Cross(d2, d1);
    if (Normalize(normal) == 0) {
        return std::nullopt;
    }
    return Plane4T<Real>{normal[0], normal[1], normal[2], Dot<Real>(a, normal)};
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

template <typename Real> [[nodiscard]] PlaneMatch PlaneEqual(const Plane4T<Real>& p, const Plane4T<Real>& plane) noexcept
{
    if (Close(p, plane)) {
        return PlaneMatch::SAME;
    }

    const Plane4T<Real> invplane{-plane[0], -plane[1], -plane[2], -plane[3]};

    if (Close(p, invplane)) {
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
    const auto epsilon = static_cast<Real>(AXIS_EPSILON);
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

// a quad of the grid, between its points (i, j) and (i + 1, j + 1), cut into two triangles by the diagonal between them
struct Quad {
    int i = 0;
    int j = 0;
};

// an edge of a quad: its four sides, and its diagonal as the border of either triangle
enum class QuadEdge {
    TOP,
    RIGHT,
    BOTTOM,
    LEFT,
    DIAGONAL_0, // the diagonal out of triangle 0
    DIAGONAL_1, // out of triangle 1
};

// what of a quad a facet covers
enum class FacetShape {
    QUAD,            // the whole quad, its two triangles in one plane
    FIRST_TRIANGLE,  // triangle 0: (i, j), (i + 1, j), (i + 1, j + 1)
    SECOND_TRIANGLE, // triangle 1: (i + 1, j + 1), (i, j + 1), (i, j)
};

// a facet's planes, numbered in the patch's list: as the generation builds it (FacetDraft: a border flat or not found
// yet, or the surface of a degenerate triangle, is none), then kept (KeptFacet: its polygon cut by each, every one
// found), packed at the end into a Facet and its row of PatchCollide::borders
template <typename PlaneNum> struct FacetPlanes {
    PlaneNum surfacePlane{};
    int numBorders = 0;
    int firstBevel = 0; // the grid's borders before it: 3 or 4
    std::array<PlaneNum, MAX_FACET_BORDERS> borderPlanes{};
    std::array<bool, MAX_FACET_BORDERS> borderInward{}; // the plane's normal points into the facet: tested flipped
};
using FacetDraft = FacetPlanes<std::optional<int>>;
using KeptFacet = FacetPlanes<int>;

// a border as FacetPolygon reads it: its plane's number (none: missing), and whether its normal points into the facet
struct BorderOf {
    std::optional<int> plane;
    bool inward = false;
};

// FacetPolygon of a facet whose surface plane is surface and whose borders are borders' BorderOf values, in order
template <typename Real, std::ranges::input_range Borders>
[[nodiscard]] std::expected<Winding<Real>, FacetPolygonError> CutFacetPolygon(std::span<const Plane4T<Real>> planes, int surface, Borders borders) noexcept
{
    const Plane4T<Real>& surfacePlane = planes[static_cast<std::size_t>(surface)];
    std::optional<Winding<Real>> w = BaseWindingForPlane(Normal(surfacePlane), surfacePlane[3]);
    if (!w) {
        return std::unexpected(FacetPolygonError::NO_AXIS);
    }
    for (const BorderOf b : borders) {
        if (!b.plane) {
            return std::unexpected(FacetPolygonError::OPEN);
        }
        if (b.plane == surface) {
            continue;
        }
        // a border's normal points out of the facet unless it is marked inward
        Plane4T<Real> plane = planes[static_cast<std::size_t>(*b.plane)];
        if (!b.inward) {
            plane = Flipped(plane);
        }

        const ChopResult chopped = ChopWindingInPlace(*w, plane, static_cast<Real>(CUT_EPSILON));
        if (chopped == ChopResult::TOO_MANY_POINTS) {
            return std::unexpected(FacetPolygonError::TOO_MANY_POINTS);
        }
        if (chopped == ChopResult::GONE) {
            return std::unexpected(FacetPolygonError::GONE); // winding was completely chopped away
        }
    }
    return *w;
}

} // namespace patching

template <typename Real> std::expected<Winding<Real>, FacetPolygonError> FacetPolygon(const PatchCollide<Real>& pc, const Facet& facet) noexcept
{
    const std::span<const FacetPlane> borders = pc.Borders(facet);
    return patching::CutFacetPolygon<Real>(
        pc.planes, static_cast<int>(facet.surface.Plane()),
        borders | std::views::transform([](FacetPlane b) { return patching::BorderOf{.plane = static_cast<int>(b.Plane()), .inward = b.Inward()}; }));
}

// the patch's hierarchy over its facets' boxes (each facet's polygon's), split at the median of their centres along their
// widest axis, a facet's number breaking a tie so that the same tree is built by every compiler's standard library
template <typename Real> void BuildFacetHierarchy(PatchCollide<Real>& pc, std::span<const Bounds> facetBounds)
{
    pc.nodes.clear();
    pc.facetOrder.clear();
    if (facetBounds.size() <= patching::FACETS_ALONE) {
        return;
    }
    pc.facetOrder.resize(facetBounds.size());
    for (std::size_t k = 0; k < pc.facetOrder.size(); k++) {
        pc.facetOrder[k] = static_cast<std::uint32_t>(k);
    }
    pc.nodes.reserve((facetBounds.size() / 2) + 1);
    pc.nodes.push_back({});
    const auto centre = [&facetBounds](std::uint32_t facet, std::size_t axis) {
        const Bounds& b = facetBounds[facet];
        return b.mins[axis] + b.maxs[axis]; // twice the centre: the order is the same
    };
    struct Range {
        std::size_t node = 0;
        std::size_t first = 0;
        std::size_t count = 0;
    };
    std::vector<Range> work{{.node = 0, .first = 0, .count = facetBounds.size()}};
    while (!work.empty()) {
        const Range r = work.back();
        work.pop_back();
        Bounds box{.mins = {MAX_MAP_BOUNDS, MAX_MAP_BOUNDS, MAX_MAP_BOUNDS}, .maxs = {-MAX_MAP_BOUNDS, -MAX_MAP_BOUNDS, -MAX_MAP_BOUNDS}};
        Bounds centres = box;
        for (std::size_t k = r.first; k < r.first + r.count; k++) {
            const std::uint32_t f = pc.facetOrder[k];
            for (std::size_t i = 0; i < 3; i++) {
                box.mins[i] = std::min(box.mins[i], facetBounds[f].mins[i]);
                box.maxs[i] = std::max(box.maxs[i], facetBounds[f].maxs[i]);
                centres.mins[i] = std::min(centres.mins[i], centre(f, i));
                centres.maxs[i] = std::max(centres.maxs[i], centre(f, i));
            }
        }
        pc.nodes[r.node].bounds = box;
        if (r.count <= patching::FACET_LEAF_SIZE) {
            pc.nodes[r.node].first = static_cast<std::uint32_t>(r.first);
            pc.nodes[r.node].count = static_cast<std::uint32_t>(r.count);
            continue;
        }
        std::size_t axis = 0;
        for (std::size_t i = 1; i < 3; i++) {
            if (centres.maxs[i] - centres.mins[i] > centres.maxs[axis] - centres.mins[axis]) {
                axis = i;
            }
        }
        const std::size_t half = r.count / 2;
        const auto begin = std::next(pc.facetOrder.begin(), static_cast<std::ptrdiff_t>(r.first));
        std::nth_element(begin, std::next(begin, static_cast<std::ptrdiff_t>(half)), std::next(begin, static_cast<std::ptrdiff_t>(r.count)),
                         [&](std::uint32_t a, std::uint32_t b) {
                             const float ca = centre(a, axis);
                             const float cb = centre(b, axis);
                             return ca < cb || (ca == cb && a < b);
                         });
        const std::size_t child = pc.nodes.size();
        pc.nodes.push_back({});
        pc.nodes.push_back({});
        pc.nodes[r.node].first = static_cast<std::uint32_t>(child);
        pc.nodes[r.node].count = 0;
        work.push_back({.node = child + 1, .first = r.first + half, .count = r.count - half});
        work.push_back({.node = child, .first = r.first, .count = half});
    }
}

template <typename Real> struct PatchBuilder<Real>::Work {
    using Point = Vec3T<Real>;
    static constexpr int MAX_GRID_SIZE = MAX_DRAWN_GRID_SIZE;

    explicit Work(std::vector<Message>& messages_) : messages(messages_) {}
    Work(const Work&) = delete;
    Work(Work&&) = delete;
    Work& operator=(const Work&) = delete;
    Work& operator=(Work&&) = delete;
    ~Work() = default;

    // the grid's points, [column][row], a column every MAX_GRID_SIZE points
    struct Grid {
        int width = 0;
        int height = 0;
        bool wrapWidth = false;
        bool wrapHeight = false;
        std::vector<Point> points; // MAX_GRID_SIZE * MAX_GRID_SIZE once a patch is generated: a turned one needs none

        [[nodiscard]] Point& At(int i, int j) noexcept { return points[(static_cast<std::size_t>(i) * MAX_GRID_SIZE) + static_cast<std::size_t>(j)]; }
    };

    std::vector<Message>& messages;
    Grid grid;
    // the planes of the grid's two triangles of each quad, [column][row][triangle]: none for a degenerate triangle. In 16
    // bits, the triangles' planes being found first (two a quad at most), so that they take 4 bytes each: twice that,
    // 67.6 KB, made the load's heap give pages back to the system, the next load slower (1 to 2 %)
    std::vector<std::optional<std::uint16_t>> gridPlanes; // MAX_GRID_SIZE * MAX_GRID_SIZE * 2 once a patch is generated
    static_assert(2 * (MAX_GRID_SIZE - 1) * (MAX_GRID_SIZE - 1) <= std::numeric_limits<std::uint16_t>::max() + 1);
    std::vector<Plane4T<Real>> planes;
    std::vector<patching::KeptFacet> facets;
    std::vector<Bounds> facetBounds; // each facet's polygon's box, rounded outward to floats: its hierarchy's
    std::string error;               // set by the first failure; the generation then ends and the patch is refused

    void AddBounds(const Winding<Real>& w)
    {
        const BoundsT<Real> b = WindingBounds(w);
        Bounds out;
        for (std::size_t k = 0; k < 3; k++) {
            out.mins[k] = FloatDown(b.mins[k]);
            out.maxs[k] = FloatUp(b.maxs[k]);
        }
        facetBounds.push_back(out);
    }

    // the planes found so far by their exact values (a triangle's or an edge's plane computed again), and by their
    // values in cells of FindPlane2's tolerance: lookups in place of Quake 3's walk over every plane, which made a fine
    // patch's generation quadratic
    using PlaneKey = std::array<std::int64_t, 4>;
    struct PlaneKeyHash {
        [[nodiscard]] std::size_t operator()(const PlaneKey& k) const noexcept
        {
            std::uint64_t h = 0x9E3779B97F4A7C15ULL;
            for (const std::int64_t v : k) {
                h ^= static_cast<std::uint64_t>(v) + 0x9E3779B97F4A7C15ULL + (h << 6U) + (h >> 2U);
            }
            return static_cast<std::size_t>(h);
        }
    };
    std::unordered_map<PlaneKey, int, PlaneKeyHash> exactPlanes;
    std::unordered_map<PlaneKey, int, PlaneKeyHash> nearPlanes;

    [[nodiscard]] static PlaneKey ExactKey(const Plane4T<Real>& plane) noexcept
    {
        PlaneKey k{};
        for (std::size_t i = 0; i < 4; i++) {
            k[i] = std::bit_cast<std::int64_t>(static_cast<double>(plane[i]) + 0.0); // -0 and 0 one key
        }
        return k;
    }

    [[nodiscard]] static PlaneKey NearKey(const Plane4T<Real>& plane) noexcept
    {
        PlaneKey k{};
        for (std::size_t i = 0; i < 3; i++) {
            k[i] = Q_llround(static_cast<double>(plane[i]) / patching::NORMAL_EPSILON);
        }
        k[3] = Q_llround(static_cast<double>(plane[3]) / patching::DIST_EPSILON);
        return k;
    }

    void ClearPlanes()
    {
        planes.clear();
        exactPlanes.clear();
        nearPlanes.clear();
    }

    // the plane added, found again by both lookups; none when the patch has as many as it can hold
    [[nodiscard]] std::optional<int> AddPlane(const Plane4T<Real>& plane, const char* who)
    {
        if (planes.size() == patching::MAX_PATCH_PLANE_COUNT) {
            Fail(fmt::format("{}: more than {} planes", who, patching::MAX_PATCH_PLANE_COUNT));
            return std::nullopt;
        }
        const auto index = static_cast<int>(planes.size());
        planes.push_back(plane);
        exactPlanes.try_emplace(ExactKey(plane), index);
        nearPlanes.try_emplace(NearKey(plane), index);
        return index;
    }

    [[nodiscard]] static std::size_t GridPlaneIndex(int i, int j, int tri) noexcept
    {
        return (((static_cast<std::size_t>(i) * MAX_GRID_SIZE) + static_cast<std::size_t>(j)) * 2) + static_cast<std::size_t>(tri);
    }

    [[nodiscard]] std::optional<int> GridPlane(int i, int j, int tri) const noexcept { return gridPlanes[GridPlaneIndex(i, j, tri)]; }

    void SetGridPlane(int i, int j, int tri, std::optional<int> plane) noexcept
    {
        assert(!plane || (*plane >= 0 && *plane <= std::numeric_limits<std::uint16_t>::max()));
        gridPlanes[GridPlaneIndex(i, j, tri)] = plane ? std::optional(static_cast<std::uint16_t>(*plane)) : std::nullopt;
    }

    void Fail(std::string text)
    {
        if (error.empty()) {
            error = std::move(text);
        }
    }

    // the message goes into the load's list, which the work does not own
    void Say(MessageLevel level, std::string text) const { messages.push_back({.level = level, .text = std::move(text)}); }

    // wrapWidth set when the first and last columns are equal, wrapHeight when the first and last rows are
    void SetGridWraps() noexcept
    {
        const auto epsilon = static_cast<Real>(patching::WRAP_EPSILON);
        const auto equal = [epsilon](const Point& a, const Point& b) {
            for (std::size_t k = 0; k < 3; k++) {
                const Real d = a[k] - b[k];
                if (d < -epsilon || d > epsilon) {
                    return false;
                }
            }
            return true;
        };
        grid.wrapWidth = true;
        for (int j = 0; j < grid.height; j++) {
            grid.wrapWidth = grid.wrapWidth && equal(grid.At(0, j), grid.At(grid.width - 1, j));
        }
        grid.wrapHeight = true;
        for (int i = 0; i < grid.width; i++) {
            grid.wrapHeight = grid.wrapHeight && equal(grid.At(i, 0), grid.At(i, grid.height - 1));
        }
    }

    // none when the plane is new and the patch holds as many as it can
    [[nodiscard]] std::optional<patching::FoundPlane> FindPlane2(const Plane4T<Real>& plane)
    {
        // the same plane found before, or the same facing the other way: the one in the plane's cell of the tolerance (a
        // plane close to the cell's border may be found in the next cell and added again, which costs a copy, no result)
        if (const auto it = nearPlanes.find(NearKey(plane));
            it != nearPlanes.end() && patching::PlaneEqual(planes[static_cast<std::size_t>(it->second)], plane) == patching::PlaneMatch::SAME) {
            return patching::FoundPlane{.plane = it->second, .flipped = false};
        }
        const Plane4T<Real> inverse{-plane[0], -plane[1], -plane[2], -plane[3]};
        if (const auto it = nearPlanes.find(NearKey(inverse));
            it != nearPlanes.end() && patching::PlaneEqual(planes[static_cast<std::size_t>(it->second)], plane) == patching::PlaneMatch::FLIPPED) {
            return patching::FoundPlane{.plane = it->second, .flipped = true};
        }

        // add a new plane
        const std::optional<int> added = AddPlane(plane, "CM_FindPlane2");
        if (!added) {
            return std::nullopt;
        }
        return patching::FoundPlane{.plane = *added, .flipped = false};
    }

    // whether the point is within PLANE_EPSILON of the plane
    [[nodiscard]] static bool OnPlane(const Point& p, const Plane4T<Real>& plane) noexcept
    {
        const auto epsilon = static_cast<Real>(patching::PLANE_EPSILON);
        const Real d = Dot<Real>(p, plane) - plane[3];
        return !(d < -epsilon || d > epsilon);
    }

    // a triangle's plane, or an edge's: its own, found again only when computed to the same values (Quake 3 took the
    // first plane holding the three points within its epsilon, whatever the triangle it came from, which then met its
    // neighbours' planes away from their edges); none for a degenerate triangle
    [[nodiscard]] std::optional<int> FindPlane(const Point& p1, const Point& p2, const Point& p3)
    {
        const std::optional<Plane4T<Real>> found = patching::PlaneFromPoints(std::array{p1, p2, p3});
        if (!found) {
            return std::nullopt;
        }
        const Plane4T<Real>& plane = *found;

        if (const auto it = exactPlanes.find(ExactKey(plane)); it != exactPlanes.end()) {
            return it->second;
        }
        return AddPlane(plane, "CM_FindPlane");
    }

    [[nodiscard]] patching::PlaneSide PointOnPlaneSide(const Point& p, std::optional<int> planeNum) const noexcept
    {
        if (!planeNum) {
            return patching::PlaneSide::ON;
        }
        const Plane4T<Real>& plane = planes[static_cast<std::size_t>(*planeNum)];

        const Real d = Dot<Real>(p, plane) - plane[3];

        if (d > static_cast<Real>(patching::PLANE_EPSILON)) {
            return patching::PlaneSide::FRONT;
        }

        if (d < -static_cast<Real>(patching::PLANE_EPSILON)) {
            return patching::PlaneSide::BACK;
        }

        return patching::PlaneSide::ON;
    }

    // a triangle's plane, the other triangle's when it is degenerate: none when both are (should never happen)
    [[nodiscard]] std::optional<int> ResolvedGridPlane(int i, int j, int tri) const noexcept
    {
        const std::optional<int> p = GridPlane(i, j, tri);
        return p ? p : GridPlane(i, j, tri == 0 ? 1 : 0);
    }

    // the ends of an edge of a quad, the triangle beside it and the way its plane faces
    struct Edge {
        Point p1{};
        Point p2{};
        std::optional<int> plane; // the triangle's, the other's when it is degenerate
        bool forward = true;      // the plane through p1, p2, up; else p2, p1, up
    };

    [[nodiscard]] Edge EdgeOf(patching::Quad quad, patching::QuadEdge k) noexcept
    {
        using enum patching::QuadEdge;
        const auto [i, j] = quad;
        Point p1{};
        Point p2{};
        std::optional<int> p;
        bool forward = true;

        switch (k) {
        case TOP:
            p1 = grid.At(i, j);
            p2 = grid.At(i + 1, j);
            p = ResolvedGridPlane(i, j, 0);
            break;
        case BOTTOM:
            p1 = grid.At(i, j + 1);
            p2 = grid.At(i + 1, j + 1);
            p = ResolvedGridPlane(i, j, 1);
            forward = false;
            break;
        case LEFT:
            p1 = grid.At(i, j);
            p2 = grid.At(i, j + 1);
            p = ResolvedGridPlane(i, j, 1);
            forward = false;
            break;
        case RIGHT:
            p1 = grid.At(i + 1, j);
            p2 = grid.At(i + 1, j + 1);
            p = ResolvedGridPlane(i, j, 0);
            break;
        case DIAGONAL_0:
            p1 = grid.At(i + 1, j + 1);
            p2 = grid.At(i, j);
            p = ResolvedGridPlane(i, j, 0);
            break;
        default:
            assert(k == DIAGONAL_1);
            p1 = grid.At(i, j);
            p2 = grid.At(i + 1, j + 1);
            p = ResolvedGridPlane(i, j, 1);
            break;
        }
        return {.p1 = p1, .p2 = p2, .plane = p, .forward = forward};
    }

    // the plane through an edge of a quad, perpendicular to the triangle beside it
    [[nodiscard]] std::optional<int> EdgePlaneNum(patching::Quad quad, patching::QuadEdge k)
    {
        const Edge e = EdgeOf(quad, k);
        if (!e.plane) {
            return std::nullopt;
        }
        const Point up = MultiplyAdd(e.p1, static_cast<Real>(patching::EDGE_PLANE_RISE), Normal(planes[static_cast<std::size_t>(*e.plane)]));
        return e.forward ? FindPlane(e.p1, e.p2, up) : FindPlane(e.p2, e.p1, up);
    }

    // whether the plane holds the edge's two ends exactly (to the rounding of a plane computed from them): a triangle's own
    // plane, not one found for another triangle within PLANE_EPSILON, which meets the facet's plane away from the edge as
    // the two come close to parallel
    [[nodiscard]] bool HoldsEdge(int plane, patching::Quad quad, patching::QuadEdge k) noexcept
    {
        const Edge e = EdgeOf(quad, k);
        const Plane4T<Real>& p = planes[static_cast<std::size_t>(plane)];
        const auto epsilon = static_cast<Real>(patching::EDGE_EPSILON);
        const Real d1 = Dot<Real>(e.p1, p) - p[3];
        const Real d2 = Dot<Real>(e.p2, p) - p[3];
        return !(d1 < -epsilon || d1 > epsilon || d2 < -epsilon || d2 > epsilon);
    }

    // each border's side from the facet's corners in the quad: inward when they lie in front of it, removed (none) when they
    // all lie on it
    void SetBorderInward(patching::FacetDraft& facet, patching::Quad quad, patching::FacetShape shape)
    {
        const auto [i, j] = quad;
        std::array<Point, 4> points{};
        int numPoints = 0;

        switch (shape) {
        case patching::FacetShape::QUAD:
            points[0] = grid.At(i, j);
            points[1] = grid.At(i + 1, j);
            points[2] = grid.At(i + 1, j + 1);
            points[3] = grid.At(i, j + 1);
            numPoints = 4;
            break;
        case patching::FacetShape::FIRST_TRIANGLE:
            points[0] = grid.At(i, j);
            points[1] = grid.At(i + 1, j);
            points[2] = grid.At(i + 1, j + 1);
            numPoints = 3;
            break;
        default:
            assert(shape == patching::FacetShape::SECOND_TRIANGLE);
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
                facet.borderPlanes[static_cast<std::size_t>(k)] = std::nullopt;
            }
            else {
                // bisecting side border
                Say(MessageLevel::DEVELOPER, "WARNING: CM_SetBorderInward: mixed plane sides");
                facet.borderInward[static_cast<std::size_t>(k)] = false;
            }
        }
    }

    // a border the facet lies on (its points within PLANE_EPSILON of a neighbouring triangle's plane that is not its own,
    // as two triangles nearly in one plane give) replaced by the plane of its edge, as a neighbour of the same plane gives:
    // Quake 3 left such a border out (-1), which dropped the facet; edges, each border's edge for EdgePlaneNum
    void ReplaceFlatBorders(patching::FacetDraft& facet, patching::Quad quad, patching::FacetShape shape, std::span<const patching::QuadEdge> edges)
    {
        bool replaced = false;
        for (std::size_t k = 0; k < edges.size(); k++) {
            if (!facet.borderPlanes[k]) {
                facet.borderPlanes[k] = EdgePlaneNum(quad, edges[k]);
                replaced = true;
            }
        }
        if (replaced) {
            SetBorderInward(facet, quad, shape);
        }
    }

    // FacetPolygon of a facet being built or kept: open without its surface's plane
    template <typename PlaneNum>
    [[nodiscard]] std::expected<Winding<Real>, FacetPolygonError> DraftPolygon(const patching::FacetPlanes<PlaneNum>& facet) const noexcept
    {
        const std::optional<int> surface = facet.surfacePlane;
        if (!surface) {
            return std::unexpected(FacetPolygonError::OPEN);
        }
        const auto borders = std::views::iota(0, facet.numBorders) | std::views::transform([&facet](int j) {
                                 const auto k = static_cast<std::size_t>(j);
                                 return patching::BorderOf{.plane = facet.borderPlanes[k], .inward = facet.borderInward[k]};
                             });
        return patching::CutFacetPolygon<Real>(planes, *surface, borders);
    }

    // the patch's planes and facets packed (geometry.h's Facet and FacetPlane), each plane's sign bits with the facets
    // that read it, and the facets' hierarchy
    void Pack(PatchCollide<Real>& pc) const
    {
        static_assert(patching::MAX_PATCH_PLANE_COUNT <= FacetPlane::MAX_PLANES && MAX_FACET_BORDERS <= 255);
        const auto ref = [this](int plane, bool inward) {
            return FacetPlane(static_cast<std::uint32_t>(plane), inward, SignbitsForNormal(planes[static_cast<std::size_t>(plane)]));
        };
        std::size_t borders = 0;
        for (const patching::KeptFacet& d : facets) {
            borders += static_cast<std::size_t>(d.numBorders);
        }
        pc.planes = planes;
        pc.facets.clear();
        pc.facets.reserve(facets.size());
        pc.borders.clear();
        pc.borders.reserve(borders);
        for (const patching::KeptFacet& d : facets) {
            pc.facets.push_back({.surface = ref(d.surfacePlane, false),
                                 .firstBorder = static_cast<std::uint32_t>(pc.borders.size()),
                                 .numBorders = static_cast<std::uint8_t>(d.numBorders),
                                 .firstBevel = static_cast<std::uint8_t>(d.firstBevel)});
            for (int j = 0; j < d.numBorders; j++) {
                const auto k = static_cast<std::size_t>(j);
                pc.borders.push_back(ref(d.borderPlanes[k], d.borderInward[k]));
            }
        }
        BuildFacetHierarchy(pc, facetBounds);
    }

    // the facet's polygon (FacetPolygon); none when it was cut away, or a failure of the generation
    template <typename PlaneNum> [[nodiscard]] std::optional<Winding<Real>> FacetWinding(const patching::FacetPlanes<PlaneNum>& facet)
    {
        std::expected<Winding<Real>, FacetPolygonError> w = DraftPolygon(facet);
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
    [[nodiscard]] bool ValidateFacet(const patching::FacetDraft& facet)
    {
        if (!facet.surfacePlane) {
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

    // the facet's planes once ValidateFacet has cut its polygon by each: none missing then
    [[nodiscard]] static std::optional<patching::KeptFacet> Kept(const patching::FacetDraft& draft) noexcept
    {
        if (!draft.surfacePlane) {
            return std::nullopt;
        }
        patching::KeptFacet kept{
            .surfacePlane = *draft.surfacePlane, .numBorders = draft.numBorders, .firstBevel = draft.firstBevel, .borderInward = draft.borderInward};
        for (std::size_t k = 0; std::cmp_less(k, draft.numBorders); k++) {
            const std::optional<int> plane = draft.borderPlanes[k];
            if (!plane) {
                return std::nullopt;
            }
            kept.borderPlanes[k] = *plane;
        }
        return kept;
    }

    // a border plane added after the facet's, or a message when the facet has as many as it can hold (ioquake3 refuses
    // the plane there; the engine wrote past the facet's arrays)
    [[nodiscard]] bool RoomForBorder(const patching::KeptFacet& facet) const
    {
        if (facet.numBorders >= MAX_FACET_BORDERS) {
            Say(MessageLevel::SEVERE, "too many bevels");
            return false;
        }
        return true;
    }

    // whether the plane is the facet's surface or already one of its borders
    [[nodiscard]] bool HasPlane(const patching::KeptFacet& facet, const Plane4T<Real>& plane) const noexcept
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

    void AddFacetBevels(patching::KeptFacet& facet)
    {
        const std::optional<Winding<Real>> found = FacetWinding(facet);
        if (found) {
            AddFacetBevels(facet, *found);
        }
    }

    // whether the facet's polygon lies in the plane, within PLANE_EPSILON: a bevel that would be its surface or its back
    // (Quake 3 caught it by taking planes within 0.02 for one), which a cut would leave nothing in front of
    [[nodiscard]] static bool InPlane(const Winding<Real>& w, const Plane4T<Real>& plane) noexcept
    {
        const auto epsilon = static_cast<Real>(patching::PLANE_EPSILON);
        for (std::size_t k = 0; k < w.numPoints; k++) {
            const Real d = Dot<Real>(w.points[k], plane) - plane[3];
            if (d < -epsilon || d > epsilon) {
                return false;
            }
        }
        return true;
    }

    // the facet's bevels from its polygon w (FacetWinding)
    void AddFacetBevels(patching::KeptFacet& facet, const Winding<Real>& w)
    {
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
                if (InPlane(w, plane) || HasPlane(facet, plane)) {
                    continue;
                }
                if (!RoomForBorder(facet)) {
                    continue;
                }
                const auto n = static_cast<std::size_t>(facet.numBorders);
                const std::optional<patching::FoundPlane> bevel = FindPlane2(plane);
                if (!bevel) {
                    return; // the patch holds as many planes as it can: its generation fails
                }
                facet.borderPlanes[n] = bevel->plane;
                facet.borderInward[n] = bevel->flipped;
                facet.numBorders++;
            }
        }

        // add the edge bevels: test the non-axial plane edges
        for (std::size_t j = 0; j < w.numPoints; j++) {
            const std::size_t next = (j + 1) % w.numPoints;
            Point vec = Subtract(w.points[j], w.points[next]);
            // if it's a degenerate edge
            if (Normalize(vec) < static_cast<Real>(patching::BEVEL_MIN_LENGTH)) {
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
                    if (Normalize(normal) < static_cast<Real>(patching::BEVEL_MIN_LENGTH)) {
                        continue;
                    }
                    const Plane4T<Real> plane{normal[0], normal[1], normal[2], Dot<Real>(w.points[j], normal)};

                    // if all the points of the facet winding are behind this plane, it is a proper edge bevel
                    std::size_t l = 0;
                    for (; l < w.numPoints; l++) {
                        const Real d = Dot<Real>(w.points[l], normal) - plane[3];
                        if (d > static_cast<Real>(patching::BEVEL_EPSILON)) {
                            break; // point in front
                        }
                    }
                    if (l < w.numPoints) {
                        continue;
                    }

                    // if it's the surface plane, or the plane is already present
                    if (InPlane(w, plane) || HasPlane(facet, plane)) {
                        continue;
                    }
                    if (!RoomForBorder(facet)) {
                        continue;
                    }
                    const auto n = static_cast<std::size_t>(facet.numBorders);
                    const std::optional<patching::FoundPlane> bevel = FindPlane2(plane);
                    if (!bevel) {
                        return; // the patch holds as many planes as it can: its generation fails
                    }
                    facet.borderPlanes[n] = bevel->plane;

                    for (std::size_t m = 0; m < n; m++) {
                        if (facet.borderPlanes[n] == facet.borderPlanes[m]) {
                            Say(MessageLevel::WARNING, "bevel plane already used");
                        }
                    }

                    facet.borderInward[n] = bevel->flipped;

                    Winding<Real> w2 = w;
                    Plane4T<Real> newplane = planes[static_cast<std::size_t>(facet.borderPlanes[n])];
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
    [[nodiscard]] bool AddFacet(const patching::FacetDraft& draft)
    {
        if (ValidateFacet(draft)) {
            const std::optional<Winding<Real>> w = FacetWinding(draft);
            std::optional<patching::KeptFacet> facet = Kept(draft);
            if (w && facet) { // ValidateFacet made the polygon, cut by every plane
                facet->firstBevel = facet->numBorders;
                AddFacetBevels(*facet, *w);
                AddBounds(*w);
                facets.push_back(*facet);
            }
        }
        return error.empty();
    }

    // a border: the plane of the neighbouring triangle, when it and the facet's own plane both hold their edge exactly
    // (HoldsEdge), so that the two meet on the edge; else the edge's own plane: no neighbour, the same plane, or one of
    // the two found for another triangle within PLANE_EPSILON, which would meet the other away from the edge
    [[nodiscard]] std::optional<int> Border(std::optional<int> neighbour, std::optional<int> own, patching::Quad quad, patching::QuadEdge edge)
    {
        if (!neighbour || neighbour == own || !HoldsEdge(*neighbour, quad, edge) || !own || !HoldsEdge(*own, quad, edge)) {
            return EdgePlaneNum(quad, edge);
        }
        return neighbour;
    }

    // a border of a facet and the edge of the quad it lies on
    struct Side {
        std::optional<int> plane;
        patching::QuadEdge edge = patching::QuadEdge::TOP;
    };

    // a triangle of a quad: its plane and the other's, its two sides, its diagonal, and the side opposite the diagonal
    struct TriangleBorders {
        std::optional<int> own;
        std::optional<int> other;
        std::array<Side, 2> sides;
        patching::QuadEdge diagonal = patching::QuadEdge::DIAGONAL_0;
        Side opposite;
    };

    // a triangle's facet: its plane, its two sides, and the diagonal's border (the other triangle's plane, the opposite
    // side in place of a degenerate other triangle, or the diagonal's own plane); false when the patch holds as many
    // facets as it can
    [[nodiscard]] bool AddTriangleFacet(patching::Quad quad, patching::FacetShape shape, const TriangleBorders& t)
    {
        patching::FacetDraft facet;
        facet.surfacePlane = t.own;
        facet.numBorders = 3;
        facet.borderPlanes[0] = t.sides[0].plane;
        facet.borderPlanes[1] = t.sides[1].plane;
        facet.borderPlanes[2] = t.other ? Border(t.other, t.own, quad, t.diagonal) : std::nullopt;
        patching::QuadEdge third = t.diagonal;
        if (!facet.borderPlanes[2]) {
            facet.borderPlanes[2] = t.opposite.plane;
            third = t.opposite.edge;
            if (!facet.borderPlanes[2]) {
                facet.borderPlanes[2] = EdgePlaneNum(quad, t.diagonal);
                third = t.diagonal;
            }
        }
        SetBorderInward(facet, quad, shape);
        ReplaceFlatBorders(facet, quad, shape, std::array{t.sides[0].edge, t.sides[1].edge, third});
        return AddFacet(facet);
    }

    // whether the quad, its two triangles in one plane, is convex in it: a facet bounded by its four edges holds it whole
    // only then (a patch whose grid folds in its plane gives concave quads, which Quake 3 left empty)
    [[nodiscard]] bool QuadIsConvex(patching::Quad quad, int plane) noexcept
    {
        const auto [i, j] = quad;
        const Point normal = Normal(planes[static_cast<std::size_t>(plane)]);
        const std::array<Point, 4> p{grid.At(i, j), grid.At(i + 1, j), grid.At(i + 1, j + 1), grid.At(i, j + 1)};
        int positive = 0;
        int negative = 0;
        for (std::size_t k = 0; k < 4; k++) {
            const Real turn = Dot<Real>(Cross(Subtract(p[(k + 1) % 4], p[k]), Subtract(p[(k + 2) % 4], p[(k + 1) % 4])), normal);
            positive += turn > 0 ? 1 : 0;
            negative += turn < 0 ? 1 : 0;
        }
        return positive == 0 || negative == 0;
    }

    void PatchCollideFromGrid(PatchCollide<Real>& pf)
    {
        using enum patching::QuadEdge;
        using enum patching::FacetShape;
        ClearPlanes();
        facets.clear();
        facetBounds.clear();

        // find the planes for each triangle of the grid; the second triangle on the first's plane within PLANE_EPSILON, facing
        // the same way, taken on it: a quad in one plane, one facet when it is convex
        for (int i = 0; i < grid.width - 1; i++) {
            for (int j = 0; j < grid.height - 1; j++) {
                const std::optional<int> first = FindPlane(grid.At(i, j), grid.At(i + 1, j), grid.At(i + 1, j + 1));
                std::optional<int> second = FindPlane(grid.At(i + 1, j + 1), grid.At(i, j + 1), grid.At(i, j));
                if (first && second && first != second) {
                    const Plane4T<Real>& p0 = planes[static_cast<std::size_t>(*first)];
                    if (Dot<Real>(Normal(p0), Normal(planes[static_cast<std::size_t>(*second)])) > 0 && OnPlane(grid.At(i, j + 1), p0)) {
                        second = first;
                    }
                }
                SetGridPlane(i, j, 0, first);
                SetGridPlane(i, j, 1, second);
            }
        }
        if (!error.empty()) {
            return;
        }

        // create the borders for each facet
        for (int i = 0; i < grid.width - 1; i++) {
            for (int j = 0; j < grid.height - 1; j++) {
                const patching::Quad quad{.i = i, .j = j};
                const std::optional<int> plane0 = GridPlane(i, j, 0);
                const std::optional<int> plane1 = GridPlane(i, j, 1);

                std::optional<int> top;
                if (j > 0) {
                    top = GridPlane(i, j - 1, 1);
                }
                else if (grid.wrapHeight) {
                    top = GridPlane(i, grid.height - 2, 1);
                }
                top = Border(top, plane0, quad, TOP);

                std::optional<int> bottom;
                if (j < grid.height - 2) {
                    bottom = GridPlane(i, j + 1, 0);
                }
                else if (grid.wrapHeight) {
                    bottom = GridPlane(i, 0, 0);
                }
                bottom = Border(bottom, plane1, quad, BOTTOM);

                std::optional<int> left;
                if (i > 0) {
                    left = GridPlane(i - 1, j, 0);
                }
                else if (grid.wrapWidth) {
                    left = GridPlane(grid.width - 2, j, 0);
                }
                left = Border(left, plane1, quad, LEFT);

                std::optional<int> right;
                if (i < grid.width - 2) {
                    right = GridPlane(i + 1, j, 1);
                }
                else if (grid.wrapWidth) {
                    right = GridPlane(0, j, 1);
                }
                right = Border(right, plane0, quad, RIGHT);

                if (!error.empty()) {
                    return;
                }
                if (facets.size() == patching::MAX_PATCH_FACETS) {
                    Fail("more facets than a grid holds");
                    return;
                }

                patching::FacetDraft facet;
                if (!plane0 && !plane1) {
                    continue; // degenerate
                }
                if (plane0 && plane0 == plane1 && QuadIsConvex(quad, *plane0)) {
                    facet.surfacePlane = plane0;
                    facet.numBorders = 4;
                    facet.borderPlanes[0] = top;
                    facet.borderPlanes[1] = right;
                    facet.borderPlanes[2] = bottom;
                    facet.borderPlanes[3] = left;
                    SetBorderInward(facet, quad, QUAD);
                    ReplaceFlatBorders(facet, quad, QUAD, std::array{TOP, RIGHT, BOTTOM, LEFT});
                    if (!AddFacet(facet)) {
                        return;
                    }
                }
                else {
                    // two separate triangles
                    if (!AddTriangleFacet(quad, FIRST_TRIANGLE,
                                          {.own = plane0,
                                           .other = plane1,
                                           .sides = {{{.plane = top, .edge = TOP}, {.plane = right, .edge = RIGHT}}},
                                           .diagonal = DIAGONAL_0,
                                           .opposite = {.plane = bottom, .edge = BOTTOM}})) {
                        return;
                    }
                    if (facets.size() == patching::MAX_PATCH_FACETS) {
                        Fail("more facets than a grid holds");
                        return;
                    }
                    if (!AddTriangleFacet(quad, SECOND_TRIANGLE,
                                          {.own = plane1,
                                           .other = plane0,
                                           .sides = {{{.plane = bottom, .edge = BOTTOM}, {.plane = left, .edge = LEFT}}},
                                           .diagonal = DIAGONAL_1,
                                           .opposite = {.plane = top, .edge = TOP}})) {
                        return;
                    }
                }
            }
        }

        // copy the results out
        Pack(pf);
    }
};

template <typename Real> PatchBuilder<Real>::PatchBuilder(std::vector<Message>& messages) : work_(std::make_unique<Work>(messages)) {}

template <typename Real> PatchBuilder<Real>::~PatchBuilder() = default;

template <typename Real> std::expected<PatchCollide<Real>, std::string> PatchBuilder<Real>::Generate(const PatchGrid& drawn)
{
    constexpr int MAX_GRID_SIZE = MAX_DRAWN_GRID_SIZE;
    Work& work = *work_;
    work.error.clear();

    if (drawn.width < 2 || drawn.height < 2 || drawn.width > MAX_GRID_SIZE || drawn.height > MAX_GRID_SIZE) {
        return std::unexpected(fmt::format("a grid of {} by {} points", drawn.width, drawn.height));
    }

    // the collision's grid, its first index the renderer's column and its second the renderer's row taken from the last:
    // the two triangles of each quad, split by the diagonal from (i, j) to (i + 1, j + 1), are the renderer's (from its
    // row r, column c + 1 to its row r + 1, column c) and face the same way as the patch's facets always did
    typename Work::Grid& grid = work.grid;
    grid.points.resize(static_cast<std::size_t>(MAX_GRID_SIZE) * MAX_GRID_SIZE);
    work.gridPlanes.resize(static_cast<std::size_t>(MAX_GRID_SIZE) * MAX_GRID_SIZE * 2);
    grid.width = drawn.width;
    grid.height = drawn.height;
    for (int i = 0; i < grid.width; i++) {
        for (int j = 0; j < grid.height; j++) {
            grid.At(i, j) = ToReal<Real>(drawn.At(drawn.height - 1 - j, i));
        }
    }
    work.SetGridWraps();

    // the approximate surface defined by these points will be collided against
    const auto limit = static_cast<Real>(MAX_MAP_BOUNDS);
    BoundsT<Real> bounds{.mins = {limit, limit, limit}, .maxs = {-limit, -limit, -limit}};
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

template <typename Real>
std::expected<PatchCollide<Real>, std::string> PatchBuilder<Real>::Turn(const PatchCollide<Real>& pc, std::span<const Plane4T<Real>> turnedPlanes)
{
    Work& work = *work_;
    work.error.clear();
    work.ClearPlanes();
    work.facets.clear();
    work.facetBounds.clear();

    // the planes the facets keep, in the order they are first met: each surface and grid border, turned; the old bevels
    // are left out
    std::vector<std::optional<int>> kept(pc.planes.size());
    const auto keep = [&](int plane) {
        std::optional<int>& k = kept[static_cast<std::size_t>(plane)];
        if (!k) {
            k = work.AddPlane(turnedPlanes[static_cast<std::size_t>(plane)], "a turned patch");
        }
        return k;
    };

    // the facets' polygons hold the grid's points the patch's box was made of
    const auto limit = static_cast<Real>(MAX_MAP_BOUNDS);
    BoundsT<Real> bounds{.mins = {limit, limit, limit}, .maxs = {-limit, -limit, -limit}};
    for (const Facet& original : pc.facets) {
        patching::KeptFacet facet;
        const std::optional<int> surface = keep(static_cast<int>(original.surface.Plane()));
        if (!surface) {
            return std::unexpected(work.error);
        }
        facet.surfacePlane = *surface;
        facet.numBorders = original.firstBevel;
        facet.firstBevel = original.firstBevel;
        const std::span<const FacetPlane> borders = pc.Borders(original);
        for (std::size_t n = 0; n < original.firstBevel; n++) {
            const std::optional<int> border = keep(static_cast<int>(borders[n].Plane()));
            if (!border) {
                return std::unexpected(work.error);
            }
            facet.borderPlanes[n] = *border;
            facet.borderInward[n] = borders[n].Inward();
        }

        // every facet kept had its polygon when it was generated (ValidateFacet)
        const std::expected<Winding<Real>, FacetPolygonError> w = work.DraftPolygon(facet);
        if (!w) {
            return std::unexpected(std::string("a turned facet has no polygon"));
        }
        const BoundsT<Real> polygon = WindingBounds(*w);
        for (std::size_t k = 0; k < 3; k++) {
            bounds.mins[k] = std::min(bounds.mins[k], polygon.mins[k]);
            bounds.maxs[k] = std::max(bounds.maxs[k], polygon.maxs[k]);
        }

        work.AddFacetBevels(facet, *w);
        if (!work.error.empty()) {
            return std::unexpected(work.error);
        }
        work.AddBounds(*w);
        work.facets.push_back(facet);
    }

    PatchCollide<Real> pf;
    work.Pack(pf);
    // expand by one unit for epsilon purposes, rounded outward to floats
    for (std::size_t k = 0; k < 3; k++) {
        pf.bounds.mins[k] = FloatDown(bounds.mins[k] - 1);
        pf.bounds.maxs[k] = FloatUp(bounds.maxs[k] + 1);
    }
    return pf;
}

namespace patching {

// whether the segment from start to end meets the box widened by pad
template <typename Real> [[nodiscard]] bool SegmentMeetsBox(const Vec3T<Real>& start, const Vec3T<Real>& end, const Bounds& box, Real pad) noexcept
{
    Real t0 = 0;
    Real t1 = 1;
    for (std::size_t i = 0; i < 3; i++) {
        const Real lo = static_cast<Real>(box.mins[i]) - pad;
        const Real hi = static_cast<Real>(box.maxs[i]) + pad;
        const Real d = end[i] - start[i];
        if (d == 0) {
            if (start[i] < lo || start[i] > hi) {
                return false;
            }
            continue;
        }
        Real a = (lo - start[i]) / d;
        Real b = (hi - start[i]) / d;
        if (a > b) {
            std::swap(a, b);
        }
        t0 = std::max(t0, a);
        t1 = std::min(t1, b);
        if (t0 > t1) {
            return false;
        }
    }
    return true;
}

// each facet the trace may touch, by increasing number, given to body until it returns true: the leaves of the patch's
// hierarchy whose boxes, widened by pad, meet the swept box (and the segment, for a point); every facet for a patch
// without a hierarchy or when more facets meet it than the list holds. A facet left out cannot be touched, and the
// others come in the order of a test of them all, so that the result is that test's
template <typename Real, std::predicate<std::size_t> Body>
void ForFacetsMet(const TraceWork<Real>& tw, const PatchCollide<Real>& pc, Real pad, Body body) noexcept
{
    if (!pc.nodes.empty()) {
        // both written before they are read: left uninitialised, for speed
        std::array<std::uint32_t, CANDIDATES> list;   // NOLINT(cppcoreguidelines-pro-type-member-init)
        std::array<std::uint32_t, FACET_STACK> stack; // NOLINT(cppcoreguidelines-pro-type-member-init)
        std::size_t count = 0;
        std::size_t top = 0;
        stack[top++] = 0;
        bool complete = true;
        while (top > 0) {
            const FacetNode& node = pc.nodes[stack[--top]];
            bool meets = true;
            for (std::size_t i = 0; i < 3; i++) {
                meets = meets && !(tw.bounds.mins[i] > static_cast<Real>(node.bounds.maxs[i]) + pad) &&
                        !(tw.bounds.maxs[i] < static_cast<Real>(node.bounds.mins[i]) - pad);
            }
            if (!meets || (tw.isPoint && !SegmentMeetsBox(tw.start, tw.end, node.bounds, pad))) {
                continue;
            }
            if (node.count == 0) {
                if (top + 2 > stack.size()) {
                    complete = false;
                    break;
                }
                stack[top++] = node.first + 1;
                stack[top++] = node.first;
                continue;
            }
            if (count + node.count > list.size()) {
                complete = false;
                break;
            }
            for (std::uint32_t k = 0; k < node.count; k++) {
                list[count++] = pc.facetOrder[node.first + k];
            }
        }
        if (complete) {
            // an insertion sort for the few leaves a trace usually meets, cheaper than std::sort's dispatch
            constexpr std::size_t SHORT_LIST = 16;
            if (count > SHORT_LIST) {
                std::sort(list.begin(), std::next(list.begin(), static_cast<std::ptrdiff_t>(count)));
            }
            else {
                for (std::size_t k = 1; k < count; k++) {
                    const std::uint32_t facet = list[k];
                    std::size_t j = k;
                    for (; j > 0 && list[j - 1] > facet; j--) {
                        list[j] = list[j - 1];
                    }
                    list[j] = facet;
                }
            }
            for (std::size_t k = 0; k < count; k++) {
                if (body(static_cast<std::size_t>(list[k]))) {
                    return;
                }
            }
            return;
        }
    }
    for (std::size_t f = 0; f < pc.facets.size(); f++) {
        if (body(f)) {
            return;
        }
    }
}

// a point swept against the facets: their surfaces have no volume, so each plane is crossed once
template <typename Real>
[[nodiscard]] std::optional<PatchContact<Real>> TracePointThroughPatchCollide(const TraceWork<Real>& tw, const PatchCollide<Real>& pc) noexcept
{
    // the trace's relationship to a plane, computed for each facet that reads it (the same for every facet sharing it):
    // whether its start is in front, as the engine's test a NaN in front and a start on the plane on the side it moves
    // to, its crossing at 0 being no crossing ahead (the engine took it for behind, so that a point starting on a border
    // plane and moving into the facet passed by it, and one moving out of the facet hit it); and where it crosses the
    // plane ahead, none behind or along it
    struct Crossing {
        bool frontFacing = false;
        Real intersection{};
    };
    const auto cross = [&tw, &pc](FacetPlane ref) noexcept {
        const Plane4T<Real>& plane = pc.planes[ref.Plane()];
        const Real offset = Dot<Real>(tw.Corner(ref.Signbits()), plane);
        const Real d1 = Dot<Real>(tw.start, plane) - plane[3] + offset;
        const Real d2 = Dot<Real>(tw.end, plane) - plane[3] + offset;
        Crossing c{.frontFacing = !(d1 <= 0) || (d1 == 0 && d2 > 0), .intersection = static_cast<Real>(NO_INTERSECTION)};
        if (d1 != d2) {
            c.intersection = d1 / (d1 - d2);
            if (c.intersection <= 0) {
                c.intersection = static_cast<Real>(NO_INTERSECTION);
            }
        }
        return c;
    };

    // see if any of the surface planes are intersected; the nearest facet hit so far, from the whole move
    std::optional<PatchContact<Real>> contact;
    Real fraction = 1;
    ForFacetsMet(tw, pc, static_cast<Real>(FACET_PAD), [&](std::size_t f) {
        const Facet& facet = pc.facets[f];
        const Crossing surface = cross(facet.surface);
        if (!surface.frontFacing) {
            return false;
        }
        const Real intersect = surface.intersection;
        if (intersect < 0) {
            return false; // surface is behind the starting point
        }
        if (intersect > fraction) {
            return false; // already hit something closer
        }
        const std::span<const FacetPlane> borders = pc.Borders(facet);
        std::size_t j = 0;
        for (; j < borders.size(); j++) {
            const Crossing border = cross(borders[j]);
            // the surface crossed outside the border: after the border for a start in front of it, before it for one behind
            if (border.frontFacing != borders[j].Inward() ? border.intersection > intersect : border.intersection < intersect) {
                break;
            }
        }
        if (j == borders.size()) {
            // we hit this facet
            const Plane4T<Real>& plane = pc.planes[facet.surface.Plane()];

            // calculate intersection with a slight pushoff
            const Real offset = Dot<Real>(tw.Corner(facet.surface.Signbits()), plane);
            const Real d1 = Dot<Real>(tw.start, plane) - plane[3] + offset;
            const Real d2 = Dot<Real>(tw.end, plane) - plane[3] + offset;
            fraction = (d1 - static_cast<Real>(SURFACE_CLIP_EPSILON)) / (d1 - d2);

            fraction = std::max(fraction, static_cast<Real>(0)); // 0 when below

            contact = PatchContact<Real>{.fraction = fraction, .plane = plane, .facet = f};
        }
        return false;
    });
    return contact;
}

// a facet's planes the move was tested against: the fractions it is behind them all between, and whether the last one
// tested is entered later than every one before it
template <typename Real> struct FacetCrossing {
    Real enterFrac = -1;
    Real leaveFrac = 1;
    bool hit = false;
};

// false when the segment is in front of the plane: it misses the whole facet
template <typename Real>
[[nodiscard]] bool CheckFacetPlane(const Plane4T<Real>& plane, const Vec3T<Real>& start, const Vec3T<Real>& end, FacetCrossing<Real>& crossing) noexcept
{
    const auto epsilon = static_cast<Real>(SURFACE_CLIP_EPSILON);
    crossing.hit = false;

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
        if (f > crossing.enterFrac) {
            crossing.enterFrac = f;
            crossing.hit = true;
        }
    }
    else { // leave
        const Real f = std::min((d1 + epsilon) / (d1 - d2), static_cast<Real>(1));
        crossing.leaveFrac = std::min(crossing.leaveFrac, f);
    }
    return true;
}

// a border plane of the facet facing out of it, moved out by the box: this works even though the plane might be
// flipped because the box is centered
template <typename Real> [[nodiscard]] Plane4T<Real> BorderPlane(const TraceWork<Real>& tw, const PatchCollide<Real>& pc, FacetPlane border) noexcept
{
    const Plane4T<Real>& own = pc.planes[border.Plane()];
    Plane4T<Real> plane = own;
    if (border.Inward()) {
        plane = {-own[0], -own[1], -own[2], -own[3]};
    }
    const Real borderOffset = Dot<Real>(tw.Corner(border.Signbits()), plane);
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
    // a box meets a facet's planes from SURFACE_CLIP_EPSILON in front of them
    const auto pad = static_cast<Real>(SURFACE_CLIP_EPSILON + patching::FACET_PAD);
    patching::ForFacetsMet(tw, pc, pad, [&](std::size_t f) {
        const Facet& facet = pc.facets[f];
        patching::FacetCrossing<Real> crossing;
        int hitnum = -1;

        Plane4T<Real> plane = pc.planes[facet.surface.Plane()];
        const Real offset = Dot<Real>(tw.Corner(facet.surface.Signbits()), plane);
        plane[3] -= offset;

        if (!patching::CheckFacetPlane(plane, tw.start, tw.end, crossing)) {
            return false;
        }
        if (crossing.hit) {
            bestplane = plane;
        }

        const std::span<const FacetPlane> borders = pc.Borders(facet);
        int j = 0;
        for (; std::cmp_less(j, facet.numBorders); j++) {
            plane = patching::BorderPlane(tw, pc, borders[static_cast<std::size_t>(j)]);

            if (!patching::CheckFacetPlane(plane, tw.start, tw.end, crossing)) {
                break;
            }
            if (crossing.hit) {
                hitnum = j;
                bestplane = plane;
            }
        }
        if (std::cmp_less(j, facet.numBorders)) {
            return false;
        }
        // never clip against the back side
        if (hitnum == facet.numBorders - 1) {
            return false;
        }

        if (crossing.enterFrac < crossing.leaveFrac && crossing.enterFrac >= 0 && crossing.enterFrac < fraction) {
            fraction = crossing.enterFrac;
            contact = PatchContact<Real>{.fraction = crossing.enterFrac, .plane = bestplane, .facet = f};
        }
        return false;
    });
    return contact;
}

template <typename Real> bool PositionTestInPatchCollide(const TraceWork<Real>& tw, const PatchCollide<Real>& pc) noexcept
{
    if (tw.isPoint) {
        return false;
    }

    bool inside = false;
    patching::ForFacetsMet(tw, pc, static_cast<Real>(patching::FACET_PAD), [&](std::size_t f) {
        const Facet& facet = pc.facets[f];
        Plane4T<Real> plane = pc.planes[facet.surface.Plane()];
        const Real offset = Dot<Real>(tw.Corner(facet.surface.Signbits()), plane);
        plane[3] -= offset;

        if (Dot<Real>(plane, tw.start) - plane[3] > 0) {
            return false;
        }

        // inside this patch facet when the start is behind each of its borders too
        if (std::ranges::any_of(pc.Borders(facet), [&tw, &pc](FacetPlane border) {
                const Plane4T<Real> b = patching::BorderPlane(tw, pc, border);
                return Dot<Real>(b, tw.start) - b[3] > 0;
            })) {
            return false;
        }
        inside = true;
        return true;
    });
    return inside;
}

} // namespace collision::detail
