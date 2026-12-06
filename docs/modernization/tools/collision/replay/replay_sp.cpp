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

// replay_sp.cpp -- the single player's collision before the library (reference_sp/, its files as they were, built with
// the single player's headers) made to replay calls: a recording of the single player's engine (tmptrace_sp.inc in the
// worktree that holds the original engine), each call made again and compared byte for byte with the recorded result,
// which proves that the reference in this process computes what the engine computed; or calls drawn at random over a
// map (calls.h), their results written as a recording of the single player (version 2, Jedi Outcast's 3), which
// collision_replay compares with the multiplayer's collision before the library and the library's parts. Built for
// Jedi Academy (collision_replay_sp) and for Jedi Outcast (collision_replay_jo, its swamp water: JK2_MODE).
// usage: collision_replay_sp <map.bsp> <recording.trc>
//        collision_replay_sp <map.bsp> --random <calls> <seed> <out.trc>
// example: collision_replay_sp build/collision/ja/maps/t2_rancor.bsp build/collision/sp/a_ja_t2_rancor.trc

#include "calls.h"

#include <qcommon/q_shared.h>

#include <fmt/format.h>

#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

// the single player's collision before the library (reference_sp/)
void CM_LoadMap(const char* name, bool clientload, int* checksum, bool subBSP);
clipHandle_t CM_TempBoxModel(const vec3_t mins, const vec3_t maxs);
contentsFlags_t CM_PointContents(const vec3_t p, clipHandle_t model);
contentsFlags_t CM_TransformedPointContents(const vec3_t p, clipHandle_t model, const vec3_t origin, const vec3_t angles);
void CM_BoxTrace(trace_t* results, const vec3_t start, const vec3_t end, const vec3_t mins, const vec3_t maxs, clipHandle_t model, contentsFlags_t brushmask);
void CM_TransformedBoxTrace(trace_t* results, const vec3_t start, const vec3_t end, const vec3_t mins, const vec3_t maxs, clipHandle_t model,
                            contentsFlags_t brushmask, const vec3_t origin, const vec3_t angles);

namespace {

using replay::Kind;
using replay::Record;

#ifdef JK2_MODE
constexpr std::int32_t VERSION = 3; // Jedi Outcast's
#else
constexpr std::int32_t VERSION = 2; // Jedi Academy's
#endif

[[nodiscard]] std::vector<char> ReadFile(const char* path)
{
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

// a call's vector, or none where the engine was given none
[[nodiscard]] const float* Given(const collision::Vec3& v, bool given) noexcept
{
    return given ? v.data() : nullptr;
}

// the call made by the reference: its result in the recordings' form (the trees' trace_t, its contents for the point
// contents)
[[nodiscard]] traceResult_t Run(const Record& r)
{
    traceResult_t out{};
    const float* mins = Given(r.mins, (r.flags & 1) != 0);
    const float* maxs = Given(r.maxs, (r.flags & 2) != 0);
    const float* origin = r.origin.data(); // a transformed call always has its place, zero when the recorder had none
    const float* angles = r.angles.data();
    const auto mask = static_cast<contentsFlags_t>(r.mask);
    switch (r.kind) {
    case Kind::BOX_TRACE: {
        static trace_t trace; // its Ghoul2 records, 1 KB, outside the stack
        CM_BoxTrace(&trace, r.start.data(), r.end.data(), mins, maxs, r.model, mask);
        out = trace;
        break;
    }
    case Kind::TRANSFORMED_TRACE: {
        static trace_t trace;
        CM_TransformedBoxTrace(&trace, r.start.data(), r.end.data(), mins, maxs, r.model, mask, origin, angles);
        out = trace;
        break;
    }
    case Kind::POINT_CONTENTS:
        out.contents = CM_PointContents(r.start.data(), r.model);
        break;
    case Kind::TRANSFORMED_CONTENTS:
        out.contents = CM_TransformedPointContents(r.start.data(), r.model, origin, angles);
        break;
    case Kind::TEMP_BOX:
        CM_TempBoxModel(mins, maxs);
        break;
    }
    return out;
}

// byte for byte but the plane's padding, which the engine never writes
[[nodiscard]] bool Same(traceResult_t a, traceResult_t b) noexcept
{
    std::memset(a.plane.pad, 0, sizeof(a.plane.pad));
    std::memset(b.plane.pad, 0, sizeof(b.plane.pad));
    return std::memcmp(&a, &b, sizeof(a)) == 0;
}

} // namespace

int main(int argc, char** argv)
{
    if (argc < 3) {
        fmt::println(stderr, "usage: {} <map.bsp> <recording.trc> | --random <calls> <seed> <out.trc>", argv[0]);
        return 1;
    }
    const std::vector<char> file = ReadFile(argv[1]);
    const collision::Loaded loaded = collision::ClipMap::Load(std::as_bytes(std::span(file)), {});
    if (!loaded.map) {
        fmt::println(stderr, "{}: {}", argv[1], loaded.map.error());
        return 1;
    }
    int checksum = 0;
    CM_LoadMap(argv[1], false, &checksum, false);

    if (std::strcmp(argv[2], "--random") == 0) {
        if (argc < 6) {
            fmt::println(stderr, "--random <calls> <seed> <out.trc>");
            return 1;
        }
        const auto calls = static_cast<std::size_t>(std::strtoull(argv[3], nullptr, 10));
        const std::uint64_t seed = std::strtoull(argv[4], nullptr, 10);
        std::vector<Record> records = replay::RandomCalls(*loaded.map, calls, seed, {}, {});
        for (Record& r : records) {
            r.result = Run(r);
        }
        replay::Header header;
        std::memcpy(header.magic.data(), "TRC1", 4);
        header.version = VERSION;
        const std::string name = argv[1];
        std::memcpy(header.map.data(), name.data(), std::min(name.size(), header.map.size() - 1));
        std::FILE* out = std::fopen(argv[5], "wb");
        if (out == nullptr) {
            fmt::println(stderr, "{}: not written", argv[5]);
            return 1;
        }
        std::fwrite(&header, sizeof(header), 1, out);
        std::fwrite(records.data(), sizeof(Record), records.size(), out);
        std::fclose(out);
        fmt::println("{}: {} calls drawn at random (seed {}) into {}", argv[1], records.size(), seed, argv[5]);
        return 0;
    }

    const std::vector<char> recording = ReadFile(argv[2]);
    replay::Header header;
    if (recording.size() < sizeof(header)) {
        fmt::println(stderr, "{}: not a recording", argv[2]);
        return 1;
    }
    std::memcpy(&header, recording.data(), sizeof(header));
    if (std::memcmp(header.magic.data(), "TRC1", 4) != 0 || header.version != VERSION) {
        fmt::println(stderr, "{}: not a recording of this game (version {}, {} expected)", argv[2], header.version, VERSION);
        return 1;
    }
    std::vector<Record> records((recording.size() - sizeof(header)) / sizeof(Record));
    std::memcpy(records.data(), std::next(recording.data(), sizeof(header)), records.size() * sizeof(Record));

    std::size_t differ = 0;
    for (std::size_t i = 0; i < records.size(); i++) {
        const Record& r = records[i];
        const traceResult_t out = Run(r);
        if (r.kind != Kind::TEMP_BOX && !Same(out, r.result)) {
            if (differ++ < 10) {
                std::size_t byte = 0;
                const auto* a = reinterpret_cast<const unsigned char*>(&out);
                const auto* b = reinterpret_cast<const unsigned char*>(&r.result);
                while (byte < sizeof(out) && a[byte] == b[byte]) {
                    byte++;
                }
                fmt::println("call {} (kind {}, model {}): byte {} first; solid {}{} for {}{}, entity {} for {}, plane ({} {} {}) {} type {} signs {} "
                             "for ({} {} {}) {} type {} signs {}, surface {:#x} for {:#x}",
                             i, std::to_underlying(r.kind), r.model, byte, out.allsolid, out.startsolid, r.result.allsolid, r.result.startsolid, out.entityNum,
                             r.result.entityNum, out.plane.normal[0], out.plane.normal[1], out.plane.normal[2], out.plane.dist,
                             std::to_underlying(out.plane.type), out.plane.signbits, r.result.plane.normal[0], r.result.plane.normal[1],
                             r.result.plane.normal[2], r.result.plane.dist, std::to_underlying(r.result.plane.type), r.result.plane.signbits,
                             std::to_underlying(out.surfaceFlags), std::to_underlying(r.result.surfaceFlags));
            }
        }
    }
    fmt::println("{}: {} calls of {}, {} differ from the recording", argv[2], records.size(), header.map.data(), differ);
    return differ == 0 ? 0 : 2;
}
