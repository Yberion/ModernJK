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
// by each client against its own headers. A column is a slice of 50 ms of real time: the processor's time as a bar, from
// the bottom the game's (dark blue), the renderer's with the driver it calls (light blue) and its waits for the graphics
// card (grey); the graphics card's own time as an orange mark. The two work at the same time, so the higher one holds
// the frame rate the machine can reach. Above the graph, the mean of each over it (4.8 s), and the swap's; beside it,
// the time its height stands for, which a hitch passes and is cut at.
// The processor's time is the main thread's: the driver's own threads are not in it.
#include <client/client.h>

#include <shared/client/frame_times.h>

#include <algorithm>
#include <optional>
#include <utility>

using client_frame::FrameShare;
using client_frame::FrameTimes;

extern console_t con;

static cvar_t* cl_frameGraph;
static FrameTimes s_times;

// the frame under way: whether it is timed, the part the main thread is at, since when, and each part's time until then
static bool s_timed;
static framePart_t s_part;
static int64_t s_since;
static EnumArray<int64_t, framePart_t, framePart_t::COUNT> s_parts;

// the graph's place in the 640 by 480 screen: at the right, above the multiplayer's lagometer
constexpr float GRAPH_X = 640 - FrameTimes::kSlices;
constexpr float GRAPH_Y = 288;
constexpr float GRAPH_HEIGHT = 44;

static const vec4_t s_backColor = {0.0f, 0.0f, 0.0f, 0.7f};
static vec4_t s_whiteColor = {1.0f, 1.0f, 1.0f, 1.0f};
static vec4_t s_gameColor = {0.30f, 0.50f, 1.0f, 1.0f};
static vec4_t s_rendererColor = {0.50f, 0.85f, 1.0f, 1.0f};
static vec4_t s_waitColor = {0.65f, 0.65f, 0.65f, 1.0f};
static vec4_t s_graphicsColor = {1.0f, 0.60f, 0.10f, 1.0f};

void FrameGraph_Init(void)
{
    cl_frameGraph = Cvar_Get("cl_frameGraph", "0", cvarFlags_t::CVAR_ARCHIVE);
}

void FrameGraph_BeginFrame(void)
{
    s_timed = cl_frameGraph && cl_frameGraph->integer;
    if (s_timed) {
        s_parts = {};
        s_part = framePart_t::IDLE;
        s_since = Sys_Nanoseconds();
    }
}

framePart_t FrameGraph_Part(framePart_t part)
{
    if (!s_timed) {
        return part;
    }

    const int64_t now = Sys_Nanoseconds();
    s_parts[s_part] += now - std::exchange(s_since, now);
    return std::exchange(s_part, part);
}

void FrameGraph_EndFrame(void)
{
    if (!s_timed) {
        return;
    }

    FrameGraph_Part(framePart_t::IDLE);
    s_times.Add(FrameShare::Game, {.at = s_since, .length = s_parts[framePart_t::GAME]});
    s_times.Add(FrameShare::Renderer, {.at = s_since, .length = s_parts[framePart_t::DRAWING]});
    s_times.Add(FrameShare::CardWait, {.at = s_since, .length = s_parts[framePart_t::CARD_WAIT]});
    s_times.Add(FrameShare::Swap, {.at = s_since, .length = s_parts[framePart_t::SWAP]});
}

void FrameGraph_GraphicsTime(int64_t nanoseconds)
{
    s_times.Add(FrameShare::Graphics, {.at = Sys_Nanoseconds(), .length = nanoseconds});
}

// a line of text in the console's letters, whose places are in pixels, ending at right, on a dark ground of its own
static void FrameGraph_Text(float right, float y, const char* text, float* color)
{
    const int left = static_cast<int>(right) - static_cast<int>(strlen(text)) * con.charWidth - con.charWidth;
    SCR_FillRect(left * con.xadjust, y * con.yadjust, (right - left) * con.xadjust, con.charHeight * con.yadjust, s_backColor);
    SCR_DrawSmallStringExt(left + con.charWidth / 2, static_cast<int>(y), text, color, true, true);
}

// a part of a column's bar, on top of those below it; the height in milliseconds it reaches
static float FrameGraph_Bar(float x, float below, std::optional<float> time, float scale, const float* color)
{
    const float above = below + time.value_or(0);
    const float bottom = std::min(below / scale, 1.0f) * GRAPH_HEIGHT;
    const float top = std::min(above / scale, 1.0f) * GRAPH_HEIGHT;
    if (top > bottom) {
        SCR_FillRect(x, GRAPH_Y + GRAPH_HEIGHT - top, 1, top - bottom, color);
    }
    return above;
}

void FrameGraph_Draw(void)
{
    if (!cl_frameGraph || !cl_frameGraph->integer) {
        return;
    }

    const int64_t now = Sys_Nanoseconds();
    const client_frame::Summary summary = s_times.Summarize(now);
    SCR_FillRect(GRAPH_X, GRAPH_Y, FrameTimes::kSlices, GRAPH_HEIGHT, s_backColor);

    for (int age = 0; age < FrameTimes::kSlices; age++) {
        const client_frame::Times slice = s_times.Slice(now, age);
        const float x = 640 - 1 - age;
        float height = FrameGraph_Bar(x, 0, slice.Of(FrameShare::Game), summary.height, s_gameColor);
        height = FrameGraph_Bar(x, height, slice.Of(FrameShare::Renderer), summary.height, s_rendererColor);
        FrameGraph_Bar(x, height, slice.Of(FrameShare::CardWait), summary.height, s_waitColor);
        if (const std::optional<float> graphics = slice.Of(FrameShare::Graphics)) {
            const float mark = std::min(*graphics / summary.height, 1.0f) * (GRAPH_HEIGHT - 1);
            SCR_FillRect(x, GRAPH_Y + GRAPH_HEIGHT - 1 - mark, 1, 1, s_graphicsColor);
        }
    }

    struct line_t {
        const char* name;
        FrameShare share;
        float* color;
    };
    const line_t lines[] = {{"Game", FrameShare::Game, s_gameColor},
                            {"Renderer", FrameShare::Renderer, s_rendererColor},
                            {"Card wait", FrameShare::CardWait, s_waitColor},
                            {"Swap", FrameShare::Swap, s_whiteColor},
                            {"GPU", FrameShare::Graphics, s_graphicsColor}};
    const float top = GRAPH_Y * cls.glconfig.vidHeight / 480;
    FrameGraph_Text(GRAPH_X * cls.glconfig.vidWidth / 640, top, Q_Format("{} ms", summary.height).c_str(), s_whiteColor);
    float y = top - static_cast<float>(ARRAY_LEN(lines)) * con.charHeight;
    for (const line_t& line : lines) {
        // none for the graphics card when the driver cannot measure it
        const std::optional<float> time = summary.average.Of(line.share);
        // lines of one length, so that their grounds make one block
        FrameGraph_Text(cls.glconfig.vidWidth, y,
                        time ? Q_Format("{:9} {:6.2f} ms", line.name, *time).c_str() : Q_Format("{:9} {:>9}", line.name, "none").c_str(), line.color);
        y += con.charHeight;
    }
}
