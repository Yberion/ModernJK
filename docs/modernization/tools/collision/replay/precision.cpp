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

// precision.cpp -- the replay's oracle of precision (precision.h): exact.h's and patch_impl.h's templates instantiated
// for __float128.

#include "precision.h"

#include <shared/collision/bsp_file.h>
#include <shared/collision/exact.h>
#include <shared/collision/oracle.h>
#include <shared/collision/patch_impl.h>

#include <fmt/format.h>

#include <bit>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#if defined(__SIZEOF_FLOAT128__)

__extension__ using Quad = __float128;
__extension__ using QuadBits = unsigned __int128;

// the operations the templates need beyond + - * /: the square root from double's by two of Newton's steps (each
// doubles the bits right: 53, then 106, then the 113 of the format), the magnitude by the sign bit cleared
template <> struct collision::detail::RealMath<Quad> {
    [[nodiscard]] static Quad Sqrt(Quad x) noexcept
    {
        if (!(x > 0) || x + x == x) {
            return x == 0 || x + x == x ? x : (x - x) / (x - x); // a zero or an infinity is its own root, the rest a NaN
        }
        auto y = static_cast<Quad>(collision::detail::RealMath<double>::Sqrt(static_cast<double>(x)));
        y = (y + (x / y)) * static_cast<Quad>(0.5);
        y = (y + (x / y)) * static_cast<Quad>(0.5);
        return y;
    }

    [[nodiscard]] static Quad Abs(Quad x) noexcept { return std::bit_cast<Quad>(std::bit_cast<QuadBits>(x) & ~(QuadBits{1} << 127U)); }
};

namespace precision {

namespace {

using namespace collision::detail; // NOLINT(google-build-using-namespace): the templates' many names, in this file only

// every primitive of the world, in the hierarchy's reverse order, or a brush model's list
[[nodiscard]] auto EveryPrimitive(const Shapes<Quad>& s) noexcept
{
    return [&s](TraceWork<Quad>& tw, Nearest<Quad>& nearest) { TraceEveryPrimitive(tw, nearest, s); };
}

// the world's primitives the hierarchy finds with no contact to stop its walk (Oracle::Candidates): every one the sweep
// may hit, in any precision, so that each is tested in __float128 without testing the whole map
[[nodiscard]] auto CandidatePrimitives(const Shapes<Quad>& s, const std::vector<collision::Primitive>& candidates) noexcept
{
    return [&s, &candidates](TraceWork<Quad>& tw, Nearest<Quad>& nearest) {
        for (const collision::Primitive primitive : candidates) {
            TestPrimitive(tw, nearest, s, primitive);
        }
    };
}

// the world's contents: its brushes among the candidates (a point has no move)
[[nodiscard]] contentsFlags_t ContentsAt(const Geometry& g, const Model& model, const Vec3T<Quad>& p,
                                         const std::vector<collision::Primitive>& candidates) noexcept
{
    if (!UsesHierarchy(model)) {
        return LeafPointContents(g, model.leaf, p);
    }
    auto contents = contentsFlags_t::CONTENTS_NONE;
    for (const collision::Primitive primitive : candidates) {
        if (primitive.kind == collision::Primitive::Kind::BRUSH) {
            const Brush& b = g.brushes[static_cast<std::size_t>(primitive.index)];
            if (InBrush(g, b, p)) {
                contents |= b.contents;
            }
        }
    }
    return contents;
}

} // namespace

struct Oracle::Data {
    const collision::ClipMap* map = nullptr; // not null
    std::vector<PatchCollide<Quad>> patches;

    [[nodiscard]] Shapes<Quad> ShapesOf() const noexcept { return {.g = &collision::Oracle::GeometryOf(*map), .patches = patches}; }
};

std::unique_ptr<Oracle> Oracle::Make(const collision::ClipMap& map, std::span<const std::byte> file)
{
    bsp::Header header;
    if (file.size() < sizeof(header)) {
        return nullptr;
    }
    std::memcpy(&header, file.data(), sizeof(header));
    const auto lump = [&](bspLump_t which) { return header.lumps[static_cast<std::size_t>(std::to_underlying(which))]; };
    auto surfaces = ReadRecords<bsp::Surface>(file, lump(bspLump_t::LUMP_SURFACES), "surfaces");
    auto verts = ReadRecords<bsp::DrawVert>(file, lump(bspLump_t::LUMP_DRAWVERTS), "vertices");
    if (!surfaces || !verts) {
        fmt::println(stderr, "precision: the map's surfaces cannot be read");
        return nullptr;
    }

    auto data = std::make_unique<Data>();
    data->map = &map;
    std::vector<collision::Message> messages;
    PatchBuilder<Quad> builder(messages);
    std::vector<collision::Vec3> points;
    for (const bsp::Surface& surface : *surfaces) {
        if (surface.surfaceType != bsp::SurfaceType::PATCH) {
            continue;
        }
        points.clear();
        for (int j = 0; j < surface.patchWidth * surface.patchHeight; j++) {
            points.push_back((*verts)[Index(surface.firstVert, j)].xyz);
        }
        auto collide = builder.Generate({.width = surface.patchWidth, .height = surface.patchHeight}, points);
        if (!collide) {
            fmt::println(stderr, "precision: patch {} not generated in __float128: {}", data->patches.size(), collide.error());
            return nullptr;
        }
        data->patches.push_back(std::move(*collide));
    }
    if (data->patches.size() != collision::Oracle::GeometryOf(map).patches.size()) {
        fmt::println(stderr, "precision: {} patches for the library's {}", data->patches.size(), collision::Oracle::GeometryOf(map).patches.size());
        return nullptr;
    }
    return std::unique_ptr<Oracle>(new Oracle(std::move(data)));
}

Oracle::Oracle(std::unique_ptr<Data> data) noexcept : data_(std::move(data)) {}

Oracle::~Oracle() = default;

std::vector<Oracle::PatchSize> Oracle::PatchSizes() const
{
    std::vector<PatchSize> sizes;
    for (const PatchCollide<Quad>& pc : data_->patches) {
        sizes.push_back({.planes = pc.planes.size(), .facets = pc.facets.size()});
    }
    return sizes;
}

void Oracle::Describe(const collision::Sweep& sweep) const
{
    const Shapes<Quad> quad = data_->ShapesOf();
    const Shapes<double> doubles{.g = quad.g, .patches = quad.g->patchCollides};
    TraceWork<Quad> twQuad = MakeTraceWork<Quad>(sweep);
    TraceWork<double> twDouble = MakeTraceWork<double>(sweep);
    for (const collision::Primitive primitive : collision::Oracle::Candidates(*data_->map, sweep)) {
        Nearest<Quad> nq;
        Nearest<double> nd;
        TestPrimitive(twQuad, nq, quad, primitive);
        TestPrimitive(twDouble, nd, doubles, primitive);
        const TraceResult<Quad> q = nq.Result();
        const TraceResult<double> d = nd.Result();
        if (q.fraction == 1 && d.fraction == 1 && !q.startSolid && !d.startSolid) {
            continue;
        }
        const auto plane = [](const auto& r) {
            return r.hit ? fmt::format("({} {} {}) {}, face {}", static_cast<double>(r.hit->plane[0]), static_cast<double>(r.hit->plane[1]),
                                       static_cast<double>(r.hit->plane[2]), static_cast<double>(r.hit->plane[3]), r.hit->face)
                         : std::string("none");
        };
        fmt::println("  {} {}: double {:.17g} {}; __float128 {:.17g} (minus the double {:.3g}) {}; solid {}{} / {}{}",
                     primitive.kind == collision::Primitive::Kind::BRUSH ? "brush" : "patch", primitive.index, d.fraction, plane(d),
                     static_cast<double>(q.fraction), static_cast<double>(q.fraction - static_cast<Quad>(d.fraction)), plane(q), d.startSolid, d.allSolid,
                     q.startSolid, q.allSolid);
    }
}

void Oracle::Trace(trace_t& trace, int model, const collision::Sweep& sweep) const noexcept
{
    const Shapes<Quad> s = data_->ShapesOf();
    const std::vector<collision::Primitive> candidates = collision::Oracle::Candidates(*data_->map, sweep);
    WriteTrace(trace, TraceModel(s, s.g->models[static_cast<std::size_t>(model)], ToSweep<Quad>(sweep), CandidatePrimitives(s, candidates)), sweep, nullptr);
}

void Oracle::TransformedTrace(trace_t& trace, int model, const collision::Sweep& sweep, const collision::Placement& placement) const noexcept
{
    const Shapes<Quad> s = data_->ShapesOf();
    const Model& m = s.g->models[static_cast<std::size_t>(model)];
    collision::detail::TransformedTrace<Quad>(trace, true, sweep, placement,
                                              [&](const SweepT<Quad>& local) { return TraceModel(s, m, local, EveryPrimitive(s)); });
}

contentsFlags_t Oracle::PointContents(const collision::Vec3& point, int model) const noexcept
{
    const Geometry& g = collision::Oracle::GeometryOf(*data_->map);
    const std::vector<collision::Primitive> candidates =
        collision::Oracle::Candidates(*data_->map, {.start = point, .end = point, .mins = {}, .maxs = {}, .mask = contentsFlags_t::CONTENTS_NONE});
    return ContentsAt(g, g.models[static_cast<std::size_t>(model)], ToReal<Quad>(point), candidates);
}

contentsFlags_t Oracle::TransformedPointContents(const collision::Vec3& point, int model, const collision::Placement& placement) const noexcept
{
    const Geometry& g = collision::Oracle::GeometryOf(*data_->map);
    // a turned world (no game's call): every brush
    return ContentsAt(g, g.models[static_cast<std::size_t>(model)], ToModelFrame<Quad>(point, placement, true), g.hierarchy.primitives);
}

void Oracle::BoxTrace(const collision::BoxModel& box, trace_t& trace, const collision::Sweep& sweep) noexcept
{
    const Shapes<Quad> s{.g = &collision::Oracle::GeometryOf(box), .patches = {}};
    WriteTrace(trace, TraceModel(s, s.g->models[0], ToSweep<Quad>(sweep), EveryPrimitive(s)), sweep, nullptr);
}

void Oracle::BoxTransformedTrace(const collision::BoxModel& box, trace_t& trace, const collision::Sweep& sweep, const collision::Placement& placement) noexcept
{
    const Shapes<Quad> s{.g = &collision::Oracle::GeometryOf(box), .patches = {}};
    collision::detail::TransformedTrace<Quad>(trace, false, sweep, placement,
                                              [&](const SweepT<Quad>& local) { return TraceModel(s, s.g->models[0], local, EveryPrimitive(s)); });
}

contentsFlags_t Oracle::BoxTransformedPointContents(const collision::BoxModel& box, const collision::Vec3& point,
                                                    const collision::Placement& placement) noexcept
{
    const Geometry& g = collision::Oracle::GeometryOf(box);
    return ContentsAt(g, g.models[0], ToModelFrame<Quad>(point, placement, false), g.hierarchy.primitives);
}

} // namespace precision

#else

namespace precision {

struct Oracle::Data {};

std::unique_ptr<Oracle> Oracle::Make(const collision::ClipMap& /*map*/, std::span<const std::byte> /*file*/)
{
    return nullptr;
}

Oracle::Oracle(std::unique_ptr<Data> data) noexcept : data_(std::move(data)) {}

Oracle::~Oracle() = default;

std::vector<Oracle::PatchSize> Oracle::PatchSizes() const
{
    return {};
}

void Oracle::Describe(const collision::Sweep& /*sweep*/) const {}

void Oracle::Trace(trace_t& /*trace*/, int /*model*/, const collision::Sweep& /*sweep*/) const noexcept {}

void Oracle::TransformedTrace(trace_t& /*trace*/, int /*model*/, const collision::Sweep& /*sweep*/, const collision::Placement& /*placement*/) const noexcept {}

contentsFlags_t Oracle::PointContents(const collision::Vec3& /*point*/, int /*model*/) const noexcept
{
    return contentsFlags_t::CONTENTS_NONE;
}

contentsFlags_t Oracle::TransformedPointContents(const collision::Vec3& /*point*/, int /*model*/, const collision::Placement& /*placement*/) const noexcept
{
    return contentsFlags_t::CONTENTS_NONE;
}

void Oracle::BoxTrace(const collision::BoxModel& /*box*/, trace_t& /*trace*/, const collision::Sweep& /*sweep*/) noexcept {}

void Oracle::BoxTransformedTrace(const collision::BoxModel& /*box*/, trace_t& /*trace*/, const collision::Sweep& /*sweep*/,
                                 const collision::Placement& /*placement*/) noexcept
{
}

contentsFlags_t Oracle::BoxTransformedPointContents(const collision::BoxModel& /*box*/, const collision::Vec3& /*point*/,
                                                    const collision::Placement& /*placement*/) noexcept
{
    return contentsFlags_t::CONTENTS_NONE;
}

} // namespace precision

#endif
