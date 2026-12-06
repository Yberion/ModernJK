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

#include "shots.h"

#include "reference/tr_patch.h"

#include <shared/collision/bsp_file.h>
#include <shared/collision/grid.h>
#include <shared/collision/oracle.h>
#include <shared/collision/patch.h>
#include <shared/collision/trace_work.h>
#include <shared/collision/winding.h>

#include <fmt/format.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <map>
#include <numbers>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace shots {

namespace {

using V = std::array<double, 3>;
using F3 = std::array<float, 3>;

[[nodiscard]] V Sub(const V& a, const V& b) noexcept
{
    return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
}

[[nodiscard]] V Add(const V& a, const V& b) noexcept
{
    return {a[0] + b[0], a[1] + b[1], a[2] + b[2]};
}

[[nodiscard]] V Scale(const V& a, double s) noexcept
{
    return {a[0] * s, a[1] * s, a[2] * s};
}

[[nodiscard]] double Dot(const V& a, const V& b) noexcept
{
    return (a[0] * b[0]) + (a[1] * b[1]) + (a[2] * b[2]);
}

[[nodiscard]] V Cross(const V& a, const V& b) noexcept
{
    return {(a[1] * b[2]) - (a[2] * b[1]), (a[2] * b[0]) - (a[0] * b[2]), (a[0] * b[1]) - (a[1] * b[0])};
}

[[nodiscard]] double Length(const V& a) noexcept
{
    return std::sqrt(Dot(a, a));
}

[[nodiscard]] V Unit(const V& a) noexcept
{
    const double l = Length(a);
    return l == 0 ? V{} : Scale(a, 1 / l);
}

[[nodiscard]] V At(const V& s, const V& e, double t) noexcept
{
    return Add(s, Scale(Sub(e, s), t));
}

[[nodiscard]] V ToV(const F3& p) noexcept
{
    return {static_cast<double>(p[0]), static_cast<double>(p[1]), static_cast<double>(p[2])};
}

struct Triangle {
    V a{};
    V b{};
    V c{};
    V normal{};    // a drawn triangle's own, from its points' order; a facet's, its surface plane's
    int patch = 0; // in the count's list of patches
    int facet = 0; // a facet's, in its patch's collide
};

// the point of the triangle nearest p (Ericson, Real-Time Collision Detection, section 5.1.5)
[[nodiscard]] V ClosestOnTriangle(const V& p, const Triangle& t) noexcept
{
    const V ab = Sub(t.b, t.a);
    const V ac = Sub(t.c, t.a);
    const V ap = Sub(p, t.a);
    const double d1 = Dot(ab, ap);
    const double d2 = Dot(ac, ap);
    if (d1 <= 0 && d2 <= 0) {
        return t.a;
    }
    const V bp = Sub(p, t.b);
    const double d3 = Dot(ab, bp);
    const double d4 = Dot(ac, bp);
    if (d3 >= 0 && d4 <= d3) {
        return t.b;
    }
    const double vc = (d1 * d4) - (d3 * d2);
    if (vc <= 0 && d1 >= 0 && d3 <= 0) {
        return Add(t.a, Scale(ab, d1 / (d1 - d3)));
    }
    const V cp = Sub(p, t.c);
    const double d5 = Dot(ab, cp);
    const double d6 = Dot(ac, cp);
    if (d6 >= 0 && d5 <= d6) {
        return t.c;
    }
    const double vb = (d5 * d2) - (d1 * d6);
    if (vb <= 0 && d2 >= 0 && d6 <= 0) {
        return Add(t.a, Scale(ac, d2 / (d2 - d6)));
    }
    const double va = (d3 * d6) - (d5 * d4);
    if (va <= 0 && (d4 - d3) >= 0 && (d5 - d6) >= 0) {
        return Add(t.b, Scale(Sub(t.c, t.b), (d4 - d3) / ((d4 - d3) + (d5 - d6))));
    }
    const double denom = 1 / (va + vb + vc);
    return Add(t.a, Add(Scale(ab, vb * denom), Scale(ac, vc * denom)));
}

// where the segment s + t d crosses the triangle, t in [0, 1], either face (Moller and Trumbore); none when it does not
[[nodiscard]] std::optional<double> Crossing(const V& s, const V& d, const Triangle& t) noexcept
{
    const V e1 = Sub(t.b, t.a);
    const V e2 = Sub(t.c, t.a);
    const V p = Cross(d, e2);
    const double det = Dot(e1, p);
    if (det == 0) {
        return std::nullopt; // parallel, or a degenerate triangle
    }
    const double inv = 1 / det;
    const V tv = Sub(s, t.a);
    const double u = Dot(tv, p) * inv;
    if (u < 0 || u > 1) {
        return std::nullopt;
    }
    const V q = Cross(tv, e1);
    const double v = Dot(d, q) * inv;
    if (v < 0 || u + v > 1) {
        return std::nullopt;
    }
    const double f = Dot(e2, q) * inv;
    if (f < 0 || f > 1) {
        return std::nullopt;
    }
    return f;
}

// a binary bounding volume hierarchy over triangles, split at the median of their centres along the widest axis
class Hierarchy {
public:
    explicit Hierarchy(std::vector<Triangle> triangles) : triangles_(std::move(triangles))
    {
        if (triangles_.empty()) {
            return;
        }
        nodes_.reserve(triangles_.size() * 2);
        nodes_.push_back({});
        Build(0, 0, static_cast<int>(triangles_.size()));
    }

    [[nodiscard]] const std::vector<Triangle>& Triangles() const noexcept { return triangles_; }

    // every triangle the segment from s to e crosses: its fraction along the segment and its index, nearest first
    void Crossings(const V& s, const V& e, std::vector<std::pair<double, int>>& out) const
    {
        out.clear();
        if (nodes_.empty()) {
            return;
        }
        const V d = Sub(e, s);
        std::vector<int> stack{0};
        while (!stack.empty()) {
            const Node& node = nodes_[static_cast<std::size_t>(stack.back())];
            stack.pop_back();
            if (!SegmentMeetsBox(s, d, node.lo, node.hi)) {
                continue;
            }
            if (node.count == 0) {
                stack.push_back(node.first);
                stack.push_back(node.first + 1);
                continue;
            }
            for (int k = node.first; k < node.first + node.count; k++) {
                if (const std::optional<double> f = Crossing(s, d, triangles_[static_cast<std::size_t>(k)])) {
                    out.emplace_back(*f, k);
                }
            }
        }
        std::ranges::sort(out);
    }

    // the distance from p to the nearest triangle, of the patch when one is given, and that triangle's index (-1 when
    // there is none)
    [[nodiscard]] std::pair<double, int> Nearest(const V& p, int patch = -1) const
    {
        double best = std::numeric_limits<double>::max(); // squared
        int found = -1;
        if (nodes_.empty()) {
            return {best, found};
        }
        std::vector<int> stack{0};
        while (!stack.empty()) {
            const Node& node = nodes_[static_cast<std::size_t>(stack.back())];
            stack.pop_back();
            if (BoxDistance2(p, node.lo, node.hi) >= best) {
                continue;
            }
            if (node.count == 0) {
                // the nearer child last, so that it is taken first
                const Node& a = nodes_[static_cast<std::size_t>(node.first)];
                const Node& b = nodes_[static_cast<std::size_t>(node.first) + 1];
                if (BoxDistance2(p, a.lo, a.hi) < BoxDistance2(p, b.lo, b.hi)) {
                    stack.push_back(node.first + 1);
                    stack.push_back(node.first);
                }
                else {
                    stack.push_back(node.first);
                    stack.push_back(node.first + 1);
                }
                continue;
            }
            for (int k = node.first; k < node.first + node.count; k++) {
                const Triangle& t = triangles_[static_cast<std::size_t>(k)];
                if (patch >= 0 && t.patch != patch) {
                    continue;
                }
                const V pq = Sub(ClosestOnTriangle(p, t), p);
                const double d2 = Dot(pq, pq);
                if (d2 < best) {
                    best = d2;
                    found = k;
                }
            }
        }
        return {std::sqrt(best), found};
    }

private:
    struct Node {
        V lo{};
        V hi{};
        int first = 0; // a leaf's first triangle; an inner node's first child, the second after it
        int count = 0; // 0 for an inner node
    };

    static constexpr int LEAF_SIZE = 4;
    static constexpr double PAD = 1e-6; // the boxes widened, so that a crossing on a box's face is not lost

    [[nodiscard]] static bool SegmentMeetsBox(const V& s, const V& d, const V& lo, const V& hi) noexcept
    {
        double t0 = 0;
        double t1 = 1;
        for (std::size_t i = 0; i < 3; i++) {
            if (d[i] == 0) {
                if (s[i] < lo[i] || s[i] > hi[i]) {
                    return false;
                }
                continue;
            }
            double a = (lo[i] - s[i]) / d[i];
            double b = (hi[i] - s[i]) / d[i];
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

    [[nodiscard]] static double BoxDistance2(const V& p, const V& lo, const V& hi) noexcept
    {
        double d2 = 0;
        for (std::size_t i = 0; i < 3; i++) {
            const double d = std::max({lo[i] - p[i], 0.0, p[i] - hi[i]});
            d2 += d * d;
        }
        return d2;
    }

    [[nodiscard]] static V Centre(const Triangle& t) noexcept { return Scale(Add(Add(t.a, t.b), t.c), 1.0 / 3.0); }

    void Build(int index, int first, int count)
    {
        V lo{std::numeric_limits<double>::max(), std::numeric_limits<double>::max(), std::numeric_limits<double>::max()};
        V hi{-lo[0], -lo[1], -lo[2]};
        V clo = lo;
        V chi = hi;
        for (int k = first; k < first + count; k++) {
            const Triangle& t = triangles_[static_cast<std::size_t>(k)];
            const V c = Centre(t);
            for (std::size_t i = 0; i < 3; i++) {
                lo[i] = std::min({lo[i], t.a[i], t.b[i], t.c[i]});
                hi[i] = std::max({hi[i], t.a[i], t.b[i], t.c[i]});
                clo[i] = std::min(clo[i], c[i]);
                chi[i] = std::max(chi[i], c[i]);
            }
        }
        for (std::size_t i = 0; i < 3; i++) {
            lo[i] -= PAD;
            hi[i] += PAD;
        }
        nodes_[static_cast<std::size_t>(index)].lo = lo;
        nodes_[static_cast<std::size_t>(index)].hi = hi;
        if (count <= LEAF_SIZE) {
            nodes_[static_cast<std::size_t>(index)].first = first;
            nodes_[static_cast<std::size_t>(index)].count = count;
            return;
        }
        std::size_t axis = 0;
        for (std::size_t i = 1; i < 3; i++) {
            if (chi[i] - clo[i] > chi[axis] - clo[axis]) {
                axis = i;
            }
        }
        const int half = count / 2;
        const auto begin = std::next(triangles_.begin(), first);
        std::nth_element(begin, std::next(begin, half), std::next(begin, count),
                         [axis](const Triangle& a, const Triangle& b) { return Centre(a)[axis] < Centre(b)[axis]; });
        const int child = static_cast<int>(nodes_.size());
        nodes_.push_back({});
        nodes_.push_back({});
        nodes_[static_cast<std::size_t>(index)].first = child;
        nodes_[static_cast<std::size_t>(index)].count = 0;
        Build(child, first, half);
        Build(child + 1, first + half, count - half);
    }

    std::vector<Triangle> triangles_;
    std::vector<Node> nodes_;
};

// a grid the renderer draws (reference/tr_patch.cpp, its own code), read by row and column
class DrawnGrid {
public:
    explicit DrawnGrid(const reference::RendererGrid& grid) noexcept : grid_(&grid) {}

    [[nodiscard]] int Width() const noexcept { return grid_->width; }
    [[nodiscard]] int Height() const noexcept { return grid_->height; }
    [[nodiscard]] V Point(int row, int column) const noexcept
    {
        return ToV(grid_->points[(static_cast<std::size_t>(row) * static_cast<std::size_t>(grid_->width)) + static_cast<std::size_t>(column)]);
    }

private:
    const reference::RendererGrid* grid_; // not null
};

// a patch the count shoots at
struct ShotPatch {
    int surface = 0; // in the map's file
    std::string shader;
    std::size_t firstDrawn = 0; // its drawn triangles, before the hierarchy reorders them
    std::size_t numDrawn = 0;
    std::vector<V> vertices;  // the drawn grid's points
    std::vector<F3> border;   // its border's control points, sorted: two patches sharing one are neighbours
    collision::Bounds bounds; // its collide's: the traces test no facet beyond it
    double area = 0;          // drawn
    double deviation = 0;     // the farthest drawn point from its own facets
    double front = 1;         // the drawn triangles' normals times this face the collision's front
    bool mixedFront = false;  // the drawn triangles' sides did not all agree with the facets'
};

// where the shots stopped against the drawn surface they were aimed at, for one collision code
struct Counts {
    std::size_t before = 0;                 // at or before the drawn surface
    std::array<std::size_t, 6> past{};      // beyond its crossing, along the shot: up to 1, 4, 16, 64 units, farther, never stopped
    std::size_t through = 0;                // out of the drawn solid again (its next crossing a way out) before the stop
    std::size_t open = 0;                   // past the next crossing, a way in: the first surface had nothing closed behind it
    std::array<std::size_t, 4> thickness{}; // of the drawn solid those crossed: up to 1, 4, 16 units, thicker
    double thickest = 0;
    std::size_t beyondDeviation = 0;    // through more of it than the patches' facets are from it: a hole
    std::array<std::size_t, 4> angle{}; // out of it again by the angle from its normal: up to 30, 60, 75, 90 degrees
    std::size_t missed = 0;             // across a facet's polygon from its front, inside its patch's box, before the stop
    std::size_t startSolid = 0;         // where the library's trace does not start in solid
};

struct Shot {
    std::size_t patch = 0;
    V start{};
    V end{};
    double entry = 0;      // fraction of the drawn surface's crossing
    double exit = 0;       // of the next crossing, 1 for none
    bool closed = false;   // the next crossing a way out of a drawn solid
    double stop = 0;       // the trace's fraction
    double facet = 0;      // a miss: the facet's crossing
    double thickness = 0;  // a shot through: the deepest point between the drawn crossings below the drawn surface
    double deviation = 0;  // the farthest the drawn surface is from the facets in the patches it entered and left
    std::size_t angle = 0; // from the drawn surface's normal: up to 30, 60, 75, 90 degrees
};

constexpr contentsFlags_t MASK_SHOT =
    contentsFlags_t::CONTENTS_SOLID | contentsFlags_t::CONTENTS_BODY | contentsFlags_t::CONTENTS_CORPSE | contentsFlags_t::CONTENTS_TERRAIN;
constexpr double BEFORE_LENGTH = 64;   // the segment's start in front of its point on the drawn surface
constexpr double AFTER_LENGTH = 256;   // its end behind it
constexpr double SAME_CROSSING = 1e-7; // two crossings this close along the segment are one (a shared edge)
constexpr int DEPTH_SAMPLES = 32;
constexpr std::size_t LEAST_SEGMENTS = 64; // per patch
// the farthest a drawn surface was from its facets with Quake 3's subdivision: a start behind a facet within it is in
// the collision's solid; a patch farther from its facets is told
constexpr double FAR_FROM_FACETS = 16;

void PrintCounts(const char* who, const Counts& c)
{
    fmt::println("  {}: stopped before the drawn surface {}, beyond it by up to 1 unit {}, 4 {}, 16 {}, 64 {}, farther {}, never {}; past an open surface {}; "
                 "out of the drawn solid again {} (its solid up to 1 unit thick {}, 4 {}, 16 {}, thicker {}; {:.2f} at most; thicker than the facets are from "
                 "it {}; by the angle from its normal up to 30 degrees {}, 60 {}, 75 {}, 90 {}); across a facet not stopped {}; starts in solid {}",
                 who, c.before, c.past[0], c.past[1], c.past[2], c.past[3], c.past[4], c.past[5], c.open, c.through, c.thickness[0], c.thickness[1],
                 c.thickness[2], c.thickness[3], c.thickest, c.beyondDeviation, c.angle[0], c.angle[1], c.angle[2], c.angle[3], c.missed, c.startSolid);
}

// the solid, drawn patches of the world: their drawn triangles and their facets' polygons, each in a hierarchy
struct Scene {
    std::vector<ShotPatch> patches;
    std::vector<Triangle> drawnByPatch; // before the hierarchy reorders them
    std::size_t unlinked = 0;           // solid patches in no leaf's list: neither drawn nor traced, left out
    std::size_t noFacet = 0;            // solid, drawn patches without a facet: drawn, never traced
    std::size_t facets = 0;             // of the solid, drawn patches
    std::size_t drawnQuads = 0;         // their drawn grids' quads
    std::size_t flatQuads = 0;          // of which flat: one facet would hold them
    Hierarchy drawnTree;
    Hierarchy facetTree;
    std::size_t worldPatches = 0;
    double deviation = 0;
    std::size_t deviationPatch = 0;
    std::size_t farFromFacets = 0;
    std::size_t mixed = 0;
    std::vector<std::size_t> patchNumbers; // the library's number of each patch
};

[[nodiscard]] std::optional<Scene> BuildScene(std::span<const std::byte> file, const collision::ClipMap& map)
{
    namespace bsp = collision::detail::bsp;
    bsp::Header header;
    if (file.size() < sizeof(header)) {
        return std::nullopt;
    }
    std::memcpy(&header, file.data(), sizeof(header));
    const auto lump = [&header](bspLump_t l) { return header.lumps[static_cast<std::size_t>(std::to_underlying(l))]; };
    const auto shaders = bsp::ReadRecords<bsp::Shader>(file, lump(bspLump_t::LUMP_SHADERS), "shaders");
    const auto models = bsp::ReadRecords<bsp::Model>(file, lump(bspLump_t::LUMP_MODELS), "models");
    const auto verts = bsp::ReadRecords<bsp::DrawVert>(file, lump(bspLump_t::LUMP_DRAWVERTS), "vertices");
    const auto surfaces = bsp::ReadRecords<bsp::Surface>(file, lump(bspLump_t::LUMP_SURFACES), "surfaces");
    if (!shaders || !models || !verts || !surfaces || models->empty()) {
        return std::nullopt;
    }
    const bsp::Model& world = models->front();
    const collision::detail::Geometry& g = collision::Oracle::GeometryOf(map);
    const std::vector<std::optional<reference::RendererGrid>> rendererGrids = reference::RendererGrids(file);
    std::vector<bool> linked(g.patches.size(), false);
    for (const int k : g.leafPatches) {
        linked[static_cast<std::size_t>(k)] = true;
    }

    std::vector<ShotPatch> patches;
    std::vector<Triangle> drawn;
    std::vector<Triangle> facets;
    std::vector<std::size_t> numbers;
    std::size_t worldPatches = 0;
    std::size_t unlinked = 0;
    std::size_t noFacet = 0;
    std::size_t facetCount = 0;
    std::size_t drawnQuads = 0;
    std::size_t flatQuads = 0;
    int number = 0; // the library's number of the patch, the patches being kept in the file's order
    for (std::size_t s = 0; s < surfaces->size(); s++) {
        const bsp::Surface& surface = (*surfaces)[s];
        if (surface.surfaceType != bsp::SurfaceType::PATCH) {
            continue;
        }
        const auto patchNumber = static_cast<std::size_t>(number++);
        if (std::cmp_less(s, world.firstSurface) || std::cmp_greater_equal(s, world.firstSurface + world.numSurfaces)) {
            continue;
        }
        worldPatches++;
        const bsp::Shader& shader = (*shaders)[static_cast<std::size_t>(surface.shaderNum)];
        const auto contents = static_cast<contentsFlags_t>(shader.contentFlags);
        const auto flags = static_cast<surfaceFlags_t>(shader.surfaceFlags);
        if (!Any(contents & MASK_SHOT) || Any(flags & surfaceFlags_t::SURF_NODRAW)) {
            continue;
        }
        if (!linked[patchNumber]) {
            unlinked++; // in no leaf: neither drawn (the renderer draws the leaves' surfaces) nor traced
            continue;
        }
        if (!rendererGrids[s]) {
            continue;
        }

        ShotPatch patch;
        patch.surface = static_cast<int>(s);
        patch.shader = std::string(shader.shader.begin(), std::ranges::find(shader.shader, '\0'));
        const auto index = static_cast<int>(patches.size());
        for (int j = 0; j < surface.patchHeight; j++) {
            for (int i = 0; i < surface.patchWidth; i++) {
                if (i == 0 || j == 0 || i == surface.patchWidth - 1 || j == surface.patchHeight - 1) {
                    patch.border.push_back((*verts)[static_cast<std::size_t>(surface.firstVert + (j * surface.patchWidth) + i)].xyz);
                }
            }
        }
        std::ranges::sort(patch.border);

        const DrawnGrid grid(*rendererGrids[s]);
        patch.firstDrawn = drawn.size();
        for (int i = 0; i < grid.Height(); i++) {
            for (int j = 0; j < grid.Width(); j++) {
                patch.vertices.push_back(grid.Point(i, j));
            }
        }
        // RB_SurfaceGrid's two triangles of each quad
        for (int i = 0; i + 1 < grid.Height(); i++) {
            for (int j = 0; j + 1 < grid.Width(); j++) {
                const V v2 = grid.Point(i, j);
                const V v1 = grid.Point(i, j + 1);
                const V v3 = grid.Point(i + 1, j);
                const V v4 = grid.Point(i + 1, j + 1);
                for (const auto& [a, b, c] : {std::array{v2, v3, v1}, std::array{v1, v3, v4}}) {
                    const V n = Cross(Sub(b, a), Sub(c, a));
                    patch.area += Length(n) / 2;
                    drawn.push_back({.a = a, .b = b, .c = c, .normal = Unit(n), .patch = index, .facet = 0});
                }
                const V n = Cross(Sub(v3, v2), Sub(v1, v2));
                const double length = Length(n);
                drawnQuads++;
                flatQuads += length > 0 && std::abs(Dot(Sub(v4, v2), n)) <= 0.1 * length ? 1U : 0U;
            }
        }
        patch.numDrawn = drawn.size() - patch.firstDrawn;

        const collision::detail::PatchCollide<double>& pc = g.patchCollides[patchNumber];
        patch.bounds = pc.bounds;
        noFacet += pc.facets.empty() ? 1U : 0U;
        facetCount += pc.facets.size();
        for (std::size_t f = 0; f < pc.facets.size(); f++) {
            const collision::detail::Facet& facet = pc.facets[f];
            const auto w = collision::detail::FacetPolygon<double>(pc, facet);
            if (!w) {
                continue;
            }
            const auto& plane = pc.planes[facet.surface.Plane()];
            const V normal{plane[0], plane[1], plane[2]};
            for (std::size_t k = 1; k + 1 < w->numPoints; k++) {
                facets.push_back({.a = w->points[0], .b = w->points[k], .c = w->points[k + 1], .normal = normal, .patch = index, .facet = static_cast<int>(f)});
            }
        }
        patches.push_back(std::move(patch));
        numbers.push_back(patchNumber);
    }

    Scene scene{.patches = std::move(patches),
                .drawnByPatch = drawn,
                .unlinked = unlinked,
                .noFacet = noFacet,
                .facets = facetCount,
                .drawnQuads = drawnQuads,
                .flatQuads = flatQuads,
                .drawnTree = Hierarchy(std::move(drawn)),
                .facetTree = Hierarchy(std::move(facets)),
                .worldPatches = worldPatches,
                .patchNumbers = std::move(numbers)};

    // each patch's drawn front, voted by its own facets nearest a few of its triangles, and its deviation
    for (std::size_t p = 0; p < scene.patches.size(); p++) {
        ShotPatch& patch = scene.patches[p];
        int agree = 0;
        int disagree = 0;
        const std::size_t step = std::max<std::size_t>(1, patch.numDrawn / 32);
        for (std::size_t k = 0; k < patch.numDrawn; k += step) {
            const Triangle& t = scene.drawnByPatch[patch.firstDrawn + k];
            if (Length(Cross(Sub(t.b, t.a), Sub(t.c, t.a))) < 1e-3) {
                continue;
            }
            const auto [distance, nearest] = scene.facetTree.Nearest(Scale(Add(Add(t.a, t.b), t.c), 1.0 / 3.0), static_cast<int>(p));
            if (nearest < 0) {
                continue;
            }
            (Dot(t.normal, scene.facetTree.Triangles()[static_cast<std::size_t>(nearest)].normal) > 0 ? agree : disagree)++;
        }
        patch.front = agree >= disagree ? 1 : -1;
        patch.mixedFront = agree != 0 && disagree != 0;
        scene.mixed += patch.mixedFront ? 1 : 0;
        for (const V& v : patch.vertices) {
            patch.deviation = std::max(patch.deviation, scene.facetTree.Nearest(v, static_cast<int>(p)).first);
        }
        if (patch.deviation > scene.deviation) {
            scene.deviation = patch.deviation;
            scene.deviationPatch = p;
        }
        scene.farFromFacets += patch.deviation > FAR_FROM_FACETS ? 1 : 0;
    }
    return scene;
}

} // namespace

int CountPatchShots(std::span<const std::byte> file, const collision::ClipMap& map, const WorldTrace& reference, std::size_t segments, std::uint64_t seed)
{
    std::optional<Scene> built = BuildScene(file, map);
    if (!built) {
        return 1;
    }
    const Scene& scene = *built;
    const std::vector<ShotPatch>& patches = scene.patches;
    const std::vector<Triangle>& drawnByPatch = scene.drawnByPatch;
    const Hierarchy& drawnTree = scene.drawnTree;
    const Hierarchy& facetTree = scene.facetTree;

    double totalArea = 0;
    for (const ShotPatch& patch : patches) {
        totalArea += patch.area;
    }
    fmt::println("{} patches in the world, {} solid and drawn: {} drawn triangles, {} facets' triangles, drawn area {:.0f}; {} solid in no leaf left out",
                 scene.worldPatches, patches.size(), drawnTree.Triangles().size(), facetTree.Triangles().size(), totalArea, scene.unlinked);
    fmt::println("PATCHES {} {} {} {} {}", patches.size(), scene.noFacet, scene.facets, scene.drawnQuads, scene.flatQuads);
    if (!patches.empty()) {
        const ShotPatch& worst = patches[scene.deviationPatch];
        fmt::println("the drawn surface from the facets: {:.2f} units at most (surface {}, {}), {} patches beyond {}, {} patches whose drawn sides do not all "
                     "agree with the facets'",
                     scene.deviation, worst.surface, worst.shader, scene.farFromFacets, FAR_FROM_FACETS, scene.mixed);
    }

    std::mt19937_64 random(seed);
    const auto uniform = [&random]() { return static_cast<double>(random() >> 11U) * 0x1.0p-53; };

    Counts library;
    Counts engine;
    std::size_t total = 0;
    std::size_t startSolid = 0;
    std::size_t behind = 0;
    std::size_t behindFacet = 0;
    std::size_t noCrossing = 0;
    std::vector<Shot> libraryThrough;
    std::array<std::size_t, 4> segmentsByAngle{};
    std::vector<Shot> libraryMisses;
    std::vector<Shot> engineMisses;                             // where the library's trace has none
    std::map<std::string, std::array<std::size_t, 2>> byShader; // the library's: out of the drawn surface again, 4 units thick or more
    std::vector<std::pair<double, int>> crossings;
    std::vector<std::pair<double, int>> facetCrossings;

    // whether the shot crossed a facet from its front before its stop, and how far it went past the drawn surface
    const auto classify = [&](const traceResult_t& t, const V& start, const V& end, Counts& counts, Shot& shot) {
        const auto fraction = static_cast<double>(t.fraction);
        shot.stop = fraction;
        bool missed = false;
        for (const auto& [f, k] : facetCrossings) {
            const Triangle& tri = facetTree.Triangles()[static_cast<std::size_t>(k)];
            // a facet's polygon, cut from its planes, may reach past its patch's box where the traces test none of it
            const V q = At(start, end, f);
            const collision::Bounds& box = patches[static_cast<std::size_t>(tri.patch)].bounds;
            bool inBox = true;
            for (std::size_t i = 0; i < 3; i++) {
                inBox = inBox && q[i] >= static_cast<double>(box.mins[i]) && q[i] <= static_cast<double>(box.maxs[i]);
            }
            if (inBox && f < fraction && Dot(Sub(end, start), tri.normal) < 0) {
                shot.facet = f;
                missed = true;
                break;
            }
        }
        counts.missed += missed ? 1 : 0;
        if (fraction < shot.entry) {
            counts.before++;
            return missed;
        }
        const double past = (fraction - shot.entry) * Length(Sub(end, start));
        counts.past[fraction >= 1 ? 5 : past <= 1 ? 0 : past <= 4 ? 1 : past <= 16 ? 2 : past <= 64 ? 3 : 4]++;
        if (fraction > shot.exit && !shot.closed) {
            counts.open++;
        }
        if (fraction > shot.exit && shot.closed) {
            counts.through++;
            shot.thickness = 0;
            for (int k = 0; k <= DEPTH_SAMPLES; k++) {
                const double f = shot.entry + ((shot.exit - shot.entry) * k / DEPTH_SAMPLES);
                shot.thickness = std::max(shot.thickness, drawnTree.Nearest(At(start, end, f)).first);
            }
            counts.thickness[shot.thickness <= 1 ? 0 : shot.thickness <= 4 ? 1 : shot.thickness <= 16 ? 2 : 3]++;
            counts.thickest = std::max(counts.thickest, shot.thickness);
            counts.beyondDeviation += shot.thickness > shot.deviation + 1e-3 ? 1 : 0;
            counts.angle[shot.angle]++;
        }
        return missed;
    };

    for (std::size_t p = 0; p < patches.size(); p++) {
        const ShotPatch& patch = patches[p];
        if (patch.area <= 0) {
            continue;
        }
        const auto n = std::max(LEAST_SEGMENTS, static_cast<std::size_t>(std::llround(static_cast<double>(segments) * patch.area / totalArea)));
        // the triangles by their area, to draw a point uniformly over the patch
        std::vector<double> cumulative;
        double sum = 0;
        for (std::size_t k = 0; k < patch.numDrawn; k++) {
            const Triangle& t = drawnByPatch[patch.firstDrawn + k];
            sum += Length(Cross(Sub(t.b, t.a), Sub(t.c, t.a))) / 2;
            cumulative.push_back(sum);
        }
        for (std::size_t i = 0; i < n; i++) {
            const auto k = static_cast<std::size_t>(std::distance(cumulative.begin(), std::ranges::lower_bound(cumulative, uniform() * sum)));
            const Triangle& t = drawnByPatch[patch.firstDrawn + std::min(k, patch.numDrawn - 1)];
            double u = uniform();
            double v = uniform();
            if (u + v > 1) {
                u = 1 - u;
                v = 1 - v;
            }
            const V point = Add(t.a, Add(Scale(Sub(t.b, t.a), u), Scale(Sub(t.c, t.a), v)));
            // a direction drawn uniformly over the sphere, turned toward the drawn front's back
            const double z = (2 * uniform()) - 1;
            const double a = 2 * std::numbers::pi * uniform();
            const double r = std::sqrt(1 - (z * z));
            V dir{r * std::cos(a), r * std::sin(a), z};
            const V front = Scale(t.normal, patch.front);
            if (Dot(dir, front) > 0) {
                dir = Scale(dir, -1);
            }
            // the segment in floats, as the game traces it
            const collision::Vec3 fs{static_cast<float>(point[0] - (dir[0] * BEFORE_LENGTH)), static_cast<float>(point[1] - (dir[1] * BEFORE_LENGTH)),
                                     static_cast<float>(point[2] - (dir[2] * BEFORE_LENGTH))};
            const collision::Vec3 fe{static_cast<float>(point[0] + (dir[0] * AFTER_LENGTH)), static_cast<float>(point[1] + (dir[1] * AFTER_LENGTH)),
                                     static_cast<float>(point[2] + (dir[2] * AFTER_LENGTH))};
            const V start = ToV(fs);
            const V end = ToV(fe);
            total++;

            const collision::Sweep sweep{.start = fs, .end = fe, .mins = {}, .maxs = {}, .mask = MASK_SHOT};
            traceResult_t lt{};
            map.Trace(lt, 0, sweep);
            if (lt.startsolid != 0) {
                startSolid++;
                continue;
            }
            // the start behind a facet, near it: in front of the drawn surface where it is concave, but in the
            // collision's solid, where a body cannot be (a point is not stopped by a facet it starts behind)
            {
                const auto [startDistance, startFacet] = facetTree.Nearest(start);
                if (startFacet >= 0 && startDistance < FAR_FROM_FACETS) {
                    const Triangle& tri = facetTree.Triangles()[static_cast<std::size_t>(startFacet)];
                    const V sc = Sub(start, ClosestOnTriangle(start, tri));
                    const double along = Dot(sc, tri.normal);
                    if (along < 0 && Length(Sub(sc, Scale(tri.normal, along))) <= 1e-6 * std::max(1.0, startDistance)) {
                        behindFacet++;
                        continue;
                    }
                }
            }
            drawnTree.Crossings(start, end, crossings);
            if (crossings.empty()) {
                noCrossing++;
                continue;
            }
            const Triangle& first = drawnTree.Triangles()[static_cast<std::size_t>(crossings.front().second)];
            if (Dot(Sub(end, start), Scale(first.normal, patches[static_cast<std::size_t>(first.patch)].front)) >= 0) {
                behind++; // the start behind a drawn surface, or inside a closed one
                continue;
            }
            const double entry = crossings.front().first;
            double exit = 1;
            bool closed = false;
            for (const auto& [f, tri] : crossings) {
                if (f > entry + SAME_CROSSING) {
                    exit = f;
                    const Triangle& next = drawnTree.Triangles()[static_cast<std::size_t>(tri)];
                    const ShotPatch& in = patches[static_cast<std::size_t>(first.patch)];
                    const ShotPatch& out = patches[static_cast<std::size_t>(next.patch)];
                    // out of the same drawn solid: by the same patch or a neighbour, through a face of it
                    const bool neighbours =
                        next.patch == first.patch || std::ranges::any_of(in.border, [&out](const F3& b) { return std::ranges::binary_search(out.border, b); });
                    closed = neighbours && Dot(Sub(end, start), Scale(next.normal, out.front)) > 0;
                    break;
                }
            }
            facetTree.Crossings(start, end, facetCrossings);

            Shot shot{.patch = static_cast<std::size_t>(first.patch), .start = start, .end = end, .entry = entry, .exit = exit, .closed = closed};
            shot.deviation = patches[shot.patch].deviation;
            for (const auto& [f, tri] : crossings) {
                if (f == exit) {
                    shot.deviation =
                        std::max(shot.deviation, patches[static_cast<std::size_t>(drawnTree.Triangles()[static_cast<std::size_t>(tri)].patch)].deviation);
                }
            }
            const double incidence = std::abs(Dot(Unit(Sub(end, start)), first.normal));
            shot.angle = incidence >= std::cos(std::numbers::pi / 6) ? 0 : incidence >= 0.5 ? 1 : incidence >= std::cos(std::numbers::pi * 75 / 180) ? 2 : 3;
            segmentsByAngle[shot.angle]++;
            const bool libraryMissed = classify(lt, start, end, library, shot);
            if (libraryMissed) {
                libraryMisses.push_back(shot);
            }
            if (static_cast<double>(lt.fraction) > exit && closed) {
                auto& [out, thick] = byShader[patches[shot.patch].shader];
                out++;
                thick += shot.thickness > 4 ? 1 : 0;
                libraryThrough.push_back(shot);
            }

            traceResult_t et{};
            reference(et, sweep);
            if (et.startsolid != 0) {
                engine.startSolid++;
                continue;
            }
            Shot engineShot = shot;
            if (classify(et, start, end, engine, engineShot) && !libraryMissed) {
                engineMisses.push_back(engineShot);
            }
        }
    }

    fmt::println("{} segments (seed {}): the start in solid {}, behind a facet near it {}, behind a drawn surface {}, no drawn crossing {}", total, seed,
                 startSolid, behindFacet, behind, noCrossing);
    fmt::println("  the segments by the angle from the drawn surface's normal: up to 30 degrees {}, 60 {}, 75 {}, 90 {}", segmentsByAngle[0],
                 segmentsByAngle[1], segmentsByAngle[2], segmentsByAngle[3]);
    PrintCounts("the library", library);
    PrintCounts("the engine before it", engine);

    std::vector<std::pair<std::string, std::array<std::size_t, 2>>> shaders(byShader.begin(), byShader.end());
    std::ranges::sort(shaders, [](const auto& x, const auto& y) { return x.second[0] > y.second[0]; });
    for (std::size_t k = 0; k < std::min<std::size_t>(shaders.size(), 8); k++) {
        fmt::println("  out of {} again: {}, through more than 4 units of it {}", shaders[k].first, shaders[k].second[0], shaders[k].second[1]);
    }
    const auto listShots = [&patches](const char* what, const std::vector<Shot>& shots) {
        for (std::size_t k = 0; k < std::min<std::size_t>(shots.size(), 10); k++) {
            const Shot& h = shots[k];
            const ShotPatch& patch = patches[h.patch];
            fmt::println("  {}: surface {} {} (deviation {:.2f}), from ({:.3f} {:.3f} {:.3f}) to ({:.3f} {:.3f} {:.3f}), drawn crossings at {:.5f} and {:.5f}, "
                         "{:.2f} thick, a facet at {:.5f}, the trace's stop {:.5f}",
                         what, patch.surface, patch.shader, patch.deviation, h.start[0], h.start[1], h.start[2], h.end[0], h.end[1], h.end[2], h.entry, h.exit,
                         h.thickness, h.facet, h.stop);
        }
    };
    std::ranges::sort(libraryThrough, [](const Shot& x, const Shot& y) { return x.thickness - x.deviation > y.thickness - y.deviation; });
    listShots("library through", libraryThrough);
    listShots("library miss", libraryMisses);
    listShots("engine miss", engineMisses);
    fmt::println("ANGLES {} {} {} {} | {} {} {} {} | {} {} {} {} | {} {} | {} {}", segmentsByAngle[0], segmentsByAngle[1], segmentsByAngle[2],
                 segmentsByAngle[3], library.angle[0], library.angle[1], library.angle[2], library.angle[3], engine.angle[0], engine.angle[1], engine.angle[2],
                 engine.angle[3], library.beyondDeviation, engine.beyondDeviation, library.open, engine.open);
    fmt::println("TOTAL {} {} {} {} | {} {} {} {} {} {} {} {} {} {} {} {} {:.3f} {} | {} {} {} {} {} {} {} {} {} {} {} {} {:.3f} {} {} | {:.3f}", total,
                 startSolid, behind + behindFacet, noCrossing, library.before, library.past[0], library.past[1], library.past[2], library.past[3],
                 library.past[4], library.past[5], library.through, library.thickness[0], library.thickness[1], library.thickness[2], library.thickness[3],
                 library.thickest, library.missed, engine.before, engine.past[0], engine.past[1], engine.past[2], engine.past[3], engine.past[4],
                 engine.past[5], engine.through, engine.thickness[0], engine.thickness[1], engine.thickness[2], engine.thickness[3], engine.thickest,
                 engine.missed, engine.startSolid, scene.deviation);
    return 0;
}

int ComparePatchGrids(std::span<const std::byte> file)
{
    namespace bsp = collision::detail::bsp;
    bsp::Header header;
    if (file.size() < sizeof(header)) {
        return 1;
    }
    std::memcpy(&header, file.data(), sizeof(header));
    const auto lump = [&header](bspLump_t l) { return header.lumps[static_cast<std::size_t>(std::to_underlying(l))]; };
    const auto shaders = bsp::ReadRecords<bsp::Shader>(file, lump(bspLump_t::LUMP_SHADERS), "shaders");
    const auto verts = bsp::ReadRecords<bsp::DrawVert>(file, lump(bspLump_t::LUMP_DRAWVERTS), "vertices");
    const auto surfaces = bsp::ReadRecords<bsp::Surface>(file, lump(bspLump_t::LUMP_SURFACES), "surfaces");
    if (!shaders || !verts || !surfaces) {
        return 1;
    }
    const std::vector<std::optional<reference::RendererGrid>> rendererGrids = reference::RendererGrids(file);
    const auto isDrawn = [&](const bsp::Surface& surface) {
        return !Any(static_cast<surfaceFlags_t>((*shaders)[static_cast<std::size_t>(surface.shaderNum)].surfaceFlags) & surfaceFlags_t::SURF_NODRAW);
    };

    // the library's grids as its loader makes them
    std::vector<std::optional<collision::detail::PatchGrid>> grids(surfaces->size());
    std::vector<collision::detail::PatchGrid*> drawn;
    for (std::size_t i = 0; i < surfaces->size(); i++) {
        const bsp::Surface& surface = (*surfaces)[i];
        if (surface.surfaceType != bsp::SurfaceType::PATCH) {
            continue;
        }
        std::vector<collision::Vec3> points;
        for (int k = 0; k < surface.patchWidth * surface.patchHeight; k++) {
            points.push_back((*verts)[static_cast<std::size_t>(surface.firstVert + k)].xyz);
        }
        grids[i] = collision::detail::SubdivideToGrid(surface.patchWidth, surface.patchHeight, points);
        if (isDrawn(surface)) {
            collision::detail::SetDetailGroup(*grids[i], surface.lightmapVecs[0], surface.lightmapVecs[1]);
            drawn.push_back(&*grids[i]);
        }
    }
    collision::detail::StitchGrids(drawn);

    std::size_t patches = 0;
    std::size_t same = 0;
    std::size_t points = 0;
    std::size_t largest = 0;
    for (std::size_t i = 0; i < surfaces->size(); i++) {
        if (!grids[i] && !rendererGrids[i]) {
            continue;
        }
        patches++;
        if (!grids[i] || !rendererGrids[i]) {
            fmt::println("  surface {}: a grid on one side only", i);
            continue;
        }
        const collision::detail::PatchGrid& mine = *grids[i];
        const reference::RendererGrid& theirs = *rendererGrids[i];
        points += mine.points.size();
        largest = std::max(largest, mine.points.size());
        if (mine.width != theirs.width || mine.height != theirs.height) {
            fmt::println("  surface {}: {} by {} against the renderer's {} by {}", i, mine.width, mine.height, theirs.width, theirs.height);
            continue;
        }
        bool equal = true;
        for (std::size_t k = 0; k < mine.points.size() && equal; k++) {
            if (std::memcmp(mine.points[k].data(), theirs.points[k].data(), sizeof(float) * 3) != 0) {
                fmt::println("  surface {} point {}: ({} {} {}) against the renderer's ({} {} {})", i, k, mine.points[k][0], mine.points[k][1],
                             mine.points[k][2], theirs.points[k][0], theirs.points[k][1], theirs.points[k][2]);
                equal = false;
            }
        }
        same += equal ? 1 : 0;
    }
    fmt::println("GRIDS {} patches, {} the renderer's to the bit, {} points, {} at most in a grid", patches, same, points, largest);

    // the facets the library makes of them: each triangle of a grid with an area should give one, or share one with the
    // other triangle of its quad
    std::vector<collision::Message> messages;
    collision::detail::PatchBuilder<double> builder(messages);
    std::size_t triangles = 0;
    std::size_t covered = 0;
    std::vector<std::pair<std::size_t, std::size_t>> worst; // triangles left without a facet, surface
    for (std::size_t i = 0; i < surfaces->size(); i++) {
        if (!grids[i]) {
            continue;
        }
        const collision::detail::PatchGrid& grid = *grids[i];
        const auto collide = builder.Generate(grid);
        if (!collide) {
            fmt::println("  surface {}: not generated: {}", i, collide.error());
            continue;
        }
        if (std::getenv("SHOTS_FACETS") != nullptr) {
            fmt::println("  surface {}: {} by {}, {} facets, {} planes", i, grid.width, grid.height, collide->facets.size(), collide->planes.size());
            for (const collision::Message& m : messages) {
                fmt::println("    {}", m.text);
            }
        }
        messages.clear();
        // a triangle is covered when its centre lies within 0.01 of a facet's polygon (its surface cut by all its borders,
        // the bevels included, as the traces test it)
        std::vector<Triangle> polygons;
        std::vector<std::string> failed;
        for (std::size_t fi = 0; fi < collide->facets.size(); fi++) {
            const collision::detail::Facet& facet = collide->facets[fi];
            const auto w = collision::detail::FacetPolygon<double>(*collide, facet);
            if (!w) {
                failed.push_back(fmt::format("facet {}: no polygon ({})", fi, std::to_underlying(w.error())));
                if (std::getenv("SHOTS_FACETS") != nullptr && failed.size() == 1) {
                    // the cuts one by one, as FacetPolygon makes them
                    const auto& sp = collide->planes[facet.surface.Plane()];
                    auto poly = collision::detail::BaseWindingForPlane<double>({sp[0], sp[1], sp[2]}, sp[3]);
                    for (int j = 0; j < facet.numBorders && poly; j++) {
                        const int bn = static_cast<int>((*collide).Borders(facet)[static_cast<std::size_t>(j)].Plane());
                        if (bn == static_cast<int>(facet.surface.Plane())) {
                            continue;
                        }
                        auto plane = collide->planes[static_cast<std::size_t>(bn)];
                        if (!(*collide).Borders(facet)[static_cast<std::size_t>(j)].Inward()) {
                            plane = {0 - plane[0], 0 - plane[1], 0 - plane[2], -plane[3]};
                        }
                        if (j == 7) {
                            fmt::println("    the surface plane ({:.17g} {:.17g} {:.17g} {:.17g}), the cut ({:.17g} {:.17g} {:.17g} {:.17g})", sp[0], sp[1],
                                         sp[2], sp[3], plane[0], plane[1], plane[2], plane[3]);
                            for (std::size_t q = 0; q < poly->numPoints; q++) {
                                fmt::println("      ({:.9f} {:.9f} {:.9f})", poly->points[q][0], poly->points[q][1], poly->points[q][2]);
                            }
                        }
                        const auto result = collision::detail::ChopWindingInPlace(*poly, plane, 0.01);
                        fmt::println("    facet {} border {} plane {}: {} points left ({})", fi, j, bn, poly->numPoints, std::to_underlying(result));
                        if (result == collision::detail::ChopResult::GONE) {
                            break;
                        }
                    }
                }
                continue;
            }
            for (std::size_t k = 1; k + 1 < w->numPoints; k++) {
                polygons.push_back({.a = w->points[0], .b = w->points[k], .c = w->points[k + 1], .normal = {}, .patch = 0, .facet = static_cast<int>(fi)});
            }
        }
        for (const std::string& f : failed) {
            fmt::println("  surface {} {}", i, f);
        }
        std::size_t left = 0;
        for (int r = 0; r + 1 < grid.height; r++) {
            for (int c = 0; c + 1 < grid.width; c++) {
                const V v2 = ToV(grid.At(r, c));
                const V v1 = ToV(grid.At(r, c + 1));
                const V v3 = ToV(grid.At(r + 1, c));
                const V v4 = ToV(grid.At(r + 1, c + 1));
                for (const auto& [a, b, cc] : {std::array{v2, v3, v1}, std::array{v1, v3, v4}}) {
                    if (Length(Cross(Sub(b, a), Sub(cc, a))) < 1e-6) {
                        continue;
                    }
                    triangles++;
                    const V centre = Scale(Add(Add(a, b), cc), 1.0 / 3.0);
                    double nearest = std::numeric_limits<double>::max();
                    for (const Triangle& t : polygons) {
                        const V d = Sub(ClosestOnTriangle(centre, t), centre);
                        nearest = std::min(nearest, Dot(d, d));
                    }
                    const bool found = std::sqrt(nearest) <= 0.01;
                    covered += found ? 1 : 0;
                    left += found ? 0 : 1;
                    if (!found && std::getenv("SHOTS_FACETS") != nullptr) {
                        const V tn = Unit(Cross(Sub(b, a), Sub(cc, a)));
                        fmt::println("  surface {} row {} column {}: the triangle ({:.3f} {:.3f} {:.3f}) ({:.3f} {:.3f} {:.3f}) ({:.3f} {:.3f} {:.3f}) {:.4f} "
                                     "from the facets, "
                                     "its normal ({:.5f} {:.5f} {:.5f})",
                                     i, r, c, a[0], a[1], a[2], b[0], b[1], b[2], cc[0], cc[1], cc[2], std::sqrt(nearest), tn[0], tn[1], tn[2]);
                        // the facets whose surface plane holds the triangle's three points within 0.01
                        for (std::size_t fi = 0; fi < collide->facets.size(); fi++) {
                            const collision::detail::Facet& facet = collide->facets[fi];
                            const auto& sp = collide->planes[facet.surface.Plane()];
                            const V n{sp[0], sp[1], sp[2]};
                            const double da = Dot(n, a) - sp[3];
                            const double db = Dot(n, b) - sp[3];
                            const double dc = Dot(n, cc) - sp[3];
                            if (std::abs(da) > 0.01 || std::abs(db) > 0.01 || std::abs(dc) > 0.01) {
                                continue;
                            }
                            fmt::println("    facet {} on plane {} ({:.5f} {:.5f} {:.5f} {:.3f}), {} borders, bevels from {}:", fi,
                                         static_cast<int>(facet.surface.Plane()), n[0], n[1], n[2], sp[3], facet.numBorders, facet.firstBevel);
                            for (int j = 0; j < facet.numBorders; j++) {
                                const int bn = static_cast<int>((*collide).Borders(facet)[static_cast<std::size_t>(j)].Plane());
                                const auto& bp = collide->planes[static_cast<std::size_t>(bn)];
                                const double sign = (*collide).Borders(facet)[static_cast<std::size_t>(j)].Inward() ? -1 : 1;
                                const V bnv{bp[0], bp[1], bp[2]};
                                fmt::println("      border {} plane {} ({:.5f} {:.5f} {:.5f} {:.3f}) inward {}: the points {:.4f} {:.4f} {:.4f} out of it", j,
                                             bn, bp[0], bp[1], bp[2], bp[3], (*collide).Borders(facet)[static_cast<std::size_t>(j)].Inward(),
                                             sign * (Dot(bnv, a) - bp[3]), sign * (Dot(bnv, b) - bp[3]), sign * (Dot(bnv, cc) - bp[3]));
                            }
                        }
                    }
                }
            }
        }
        if (left != 0) {
            worst.emplace_back(left, i);
        }
    }
    std::ranges::sort(worst, std::greater{});
    for (std::size_t k = 0; k < std::min<std::size_t>(worst.size(), 8); k++) {
        fmt::println("  surface {}: {} triangles without a facet", worst[k].second, worst[k].first);
    }
    fmt::println("FACETS {} triangles with an area, {} under a facet, {} patches with some left", triangles, covered, worst.size());
    return same == patches ? 0 : 3;
}

int DescribePatchShot(std::span<const std::byte> file, const collision::ClipMap& map, const WorldTrace& reference, const collision::Vec3& start,
                      const collision::Vec3& end)
{
    std::optional<Scene> built = BuildScene(file, map);
    if (!built) {
        return 1;
    }
    const Scene& scene = *built;
    const V s = ToV(start);
    const V e = ToV(end);
    const collision::Sweep sweep{.start = start, .end = end, .mins = {}, .maxs = {}, .mask = MASK_SHOT};
    traceResult_t lt{};
    map.Trace(lt, 0, sweep);
    traceResult_t et{};
    reference(et, sweep);
    fmt::println("the library: fraction {} solid {}{} plane ({} {} {}) {} contents {:#x}", lt.fraction, lt.startsolid, lt.allsolid, lt.plane.normal[0],
                 lt.plane.normal[1], lt.plane.normal[2], lt.plane.dist, std::to_underlying(lt.contents));
    fmt::println("the engine before it: fraction {} solid {}{}", et.fraction, et.startsolid, et.allsolid);
    collision::TurnedModels turned;
    for (const collision::PrimitiveTrace& one : collision::Oracle::EachPrimitive(map, 0, sweep, std::nullopt, turned)) {
        fmt::println("  {} {}: fraction {} solid {}{}", one.primitive.kind == collision::Primitive::Kind::BRUSH ? "brush" : "patch", one.primitive.index,
                     one.trace.fraction, one.trace.startsolid, one.trace.allsolid);
    }
    std::vector<std::pair<double, int>> crossings;
    scene.drawnTree.Crossings(s, e, crossings);
    std::vector<int> crossed;
    for (const auto& [f, k] : crossings) {
        const Triangle& t = scene.drawnTree.Triangles()[static_cast<std::size_t>(k)];
        const ShotPatch& patch = scene.patches[static_cast<std::size_t>(t.patch)];
        fmt::println("  drawn crossing at {:.6f}: surface {} {}, {} (deviation {:.2f}, front {}{})", f, patch.surface, patch.shader,
                     Dot(Sub(e, s), Scale(t.normal, patch.front)) < 0 ? "entering" : "leaving", patch.deviation, patch.front,
                     patch.mixedFront ? ", mixed" : "");
        if (std::ranges::find(crossed, t.patch) == crossed.end()) {
            crossed.push_back(t.patch);
        }
        // the patch's facets whose surface passes within half a unit of the crossing: how far it is out of each plane
        const V q = At(s, e, f);
        {
            const auto [d, nearest] = scene.facetTree.Nearest(q, t.patch);
            fmt::println(
                "    the crossing ({:.3f} {:.3f} {:.3f}): {:.4f} from the patch's facets' polygons (facet {}), the drawn triangle ({:.3f} {:.3f} {:.3f}) "
                "({:.3f} {:.3f} {:.3f}) ({:.3f} {:.3f} {:.3f}), library patch {}",
                q[0], q[1], q[2], d, nearest < 0 ? -1 : scene.facetTree.Triangles()[static_cast<std::size_t>(nearest)].facet, t.a[0], t.a[1], t.a[2], t.b[0],
                t.b[1], t.b[2], t.c[0], t.c[1], t.c[2], scene.patchNumbers[static_cast<std::size_t>(t.patch)]);
        }
        const auto& pc = collision::Oracle::GeometryOf(map).patchCollides[scene.patchNumbers[static_cast<std::size_t>(t.patch)]];
        for (std::size_t fi = 0; fi < pc.facets.size(); fi++) {
            const collision::detail::Facet& facet = pc.facets[fi];
            const auto& sp = pc.planes[facet.surface.Plane()];
            const double ds = (q[0] * sp[0]) + (q[1] * sp[1]) + (q[2] * sp[2]) - sp[3];
            if (std::abs(ds) > 0.5) {
                continue;
            }
            std::string outs;
            double worst = -1e9;
            int worstBorder = -1;
            for (int j = 0; j < facet.numBorders; j++) {
                const int bn = static_cast<int>((pc).Borders(facet)[static_cast<std::size_t>(j)].Plane());
                if (bn == static_cast<int>(facet.surface.Plane())) {
                    continue;
                }
                const auto& bp = pc.planes[static_cast<std::size_t>(bn)];
                const double out =
                    ((pc).Borders(facet)[static_cast<std::size_t>(j)].Inward() ? -1 : 1) * ((q[0] * bp[0]) + (q[1] * bp[1]) + (q[2] * bp[2]) - bp[3]);
                if (out > worst) {
                    worst = out;
                    worstBorder = j;
                }
            }
            const auto polygon = collision::detail::FacetPolygon<double>(pc, facet);
            fmt::println("    facet {}: the crossing {:.4f} off its surface, {:.4f} out of its border {}{} (of {}, bevels from {}), polygon {}", fi, ds, worst,
                         worstBorder, worstBorder >= facet.firstBevel ? " (a bevel)" : "", facet.numBorders, facet.firstBevel,
                         polygon ? fmt::format("of {} points", polygon->numPoints) : std::string("none"));
        }
    }
    std::vector<std::pair<double, int>> facetCrossings;
    scene.facetTree.Crossings(s, e, facetCrossings);
    for (const auto& [f, k] : facetCrossings) {
        const Triangle& t = scene.facetTree.Triangles()[static_cast<std::size_t>(k)];
        fmt::println("  facet crossing at {:.6f}: surface {}, normal ({:.4f} {:.4f} {:.4f}), {}", f, scene.patches[static_cast<std::size_t>(t.patch)].surface,
                     t.normal[0], t.normal[1], t.normal[2], Dot(Sub(e, s), t.normal) < 0 ? "from its front" : "from its back");
        const auto& pc = collision::Oracle::GeometryOf(map).patchCollides[scene.patchNumbers[static_cast<std::size_t>(t.patch)]];
        const auto tw = collision::detail::MakeTraceWork<double>(sweep);
        const auto contact = collision::detail::TraceThroughPatchCollide<double>(tw, pc);
        fmt::println("    the patch alone: {}; its box ({} {} {}) ({} {} {}), {} facets",
                     contact ? fmt::format("facet {} at {}", contact->facet, contact->fraction) : std::string("no contact"), pc.bounds.mins[0],
                     pc.bounds.mins[1], pc.bounds.mins[2], pc.bounds.maxs[0], pc.bounds.maxs[1], pc.bounds.maxs[2], pc.facets.size());
        // the facet's test as the point's test makes it, and how far the crossing is out of each of its borders
        const collision::detail::Facet& facet = pc.facets[static_cast<std::size_t>(t.facet)];
        const auto planeInfo = [&](int index) {
            const auto& plane = pc.planes[static_cast<std::size_t>(index)];
            const double d1 = (tw.start[0] * plane[0]) + (tw.start[1] * plane[1]) + (tw.start[2] * plane[2]) - plane[3];
            const double d2 = (tw.end[0] * plane[0]) + (tw.end[1] * plane[1]) + (tw.end[2] * plane[2]) - plane[3];
            double inter = d1 == d2 ? 99999 : d1 / (d1 - d2);
            if (inter <= 0) {
                inter = 99999;
            }
            return std::pair{!(d1 <= 0) || (d1 == 0 && d2 > 0), inter};
        };
        const auto [surfaceFront, surfaceInter] = planeInfo(static_cast<int>(facet.surface.Plane()));
        fmt::println("    facet {}: surface plane {} front {} intersection {:.9f}", t.facet, static_cast<int>(facet.surface.Plane()), surfaceFront,
                     surfaceInter);
        const V q = At(s, e, f);
        for (int j = 0; j < facet.numBorders; j++) {
            const int planeNumber = static_cast<int>((pc).Borders(facet)[static_cast<std::size_t>(j)].Plane());
            const auto [front, inter] = planeInfo(planeNumber);
            const bool inward = (pc).Borders(facet)[static_cast<std::size_t>(j)].Inward();
            const bool fails = front != inward ? inter > surfaceInter : inter < surfaceInter;
            const auto& plane = pc.planes[static_cast<std::size_t>(planeNumber)];
            const double out = (inward ? -1 : 1) * ((q[0] * plane[0]) + (q[1] * plane[1]) + (q[2] * plane[2]) - plane[3]);
            fmt::println("    border {}{} plane {} inward {}: front {} intersection {:.9f}{}, the crossing {:.6f} out of it", j,
                         j >= facet.firstBevel ? " (bevel)" : "", planeNumber, inward, front, inter, fails ? " FAILS" : "", out);
        }
    }
    for (const int p : crossed) {
        const ShotPatch& patch = scene.patches[static_cast<std::size_t>(p)];
        fmt::println("surface {}: {} drawn triangles, {} drawn points", patch.surface, patch.numDrawn, patch.vertices.size());
        for (const V& v : patch.vertices) {
            fmt::println("  drawn point ({:.3f} {:.3f} {:.3f}): {:.3f} from its facets", v[0], v[1], v[2], scene.facetTree.Nearest(v, p).first);
        }
    }
    return 0;
}

} // namespace shots
