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

// cm_engine.cpp -- the engine's collision (qcommon/cm_public.h) over the collision library (src/shared/collision): the
// world's clip map and the sub-BSPs misc_bsp places in it, their models' handles (the world's first, then each
// sub-BSP's, BOX_MODEL_HANDLE for the temporary box), the map's file read and kept for the renderer, the errors; and
// the collision drawn for debugging (r_debugSurface 1), which exists only while it is on. Each engine compiles it
// against its own headers. On a listen server the client and the server share the world: the client's load of the map
// the server loaded is skipped.

#include "cm_public.h"

#include <game/surfaceflags.h>
#include <qcommon/qcommon.h>
#include <shared/collision/collision.h>
#include <shared/collision/debug.h>
#include <qcommon/q_shared.h>
#include <shared/collision/geometry.h>
#include <shared/collision/vector.h>
#include <shared/memory/engine/mem_public.h>
#include <shared/memory/tag.h>
#include <shared/qcommon/files.h>
#include <shared/qcommon/q_enum.h>
#include <shared/qcommon/q_fmt.h>
#include <shared/qcommon/q_libm.h>
#include <shared/qcommon/q_limits.h>
#include <shared/qcommon/q_math.h>
#include <shared/qcommon/q_plane.h>
#include <shared/qcommon/q_platform.h>
#include <shared/qcommon/q_string.h>
#include <shared/qcommon/q_surfaceflags.h>
#include <shared/qcommon/q_trace.h>
#include <shared/sys/sys_public.h>

#include <fmt/format.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>
#include <utility>

// the map's file kept for the renderer, which frees it once it has read it (the client's and the server's
// CM_GetCachedMapDiskImage); a load that fails frees it
void* gpvCachedMapDiskImage = nullptr;     // NOLINT(cppcoreguidelines-avoid-non-const-global-variables): shared with the renderer's hooks
bool gbUsingCachedMapDataRightNow = false; // NOLINT(cppcoreguidelines-avoid-non-const-global-variables): idem

namespace {

// the temporary box's handle, past the models': the world's and the sub-BSPs' together are MAX_SUBMODELS at most, as
// many as the cgame keeps (cgs.inlineDrawModel)
constexpr int BOX_MODEL_HANDLE = collision::MAX_SUBMODELS;

// the engine's zone memory, freed by its owner
struct ZoneFree {
    void operator()(void* memory) const noexcept { Mem_Free(memory); }
};
using ZoneBuffer = std::unique_ptr<void, ZoneFree>;

// a file FS_ReadFile read, freed by its owner
struct FileFree {
    void operator()(void* buffer) const noexcept { FS_FreeFile(buffer); }
};
using FileBuffer = std::unique_ptr<void, FileFree>;

struct SubBsp {
    std::string name; // empty when the client loaded it: it is loaded again when asked again
    std::string file; // the file it was read from, read again for the debug drawing
    collision::ClipMap map;
    std::string entityString;
};

// the debug drawing shows the collision in this box around the view, and its target this far along the view
constexpr float DEBUG_REACH = 512;
constexpr float DEBUG_TARGET_LENGTH = 8192;
// the traces of the last tick of the server's 10 ms, so that they do not blink between two frames above 100 a second
constexpr int DEBUG_TRACE_MSEC = 10;
// the length of a trace's normal where it hit, and of the target's
constexpr float DEBUG_NORMAL_LENGTH = 8;
constexpr float DEBUG_TARGET_NORMAL_LENGTH = 16;
// the traces kept, the oldest replaced: 16 bots make about 200 a tick on the server, the cgame's a few hundred a frame
constexpr std::size_t DEBUG_MAX_TRACES = 16384;

// a colour, red, green and blue from 0 to 1, a type of its own so that a direction cannot stand for it
struct Rgb {
    std::array<float, 3> value{};
};

struct RecordedTrace {
    collision::Vec3 start{};
    collision::Vec3 end{}; // where it stopped
    collision::Vec3 mins{};
    collision::Vec3 maxs{};
    collision::Vec3 normal{};
    bool hit = false;
    bool startSolid = false;
    std::optional<int> time; // com_frameTime when it was made; none yet
};

// what the debug drawing's target is, to tell it in the console when it changes
struct DebugTarget {
    std::optional<int> model; // none: nothing hit
    int subBsp = 0;           // 0: the world's file; k: the k-th map misc_bsp placed
    collision::Primitive primitive;
    std::optional<int> face; // none: no face on the plane hit (a bevel)

    [[nodiscard]] friend bool operator==(const DebugTarget&, const DebugTarget&) noexcept = default;
};

// the collision drawn for debugging, built when it is turned on and freed when it is turned off
struct DebugDrawing {
    bool on = false;
    collision::DebugMesh mesh;
    std::vector<collision::DebugMesh> subMeshes;  // each sub-BSP's, in their order, built once it is loaded
    std::vector<collision::Primitive> primitives; // the view's, reused from one view to the next
    std::vector<collision::HierarchyBox> boxes;   // the world's hierarchy around the view, reused too
    std::vector<float> points;                    // a face's, for the renderer
    std::vector<RecordedTrace> traces;            // a ring
    std::size_t nextTrace = 0;
    DebugTarget target;
    const cvar_t* contents = nullptr;
};

struct Maps {
    std::optional<collision::ClipMap> world;
    std::string worldFile; // the file it was read from, read again for the debug drawing
    std::string worldName; // set when the server loaded it
    std::string worldEntities;
    int worldChecksum = 0; // the world's file's, not a sub-BSP's loaded after it
    std::vector<SubBsp> subBsps;
    int totalSubModels = 0;
    collision::BoxModel box;
    // the turned models' copies, the client's and the server's angles each keeping theirs on a listen server; cleared
    // with the maps, and when a sub-BSP is added (the clip maps move)
    collision::TurnedModels turned;
    DebugDrawing debug; // r_debugSurface 1
};

Maps& State()
{
    static Maps maps;
    return maps;
}

// a handle's clip map and model, or the temporary box
struct Target {
    collision::ClipMap* map = nullptr;
    int model = 0;
};

[[nodiscard]] Target Resolve(clipHandle_t handle)
{
    Maps& maps = State();
    const int worldModels = maps.world ? maps.world->NumModels() : 0;
    if (maps.world && handle >= 0 && handle < worldModels) {
        return {.map = &*maps.world, .model = handle};
    }
    if (handle == BOX_MODEL_HANDLE) {
        return {};
    }

    int count = worldModels;
    for (SubBsp& sub : maps.subBsps) {
        if (handle >= count && handle < count + sub.map.NumModels()) {
            return {.map = &sub.map, .model = handle - count};
        }
        count += sub.map.NumModels();
    }
    Q_Error(errorParm_t::ERR_DROP, "CM_ClipHandleToModel: bad handle {}: {} models loaded, the temporary box {}", handle, count, BOX_MODEL_HANDLE);
}

// a vec3_t of the engine, or zero for none
[[nodiscard]] collision::Vec3 ToVec3(const float* v) noexcept
{
    if (v == nullptr) {
        return {};
    }
    const std::span<const float, 3> s(v, 3);
    return {s[0], s[1], s[2]};
}

void CopyVec3(const collision::Vec3& from, float* to) noexcept
{
    const std::span<float, 3> s(to, 3);
    s[0] = from[0];
    s[1] = from[1];
    s[2] = from[2];
}

void PrintMessages(const std::vector<collision::Message>& messages)
{
    for (const collision::Message& message : messages) {
        switch (message.level) {
        case collision::MessageLevel::DEVELOPER:
            Q_DPrintln("{}", message.text);
            break;
        case collision::MessageLevel::WARNING:
            Q_PrintlnWarning("{}", message.text);
            break;
        case collision::MessageLevel::SEVERE:
            Q_PrintlnError("{}", message.text);
            break;
        }
    }
}

// the entities of a map: its .ent file beside it when there is one, else its own
[[nodiscard]] std::string EntityString(const char* name, const collision::ClipMap& map)
{
    std::string entName(name);
    if (entName.size() >= 3) {
        entName.replace(entName.size() - 3, 3, "ent");
    }
    fileHandle_t h = 0;
    const int length = FS_FOpenFileRead(entName.c_str(), &h, false);
    if (h != 0) {
        std::string text(static_cast<std::size_t>(length), '\0');
        FS_Read(text.data(), length, h);
        FS_FCloseFile(h);
        Q_Println("Loaded entities from {}", entName);
        return text;
    }
    return std::string(map.EntityString());
}

// a map's file read and loaded; the world's file is kept for the renderer
[[nodiscard]] collision::ClipMap LoadClipMap(const char* name, collision::MapKind kind, int* checksum)
{
    const bool isWorld = kind == collision::MapKind::WORLD;

    if (gpvCachedMapDiskImage != nullptr && isWorld) { // left when the renderer did not load the last map
        Mem_Free(gpvCachedMapDiskImage);
        gpvCachedMapDiskImage = nullptr;
    }

    // the file loaded into a buffer that is freed at the end, or for the world kept long enough to save the renderer
    // reading it again (not on a dedicated server)
    fileHandle_t h = 0;
    const int length = FS_FOpenFileRead(name, &h, false);
    if (h == 0) {
        Q_Error(errorParm_t::ERR_DROP, "Couldn't load {}", name);
    }
    ZoneBuffer buffer(Mem_Allocate(length, memory::Tag::MAP_FILE));
    FS_Read(buffer.get(), length, h);
    FS_FCloseFile(h);

    if (checksum != nullptr) {
        *checksum = static_cast<int>(Com_BlockChecksum(buffer.get(), length));
    }

    const std::span<const std::byte> file(static_cast<const std::byte*>(buffer.get()), static_cast<std::size_t>(length));
    collision::Loaded loaded = collision::ClipMap::Load(file, {.kind = kind, .hierarchy = {}, .slickBrushesNotSolid = CM_SlickBrushesNotSolid()});
    PrintMessages(loaded.messages);

    // the world's file kept for the renderer, which frees it after it has read it; else freed here
    if (isWorld && loaded.map && !Sys_LowPhysicalMemory() && CM_RendererReadsMap()) {
        gpvCachedMapDiskImage = buffer.release();
    }

    if (!loaded.map) {
        Q_Error(errorParm_t::ERR_DROP, "CM_LoadMap: {}: {}", name, loaded.map.error());
    }
    return std::move(*loaded.map);
}

// a face's colour by its contents: the liquids, the clips, then the solid
[[nodiscard]] Rgb ContentsColor(contentsFlags_t contents) noexcept
{
    struct Entry {
        contentsFlags_t contents{};
        Rgb color;
    };
    static constexpr std::array<Entry, 10> COLORS{{
        {.contents = contentsFlags_t::CONTENTS_LAVA, .color = {1.0f, 0.35f, 0.0f}},
        {.contents = contentsFlags_t::CONTENTS_SLIME, .color = {0.4f, 0.9f, 0.1f}},
        {.contents = contentsFlags_t::CONTENTS_WATER, .color = {0.2f, 0.45f, 1.0f}},
        {.contents = contentsFlags_t::CONTENTS_PLAYERCLIP, .color = {1.0f, 0.3f, 1.0f}},
        {.contents = contentsFlags_t::CONTENTS_MONSTERCLIP, .color = {1.0f, 0.6f, 0.1f}},
        {.contents = contentsFlags_t::CONTENTS_BOTCLIP, .color = {0.6f, 0.4f, 1.0f}},
        {.contents = contentsFlags_t::CONTENTS_SHOTCLIP, .color = {0.1f, 0.9f, 0.9f}},
        {.contents = contentsFlags_t::CONTENTS_LADDER, .color = {1.0f, 0.9f, 0.2f}},
        {.contents = contentsFlags_t::CONTENTS_SOLID, .color = {0.7f, 0.7f, 0.7f}},
        {.contents = contentsFlags_t::CONTENTS_FOG, .color = {0.85f, 0.85f, 0.95f}},
    }};
    for (const Entry& entry : COLORS) {
        if (Any(contents & entry.contents)) {
            return entry.color;
        }
    }
    return {1.0f, 1.0f, 1.0f};
}

template <FlagEnum Flags> struct NamedFlag {
    Flags flag;
    std::string_view name;
};

// the names the target's line gives the contents
constexpr std::array<NamedFlag<contentsFlags_t>, 25> CONTENTS_NAMES{{
    {.flag = contentsFlags_t::CONTENTS_SOLID, .name = "solid"},
    {.flag = contentsFlags_t::CONTENTS_LAVA, .name = "lava"},
    {.flag = contentsFlags_t::CONTENTS_WATER, .name = "water"},
    {.flag = contentsFlags_t::CONTENTS_FOG, .name = "fog"},
    {.flag = contentsFlags_t::CONTENTS_PLAYERCLIP, .name = "player clip"},
    {.flag = contentsFlags_t::CONTENTS_MONSTERCLIP, .name = "monster clip"},
    {.flag = contentsFlags_t::CONTENTS_BOTCLIP, .name = "bot clip"},
    {.flag = contentsFlags_t::CONTENTS_SHOTCLIP, .name = "shot clip"},
    {.flag = contentsFlags_t::CONTENTS_BODY, .name = "body"},
    {.flag = contentsFlags_t::CONTENTS_CORPSE, .name = "corpse"},
    {.flag = contentsFlags_t::CONTENTS_TRIGGER, .name = "trigger"},
    {.flag = contentsFlags_t::CONTENTS_NODROP, .name = "no drop"},
    {.flag = contentsFlags_t::CONTENTS_TERRAIN, .name = "terrain"},
    {.flag = contentsFlags_t::CONTENTS_LADDER, .name = "ladder"},
    {.flag = contentsFlags_t::CONTENTS_ABSEIL, .name = "abseil"},
    {.flag = contentsFlags_t::CONTENTS_OPAQUE, .name = "opaque"},
    {.flag = contentsFlags_t::CONTENTS_OUTSIDE, .name = "outside"},
    {.flag = contentsFlags_t::CONTENTS_SLIME, .name = "slime"},
    {.flag = contentsFlags_t::CONTENTS_LIGHTSABER, .name = "lightsaber"},
    {.flag = contentsFlags_t::CONTENTS_TELEPORTER, .name = "teleporter"},
    {.flag = contentsFlags_t::CONTENTS_ITEM, .name = "item"},
    {.flag = contentsFlags_t::CONTENTS_NOSHOT, .name = "no shot"},
    {.flag = contentsFlags_t::CONTENTS_DETAIL, .name = "detail"},
    {.flag = contentsFlags_t::CONTENTS_INSIDE, .name = "inside"},
    {.flag = contentsFlags_t::CONTENTS_TRANSLUCENT, .name = "translucent"},
}};

// the surface flags' (their low bits are the material: MATERIAL_MASK)
constexpr std::array<NamedFlag<surfaceFlags_t>, 12> SURFACE_NAMES{{
    {.flag = surfaceFlags_t::SURF_SKY, .name = "sky"},
    {.flag = surfaceFlags_t::SURF_SLICK, .name = "slick"},
    {.flag = surfaceFlags_t::SURF_METALSTEPS, .name = "metal steps"},
    {.flag = surfaceFlags_t::SURF_FORCEFIELD, .name = "force field"},
    {.flag = surfaceFlags_t::SURF_NODAMAGE, .name = "no falling damage"},
    {.flag = surfaceFlags_t::SURF_NOIMPACT, .name = "no impact"},
    {.flag = surfaceFlags_t::SURF_NOMARKS, .name = "no marks"},
    {.flag = surfaceFlags_t::SURF_NODRAW, .name = "no draw"},
    {.flag = surfaceFlags_t::SURF_NOSTEPS, .name = "no steps"},
    {.flag = surfaceFlags_t::SURF_NODLIGHT, .name = "no dynamic light"},
    {.flag = surfaceFlags_t::SURF_NOMISCENTS, .name = "no misc models"},
    {.flag = surfaceFlags_t::SURF_FORCESIGHT, .name = "force sight"},
}};

constexpr std::array<std::string_view, std::to_underlying(surfaceMaterial_t::MATERIAL_LAST)> MATERIAL_NAMES{MATERIALS};

// the flags' names, a bit unnamed in hexadecimal, "none" without a flag
template <FlagEnum Flags, std::size_t N> [[nodiscard]] std::string FlagNames(Flags flags, const std::array<NamedFlag<Flags>, N>& names)
{
    std::string text;
    auto rest = flags;
    for (const NamedFlag<Flags>& named : names) {
        if (Any(flags & named.flag)) {
            text += text.empty() ? "" : ", ";
            text += named.name;
            rest &= ~named.flag;
        }
    }
    if (rest != Flags{}) {
        text += fmt::format("{}{:#x}", text.empty() ? "" : ", ", rest);
    }
    return text.empty() ? std::string("none") : text;
}

// contents, surface flags and material in words, for the target's line
[[nodiscard]] std::string DescribeHit(const trace_t& trace)
{
    const surfaceMaterial_t material = SURF_Material(trace.surfaceFlags);
    const surfaceFlags_t flags = trace.surfaceFlags & ~static_cast<surfaceFlags_t>(MATERIAL_MASK);
    return fmt::format("contents: {}; surface: {}; material: {}", FlagNames(trace.contents, CONTENTS_NAMES), FlagNames(flags, SURFACE_NAMES),
                       MATERIAL_NAMES[static_cast<std::size_t>(std::to_underlying(material))]);
}

// lit from above at a slant, both sides alike, so that the faces of a brush stand apart
[[nodiscard]] Rgb Shaded(const Rgb& color, const collision::Vec3& normal) noexcept
{
    constexpr collision::Vec3 LIGHT{0.36f, 0.48f, 0.8f}; // of length 1
    const float d = (normal[0] * LIGHT[0]) + (normal[1] * LIGHT[1]) + (normal[2] * LIGHT[2]);
    const float light = 0.55f + (0.45f * (d < 0 ? -d : d));
    return {.value = {color.value[0] * light, color.value[1] * light, color.value[2] * light}};
}

[[nodiscard]] collision::Vec3 Plus(const collision::Vec3& a, const collision::Vec3& b) noexcept
{
    return {a[0] + b[0], a[1] + b[1], a[2] + b[2]};
}

// the point at distance along the direction from p
[[nodiscard]] collision::Vec3 Along(const collision::Vec3& p, float distance, const collision::Vec3& direction) noexcept
{
    return {p[0] + (distance * direction[0]), p[1] + (distance * direction[1]), p[2] + (distance * direction[2])};
}

// a point of a brush model's frame where the renderer draws the model
[[nodiscard]] collision::Vec3 ToWorld(const debugDrawModel_t& model, const collision::Vec3& p) noexcept
{
    collision::Vec3 out{};
    for (std::size_t i = 0; i < 3; i++) {
        out[i] = model.origin[i] + (model.axis[0][i] * p[0]) + (model.axis[1][i] * p[1]) + (model.axis[2][i] * p[2]);
    }
    return out;
}

[[nodiscard]] collision::Vec3 DirectionToWorld(const debugDrawModel_t& model, const collision::Vec3& d) noexcept
{
    collision::Vec3 out{};
    for (std::size_t i = 0; i < 3; i++) {
        out[i] = (model.axis[0][i] * d[0]) + (model.axis[1][i] * d[1]) + (model.axis[2][i] * d[2]);
    }
    return out;
}

[[nodiscard]] collision::Vec3 ToModel(const debugDrawModel_t& model, const collision::Vec3& p) noexcept
{
    const collision::Vec3 d{p[0] - model.origin[0], p[1] - model.origin[1], p[2] - model.origin[2]};
    collision::Vec3 out{};
    for (std::size_t i = 0; i < 3; i++) {
        out[i] = (d[0] * model.axis[i][0]) + (d[1] * model.axis[i][1]) + (d[2] * model.axis[i][2]);
    }
    return out;
}

[[nodiscard]] bool Inside(const collision::Bounds& box, const collision::Vec3& p) noexcept
{
    return p[0] >= box.mins[0] && p[1] >= box.mins[1] && p[2] >= box.mins[2] && p[0] <= box.maxs[0] && p[1] <= box.maxs[1] && p[2] <= box.maxs[2];
}

// a map's polygons; the shaders' names are read from its file again: the clip map does not keep them
[[nodiscard]] collision::DebugMesh BuildMesh(const collision::ClipMap& map, const std::string& fileName)
{
    void* read = nullptr;
    const long length = FS_ReadFile(fileName.c_str(), &read);
    const FileBuffer buffer(read);
    std::span<const std::byte> file;
    if (buffer != nullptr && length > 0) {
        file = std::span(static_cast<const std::byte*>(buffer.get()), static_cast<std::size_t>(length));
    }
    return collision::DebugMesh::Build(map, file);
}

void TurnDebugOn(const collision::ClipMap& world, const std::string& worldFile, DebugDrawing& debug)
{
    const int start = Sys_Milliseconds();
    debug.mesh = BuildMesh(world, worldFile);

    debug.traces.assign(DEBUG_MAX_TRACES, RecordedTrace{});
    debug.contents = CM_RegisterDebugContents();
    debug.on = true;
    CM_RecordModuleTraces(true);

    Q_DPrintln("collision debug drawing: {} faces, {} KB, built in {} ms", debug.mesh.NumFaces(), debug.mesh.Bytes() / 1024, Sys_Milliseconds() - start);
}

// a face, moved where the renderer draws its model, filled with its contents' colour
void DrawFace(const debugDrawView_t& view, DebugDrawing& debug, const collision::DebugMesh& mesh, const collision::DebugMesh::Face& face, const Rgb& color,
              const debugDrawModel_t* model)
{
    debug.points.clear();
    for (const collision::Vec3& p : mesh.Points(face)) {
        const collision::Vec3 q = model != nullptr ? ToWorld(*model, p) : p;
        debug.points.insert(debug.points.end(), q.begin(), q.end());
    }
    const Rgb shaded = Shaded(color, model != nullptr ? DirectionToWorld(*model, face.normal) : face.normal);
    view.face(shaded.value.data(), static_cast<int>(face.numPoints), debug.points.data());
}

void DrawPrimitives(const debugDrawView_t& view, DebugDrawing& debug, const collision::DebugMesh& mesh, const collision::ClipMap& map,
                    const debugDrawModel_t* model)
{
    for (const collision::Primitive primitive : debug.primitives) {
        const Rgb color = ContentsColor(map.PrimitiveContents(primitive));
        for (const collision::DebugMesh::Face& face : mesh.Faces(primitive)) {
            DrawFace(view, debug, mesh, face, color, model);
        }
    }
}

void DrawLine(const debugDrawView_t& view, const Rgb& color, const collision::Vec3& from, const collision::Vec3& to, bool depthTest)
{
    view.line(color.value.data(), from.data(), to.data(), depthTest);
}

// the twelve edges of a box, moved where the renderer draws its model when it has one
void DrawBox(const debugDrawView_t& view, const Rgb& color, const collision::Bounds& box, const debugDrawModel_t* model)
{
    const auto corner = [&](unsigned bits) {
        const collision::Vec3 p{(bits & 1U) != 0 ? box.maxs[0] : box.mins[0], (bits & 2U) != 0 ? box.maxs[1] : box.mins[1],
                                (bits & 4U) != 0 ? box.maxs[2] : box.mins[2]};
        return model != nullptr ? ToWorld(*model, p) : p;
    };
    for (unsigned bits = 0; bits < 8; bits++) {
        for (unsigned axis = 1; axis < 8; axis <<= 1U) {
            if ((bits & axis) == 0) {
                DrawLine(view, color, corner(bits), corner(bits | axis), true);
            }
        }
    }
}

// the boxes of a map's hierarchy that touch the zone (in the map's frame), their edges, a colour for each depth from
// the root's children (red) through the rainbow, again after the sixth; moved where the renderer draws a sub-BSP
void DrawHierarchy(const debugDrawView_t& view, DebugDrawing& debug, const collision::ClipMap& world, const collision::Bounds& zone,
                   const debugDrawModel_t* model)
{
    static constexpr std::array<Rgb, 6> DEPTH_COLORS{{
        {1.0f, 0.25f, 0.25f},
        {1.0f, 0.6f, 0.15f},
        {1.0f, 1.0f, 0.3f},
        {0.35f, 1.0f, 0.35f},
        {0.3f, 0.9f, 1.0f},
        {0.55f, 0.45f, 1.0f},
    }};
    debug.boxes.clear();
    world.HierarchyBoxes(zone, debug.boxes);
    for (const collision::HierarchyBox& box : debug.boxes) {
        DrawBox(view, DEPTH_COLORS[static_cast<std::size_t>(box.depth - 1) % DEPTH_COLORS.size()], box.bounds, model);
    }
}

void DrawTraces(const debugDrawView_t& view, const DebugDrawing& debug, const collision::Bounds& zone)
{
    constexpr Rgb MISSED{0.2f, 1.0f, 0.2f};
    constexpr Rgb HIT{1.0f, 0.2f, 0.2f};
    constexpr Rgb START_SOLID{1.0f, 0.0f, 1.0f};
    constexpr Rgb NORMAL{1.0f, 1.0f, 0.2f};

    for (const RecordedTrace& trace : debug.traces) {
        if (!trace.time || *trace.time < com_frameTime - DEBUG_TRACE_MSEC || (!Inside(zone, trace.start) && !Inside(zone, trace.end))) {
            continue;
        }
        Rgb color = MISSED;
        if (trace.startSolid) {
            color = START_SOLID;
        }
        else if (trace.hit) {
            color = HIT;
        }
        DrawLine(view, color, trace.start, trace.end, true);
        if (trace.mins != trace.maxs) {
            DrawBox(view, color, {.mins = Plus(trace.end, trace.mins), .maxs = Plus(trace.end, trace.maxs)}, nullptr);
        }
        if (trace.hit && !trace.startSolid) {
            DrawLine(view, NORMAL, trace.end, Along(trace.end, DEBUG_NORMAL_LENGTH, trace.normal), true);
        }
    }
}

// a brush model the renderer draws, found in the clip maps: its map, that map's polygons, its number there
struct DrawnModel {
    const collision::ClipMap* map = nullptr;
    const collision::DebugMesh* mesh = nullptr;
    int model = 0;
};

[[nodiscard]] std::optional<DrawnModel> FindDrawnModel(const collision::ClipMap& world, const std::vector<SubBsp>& subBsps, const DebugDrawing& debug,
                                                       const debugDrawModel_t& drawn)
{
    if (drawn.subBsp == 0) {
        if (drawn.inlineModel <= 0 || drawn.inlineModel >= world.NumModels()) {
            return std::nullopt;
        }
        return DrawnModel{.map = &world, .mesh = &debug.mesh, .model = drawn.inlineModel};
    }
    const auto k = static_cast<std::size_t>(drawn.subBsp - 1);
    if (drawn.subBsp < 0 || k >= debug.subMeshes.size() || drawn.inlineModel < 0 || drawn.inlineModel >= subBsps[k].map.NumModels()) {
        return std::nullopt;
    }
    return DrawnModel{.map = &subBsps[k].map, .mesh = &debug.subMeshes[k], .model = drawn.inlineModel};
}

// what the view's centre hits: the trace in its model's frame, the model, where the renderer draws it (none: the world)
struct TargetTrace {
    trace_t trace{}; // NOLINT(readability-redundant-member-init): {} zeroes the trivial trace_t
    DrawnModel drawn;
    int subBsp = 0;
    const debugDrawModel_t* placement = nullptr;
};

// a point traced from the eye along the view through the world and the brush models drawn, the nearest hit kept
[[nodiscard]] TargetTrace TraceTarget(const debugDrawView_t& view, const collision::ClipMap& world, const std::vector<SubBsp>& subBsps,
                                      const DebugDrawing& debug, contentsFlags_t mask)
{
    const collision::Vec3 origin{view.origin[0], view.origin[1], view.origin[2]};
    const collision::Vec3 end = Along(origin, DEBUG_TARGET_LENGTH, collision::Vec3{view.forward[0], view.forward[1], view.forward[2]});

    TargetTrace best{.trace = {}, .drawn = {.map = &world, .mesh = &debug.mesh, .model = 0}, .subBsp = 0, .placement = nullptr};
    world.Trace(best.trace, 0, {.start = origin, .end = end, .mins = {}, .maxs = {}, .mask = mask});
    for (const debugDrawModel_t& model : std::span(view.models, static_cast<std::size_t>(view.numModels))) {
        const std::optional<DrawnModel> drawn = FindDrawnModel(world, subBsps, debug, model);
        if (!drawn) {
            continue;
        }
        trace_t trace{};
        drawn->map->Trace(trace, drawn->model, {.start = ToModel(model, origin), .end = ToModel(model, end), .mins = {}, .maxs = {}, .mask = mask});
        if (trace.fraction < best.trace.fraction) {
            best = {.trace = trace, .drawn = *drawn, .subBsp = model.subBsp, .placement = &model};
        }
    }
    return best;
}

// the target's line in the console
void PrintTarget(const TargetTrace& traced, const std::optional<collision::DebugMesh::Hit>& hit)
{
    const trace_t& trace = traced.trace;
    const cplane_t& plane = trace.plane;
    const std::string model =
        traced.subBsp == 0 ? fmt::format("model {}", traced.drawn.model) : fmt::format("sub-BSP {} model {}", traced.subBsp, traced.drawn.model);
    if (trace.fraction >= 1.0f) {
        Q_Println("collision target: nothing within {} units", DEBUG_TARGET_LENGTH);
    }
    else if (!hit) {
        Q_Println("collision target: {}, no face on the plane hit ({} {} {}) {} (a bevel); {}", model, plane.normal[0], plane.normal[1], plane.normal[2],
                  plane.dist, DescribeHit(trace));
    }
    else {
        const bool brush = hit->primitive.kind == collision::Primitive::Kind::BRUSH;
        const std::string_view shader = traced.drawn.mesh->ShaderName(hit->face->shader);
        Q_Println("collision target: {}, {} {}, {} {}; {}; shader {}; plane ({} {} {}) {}", model, brush ? "brush" : "patch", hit->primitive.index,
                  brush ? "side" : "facet", hit->face->number, DescribeHit(trace), shader.empty() ? std::string_view("unknown") : shader, plane.normal[0],
                  plane.normal[1], plane.normal[2], plane.dist);
    }
}

// the face the view's centre hits drawn over with its normal, seen through what is in front, and told in the console
// when it changes
void DrawTarget(const debugDrawView_t& view, const collision::ClipMap& world, const std::vector<SubBsp>& subBsps, DebugDrawing& debug, contentsFlags_t mask)
{
    constexpr Rgb TARGET{1.0f, 1.0f, 0.2f};
    const TargetTrace traced = TraceTarget(view, world, subBsps, debug, mask);
    const std::optional<collision::DebugMesh::Hit> hit = traced.drawn.mesh->FindHit(*traced.drawn.map, traced.drawn.model, traced.trace, mask);

    if (hit) {
        const auto toWorld = [&](const collision::Vec3& p) { return traced.placement != nullptr ? ToWorld(*traced.placement, p) : p; };
        const std::span<const collision::Vec3> points = traced.drawn.mesh->Points(*hit->face);
        for (std::size_t i = 0; i < points.size(); i++) {
            DrawLine(view, TARGET, toWorld(points[i]), toWorld(points[(i + 1) % points.size()]), false);
        }
        const collision::Vec3 origin{view.origin[0], view.origin[1], view.origin[2]};
        const collision::Vec3 at =
            Along(origin, traced.trace.fraction * DEBUG_TARGET_LENGTH, collision::Vec3{view.forward[0], view.forward[1], view.forward[2]});
        const collision::Vec3 normal{traced.trace.plane.normal[0], traced.trace.plane.normal[1], traced.trace.plane.normal[2]};
        DrawLine(view, TARGET, at, Along(at, DEBUG_TARGET_NORMAL_LENGTH, traced.placement != nullptr ? DirectionToWorld(*traced.placement, normal) : normal),
                 false);
    }

    DebugTarget target;
    if (traced.trace.fraction < 1.0f) {
        target.model = traced.drawn.model;
        target.subBsp = traced.subBsp;
        if (hit) {
            target.primitive = hit->primitive;
            target.face = hit->face->number;
        }
    }
    if (target != debug.target) {
        debug.target = target;
        PrintTarget(traced, hit);
    }
}

void DrawCollision(const debugDrawView_t& view, const collision::ClipMap& world, const std::vector<SubBsp>& subBsps, DebugDrawing& debug)
{
    auto mask = static_cast<contentsFlags_t>(static_cast<std::uint32_t>(debug.contents->integer));
    if (mask == contentsFlags_t::CONTENTS_NONE) {
        mask = contentsFlags_t::CONTENTS_ALL;
    }

    // the polygons of the maps misc_bsp placed, each built once it is loaded
    while (debug.subMeshes.size() < subBsps.size()) {
        const SubBsp& sub = subBsps[debug.subMeshes.size()];
        debug.subMeshes.push_back(BuildMesh(sub.map, sub.file));
    }

    const collision::Vec3 origin{view.origin[0], view.origin[1], view.origin[2]};
    const collision::Bounds zone{.mins = Plus(origin, {-DEBUG_REACH, -DEBUG_REACH, -DEBUG_REACH}),
                                 .maxs = Plus(origin, {DEBUG_REACH, DEBUG_REACH, DEBUG_REACH})};
    debug.primitives.clear();
    world.Primitives(0, zone, mask, debug.primitives);
    DrawPrimitives(view, debug, debug.mesh, world, nullptr);
    DrawHierarchy(view, debug, world, zone, nullptr);

    // the brush models whose bounds, turned any way, reach the box
    for (const debugDrawModel_t& model : std::span(view.models, static_cast<std::size_t>(view.numModels))) {
        const std::optional<DrawnModel> drawn = FindDrawnModel(world, subBsps, debug, model);
        if (!drawn) {
            continue;
        }
        const collision::Bounds bounds = drawn->map->ModelBounds(drawn->model);
        collision::Vec3 middle{};
        float diagonal = 0;
        for (std::size_t i = 0; i < 3; i++) {
            middle[i] = 0.5f * (bounds.mins[i] + bounds.maxs[i]);
            diagonal += (bounds.maxs[i] - bounds.mins[i]) * (bounds.maxs[i] - bounds.mins[i]);
        }
        const collision::Vec3 center = ToWorld(model, middle);
        const float radius = 0.5f * Q_sqrtf(diagonal);
        const collision::Bounds reach{.mins = Plus(zone.mins, {-radius, -radius, -radius}), .maxs = Plus(zone.maxs, {radius, radius, radius})};
        if (!Inside(reach, center)) {
            continue;
        }
        // a door or a mover whole; a placed map's architecture around the view, as the world's, with its hierarchy: the
        // box in its frame holds the zone turned any way (half a diagonal of the cube, sqrt(3) times its half side)
        collision::Bounds box = bounds;
        if (model.subBsp != 0 && drawn->model == 0) {
            const collision::Vec3 local = ToModel(model, origin);
            constexpr float TURNED = DEBUG_REACH * 1.75f;
            box = {.mins = Plus(local, {-TURNED, -TURNED, -TURNED}), .maxs = Plus(local, {TURNED, TURNED, TURNED})};
            DrawHierarchy(view, debug, *drawn->map, box, &model);
        }
        debug.primitives.clear();
        drawn->map->Primitives(drawn->model, box, mask, debug.primitives);
        DrawPrimitives(view, debug, *drawn->mesh, *drawn->map, &model);
    }

    DrawTarget(view, world, subBsps, debug, mask);
    DrawTraces(view, debug, zone);
}

} // namespace

bool CM_DeleteCachedMap(bool bGuaranteedOkToDelete)
{
    bool bActuallyFreedSomething = false;

    if (bGuaranteedOkToDelete || !gbUsingCachedMapDataRightNow) {
        // dump cached disk image...
        if (gpvCachedMapDiskImage != nullptr) {
            Mem_Free(gpvCachedMapDiskImage);
            gpvCachedMapDiskImage = nullptr;

            bActuallyFreedSomething = true;
        }

        // force map loader to ignore cached internal BSP structures for next level CM_LoadMap() call...
        State().worldName.clear();
    }

    return bActuallyFreedSomething;
}

void CM_LoadMap(const char* name, bool clientload, int* checksum)
{
    if (name == nullptr || *name == '\0') {
        Q_Error(errorParm_t::ERR_DROP, "CM_LoadMap: NULL name");
    }
    Q_DPrintln("CM_LoadMap( {}, {:d} )", name, clientload);

    Maps& maps = State();
    if (maps.worldName == name && clientload) {
        if (checksum != nullptr) {
            *checksum = maps.worldChecksum;
        }
        return;
    }
    // the server loading the map it loaded last (a respawn), which it did not clear: kept, every door closed
    if (maps.worldName == name && maps.world) {
        maps.world->CloseAreaPortals();
        if (checksum != nullptr) {
            *checksum = maps.worldChecksum;
        }
        return;
    }

    // free old stuff
    CM_ClearMap();

    gbUsingCachedMapDataRightNow = true;
    maps.world = LoadClipMap(name, collision::MapKind::WORLD, &maps.worldChecksum);
    gbUsingCachedMapDataRightNow = false;
    if (checksum != nullptr) {
        *checksum = maps.worldChecksum;
    }

    maps.worldFile = name;
    maps.worldEntities = EntityString(name, *maps.world);
    maps.totalSubModels += maps.world->NumModels();

    // allow this to be cached if it is loaded by the server
    if (!clientload) {
        maps.worldName = name;
    }
}

bool CM_SameMap(const char* server)
{
    const Maps& maps = State();
    return server != nullptr && *server != '\0' && !maps.worldName.empty() && Q_stricmp(maps.worldName.c_str(), Q_Format("maps/{}.bsp", server).c_str()) == 0;
}

void CM_ClearMap()
{
    CM_FreeDebugSurface(); // its polygons are the map's

    Maps& maps = State();
    maps.turned.Clear();
    maps.world.reset();
    maps.worldFile.clear();
    maps.worldName.clear();
    maps.worldEntities.clear();
    maps.subBsps.clear();
    maps.totalSubModels = 0;
}

int CM_LoadSubBSP(const char* name, bool clientload)
{
    if (name == nullptr || *name == '\0') {
        Q_Error(errorParm_t::ERR_DROP, "CM_LoadMap: NULL name");
    }
    Maps& maps = State();
    int count = maps.world ? maps.world->NumModels() : 0;
    for (const SubBsp& sub : maps.subBsps) {
        if (Q_stricmp(name, sub.name.c_str()) == 0) {
            return count;
        }
        count += sub.map.NumModels();
    }

    if (maps.subBsps.size() == MAX_SUB_BSP) {
        Q_Error(errorParm_t::ERR_DROP, "CM_LoadSubBSP: too many unique sub BSPs");
    }
    Q_DPrintln("CM_LoadMap( {}, {:d} )", name, clientload);

    int checksum = 0;
    collision::ClipMap map = LoadClipMap(name, collision::MapKind::SUB_BSP, &checksum);
    if (maps.totalSubModels + map.NumModels() > collision::MAX_SUBMODELS) {
        Q_Error(errorParm_t::ERR_DROP, "CM_LoadSubBSP: {}: its {} models and the {} loaded before it are more than the {} a game may have", name,
                map.NumModels(), maps.totalSubModels, collision::MAX_SUBMODELS);
    }
    std::string entities = EntityString(name, map);
    maps.totalSubModels += map.NumModels();
    maps.turned.Clear();
    maps.subBsps.push_back({.name = clientload ? std::string() : std::string(name), .file = name, .map = std::move(map), .entityString = std::move(entities)});

    return count;
}

int CM_FindSubBSP(int modelIndex)
{
    const Maps& maps = State();
    int count = maps.world ? maps.world->NumModels() : 0;
    if (modelIndex < count) { // belongs to the main bsp
        return -1;
    }

    for (std::size_t i = 0; i < maps.subBsps.size(); i++) {
        count += maps.subBsps[i].map.NumModels();
        if (modelIndex < count) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

char* CM_SubBSPEntityString(int index)
{
    Maps& maps = State();
    if (index < 0 || std::cmp_greater_equal(index, maps.subBsps.size())) {
        Q_Error(errorParm_t::ERR_DROP, "CM_SubBSPEntityString: no sub-BSP {}, of the {} loaded (a model of the world names none)", index, maps.subBsps.size());
    }
    return maps.subBsps[static_cast<std::size_t>(index)].entityString.data();
}

clipHandle_t CM_InlineModel(int index)
{
    const Maps& maps = State();
    if (index < 0 || index >= maps.totalSubModels) {
        Q_Error(errorParm_t::ERR_DROP, "CM_InlineModel: bad number: {} >= {} (may need to re-BSP map?)", index, maps.totalSubModels);
    }
    return index;
}

int CM_NumInlineModels()
{
    const Maps& maps = State();
    return maps.world ? maps.world->NumModels() : 0;
}

contentsFlags_t CM_TotalMapContents()
{
    const Maps& maps = State();
    contentsFlags_t contents = contentsFlags_t::CONTENTS_BODY;
    if (maps.world) {
        contents |= maps.world->AllContents();
    }
    for (const SubBsp& sub : maps.subBsps) {
        contents |= sub.map.AllContents();
    }
    return contents;
}

char* CM_EntityString()
{
    Maps& maps = State();
    return maps.world ? maps.worldEntities.data() : nullptr;
}

int CM_LeafCluster(int leafnum)
{
    const Maps& maps = State();
    if (!maps.world || leafnum < 0 || leafnum >= maps.world->NumLeafs()) {
        Q_Error(errorParm_t::ERR_DROP, "CM_LeafCluster: bad number");
    }
    return maps.world->LeafCluster(leafnum);
}

int CM_LeafArea(int leafnum)
{
    const Maps& maps = State();
    if (!maps.world || leafnum < 0 || leafnum >= maps.world->NumLeafs()) {
        Q_Error(errorParm_t::ERR_DROP, "CM_LeafArea: bad number");
    }
    return maps.world->LeafArea(leafnum);
}

clipHandle_t CM_TempBoxModel(const vec3_t mins, const vec3_t maxs)
{
    State().box.SetBounds(ToVec3(mins), ToVec3(maxs));
    return BOX_MODEL_HANDLE;
}

clipHandle_t CM_TempBoxModel(const vec3_t mins, const vec3_t maxs, contentsFlags_t contents)
{
    State().box.SetBounds(ToVec3(mins), ToVec3(maxs), contents);
    return BOX_MODEL_HANDLE;
}

void CM_ModelBounds(clipHandle_t model, vec3_t mins, vec3_t maxs)
{
    const Target target = Resolve(model);
    const collision::Bounds bounds = target.map != nullptr ? target.map->ModelBounds(target.model) : State().box.GetBounds();
    CopyVec3(bounds.mins, mins);
    CopyVec3(bounds.maxs, maxs);
}

contentsFlags_t CM_ModelContents(clipHandle_t model)
{
    // the handle tells its map
    const Target target = Resolve(model);
    return target.map != nullptr ? target.map->ModelContents(target.model) : State().box.Contents();
}

bool CM_ModelClosesAreaPortals(clipHandle_t model)
{
    // the model's brushes, which do not change, rather than the entity's contents, which a game clears before or after
    // it opens the portal: the same answer when the entity opens it and when it closes it
    const Target target = Resolve(model);
    return target.map != nullptr && Any(target.map->ModelContents(target.model) & contentsFlags_t::CONTENTS_OPAQUE);
}

contentsFlags_t CM_PointContents(const vec3_t p, clipHandle_t model)
{
    Maps& maps = State();
    if (!maps.world) { // map not loaded
        return contentsFlags_t::CONTENTS_NONE;
    }
    const collision::Vec3 point = ToVec3(p);
    if (model == 0) {
        return maps.world->PointContents(point, 0);
    }
    const Target target = Resolve(model);
    return target.map != nullptr ? target.map->PointContents(point, target.model) : maps.box.PointContents(point);
}

contentsFlags_t CM_TransformedPointContents(const vec3_t p, clipHandle_t model, const vec3_t origin, const vec3_t angles)
{
    Maps& maps = State();
    if (!maps.world) { // map not loaded
        return contentsFlags_t::CONTENTS_NONE;
    }
    const collision::Vec3 point = ToVec3(p);
    const collision::Placement placement{.origin = ToVec3(origin), .angles = ToVec3(angles)};
    const Target target = Resolve(model);
    if (target.map == nullptr) {
        return maps.box.TransformedPointContents(point, placement);
    }
    const contentsFlags_t contents = target.map->TransformedPointContents(point, target.model, placement, maps.turned);
    PrintMessages(maps.turned.TakeMessages());
    return contents;
}

void CM_BoxTrace(trace_t* results, const vec3_t start, const vec3_t end, const vec3_t mins, const vec3_t maxs, clipHandle_t model, contentsFlags_t brushmask)
{
    CM_BoxTrace(results, start, end, mins, maxs, model, brushmask, nullptr);
}

void CM_BoxTrace(trace_t* results, const vec3_t start, const vec3_t end, const vec3_t mins, const vec3_t maxs, clipHandle_t model, contentsFlags_t brushmask,
                 contentsFlags_t* startContents)
{
    const Target target = Resolve(model);
    const collision::Sweep sweep{.start = ToVec3(start), .end = ToVec3(end), .mins = ToVec3(mins), .maxs = ToVec3(maxs), .mask = brushmask};
    if (target.map != nullptr) {
        if (startContents != nullptr) {
            target.map->Trace(*results, target.model, sweep, *startContents);
        }
        else {
            target.map->Trace(*results, target.model, sweep);
        }
        return;
    }

    const Maps& maps = State();
    if (!maps.world) { // map not loaded: nothing hit
        *results = trace_t{};
        results->fraction = 1;
        if (startContents != nullptr) {
            *startContents = contentsFlags_t::CONTENTS_NONE;
        }
        return;
    }
    traceDetails_t details;
    maps.box.Trace(*results, sweep, startContents != nullptr ? &details : nullptr);
    if (startContents != nullptr) {
        *startContents = details.startContents;
    }
}

void CM_TransformedBoxTrace(trace_t* results, const vec3_t start, const vec3_t end, const vec3_t mins, const vec3_t maxs, clipHandle_t model,
                            contentsFlags_t brushmask, const vec3_t origin, const vec3_t angles)
{
    CM_TransformedBoxTrace(results, start, end, mins, maxs, model, brushmask, origin, angles, nullptr);
}

void CM_TransformedBoxTrace(trace_t* results, const vec3_t start, const vec3_t end, const vec3_t mins, const vec3_t maxs, clipHandle_t model,
                            contentsFlags_t brushmask, const vec3_t origin, const vec3_t angles, traceDetails_t* details)
{
    const Target target = Resolve(model);
    const collision::Sweep sweep{.start = ToVec3(start), .end = ToVec3(end), .mins = ToVec3(mins), .maxs = ToVec3(maxs), .mask = brushmask};
    const collision::Placement placement{.origin = ToVec3(origin), .angles = ToVec3(angles)};
    Maps& maps = State();
    if (target.map != nullptr) {
        target.map->TransformedTrace(*results, target.model, sweep, placement, maps.turned, details);
        PrintMessages(maps.turned.TakeMessages());
        return;
    }

    if (!maps.world) { // map not loaded: nothing hit
        *results = trace_t{};
        results->fraction = 1;
        for (std::size_t i = 0; i < 3; i++) {
            results->endpos[i] = sweep.start[i] + (results->fraction * (sweep.end[i] - sweep.start[i]));
        }
        if (details != nullptr) {
            *details = traceDetails_t{};
        }
        return;
    }
    maps.box.TransformedTrace(*results, sweep, placement, details);
}

const byte* CM_ClusterPVS(int cluster)
{
    return CM_ClusterVisibility(cluster).data();
}

std::span<const std::uint8_t> CM_ClusterVisibility(int cluster)
{
    const Maps& maps = State();
    return maps.world ? maps.world->ClusterVisibility(cluster) : std::span<const std::uint8_t>();
}

int CM_PointLeafnum(const vec3_t p)
{
    const Maps& maps = State();
    if (!maps.world) { // map not loaded
        return 0;
    }
    return maps.world->PointLeaf(ToVec3(p));
}

int CM_BoxLeafnums(const vec3_t mins, const vec3_t maxs, int* boxList, int listsize, int* lastLeaf)
{
    const Maps& maps = State();
    if (!maps.world) { // map not loaded
        *lastLeaf = 0;
        return 0;
    }
    const collision::BoxLeafsResult leafs =
        maps.world->BoxLeafs({.mins = ToVec3(mins), .maxs = ToVec3(maxs)}, std::span<int>(boxList, static_cast<std::size_t>(listsize)));
    *lastLeaf = leafs.lastLeaf;
    return leafs.count;
}

void CM_AdjustAreaPortalState(int area1, int area2, bool open)
{
    if (area1 < 0 || area2 < 0) {
        return;
    }

    Maps& maps = State();
    if (!maps.world || area1 >= maps.world->NumAreas() || area2 >= maps.world->NumAreas()) {
        Q_Error(errorParm_t::ERR_DROP, "CM_ChangeAreaPortalState: bad area number");
    }

    if (!maps.world->AdjustAreaPortalState(area1, area2, open)) {
        Q_Error(errorParm_t::ERR_DROP, "CM_AdjustAreaPortalState: negative reference count");
    }
}

bool CM_AreasConnected(int area1, int area2)
{
    if (area1 < 0 || area2 < 0) {
        return false;
    }

    const Maps& maps = State();
    if (!maps.world || area1 >= maps.world->NumAreas() || area2 >= maps.world->NumAreas()) {
        Q_Error(errorParm_t::ERR_DROP, "area >= cmg.numAreas");
    }

    return maps.world->AreasConnected(area1, area2);
}

std::span<const int> CM_AreaPortals()
{
    const Maps& maps = State();
    return maps.world ? maps.world->AreaPortals() : std::span<const int>();
}

void CM_SetAreaPortals(std::span<const int> counts)
{
    Maps& maps = State();
    if (!maps.world || counts.size() != maps.world->AreaPortals().size()) {
        Q_Error(errorParm_t::ERR_DROP, "CM_SetAreaPortals: {} doors' counts for the map's {}", counts.size(),
                maps.world ? maps.world->AreaPortals().size() : 0);
    }
    maps.world->SetAreaPortals(counts);
}

int CM_WriteAreaBits(byte* buffer, int area)
{
    const Maps& maps = State();
    if (!maps.world) {
        return 0;
    }
    const auto bytes = static_cast<std::size_t>((maps.world->NumAreas() + 7) / 8);
    if (area == -1) {
        // CM_LeafArea's point in no area (a solid leaf): for debugging, send everything
        return maps.world->WriteAllAreaBits(std::span<byte>(buffer, bytes));
    }
    return maps.world->WriteAreaBits(std::span<byte>(buffer, bytes), area);
}

void CM_DrawDebugSurface(const debugDrawView_t* view)
{
    if (view->value != 1) {
        CM_FreeDebugSurface();
        CM_DrawBotAreas(view->polygon, view->value);
        return;
    }

    Maps& maps = State();
    if (!maps.world) {
        return;
    }
    if (!maps.debug.on) {
        TurnDebugOn(*maps.world, maps.worldFile, maps.debug);
    }
    DrawCollision(*view, *maps.world, maps.subBsps, maps.debug);
}

void CM_FreeDebugSurface()
{
    DebugDrawing& debug = State().debug;
    if (!debug.on) {
        return;
    }
    CM_RecordModuleTraces(false);
    debug = DebugDrawing{}; // its arrays' memory released
}

bool CM_DebugRecordsTraces()
{
    return State().debug.on;
}

void CM_DebugRecordTrace(const trace_t* trace, const vec3_t start, const vec3_t mins, const vec3_t maxs)
{
    DebugDrawing& debug = State().debug;
    if (debug.traces.empty()) { // only called while it is on, which allocates them
        return;
    }
    RecordedTrace& record = debug.traces[debug.nextTrace];
    debug.nextTrace = (debug.nextTrace + 1) % debug.traces.size();

    const bool hit = trace->fraction < 1.0f;
    record = {.start = ToVec3(start),
              .end = {trace->endpos[0], trace->endpos[1], trace->endpos[2]},
              .mins = ToVec3(mins),
              .maxs = ToVec3(maxs),
              .normal = hit ? collision::Vec3{trace->plane.normal[0], trace->plane.normal[1], trace->plane.normal[2]} : collision::Vec3{},
              .hit = hit,
              .startSolid = trace->startsolid != 0,
              .time = com_frameTime};
}
