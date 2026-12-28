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

// The tests of src/shared/rd-common, its output stage (output/) without OpenGL: the version read at the start of the driver's string,
// the samples allowed against the driver's maximum, and the loading of the functions through a loader that knows
// some of them (a version below 3.0 refused, a missing function named, a complete table); the graphics card's time on an
// image, the processor's waits left out, on a fake card whose answers come when the test says so.
// Usage: modernjk_test_rd_common; prints each failed check, exits with their count. With the argument "real", by hand,
// it runs instead the stage on the system's own OpenGL driver, in a window (real.cpp).
#include <check.h>

#include <shared/rd-common/output/gl.h>
#include <shared/rd-common/output/gpu_timer.h>
#include <shared/rd-common/output/stage.h>

#include <fmt/base.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>
#include <utility>

int RunRealTests();

namespace {

// what the fake driver says its version is
const char* fakeVersion = "4.6.0 NVIDIA 590.00";
// the one function the fake driver lacks, or none
const char* fakeMissing = "";

const render_output::GLubyte* FakeGetString(render_output::GLenum /*name*/)
{
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): OpenGL's strings are unsigned bytes
    return reinterpret_cast<const render_output::GLubyte*>(fakeVersion);
}

void FakeFunction() {}

// the fake driver's loader: glGetString, and every other name but fakeMissing
render_output::GlFunction FakeLoader(const char* name)
{
    if (std::strcmp(name, "glGetString") == 0) {
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): a function of the library comes untyped
        return reinterpret_cast<render_output::GlFunction>(&FakeGetString);
    }

    return std::strcmp(name, fakeMissing) == 0 ? nullptr : &FakeFunction;
}

render_output::GlFunction EmptyLoader(const char* /*name*/)
{
    return nullptr;
}

void CheckVersion()
{
    using render_output::GlVersion;
    using render_output::ParseVersion;
    CHECK(ParseVersion("4.6.0 NVIDIA 590.00") == (GlVersion{.major = 4, .minor = 6}));
    CHECK(ParseVersion("4.5 (Compatibility Profile) Mesa 23.2.1") == (GlVersion{.major = 4, .minor = 5}));
    CHECK(ParseVersion("3.0") == (GlVersion{.major = 3, .minor = 0}));
    CHECK(!ParseVersion("").has_value());
    CHECK(!ParseVersion("OpenGL ES 3.2").has_value());
    CHECK(!ParseVersion("4").has_value());
    CHECK(!ParseVersion("4.").has_value());
    CHECK((GlVersion{.major = 2, .minor = 1}) < render_output::kNeededVersion);
    CHECK((GlVersion{.major = 3, .minor = 0}) >= render_output::kNeededVersion);
}

void CheckSamples()
{
    using render_output::AllowedSamples;
    CHECK_EQUAL(AllowedSamples(0, 8), 0);
    CHECK_EQUAL(AllowedSamples(1, 8), 0);
    CHECK_EQUAL(AllowedSamples(-1, 8), 0);
    CHECK_EQUAL(AllowedSamples(2, 8), 2);
    CHECK_EQUAL(AllowedSamples(3, 8), 2);
    CHECK_EQUAL(AllowedSamples(4, 8), 4);
    CHECK_EQUAL(AllowedSamples(8, 8), 8);
    CHECK_EQUAL(AllowedSamples(16, 32), 8);
    CHECK_EQUAL(AllowedSamples(8, 4), 4);
    CHECK_EQUAL(AllowedSamples(4, 0), 0);

    // the menu's row: 0, then the counts the driver allows, rising, round
    using render_output::NextSamples;
    CHECK_EQUAL(NextSamples(0, 8, false), 2);
    CHECK_EQUAL(NextSamples(2, 8, false), 4);
    CHECK_EQUAL(NextSamples(4, 8, false), 8);
    CHECK_EQUAL(NextSamples(8, 8, false), 0);
    CHECK_EQUAL(NextSamples(0, 8, true), 8);
    CHECK_EQUAL(NextSamples(2, 8, true), 0);
    CHECK_EQUAL(NextSamples(3, 8, false), 4);
    CHECK_EQUAL(NextSamples(4, 4, false), 0);
    CHECK_EQUAL(NextSamples(8, 4, false), 0);
    CHECK_EQUAL(NextSamples(0, 4, true), 4);
    CHECK_EQUAL(NextSamples(0, 0, false), 0);
    CHECK_EQUAL(NextSamples(0, 0, true), 0);
    static_assert(NextSamples(0, 32, false) == 2 && NextSamples(2, 2, false) == 0);
}

void CheckLoading()
{
    fakeVersion = "2.1 Mesa 8.0";
    fakeMissing = "";
    const auto old = render_output::LoadGl(&FakeLoader);
    CHECK(!old.has_value());

    if (!old) {
        CHECK(old.error().contains("3.0 or later"));
        CHECK(old.error().contains("2.1 Mesa 8.0"));
    }

    fakeVersion = "4.6.0 NVIDIA 590.00";
    fakeMissing = "glBlitFramebuffer";
    const auto lacking = render_output::LoadGl(&FakeLoader);
    CHECK(!lacking.has_value());

    if (!lacking) {
        CHECK(lacking.error().contains("glBlitFramebuffer"));
    }

    fakeMissing = "";
    const auto complete = render_output::LoadGl(&FakeLoader);
    CHECK(complete.has_value());

    if (complete) {
        CHECK(complete->BlitFramebuffer != nullptr);
        CHECK(complete->Vertex2f != nullptr);
    }

    CHECK(!render_output::LoadGl(&EmptyLoader).has_value());
}

// the fake card: its clock, the time each query was asked at, the last query it has answered, and whether a call named
// something else than what the timer is to ask
struct FakeCard {
    std::uint64_t clock = 0;
    std::array<std::uint64_t, 1024> times{};
    // the queries in the order they were asked, and how many of them are answered
    std::array<render_output::GLuint, 4096> order{};
    std::size_t asked = 0;
    std::size_t answered = 0;
    render_output::GLuint made = 0;
    render_output::GLuint deleted = 0;
    render_output::GLint bits = 64;
    bool misused = false;
};

FakeCard card;

constexpr render_output::GLenum kFakeTimestamp = 0x8E28;
constexpr render_output::GLenum kFakeCounterBits = 0x8864;
constexpr render_output::GLenum kFakeResult = 0x8866;
constexpr render_output::GLenum kFakeResultAvailable = 0x8867;

// whether the card has answered a query's last ask
bool Answered(render_output::GLuint query)
{
    for (std::size_t i = card.asked; i > 0; --i) {
        if (card.order[i - 1] == query) {
            return i <= card.answered;
        }
    }

    return false;
}

void FakeGetQueryiv(render_output::GLenum target, render_output::GLenum name, render_output::GLint* value)
{
    card.misused |= target != kFakeTimestamp || name != kFakeCounterBits;
    *value = card.bits;
}

void FakeGenQueries(render_output::GLsizei count, render_output::GLuint* queries)
{
    card.misused |= count != 1;
    *queries = ++card.made;
}

void FakeDeleteQueries(render_output::GLsizei count, const render_output::GLuint* queries)
{
    card.misused |= count != 1 || *queries == 0;
    ++card.deleted;
}

void FakeQueryCounter(render_output::GLuint query, render_output::GLenum target)
{
    card.misused |= target != kFakeTimestamp;
    card.times[query] = card.clock;
    card.order[card.asked] = query;
    ++card.asked;
}

void FakeGetQueryObjectiv(render_output::GLuint query, render_output::GLenum name, render_output::GLint* value)
{
    card.misused |= name != kFakeResultAvailable;
    *value = Answered(query) ? 1 : 0;
}

// a result read before the card has answered would make the processor wait
void FakeGetQueryObjectui64v(render_output::GLuint query, render_output::GLenum name, std::uint64_t* value)
{
    card.misused |= name != kFakeResult || !Answered(query);
    *value = card.times[query];
}

// the fake driver's loader with the timer's functions
render_output::GlFunction TimerLoader(const char* name)
{
    // NOLINTBEGIN(cppcoreguidelines-pro-type-reinterpret-cast): a function of the library comes untyped
    static const std::array<std::pair<std::string_view, render_output::GlFunction>, 6> functions{{
        {"glGetQueryiv", reinterpret_cast<render_output::GlFunction>(&FakeGetQueryiv)},
        {"glGenQueries", reinterpret_cast<render_output::GlFunction>(&FakeGenQueries)},
        {"glDeleteQueries", reinterpret_cast<render_output::GlFunction>(&FakeDeleteQueries)},
        {"glQueryCounter", reinterpret_cast<render_output::GlFunction>(&FakeQueryCounter)},
        {"glGetQueryObjectiv", reinterpret_cast<render_output::GlFunction>(&FakeGetQueryObjectiv)},
        {"glGetQueryObjectui64v", reinterpret_cast<render_output::GlFunction>(&FakeGetQueryObjectui64v)},
    }};
    // NOLINTEND(cppcoreguidelines-pro-type-reinterpret-cast)

    if (std::strcmp(name, fakeMissing) != 0) {
        for (const auto& [known, function] : functions) {
            if (known == name) {
                return function;
            }
        }
    }

    return FakeLoader(name);
}

// the card works for a time
void Work(std::uint64_t time)
{
    card.clock += time;
}

// an image the card works on for a time, a thousand after the one before
void DrawImage(render_output::GpuTimer& timer, std::uint64_t time)
{
    Work(1000);
    timer.Begin();
    Work(time);
    timer.End();
}

// the card has done all it was asked
void Finish()
{
    card.answered = card.asked;
}

// no timer without the version, a function, or a clock
void CheckNoTimer()
{
    fakeMissing = "";
    fakeVersion = "3.2 Mesa 9.0";
    CHECK(render_output::GpuTimer::Create(&TimerLoader) == nullptr);
    fakeVersion = "4.6.0 NVIDIA 590.00";
    fakeMissing = "glQueryCounter";
    CHECK(render_output::GpuTimer::Create(&TimerLoader) == nullptr);
    fakeMissing = "";
    card.bits = 0;
    CHECK(render_output::GpuTimer::Create(&TimerLoader) == nullptr);
    card.bits = 64;
    CHECK_EQUAL(card.made, 0U);
}

// the images' times, once the card has done them; an image without a beginning or without an end
void CheckImages(render_output::GpuTimer& timer)
{
    CHECK(!timer.Take());
    timer.End();
    timer.Pause();
    timer.Resume();
    CHECK_EQUAL(card.asked, 0U);

    DrawImage(timer, 300);
    CHECK(!timer.Take());
    Finish();
    DrawImage(timer, 500);
    CHECK_EQUAL(timer.Take(), 300);
    CHECK(!timer.Take());
    // its beginning alone is answered
    card.answered = card.asked - 1;
    CHECK(!timer.Take());
    Finish();
    CHECK_EQUAL(timer.Take(), 500);
    CHECK(!timer.Take());

    // an image left by an error, in a stretch or in a wait: the next one's time is its own
    timer.Begin();
    Work(77);
    DrawImage(timer, 20);
    timer.Begin();
    Work(77);
    timer.Pause();
    DrawImage(timer, 30);
    Finish();
    CHECK_EQUAL(timer.Take(), 20);
    CHECK_EQUAL(timer.Take(), 30);
    CHECK(!timer.Take());
}

// the processor's waits: the card's rest is not in the time
void CheckWaits(render_output::GpuTimer& timer)
{
    timer.Begin();
    Work(100);
    timer.Pause();
    Work(5000);
    timer.Resume();
    Work(20);
    timer.Pause();
    Work(5000);
    timer.Resume();
    Work(3);
    timer.End();
    CHECK(!timer.Take());
    // the first stretches answered, not the last
    card.answered = card.asked - 1;
    CHECK(!timer.Take());
    Finish();
    CHECK_EQUAL(timer.Take(), 123);
    CHECK(!timer.Take());

    // an end during a wait: what is before it
    timer.Begin();
    Work(8);
    timer.Pause();
    Work(5000);
    timer.End();
    DrawImage(timer, 9);
    Finish();
    CHECK_EQUAL(timer.Take(), 8);
    CHECK_EQUAL(timer.Take(), 9);
}

// a card far behind, then an image of too many waits: the images that find no query free are not timed, and the others'
// times are right
void CheckFull(render_output::GpuTimer& timer)
{
    constexpr std::size_t kStretches = 256;
    card.asked = 0;
    card.answered = 0;

    for (std::uint64_t image = 1; image <= kStretches + 5; ++image) {
        DrawImage(timer, image);
        CHECK(!timer.Take());
    }

    CHECK_EQUAL(card.asked, 2 * kStretches);
    Finish();

    for (std::int64_t image = 1; image <= std::int64_t{kStretches}; ++image) {
        CHECK_EQUAL(timer.Take(), image);
    }

    CHECK(!timer.Take());
    timer.Begin();

    for (std::size_t wait = 0; wait < kStretches + 5; ++wait) {
        Work(1);
        timer.Pause();
        timer.Resume();
    }

    timer.End();
    DrawImage(timer, 70);
    Finish();
    CHECK_EQUAL(timer.Take(), 70);
    CHECK(!timer.Take());

    // the card's clock back to 0 inside a stretch: nothing negative
    card.clock = 90;
    timer.Begin();
    card.clock = 10;
    timer.End();
    Finish();
    CHECK_EQUAL(timer.Take(), 0);
}

void CheckGpuTimer()
{
    CheckNoTimer();

    if (const auto timer = render_output::GpuTimer::Create(&TimerLoader)) {
        CheckImages(*timer);
        CheckWaits(*timer);
        CheckFull(*timer);
    }
    else {
        CHECK(timer != nullptr);
    }

    CHECK(card.made != 0);
    CHECK_EQUAL(card.deleted, card.made);
    CHECK(!card.misused);
}

} // namespace

int main(int argc, char** argv)
{
    if (argc > 1 && std::string_view(argv[1]) == "real") {
        return RunRealTests();
    }

    CheckVersion();
    CheckSamples();
    CheckLoading();
    CheckGpuTimer();

    if (test::failures != 0) {
        fmt::println("{} check(s) failed", test::failures);
    }

    return test::failures;
}
