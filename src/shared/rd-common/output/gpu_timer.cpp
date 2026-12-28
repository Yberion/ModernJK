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

// gpu_timer.cpp -- two GL_TIMESTAMP queries an image, in a ring of images. A timestamp is the card's clock once every
// command before it is done, so the first one is not taken before the image before has been drawn: the time an image
// waits for its turn is not counted.
#include "gpu_timer.h"

#include "gl.h"

#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>

namespace render_output {

namespace {

// OpenGL's constants, as the Khronos registry defines them
constexpr GLenum kTimestamp = 0x8E28;
constexpr GLenum kQueryResult = 0x8866;
constexpr GLenum kQueryResultAvailable = 0x8867;

// the version the timestamps came with
constexpr GlVersion kTimerVersion{.major = 3, .minor = 3};

// Asks the loader for one function and keeps it under its own type: whether there is one.
template <typename Function> [[nodiscard]] bool Load(GlLoader loader, const char* name, Function& function)
{
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): the library gives every function untyped, and each is called through its own type
    function = reinterpret_cast<Function>(loader(name));
    return function != nullptr;
}

} // namespace

// The version first: under X11 the loader gives a pointer for any name, also for a function the driver lacks.
std::unique_ptr<GpuTimer> GpuTimer::Create(GlLoader loader)
{
    const GLubyte* (*getString)(GLenum name) = nullptr;

    if (!Load(loader, "glGetString", getString)) {
        return nullptr;
    }

    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): GLubyte and char are both bytes
    const auto* const text = reinterpret_cast<const char*>(getString(kVersion));
    const std::optional<GlVersion> version = ParseVersion(text != nullptr ? std::string_view(text) : std::string_view());
    Functions gl;

    if (!version || *version < kTimerVersion || !Load(loader, "glGenQueries", gl.GenQueries) || !Load(loader, "glDeleteQueries", gl.DeleteQueries) ||
        !Load(loader, "glQueryCounter", gl.QueryCounter) || !Load(loader, "glGetQueryObjectiv", gl.GetQueryObjectiv) ||
        !Load(loader, "glGetQueryObjectui64v", gl.GetQueryObjectui64v)) {
        return nullptr;
    }

    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory): the constructor is private, which std::make_unique cannot call
    return std::unique_ptr<GpuTimer>(new GpuTimer(gl));
}

GpuTimer::GpuTimer(const Functions& functions) : gl_(functions)
{
    for (Image& image : images_) {
        gl_.GenQueries(1, &image.begin);
        gl_.GenQueries(1, &image.end);
    }
}

GpuTimer::~GpuTimer()
{
    for (const Image& image : images_) {
        gl_.DeleteQueries(1, &image.begin);
        gl_.DeleteQueries(1, &image.end);
    }
}

void GpuTimer::Begin()
{
    timing_ = timed_ - taken_ < kImages;

    if (timing_) {
        gl_.QueryCounter(images_[timed_ % kImages].begin, kTimestamp);
    }
}

void GpuTimer::End()
{
    if (timing_) {
        gl_.QueryCounter(images_[timed_ % kImages].end, kTimestamp);
        ++timed_;
        timing_ = false;
    }
}

std::optional<std::int64_t> GpuTimer::Take()
{
    if (taken_ == timed_) {
        return std::nullopt;
    }

    const Image& image = images_[taken_ % kImages];
    GLint available = 0;
    gl_.GetQueryObjectiv(image.end, kQueryResultAvailable, &available);

    if (available == 0) {
        return std::nullopt;
    }

    std::uint64_t begin = 0;
    std::uint64_t end = 0;
    gl_.GetQueryObjectui64v(image.begin, kQueryResult, &begin);
    gl_.GetQueryObjectui64v(image.end, kQueryResult, &end);
    ++taken_;
    return static_cast<std::int64_t>(end - begin);
}

} // namespace render_output
