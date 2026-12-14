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

// file.cpp -- a Ghoul2 model's files checked whole before the engines follow their numbers (file.h)

#include "file.h"
#include "skeleton.h"

#include <shared/rd-common/mdx_format.h>
#include <shared/qcommon/q_fileformats.h>

#include <fmt/format.h>
#include <fmt/base.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <climits>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>
#include <expected>
#include <span>
#include <string>

namespace ghoul2 {

namespace {

static_assert(std::endian::native == std::endian::little, "the files' numbers are little-endian, read as they lie");

// the bytes of a file's records, as the format lays them out
constexpr std::int64_t INT_BYTES = 4; // a number, and the alignment of the records after the frames
constexpr auto INDEX_BYTES = static_cast<std::int64_t>(BONE_INDEX_BYTES);
constexpr auto COMPRESSED_BYTES = static_cast<std::int64_t>(COMPRESSED_BONE_BYTES);
constexpr std::int64_t CORNERS = 3;              // a triangle's
constexpr std::int64_t TRIANGLE_BYTES = 12;      // mdxmTriangle_t: three ints
constexpr std::int64_t VERTEX_BYTES = 40;        // mdxmVertex_t, then its mdxmVertexTexCoord_t among the surface's
constexpr std::int64_t BONE_BYTES = 172;         // mdxaSkel_t without its children
constexpr std::int64_t SURFACE_INFO_BYTES = 144; // mdxmSurfHierarchy_t without its children
static_assert(sizeof(mdxmTriangle_t) == TRIANGLE_BYTES);
static_assert(sizeof(mdxmVertex_t) + sizeof(mdxmVertexTexCoord_t) == VERTEX_BYTES);
static_assert(offsetof(mdxaSkel_t, children) == BONE_BYTES);
static_assert(offsetof(mdxmSurfHierarchy_t, childIndexes) == SURFACE_INFO_BYTES);

// a record of the file from a byte, its first bytes copied (a record ending in a list, a bone's or a surface's
// children, without it); the caller has checked they lie within the file
template <typename T>
    requires std::is_trivially_copyable_v<T>
[[nodiscard]] T Read(std::span<const std::byte> file, std::int64_t at, std::int64_t bytes = sizeof(T)) noexcept
{
    assert(at >= 0 && bytes >= 0 && static_cast<std::size_t>(at) + static_cast<std::size_t>(bytes) <= file.size());
    T record{};
    const std::span<const std::byte> from = file.subspan(static_cast<std::size_t>(at), static_cast<std::size_t>(bytes));
    std::memcpy(&record, from.data(), from.size());
    return record;
}

[[nodiscard]] std::int64_t Int(std::span<const std::byte> file, std::int64_t at) noexcept
{
    return Read<std::int32_t>(file, at);
}

// where the n-th element of a table of offsets from tableAt lies
[[nodiscard]] std::int64_t Entry(std::span<const std::byte> file, std::int64_t tableAt, std::int64_t n) noexcept
{
    return tableAt + Int(file, tableAt + (n * INT_BYTES));
}

// a frame's index of a bone, its bytes from the least significant
[[nodiscard]] std::int64_t Index(std::span<const std::byte> file, std::int64_t at) noexcept
{
    constexpr auto bits = static_cast<std::uint32_t>(CHAR_BIT);
    const auto byte = [&](std::int64_t k) { return std::to_integer<std::uint32_t>(file[static_cast<std::size_t>(at + k)]); };
    return byte(0) | (byte(1) << bits) | (byte(2) << (2U * bits));
}

// a name stored in its MDX_NAME_LENGTH bytes ends within them
[[nodiscard]] bool Terminated(std::span<const char> name) noexcept
{
    return std::ranges::find(name, '\0') != name.end();
}

template <typename... T> [[nodiscard]] std::unexpected<std::string> Refused(fmt::format_string<T...> format, T&&... args)
{
    return std::unexpected(fmt::format(format, std::forward<T>(args)...));
}

// an element of a hierarchy (a bone, a surface) as the file lists it
struct Listed {
    std::int64_t parent = -1;
    std::int64_t children = 0; // the byte of its children's numbers
    std::int64_t numChildren = 0;
};

// a hierarchy's elements: their table of offsets from the header's end, then the elements one after the other, each
// its fixed part and its children's numbers
struct HierarchyPlace {
    std::int64_t table = 0;
    std::int64_t count = 0;
    std::int64_t fixedBytes = 0;
    std::int64_t maxDepth = 0; // the tree's
    std::string_view what;     // the elements' name in a refusal
};

struct Hierarchy {
    std::vector<Listed> elements;
    std::int64_t end = 0; // the byte after its last element
};

// what an element's own fields give the hierarchy
struct Links {
    std::int64_t parent = -1;
    std::int64_t numChildren = 0;
};

// a hierarchy whose parents are each another element or none (-1): each child listed by its parent, once, every element
// with a parent listed; from each element a root within maxDepth elements, itself counted (no loop)
[[nodiscard]] std::expected<void, std::string> CheckTree(std::span<const std::byte> file, std::span<const Listed> elements, std::string_view what,
                                                         std::int64_t maxDepth)
{
    const auto count = static_cast<std::int64_t>(elements.size());
    std::vector<bool> listed(elements.size(), false);
    for (std::int64_t i = 0; i < count; i++) {
        const Listed& element = elements[static_cast<std::size_t>(i)];
        for (std::int64_t c = 0; c < element.numChildren; c++) {
            const std::int64_t child = Int(file, element.children + (c * INT_BYTES));
            if (child < 0 || child >= count) {
                return Refused("{} {} lists child {}, out of the file's {}", what, i, child, count);
            }
            const auto at = static_cast<std::size_t>(child);
            if (elements[at].parent != i) {
                return Refused("{} {} lists child {}, whose parent is {}", what, i, child, elements[at].parent);
            }
            if (listed[at]) {
                return Refused("{} {} lists child {} twice", what, i, child);
            }
            listed[at] = true;
        }
    }
    // the depth of each element, found once: up to an element whose depth is known or a root, then down the same way
    std::vector<std::int64_t> depth(elements.size(), 0);
    for (std::int64_t i = 0; i < count; i++) {
        const Listed& element = elements[static_cast<std::size_t>(i)];
        if (element.parent != -1 && !listed[static_cast<std::size_t>(i)]) {
            return Refused("{} {} has parent {}, which does not list it", what, i, element.parent);
        }
        std::int64_t steps = 0;
        std::int64_t up = i;
        while (up != -1 && depth[static_cast<std::size_t>(up)] == 0) {
            if (++steps > maxDepth) {
                return Refused("{} {} lies more than {} deep, or its parents loop", what, i, maxDepth);
            }
            up = elements[static_cast<std::size_t>(up)].parent;
        }
        const std::int64_t total = steps + (up == -1 ? 0 : depth[static_cast<std::size_t>(up)]);
        if (total > maxDepth) {
            return Refused("{} {} lies more than {} deep, or its parents loop", what, i, maxDepth);
        }
        up = i;
        for (std::int64_t k = 0; k < steps; k++) {
            depth[static_cast<std::size_t>(up)] = total - k;
            up = elements[static_cast<std::size_t>(up)].parent;
        }
    }
    return {};
}

// a hierarchy's elements where place says, each found through its offset and lying after the one before it;
// read(at, index) checks an element's own fields (its names) and gives its links, which must name other elements;
// then the tree (CheckTree)
template <std::invocable<std::int64_t, std::int64_t> ReadLinks>
[[nodiscard]] std::expected<Hierarchy, std::string> ListHierarchy(std::span<const std::byte> file, const HierarchyPlace& place, const ReadLinks& read)
{
    const auto size = static_cast<std::int64_t>(file.size());
    std::int64_t at = place.table + (place.count * INT_BYTES);
    Hierarchy hierarchy{.elements = std::vector<Listed>(static_cast<std::size_t>(place.count)), .end = 0};
    for (std::int64_t i = 0; i < place.count; i++) {
        const std::int64_t found = Entry(file, place.table, i);
        if (found != at) {
            return Refused("{} {} lies at byte {}, not at {} after the one before it", place.what, i, found, at);
        }
        if (at + place.fixedBytes > size) {
            return Refused("{} {} ends at byte {}, past the file's {}", place.what, i, at + place.fixedBytes, size);
        }
        const std::expected<Links, std::string> links = read(at, i);
        if (!links) {
            return std::unexpected(links.error());
        }
        if (links->parent < -1 || links->parent >= place.count) {
            return Refused("{} {} names parent {}, out of the file's {}", place.what, i, links->parent, place.count);
        }
        if (links->parent == i) {
            return Refused("{} {} names itself as its parent", place.what, i);
        }
        if (links->numChildren < 0 || links->numChildren >= place.count) {
            return Refused("{} {} lists {} children, out of the file's {}", place.what, i, links->numChildren, place.count);
        }
        const std::int64_t children = at + place.fixedBytes;
        at = children + (links->numChildren * INT_BYTES);
        if (at > size) {
            return Refused("{} {} ends at byte {}, past the file's {}", place.what, i, at, size);
        }
        hierarchy.elements[static_cast<std::size_t>(i)] = {.parent = links->parent, .children = children, .numChildren = links->numChildren};
    }
    if (const std::expected<void, std::string> tree = CheckTree(file, hierarchy.elements, place.what, place.maxDepth); !tree) {
        return std::unexpected(tree.error());
    }
    hierarchy.end = at;
    return hierarchy;
}

// an animation's frames from framesAt: each frame's index of each bone into the compressed bones, which follow from the
// next multiple of INT_BYTES to the file's end
[[nodiscard]] std::expected<void, std::string> CheckFrames(std::span<const std::byte> file, const mdxaHeader_t& header, std::int64_t framesAt)
{
    const auto size = static_cast<std::int64_t>(file.size());
    if (header.ofsFrames != framesAt) {
        return Refused("its frames start at byte {}, not at {} after the bones", header.ofsFrames, framesAt);
    }
    const std::int64_t numBones = header.numBones;
    const std::int64_t indices = std::int64_t{header.numFrames} * numBones;
    const std::int64_t framesEnd = framesAt + (indices * INDEX_BYTES);
    if (framesEnd > size) {
        return Refused("its {} frames end at byte {}, past the file's {}", header.numFrames, framesEnd, size);
    }
    const std::int64_t pool = (framesEnd + INT_BYTES - 1) / INT_BYTES * INT_BYTES;
    if (header.ofsCompBonePool != pool) {
        return Refused("its compressed bones start at byte {}, not at {} after the frames", header.ofsCompBonePool, pool);
    }
    if (pool > size || (size - pool) % COMPRESSED_BYTES != 0) {
        return Refused("its compressed bones from byte {} to its end, byte {}, are not a whole number of {} bytes", pool, size, COMPRESSED_BYTES);
    }
    const std::int64_t compressed = (size - pool) / COMPRESSED_BYTES;
    for (std::int64_t k = 0; k < indices; k++) {
        const std::int64_t index = Index(file, framesAt + (k * INDEX_BYTES));
        if (index >= compressed) {
            return Refused("frame {} bone {} names compressed bone {}, out of the file's {}", k / numBones, k % numBones, index, compressed);
        }
    }
    return {};
}

// a mesh's surface at a byte within its level of detail
struct SurfacePlace {
    std::int64_t at = 0;
    std::int64_t lod = 0;
    std::int64_t index = 0;
    std::int64_t numBones = 0; // the file's
};

// a surface's header, then its triangles, vertices, texture coordinates and bone references one after the other, each
// index within its array: where it ends, or why it is refused
[[nodiscard]] std::expected<std::int64_t, std::string> CheckSurface(std::span<const std::byte> file, const SurfacePlace& p)
{
    const auto size = static_cast<std::int64_t>(file.size());
    constexpr auto headerBytes = static_cast<std::int64_t>(sizeof(mdxmSurface_t));
    if (p.at + headerBytes > size) {
        return Refused("LOD {} surface {} ends at byte {}, past the file's {}", p.lod, p.index, p.at + headerBytes, size);
    }
    const auto surface = Read<mdxmSurface_t>(file, p.at);
    if (surface.thisSurfaceIndex != p.index) {
        return Refused("LOD {} surface {} is numbered {}", p.lod, p.index, surface.thisSurfaceIndex);
    }
    if (surface.ofsHeader != -p.at) {
        return Refused("LOD {} surface {} names its header {} bytes away, not {}", p.lod, p.index, surface.ofsHeader, -p.at);
    }
    // fewer than the drawing's limits, which it stops the game at
    if (surface.numVerts < 0 || surface.numVerts >= SHADER_MAX_VERTEXES) {
        return Refused("LOD {} surface {} has {} vertices, out of 0 to {}", p.lod, p.index, surface.numVerts, SHADER_MAX_VERTEXES - 1);
    }
    if (surface.numTriangles < 0 || surface.numTriangles >= SHADER_MAX_INDEXES / CORNERS) {
        return Refused("LOD {} surface {} has {} triangles, out of 0 to {}", p.lod, p.index, surface.numTriangles, (SHADER_MAX_INDEXES / CORNERS) - 1);
    }
    if (surface.numBoneReferences < 0) {
        return Refused("LOD {} surface {} has {} bone references", p.lod, p.index, surface.numBoneReferences);
    }
    const std::int64_t triangles = headerBytes;
    const std::int64_t vertices = triangles + (surface.numTriangles * TRIANGLE_BYTES);
    const std::int64_t references = vertices + (surface.numVerts * VERTEX_BYTES);
    const std::int64_t end = references + (surface.numBoneReferences * INT_BYTES);
    if (surface.ofsTriangles != triangles) {
        return Refused("LOD {} surface {}'s triangles start at its byte {}, not at {} after its header", p.lod, p.index, surface.ofsTriangles, triangles);
    }
    if (surface.ofsVerts != vertices) {
        return Refused("LOD {} surface {}'s vertices start at its byte {}, not at {} after its triangles", p.lod, p.index, surface.ofsVerts, vertices);
    }
    if (surface.ofsBoneReferences != references) {
        return Refused("LOD {} surface {}'s bone references start at its byte {}, not at {} after its vertices", p.lod, p.index, surface.ofsBoneReferences,
                       references);
    }
    if (surface.ofsEnd != end) {
        return Refused("LOD {} surface {} ends at its byte {}, not at {} after its bone references", p.lod, p.index, surface.ofsEnd, end);
    }
    if (p.at + end > size) {
        return Refused("LOD {} surface {} ends at byte {}, past the file's {}", p.lod, p.index, p.at + end, size);
    }

    for (std::int64_t corner = 0; corner < std::int64_t{surface.numTriangles} * CORNERS; corner++) {
        const std::int64_t vertex = Int(file, p.at + triangles + (corner * INT_BYTES));
        if (vertex < 0 || vertex >= surface.numVerts) {
            return Refused("LOD {} surface {} triangle {} names vertex {}, out of its {}", p.lod, p.index, corner / CORNERS, vertex, surface.numVerts);
        }
    }
    for (std::int64_t v = 0; v < surface.numVerts; v++) {
        const auto vertex = Read<mdxmVertex_t>(file, p.at + vertices + (v * static_cast<std::int64_t>(sizeof(mdxmVertex_t))));
        const int weights = G2_GetVertWeights(&vertex);
        for (int w = 0; w < weights; w++) {
            const int reference = G2_GetVertBoneIndex(&vertex, w);
            if (reference >= surface.numBoneReferences) {
                return Refused("LOD {} surface {} vertex {} names bone reference {}, out of its {}", p.lod, p.index, v, reference, surface.numBoneReferences);
            }
        }
    }
    for (std::int64_t r = 0; r < surface.numBoneReferences; r++) {
        const std::int64_t bone = Int(file, p.at + references + (r * INT_BYTES));
        if (bone < 0 || bone >= p.numBones) {
            return Refused("LOD {} surface {} bone reference {} names bone {}, out of the file's {}", p.lod, p.index, r, bone, p.numBones);
        }
    }
    return p.at + end;
}

// a mesh's levels of detail from lodsAt one after the other, the last ending the file: each its end's offset, its
// surfaces' offsets, then its surfaces (CheckSurface)
[[nodiscard]] std::expected<void, std::string> CheckLevelsOfDetail(std::span<const std::byte> file, const mdxmHeader_t& header, std::int64_t lodsAt)
{
    const auto size = static_cast<std::int64_t>(file.size());
    if (header.ofsLODs != lodsAt) {
        return Refused("its levels of detail start at byte {}, not at {} after the surfaces' hierarchy", header.ofsLODs, lodsAt);
    }
    const std::int64_t numSurfaces = header.numSurfaces;
    std::int64_t at = lodsAt;
    for (std::int64_t lod = 0; lod < header.numLODs; lod++) {
        const std::int64_t start = at;
        const std::int64_t table = start + static_cast<std::int64_t>(sizeof(mdxmLOD_t));
        at = table + (numSurfaces * INT_BYTES);
        if (at > size) {
            return Refused("LOD {}'s surfaces' offsets end at byte {}, past the file's {}", lod, at, size);
        }
        for (std::int64_t s = 0; s < numSurfaces; s++) {
            const std::int64_t found = Entry(file, table, s);
            if (found != at) {
                return Refused("LOD {} surface {} lies at byte {}, not at {} after the one before it", lod, s, found, at);
            }
            const std::expected<std::int64_t, std::string> surfaceEnd = CheckSurface(file, {.at = at, .lod = lod, .index = s, .numBones = header.numBones});
            if (!surfaceEnd) {
                return std::unexpected(surfaceEnd.error());
            }
            at = *surfaceEnd;
        }
        const std::int64_t lodEnd = start + Int(file, start);
        if (lodEnd != at) {
            return Refused("LOD {} ends at byte {}, not at {} after its surfaces", lod, lodEnd, at);
        }
    }
    if (at != size) {
        return Refused("its levels of detail end at byte {}, not at its end, byte {}", at, size);
    }
    return {};
}

// an MD3 file's records, as Quake III's format lays them out (md3Header_t and the rest)
constexpr std::size_t MD3_NAME_BYTES = 64;      // MAX_QPATH
constexpr std::int64_t MD3_FRAME_BYTES = 56;    // md3Frame_t
constexpr std::int64_t MD3_TAG_BYTES = 112;     // md3Tag_t
constexpr std::int64_t MD3_SHADER_BYTES = 68;   // md3Shader_t
constexpr std::int64_t MD3_TRIANGLE_BYTES = 12; // md3Triangle_t
constexpr std::int64_t MD3_TEXTURE_BYTES = 8;   // md3St_t
constexpr std::int64_t MD3_VERTEX_BYTES = 8;    // md3XyzNormal_t

struct Md3Header {
    std::int32_t ident = 0;
    std::int32_t version = 0;
    std::array<char, MD3_NAME_BYTES> name{};
    std::int32_t flags = 0;
    std::int32_t numFrames = 0;
    std::int32_t numTags = 0;
    std::int32_t numSurfaces = 0;
    std::int32_t numSkins = 0;
    std::int32_t ofsFrames = 0;
    std::int32_t ofsTags = 0;
    std::int32_t ofsSurfaces = 0;
    std::int32_t ofsEnd = 0;
};
static_assert(sizeof(Md3Header) == 108);

struct Md3Surface {
    std::int32_t ident = 0;
    std::array<char, MD3_NAME_BYTES> name{};
    std::int32_t flags = 0;
    std::int32_t numFrames = 0;
    std::int32_t numShaders = 0;
    std::int32_t numVerts = 0;
    std::int32_t numTriangles = 0;
    std::int32_t ofsTriangles = 0;
    std::int32_t ofsShaders = 0;
    std::int32_t ofsSt = 0;
    std::int32_t ofsXyzNormals = 0;
    std::int32_t ofsEnd = 0;
};
static_assert(sizeof(Md3Surface) == 108);

// an MD3's frame: its bounds, its origin and its radius, then its name
constexpr std::int64_t MD3_FRAME_FLOATS = 10;
// a tag's origin and axes, after its name
constexpr std::int64_t MD3_TAG_FLOATS = 12;

// the offsets the loader and the drawing follow to their records (ints and floats): aligned on 4 bytes
[[nodiscard]] bool Aligned(std::int64_t offset) noexcept
{
    return offset % INT_BYTES == 0;
}

// a float of the file neither infinite nor NaN (its exponent's bits not all set)
[[nodiscard]] bool Finite(std::span<const std::byte> file, std::int64_t at) noexcept
{
    constexpr std::uint32_t exponent = 0x7F800000U;
    return (std::bit_cast<std::uint32_t>(Read<float>(file, at)) & exponent) != exponent;
}

// count floats after each of records records, each recordBytes long from at, skip bytes into it: the first not finite,
// or none (-1)
struct FloatRecords {
    std::int64_t at = 0;
    std::int64_t count = 0;
    std::int64_t recordBytes = 0;
    std::int64_t skip = 0;
    std::int64_t floats = 0;
};
[[nodiscard]] std::int64_t FirstNotFinite(std::span<const std::byte> file, const FloatRecords& r) noexcept
{
    for (std::int64_t i = 0; i < r.count; i++) {
        for (std::int64_t k = 0; k < r.floats; k++) {
            if (!Finite(file, r.at + (i * r.recordBytes) + r.skip + (k * INT_BYTES))) {
                return i;
            }
        }
    }
    return -1;
}

// a run of bytes a part of the file holds, empty when it holds none
struct Run {
    std::int64_t start = 0;
    std::int64_t end = 0;
    std::string_view what;
};

// the runs within their owner's (whose name the refusal gives), each apart from the others: nothing, or why not
[[nodiscard]] std::expected<void, std::string> CheckRuns(std::span<const Run> runs, const Run& owner)
{
    const std::int64_t from = owner.start;
    const std::int64_t to = owner.end;
    const std::string_view where = owner.what;
    for (std::size_t i = 0; i < runs.size(); i++) {
        const Run& a = runs[i];
        if (a.start == a.end) {
            continue;
        }
        if (a.start < from || a.end > to) {
            return Refused("{}'s {} lie from byte {} to {}, out of {} to {}", where, a.what, a.start, a.end, from, to);
        }
        for (std::size_t j = 0; j < i; j++) {
            const Run& b = runs[j];
            if (b.start != b.end && a.start < b.end && b.start < a.end) {
                return Refused("{}'s {} and its {} overlap (bytes {} to {} and {} to {})", where, b.what, a.what, b.start, b.end, a.start, a.end);
            }
        }
    }
    return {};
}

// records each starting with a name of MD3_NAME_BYTES, one after the other
struct NamedRecords {
    std::int64_t at = 0;
    std::int64_t count = 0;
    std::int64_t recordBytes = 0;
    std::string_view what; // the records' name in a refusal
};

// each record's name ends within its bytes: nothing, or the first that does not
[[nodiscard]] std::expected<void, std::string> CheckNames(std::span<const std::byte> file, const NamedRecords& records)
{
    for (std::int64_t i = 0; i < records.count; i++) {
        const std::span<const std::byte> name = file.subspan(static_cast<std::size_t>(records.at + (i * records.recordBytes)), MD3_NAME_BYTES);
        if (std::ranges::find(name, std::byte{0}) == name.end()) {
            return Refused("{} {}'s name has no end within its {} bytes", records.what, i, MD3_NAME_BYTES);
        }
    }
    return {};
}

// an MD3's surface at a byte of the surfaces, which end at end
struct Md3SurfacePlace {
    std::int64_t at = 0;
    std::int64_t index = 0;
    std::int64_t numFrames = 0; // the file's
    std::int64_t end = 0;
};

// an MD3's surface at a byte, numbered index: where it ends, or why it is refused
[[nodiscard]] std::expected<std::int64_t, std::string> CheckMd3Surface(std::span<const std::byte> file, const Md3SurfacePlace& p)
{
    const std::int64_t at = p.at;
    const std::int64_t index = p.index;
    const std::int64_t numFrames = p.numFrames;
    const std::int64_t end = p.end;
    constexpr auto headerBytes = static_cast<std::int64_t>(sizeof(Md3Surface));
    if (at + headerBytes > end) {
        return Refused("surface {} ends at byte {}, past the surfaces' end {}", index, at + headerBytes, end);
    }
    const auto surface = Read<Md3Surface>(file, at);
    if (!Terminated(surface.name)) {
        return Refused("surface {}'s name has no end within its {} bytes", index, MD3_NAME_BYTES);
    }
    if (surface.numFrames != numFrames) {
        return Refused("surface {} has {} frames, not the file's {}", index, surface.numFrames, numFrames);
    }
    if (surface.numShaders < 0) {
        return Refused("surface {} has {} shaders", index, surface.numShaders);
    }
    if (surface.numVerts < 0 || surface.numVerts >= SHADER_MAX_VERTEXES) {
        return Refused("surface {} has {} vertices, out of 0 to {}", index, surface.numVerts, SHADER_MAX_VERTEXES - 1);
    }
    if (surface.numTriangles < 0 || surface.numTriangles >= SHADER_MAX_INDEXES / CORNERS) {
        return Refused("surface {} has {} triangles, out of 0 to {}", index, surface.numTriangles, (SHADER_MAX_INDEXES / CORNERS) - 1);
    }
    if (surface.ofsEnd < headerBytes || at + surface.ofsEnd > end) {
        return Refused("surface {} ends at its byte {}, out of {} to the surfaces' end {}", index, surface.ofsEnd, headerBytes, end - at);
    }
    const std::array<std::pair<std::int32_t, std::string_view>, 5> offsets{{{surface.ofsShaders, "shaders"},
                                                                            {surface.ofsTriangles, "triangles"},
                                                                            {surface.ofsSt, "texture coordinates"},
                                                                            {surface.ofsXyzNormals, "vertices"},
                                                                            {surface.ofsEnd, "end"}}};
    for (const auto& [offset, what] : offsets) {
        if (!Aligned(offset)) {
            return Refused("surface {}'s {} at its byte {}, not a multiple of 4", index, what, offset);
        }
    }
    const std::int64_t triangles = at + surface.ofsTriangles;
    const std::int64_t shaders = at + surface.ofsShaders;
    const std::array<Run, 4> runs{{
        {.start = shaders, .end = shaders + (surface.numShaders * MD3_SHADER_BYTES), .what = "shaders"},
        {.start = triangles, .end = triangles + (surface.numTriangles * MD3_TRIANGLE_BYTES), .what = "triangles"},
        {.start = at + surface.ofsSt, .end = at + surface.ofsSt + (surface.numVerts * MD3_TEXTURE_BYTES), .what = "texture coordinates"},
        {.start = at + surface.ofsXyzNormals,
         .end = at + surface.ofsXyzNormals + (std::int64_t{surface.numVerts} * numFrames * MD3_VERTEX_BYTES),
         .what = "vertices"},
    }};
    if (const std::expected<void, std::string> apart =
            CheckRuns(runs, {.start = at + headerBytes, .end = at + surface.ofsEnd, .what = fmt::format("surface {}", index)});
        !apart) {
        return std::unexpected(apart.error());
    }
    if (const std::expected<void, std::string> named =
            CheckNames(file, {.at = shaders, .count = surface.numShaders, .recordBytes = MD3_SHADER_BYTES, .what = fmt::format("surface {} shader", index)});
        !named) {
        return std::unexpected(named.error());
    }
    for (std::int64_t corner = 0; corner < std::int64_t{surface.numTriangles} * CORNERS; corner++) {
        const std::int64_t vertex = Int(file, triangles + (corner * INT_BYTES));
        if (vertex < 0 || vertex >= surface.numVerts) {
            return Refused("surface {} triangle {} names vertex {}, out of its {}", index, corner / CORNERS, vertex, surface.numVerts);
        }
    }
    return at + surface.ofsEnd;
}

} // namespace

std::expected<void, std::string> CheckAnimationFile(std::span<const std::byte> file)
{
    const auto size = static_cast<std::int64_t>(file.size());
    constexpr auto headerBytes = static_cast<std::int64_t>(sizeof(mdxaHeader_t));
    if (size < headerBytes) {
        return Refused("its {} bytes are fewer than its header's {}", size, headerBytes);
    }
    const auto header = Read<mdxaHeader_t>(file, 0);
    if (header.ident != MDXA_IDENT) {
        return Refused("its identifier {:#x} is not an animation's", header.ident);
    }
    if (header.version != MDXA_VERSION) {
        return Refused("its version {} is not {}", header.version, MDXA_VERSION);
    }
    if (!Terminated(header.name)) {
        return Refused("its name has no end within its {} bytes", MDX_NAME_LENGTH);
    }
    if (header.ofsEnd != size) {
        return Refused("it ends at byte {} by its header, not at its size {}", header.ofsEnd, size);
    }
    if (header.numBones < 1 || header.numBones > MAX_BONES) {
        return Refused("its {} bones are out of 1 to {}", header.numBones, MAX_BONES);
    }
    if (header.numFrames < 1) {
        return Refused("its {} frames are fewer than 1", header.numFrames);
    }
    if (header.numFrames >= FRAMES_LIMIT) {
        return Refused("its {} frames are more than {}", header.numFrames, FRAMES_LIMIT - 1);
    }
    // the bones' offsets from the header's end, then the bones
    // no loop: a bone at most numBones deep
    const HierarchyPlace place{.table = headerBytes, .count = header.numBones, .fixedBytes = BONE_BYTES, .maxDepth = header.numBones, .what = "bone"};
    const std::int64_t bonesAt = place.table + (place.count * INT_BYTES);
    if (bonesAt > size) {
        return Refused("its bones' offsets end at byte {}, past the file's {}", bonesAt, size);
    }
    if (header.ofsSkel != bonesAt) {
        return Refused("its bones start at byte {}, not at {} after their offsets", header.ofsSkel, bonesAt);
    }
    const std::expected<Hierarchy, std::string> bones = ListHierarchy(file, place, [&](std::int64_t at, std::int64_t i) -> std::expected<Links, std::string> {
        const auto bone = Read<mdxaSkel_t>(file, at, BONE_BYTES);
        if (!Terminated(bone.name)) {
            return Refused("bone {}'s name has no end within its {} bytes", i, MDX_NAME_LENGTH);
        }
        if (bone.name[0] == '\0') { // a bone is found by its name
            return Refused("bone {} has no name", i);
        }
        return Links{.parent = bone.parent, .numChildren = bone.numChildren};
    });
    if (!bones) {
        return std::unexpected(bones.error());
    }
    return CheckFrames(file, header, bones->end);
}

std::expected<void, std::string> CheckMeshFile(std::span<const std::byte> file)
{
    const auto size = static_cast<std::int64_t>(file.size());
    constexpr auto headerBytes = static_cast<std::int64_t>(sizeof(mdxmHeader_t));
    if (size < headerBytes) {
        return Refused("its {} bytes are fewer than its header's {}", size, headerBytes);
    }
    const auto header = Read<mdxmHeader_t>(file, 0);
    if (header.ident != MDXM_IDENT) {
        return Refused("its identifier {:#x} is not a mesh's", header.ident);
    }
    if (header.version != MDXM_VERSION) {
        return Refused("its version {} is not {}", header.version, MDXM_VERSION);
    }
    if (!Terminated(header.name)) {
        return Refused("its name has no end within its {} bytes", MDX_NAME_LENGTH);
    }
    if (!Terminated(header.animName)) {
        return Refused("its animation's name has no end within its {} bytes", MDX_NAME_LENGTH);
    }
    if (header.ofsEnd != size) {
        return Refused("it ends at byte {} by its header, not at its size {}", header.ofsEnd, size);
    }
    if (header.numSurfaces < 1) {
        return Refused("its {} surfaces are fewer than 1", header.numSurfaces);
    }
    if (header.numLODs < 1 || header.numLODs > MAX_LEVELS_OF_DETAIL) {
        return Refused("its {} levels of detail are out of 1 to {}", header.numLODs, MAX_LEVELS_OF_DETAIL);
    }
    // the surfaces' offsets from the header's end, then their hierarchy
    const HierarchyPlace place{
        .table = headerBytes, .count = header.numSurfaces, .fixedBytes = SURFACE_INFO_BYTES, .maxDepth = MAX_SURFACE_DEPTH, .what = "surface"};
    const std::int64_t hierarchyAt = place.table + (place.count * INT_BYTES);
    if (hierarchyAt > size) {
        return Refused("its surfaces' offsets end at byte {}, past the file's {}", hierarchyAt, size);
    }
    if (header.ofsSurfHierarchy != hierarchyAt) {
        return Refused("its surfaces' hierarchy starts at byte {}, not at {} after their offsets", header.ofsSurfHierarchy, hierarchyAt);
    }
    const std::expected<Hierarchy, std::string> surfaces =
        ListHierarchy(file, place, [&](std::int64_t at, std::int64_t i) -> std::expected<Links, std::string> {
            const auto info = Read<mdxmSurfHierarchy_t>(file, at, SURFACE_INFO_BYTES);
            if (!Terminated(info.name)) {
                return Refused("surface {}'s name has no end within its {} bytes", i, MDX_NAME_LENGTH);
            }
            if (!Terminated(info.shader)) {
                return Refused("surface {}'s shader has no end within its {} bytes", i, MDX_NAME_LENGTH);
            }
            return Links{.parent = info.parentIndex, .numChildren = info.numChildren};
        });
    if (!surfaces) {
        return std::unexpected(surfaces.error());
    }
    return CheckLevelsOfDetail(file, header, surfaces->end);
}

std::expected<void, std::string> CheckMd3File(std::span<const std::byte> file)
{
    const auto size = static_cast<std::int64_t>(file.size());
    constexpr auto headerBytes = static_cast<std::int64_t>(sizeof(Md3Header));
    if (size < headerBytes) {
        return Refused("its {} bytes are fewer than its header's {}", size, headerBytes);
    }
    const auto header = Read<Md3Header>(file, 0);
    if (header.ident != MD3_IDENT) {
        return Refused("its identifier {:#x} is not an MD3's", header.ident);
    }
    if (header.version != MD3_VERSION) {
        return Refused("its version {} is not {}", header.version, MD3_VERSION);
    }
    if (!Terminated(header.name)) {
        return Refused("its name has no end within its {} bytes", MD3_NAME_BYTES);
    }
    if (header.ofsEnd != size) {
        return Refused("it ends at byte {} by its header, not at its size {}", header.ofsEnd, size);
    }
    if (header.numFrames < 1) {
        return Refused("its {} frames are fewer than 1", header.numFrames);
    }
    if (header.numTags < 0) {
        return Refused("it has {} tags", header.numTags);
    }
    // the frames, and the tags of a frame, held within the file's bytes: their tables' sizes then counted without overflow
    if (header.numFrames > size / MD3_FRAME_BYTES) {
        return Refused("its {} frames hold more than its {} bytes", header.numFrames, size);
    }
    if (header.numTags > size / MD3_TAG_BYTES) {
        return Refused("its {} tags hold more than its {} bytes", header.numTags, size);
    }
    if (header.numSurfaces < 0) {
        return Refused("it has {} surfaces", header.numSurfaces);
    }
    const std::array<std::pair<std::int32_t, std::string_view>, 3> offsets{
        {{header.ofsFrames, "frames"}, {header.ofsTags, "tags"}, {header.ofsSurfaces, "surfaces"}}};
    for (const auto& [offset, what] : offsets) {
        if (!Aligned(offset)) {
            return Refused("its {} start at byte {}, not a multiple of 4", what, offset);
        }
    }
    const std::int64_t numFrames = header.numFrames;
    const std::int64_t tags = std::int64_t{header.numTags} * numFrames;
    const std::array<Run, 2> tables{{
        {.start = header.ofsFrames, .end = header.ofsFrames + (numFrames * MD3_FRAME_BYTES), .what = "frames"},
        {.start = header.ofsTags, .end = header.ofsTags + (tags * MD3_TAG_BYTES), .what = "tags"},
    }};
    if (const std::expected<void, std::string> apart = CheckRuns(tables, {.start = headerBytes, .end = size, .what = "the file"}); !apart) {
        return std::unexpected(apart.error());
    }
    // the tags' names, which the tags are looked up by (the frames' are read by nothing)
    if (const std::expected<void, std::string> named = CheckNames(file, {.at = header.ofsTags, .count = tags, .recordBytes = MD3_TAG_BYTES, .what = "tag"});
        !named) {
        return std::unexpected(named.error());
    }
    // the frames' and the tags' floats finite: the drawing turns a frame's radius into a level of detail (an int), the
    // game places its models on the tags
    if (const std::int64_t frame =
            FirstNotFinite(file, {.at = header.ofsFrames, .count = numFrames, .recordBytes = MD3_FRAME_BYTES, .skip = 0, .floats = MD3_FRAME_FLOATS});
        frame >= 0) {
        return Refused("frame {} has a float that is not finite", frame);
    }
    if (const std::int64_t tag = FirstNotFinite(
            file,
            {.at = header.ofsTags, .count = tags, .recordBytes = MD3_TAG_BYTES, .skip = static_cast<std::int64_t>(MD3_NAME_BYTES), .floats = MD3_TAG_FLOATS});
        tag >= 0) {
        return Refused("tag {} has a float that is not finite", tag);
    }
    // the surfaces one after the other from the first, apart from the frames and the tags
    if (header.ofsSurfaces < headerBytes || header.ofsSurfaces > size) {
        return Refused("its surfaces start at byte {}, out of {} to {}", header.ofsSurfaces, headerBytes, size);
    }
    std::int64_t at = header.ofsSurfaces;
    for (std::int64_t s = 0; s < header.numSurfaces; s++) {
        const std::expected<std::int64_t, std::string> surfaceEnd = CheckMd3Surface(file, {.at = at, .index = s, .numFrames = numFrames, .end = size});
        if (!surfaceEnd) {
            return std::unexpected(surfaceEnd.error());
        }
        at = *surfaceEnd;
    }
    const std::array<Run, 3> parts{{tables[0], tables[1], {.start = header.ofsSurfaces, .end = at, .what = "surfaces"}}};
    return CheckRuns(parts, {.start = headerBytes, .end = size, .what = "the file"});
}

} // namespace ghoul2
