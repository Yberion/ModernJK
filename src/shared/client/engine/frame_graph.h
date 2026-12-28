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

// frame_graph.h -- the graph of the processor's and the graphics card's time for each image (cl_frameGraph), the same
// in the three games: frame_graph.cpp beside it, compiled by each client against its own headers.
#pragma once

#include <shared/rd-common/tr_frame_part.h>

#include <cstdint>

// registers the setting
void FrameGraph_Init(void);
// a frame of the main loop begins, waiting (framePart_t::IDLE), and ends: its times are kept. A frame left by an error
// is not: the next one begins anew
void FrameGraph_BeginFrame(void);
void FrameGraph_EndFrame(void);
// the main thread goes to another part of the frame: the time since the last change is the part's it leaves, which it
// gives back, to go back to
framePart_t FrameGraph_Part(framePart_t part);
// the time the graphics card worked on an image drawn some images ago, told by the renderer
void FrameGraph_GraphicsTime(int64_t nanoseconds);
// the graph, over everything else
void FrameGraph_Draw(void);
