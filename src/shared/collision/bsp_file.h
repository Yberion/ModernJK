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

#pragma once

// bsp_file.h -- the records of a map's file (Raven's BSP, "RBSP" version 1) the collision reads, as they are written
// there: little-endian, without padding. The loader copies them out of the file's bytes (load.cpp), the debug drawing
// reads the shaders' names again (debug.cpp).

#include <shared/qcommon/q_fileformats.h>

#include <fmt/format.h>

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <expected>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace collision::detail::bsp {

static_assert(std::endian::native == std::endian::little, "the map's file is read as it is written, little-endian");

struct Lump {
    std::int32_t fileofs = 0;
    std::int32_t filelen = 0;
};

struct Header {
    std::int32_t ident = 0;
    std::int32_t version = 0;
    std::array<Lump, std::to_underlying(bspLump_t::HEADER_LUMPS)> lumps{};
};
static_assert(sizeof(Header) == 152);

struct Shader {
    std::array<char, 64> shader{};
    std::uint32_t surfaceFlags = 0;
    std::uint32_t contentFlags = 0;
};
static_assert(sizeof(Shader) == 72);

struct Plane {
    std::array<float, 3> normal{};
    float dist = 0.0f;
};
static_assert(sizeof(Plane) == 16);

struct Node {
    std::int32_t planeNum = 0;
    std::array<std::int32_t, 2> children{}; // negative numbers are -(leafs+1), not nodes
    std::array<std::int32_t, 3> mins{};     // for the renderer's culling
    std::array<std::int32_t, 3> maxs{};
};
static_assert(sizeof(Node) == 36);

struct Leaf {
    std::int32_t cluster = 0; // -1: opaque, in no cluster
    std::int32_t area = 0;
    std::array<std::int32_t, 3> mins{}; // for the renderer's culling
    std::array<std::int32_t, 3> maxs{};
    std::int32_t firstLeafSurface = 0;
    std::int32_t numLeafSurfaces = 0;
    std::int32_t firstLeafBrush = 0;
    std::int32_t numLeafBrushes = 0;
};
static_assert(sizeof(Leaf) == 48);

struct BrushSide {
    std::int32_t planeNum = 0; // positive plane side faces out of the leaf
    std::int32_t shaderNum = 0;
    std::int32_t drawSurfNum = 0;
};
static_assert(sizeof(BrushSide) == 12);

struct Brush {
    std::int32_t firstSide = 0;
    std::int32_t numSides = 0;
    std::int32_t shaderNum = 0; // the shader that determines the contents flags
};
static_assert(sizeof(Brush) == 12);

struct Model {
    std::array<float, 3> mins{};
    std::array<float, 3> maxs{};
    std::int32_t firstSurface = 0;
    std::int32_t numSurfaces = 0;
    std::int32_t firstBrush = 0;
    std::int32_t numBrushes = 0;
};
static_assert(sizeof(Model) == 40);

struct DrawVert {
    std::array<float, 3> xyz{};
    std::array<float, 2> st{};
    std::array<float, static_cast<std::size_t>(MAXLIGHTMAPS) * 2> lightmap{};
    std::array<float, 3> normal{};
    std::array<std::uint8_t, static_cast<std::size_t>(MAXLIGHTMAPS) * 4> color{};
};
static_assert(sizeof(DrawVert) == 80);

enum class SurfaceType : std::int32_t {
    BAD,
    PLANAR,
    PATCH,
    TRIANGLE_SOUP,
    FLARE,
};

struct Surface {
    std::int32_t shaderNum = 0;
    std::int32_t fogNum = 0;
    SurfaceType surfaceType = SurfaceType::BAD;
    std::int32_t firstVert = 0;
    std::int32_t numVerts = 0;
    std::int32_t firstIndex = 0;
    std::int32_t numIndexes = 0;
    std::array<std::uint8_t, MAXLIGHTMAPS> lightmapStyles{};
    std::array<std::uint8_t, MAXLIGHTMAPS> vertexStyles{};
    std::array<std::int32_t, MAXLIGHTMAPS> lightmapNum{};
    std::array<std::int32_t, MAXLIGHTMAPS> lightmapX{};
    std::array<std::int32_t, MAXLIGHTMAPS> lightmapY{};
    std::int32_t lightmapWidth = 0;
    std::int32_t lightmapHeight = 0;
    std::array<float, 3> lightmapOrigin{};
    std::array<std::array<float, 3>, 3> lightmapVecs{}; // for patches, [0] and [1] are lodbounds
    std::int32_t patchWidth = 0;
    std::int32_t patchHeight = 0;
};
static_assert(sizeof(Surface) == 148);

// a lump's records copied out of the file, byte for byte
template <typename Record>
    requires std::is_trivially_copyable_v<Record>
[[nodiscard]] std::expected<std::vector<Record>, std::string> ReadRecords(std::span<const std::byte> file, const Lump& lump, std::string_view what)
{
    if (lump.fileofs < 0 || lump.filelen < 0 || static_cast<std::size_t>(lump.fileofs) + static_cast<std::size_t>(lump.filelen) > file.size()) {
        return std::unexpected(fmt::format("{}: lump out of the file", what));
    }
    const auto length = static_cast<std::size_t>(lump.filelen);
    if (length % sizeof(Record) != 0) {
        return std::unexpected(fmt::format("{}: funny lump size", what));
    }
    std::vector<Record> records(length / sizeof(Record));
    if (length != 0) { // an empty vector's data() may be null, which memcpy may not be given even for no byte
        std::memcpy(records.data(), file.subspan(static_cast<std::size_t>(lump.fileofs)).data(), length);
    }
    return records;
}

} // namespace collision::detail::bsp
