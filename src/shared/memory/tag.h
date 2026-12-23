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

// The words of the engines' memory calls: what a block holds (its tag), whether it starts at zero, the arena it lives
// in. Apart from memory.h, so that the code that only names them (the game modules, through q_shared.h) includes
// nothing more:
//
//     void* text = Mem_Allocate(length + 1, memory::Tag::FILESYS);
//     void* nodes = Mem_Allocate(memory::Arena::LEVEL, size, memory::Tag::WORLD, memory::Fill::ZERO);

#pragma once

#include <cstddef>
#include <string_view>
#include <utility>

namespace memory {

// What a block holds, for the statistics; G_ALLOC's blocks are freed together (FreeTag)
enum class Tag {
    SMALL,          // short strings: the cvars', the commands', the key bindings', the configuration strings
    FILESYS,        // the files read whole, the archives' directories, the search paths
    LISTFILES,      // the lists of files
    CLIPBOARD,      // the clipboard's text
    EVENT,          // the console's input lines
    CLIENTS,        // the server's clients and snapshot entities
    DOWNLOAD,       // the server's download windows
    GENERAL,        // the network fields' overrides
    VM,             // the game modules' records
    BOTS,           // the bots' library, within its budget
    BOTS_LEVEL,     // the bots' map and chat files, kept for the level, outside the budget
    ICARUS,         // the scripts
    PARSER,         // GenericParser2's trees and text
    G_ALLOC,        // the single player's game, freed before each game starts
    MAP_FILE,       // the map's file
    IMAGES,         // the images' records
    MODEL_MD3,      // the models' files
    MODEL_GLM,      //
    MODEL_GLA,      //
    ANIMATION_CFG,  // the animation.cfg files
    GHOUL2,         // the gore's marks, the instances kept across a renderer's start, the vertex space of the traces
    GRIDMESH,       // the curves' grids while a map loads
    WEATHER,        // the weather's cache
    AUTOMAP,        // the automap's wireframe
    LOOPBACK,       // the loopback's buffers
    TEMP_WORKSPACE, // temporary memory, freed by its caller
    WORLD,          // the renderer's map: its surfaces, nodes, lightmaps, curves' grids, triangle soups
    SHADERS,        // the shaders and the .shader files' text
    SKINS,          // the skins
    MODELS,         // the models' records
    RENDER_BUFFERS, // the renderer's own buffers: the back end's, the OpenGL extensions' list
    COUNT
};

inline constexpr auto TAG_COUNT = static_cast<std::size_t>(std::to_underlying(Tag::COUNT));

// The tag's name, as the statistics print it
[[nodiscard]] std::string_view Name(Tag tag) noexcept;

// Whether a tag's blocks are freed together, which keeps them in an arena of their own
[[nodiscard]] constexpr bool FreedTogether(Tag tag) noexcept
{
    return tag == Tag::G_ALLOC;
}

enum class Fill {
    NONE, // the bytes as they come
    ZERO
};

// The arenas, by the lifetime of what they hold
enum class Arena {
    LEVEL,     // freed at each map
    RENDERING, // the renderer's, freed when it stops
    COUNT
};

inline constexpr auto ARENA_COUNT = static_cast<std::size_t>(std::to_underlying(Arena::COUNT));

} // namespace memory
