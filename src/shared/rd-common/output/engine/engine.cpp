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

// engine.cpp -- the output stage as a renderer runs it, compiled by each renderer against its own headers
// (<rd-vanilla/tr_local.h> of its tree): the table of OpenGL's functions and the stage live from Output_Init to
// Output_Shutdown, in one object reached through one function (Running), the stage keeping a pointer to the table
// beside it. The settings are the renderer's own (r_ext_multisample, r_gamma),
// registered in its tree's R_Register.
#include "engine.h"

#include <rd-vanilla/tr_local.h>
#include <qcommon/q_shared.h>
#include <rd-common/tr_common.h>
#include <shared/qcommon/q_fmt.h>
#include <shared/rd-common/output/gl.h>
#include <shared/rd-common/output/gpu_timer.h>
#include <shared/rd-common/output/samples.h>
#include <shared/rd-common/output/stage.h>

#include <cstdint>
#include <expected>
#include <memory>
#include <optional>
#include <string>
#include <utility>

namespace {

// What the stage needs from Output_Init to Output_Shutdown. The table is the stage's, which points to it: on the
// heap, so that it stays where it is when the object moves.
struct Output {
    std::unique_ptr<render_output::Gl> gl;
    render_output::Stage stage;
    // made when cl_frameGraph is first on; null when the driver has no timer
    std::unique_ptr<render_output::GpuTimer> timer;
    bool timerAsked = false;
};

// The one output of the renderer, empty outside Output_Init and Output_Shutdown.
std::optional<Output>& Running()
{
    static std::optional<Output> output;
    return output;
}

// The stage's settings: the window's size, the renderer's settings.
render_output::Settings ReadSettings()
{
    return {.size = {.width = glConfig.vidWidth, .height = glConfig.vidHeight}, .samples = r_ext_multisample->integer};
}

} // namespace

void Output_Init()
{
    std::expected<render_output::Gl, std::string> loaded = render_output::LoadGl(ri.GL_GetProcAddress);

    if (!loaded) {
        Q_Error(errorParm_t::ERR_FATAL, "{}", loaded.error());
    }

    auto gl = std::make_unique<render_output::Gl>(*loaded);
    // the most samples the driver allows, which the video menus' row offers up to
    render_output::GLint driverMaximum = 0;
    gl->GetIntegerv(render_output::kMaxSamples, &driverMaximum);
    ri.Cvar_SetValue("r_ext_multisample_avail", static_cast<float>(render_output::AllowedSamples(render_output::kSampleCounts.front(), driverMaximum)));
    std::expected<render_output::Stage, std::string> stage = render_output::Stage::Create(*gl, ReadSettings());

    if (!stage) {
        Q_Error(errorParm_t::ERR_FATAL, "{}", stage.error());
    }

    Output& output = Running().emplace(Output{.gl = std::move(gl), .stage = std::move(*stage), .timer = nullptr});
    output.stage.DrawScene();
    r_ext_multisample->modified = false;
    // what the renderer draws with: 8 bits a channel, as its textures and the window (the scene keeps 16 for the pass,
    // which the texture memory estimates that read this must not count), the scene's depth and stencil
    glConfig.colorBits = 32;
    glConfig.depthBits = 24;
    glConfig.stencilBits = 8;
}

void Output_Shutdown()
{
    Running().reset();
}

void Output_DrawScene()
{
    std::optional<Output>& running = Running();

    if (!running) {
        return;
    }

    render_output::Stage& stage = running->stage;

    if (r_ext_multisample->modified) {
        r_ext_multisample->modified = false;

        if (!stage.Apply(ReadSettings())) {
            Q_PrintlnWarning("the scene's images could not be made for r_ext_multisample {}", r_ext_multisample->integer);
        }
    }

    stage.DrawScene();
}

void Output_Resize()
{
    std::optional<Output>& running = Running();

    if (running && !running->stage.Apply(ReadSettings())) {
        Q_PrintlnWarning("the scene's images could not be made at {} by {}", glConfig.vidWidth, glConfig.vidHeight);
    }
}

void Output_MakeReadable(render_output::Buffers buffers, int x, int y, int width, int height)
{
    if (std::optional<Output>& running = Running()) {
        running->stage.MakeReadable(buffers, {.x = x, .y = y, .width = width, .height = height});
    }
}

void Output_Present()
{
    if (std::optional<Output>& running = Running()) {
        running->stage.Present(r_gamma->value);
    }
}

void Output_BeginImage()
{
    std::optional<Output>& running = Running();

    if (!running || ri.Cvar_VariableIntegerValue("cl_frameGraph") == 0) {
        return;
    }

    if (!std::exchange(running->timerAsked, true)) {
        running->timer = render_output::GpuTimer::Create(ri.GL_GetProcAddress);
    }

    if (running->timer) {
        while (const std::optional<std::int64_t> time = running->timer->Take()) {
            ri.GraphicsTime(*time);
        }

        running->timer->Begin();
    }
}

void Output_EndImage()
{
    if (std::optional<Output>& running = Running(); running && running->timer) {
        running->timer->End();
    }
}

RendererPart::RendererPart() : before_(ri.FramePart(framePart_t::DRAWING)) {}

RendererPart::~RendererPart()
{
    ri.FramePart(before_);
}

CardWait::CardWait() : before_(ri.FramePart(framePart_t::CARD_WAIT))
{
    if (std::optional<Output>& running = Running(); running && running->timer) {
        running->timer->Pause();
    }
}

CardWait::~CardWait()
{
    if (std::optional<Output>& running = Running(); running && running->timer) {
        running->timer->Resume();
    }

    ri.FramePart(before_);
}

void Output_PrintInfo()
{
    const std::optional<Output>& running = Running();

    if (!running) {
        return;
    }

    const render_output::Settings& current = running->stage.Current();
    Q_Println("OUTPUT: RGBA16, {} samples", current.samples);
}
