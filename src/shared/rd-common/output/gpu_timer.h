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

// gpu_timer.h -- how long the graphics card works on an image, by OpenGL's timestamp queries (OpenGL 3.3): the card
// writes its own clock when it reaches a command and when it has done another. An image is timed in stretches: where the
// processor waits for the card (glFinish, glReadPixels), the card then has nothing to do until the next commands come,
// so the stretch ends before the wait and another begins after it. Inside a stretch the card may still be short of
// commands for a moment, which counts. The answers are read some images later, once they are there, so that neither the
// processor nor the card waits for the other.
// Example: a renderer times each image, and tells the times as they come:
//     auto timer = render_output::GpuTimer::Create(ri.GL_GetProcAddress); // null when the driver has no such query
//     timer->Begin();   // before the image's first command
//     timer->Pause();   // before glFinish
//     timer->Resume();  // after it
//     timer->End();     // after the image's last command, before the swap
//     while (const auto time = timer->Take()) { /* *time nanoseconds */ }
#pragma once

#include "gl.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>

namespace render_output {

class GpuTimer {
public:
    // Makes the queries, with the context current; null when OpenGL is older than 3.3, a function is missing or the
    // driver has no clock to read.
    [[nodiscard]] static std::unique_ptr<GpuTimer> Create(GlLoader loader);

    // The image's first command, a wait of the processor's in the middle of it, and its last command. An image begun
    // without an end is forgotten. An image is not timed when the queries are all awaited: a card far behind, or an
    // image of too many waits.
    void Begin();
    void Pause();
    void Resume();
    void End();

    // The time of the oldest image not taken yet, in nanoseconds, once the card has done it.
    [[nodiscard]] std::optional<std::int64_t> Take();

    GpuTimer(const GpuTimer&) = delete;
    GpuTimer& operator=(const GpuTimer&) = delete;
    GpuTimer(GpuTimer&&) = delete;
    GpuTimer& operator=(GpuTimer&&) = delete;
    // with the context current
    ~GpuTimer();

private:
    // several images ahead of the card, each of dozens of stretches (one for each flare on the screen)
    static constexpr std::size_t kStretches = 256;

    struct Functions {
        void (*GetQueryiv)(GLenum target, GLenum name, GLint* value) = nullptr;
        void (*GenQueries)(GLsizei count, GLuint* queries) = nullptr;
        void (*DeleteQueries)(GLsizei count, const GLuint* queries) = nullptr;
        void (*QueryCounter)(GLuint query, GLenum target) = nullptr;
        void (*GetQueryObjectiv)(GLuint query, GLenum name, GLint* value) = nullptr;
        void (*GetQueryObjectui64v)(GLuint query, GLenum name, std::uint64_t* value) = nullptr;
    };

    struct Stretch {
        GLuint begin = 0;
        GLuint end = 0;
        // the last of its image
        bool last = false;
    };

    // what the image being drawn is at
    enum class State { NotTimed, Running, Paused };

    explicit GpuTimer(const Functions& functions);

    [[nodiscard]] Stretch& Current() noexcept { return stretches_[(ended_ + open_) % kStretches]; }
    void BeginStretch();
    void EndStretch();

    Functions gl_;
    std::array<Stretch, kStretches> stretches_{};
    // the stretches of the images ended and the stretches taken, since the start
    std::size_t ended_ = 0;
    std::size_t taken_ = 0;
    // the stretches ended of the image being drawn, which count once it ends
    std::size_t open_ = 0;
    State state_ = State::NotTimed;
    // the time of the image being taken
    std::int64_t time_ = 0;
};

} // namespace render_output
