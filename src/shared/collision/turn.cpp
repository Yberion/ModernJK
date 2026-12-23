/*
===========================================================================
Copyright (C) 1999 - 2005, Id Software, Inc.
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

// turn.cpp -- a model turned to the world's axes (collision.h, TurnedModel), and the copies a caller keeps of them
// (TurnedModels). Each brush is made again with every plane the separating axis theorem asks for a box aligned with
// the axes, so that the brush moved out by the box is exactly their Minkowski sum. Once per model, in its frame, its
// shape: its own sides (the compiler's bevels, made for the model's axes, left out), each side's polygon cut by the
// others (id's q3map, brush.c's CreateBrushWindings), their corners and edges each once, each edge with the two sides
// that meet at it. For new angles, the shape turned (its sides' planes and its corners), the brush's box from its
// corners, the six axial planes first (a side already along an axis, or a bevel on the box), then a bevel through each
// slanted edge and each axis that the brush lies behind, its normal between the normals of the edge's two sides (q3map's
// map.c, AddBrushBevels, without the compiler's shortcuts: it leaves out an edge or a cross product shorter than 0.5,
// which drops the bevels of every edge within 60 degrees of an axis, snaps an edge within 10^-5 of an axis to it, and
// keeps a plane with a corner up to 0.1 in front, which cuts the brush); computed in double from the map's floats and
// kept so. Each patch keeps its facets turned and has their bevels made again by the engine's rules (patch_impl.h).

#include "collision.h"
#include "exact.h"
#include "hierarchy.h"
#include "patch.h"
#include "winding.h"
#include "geometry.h"
#include "vector.h"

#include <shared/qcommon/q_collision.h>
#include <shared/qcommon/q_plane.h>
#include <shared/qcommon/q_surfaceflags.h>

#include <fmt/format.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <iterator>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>
#include <memory>

namespace collision {

namespace detail {

namespace {

// q3map's map.c: two planes this close are the same (PlaneEqual)
constexpr double NORMAL_EPSILON = 0.00001;
constexpr double DIST_EPSILON = 0.01;
// an edge, or the cross product of an edge and an axis, shorter than this has no direction
constexpr double DEGENERATE = 1e-6;
// a bevel is kept when no corner of the brush is farther than this in front of it: the corners, cut from the planes in
// double, lie up to 10^-5 off them on the games' maps, which refused proper bevels with a tolerance of 10^-6; a plane
// with a corner farther in front cuts the brush
constexpr double BEVEL_EPSILON = 0.001;
// the two sides at an edge make a cone of normals when the sine of their angle is above this; under it, about parallel,
// the corners decide
constexpr double CONE_EPSILON = 1e-6;

// the turn of a model placed with angles: the matrix into its frame, and its transpose back
struct Turn {
    std::array<Vec3D, 3> into{};
    std::array<Vec3D, 3> back{};
};

[[nodiscard]] Turn TurnOf(const Vec3& angles) noexcept
{
    const Axes axes = AngleVectors(angles);
    Turn turn;
    turn.into = {axes.forward, Negate(axes.right), axes.up};
    for (std::size_t i = 0; i < 3; i++) {
        for (std::size_t j = 0; j < 3; j++) {
            turn.back[i][j] = turn.into[j][i];
        }
    }
    return turn;
}

[[nodiscard]] Vec3D Rotated(const std::array<Vec3D, 3>& matrix, const Vec3D& v) noexcept
{
    return {Dot<double>(matrix[0], v), Dot<double>(matrix[1], v), Dot<double>(matrix[2], v)};
}

// a plane of the model's frame in the world's axes: the turn is about the model's origin, so its distance is kept
[[nodiscard]] Plane4D TurnedPlane(const Turn& turn, const Plane4D& plane) noexcept
{
    const Vec3D normal = Rotated(turn.back, Normal(plane));
    return {normal[0], normal[1], normal[2], plane[3]};
}

[[nodiscard]] Plane4D Flipped(const Plane4D& plane) noexcept
{
    return {-plane[0], -plane[1], -plane[2], -plane[3]};
}

// q3map's PlaneEqual
[[nodiscard]] bool PlaneEqual(const Plane4D& p, const Vec3D& normal, double dist) noexcept
{
    return RealMath<double>::Abs(p[0] - normal[0]) < NORMAL_EPSILON && RealMath<double>::Abs(p[1] - normal[1]) < NORMAL_EPSILON &&
           RealMath<double>::Abs(p[2] - normal[2]) < NORMAL_EPSILON && RealMath<double>::Abs(p[3] - dist) < DIST_EPSILON;
}

// a side of a turned brush: its plane, its surface flags, whether it is a bevel
struct ShapeSide {
    Plane4D plane{};
    surfaceFlags_t surfaceFlags = surfaceFlags_t::SURF_NONE;
    bool bevel = false;
};

// an edge of a brush: its two corners, and the sides whose polygons meet at it (one when the polygons do not close)
struct ShapeEdge {
    std::array<std::size_t, 2> corners{};
    std::array<std::size_t, 2> sides{};
    bool shared = false; // two sides meet at it
};

// a brush of a model in the model's frame, what its copies share whatever their angles: its own sides (the compiler's
// bevels left out), the corners of their polygons each once, and its edges each once
struct BrushShape {
    int number = 0; // in the map
    contentsFlags_t contents = contentsFlags_t::CONTENTS_NONE;
    std::vector<ShapeSide> sides;
    std::vector<Vec3D> corners;
    std::vector<ShapeEdge> edges;
};

} // namespace

// a model's shape: its brushes', and its patches by their numbers in the map
struct ModelShape {
    std::vector<BrushShape> brushes;
    std::vector<int> patches;
    double reach = 0;              // no corner of it is farther from its origin, about which it turns
    std::vector<Message> messages; // what its build said
};

namespace {

// two corners of a brush closer than this on every axis are one: the polygons cut from the planes in double place the
// corner they share up to 10^-5 apart on the games' maps
constexpr double SAME_CORNER = 0.001;

// a brush's shape: each side's polygon its plane cut by every other side but its own back, with no epsilon (q3map's
// CreateBrushWindings), their corners and edges kept once; none when its sides enclose no volume (the compiler keeps
// no such brush)
[[nodiscard]] std::optional<BrushShape> ShapeOf(const Geometry& g, const Brush& brush, int number)
{
    BrushShape shape;
    shape.number = number;
    shape.contents = brush.contents;
    for (int i = 0; i < brush.numSides; i++) {
        const BrushSide& side = g.sides[Index(brush.firstSide, i)];
        if (!side.bevel) {
            shape.sides.push_back({.plane = SidePlaneOf(g, brush, i).plane, .surfaceFlags = side.surfaceFlags, .bevel = false});
        }
    }

    const auto cornerOf = [&shape](const Vec3D& p) {
        for (std::size_t k = 0; k < shape.corners.size(); k++) {
            const Vec3D& c = shape.corners[k];
            if (RealMath<double>::Abs(c[0] - p[0]) < SAME_CORNER && RealMath<double>::Abs(c[1] - p[1]) < SAME_CORNER &&
                RealMath<double>::Abs(c[2] - p[2]) < SAME_CORNER) {
                return k;
            }
        }
        shape.corners.push_back(p);
        return shape.corners.size() - 1;
    };
    std::vector<std::size_t> polygon;
    for (std::size_t s = 0; s < shape.sides.size(); s++) {
        const ShapeSide& side = shape.sides[s];
        std::optional<Winding<double>> w = BaseWindingForPlane(Normal(side.plane), side.plane[3]);
        for (const ShapeSide& other : shape.sides) {
            if (!w) {
                break;
            }
            // the side itself, or its back side clipaway
            if (&other == &side || other.plane == Flipped(side.plane)) {
                continue;
            }
            if (ChopWindingInPlace(*w, Flipped(other.plane), 0.0) != ChopResult::KEPT) {
                w.reset();
            }
        }
        if (!w) {
            continue;
        }
        polygon.clear();
        for (std::size_t j = 0; j < w->numPoints; j++) {
            polygon.push_back(cornerOf(w->points[j]));
        }
        for (std::size_t j = 0; j < polygon.size(); j++) {
            const std::size_t a = polygon[j];
            const std::size_t b = polygon[(j + 1) % polygon.size()];
            if (a == b) {
                continue;
            }
            const auto found = std::ranges::find_if(
                shape.edges, [&](const ShapeEdge& e) { return (e.corners[0] == a && e.corners[1] == b) || (e.corners[0] == b && e.corners[1] == a); });
            if (found == shape.edges.end()) {
                shape.edges.push_back({.corners = {a, b}, .sides = {s, s}, .shared = false});
            }
            else if (!found->shared && found->sides[0] != s) {
                found->sides[1] = s;
                found->shared = true;
            }
        }
    }

    // BoundBrush: a volume on every axis
    if (shape.corners.empty()) {
        return std::nullopt;
    }
    for (std::size_t i = 0; i < 3; i++) {
        const auto [low, high] = std::ranges::minmax(shape.corners, {}, [i](const Vec3D& c) { return c[i]; });
        if (!(low[i] < high[i])) {
            return std::nullopt;
        }
    }
    return shape;
}

// a model's brushes made again turned, their arrays reused from one brush to the next
class BrushMaker {
public:
    // the brush's shape turned and made again with its bevels, appended to out
    void Make(const BrushShape& shape, const Turn& turn, surfaceFlags_t bevelFlags, Geometry& out)
    {
        sides_.clear();
        corners_.clear();
        normals_.clear();
        for (const ShapeSide& side : shape.sides) {
            sides_.push_back({.plane = TurnedPlane(turn, side.plane), .surfaceFlags = side.surfaceFlags, .bevel = false});
            normals_.push_back(Normal(sides_.back().plane));
        }
        for (const Vec3D& corner : shape.corners) {
            corners_.push_back(Rotated(turn.back, corner));
        }
        AddAxialSides(bevelFlags);
        AddEdgeBevels(shape.edges, bevelFlags);
        Append(shape.contents, out);
    }

private:
    // AddBrushBevels' axial planes, in the order -x, +x, -y, +y, -z, +z: a side along the axis moved there, or a bevel on
    // the box of the corners (BoundBrush) rounded outward to a float, so that the brush's box (Brush::bounds, floats) is
    // these planes to the bit
    void AddAxialSides(surfaceFlags_t bevelFlags)
    {
        std::size_t order = 0;
        for (std::size_t axis = 0; axis < 3; axis++) {
            const auto [low, high] = std::ranges::minmax(corners_, {}, [axis](const Vec3D& c) { return c[axis]; });
            for (int dir = -1; dir <= 1; dir += 2, order++) {
                const auto direction = static_cast<double>(dir);
                std::size_t i = 0;
                while (i < sides_.size() && sides_[i].plane[axis] != direction) {
                    i++;
                }
                if (i == sides_.size()) {
                    Plane4D plane{};
                    plane[axis] = direction;
                    plane[3] = dir == 1 ? static_cast<double>(FloatUp(high[axis])) : -static_cast<double>(FloatDown(low[axis]));
                    sides_.push_back({.plane = plane, .surfaceFlags = bevelFlags, .bevel = true});
                }
                // if the plane is not in its canonical order, swap it
                if (i != order) {
                    std::swap(sides_[order], sides_[i]);
                }
            }
        }
    }

    // whether no side is already on the plane
    [[nodiscard]] bool IsNewPlane(const Vec3D& normal, double dist) const noexcept
    {
        return std::ranges::none_of(sides_, [&](const ShapeSide& side) { return PlaneEqual(side.plane, normal, dist); });
    }

    // the highest and lowest over the corners of (c - p) x edge, whose component along an axis is (edge x axis) . (c - p):
    // each corner's distance in front of the plane of normal edge x axis through p, before its normalization
    [[nodiscard]] std::array<Vec3D, 2> CornersAlong(const Vec3D& p, const Vec3D& edge) const noexcept
    {
        Vec3D highest{};
        Vec3D lowest{};
        for (std::size_t k = 0; k < 3; k++) {
            highest[k] = -std::numeric_limits<double>::infinity();
            lowest[k] = std::numeric_limits<double>::infinity();
        }
        for (const Vec3D& corner : corners_) {
            const Vec3D q = Cross(Subtract(corner, p), edge);
            for (std::size_t k = 0; k < 3; k++) {
                highest[k] = std::max(highest[k], q[k]);
                lowest[k] = std::min(lowest[k], q[k]);
            }
        }
        return {highest, lowest};
    }

    // AddBrushBevels' edge bevels: for each edge that is not along an axis, the six planes through it and an axis, each a
    // bevel when the brush lies behind it: its normal between the normals of the two sides that meet at the edge (on a
    // convex volume the plane touches it there then, with every corner behind it), or, at an edge two polygons do not
    // share, when no corner is farther than BEVEL_EPSILON in front of it
    void AddEdgeBevels(std::span<const ShapeEdge> edges, surfaceFlags_t bevelFlags)
    {
        if (sides_.size() == 6) {
            return; // pure axial
        }
        for (const ShapeEdge& edge : edges) {
            const Vec3D& p = corners_[edge.corners[0]];
            Vec3D vec = Subtract(p, corners_[edge.corners[1]]);
            if (Normalize(vec) < DEGENERATE) {
                continue;
            }
            if (std::ranges::any_of(vec, [](double v) { return v == -1 || v == 1; })) {
                continue; // only test non-axial edges
            }

            // the cone between the two sides' normals, turned about the edge from the first to the second: its sense, none
            // when they are about parallel; a normal n is in it when (first x n) . edge = n . (edge x first) and
            // (n x second) . edge = n . (second x edge) both have that sense
            const Vec3D& first = normals_[edge.sides[0]];
            const Vec3D& second = normals_[edge.sides[1]];
            const double sense = edge.shared ? Dot<double>(Cross(first, second), vec) : 0.0;
            const bool cone = RealMath<double>::Abs(sense) > CONE_EPSILON;
            const Vec3D towardFirst = Cross(vec, first);
            const Vec3D towardSecond = Cross(second, vec);
            std::optional<std::array<Vec3D, 2>> along;

            // try the six possible slanted axials from this edge: edge x axis, the edge's components moved, is the normal
            // for +axis, and its opposite for -axis, unnormalized until the plane is kept
            for (std::size_t axis = 0; axis < 3; axis++) {
                Vec3D vec2{};
                vec2[axis] = 1;
                const Vec3D crossed = Cross(vec, vec2);
                const double length = RealMath<double>::Sqrt(LengthSquared(crossed));
                if (length < DEGENERATE) {
                    continue;
                }
                for (int dir = -1; dir <= 1; dir += 2) {
                    const auto d = static_cast<double>(dir);
                    if (cone) {
                        if (d * Dot<double>(crossed, towardFirst) * sense < 0 || d * Dot<double>(crossed, towardSecond) * sense < 0) {
                            continue; // outside the cone: the plane cuts the brush
                        }
                    }
                    else {
                        if (!along) {
                            along = CornersAlong(p, vec);
                        }
                        const double front = (dir == 1 ? (*along)[0][axis] : -(*along)[1][axis]) / length;
                        if (front > BEVEL_EPSILON) {
                            continue; // a corner in front
                        }
                    }
                    const Vec3D normal{(d * crossed[0]) / length, (d * crossed[1]) / length, (d * crossed[2]) / length};
                    const auto dist = Dot<double>(p, normal);
                    if (IsNewPlane(normal, dist)) {
                        sides_.push_back({.plane = {normal[0], normal[1], normal[2], dist}, .surfaceFlags = bevelFlags, .bevel = true});
                    }
                }
            }
        }
    }

    // the brush and its sides appended to the copy: each plane in double in the plane groups, the box from the axial
    // sides as the loader reads it, a side's cplane_t (floats) for its type, sign bits and the debug drawing
    void Append(contentsFlags_t contents, Geometry& out) const
    {
        Brush brush;
        brush.contents = contents;
        brush.firstSide = static_cast<int>(out.sides.size());
        brush.numSides = static_cast<int>(sides_.size());
        brush.firstGroup = static_cast<int>(out.planeGroups.size());
        for (std::size_t axis = 0; axis < 3; axis++) {
            brush.bounds.mins[axis] = static_cast<float>(-sides_[axis * 2].plane[3]);
            brush.bounds.maxs[axis] = static_cast<float>(sides_[(axis * 2) + 1].plane[3]);
        }
        for (std::size_t i = 0; i < sides_.size(); i++) {
            const Plane4D& plane = sides_[i].plane;
            const std::uint8_t signbits = SignbitsForNormal(plane);
            cplane_t c{};
            for (std::size_t k = 0; k < 3; k++) {
                c.normal[k] = static_cast<float>(plane[k]);
            }
            c.dist = static_cast<float>(plane[3]);
            // the type and sign bits a trace reports of the plane, from its normal in floats as the map's planes
            c.type = PlaneTypeForNormal(c.normal);
            c.signbits = SignbitsForNormal(c.normal);
            out.sides.push_back({.plane = c, .surfaceFlags = sides_[i].surfaceFlags, .bevel = sides_[i].bevel});

            const std::size_t lane = i % 4;
            if (lane == 0) {
                out.planeGroups.emplace_back();
            }
            PlaneGroup& group = out.planeGroups.back();
            group.normalX[lane] = plane[0];
            group.normalY[lane] = plane[1];
            group.normalZ[lane] = plane[2];
            group.dist[lane] = plane[3];
            group.signbits[lane] = signbits;
        }
        out.brushes.push_back(brush);
    }

    std::vector<ShapeSide> sides_;
    std::vector<Vec3D> normals_; // the brush's own sides' normals turned, in the shape's order
    std::vector<Vec3D> corners_; // the shape's corners turned
};

// a patch whose facets could not be turned with new bevels: its planes turned, its old bevels with them, its box the
// turned corners of its old one
[[nodiscard]] PatchCollide<double> TurnedAsItIs(const PatchCollide<double>& pc, const std::vector<Plane4D>& turnedPlanes, const Turn& turn)
{
    PatchCollide<double> out;
    out.planes = turnedPlanes;
    // the facets read the turned planes' sign bits
    const auto turned = [&turnedPlanes](FacetPlane ref) {
        return FacetPlane(static_cast<std::uint32_t>(ref.Plane()), ref.Inward(), SignbitsForNormal(turnedPlanes[ref.Plane()]));
    };
    out.facets = pc.facets;
    for (Facet& facet : out.facets) {
        facet.surface = turned(facet.surface);
    }
    out.borders.reserve(pc.borders.size());
    for (const FacetPlane border : pc.borders) {
        out.borders.push_back(turned(border));
    }
    const auto limit = static_cast<double>(MAX_MAP_BOUNDS);
    BoundsT<double> bounds{.mins = {limit, limit, limit}, .maxs = {-limit, -limit, -limit}};
    for (unsigned corner = 0; corner < 8; corner++) {
        Vec3D p{};
        for (std::size_t i = 0; i < 3; i++) {
            p[i] = static_cast<double>((corner & (1U << i)) != 0 ? pc.bounds.maxs[i] : pc.bounds.mins[i]);
        }
        p = Rotated(turn.back, p);
        for (std::size_t i = 0; i < 3; i++) {
            bounds.mins[i] = std::min(bounds.mins[i], p[i]);
            bounds.maxs[i] = std::max(bounds.maxs[i], p[i]);
        }
    }
    for (std::size_t i = 0; i < 3; i++) {
        out.bounds.mins[i] = FloatDown(bounds.mins[i]);
        out.bounds.maxs[i] = FloatUp(bounds.maxs[i]);
    }
    return out;
}

// a model's brushes and patches by their numbers, each list in increasing order
void ModelPrimitives(const Geometry& g, const Model& model, std::vector<int>& brushes, std::vector<int>& patches)
{
    if (UsesHierarchy(model)) {
        for (const Primitive primitive : g.hierarchy.primitives) {
            (primitive.kind == Primitive::Kind::BRUSH ? brushes : patches).push_back(primitive.index);
        }
    }
    else {
        for (int k = 0; k < model.leaf.numBrushes; k++) {
            brushes.push_back(g.leafBrushes[Index(model.leaf.firstBrush, k)]);
        }
        for (int k = 0; k < model.leaf.numPatches; k++) {
            patches.push_back(g.leafPatches[Index(model.leaf.firstPatch, k)]);
        }
    }
    std::ranges::sort(brushes);
    std::ranges::sort(patches);
}

// how far from the origin a box's farthest corner is
[[nodiscard]] double FarthestCorner(const Bounds& bounds) noexcept
{
    double squared = 0;
    for (std::size_t i = 0; i < 3; i++) {
        const double farthest =
            std::max(RealMath<double>::Abs(static_cast<double>(bounds.mins[i])), RealMath<double>::Abs(static_cast<double>(bounds.maxs[i])));
        squared += farthest * farthest;
    }
    return RealMath<double>::Sqrt(squared);
}

// a model's shape, the part of its copies that does not depend on their angles
[[nodiscard]] ModelShape ShapeOfModel(const Geometry& g, int model)
{
    ModelShape shape;
    std::vector<int> brushes;
    ModelPrimitives(g, g.models[static_cast<std::size_t>(model)], brushes, shape.patches);
    for (const int b : brushes) {
        if (std::optional<BrushShape> brush = ShapeOf(g, g.brushes[static_cast<std::size_t>(b)], b)) {
            shape.brushes.push_back(std::move(*brush));
            shape.reach = std::max(shape.reach, FarthestCorner(g.brushes[static_cast<std::size_t>(b)].bounds));
        }
        else {
            shape.messages.push_back(
                {.level = MessageLevel::DEVELOPER, .text = fmt::format("model {}: brush {} encloses no volume, left out of its turned copies", model, b)});
        }
    }
    for (const int p : shape.patches) {
        shape.reach = std::max(shape.reach, FarthestCorner(g.patchCollides[static_cast<std::size_t>(p)].bounds));
    }
    return shape;
}

} // namespace

} // namespace detail

detail::ModelShape TurnedModel::ShapeOf(const ClipMap& map, int model)
{
    assert(model >= 0 && model < map.NumModels());
    return detail::ShapeOfModel(map.geometry_, model);
}

TurnedModel::TurnedModel(const ClipMap& map, int model, const Vec3& angles) : TurnedModel(map, model, angles, ShapeOf(map, model)) {}

TurnedModel::TurnedModel(const ClipMap& map, int model, const Vec3& angles, detail::ModelShape shape) : TurnedModel(Key{}, map, model, angles, shape)
{
    messages_.insert(messages_.begin(), std::make_move_iterator(shape.messages.begin()), std::make_move_iterator(shape.messages.end()));
}

TurnedModel::TurnedModel([[maybe_unused]] Key key, const ClipMap& map, int model, const Vec3& angles, const detail::ModelShape& shape) : angles_(angles)
{
    assert(model >= 0 && model < map.NumModels());
    const detail::Geometry& g = map.geometry_;
    const detail::Model& m = g.models[static_cast<std::size_t>(model)];
    const detail::Turn turn = detail::TurnOf(angles);

    detail::Geometry& out = geometry_;
    std::size_t sides = 0;
    for (const detail::BrushShape& brush : shape.brushes) {
        sides += brush.sides.size();
    }
    // a brush's sides, its six axial ones and its bevels, about twice its own on the games' maps
    out.brushes.reserve(shape.brushes.size());
    out.sides.reserve((2 * sides) + (6 * shape.brushes.size()));
    out.planeGroups.reserve(out.sides.capacity() / 4);
    detail::BrushMaker maker;
    for (const detail::BrushShape& brush : shape.brushes) {
        maker.Make(brush, turn, map.bevelSurfaceFlags_, out);
        brushes_.push_back(brush.number);
    }

    detail::PatchBuilder<double> builder(messages_);
    std::vector<detail::Plane4D> turnedPlanes;
    for (const int p : shape.patches) {
        const detail::PatchCollide<double>& pc = g.patchCollides[static_cast<std::size_t>(p)];
        turnedPlanes.clear();
        for (const detail::Plane4D& plane : pc.planes) {
            turnedPlanes.push_back(detail::TurnedPlane(turn, plane));
        }
        std::expected<detail::PatchCollide<double>, std::string> turned = builder.Turn(pc, turnedPlanes);
        if (!turned) {
            messages_.push_back(
                {.level = MessageLevel::SEVERE, .text = fmt::format("model {}: patch {} turned keeps the bevels of its frame: {}", model, p, turned.error())});
            turned = detail::TurnedAsItIs(pc, turnedPlanes, turn);
        }
        out.patches.push_back(g.patches[static_cast<std::size_t>(p)]);
        out.patchCollides.push_back(std::move(*turned));
        patches_.push_back(p);
    }

    // one model listing them all, its box spread by a unit on each side as the loader spreads the file's
    detail::Model copy;
    copy.kind = detail::UsesHierarchy(m) ? detail::ModelKind::PLACED_WORLD : detail::ModelKind::BRUSH_MODEL;
    copy.leaf.numBrushes = static_cast<int>(out.brushes.size());
    copy.leaf.numPatches = static_cast<int>(out.patches.size());
    for (std::size_t k = 0; k < out.brushes.size(); k++) {
        out.leafBrushes.push_back(static_cast<int>(k));
    }
    for (std::size_t k = 0; k < out.patches.size(); k++) {
        out.leafPatches.push_back(static_cast<int>(k));
    }
    if (!out.brushes.empty() || !out.patches.empty()) {
        Bounds bounds = !out.brushes.empty() ? out.brushes[0].bounds : out.patchCollides[0].bounds;
        for (const detail::Brush& brush : out.brushes) {
            detail::Grow(bounds, brush.bounds);
        }
        for (const detail::PatchCollide<double>& pc : out.patchCollides) {
            detail::Grow(bounds, pc.bounds);
        }
        for (std::size_t j = 0; j < 3; j++) {
            copy.bounds.mins[j] = bounds.mins[j] - 1;
            copy.bounds.maxs[j] = bounds.maxs[j] + 1;
        }
    }
    out.models.push_back(copy);
    if (copy.kind == detail::ModelKind::PLACED_WORLD) {
        out.hierarchy = detail::BuildHierarchy(out, out.models[0], {.allowAvx2 = g.hierarchy.avx2});
    }
}

Primitive TurnedModel::Original(Primitive copied) const noexcept
{
    const auto k = static_cast<std::size_t>(copied.index);
    return {.kind = copied.kind, .index = copied.kind == Primitive::Kind::BRUSH ? brushes_[k] : patches_[k]};
}

TurnedModels::TurnedModels() noexcept = default;
TurnedModels::~TurnedModels() = default;
TurnedModels::TurnedModels(TurnedModels&&) noexcept = default;
TurnedModels& TurnedModels::operator=(TurnedModels&&) noexcept = default;

void TurnedModels::Clear() noexcept
{
    models_.clear();
}

TurnedModels::Copies& TurnedModels::Of(const ClipMap& map, int model)
{
    const auto copies = std::ranges::find_if(models_, [&](const Copies& c) { return c.map == &map && c.model == model; });
    if (copies != models_.end()) {
        return *copies;
    }
    auto shape = std::make_unique<const detail::ModelShape>(TurnedModel::ShapeOf(map, model));
    messages_.insert(messages_.end(), shape->messages.begin(), shape->messages.end());
    return models_.emplace_back(Copies{.map = &map, .model = model, .shape = std::move(shape), .copies = {}});
}

bool TurnedModels::MayReach(const ClipMap& map, int model, const Sweep& sweep, const Placement& placement)
{
    // a cube about the origin holds the model at any angles; a contact is at most the trace's epsilon out of it, under a unit
    const double reach = Of(map, model).shape->reach + 1;
    constexpr double LARGEST = 1U << 31U;
    using Math = detail::RealMath<double>;
    bool apart = false;
    for (std::size_t i = 0; i < 3; i++) {
        const auto origin = static_cast<double>(placement.origin[i]);
        const auto start = static_cast<double>(sweep.start[i]);
        const auto end = static_cast<double>(sweep.end[i]);
        const auto mins = static_cast<double>(sweep.mins[i]);
        const auto maxs = static_cast<double>(sweep.maxs[i]);
        const auto angle = static_cast<double>(placement.angles[i]);
        const double size = Math::Abs(origin) + Math::Abs(start) + Math::Abs(end) + Math::Abs(mins) + Math::Abs(maxs) + Math::Abs(angle);
        // a NaN, a box turned inside out or a size no map has, whose roundings pass a unit, is left to the copy
        if (!(size <= LARGEST) || mins > maxs) {
            return true;
        }
        apart = apart || std::min(start, end) - origin + mins > reach || std::max(start, end) - origin + maxs < -reach;
    }
    return !apart;
}

const TurnedModel& TurnedModels::Get(const ClipMap& map, int model, const Vec3& angles)
{
    clock_++;
    Copies& copies = Of(map, model);

    // the same angles to the bit: -0 and 0 turn the planes' zeros to other signs
    const auto bits = std::bit_cast<std::array<std::uint32_t, 3>>(angles);
    for (Copy& copy : copies.copies) {
        if (copy.model && std::bit_cast<std::array<std::uint32_t, 3>>(copy.model->Angles()) == bits) {
            copy.used = clock_;
            return *copy.model;
        }
    }

    // an empty place, or the least recently used
    Copy* replaced = copies.copies.data();
    for (Copy& copy : copies.copies) {
        if (!copy.model) {
            replaced = &copy;
            break;
        }
        if (copy.used < replaced->used) {
            replaced = &copy;
        }
    }
    replaced->model = std::make_unique<TurnedModel>(TurnedModel::Key{}, map, model, angles, *copies.shape);
    replaced->used = clock_;
    const std::vector<Message>& said = replaced->model->Messages();
    messages_.insert(messages_.end(), said.begin(), said.end());
    return *replaced->model;
}

} // namespace collision
