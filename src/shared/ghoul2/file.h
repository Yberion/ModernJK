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

// A Ghoul2 model's files (mdx_format.h), a mesh (.glm) and its animation (.gla), checked whole before the engines
// follow their numbers: every offset, count and index they hold, each element where the format places it (the order
// Raven's Carcass and the Blender exporter write: the tables, then the elements one after the other, the file ending
// with the last), each hierarchy a tree, each index within its array; a malformed file refused with the element, its
// number, the value and the array. A file comes from any pk3 a server or a player adds. The renderers' other meshes,
// the MD3 files, checked with them: every array within the file and apart from the others, each index within its array.
#pragma once

#include <cstddef>
#include <cstdint>
#include <expected>
#include <span>
#include <string>

namespace ghoul2 {

// an MD3 file's identifier, its first four bytes "IDP3" read as a little-endian number
inline constexpr std::int32_t MD3_IDENT = 0x33504449;

// the bones an animation may hold: the ragdoll's tables have as many entries, one per bone number (the game's files: 53
// at most)
inline constexpr int MAX_BONES = 256;

// the levels of detail a mesh may have: the engines' gore marks keep their texture coordinates in a table of as many
// (MAX_LODS; the game's files: 4 at most)
inline constexpr int MAX_LEVELS_OF_DETAIL = 8;

// the surfaces from a mesh's root to its deepest, both counted: the engines walk the hierarchy recursively (the game's
// files: 9 at most)
inline constexpr int MAX_SURFACE_DEPTH = 256;

// an animation's file whole (mdxaHeader_t): nothing, or why it is refused. Its bones (at most MAX_BONES) one after
// the other after their offsets, each named, each bone's parent another bone (or none) and its children those whose
// parent it is, each listed once, no loop; then numFrames frames (fewer than FRAMES_LIMIT, the overrides' bound) of a
// 3-byte index per bone, each within the compressed bones, which go from the header's place for them, after the frames,
// to the file's end
[[nodiscard]] std::expected<void, std::string> CheckAnimationFile(std::span<const std::byte> file);

// a mesh's file whole (mdxmHeader_t): nothing, or why it is refused. Its surfaces' hierarchy one after the other after
// their offsets, a tree as the bones' at most MAX_SURFACE_DEPTH deep; then its levels of detail (at most
// MAX_LEVELS_OF_DETAIL), each its surfaces' offsets and its surfaces, each surface numbered by its place, its header,
// triangles, vertices, texture coordinates and bone references one after the other, fewer than SHADER_MAX_VERTEXES
// vertices and SHADER_MAX_INDEXES / 3 triangles (the drawing stops the game at either); each
// triangle's corners within its vertices, each vertex's weights within its bone references, each of those within the
// file's numBones (the animation's count, which the engines compare when they read the animation)
[[nodiscard]] std::expected<void, std::string> CheckMeshFile(std::span<const std::byte> file);

// an MD3 mesh's file whole (Quake III's md3Header_t): nothing, or why it is refused. Its frames (at least one), its
// tags (as many each frame) and its surfaces one after the other, each within the file, after the header and apart from
// the others (the loader writes into the surfaces); each surface's shaders, triangles, texture coordinates and vertices
// (each frame's) after its header, within it and apart, the file's frames, fewer than SHADER_MAX_VERTEXES vertices and
// SHADER_MAX_INDEXES / 3 triangles (the drawing stops the game at either), each triangle's corners within its vertices;
// every name of a tag, a surface and a shader ending within its bytes, every offset a multiple of 4 bytes, the frames'
// and the tags' floats finite. The file's own name is not read, nor checked: exporters write the whole path there, cut
// at its 64 bytes
[[nodiscard]] std::expected<void, std::string> CheckMd3File(std::span<const std::byte> file);

} // namespace ghoul2
