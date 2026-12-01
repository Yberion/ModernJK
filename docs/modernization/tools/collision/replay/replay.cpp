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

// replay.cpp -- every collision call of a recorded game made again, by the collision library (src/shared/collision,
// in double since plan step 24's part 3), by the library as it was at part 2's end, in floats (part2/), and by the
// engine's collision before it (reference/): part 2's results compared byte for byte with the recorded ones, each
// difference explained by the primitives' own results; the library's compared with part 2's, each difference classed
// and judged by the oracle of precision (precision.h, __float128) where the compiler has it; then the three timed, pass
// after pass in turn. The recordings are the prototype's (docs/modernization/tools/collision, TRC1: a header, then
// 132 bytes per call: the kind of call, its arguments, the trace_t it returned).
//
//     collision_replay <map.bsp> <recording.trc> [passes]
//
// The map's file is the one the recording was made on (extracted from the game's pk3); run on a quiet core
// (start /affinity on Windows, taskset on Linux) for the timings. The maps its misc_bsp entities place (their
// "bspmodel", in the maps' folder the map is in) are loaded after it, their models' handles after the world's, as the
// engine numbers them; the calls drawn at random trace them where the entities place them.

#include "part2/collision.h"
#include "part2/oracle.h"
#include "precision.h"

#include <shared/collision/collision.h>
#include <shared/collision/debug.h>
#include <shared/collision/oracle.h>
#include <shared/qcommon/q_libm.h>
#include <shared/qcommon/q_rand.h>

#include <fmt/format.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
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
int CM_LoadSubBSP(const char* name, bool clientload);

namespace {

// the temporary box's handle in the recordings and in the engine's code before the library
constexpr int BOX_MODEL_HANDLE = collision::MAX_SUBMODELS - 1;

// a map a misc_bsp entity places in the world: its file, where it is and its turn about the vertical, the only one
// misc_bsp gives; its models' handles from its model 0's, after the world's models and the sub-BSPs before it
struct PlacedMap {
    std::string path;
    collision::Vec3 origin{};
    float yaw = 0;
    int firstHandle = 0;
};

// the misc_bsp entities of a map's text, their maps' files in mapsFolder
[[nodiscard]] std::vector<PlacedMap> MiscBsps(std::string_view entities, const std::string& mapsFolder)
{
    std::vector<PlacedMap> placed;
    for (std::size_t open = entities.find('{'); open != std::string_view::npos; open = entities.find('{', open + 1)) {
        const std::size_t close = entities.find('}', open);
        if (close == std::string_view::npos) {
            break;
        }
        // the entity's quoted strings, a key then its value
        std::vector<std::string> quoted;
        for (std::size_t q = entities.find('"', open); q < close; q = entities.find('"', q + 1)) {
            const std::size_t end = entities.find('"', q + 1);
            if (end == std::string_view::npos || end > close) {
                break;
            }
            quoted.emplace_back(entities.substr(q + 1, end - q - 1));
            q = end;
        }
        const auto value = [&](std::string_view key) -> std::string {
            for (std::size_t k = 0; k + 1 < quoted.size(); k += 2) {
                if (quoted[k] == key) {
                    return quoted[k + 1];
                }
            }
            return {};
        };
        if (value("classname") == "misc_bsp" && !value("bspmodel").empty()) {
            PlacedMap map{.path = mapsFolder + value("bspmodel") + ".bsp", .origin = {}, .yaw = std::strtof(value("angle").c_str(), nullptr), .firstHandle = 0};
            std::string origin = value("origin");
            char* at = origin.data();
            for (float& coordinate : map.origin) {
                coordinate = std::strtof(at, &at);
            }
            placed.push_back(map);
        }
        open = close;
    }
    return placed;
}

// a point of a placed map's frame in the world: turned by its yaw, then moved to its origin
[[nodiscard]] collision::Vec3 InWorld(const PlacedMap& placed, const collision::Vec3& p) noexcept
{
    const float c = Q_cospif(placed.yaw / 180.0f);
    const float s = Q_sinpif(placed.yaw / 180.0f);
    return {placed.origin[0] + ((p[0] * c) - (p[1] * s)), placed.origin[1] + ((p[0] * s) + (p[1] * c)), placed.origin[2] + p[2]};
}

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
    SUB_BSP_WORLD, // a placed map's model 0, its architecture
    SUB_BSP_MODEL, // a placed map's brush models
    COUNT,
};
constexpr std::array<const char*, static_cast<std::size_t>(Class::COUNT)> CLASS_NAMES{"world point",   "world box",      "world position", "inline model",
                                                                                      "temp box",      "contents world", "contents model", "temp box model",
                                                                                      "sub-BSP world", "sub-BSP model"};

[[nodiscard]] bool IsSubBspClass(std::size_t c) noexcept
{
    return c == static_cast<std::size_t>(Class::SUB_BSP_WORLD) || c == static_cast<std::size_t>(Class::SUB_BSP_MODEL);
}

[[nodiscard]] bool IsZero(const collision::Vec3& v) noexcept
{
    return v[0] == 0 && v[1] == 0 && v[2] == 0;
}

// the placed map a handle is of, if any
[[nodiscard]] const PlacedMap* PlacedOf(int handle, int worldModels, const std::vector<PlacedMap>& placed) noexcept
{
    if (handle < worldModels || handle == BOX_MODEL_HANDLE) {
        return nullptr;
    }
    const PlacedMap* of = nullptr;
    for (const PlacedMap& p : placed) {
        if (handle >= p.firstHandle) {
            of = &p;
        }
    }
    return of;
}

[[nodiscard]] Class ClassOf(const Record& r, int worldModels, const std::vector<PlacedMap>& placed) noexcept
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
        if (const PlacedMap* p = PlacedOf(r.model, worldModels, placed)) {
            return r.model == p->firstHandle ? Class::SUB_BSP_WORLD : Class::SUB_BSP_MODEL;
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

// why part 2's trace differs from the recorded one (the engine's walk down the BSP tree, before the hierarchy), told by
// each brush's and patch's own result
enum class Why : std::uint8_t {
    TIE,             // primitives hit at the same nearest fraction with other results: the rule kept another
    START_IN_SOLID,  // the box starts in a primitive the walk did not reach once a hit at fraction 0 had ended it
    ALL_SOLID_PLANE, // all in solid: the walk kept the plane of a hit beyond fraction 0 it had tested first
    NEARER_HIT,      // a primitive hit nearer than the walk found
    PATCH_PLANE,     // a patch hit, its plane's type and sign bits now its own
    SUB_BSP_SHADER,  // a placed map's brush hit, its surface flags its own shader's, not the world's shader of the same number
    UNEXPLAINED,
    COUNT,
};
constexpr std::array<const char*, static_cast<std::size_t>(Why::COUNT)> WHY_NAMES{"tie",         "start in solid", "all solid plane", "nearer hit",
                                                                                  "patch plane", "sub-BSP shader", "UNEXPLAINED"};

// what a trace reports of what it hit
[[nodiscard]] bool SameHit(const trace_t& a, const trace_t& b) noexcept
{
    return std::memcmp(&a.plane, &b.plane, sizeof(cplane_t)) == 0 && a.surfaceFlags == b.surfaceFlags && a.contents == b.contents;
}

// the same against a recorded hit, whose plane's type and sign bits a patch left from an earlier hit; on a placed map, whatever its
// surface flags, which the engine's code before the library took from the world's shaders
[[nodiscard]] bool SameRecordedHit(const trace_t& a, const trace_t& recorded, bool subBsp) noexcept
{
    cplane_t plane = recorded.plane;
    plane.type = a.plane.type;
    plane.signbits = a.plane.signbits;
    return std::memcmp(&a.plane, &plane, sizeof(cplane_t)) == 0 && (subBsp || a.surfaceFlags == recorded.surfaceFlags) && a.contents == recorded.contents;
}

template <typename PrimitiveTrace>
[[nodiscard]] Why Explain(const trace_t& library, const trace_t& recorded, const std::vector<PrimitiveTrace>& each, bool subBsp) noexcept
{
    // the engine's code before the library took a placed map's brush's surface flags from the world's shaders
    if (subBsp && library.surfaceFlags != recorded.surfaceFlags) {
        trace_t own = recorded;
        own.surfaceFlags = library.surfaceFlags;
        if (std::memcmp(&own, &library, sizeof(trace_t)) == 0) {
            return Why::SUB_BSP_SHADER;
        }
    }
    if (library.startsolid != recorded.startsolid || library.allsolid != recorded.allsolid) {
        bool startSolid = false;
        bool allSolid = false;
        for (const PrimitiveTrace& one : each) {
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
        for (const PrimitiveTrace& one : each) {
            nearest = std::min(nearest, one.trace.fraction);
        }
        return library.allsolid != 0 || nearest == library.fraction ? Why::NEARER_HIT : Why::UNEXPLAINED;
    }
    // the same fraction and flags: what was hit differs
    if (library.allsolid != 0) {
        for (const PrimitiveTrace& one : each) {
            if (one.trace.fraction > 0.0f && one.trace.fraction < 1.0f && SameRecordedHit(one.trace, recorded, subBsp)) {
                return Why::ALL_SOLID_PLANE;
            }
        }
    }
    if (SameRecordedHit(library, recorded, subBsp)) {
        return Why::PATCH_PLANE;
    }
    bool recordedAmong = false;
    bool libraryAmong = false;
    for (const PrimitiveTrace& one : each) {
        if (one.trace.fraction == library.fraction) {
            recordedAmong = recordedAmong || SameRecordedHit(one.trace, recorded, subBsp);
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

// the library's types: today's, in double, and part 2's, in floats
struct Today {
    using ClipMap = collision::ClipMap;
    using BoxModel = collision::BoxModel;
    using Sweep = collision::Sweep;
    using Placement = collision::Placement;
    using Oracle = collision::Oracle;
};

struct Part2 {
    using ClipMap = collision_part2::ClipMap;
    using BoxModel = collision_part2::BoxModel;
    using Sweep = collision_part2::Sweep;
    using Placement = collision_part2::Placement;
    using Oracle = collision_part2::Oracle;
};

// a handle's map among the world (index 0) and the placed maps (from 1), and its model there: the world's models, then
// each placed map's
struct Handle {
    std::size_t map = 0;
    int model = 0;
};

[[nodiscard]] Handle Resolve(int handle, const std::vector<PlacedMap>& placed) noexcept
{
    Handle h{.map = 0, .model = handle};
    for (std::size_t k = 0; k < placed.size(); k++) {
        if (handle >= placed[k].firstHandle) {
            h = {.map = k + 1, .model = handle - placed[k].firstHandle};
        }
    }
    return h;
}

// a library through the engine's handles: the world's models, the placed maps', then the temporary box
template <typename Api> struct LibraryOf {
    using Sweep = typename Api::Sweep;
    using Placement = typename Api::Placement;

    typename Api::ClipMap* world = nullptr;
    std::vector<typename Api::ClipMap*> placedMaps; // each PlacedMap's
    const std::vector<PlacedMap>* placed = nullptr; // not null when placedMaps is not empty
    typename Api::BoxModel box;

    [[nodiscard]] std::pair<typename Api::ClipMap*, int> MapOf(int handle) const noexcept
    {
        if (placedMaps.empty()) {
            return {world, handle};
        }
        const Handle h = Resolve(handle, *placed);
        return {h.map == 0 ? world : placedMaps[h.map - 1], h.model};
    }

    // what each call gets, as the engine part gives it: a sweep for a trace, a point for the contents
    void Run(const Record& r, Result& out)
    {
        const bool isBox = r.model == BOX_MODEL_HANDLE;
        const auto [map, model] = MapOf(r.model);
        switch (r.kind) {
        case Kind::BOX_TRACE: {
            const Sweep sweep{.start = r.start, .end = r.end, .mins = r.mins, .maxs = r.maxs, .mask = static_cast<contentsFlags_t>(r.mask)};
            isBox ? this->box.Trace(out.trace, sweep) : map->Trace(out.trace, model, sweep);
            break;
        }
        case Kind::TRANSFORMED_TRACE: {
            const Sweep sweep{.start = r.start, .end = r.end, .mins = r.mins, .maxs = r.maxs, .mask = static_cast<contentsFlags_t>(r.mask)};
            const Placement placement{.origin = r.origin, .angles = r.angles};
            isBox ? this->box.TransformedTrace(out.trace, sweep, placement) : map->TransformedTrace(out.trace, model, sweep, placement);
            break;
        }
        case Kind::POINT_CONTENTS:
            out.contents = isBox ? this->box.PointContents(r.start) : map->PointContents(r.start, model);
            break;
        case Kind::TRANSFORMED_CONTENTS: {
            const Placement placement{.origin = r.origin, .angles = r.angles};
            out.contents = isBox ? this->box.TransformedPointContents(r.start, placement) : map->TransformedPointContents(r.start, model, placement);
            break;
        }
        case Kind::TEMP_BOX:
            this->box.SetBounds(r.mins, r.maxs);
            break;
        }
    }

    // each brush's and patch's own result for a trace of the world, of a placed map or of a brush model
    [[nodiscard]] auto EachPrimitive(const Record& r) const
    {
        const auto [map, model] = MapOf(r.model);
        const Sweep sweep{.start = r.start, .end = r.end, .mins = r.mins, .maxs = r.maxs, .mask = static_cast<contentsFlags_t>(r.mask)};
        if (r.kind == Kind::TRANSFORMED_TRACE) {
            return Api::Oracle::EachPrimitive(*map, model, sweep, Placement{.origin = r.origin, .angles = r.angles});
        }
        return Api::Oracle::EachPrimitive(*map, model, sweep, std::nullopt);
    }
};

using Library = LibraryOf<Today>;
using Part2Library = LibraryOf<Part2>;

// how the library's double result differs from part 2's float one
enum class Change : std::uint8_t {
    ROUNDING, // the same flags and the same hit: another fraction or end position
    FACE,     // the same flags, both hit: another plane, surface or contents
    HIT,      // one goes the whole way, the other stops
    SOLID,    // startsolid or allsolid
    CONTENTS, // the contents of a point
    COUNT,
};
constexpr std::array<const char*, static_cast<std::size_t>(Change::COUNT)> CHANGE_NAMES{"another fraction", "another face", "hit or not", "start in solid",
                                                                                        "contents"};

// how far a trace's end is from the oracle's, along the move, in the game's units
[[nodiscard]] double MoveError(const Record& r, const trace_t& trace, const trace_t& oracle) noexcept
{
    double length = 0;
    for (std::size_t i = 0; i < 3; i++) {
        const double d = static_cast<double>(r.end[i]) - static_cast<double>(r.start[i]);
        length += d * d;
    }
    return collision::detail::RealMath<double>::Sqrt(length) *
           collision::detail::RealMath<double>::Abs(static_cast<double>(trace.fraction) - static_cast<double>(oracle.fraction));
}

// the errors of part 2's floats and of the library's doubles against the oracle, over the traces whose two results
// differ: counted from 10^-6 units by powers of 100, and the largest with its call
struct Errors {
    std::array<std::size_t, 4> atLeast{}; // 10^-6, 10^-4, 10^-2, 1 unit
    double largest = 0;
    std::size_t largestCall = 0;

    void Add(double error, std::size_t call) noexcept
    {
        double bound = 1e-6;
        for (std::size_t& n : atLeast) {
            if (error >= bound) {
                n++;
            }
            bound *= 100;
        }
        if (error > largest) {
            largest = error;
            largestCall = call;
        }
    }
};

[[nodiscard]] bool IsContents(const Record& r) noexcept
{
    return r.kind == Kind::POINT_CONTENTS || r.kind == Kind::TRANSFORMED_CONTENTS;
}

[[nodiscard]] bool SameResult(const Record& r, const Result& a, const Result& b) noexcept
{
    if (r.kind == Kind::TEMP_BOX) {
        return true;
    }
    return IsContents(r) ? a.contents == b.contents : std::memcmp(&a.trace, &b.trace, sizeof(trace_t)) == 0;
}

[[nodiscard]] Change ChangeOf(const Record& r, const trace_t& library, const trace_t& part2) noexcept
{
    if (IsContents(r)) {
        return Change::CONTENTS;
    }
    if (library.startsolid != part2.startsolid || library.allsolid != part2.allsolid) {
        return Change::SOLID;
    }
    if ((library.fraction == 1.0f) != (part2.fraction == 1.0f)) {
        return Change::HIT;
    }
    if (library.fraction < 1.0f && !SameHit(library, part2)) {
        return Change::FACE;
    }
    return Change::ROUNDING;
}

// whether a patch gives the trace's nearest fraction, among each primitive's own results
template <typename PrimitiveTrace> [[nodiscard]] bool PatchAtNearest(const trace_t& trace, const std::vector<PrimitiveTrace>& each) noexcept
{
    for (const PrimitiveTrace& one : each) {
        if (one.primitive.kind == decltype(one.primitive)::Kind::PATCH && one.trace.fraction == trace.fraction && trace.fraction < 1.0f) {
            return true;
        }
    }
    return false;
}

// which of the two results the oracle of precision gives
enum class Verdict : std::uint8_t {
    DOUBLE,  // the library's
    FLOAT,   // part 2's
    NEITHER, // another one
    COUNT,
};
constexpr std::array<const char*, static_cast<std::size_t>(Verdict::COUNT)> VERDICT_NAMES{"double", "float", "neither"};

// the oracle of precision through the engine's handles, the library's temporary box: oracles[0] the world's, then each
// placed map's
void RunPrecision(const std::vector<std::unique_ptr<precision::Oracle>>& oracles, const std::vector<PlacedMap>& placed, const Library& library, const Record& r,
                  Result& out)
{
    const bool isBox = r.model == BOX_MODEL_HANDLE;
    const Handle h = Resolve(r.model, placed);
    const precision::Oracle& oracle = *oracles[h.map];
    const collision::Sweep sweep{.start = r.start, .end = r.end, .mins = r.mins, .maxs = r.maxs, .mask = static_cast<contentsFlags_t>(r.mask)};
    const collision::Placement placement{.origin = r.origin, .angles = r.angles};
    switch (r.kind) {
    case Kind::BOX_TRACE:
        isBox ? precision::Oracle::BoxTrace(library.box, out.trace, sweep) : oracle.Trace(out.trace, h.model, sweep);
        break;
    case Kind::TRANSFORMED_TRACE:
        isBox ? precision::Oracle::BoxTransformedTrace(library.box, out.trace, sweep, placement)
              : oracle.TransformedTrace(out.trace, h.model, sweep, placement);
        break;
    case Kind::POINT_CONTENTS:
        out.contents = isBox ? precision::Oracle::BoxTransformedPointContents(library.box, r.start, {}) : oracle.PointContents(r.start, h.model);
        break;
    case Kind::TRANSFORMED_CONTENTS:
        out.contents = isBox ? precision::Oracle::BoxTransformedPointContents(library.box, r.start, placement)
                             : oracle.TransformedPointContents(r.start, h.model, placement);
        break;
    case Kind::TEMP_BOX:
        break;
    }
}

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

// a call on a placed map's model where its misc_bsp entity places it: its architecture (model 0) more often than its
// brush models, traced placed and turned (a box moving or at rest), its contents, or traced in its own frame
[[nodiscard]] Record PlacedCall(Random& random, const PlacedMap& placed, const collision::ClipMap& map) noexcept
{
    const int model = map.NumModels() < 2 || random.Unit() < 0.6f ? 0 : 1 + static_cast<int>(random.Below(static_cast<std::size_t>(map.NumModels() - 1)));
    collision::Bounds b = map.ModelBounds(model);
    for (std::size_t i = 0; i < 3; i++) {
        b.mins[i] -= 64;
        b.maxs[i] += 64;
    }
    const float which = random.Unit();
    const Kind kind = which < 0.8f ? Kind::TRANSFORMED_TRACE : which < 0.9f ? Kind::TRANSFORMED_CONTENTS : Kind::BOX_TRACE;
    Record r = RandomRecord(random, kind, placed.firstHandle + model);
    const collision::Vec3 local = random.In(b);
    const collision::Vec3 move = random.Move(model == 0 && which < 0.4f ? 2048.0f : 256.0f);
    const bool still = which >= 0.7f && which < 0.8f;
    const collision::Vec3 end{local[0] + move[0], local[1] + move[1], local[2] + move[2]};
    if (kind == Kind::BOX_TRACE) {
        r.start = local;
        r.end = end;
        return r;
    }
    r.origin = placed.origin;
    r.angles = {0, placed.yaw, 0};
    r.start = InWorld(placed, local);
    r.end = still ? r.start : InWorld(placed, end);
    return r;
}

// calls over the whole map: the world's traces (points, boxes, positions), its contents, its brush models placed and
// turned, the temporary box; and the maps misc_bsp places, where it places them, in 3 calls of 10
[[nodiscard]] std::vector<Record> RandomCalls(const collision::ClipMap& map, std::size_t calls, std::uint64_t seed, const std::vector<PlacedMap>& placed,
                                              const std::vector<collision::ClipMap*>& placedMaps)
{
    Random random(seed);
    const collision::Bounds world = map.ModelBounds(0);
    const int models = map.NumModels();
    std::vector<Record> records;
    records.reserve(calls + 3);
    while (records.size() < calls) {
        // a map with no misc_bsp draws no number more: its calls are those of before
        if (!placed.empty() && random.Unit() < 0.3f) {
            const std::size_t k = random.Below(placed.size());
            records.push_back(PlacedCall(random, placed[k], *placedMaps[k]));
            continue;
        }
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
        fmt::println(stderr, "       collision_replay <map.bsp> <recording.trc> --call <index>");
        fmt::println(stderr, "       collision_replay <map.bsp> --random <calls> [seed] [passes]");
        fmt::println(stderr, "       collision_replay <map.bsp> --random <calls> <seed> --oracle");
        fmt::println(stderr, "       collision_replay <map.bsp> --debug-mesh");
        fmt::println(stderr, "       collision_replay <map.bsp> --patches");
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

    // the points of whole coordinates on the axial planes of the BSP tree's nodes, inside the map, where the renderer's
    // leaf of a view before plan step 24's part 3 (R_PointInLeaf: on a plane, behind it) and the collision's
    // (CM_PointLeafnum: in front of it) differ, with their clusters
    if (std::strcmp(argv[2], "--node-planes") == 0) {
        const collision::detail::Geometry& g = collision::Oracle::GeometryOf(*loaded.map);
        const auto leafOf = [&](const collision::Vec3& p, bool onPlaneInFront) {
            int num = 0;
            while (num >= 0) {
                const collision::detail::Node& node = g.nodes[static_cast<std::size_t>(num)];
                const double d = collision::detail::Dot<double>(node.plane.normal, p) - static_cast<double>(node.plane.dist);
                const bool front = onPlaneInFront ? !(d < 0) : d > 0;
                num = front ? node.children[0] : node.children[1];
            }
            return -1 - num;
        };
        const collision::Bounds world = loaded.map->ModelBounds(0);
        std::size_t onPlane = 0;
        std::size_t differ = 0;
        for (const collision::detail::Node& node : g.nodes) {
            if (node.plane.type >= planeType_t::PLANE_NON_AXIAL) {
                continue;
            }
            const auto axis = static_cast<std::size_t>(PlaneAxis(node.plane.type));
            const std::size_t u = (axis + 1) % 3;
            const std::size_t v = (axis + 2) % 3;
            for (float a = std::ceil(world.mins[u]); a <= world.maxs[u]; a += 64) {
                for (float b = std::ceil(world.mins[v]); b <= world.maxs[v]; b += 64) {
                    collision::Vec3 p{};
                    p[axis] = node.plane.dist;
                    p[u] = a;
                    p[v] = b;
                    const int leaf = leafOf(p, true);
                    const int cluster = g.leafs[static_cast<std::size_t>(leaf)].cluster;
                    if (cluster < 0 || p[axis] != std::round(p[axis])) {
                        continue;
                    }
                    onPlane++;
                    const int other = g.leafs[static_cast<std::size_t>(leafOf(p, false))].cluster;
                    if (other != cluster && other >= 0) {
                        if (differ++ < 5) {
                            fmt::println("({} {} {}): the collision's cluster {}, the renderer's former {}", p[0], p[1], p[2], cluster, other);
                        }
                    }
                }
            }
        }
        fmt::println("{} points on axial node planes in a cluster, every 64 units; {} with another cluster by the renderer's former rule", onPlane, differ);
        return 0;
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
    collision_part2::Loaded loadedPart2 =
        collision_part2::ClipMap::Load(std::as_bytes(std::span(file)), {.kind = collision_part2::MapKind::WORLD, .hierarchy = {}});
    if (!loadedPart2.map) {
        fmt::println(stderr, "{}: part 2: {}", argv[1], loadedPart2.map.error());
        return 1;
    }
    Part2Library part2;
    part2.world = &*loadedPart2.map;

    // the maps the world's misc_bsp entities place, from the maps' folder the world's file is in; their models'
    // handles after the world's, by the library, part 2 and below by the engine's code before the library
    std::string worldPath(argv[1]);
    std::ranges::replace(worldPath, '\\', '/');
    const std::size_t mapsAt = worldPath.rfind("maps/");
    std::vector<PlacedMap> placed = MiscBsps(loaded.map->EntityString(), mapsAt == std::string::npos ? std::string() : worldPath.substr(0, mapsAt + 5));
    std::vector<std::vector<char>> placedFiles;
    std::vector<collision::ClipMap> placedLibrary;
    std::vector<collision_part2::ClipMap> placedPart2;
    placedFiles.reserve(placed.size());
    placedLibrary.reserve(placed.size());
    placedPart2.reserve(placed.size());
    int handles = loaded.map->NumModels();
    for (PlacedMap& p : placed) {
        placedFiles.push_back(ReadFile(p.path.c_str()));
        const std::span<const std::byte> bytes = std::as_bytes(std::span(placedFiles.back()));
        collision::Loaded sub = collision::ClipMap::Load(bytes, {.kind = collision::MapKind::SUB_BSP, .hierarchy = {}});
        collision_part2::Loaded subPart2 = collision_part2::ClipMap::Load(bytes, {.kind = collision_part2::MapKind::SUB_BSP, .hierarchy = {}});
        if (!sub.map || !subPart2.map) {
            fmt::println(stderr, "{}: {}", p.path, sub.map ? subPart2.map.error() : sub.map.error());
            return 1;
        }
        p.firstHandle = handles;
        handles += sub.map->NumModels();
        fmt::println("misc_bsp: {} at ({} {} {}) turned {}, {} models from handle {}", p.path, p.origin[0], p.origin[1], p.origin[2], p.yaw,
                     sub.map->NumModels(), p.firstHandle);
        placedLibrary.push_back(std::move(*sub.map));
        placedPart2.push_back(std::move(*subPart2.map));
    }
    for (std::size_t k = 0; k < placed.size(); k++) {
        library.placedMaps.push_back(&placedLibrary[k]);
        part2.placedMaps.push_back(&placedPart2[k]);
    }
    library.placed = &placed;
    part2.placed = &placed;

    // the patches' planes and facets: part 2's, in floats with OpenJK's epsilons of the planes' merge; the library's, in
    // double with id's; the oracle of precision's, in __float128 with id's: in all, and the most of one patch
    if (std::strcmp(argv[2], "--patches") == 0) {
        struct Sizes {
            std::size_t patches = 0;
            std::size_t planes = 0;
            std::size_t facets = 0;
            std::size_t mostPlanes = 0;
        };
        const auto add = [](Sizes& s, std::size_t planes, std::size_t facets) {
            s.patches++;
            s.planes += planes;
            s.facets += facets;
            s.mostPlanes = std::max(s.mostPlanes, planes);
        };
        Sizes floats;
        Sizes doubles;
        Sizes quads;
        for (const auto& patch : collision_part2::Oracle::GeometryOf(*loadedPart2.map).patches) {
            add(floats, patch.collide.planes.size(), patch.collide.facets.size());
        }
        int mostBorders = 0; // of a facet, in double
        for (const auto& pc : collision::Oracle::GeometryOf(*loaded.map).patchCollides) {
            add(doubles, pc.planes.size(), pc.facets.size());
            for (const collision::detail::Facet& facet : pc.facets) {
                mostBorders = std::max(mostBorders, facet.numBorders);
            }
        }
        const std::unique_ptr<precision::Oracle> quad = precision::Oracle::Make(*loaded.map, std::as_bytes(std::span(file)));
        if (quad) {
            for (const precision::Oracle::PatchSize& size : quad->PatchSizes()) {
                add(quads, size.planes, size.facets);
            }
        }
        fmt::println("{}: {} patches; planes {} (at most {}), facets {} in floats; planes {} (at most {}), facets {} in double; planes {} (at most {}), "
                     "facets {} in __float128; at most {} borders of a facet in double, of {}",
                     argv[1], doubles.patches, floats.planes, floats.mostPlanes, floats.facets, doubles.planes, doubles.mostPlanes, doubles.facets,
                     quads.planes, quads.mostPlanes, quads.facets, mostBorders, collision::detail::MAX_FACET_BORDERS);
        return 0;
    }

    int checksum = 0;
    CM_LoadMap(argv[1], false, &checksum);
    for (const PlacedMap& p : placed) {
        if (CM_LoadSubBSP(p.path.c_str(), false) != p.firstHandle) {
            fmt::println(stderr, "{}: the engine's code before the library numbers its models otherwise", p.path);
            return 1;
        }
    }

    // the calls: recorded, or drawn at random over the map with the results of the reference
    std::vector<Record> records;
    if (random) {
        const auto calls = static_cast<std::size_t>(std::max(1, std::atoi(argv[3])));
        const std::uint64_t seed = argc > 4 ? std::strtoull(argv[4], nullptr, 10) : 1;
        records = RandomCalls(*loaded.map, calls, seed, placed, library.placedMaps);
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
    // one recorded call's primitives, in double and in __float128
    if (argc > 4 && std::strcmp(argv[3], "--call") == 0) {
        const auto index = static_cast<std::size_t>(std::strtoull(argv[4], nullptr, 10));
        const std::unique_ptr<precision::Oracle> quad = precision::Oracle::Make(*loaded.map, std::as_bytes(std::span(file)));
        if (index >= records.size() || !quad) {
            return 1;
        }
        const Record& r = records[index];
        fmt::println("call {}: model {}, mask {:#x}, from ({} {} {}) to ({} {} {}), box ({} {} {}) ({} {} {})", index, r.model, r.mask, r.start[0], r.start[1],
                     r.start[2], r.end[0], r.end[1], r.end[2], r.mins[0], r.mins[1], r.mins[2], r.maxs[0], r.maxs[1], r.maxs[2]);
        quad->Describe({.start = r.start, .end = r.end, .mins = r.mins, .maxs = r.maxs, .mask = static_cast<contentsFlags_t>(r.mask)});
        return 0;
    }

    std::vector<Class> classes;
    classes.reserve(records.size());
    for (const Record& r : records) {
        classes.push_back(ClassOf(r, loaded.map->NumModels(), placed));
    }

    // the library's passes alone, before any comparison, for an outside profiler (perf, samply)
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

    // every result compared with the recorded one, part 2's and the reference's, each difference of part 2 explained by
    // the primitives' own results; the library's compared with part 2's, each difference classed and judged by the
    // oracle of precision
    std::vector<std::unique_ptr<precision::Oracle>> oracles;
    oracles.push_back(precision::Oracle::Make(*loaded.map, std::as_bytes(std::span(file))));
    for (std::size_t k = 0; k < placed.size(); k++) {
        oracles.push_back(precision::Oracle::Make(placedLibrary[k], std::as_bytes(std::span(placedFiles[k]))));
    }
    const bool precisionOracle = std::ranges::all_of(oracles, [](const auto& o) { return o != nullptr; });
    fmt::println("the oracle of precision: {}", precisionOracle ? "__float128" : "none in this build");
    constexpr auto CLASSES = static_cast<std::size_t>(Class::COUNT);
    constexpr auto CHANGES = static_cast<std::size_t>(Change::COUNT);
    constexpr auto VERDICTS = static_cast<std::size_t>(Verdict::COUNT);
    std::array<std::size_t, CLASSES> counts{};
    std::array<std::size_t, CLASSES> part2Differs{};
    std::array<std::size_t, CLASSES> libraryDiffers{};
    std::array<std::size_t, CLASSES> referenceDiffers{};
    std::array<std::array<std::size_t, static_cast<std::size_t>(Why::COUNT)>, CLASSES> why{};
    std::array<std::array<std::size_t, CHANGES>, CLASSES> changes{};
    std::array<std::array<std::size_t, CHANGES>, CLASSES> patchChanges{};
    std::array<std::array<std::size_t, VERDICTS>, CHANGES> verdicts{};
    Errors floatErrors;
    Errors doubleErrors;
    std::size_t shown = 0;
    Result libraryOut;
    Result part2Out;
    Result referenceOut;
    Result precisionOut;
    for (std::size_t i = 0; i < records.size(); i++) {
        const Record& r = records[i];
        const auto c = static_cast<std::size_t>(classes[i]);
        counts[c]++;
        library.Run(r, libraryOut);
        part2.Run(r, part2Out);
        RunReference(r, referenceOut);
        const bool trace = r.kind == Kind::BOX_TRACE || r.kind == Kind::TRANSFORMED_TRACE;
        if (!Same(r, part2Out)) {
            part2Differs[c]++;
            const bool subBsp = PlacedOf(r.model, loaded.map->NumModels(), placed) != nullptr;
            const Why w = trace && r.model != BOX_MODEL_HANDLE ? Explain(part2Out.trace, r.result, part2.EachPrimitive(r), subBsp) : Why::UNEXPLAINED;
            why[c][static_cast<std::size_t>(w)]++;
            if (w == Why::UNEXPLAINED && shown++ < 10) {
                const trace_t& p = part2Out.trace;
                const trace_t& e = r.result;
                fmt::println(
                    "part 2 differs, unexplained, at call {} ({}): fraction {} for {}, solid {}{} for {}{}, contents {:#x} for {:#x}, surface {:#x} for "
                    "{:#x}, plane ({} {} {}) {} for ({} {} {}) {}",
                    i, CLASS_NAMES[c], p.fraction, e.fraction, p.startsolid, p.allsolid, e.startsolid, e.allsolid, std::to_underlying(p.contents),
                    std::to_underlying(e.contents), std::to_underlying(p.surfaceFlags), std::to_underlying(e.surfaceFlags), p.plane.normal[0],
                    p.plane.normal[1], p.plane.normal[2], p.plane.dist, e.plane.normal[0], e.plane.normal[1], e.plane.normal[2], e.plane.dist);
            }
        }
        if (!SameResult(r, libraryOut, part2Out)) {
            libraryDiffers[c]++;
            const Change change = ChangeOf(r, libraryOut.trace, part2Out.trace);
            changes[c][static_cast<std::size_t>(change)]++;
            // a patch looked for past the other fractions only: each primitive tested again, twice
            const bool patch = trace && r.model != BOX_MODEL_HANDLE && change != Change::ROUNDING &&
                               (PatchAtNearest(libraryOut.trace, library.EachPrimitive(r)) || PatchAtNearest(part2Out.trace, part2.EachPrimitive(r)));
            if (patch) {
                patchChanges[c][static_cast<std::size_t>(change)]++;
            }
            std::optional<Verdict> verdict;
            if (precisionOracle) {
                precisionOut = Result{};
                RunPrecision(oracles, placed, library, r, precisionOut);
                verdict = SameResult(r, precisionOut, libraryOut) ? Verdict::DOUBLE : SameResult(r, precisionOut, part2Out) ? Verdict::FLOAT : Verdict::NEITHER;
                verdicts[static_cast<std::size_t>(change)][static_cast<std::size_t>(*verdict)]++;
                if (trace) {
                    floatErrors.Add(MoveError(r, part2Out.trace, precisionOut.trace), i);
                    doubleErrors.Add(MoveError(r, libraryOut.trace, precisionOut.trace), i);
                }
            }
            if (differences) {
                const trace_t& l = libraryOut.trace;
                const trace_t& f = part2Out.trace;
                const trace_t& q = precisionOut.trace;
                fmt::println("{}{} at call {} ({}), {}: fraction {} for {} ({}), solid {}{} for {}{}, plane ({} {} {}) {} for ({} {} {}) {}, "
                             "contents {:#x} for {:#x}, endpos ({} {} {}) for ({} {} {}), from ({} {} {}) to ({} {} {})",
                             CHANGE_NAMES[static_cast<std::size_t>(change)], patch ? ", a patch" : "", i, CLASS_NAMES[c],
                             verdict ? VERDICT_NAMES[static_cast<std::size_t>(*verdict)] : "not judged", l.fraction, f.fraction, q.fraction, l.startsolid,
                             l.allsolid, f.startsolid, f.allsolid, l.plane.normal[0], l.plane.normal[1], l.plane.normal[2], l.plane.dist, f.plane.normal[0],
                             f.plane.normal[1], f.plane.normal[2], f.plane.dist, std::to_underlying(trace ? l.contents : libraryOut.contents),
                             std::to_underlying(trace ? f.contents : part2Out.contents), l.endpos[0], l.endpos[1], l.endpos[2], f.endpos[0], f.endpos[1],
                             f.endpos[2], r.start[0], r.start[1], r.start[2], r.end[0], r.end[1], r.end[2]);
            }
        }
        if (!Same(r, referenceOut)) {
            referenceDiffers[c]++;
        }
    }
    std::size_t totalPart2 = 0;
    std::size_t totalLibrary = 0;
    std::size_t totalReference = 0;
    std::size_t unexplained = 0;
    for (std::size_t c = 0; c < counts.size(); c++) {
        if (placed.empty() && IsSubBspClass(c)) {
            continue; // a map with no misc_bsp: the lines of before
        }
        std::string reasons;
        for (std::size_t w = 0; w < why[c].size(); w++) {
            if (why[c][w] != 0) {
                reasons += fmt::format(", {} {}", WHY_NAMES[w], why[c][w]);
            }
        }
        std::string kinds;
        for (std::size_t k = 0; k < CHANGES; k++) {
            if (changes[c][k] != 0) {
                kinds += fmt::format(", {} {} ({} a patch)", CHANGE_NAMES[k], changes[c][k], patchChanges[c][k]);
            }
        }
        fmt::println("  {:<16} {:>9} calls, part 2 differs {:>7}{}; the library differs from part 2 {:>7}{}; reference differs {:>7}", CLASS_NAMES[c],
                     counts[c], part2Differs[c], reasons, libraryDiffers[c], kinds, referenceDiffers[c]);
        totalPart2 += part2Differs[c];
        totalLibrary += libraryDiffers[c];
        totalReference += referenceDiffers[c];
        unexplained += why[c][static_cast<std::size_t>(Why::UNEXPLAINED)];
    }
    if (precisionOracle) {
        for (std::size_t k = 0; k < CHANGES; k++) {
            const auto& v = verdicts[k];
            if (v[0] + v[1] + v[2] != 0) {
                fmt::println("  the oracle of precision on \"{}\": double {}, float {}, neither {}", CHANGE_NAMES[k], v[0], v[1], v[2]);
            }
        }
        for (const auto& [name, e] : {std::pair{"part 2's floats", &floatErrors}, std::pair{"the library's doubles", &doubleErrors}}) {
            fmt::println("  {} against the oracle, along the move: {} traces off by 10^-6 units or more, {} by 10^-4, {} by 10^-2, {} by 1; at most {:.3g} "
                         "units (call {})",
                         name, e->atLeast[0], e->atLeast[1], e->atLeast[2], e->atLeast[3], e->largest, e->largestCall);
        }
    }
    fmt::println("part 2: {} differences, {} unexplained; the library: {} differences from part 2; reference identical: {}", totalPart2, unexplained,
                 totalLibrary, totalReference == 0 ? "yes" : "NO");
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

        // the placed maps' architecture, in their own frame or placed and turned, through their own hierarchy
        if (!placed.empty()) {
            std::size_t placedTraces = 0;
            std::size_t placedMismatches = 0;
            for (std::size_t i = 0; i < records.size(); i++) {
                const Record& r = records[i];
                if (classes[i] != Class::SUB_BSP_WORLD) {
                    continue;
                }
                placedTraces++;
                const collision::ClipMap& map = *library.placedMaps[Resolve(r.model, placed).map - 1];
                const collision::Sweep sweep{.start = r.start, .end = r.end, .mins = r.mins, .maxs = r.maxs, .mask = static_cast<contentsFlags_t>(r.mask)};
                const collision::Placement placement{.origin = r.origin, .angles = r.angles};
                trace_t hierarchy{};
                trace_t every{};
                if (r.kind == Kind::TRANSFORMED_TRACE) {
                    map.TransformedTrace(hierarchy, 0, sweep, placement);
                    collision::Oracle::TraceEveryPrimitive(map, every, sweep, placement);
                }
                else {
                    map.Trace(hierarchy, 0, sweep);
                    collision::Oracle::TraceEveryPrimitive(map, every, sweep);
                }
                if (std::memcmp(&hierarchy, &every, sizeof(trace_t)) != 0 && placedMismatches++ < 10) {
                    fmt::println("oracle differs at call {} (sub-BSP world): fraction {} for {}", i, hierarchy.fraction, every.fraction);
                }
            }
            fmt::println("oracle: {} sub-BSP world traces, the hierarchy differs from every primitive tested in {}", placedTraces, placedMismatches);
            mismatches += placedMismatches;
        }
        return unexplained == 0 && mismatches == 0 && totalReference == 0 ? 0 : 3;
    }

    if (profile) {
        return Profile(library, records, passes, argv[4]);
    }
    if (compareBuilds) {
        return CompareBuilds(file, records, classes, passes);
    }

    // the timings, the three in turn, pass after pass
    std::array<std::array<std::vector<std::uint64_t>, static_cast<std::size_t>(Class::COUNT)>, 3> times;
    std::array<std::vector<std::uint64_t>, 3> totals;
    for (int pass = 0; pass < passes; pass++) {
        for (std::size_t v = 0; v < 3; v++) {
            Times t{};
            if (v == 0) {
                TimePass(records, classes, [&](const Record& r, Result& out) { library.Run(r, out); }, t);
            }
            else if (v == 1) {
                TimePass(records, classes, [&](const Record& r, Result& out) { part2.Run(r, out); }, t);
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
    const auto ratio = [](std::uint64_t a, std::uint64_t b) { return b == 0 ? 0.0 : static_cast<double>(a) / static_cast<double>(b); };
    fmt::println("timings (median of {} passes, the processor's ticks; the ratios to the reference, and the library's to part 2's):", passes);
    for (std::size_t c = 0; c < static_cast<std::size_t>(Class::COUNT); c++) {
        if (placed.empty() && IsSubBspClass(c)) {
            continue;
        }
        const std::uint64_t l = Median(times[0][c]);
        const std::uint64_t p = Median(times[1][c]);
        const std::uint64_t e = Median(times[2][c]);
        fmt::println("  {:<16} library {:>12}, part 2 {:>12}, reference {:>12}, ratio {:.3f}, part 2 {:.3f}, library / part 2 {:.3f}", CLASS_NAMES[c], l, p, e,
                     ratio(l, e), ratio(p, e), ratio(l, p));
    }
    const std::uint64_t l = Median(totals[0]);
    const std::uint64_t p = Median(totals[1]);
    const std::uint64_t e = Median(totals[2]);
    fmt::println("  {:<16} library {:>12}, part 2 {:>12}, reference {:>12}, ratio {:.3f}, part 2 {:.3f}, library / part 2 {:.3f}", "all", l, p, e, ratio(l, e),
                 ratio(p, e), ratio(l, p));
    return unexplained == 0 && totalReference == 0 ? 0 : 3;
}
