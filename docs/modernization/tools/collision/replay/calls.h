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

// calls.h -- the collision calls the replay tools make: a recording's file (the recorders' TRC1, 132 bytes a call), the
// maps misc_bsp places, and the calls drawn at random over a map, the same draws on every compiler; read by
// replay.cpp (the multiplayer's collision before the library, the library's parts) and replay_sp.cpp (the single
// player's before the library).

#pragma once

#include <shared/collision/collision.h>
#include <shared/qcommon/q_libm.h>
#include <shared/qcommon/q_rand.h>
#include <shared/qcommon/q_trace.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <string_view>
#include <vector>

namespace replay {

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
[[nodiscard]] inline std::vector<PlacedMap> MiscBsps(std::string_view entities, const std::string& mapsFolder)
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
[[nodiscard]] inline collision::Vec3 InWorld(const PlacedMap& placed, const collision::Vec3& p) noexcept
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
    traceResult_t result{}; // the point contents: result.contents
};
static_assert(sizeof(Record) == 132);

struct Header {
    std::array<char, 4> magic{};
    std::int32_t version = 0;
    std::array<char, 64> map{};
    std::array<std::int32_t, 4> counts{}; // brushes, planes, leaves, nodes
};
static_assert(sizeof(Header) == 88);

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

[[nodiscard]] inline Record RandomRecord(Random& random, Kind kind, int model) noexcept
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
[[nodiscard]] inline Record PlacedCall(Random& random, const PlacedMap& placed, const collision::ClipMap& map) noexcept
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
[[nodiscard]] inline std::vector<Record> RandomCalls(const collision::ClipMap& map, std::size_t calls, std::uint64_t seed, const std::vector<PlacedMap>& placed,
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

} // namespace replay
