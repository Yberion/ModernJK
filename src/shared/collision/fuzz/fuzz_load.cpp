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

// fuzz_load.cpp -- libFuzzer target on the collision's loader, whose map files come from the archives of the game's
// folder, which any pk3 a server or a player adds can supply: each input read as a world's map file and as a sub-BSP's
// (ClipMap::Load), and when it loads, what the engines ask of a map: its models' bounds and contents, traces and
// contents across its box, its leaves, clusters, visible sets and areas, the primitives of its box, the debug drawing's
// polygons. A starting corpus: the maps' files of the three games (build/collision/maps); their size needs a larger
// -max_len than libFuzzer's default. Example:
//   collision_fuzz_load -max_len=8388608 <work folder> <maps' folder>

#include <shared/collision/collision.h>
#include <shared/collision/debug.h>
#include <shared/collision/geometry.h>
#include <shared/collision/vector.h>
#include <shared/qcommon/q_surfaceflags.h>
#include <shared/qcommon/q_trace.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace {

// what the engines ask of a map once it is loaded
void Exercise(collision::ClipMap& map, std::span<const std::byte> file)
{
    const int models = map.NumModels();
    collision::TurnedModels copies; // each model turned an eighth of a turn: its brushes and patches made again
    for (int model = 0; model < models; model++) {
        const collision::Bounds b = map.ModelBounds(model);
        static_cast<void>(map.ModelContents(model));
        traceResult_t trace{};
        const collision::Sweep across{.start = b.mins, .end = b.maxs, .mins = {}, .maxs = {}, .mask = contentsFlags_t::CONTENTS_ALL};
        map.Trace(trace, model, across);
        map.Trace(trace, model, {.start = b.maxs, .end = b.mins, .mins = {-15, -15, -24}, .maxs = {15, 15, 40}, .mask = contentsFlags_t::CONTENTS_ALL});
        map.TransformedTrace(trace, model, across, {.origin = {8, 8, 8}, .angles = {0, 45, 0}}, copies);
        const collision::Vec3 centre{(b.mins[0] + b.maxs[0]) * 0.5f, (b.mins[1] + b.maxs[1]) * 0.5f, (b.mins[2] + b.maxs[2]) * 0.5f};
        map.Trace(trace, model, {.start = centre, .end = centre, .mins = {}, .maxs = {}, .mask = contentsFlags_t::CONTENTS_ALL});
        static_cast<void>(map.PointContents(centre, model));
    }

    const collision::Bounds world = map.ModelBounds(0);
    std::array<int, 256> leaves{};
    const collision::BoxLeafsResult found = map.BoxLeafs(world, leaves);
    for (int i = 0; i < found.count; i++) {
        const int leaf = leaves[static_cast<std::size_t>(i)];
        const int cluster = map.LeafCluster(leaf);
        static_cast<void>(map.ClusterVisibility(cluster));
        static_cast<void>(map.LeafArea(leaf));
    }
    const int areas = map.NumAreas();
    std::vector<std::uint8_t> bits(static_cast<std::size_t>((areas + 7) / 8) + 1);
    for (int area = 0; area < areas && area < 16; area++) {
        static_cast<void>(map.AreasConnected(0, area));
        static_cast<void>(map.WriteAreaBits(bits, area));
        static_cast<void>(map.AdjustAreaPortalState(0, area, true));
    }

    std::vector<collision::Primitive> primitives;
    map.Primitives(0, world, contentsFlags_t::CONTENTS_ALL, primitives);
    const collision::DebugMesh mesh = collision::DebugMesh::Build(map, file);
    for (const collision::Primitive primitive : primitives) {
        static_cast<void>(mesh.Faces(primitive));
    }
}

} // namespace

// one input: a map's file
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size)
{
    const std::span<const std::byte> file = std::as_bytes(std::span(data, size));
    for (const collision::MapKind kind : {collision::MapKind::WORLD, collision::MapKind::SUB_BSP}) {
        collision::Loaded loaded = collision::ClipMap::Load(file, {.kind = kind, .hierarchy = {}});
        if (loaded.map) {
            Exercise(*loaded.map, file);
        }
    }
    return 0;
}
