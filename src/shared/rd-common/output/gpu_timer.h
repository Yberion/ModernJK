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
// writes its own clock when it reaches the image's first command and when it has done its last one. The answers are read
// some images later, once they are there, so that neither the processor nor the card waits for the other.
// Example: a renderer times each image, and tells the times as they come:
//     auto timer = render_output::GpuTimer::Create(ri.GL_GetProcAddress); // null when the driver has no such query
//     timer->Begin();   // before the image's first command
//     timer->End();     // after its last one, before the swap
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
    // Makes the queries, with the context current; null when OpenGL is older than 3.3 or a function is missing.
    [[nodiscard]] static std::unique_ptr<GpuTimer> Create(GlLoader loader);

    // The image's first and last command. An image is not timed when the answers of kImages others are still awaited.
    void Begin();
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
    // more images than a driver keeps ahead of the card
    static constexpr std::size_t kImages = 8;

    struct Functions {
        void (*GenQueries)(GLsizei count, GLuint* queries) = nullptr;
        void (*DeleteQueries)(GLsizei count, const GLuint* queries) = nullptr;
        void (*QueryCounter)(GLuint query, GLenum target) = nullptr;
        void (*GetQueryObjectiv)(GLuint query, GLenum name, GLint* value) = nullptr;
        void (*GetQueryObjectui64v)(GLuint query, GLenum name, std::uint64_t* value) = nullptr;
    };

    // an image's two queries
    struct Image {
        GLuint begin = 0;
        GLuint end = 0;
    };

    explicit GpuTimer(const Functions& functions);

    Functions gl_;
    std::array<Image, kImages> images_{};
    // the images timed and the times taken since the start
    std::size_t timed_ = 0;
    std::size_t taken_ = 0;
    // the image being drawn is timed
    bool timing_ = false;
};

} // namespace render_output
