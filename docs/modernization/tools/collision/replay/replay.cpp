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

// replay.cpp -- every collision call of a recorded game made again, by the collision library (src/shared/collision)
// and by the engine's collision before it (reference/), each result compared byte for byte with the recorded one,
// then both timed, pass after pass in turn. The recordings are the prototype's (docs/modernization/tools/collision,
// TRC1: a header, then 132 bytes per call: the kind of call, its arguments, the trace_t it returned).
//
//     collision_replay <map.bsp> <recording.trc> [passes]
//
// The map's file is the one the recording was made on (extracted from the game's pk3); run on a quiet core
// (start /affinity on Windows, taskset on Linux) for the timings.

#include <shared/collision/collision.h>
#include <shared/collision/debug.h>
#include <shared/collision/oracle.h>
#include <shared/qcommon/q_rand.h>

#include <fmt/format.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#if defined(_MSC_VER)
#include <intrin.h>
#elif defined(__x86_64__)
#include <x86intrin.h>
#endif
#if defined(_WIN32)
#include <windows.h>

#include <atomic>
#include <thread>
#endif

// the engine's collision before the library (reference/), as its functions were declared then: a clipHandle_t is an
// int, a const vec3_t an array of three const floats, declared as an array since MSVC's names of the functions tell an
// array parameter from a pointer one
using Vec3Arg = const float[3]; // NOLINT(cppcoreguidelines-avoid-c-arrays,modernize-avoid-c-arrays): the engine's parameters
void CM_LoadMap(const char* name, bool clientload, int* checksum);
int CM_TempBoxModel(Vec3Arg mins, Vec3Arg maxs, int capsule);
contentsFlags_t CM_PointContents(Vec3Arg p, int model);
contentsFlags_t CM_TransformedPointContents(Vec3Arg p, int model, Vec3Arg origin, Vec3Arg angles);
void CM_BoxTrace(trace_t* results, Vec3Arg start, Vec3Arg end, Vec3Arg mins, Vec3Arg maxs, int model, contentsFlags_t brushmask, int capsule);
void CM_TransformedBoxTrace(trace_t* results, Vec3Arg start, Vec3Arg end, Vec3Arg mins, Vec3Arg maxs, int model, contentsFlags_t brushmask, Vec3Arg origin,
                            Vec3Arg angles, int capsule);

namespace {

constexpr int BOX_MODEL_HANDLE = collision::MAX_SUBMODELS - 1;

enum class Kind : std::uint8_t {
    BOX_TRACE,
    TRANSFORMED_TRACE,
    POINT_CONTENTS,
    TRANSFORMED_CONTENTS,
    TEMP_BOX,
};

struct Record {
    Kind kind = Kind::BOX_TRACE;
    std::uint8_t capsule = 0;
    std::uint8_t flags = 0; // 1: mins given, 2: maxs given
    std::uint8_t pad = 0;
    std::int32_t model = 0;
    std::uint32_t mask = 0;
    collision::Vec3 start{};
    collision::Vec3 end{};
    collision::Vec3 mins{};
    collision::Vec3 maxs{};
    collision::Vec3 origin{};
    collision::Vec3 angles{};
    trace_t result{}; // the point contents: result.contents
};
static_assert(sizeof(Record) == 132);

struct Header {
    std::array<char, 4> magic{};
    std::int32_t version = 0;
    std::array<char, 64> map{};
    std::array<std::int32_t, 4> counts{}; // brushes, planes, leaves, nodes
};
static_assert(sizeof(Header) == 88);

// the classes the timings are split by, as the prototype's
enum class Class : std::uint8_t {
    WORLD_POINT,
    WORLD_BOX,
    WORLD_POSITION,
    INLINE_MODEL,
    TEMP_BOX_TRACE,
    CONTENTS_WORLD,
    CONTENTS_MODEL,
    TEMP_BOX_MODEL,
    COUNT,
};
constexpr std::array<const char*, static_cast<std::size_t>(Class::COUNT)> CLASS_NAMES{"world point", "world box",      "world position", "inline model",
                                                                                      "temp box",    "contents world", "contents model", "temp box model"};

[[nodiscard]] bool IsZero(const collision::Vec3& v) noexcept
{
    return v[0] == 0 && v[1] == 0 && v[2] == 0;
}

[[nodiscard]] Class ClassOf(const Record& r) noexcept
{
    switch (r.kind) {
    case Kind::BOX_TRACE:
    case Kind::TRANSFORMED_TRACE:
        if (r.kind == Kind::BOX_TRACE && r.model == 0) {
            const bool point = IsZero(r.mins) && IsZero(r.maxs);
            if (point && r.start == r.end) {
                return Class::WORLD_POSITION;
            }
            return point ? Class::WORLD_POINT : Class::WORLD_BOX;
        }
        return r.model == BOX_MODEL_HANDLE ? Class::TEMP_BOX_TRACE : Class::INLINE_MODEL;
    case Kind::POINT_CONTENTS:
    case Kind::TRANSFORMED_CONTENTS:
        return r.model == 0 ? Class::CONTENTS_WORLD : Class::CONTENTS_MODEL;
    case Kind::TEMP_BOX:
        break;
    }
    return Class::TEMP_BOX_MODEL;
}

// what a call returned: a trace, or the contents of a point
struct Result {
    trace_t trace{};
    contentsFlags_t contents = contentsFlags_t::CONTENTS_NONE;
};

// why the library's trace differs from the recorded one (the engine's walk down the BSP tree, before the hierarchy),
// told by each brush's and patch's own result
enum class Why : std::uint8_t {
    TIE,             // primitives hit at the same nearest fraction with other results: the rule kept another
    START_IN_SOLID,  // the box starts in a primitive the walk did not reach once a hit at fraction 0 had ended it
    ALL_SOLID_PLANE, // all in solid: the walk kept the plane of a hit beyond fraction 0 it had tested first
    NEARER_HIT,      // a primitive hit nearer than the walk found
    PATCH_PLANE,     // a patch hit, its plane's type and sign bits now its own
    UNEXPLAINED,
    COUNT,
};
constexpr std::array<const char*, static_cast<std::size_t>(Why::COUNT)> WHY_NAMES{"tie",        "start in solid", "all solid plane",
                                                                                  "nearer hit", "patch plane",    "UNEXPLAINED"};

// what a trace reports of what it hit
[[nodiscard]] bool SameHit(const trace_t& a, const trace_t& b) noexcept
{
    return std::memcmp(&a.plane, &b.plane, sizeof(cplane_t)) == 0 && a.surfaceFlags == b.surfaceFlags && a.contents == b.contents;
}

// the same against a recorded hit, whose plane's type and sign bits a patch left from an earlier hit
[[nodiscard]] bool SameRecordedHit(const trace_t& a, const trace_t& recorded) noexcept
{
    cplane_t plane = recorded.plane;
    plane.type = a.plane.type;
    plane.signbits = a.plane.signbits;
    return std::memcmp(&a.plane, &plane, sizeof(cplane_t)) == 0 && a.surfaceFlags == recorded.surfaceFlags && a.contents == recorded.contents;
}

[[nodiscard]] Why Explain(const trace_t& library, const trace_t& recorded, const std::vector<collision::PrimitiveTrace>& each) noexcept
{
    if (library.startsolid != recorded.startsolid || library.allsolid != recorded.allsolid) {
        bool startSolid = false;
        bool allSolid = false;
        for (const collision::PrimitiveTrace& one : each) {
            startSolid = startSolid || one.trace.startsolid != 0;
            allSolid = allSolid || one.trace.allsolid != 0;
        }
        return (library.startsolid != 0) == startSolid && (library.allsolid != 0) == allSolid ? Why::START_IN_SOLID : Why::UNEXPLAINED;
    }
    if (library.fraction != recorded.fraction) {
        if (library.fraction > recorded.fraction) {
            return Why::UNEXPLAINED;
        }
        float nearest = 1.0f;
        for (const collision::PrimitiveTrace& one : each) {
            nearest = std::min(nearest, one.trace.fraction);
        }
        return library.allsolid != 0 || nearest == library.fraction ? Why::NEARER_HIT : Why::UNEXPLAINED;
    }
    // the same fraction and flags: what was hit differs
    if (library.allsolid != 0) {
        for (const collision::PrimitiveTrace& one : each) {
            if (one.trace.fraction > 0.0f && one.trace.fraction < 1.0f && SameRecordedHit(one.trace, recorded)) {
                return Why::ALL_SOLID_PLANE;
            }
        }
    }
    if (SameRecordedHit(library, recorded)) {
        return Why::PATCH_PLANE;
    }
    bool recordedAmong = false;
    bool libraryAmong = false;
    for (const collision::PrimitiveTrace& one : each) {
        if (one.trace.fraction == library.fraction) {
            recordedAmong = recordedAmong || SameRecordedHit(one.trace, recorded);
            libraryAmong = libraryAmong || SameHit(one.trace, library);
        }
    }
    return recordedAmong && libraryAmong ? Why::TIE : Why::UNEXPLAINED;
}

[[nodiscard]] bool Same(const Record& r, const Result& out) noexcept
{
    switch (r.kind) {
    case Kind::POINT_CONTENTS:
    case Kind::TRANSFORMED_CONTENTS:
        return out.contents == r.result.contents;
    case Kind::TEMP_BOX:
        return true;
    case Kind::BOX_TRACE:
    case Kind::TRANSFORMED_TRACE:
        break;
    }
    return std::memcmp(&out.trace, &r.result, sizeof(trace_t)) == 0;
}

// the library through the engine's handles: the world's models, then the temporary box
struct Library {
    collision::ClipMap* world = nullptr;
    collision::BoxModel box;

    // what each call gets, as the engine part gives it: a sweep for a trace, a point for the contents
    void Run(const Record& r, Result& out)
    {
        const bool isBox = r.model == BOX_MODEL_HANDLE;
        switch (r.kind) {
        case Kind::BOX_TRACE: {
            const collision::Sweep sweep{.start = r.start, .end = r.end, .mins = r.mins, .maxs = r.maxs, .mask = static_cast<contentsFlags_t>(r.mask)};
            isBox ? this->box.Trace(out.trace, sweep) : world->Trace(out.trace, r.model, sweep);
            break;
        }
        case Kind::TRANSFORMED_TRACE: {
            const collision::Sweep sweep{.start = r.start, .end = r.end, .mins = r.mins, .maxs = r.maxs, .mask = static_cast<contentsFlags_t>(r.mask)};
            const collision::Placement placement{.origin = r.origin, .angles = r.angles};
            isBox ? this->box.TransformedTrace(out.trace, sweep, placement) : world->TransformedTrace(out.trace, r.model, sweep, placement);
            break;
        }
        case Kind::POINT_CONTENTS:
            out.contents = isBox ? this->box.PointContents(r.start) : world->PointContents(r.start, r.model);
            break;
        case Kind::TRANSFORMED_CONTENTS: {
            const collision::Placement placement{.origin = r.origin, .angles = r.angles};
            out.contents = isBox ? this->box.TransformedPointContents(r.start, placement) : world->TransformedPointContents(r.start, r.model, placement);
            break;
        }
        case Kind::TEMP_BOX:
            this->box.SetBounds(r.mins, r.maxs);
            break;
        }
    }

    // each brush's and patch's own result for a trace of the world or of a brush model
    [[nodiscard]] std::vector<collision::PrimitiveTrace> EachPrimitive(const Record& r) const
    {
        const collision::Sweep sweep{.start = r.start, .end = r.end, .mins = r.mins, .maxs = r.maxs, .mask = static_cast<contentsFlags_t>(r.mask)};
        if (r.kind == Kind::TRANSFORMED_TRACE) {
            return collision::Oracle::EachPrimitive(*world, r.model, sweep, collision::Placement{.origin = r.origin, .angles = r.angles});
        }
        return collision::Oracle::EachPrimitive(*world, r.model, sweep, std::nullopt);
    }
};

void RunReference(const Record& r, Result& out)
{
    const float* mins = (r.flags & 1U) != 0 ? r.mins.data() : nullptr;
    const float* maxs = (r.flags & 2U) != 0 ? r.maxs.data() : nullptr;
    const auto mask = static_cast<contentsFlags_t>(r.mask);
    switch (r.kind) {
    case Kind::BOX_TRACE:
        CM_BoxTrace(&out.trace, r.start.data(), r.end.data(), mins, maxs, r.model, mask, r.capsule);
        break;
    case Kind::TRANSFORMED_TRACE:
        CM_TransformedBoxTrace(&out.trace, r.start.data(), r.end.data(), mins, maxs, r.model, mask, r.origin.data(), r.angles.data(), r.capsule);
        break;
    case Kind::POINT_CONTENTS:
        out.contents = CM_PointContents(r.start.data(), r.model);
        break;
    case Kind::TRANSFORMED_CONTENTS:
        out.contents = CM_TransformedPointContents(r.start.data(), r.model, r.origin.data(), r.angles.data());
        break;
    case Kind::TEMP_BOX:
        static_cast<void>(CM_TempBoxModel(r.mins.data(), r.maxs.data(), r.capsule));
        break;
    }
}

[[nodiscard]] std::uint64_t Ticks() noexcept
{
#if defined(_MSC_VER) || defined(__x86_64__)
    return __rdtsc();
#else
    return static_cast<std::uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count());
#endif
}

[[nodiscard]] std::vector<char> ReadFile(const char* path)
{
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

using Times = std::array<std::uint64_t, static_cast<std::size_t>(Class::COUNT)>;

// one pass over every record, its time added to its class
template <typename Run> void TimePass(const std::vector<Record>& records, const std::vector<Class>& classes, Run run, Times& times)
{
    Result out;
    for (std::size_t i = 0; i < records.size(); i++) {
        const std::uint64_t t0 = Ticks();
        run(records[i], out);
        const std::uint64_t t1 = Ticks();
        times[static_cast<std::size_t>(classes[i])] += t1 - t0;
    }
}

[[nodiscard]] std::uint64_t Median(std::vector<std::uint64_t> values)
{
    std::ranges::sort(values);
    return values[values.size() / 2];
}

// the project's random numbers (q_rand.h), a stream of the tool's own: the same draws on every compiler
class Random {
public:
    explicit Random(std::uint64_t seed) noexcept { Q_RandSeed(&rng_, seed); }

    [[nodiscard]] float Unit() noexcept { return Q_RandFloat(&rng_, 0.0f, 1.0f); }
    [[nodiscard]] float Range(float low, float high) noexcept { return Q_RandFloat(&rng_, low, high); }
    [[nodiscard]] std::size_t Below(std::size_t n) noexcept { return static_cast<std::size_t>(Q_RandInt(&rng_, 0, static_cast<int>(n) - 1)); }
    [[nodiscard]] collision::Vec3 In(const collision::Bounds& b) noexcept
    {
        return {Range(b.mins[0], b.maxs[0]), Range(b.mins[1], b.maxs[1]), Range(b.mins[2], b.maxs[2])};
    }
    // a direction times a length up to max
    [[nodiscard]] collision::Vec3 Move(float max) noexcept
    {
        const float length = Range(0, max);
        return {Range(-1, 1) * length, Range(-1, 1) * length, Range(-1, 1) * length};
    }

private:
    qrand_t rng_{};
};

// the boxes and masks the game's traces use most: a point, a player standing and crouched, a saber's box, an item
constexpr std::array<std::array<collision::Vec3, 2>, 6> BOXES{{{{{0, 0, 0}, {0, 0, 0}}},
                                                               {{{-15, -15, -24}, {15, 15, 40}}},
                                                               {{{-15, -15, -24}, {15, 15, 16}}},
                                                               {{{-2, -2, -2}, {2, 2, 2}}},
                                                               {{{-8, -8, -8}, {8, 8, 8}}},
                                                               {{{-16, -16, 0}, {16, 16, 64}}}}};
constexpr std::array<std::uint32_t, 6> MASKS{0x1, 0x11, 0x111, 0x301, 0x20007, 0xFFFFFFFF};

[[nodiscard]] Record RandomRecord(Random& random, Kind kind, int model) noexcept
{
    Record r;
    r.kind = kind;
    r.flags = 3;
    r.model = model;
    r.mask = MASKS[random.Below(MASKS.size())];
    const auto& box = BOXES[random.Below(BOXES.size())];
    r.mins = box[0];
    r.maxs = box[1];
    return r;
}

// calls over the whole map: the world's traces (points, boxes, positions), its contents, its brush models placed and
// turned, the temporary box
[[nodiscard]] std::vector<Record> RandomCalls(const collision::ClipMap& map, std::size_t calls, std::uint64_t seed)
{
    Random random(seed);
    const collision::Bounds world = map.ModelBounds(0);
    const int models = map.NumModels();
    std::vector<Record> records;
    records.reserve(calls + 3);
    while (records.size() < calls) {
        const float pick = random.Unit();
        if (pick < 0.55f || (pick >= 0.77f && pick < 0.93f && models < 2)) {
            // a world trace, a point or a box
            Record r = RandomRecord(random, Kind::BOX_TRACE, 0);
            r.start = random.In(world);
            const collision::Vec3 move = random.Move(pick < 0.3f ? 4096.0f : 512.0f);
            r.end = {r.start[0] + move[0], r.start[1] + move[1], r.start[2] + move[2]};
            records.push_back(r);
        }
        else if (pick < 0.62f) {
            // a box or a point that does not move
            Record r = RandomRecord(random, Kind::BOX_TRACE, 0);
            r.start = random.In(world);
            r.end = r.start;
            records.push_back(r);
        }
        else if (pick < 0.77f) {
            Record r = RandomRecord(random, Kind::POINT_CONTENTS, 0);
            r.start = random.In(world);
            records.push_back(r);
        }
        else if (pick < 0.93f) {
            // a brush model, placed where it is or moved, turned or not
            const int model = 1 + static_cast<int>(random.Below(static_cast<std::size_t>(models - 1)));
            collision::Bounds b = map.ModelBounds(model);
            for (std::size_t i = 0; i < 3; i++) {
                b.mins[i] -= 64;
                b.maxs[i] += 64;
            }
            const float which = random.Unit();
            Record r = RandomRecord(random, which < 0.7f ? Kind::TRANSFORMED_TRACE : which < 0.85f ? Kind::BOX_TRACE : Kind::TRANSFORMED_CONTENTS, model);
            if (random.Unit() < 0.5f) {
                r.origin = random.Move(128);
            }
            if (random.Unit() < 0.5f) {
                r.angles = {random.Range(-30, 30), random.Range(0, 360), random.Range(-30, 30)};
            }
            r.start = random.In(b);
            const collision::Vec3 move = random.Move(256);
            r.end = {r.start[0] + move[0], r.start[1] + move[1], r.start[2] + move[2]};
            r.start = {r.start[0] + r.origin[0], r.start[1] + r.origin[1], r.start[2] + r.origin[2]};
            r.end = {r.end[0] + r.origin[0], r.end[1] + r.origin[1], r.end[2] + r.origin[2]};
            records.push_back(r);
        }
        else {
            // the temporary box set around a point, then traced against and tested
            Record set = RandomRecord(random, Kind::TEMP_BOX, BOX_MODEL_HANDLE);
            const collision::Vec3 at = random.In(world);
            records.push_back(set);
            for (const Kind kind : {Kind::BOX_TRACE, Kind::TRANSFORMED_TRACE, Kind::TRANSFORMED_CONTENTS}) {
                Record r = RandomRecord(random, kind, BOX_MODEL_HANDLE);
                r.origin = at;
                r.angles = {0, random.Range(0, 360), 0};
                const collision::Vec3 from = random.Move(96);
                const collision::Vec3 move = random.Move(192);
                r.start = {at[0] + from[0], at[1] + from[1], at[2] + from[2]};
                r.end = {r.start[0] + move[0], r.start[1] + move[1], r.start[2] + move[2]};
                if (kind == Kind::BOX_TRACE) {
                    // the box's own frame: relative to its origin, as SV_ClipToEntity gives it
                    r.start = from;
                    r.end = {from[0] + move[0], from[1] + move[1], from[2] + move[2]};
                }
                records.push_back(r);
            }
        }
    }
    return records;
}

// the library's passes sampled (Windows): a thread on logical core 24 suspends the replay's thread, on core 20, every
// 50 µs and keeps its instruction pointer, written relative to the program's preferred base (0x140000000) for
// llvm-symbolizer (docs/modernization/tools/collision/replay/profile.py reads the file)
int Profile(Library& library, const std::vector<Record>& records, int passes, const char* path)
{
#if defined(_WIN32)
    SetThreadAffinityMask(GetCurrentThread(), DWORD_PTR{1} << 20U);
    HANDLE replayThread = nullptr;
    DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &replayThread, 0, FALSE, DUPLICATE_SAME_ACCESS);
    std::atomic<bool> stop{false};
    std::vector<std::uint64_t> samples;
    samples.reserve(std::size_t{1} << 22U);
    std::thread sampler([&] {
        SetThreadAffinityMask(GetCurrentThread(), DWORD_PTR{1} << 24U);
        LARGE_INTEGER frequency{};
        LARGE_INTEGER now{};
        QueryPerformanceFrequency(&frequency);
        const LONGLONG step = frequency.QuadPart / 20000;
        QueryPerformanceCounter(&now);
        LONGLONG next = now.QuadPart;
        while (!stop.load(std::memory_order_relaxed)) {
            do {
                QueryPerformanceCounter(&now);
            } while (now.QuadPart < next);
            next += step;
            SuspendThread(replayThread);
            CONTEXT context{};
            context.ContextFlags = CONTEXT_CONTROL;
            if (GetThreadContext(replayThread, &context) != 0) {
                samples.push_back(context.Rip);
            }
            ResumeThread(replayThread);
        }
    });
    Result out;
    for (int pass = 0; pass < passes; pass++) {
        for (const Record& r : records) {
            library.Run(r, out);
        }
    }
    stop = true;
    sampler.join();
    CloseHandle(replayThread);

    const auto base = reinterpret_cast<std::uint64_t>(GetModuleHandleW(nullptr));
    std::string text;
    for (const std::uint64_t rip : samples) {
        text += fmt::format("0x{:x}\n", rip - base + 0x140000000ULL);
    }
    std::ofstream(path, std::ios::binary) << text;
    fmt::println("{} samples written to {}", samples.size(), path);
    return 0;
#else
    static_cast<void>(library);
    static_cast<void>(records);
    static_cast<void>(passes);
    fmt::println(stderr, "--profile: Windows only; {} not written", path);
    return 1;
#endif
}

// the walks of the world's hierarchy timed against each other, in turn pass after pass with the engine's code before
// the library: the SSE2 walk and the AVX2 one; the second's results checked the same as the first's (a result does not
// depend on the walk)
int CompareBuilds(const std::vector<char>& file, const std::vector<Record>& records, const std::vector<Class>& classes, int passes)
{
    struct Variant {
        const char* name = "";
        collision::HierarchyOptions options;
    };
    constexpr std::array<Variant, 2> VARIANTS{{
        {.name = "SSE2", .options = {.allowAvx2 = false}},
        {.name = "AVX2", .options = {.allowAvx2 = true}},
    }};
    std::vector<collision::ClipMap> maps;
    maps.reserve(VARIANTS.size());
    for (const Variant& variant : VARIANTS) {
        const auto start = std::chrono::steady_clock::now();
        collision::Loaded loaded = collision::ClipMap::Load(std::as_bytes(std::span(file)), {.kind = collision::MapKind::WORLD, .hierarchy = variant.options});
        const std::chrono::duration<double, std::milli> took = std::chrono::steady_clock::now() - start;
        if (!loaded.map) {
            fmt::println(stderr, "{}: {}", variant.name, loaded.map.error());
            return 1;
        }
        fmt::println("{}: loaded in {:.1f} ms", variant.name, took.count());
        maps.push_back(std::move(*loaded.map));
    }
    std::vector<Library> libraries(VARIANTS.size());
    for (std::size_t v = 0; v < VARIANTS.size(); v++) {
        libraries[v].world = &maps[v];
    }

    std::size_t mismatches = 0;
    Result first;
    Result other;
    for (const Record& r : records) {
        libraries[0].Run(r, first);
        for (std::size_t v = 1; v < VARIANTS.size(); v++) {
            libraries[v].Run(r, other);
            const bool contents = r.kind == Kind::POINT_CONTENTS || r.kind == Kind::TRANSFORMED_CONTENTS;
            if (contents ? first.contents != other.contents : std::memcmp(&first.trace, &other.trace, sizeof(trace_t)) != 0) {
                mismatches++;
            }
        }
    }
    fmt::println("the variants' results differ from the first's in {} calls", mismatches);

    std::vector<std::array<std::vector<std::uint64_t>, static_cast<std::size_t>(Class::COUNT)>> times(VARIANTS.size() + 1);
    std::vector<std::vector<std::uint64_t>> totals(VARIANTS.size() + 1);
    for (int pass = 0; pass < passes; pass++) {
        for (std::size_t v = 0; v <= VARIANTS.size(); v++) {
            Times t{};
            if (v < VARIANTS.size()) {
                TimePass(records, classes, [&](const Record& r, Result& out) { libraries[v].Run(r, out); }, t);
            }
            else {
                TimePass(records, classes, RunReference, t);
            }
            std::uint64_t sum = 0;
            for (std::size_t c = 0; c < t.size(); c++) {
                times[v][c].push_back(t[c]);
                sum += t[c];
            }
            totals[v].push_back(sum);
        }
    }
    const std::size_t reference = VARIANTS.size();
    const auto ratio = [&](std::size_t v, std::optional<Class> c) {
        const std::uint64_t mine = c ? Median(times[v][static_cast<std::size_t>(*c)]) : Median(totals[v]);
        const std::uint64_t theirs = c ? Median(times[reference][static_cast<std::size_t>(*c)]) : Median(totals[reference]);
        return theirs == 0 ? 0.0 : static_cast<double>(mine) / static_cast<double>(theirs);
    };
    fmt::println("timings (median of {} passes), the ratio to the engine's code before the library:", passes);
    for (std::size_t v = 0; v < VARIANTS.size(); v++) {
        fmt::println("  {:<18} all {:.3f}, world point {:.3f}, world box {:.3f}, contents world {:.3f}", VARIANTS[v].name, ratio(v, std::nullopt),
                     ratio(v, Class::WORLD_POINT), ratio(v, Class::WORLD_BOX), ratio(v, Class::CONTENTS_WORLD));
    }
    return mismatches == 0 ? 0 : 3;
}

} // namespace

int main(int argc, char** argv)
{
    if (argc < 3) {
        fmt::println(stderr, "usage: collision_replay <map.bsp> <recording.trc> [passes]");
        fmt::println(stderr, "       collision_replay <map.bsp> <recording.trc> --oracle");
        fmt::println(stderr, "       collision_replay <map.bsp> <recording.trc> --differences");
        fmt::println(stderr, "       collision_replay <map.bsp> <recording.trc> --profile <samples.txt> [passes]");
        fmt::println(stderr, "       collision_replay <map.bsp> <recording.trc> --library-only [passes]");
        fmt::println(stderr, "       collision_replay <map.bsp> <recording.trc> --compare-builds [passes]");
        fmt::println(stderr, "       collision_replay <map.bsp> --random <calls> [seed] [passes]");
        fmt::println(stderr, "       collision_replay <map.bsp> --random <calls> <seed> --oracle");
        fmt::println(stderr, "       collision_replay <map.bsp> --debug-mesh");
        return 1;
    }
    const bool random = std::strcmp(argv[2], "--random") == 0;
    if (random && argc < 4) {
        fmt::println(stderr, "--random: how many calls?");
        return 1;
    }
    const bool profile = !random && argc > 4 && std::strcmp(argv[3], "--profile") == 0;
    // the library's passes alone, for an outside profiler (samply)
    const bool libraryOnly = !random && argc > 3 && std::strcmp(argv[3], "--library-only") == 0;
    // the hierarchy's traces against every primitive tested, then no timing
    const bool oracle = (argc > 3 && std::strcmp(argv[argc - 1], "--oracle") == 0);
    // every difference of the library listed with its cause, then no timing
    const bool differences = (argc > 3 && std::strcmp(argv[argc - 1], "--differences") == 0);
    // the ways of building the world's hierarchy timed against each other
    const bool compareBuilds = !random && argc > 3 && std::strcmp(argv[3], "--compare-builds") == 0;
    const int passesArg = random ? 5 : profile ? 5 : (libraryOnly || compareBuilds) ? 4 : 3;
    const int passes = argc > passesArg ? std::max(1, std::atoi(argv[passesArg])) : 5;

    // the map, by the library and by the reference
    const std::vector<char> file = ReadFile(argv[1]);
    collision::Loaded loaded = collision::ClipMap::Load(std::as_bytes(std::span(file)), {.kind = collision::MapKind::WORLD, .hierarchy = {}});
    for (const collision::Message& message : loaded.messages) {
        if (message.level != collision::MessageLevel::DEVELOPER) {
            fmt::println("library: {}", message.text);
        }
    }
    if (!loaded.map) {
        fmt::println(stderr, "{}: {}", argv[1], loaded.map.error());
        return 1;
    }

    // the debug drawing's polygons of the whole map, built as when r_debugSurface 1 is turned on: their count, their
    // memory and the time they take
    if (std::strcmp(argv[2], "--debug-mesh") == 0) {
        const auto start = std::chrono::steady_clock::now();
        const collision::DebugMesh mesh = collision::DebugMesh::Build(*loaded.map, std::as_bytes(std::span(file)));
        const std::chrono::duration<double, std::milli> took = std::chrono::steady_clock::now() - start;
        fmt::println("{}: {} faces, {} KB, built in {:.1f} ms", argv[1], mesh.NumFaces(), mesh.Bytes() / 1024, took.count());
        return 0;
    }

    Library library;
    library.world = &*loaded.map;
    int checksum = 0;
    CM_LoadMap(argv[1], false, &checksum);

    // the calls: recorded, or drawn at random over the map with the results of the reference
    std::vector<Record> records;
    if (random) {
        const auto calls = static_cast<std::size_t>(std::max(1, std::atoi(argv[3])));
        const std::uint64_t seed = argc > 4 ? std::strtoull(argv[4], nullptr, 10) : 1;
        records = RandomCalls(*loaded.map, calls, seed);
        Result out;
        for (Record& r : records) {
            out = Result{};
            RunReference(r, out);
            r.result = out.trace;
            if (r.kind == Kind::POINT_CONTENTS || r.kind == Kind::TRANSFORMED_CONTENTS) {
                r.result.contents = out.contents;
            }
        }
        fmt::println("{}: {} calls drawn at random (seed {})", argv[1], records.size(), seed);
    }
    else {
        const std::vector<char> recording = ReadFile(argv[2]);
        Header header;
        if (recording.size() < sizeof(header)) {
            fmt::println(stderr, "{}: not a recording", argv[2]);
            return 1;
        }
        std::memcpy(&header, recording.data(), sizeof(header));
        if (std::memcmp(header.magic.data(), "TRC1", 4) != 0) {
            fmt::println(stderr, "{}: not a recording", argv[2]);
            return 1;
        }
        records.resize((recording.size() - sizeof(header)) / sizeof(Record));
        std::memcpy(records.data(), std::next(recording.data(), sizeof(header)), records.size() * sizeof(Record));
        fmt::println("{}: {} calls recorded on {}", argv[2], records.size(), header.map.data());
    }
    std::vector<Class> classes;
    classes.reserve(records.size());
    for (const Record& r : records) {
        classes.push_back(ClassOf(r));
    }

    // every result compared with the recorded one, the library's and the reference's; each difference of the library
    // explained by the primitives' own results
    std::array<std::size_t, static_cast<std::size_t>(Class::COUNT)> counts{};
    std::array<std::size_t, static_cast<std::size_t>(Class::COUNT)> libraryDiffers{};
    std::array<std::size_t, static_cast<std::size_t>(Class::COUNT)> referenceDiffers{};
    std::array<std::array<std::size_t, static_cast<std::size_t>(Why::COUNT)>, static_cast<std::size_t>(Class::COUNT)> why{};
    std::size_t shown = 0;
    Result libraryOut;
    Result referenceOut;
    for (std::size_t i = 0; i < records.size(); i++) {
        const Record& r = records[i];
        const auto c = static_cast<std::size_t>(classes[i]);
        counts[c]++;
        library.Run(r, libraryOut);
        RunReference(r, referenceOut);
        if (!Same(r, libraryOut)) {
            libraryDiffers[c]++;
            const bool trace = r.kind == Kind::BOX_TRACE || r.kind == Kind::TRANSFORMED_TRACE;
            const Why w = trace && r.model != BOX_MODEL_HANDLE ? Explain(libraryOut.trace, r.result, library.EachPrimitive(r)) : Why::UNEXPLAINED;
            why[c][static_cast<std::size_t>(w)]++;
            if (differences || (w == Why::UNEXPLAINED && shown++ < 10)) {
                const trace_t& l = libraryOut.trace;
                const trace_t& e = r.result;
                fmt::println("{} at call {} ({}): fraction {} for {}, solid {}{} for {}{}, plane ({} {} {}) {} for ({} {} {}) {}, surface {:#x} for {:#x}, "
                             "contents {:#x} for {:#x}, from ({} {} {}) to ({} {} {})",
                             WHY_NAMES[static_cast<std::size_t>(w)], i, CLASS_NAMES[c], l.fraction, e.fraction, l.startsolid, l.allsolid, e.startsolid,
                             e.allsolid, l.plane.normal[0], l.plane.normal[1], l.plane.normal[2], l.plane.dist, e.plane.normal[0], e.plane.normal[1],
                             e.plane.normal[2], e.plane.dist, std::to_underlying(l.surfaceFlags), std::to_underlying(e.surfaceFlags),
                             std::to_underlying(trace ? l.contents : libraryOut.contents), std::to_underlying(e.contents), r.start[0], r.start[1], r.start[2],
                             r.end[0], r.end[1], r.end[2]);
            }
        }
        if (!Same(r, referenceOut)) {
            referenceDiffers[c]++;
        }
    }
    std::size_t totalLibrary = 0;
    std::size_t totalReference = 0;
    std::size_t unexplained = 0;
    for (std::size_t c = 0; c < counts.size(); c++) {
        std::string reasons;
        for (std::size_t w = 0; w < why[c].size(); w++) {
            if (why[c][w] != 0) {
                reasons += fmt::format(", {} {}", WHY_NAMES[w], why[c][w]);
            }
        }
        fmt::println("  {:<16} {:>9} calls, library differs {:>7}{}, reference differs {:>7}", CLASS_NAMES[c], counts[c], libraryDiffers[c], reasons,
                     referenceDiffers[c]);
        totalLibrary += libraryDiffers[c];
        totalReference += referenceDiffers[c];
        unexplained += why[c][static_cast<std::size_t>(Why::UNEXPLAINED)];
    }
    fmt::println("library: {} differences, {} unexplained; reference identical: {}", totalLibrary, unexplained, totalReference == 0 ? "yes" : "NO");
    if (differences) {
        return unexplained == 0 && totalReference == 0 ? 0 : 3;
    }

    // the world's traces against the oracle, every brush and patch tested without the hierarchy: the same bytes
    if (oracle) {
        std::size_t world = 0;
        std::size_t mismatches = 0;
        for (std::size_t i = 0; i < records.size(); i++) {
            const Record& r = records[i];
            if (r.kind != Kind::BOX_TRACE || r.model != 0) {
                continue;
            }
            world++;
            const collision::Sweep sweep{.start = r.start, .end = r.end, .mins = r.mins, .maxs = r.maxs, .mask = static_cast<contentsFlags_t>(r.mask)};
            trace_t hierarchy{};
            trace_t every{};
            library.world->Trace(hierarchy, 0, sweep);
            collision::Oracle::TraceEveryPrimitive(*library.world, every, sweep);
            if (std::memcmp(&hierarchy, &every, sizeof(trace_t)) != 0 && mismatches++ < 10) {
                fmt::println("oracle differs at call {}: fraction {} for {}", i, hierarchy.fraction, every.fraction);
            }
        }
        fmt::println("oracle: {} world traces, the hierarchy differs from every primitive tested in {}", world, mismatches);
        return unexplained == 0 && mismatches == 0 && totalReference == 0 ? 0 : 3;
    }

    if (profile) {
        return Profile(library, records, passes, argv[4]);
    }
    if (compareBuilds) {
        return CompareBuilds(file, records, classes, passes);
    }
    if (libraryOnly) {
        Result out;
        for (int pass = 0; pass < passes; pass++) {
            for (const Record& r : records) {
                library.Run(r, out);
            }
        }
        fmt::println("{} library passes", passes);
        return 0;
    }

    // the timings, the two in turn, pass after pass
    std::array<std::vector<std::uint64_t>, static_cast<std::size_t>(Class::COUNT)> libraryTimes;
    std::array<std::vector<std::uint64_t>, static_cast<std::size_t>(Class::COUNT)> referenceTimes;
    std::vector<std::uint64_t> libraryTotals;
    std::vector<std::uint64_t> referenceTotals;
    for (int pass = 0; pass < passes; pass++) {
        Times lt{};
        Times rt{};
        TimePass(records, classes, [&](const Record& r, Result& out) { library.Run(r, out); }, lt);
        TimePass(records, classes, RunReference, rt);
        std::uint64_t lsum = 0;
        std::uint64_t rsum = 0;
        for (std::size_t c = 0; c < lt.size(); c++) {
            libraryTimes[c].push_back(lt[c]);
            referenceTimes[c].push_back(rt[c]);
            lsum += lt[c];
            rsum += rt[c];
        }
        libraryTotals.push_back(lsum);
        referenceTotals.push_back(rsum);
    }
    fmt::println("timings (median of {} passes, the processor's ticks; library / reference):", passes);
    for (std::size_t c = 0; c < libraryTimes.size(); c++) {
        const std::uint64_t l = Median(libraryTimes[c]);
        const std::uint64_t r = Median(referenceTimes[c]);
        fmt::println("  {:<16} library {:>12}, reference {:>12}, ratio {:.3f}", CLASS_NAMES[c], l, r,
                     r == 0 ? 0.0 : static_cast<double>(l) / static_cast<double>(r));
    }
    const std::uint64_t l = Median(libraryTotals);
    const std::uint64_t r = Median(referenceTotals);
    fmt::println("  {:<16} library {:>12}, reference {:>12}, ratio {:.3f}", "all", l, r, r == 0 ? 0.0 : static_cast<double>(l) / static_cast<double>(r));
    return unexplained == 0 && totalReference == 0 ? 0 : 3;
}
