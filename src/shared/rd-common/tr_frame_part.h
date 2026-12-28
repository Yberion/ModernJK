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

// tr_frame_part.h -- what the processor's main thread is at during a frame, one part at a time: the engine keeps the
// time of each (src/shared/client/engine/frame_graph.cpp), and the renderer tells it when its own work and its waits
// begin and end, through the import FramePart.
#pragma once

enum class framePart_t {
    IDLE,      // the wait between two frames
    GAME,      // the engine, the game's modules, the sound, the server when it is hosted
    DRAWING,   // the renderer, the graphics driver it calls included
    CARD_WAIT, // the graphics card waited for in the middle of an image (glFinish, glReadPixels)
    SWAP,      // the image given to the window: the wait for the screen's refresh with the vertical sync
    COUNT,
};
