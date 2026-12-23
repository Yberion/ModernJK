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

// fuzz_trace.cpp -- libFuzzer target on the traces: a map's file read once (its path in the environment variable
// COLLISION_FUZZ_MAP), then each input a sequence of calls a game could make, every coordinate either within the map's
// box or any float the input gives (huge, infinite, NaN, a denormal): the world's traces and positions, the brush
// models placed and turned, the contents, the temporary box. Each world trace is compared byte for byte with the world
// traced with every brush and patch tested, without the hierarchy (oracle.h): a difference is a hit the hierarchy's
// culling lost or a result that depends on the order, and stops the fuzzer; each turned brush model's trace through the
// copy kept for its angles with the trace through a copy built for them. Example:
//   COLLISION_FUZZ_MAP=build/collision/maps/mp/ffa3.bsp collision_fuzz_trace <work folder>

#include <shared/collision/collision.h>
#include <shared/collision/oracle.h>
#include <shared/collision/vector.h>
#include <shared/qcommon/q_surfaceflags.h>
#include <shared/qcommon/q_trace.h>

#include <fmt/base.h>

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <optional>
#include <span>
#include <utility>
#include <vector>
#include <cstdio>
#include <ios>

namespace {

std::optional<collision::ClipMap> world;
std::optional<collision::BoxModel> box; // built at its first use: its construction allocates
collision::TurnedModels copies;

// the input read in order, zeros once it is used up
class Reader {
public:
    explicit Reader(std::span<const std::uint8_t> input) noexcept : input_(input) {}

    [[nodiscard]] bool Done() const noexcept { return next_ >= input_.size(); }

    [[nodiscard]] std::uint8_t Byte() noexcept { return next_ < input_.size() ? input_[next_++] : 0; }

    [[nodiscard]] std::uint32_t Word() noexcept
    {
        std::uint32_t word = 0;
        for (int i = 0; i < 4; i++) {
            word = (word << 8U) | Byte();
        }
        return word;
    }

    // any float, its bits from the input
    [[nodiscard]] float AnyFloat() noexcept { return std::bit_cast<float>(Word()); }

    // within [low, high], or any float when the input's choice says so
    [[nodiscard]] float Within(float low, float high, bool any) noexcept
    {
        if (any) {
            return AnyFloat();
        }
        const auto steps = static_cast<float>((static_cast<unsigned>(Byte()) << 8U) | Byte());
        return low + ((high - low) * (steps / 65535.0f));
    }

private:
    std::span<const std::uint8_t> input_;
    std::size_t next_ = 0;
};

// the boxes and masks the game's traces use most, as the replay draws them
constexpr std::array<std::array<collision::Vec3, 2>, 6> BOXES{{{{{0, 0, 0}, {0, 0, 0}}},
                                                               {{{-15, -15, -24}, {15, 15, 40}}},
                                                               {{{-15, -15, -24}, {15, 15, 16}}},
                                                               {{{-2, -2, -2}, {2, 2, 2}}},
                                                               {{{-8, -8, -8}, {8, 8, 8}}},
                                                               {{{-16, -16, 0}, {16, 16, 64}}}}};
constexpr std::array<std::uint32_t, 6> MASKS{0x1, 0x11, 0x111, 0x301, 0x20007, 0xFFFFFFFF};

[[nodiscard]] collision::Vec3 Point(Reader& in, const collision::Bounds& b, std::uint8_t mode) noexcept
{
    return {in.Within(b.mins[0], b.maxs[0], (mode & 1U) != 0), in.Within(b.mins[1], b.maxs[1], (mode & 2U) != 0),
            in.Within(b.mins[2], b.maxs[2], (mode & 4U) != 0)};
}

[[nodiscard]] collision::Sweep MakeSweep(Reader& in, const collision::Bounds& b, bool stays)
{
    const std::uint8_t mode = in.Byte();
    collision::Sweep sweep;
    sweep.start = Point(in, b, mode);
    sweep.end = stays ? sweep.start : Point(in, b, static_cast<std::uint8_t>(mode >> 3U));
    const std::uint8_t shape = in.Byte();
    if ((shape & 0x80U) != 0) {
        // any box: its corners as the input gives them
        sweep.mins = {in.AnyFloat(), in.AnyFloat(), in.AnyFloat()};
        sweep.maxs = {in.AnyFloat(), in.AnyFloat(), in.AnyFloat()};
    }
    else {
        sweep.mins = BOXES[shape % BOXES.size()][0];
        sweep.maxs = BOXES[shape % BOXES.size()][1];
    }
    const std::uint8_t mask = in.Byte();
    sweep.mask = static_cast<contentsFlags_t>((mask & 0x80U) != 0 ? in.Word() : MASKS[mask % MASKS.size()]);
    return sweep;
}

void Print(const char* what, const traceResult_t& t)
{
    fmt::println(stderr, "  {}: fraction {}, solid {} {}, end ({} {} {}), plane ({} {} {}) {} type {} signbits {}, surface {:#x}, contents {:#x}", what,
                 t.fraction, t.startsolid, t.allsolid, t.endpos[0], t.endpos[1], t.endpos[2], t.plane.normal[0], t.plane.normal[1], t.plane.normal[2],
                 t.plane.dist, std::to_underlying(t.plane.type), t.plane.signbits, std::to_underlying(t.surfaceFlags), std::to_underlying(t.contents));
}

void CheckWorldTrace(const collision::Sweep& sweep)
{
    traceResult_t hierarchy{};
    traceResult_t every{};
    world->Trace(hierarchy, 0, sweep);
    collision::Oracle::TraceEveryPrimitive(*world, every, sweep);
    // NOLINTNEXTLINE(bugprone-suspicious-memory-comparison): the same trace to the bit, -0 and the NaNs' payloads included
    if (std::memcmp(&hierarchy, &every, sizeof(traceResult_t)) != 0) {
        fmt::println(stderr, "the hierarchy's trace differs from every primitive tested, from ({} {} {}) to ({} {} {}), box ({} {} {}) ({} {} {}), mask {:#x}",
                     sweep.start[0], sweep.start[1], sweep.start[2], sweep.end[0], sweep.end[1], sweep.end[2], sweep.mins[0], sweep.mins[1], sweep.mins[2],
                     sweep.maxs[0], sweep.maxs[1], sweep.maxs[2], std::to_underlying(sweep.mask));
        Print("hierarchy", hierarchy);
        Print("every    ", every);
        std::abort();
    }
}

} // namespace

// the map read once, before the first input
extern "C" int LLVMFuzzerInitialize(int* /*argc*/, char*** /*argv*/)
{
    const char* path = std::getenv("COLLISION_FUZZ_MAP"); // NOLINT(concurrency-mt-unsafe): read once, before any thread
    if (path == nullptr) {
        fmt::println(stderr, "COLLISION_FUZZ_MAP: the map's file to trace through");
        std::exit(1); // NOLINT(concurrency-mt-unsafe): before any thread
    }
    std::ifstream in(path, std::ios::binary);
    const std::vector<char> file{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    collision::Loaded loaded = collision::ClipMap::Load(std::as_bytes(std::span(file)), {.kind = collision::MapKind::WORLD, .hierarchy = {}});
    if (!loaded.map) {
        fmt::println(stderr, "{}: {}", path, loaded.map.error());
        std::exit(1); // NOLINT(concurrency-mt-unsafe): before any thread
    }
    world = std::move(*loaded.map);
    return 0;
}

// one input: calls until it is used up
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size)
{
    Reader in(std::span(data, size));
    collision::Bounds b = world->ModelBounds(0);
    for (std::size_t i = 0; i < 3; i++) {
        b.mins[i] -= 64;
        b.maxs[i] += 64;
    }
    while (!in.Done()) {
        traceResult_t trace{};
        switch (in.Byte() % 6) {
        case 0:
            CheckWorldTrace(MakeSweep(in, b, false));
            break;
        case 1:
            CheckWorldTrace(MakeSweep(in, b, true));
            break;
        case 2: {
            const int model = in.Byte() % world->NumModels();
            const collision::Sweep sweep = MakeSweep(in, b, false);
            const std::uint8_t mode = in.Byte();
            collision::Placement placement{.origin = Point(in, b, mode),
                                           .angles = {in.Within(-360, 360, (mode & 8U) != 0), in.Within(-360, 360, false), in.Within(-360, 360, false)}};
            if (model == 0) {
                placement.angles = {}; // the world is not turned by the games: its copy would be built again for each angles
            }
            world->TransformedTrace(trace, model, sweep, placement, copies);
            // a turned model's copy the cache gives is the one its angles build
            if (placement.angles != collision::Vec3{}) {
                traceResult_t fresh{};
                collision::TurnedModel(*world, model, placement.angles).Trace(fresh, sweep, placement.origin);
                // NOLINTNEXTLINE(bugprone-suspicious-memory-comparison): the same trace to the bit, -0 and the NaNs' payloads included
                if (std::memcmp(&trace, &fresh, sizeof(traceResult_t)) != 0) {
                    fmt::println(stderr,
                                 "a turned model's kept copy differs from the one its angles build: model {} at ({} {} {}) turned ({} {} {}), from ({} {} {}) "
                                 "to ({} {} {}), box ({} {} {}) ({} {} {}), mask {:#x}",
                                 model, placement.origin[0], placement.origin[1], placement.origin[2], placement.angles[0], placement.angles[1],
                                 placement.angles[2], sweep.start[0], sweep.start[1], sweep.start[2], sweep.end[0], sweep.end[1], sweep.end[2], sweep.mins[0],
                                 sweep.mins[1], sweep.mins[2], sweep.maxs[0], sweep.maxs[1], sweep.maxs[2], std::to_underlying(sweep.mask));
                    Print("kept ", trace);
                    Print("fresh", fresh);
                    std::abort();
                }
            }
            world->Trace(trace, model, sweep);
            break;
        }
        case 3: {
            const collision::Vec3 p = Point(in, b, in.Byte());
            static_cast<void>(world->PointContents(p, in.Byte() % world->NumModels()));
            static_cast<void>(world->PointLeaf(p));
            break;
        }
        case 4: {
            const collision::Sweep sweep = MakeSweep(in, b, false);
            if (!box) {
                box.emplace();
            }
            box->SetBounds(sweep.mins, sweep.maxs);
            box->Trace(trace, MakeSweep(in, b, false));
            box->TransformedTrace(trace, MakeSweep(in, b, false), {.origin = Point(in, b, in.Byte()), .angles = {0, in.Within(0, 360, false), 0}});
            static_cast<void>(box->PointContents(Point(in, b, in.Byte())));
            break;
        }
        default: {
            std::array<int, 64> leaves{};
            const collision::Vec3 corner = Point(in, b, in.Byte());
            const collision::Vec3 extent{in.Within(0, 512, false), in.Within(0, 512, false), in.Within(0, 512, false)};
            static_cast<void>(world->BoxLeafs({.mins = corner, .maxs = {corner[0] + extent[0], corner[1] + extent[1], corner[2] + extent[2]}}, leaves));
            break;
        }
        }
    }
    return 0;
}
