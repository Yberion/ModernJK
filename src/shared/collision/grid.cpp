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

// grid.cpp -- the renderer's subdivision and stitching of the curved patches (grid.h), its operations in their order:
// R_SubdividePatchToGrid, PutPointsOnCurve and the rows and columns found on lines culled (rd-vanilla/tr_curve.cpp),
// R_StitchAllPatches, R_TryStitchingPatch, R_StitchPatches, R_GridInsertColumn and R_GridInsertRow (tr_bsp.cpp and
// tr_curve.cpp); the points alone, the normals, texture coordinates and levels of detail being the renderer's own. The
// arithmetic is the engine's: sums and products in float, VectorNormalize, VectorLength and VectorLengthSquared in
// double rounded to float once.

#include "grid.h"
#include "vector.h"

#include <shared/qcommon/q_libm.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <utility>
#include <span>
#include <vector>

namespace collision::detail {

namespace {

constexpr int N = MAX_DRAWN_GRID_SIZE;
// r_subdivisions' default: the curve within this distance of the lines between its points
constexpr float SUBDIVISIONS = 4.0f;
// a pair of columns whose middle points all lie this close to their lines is removed (the renderer's 0.1)
constexpr float ON_LINES = 0.1f;
// a stitch joins points this close on each axis, and never two points of an edge this close
constexpr double STITCH_NEAR = 0.1;
constexpr double STITCH_SAME = 0.01;

// the square of the vector's length in double, where the squares of floats are exact: VectorLengthSquared and the length
// VectorLength and VectorNormalize take the square root of
[[nodiscard]] double LengthSquared(const Vec3& v) noexcept
{
    const auto x = static_cast<double>(v[0]);
    const auto y = static_cast<double>(v[1]);
    const auto z = static_cast<double>(v[2]);
    return (x * x) + (y * y) + (z * z);
}

// LerpDrawVert's position: 0.5 * (a + b), the sum in float
[[nodiscard]] Vec3 Lerp(const Vec3& a, const Vec3& b) noexcept
{
    return {static_cast<float>(0.5 * static_cast<double>(a[0] + b[0])), static_cast<float>(0.5 * static_cast<double>(a[1] + b[1])),
            static_cast<float>(0.5 * static_cast<double>(a[2] + b[2]))};
}

// the renderer's work grid, [row][column], N columns a row
class Ctrl {
public:
    Ctrl() : points_(static_cast<std::size_t>(N) * N) {}

    [[nodiscard]] Vec3& At(int row, int column) noexcept { return points_[(static_cast<std::size_t>(row) * N) + static_cast<std::size_t>(column)]; }

    // swaps the rows and columns of a grid of width by height
    void Transpose(int width, int height) noexcept
    {
        if (width > height) {
            for (int i = 0; i < height; i++) {
                for (int j = i + 1; j < width; j++) {
                    if (j < height) {
                        std::swap(At(j, i), At(i, j)); // swap the value
                    }
                    else {
                        At(j, i) = At(i, j); // just copy
                    }
                }
            }
        }
        else {
            for (int i = 0; i < width; i++) {
                for (int j = i + 1; j < height; j++) {
                    if (j < width) {
                        std::swap(At(i, j), At(j, i)); // swap the value
                    }
                    else {
                        At(i, j) = At(j, i); // just copy
                    }
                }
            }
        }
    }

private:
    std::vector<Vec3> points_;
};

// a pair of columns, first and first + 2, over the grid's rows
struct ColumnPair {
    int first = 0;
    int rows = 0;
};

// how far the curve's middle point is from the line between the ends of the column pair at its farthest row, as the
// renderer measures it
[[nodiscard]] float ColumnError(Ctrl& ctrl, ColumnPair pair) noexcept
{
    const int j = pair.first;
    const int height = pair.rows;
    float maxLen = 0;
    for (int i = 0; i < height; i++) {
        const Vec3& a = ctrl.At(i, j);
        const Vec3& b = ctrl.At(i, j + 1);
        const Vec3& c = ctrl.At(i, j + 2);
        // calculate the point on the curve
        Vec3 mid{};
        for (std::size_t l = 0; l < 3; l++) {
            mid[l] = (a[l] + (b[l] * 2) + c[l]) * 0.25f;
        }
        // see how far off the line it is
        for (std::size_t l = 0; l < 3; l++) {
            mid[l] = mid[l] - a[l];
        }
        Vec3 dir{};
        for (std::size_t l = 0; l < 3; l++) {
            dir[l] = c[l] - a[l];
        }
        // VectorNormalize: the length in double, each component divided by it and rounded to float once
        const double length = Q_sqrt(LengthSquared(dir));
        if (length != 0) {
            for (std::size_t l = 0; l < 3; l++) {
                dir[l] = static_cast<float>(static_cast<double>(dir[l]) / length);
            }
        }
        const float d = (mid[0] * dir[0]) + (mid[1] * dir[1]) + (mid[2] * dir[2]);
        for (std::size_t l = 0; l < 3; l++) {
            mid[l] = mid[l] - (dir[l] * d);
        }
        // VectorLengthSquared, the square root taken later
        const auto len = static_cast<float>(LengthSquared(mid));
        maxLen = std::max(maxLen, len); // replaced when len > maxLen
    }
    return static_cast<float>(Q_sqrt(static_cast<double>(maxLen)));
}

[[nodiscard]] bool Near(const Vec3& a, const Vec3& b) noexcept
{
    // each difference in float, compared in double as the renderer's Q_fabs(v1[i] - v2[i]) > .1
    for (std::size_t i = 0; i < 3; i++) {
        if (static_cast<double>(Q_fabsf(a[i] - b[i])) > STITCH_NEAR) {
            return false;
        }
    }
    return true;
}

[[nodiscard]] bool Same(const Vec3& a, const Vec3& b) noexcept
{
    for (std::size_t i = 0; i < 3; i++) {
        if (!(static_cast<double>(Q_fabsf(a[i] - b[i])) < STITCH_SAME)) {
            return false;
        }
    }
    return true;
}

// whether two inner points of the edge row (or column) are merged
[[nodiscard]] bool MergedRowPoints(const PatchGrid& grid, int row) noexcept
{
    for (int i = 1; i < grid.width - 1; i++) {
        for (int j = i + 1; j < grid.width - 1; j++) {
            if (Near(grid.At(row, i), grid.At(row, j))) {
                return true;
            }
        }
    }
    return false;
}

[[nodiscard]] bool MergedColumnPoints(const PatchGrid& grid, int column) noexcept
{
    for (int i = 1; i < grid.height - 1; i++) {
        for (int j = i + 1; j < grid.height - 1; j++) {
            if (Near(grid.At(i, column), grid.At(j, column))) {
                return true;
            }
        }
    }
    return false;
}

// a point of a grid
struct GridCell {
    int row = 0;
    int column = 0;
};

// a column inserted before at.column, each point the middle of its neighbours but the point given at at.row
void InsertColumn(PatchGrid& grid, GridCell at, const Vec3& point)
{
    const int column = at.column;
    const int row = at.row;
    PatchGrid out = grid;
    out.width = grid.width + 1;
    out.points.assign(static_cast<std::size_t>(out.width) * static_cast<std::size_t>(out.height), Vec3{});
    for (int j = 0; j < grid.height; j++) {
        int old = 0;
        for (int i = 0; i < out.width; i++) {
            if (i == column) {
                out.At(j, i) = j == row ? point : Lerp(grid.At(j, i - 1), grid.At(j, i));
                continue;
            }
            out.At(j, i) = grid.At(j, old++);
        }
    }
    out.stitched = false;
    grid = std::move(out);
}

// a row inserted before at.row, each point the middle of its neighbours but the point given at at.column
void InsertRow(PatchGrid& grid, GridCell at, const Vec3& point)
{
    const int row = at.row;
    const int column = at.column;
    PatchGrid out = grid;
    out.height = grid.height + 1;
    out.points.assign(static_cast<std::size_t>(out.width) * static_cast<std::size_t>(out.height), Vec3{});
    int old = 0;
    for (int i = 0; i < out.height; i++) {
        if (i == row) {
            for (int j = 0; j < grid.width; j++) {
                out.At(i, j) = j == column ? point : Lerp(grid.At(i - 1, j), grid.At(i, j));
            }
            continue;
        }
        for (int j = 0; j < grid.width; j++) {
            out.At(i, j) = grid.At(old, j);
        }
        old++;
    }
    out.stitched = false;
    grid = std::move(out);
}

// an edge of the first grid: its row or column n (0 the first, 1 the last), walked forward or back
struct Edge {
    bool row = true;
    bool forward = true;
};

// the point k of the edge
[[nodiscard]] const Vec3& EdgePoint(const PatchGrid& grid, Edge edge, int n, int k) noexcept
{
    if (edge.row) {
        return grid.At(n == 0 ? 0 : grid.height - 1, k);
    }
    return grid.At(k, n == 0 ? 0 : grid.width - 1);
}

// the first grid's points a, b, two apart on its edge, and the point between them
struct StitchPoints {
    Vec3 a{};
    Vec3 b{};
    Vec3 mid{};
};

// one stitch of the second grid on the first grid's points: a column into a row edge of the second grid, or a row into
// a column edge, where its edge has a and b next to each other
[[nodiscard]] bool StitchSegment(PatchGrid& g2, const StitchPoints& points)
{
    const Vec3& a = points.a;
    const Vec3& b = points.b;
    const Vec3& mid = points.mid;
    for (int m = 0; m < 2; m++) {
        if (g2.width >= N) {
            break;
        }
        const int row = m != 0 ? g2.height - 1 : 0;
        for (int l = 0; l < g2.width - 1; l++) {
            if (!Near(a, g2.At(row, l)) || !Near(b, g2.At(row, l + 1)) || Same(g2.At(row, l), g2.At(row, l + 1))) {
                continue;
            }
            // found highest LoD crack between two patches: insert a column right after column l
            InsertColumn(g2, {.row = row, .column = l + 1}, mid);
            return true;
        }
    }
    for (int m = 0; m < 2; m++) {
        if (g2.height >= N) {
            break;
        }
        const int column = m != 0 ? g2.width - 1 : 0;
        for (int l = 0; l < g2.height - 1; l++) {
            if (!Near(a, g2.At(l, column)) || !Near(b, g2.At(l + 1, column)) || Same(g2.At(l, column), g2.At(l + 1, column))) {
                continue;
            }
            // insert a row right after row l
            InsertRow(g2, {.row = l + 1, .column = column}, mid);
            return true;
        }
    }
    return false;
}

// R_StitchPatches: the first stitch the second grid takes from the first's edges, their rows walked forward, their
// columns forward, their rows back, then their columns back; false when there is none. The first's points are copied
// before the second changes, as the two may be the same grid.
[[nodiscard]] bool StitchPair(const PatchGrid& g1, PatchGrid& g2)
{
    for (const Edge edge :
         {Edge{.row = true, .forward = true}, Edge{.row = false, .forward = true}, Edge{.row = true, .forward = false}, Edge{.row = false, .forward = false}}) {
        const int length = edge.row ? g1.width : g1.height;
        const int last = edge.row ? g1.height - 1 : g1.width - 1; // the last row or column
        for (int n = 0; n < 2; n++) {
            const int line = n == 0 ? 0 : last;
            if (edge.row ? MergedRowPoints(g1, line) : MergedColumnPoints(g1, line)) {
                continue;
            }
            for (int k = edge.forward ? 0 : length - 1; edge.forward ? k < length - 2 : k > 1; k += edge.forward ? 2 : -2) {
                const int step = edge.forward ? 1 : -1;
                const Vec3 a = EdgePoint(g1, edge, n, k);
                const Vec3 b = EdgePoint(g1, edge, n, k + (2 * step));
                const Vec3 mid = EdgePoint(g1, edge, n, k + step);
                if (StitchSegment(g2, {.a = a, .b = b, .mid = mid})) {
                    return true;
                }
            }
        }
    }
    return false;
}

} // namespace

PatchGrid SubdivideToGrid(int width, int height, std::span<const Vec3> points)
{
    Ctrl ctrl;
    for (int i = 0; i < width; i++) {
        for (int j = 0; j < height; j++) {
            ctrl.At(j, i) = points[(static_cast<std::size_t>(j) * static_cast<std::size_t>(width)) + static_cast<std::size_t>(i)];
        }
    }

    // each way, the renderer's error table, read only for its mark of a pair of columns on lines (999)
    std::array<std::array<bool, N>, 2> onLines{};
    for (std::size_t dir = 0; dir < 2; dir++) {
        // horizontal subdivisions; a pair given two columns is checked again, as it may need more
        int j = 0;
        while (j + 2 < width) {
            // check subdivided midpoints against control points
            const float maxLen = ColumnError(ctrl, {.first = j, .rows = height});
            const auto next = static_cast<std::size_t>(j) + 1;
            // if all the points are on the lines, remove the entire columns
            onLines[dir][next] = maxLen < ON_LINES;
            // see if we want to insert subdivided columns: not past the largest grid, not when the curve is close enough
            if (maxLen < ON_LINES || width + 2 > N || maxLen <= SUBDIVISIONS) {
                j += 2;
                continue;
            }
            onLines[dir][next + 1] = false;

            // insert two columns and replace the peak
            width += 2;
            for (int i = 0; i < height; i++) {
                const Vec3 prev = Lerp(ctrl.At(i, j), ctrl.At(i, j + 1));
                const Vec3 after = Lerp(ctrl.At(i, j + 1), ctrl.At(i, j + 2));
                const Vec3 mid = Lerp(prev, after);
                for (int k = width - 1; k > j + 3; k--) {
                    ctrl.At(i, k) = ctrl.At(i, k - 2);
                }
                ctrl.At(i, j + 1) = prev;
                ctrl.At(i, j + 2) = mid;
                ctrl.At(i, j + 3) = after;
            }
        }
        ctrl.Transpose(width, height);
        std::swap(width, height);
    }

    // put all the approximating points on the curve
    for (int i = 0; i < width; i++) {
        for (int j = 1; j < height; j += 2) {
            const Vec3 prev = Lerp(ctrl.At(j, i), ctrl.At(j + 1, i));
            const Vec3 next = Lerp(ctrl.At(j, i), ctrl.At(j - 1, i));
            ctrl.At(j, i) = Lerp(prev, next);
        }
    }
    for (int j = 0; j < height; j++) {
        for (int i = 1; i < width; i += 2) {
            const Vec3 prev = Lerp(ctrl.At(j, i), ctrl.At(j, i + 1));
            const Vec3 next = Lerp(ctrl.At(j, i), ctrl.At(j, i - 1));
            ctrl.At(j, i) = Lerp(prev, next);
        }
    }

    // cull out any rows or columns that are on lines, as the renderer does: the one after a culled one is not looked at
    for (int i = 1; i < width - 1; i++) {
        if (!onLines[0][static_cast<std::size_t>(i)]) {
            continue;
        }
        for (int j = i + 1; j < width; j++) {
            for (int k = 0; k < height; k++) {
                ctrl.At(k, j - 1) = ctrl.At(k, j);
            }
            onLines[0][static_cast<std::size_t>(j) - 1] = onLines[0][static_cast<std::size_t>(j)];
        }
        width--;
    }
    for (int i = 1; i < height - 1; i++) {
        if (!onLines[1][static_cast<std::size_t>(i)]) {
            continue;
        }
        for (int j = i + 1; j < height; j++) {
            for (int k = 0; k < width; k++) {
                ctrl.At(j - 1, k) = ctrl.At(j, k);
            }
            onLines[1][static_cast<std::size_t>(j) - 1] = onLines[1][static_cast<std::size_t>(j)];
        }
        height--;
    }

    // flip for longest tristrips, as the renderer does: the triangles' diagonals follow it
    if (height > width) {
        ctrl.Transpose(width, height);
        std::swap(width, height);
        for (int i = 0; i < height; i++) {
            for (int j = 0; j < width / 2; j++) {
                std::swap(ctrl.At(i, j), ctrl.At(i, width - 1 - j));
            }
        }
    }

    PatchGrid grid;
    grid.width = width;
    grid.height = height;
    grid.points.resize(static_cast<std::size_t>(width) * static_cast<std::size_t>(height));
    for (int j = 0; j < height; j++) {
        for (int i = 0; i < width; i++) {
            grid.At(j, i) = ctrl.At(j, i);
        }
    }
    return grid;
}

void SetDetailGroup(PatchGrid& grid, const Vec3& low, const Vec3& high) noexcept
{
    // the center of the group of all curves that must subdivide the same to avoid cracking, in floats; its radius,
    // VectorLength in double
    Vec3 tmp{};
    for (std::size_t i = 0; i < 3; i++) {
        grid.lodOrigin[i] = (low[i] + high[i]) * 0.5f;
        tmp[i] = low[i] - grid.lodOrigin[i];
    }
    grid.lodRadius = static_cast<float>(Q_sqrt(LengthSquared(tmp)));
}

void StitchGrids(std::span<PatchGrid* const> grids)
{
    bool stitched = true;
    while (stitched) {
        stitched = false;
        for (std::size_t i = 0; i < grids.size(); i++) {
            PatchGrid& g1 = *grids[i];
            if (g1.stitched) {
                continue;
            }
            g1.stitched = true;
            stitched = true;
            // R_TryStitchingPatch: every grid of the same group of detail, the first one included, stitched again and
            // again on it
            const Vec3 origin = g1.lodOrigin;
            const float radius = g1.lodRadius;
            for (PatchGrid* const g2 : grids) {
                if (g2->lodRadius != radius || g2->lodOrigin != origin) {
                    continue;
                }
                while (StitchPair(*grids[i], *g2)) {
                }
            }
        }
    }
}

} // namespace collision::detail
