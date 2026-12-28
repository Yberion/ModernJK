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

// frame_graph.cpp -- the graph of the processor's and the graphics card's time for each image (frame_graph.h), compiled
// by each client against its own headers. A column is a slice of 50 ms of real time and holds two bars from the bottom,
// the processor's and the graphics card's, the shorter in front of the longer: the longer one sets the frame rate the
// machine can reach. Above it, the mean of each over the graph (4.8 s); in it, the time its height stands for, which a
// hitch passes and is cut at.
// The processor's time is the main thread's, from the end of the wait between two frames to the end of the frame,
// without the wait for the window's swap; the server's work is in it when the game is hosted, the driver's own threads
// are not. The graphics card's is the renderer's own measure.
#include <client/client.h>

#include <shared/client/frame_times.h>

#include <algorithm>
#include <optional>
#include <utility>

extern console_t con;

static cvar_t* cl_frameGraph;
static client_frame::FrameTimes s_times;
static int64_t s_waited; // in this frame

// the graph's place in the 640 by 480 screen: at the right, above the multiplayer's lagometer
constexpr float GRAPH_X = 640 - client_frame::FrameTimes::kSlices;
constexpr float GRAPH_Y = 288;
constexpr float GRAPH_HEIGHT = 44;

// a blue and an orange, told apart by a colour-blind player too
static vec4_t s_processorColor = {0.35f, 0.70f, 1.0f, 1.0f};
static vec4_t s_graphicsColor = {1.0f, 0.60f, 0.10f, 1.0f};
static vec4_t s_scaleColor = {1.0f, 1.0f, 1.0f, 0.7f};
static const vec4_t s_backColor = {0.0f, 0.0f, 0.0f, 0.5f};

void FrameGraph_Init(void)
{
    cl_frameGraph = Cvar_Get("cl_frameGraph", "0", cvarFlags_t::CVAR_ARCHIVE);
}

void FrameGraph_Waited(int64_t nanoseconds)
{
    s_waited += nanoseconds;
}

void FrameGraph_GraphicsTime(int64_t nanoseconds)
{
    s_times.AddGraphics({.at = Sys_Nanoseconds(), .length = nanoseconds});
}

void FrameGraph_EndFrame(int64_t started)
{
    const int64_t now = Sys_Nanoseconds();
    s_times.AddProcessor({.at = now, .length = now - started - std::exchange(s_waited, 0)});
}

// a line of text in the console's letters, whose place is in pixels, ending at the screen's right side
static void FrameGraph_Text(float y, const char* text, float* color)
{
    const int width = static_cast<int>(strlen(text)) * con.charWidth;
    SCR_DrawSmallStringExt(cls.glconfig.vidWidth - width - con.charWidth / 2, static_cast<int>(y), text, color, true, true);
}

static void FrameGraph_Bar(float x, std::optional<float> time, float scale, const float* color)
{
    if (time) {
        const float height = std::min(*time / scale, 1.0f) * GRAPH_HEIGHT;
        SCR_FillRect(x, GRAPH_Y + GRAPH_HEIGHT - height, 1, height, color);
    }
}

void FrameGraph_Draw(void)
{
    if (!cl_frameGraph || !cl_frameGraph->integer) {
        return;
    }

    const int64_t now = Sys_Nanoseconds();
    const float scale = s_times.Height(now);
    SCR_FillRect(GRAPH_X, GRAPH_Y, client_frame::FrameTimes::kSlices, GRAPH_HEIGHT, s_backColor);

    for (int age = 0; age < client_frame::FrameTimes::kSlices; age++) {
        const client_frame::Times slice = s_times.Slice(now, age);
        const float x = 640 - 1 - age;
        const bool graphicsLonger = slice.graphics.value_or(0) > slice.processor.value_or(0);
        FrameGraph_Bar(x, graphicsLonger ? slice.graphics : slice.processor, scale, graphicsLonger ? s_graphicsColor : s_processorColor);
        FrameGraph_Bar(x, graphicsLonger ? slice.processor : slice.graphics, scale, graphicsLonger ? s_processorColor : s_graphicsColor);
    }

    const client_frame::Times average = s_times.Average(now);
    const float top = GRAPH_Y * cls.glconfig.vidHeight / 480;
    FrameGraph_Text(top, Q_Format("{} ms", scale).c_str(), s_scaleColor);
    FrameGraph_Text(top - 2 * con.charHeight, Q_Format("CPU {:.2f} ms", average.processor.value_or(0)).c_str(), s_processorColor);
    // none when the driver cannot measure it
    FrameGraph_Text(top - con.charHeight, average.graphics ? Q_Format("GPU {:.2f} ms", *average.graphics).c_str() : "GPU none", s_graphicsColor);
}
