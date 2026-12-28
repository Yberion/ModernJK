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

#include <cstdint>

// registers the setting
void FrameGraph_Init(void);
// the time the processor waited for the window's swap (Platform_Present), which is not work
void FrameGraph_Waited(int64_t nanoseconds);
// the time the graphics card took on an image drawn some images ago, told by the renderer
void FrameGraph_GraphicsTime(int64_t nanoseconds);
// a frame of the main loop ended, whose work started at a time of Sys_Nanoseconds, after the wait between two frames
void FrameGraph_EndFrame(int64_t started);
// the graph, over everything else
void FrameGraph_Draw(void);
