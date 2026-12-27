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

#include "logs.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <memory>
#include <mutex>
#include <new> // IWYU pragma: keep
#include <optional>
#include <span>
#include <stop_token>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <tuple>
#include <utility>

namespace logs {

namespace {

constexpr std::size_t BUFFER_SIZE = std::size_t{64} * 1024;
constexpr std::size_t LONGEST_PART = BUFFER_SIZE / 4; // of a text: a longer one waits in several
constexpr std::chrono::milliseconds WRITING_PERIOD{20};
constexpr std::chrono::milliseconds RESCUE_PATIENCE{200};

// What stands in the buffer before a text that waits
struct Header {
    std::uint32_t size; // the text's
    Log log;
};

struct FileCloser {
    void operator()(std::FILE* file) const noexcept { std::ignore = std::fclose(file); } // NOLINT(cppcoreguidelines-owning-memory): the owner is the unique_ptr
};

struct State {
    // Two locks, so that a thread that writes a text never waits for the disk while there is room: `writing` is held
    // while the files are written, `waiting` for a copy only. Taken in this order.
    std::mutex writing;    // the files, and the buffer that is not in front
    std::mutex waiting;    // the buffer in front, and the two below
    std::size_t front = 0; // the buffer that takes the texts
    std::size_t used = 0;  // its bytes
    std::array<std::array<char, BUFFER_SIZE>, 2> buffers{};
    std::array<std::unique_ptr<std::FILE, FileCloser>, LOG_COUNT> files;
    std::optional<std::jthread> writer;
};

// This thread holds `waiting` and reads the text its caller gave, which may be anywhere. Atomic for the crash handler, which
// may interrupt it.
constinit thread_local std::atomic<bool> copying{false}; // NOLINT(cppcoreguidelines-avoid-non-const-global-variables): a handler is given nothing of ours

// Never destroyed: another thread may still write while the program ends
State& TheState() noexcept
{
    alignas(State) static std::array<std::byte, sizeof(State)> memory;
    static State& state = *::new (static_cast<void*>(memory.data())) State;
    return state;
}

// False when the buffer has no room left for the text
[[nodiscard]] bool Add(State& state, Log log, std::string_view text) noexcept
{
    const std::scoped_lock waiting(state.waiting);
    const std::span<char> room = std::span(state.buffers[state.front]).subspan(state.used);

    if (room.size() < sizeof(Header) + text.size())
        return false;

    const Header header{.size = static_cast<std::uint32_t>(text.size()), .log = log};
    std::memcpy(room.data(), &header, sizeof(header));
    copying.store(true, std::memory_order_relaxed);
    std::atomic_signal_fence(std::memory_order_seq_cst); // the copy stays between the two marks
    std::memcpy(room.subspan(sizeof(header)).data(), text.data(), text.size());
    std::atomic_signal_fence(std::memory_order_seq_cst);
    copying.store(false, std::memory_order_relaxed);
    state.used += sizeof(header) + text.size();
    return true;
}

// The texts that wait, and the other buffer in front; the two locks are held
[[nodiscard]] std::span<char> TakeWaiting(State& state) noexcept
{
    const std::span<char> texts = std::span(state.buffers[state.front]).first(std::exchange(state.used, 0));
    state.front = 1 - state.front;
    return texts;
}

// Takes the colour codes (^ and a digit) out of a text, in its place, and returns its new size
[[nodiscard]] std::size_t RemoveColours(std::span<char> text) noexcept
{
    std::size_t kept = 0;

    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '^' && i + 1 < text.size() && text[i + 1] >= '0' && text[i + 1] <= '9')
            ++i;
        else
            text[kept++] = text[i];
    }

    return kept;
}

// Writes texts that were taken; `writing` is held. The texts that follow each other in one log are brought together over
// their headers, and written at once.
void WriteTexts(State& state, std::span<char> left) noexcept
{
    while (left.size() >= sizeof(Header)) {
        const std::span<char> together = left;
        std::size_t size = 0;
        Header header{};
        std::memcpy(&header, left.data(), sizeof(header));
        const Log log = header.log;

        while (header.log == log) {
            // A crash may come from a write over the buffer: what cannot be a header ends it
            if (static_cast<std::size_t>(log) >= LOG_COUNT || header.size > left.size() - sizeof(header)) {
                left = {};
                break;
            }

            std::memmove(together.subspan(size).data(), left.subspan(sizeof(header)).data(), header.size);
            size += header.size;
            left = left.subspan(sizeof(header) + header.size);

            if (left.size() < sizeof(header))
                break;

            std::memcpy(&header, left.data(), sizeof(header));
        }

        if (log == Log::CONSOLE)
            size = RemoveColours(together.first(size));

        if (static_cast<std::size_t>(log) < LOG_COUNT && state.files[static_cast<std::size_t>(log)])
            std::ignore = std::fwrite(together.data(), 1, size, state.files[static_cast<std::size_t>(log)].get());
    }
}

// Writes every text that waited when it was called; `writing` is held
void WriteWaiting(State& state) noexcept
{
    std::span<char> texts;
    {
        const std::scoped_lock waiting(state.waiting);
        texts = TakeWaiting(state);
    }
    WriteTexts(state, texts);
}

// At the program's exit, whichever way it ends
void CloseAll() noexcept
{
    State& state = TheState();
    state.writer.reset(); // stops it, and waits for its end
    const std::scoped_lock writing(state.writing);
    WriteWaiting(state);

    for (auto& file : state.files)
        file.reset();
}

// The crashed thread may hold the lock itself. The standard leaves its try_lock undefined; the locks of Windows and of
// POSIX, on which the standard libraries stand, refuse it.
[[nodiscard]] bool LockWithinPatience(std::unique_lock<std::mutex>& lock) noexcept
{
    const auto end = std::chrono::steady_clock::now() + RESCUE_PATIENCE;

    while (!lock.try_lock()) {
        if (std::chrono::steady_clock::now() >= end)
            return false;

        std::this_thread::sleep_for(std::chrono::milliseconds{1});
    }

    return true;
}

} // namespace

bool Open(Log log, const char* path, Start start)
{
    State& state = TheState();

    if (start == Start::NEW_FILE) {
        std::string previous(path);
        const std::size_t name = previous.find_last_of("/\\") + 1; // 0 without a folder
        previous.insert(std::min(previous.find('.', name), previous.size()), ".previous");
        std::error_code error; // the first run has no file; another program may have it open, and then the one before is kept
        std::filesystem::rename(path, previous, error);
    }

    // Opened at its end: a file that could not be renamed, open in another program, keeps the lines it has
    std::unique_ptr<std::FILE, FileCloser> file(std::fopen(path, "ab"));

    if (!file)
        return false;

    // Without a buffer of the C library's: each write is in the file once it returns, and allocates nothing in a crash
    std::ignore = std::setvbuf(file.get(), nullptr, _IONBF, 0);
    {
        const std::scoped_lock writing(state.writing);
        state.files[static_cast<std::size_t>(log)] = std::move(file);
    }

    if (!state.writer) {
        std::ignore = std::atexit(&CloseAll);
        state.writer.emplace([](const std::stop_token& stop) {
            while (!stop.stop_requested()) {
                std::this_thread::sleep_for(WRITING_PERIOD);
                Flush();
            }
        });
    }

    return true;
}

void Write(Log log, std::string_view text) noexcept
{
    State& state = TheState();

    while (!text.empty()) {
        std::string_view part = text;
        part.remove_suffix(text.size() - std::min(text.size(), LONGEST_PART));

        if (Add(state, log, part)) {
            text.remove_prefix(part.size());
        }
        else {
            const std::scoped_lock writing(state.writing);
            WriteWaiting(state);
        }
    }
}

void Flush() noexcept
{
    State& state = TheState();
    const std::scoped_lock writing(state.writing);

    // Before the first opening, what waits is for the files to come
    if (std::ranges::any_of(state.files, [](const auto& file) { return file != nullptr; }))
        WriteWaiting(state);
}

void Close(Log log) noexcept
{
    State& state = TheState();
    const std::scoped_lock writing(state.writing);
    WriteWaiting(state);
    state.files[static_cast<std::size_t>(log)].reset();
}

void Rescue() noexcept
{
    State& state = TheState();

    // The crash is in the copy of a text: its lock is given back, which the writing thread may already wait for. The code
    // that the crash interrupted never goes on, or it would give it back a second time.
    if (copying.exchange(false, std::memory_order_relaxed))
        state.waiting.unlock();

    std::unique_lock writing(state.writing, std::defer_lock);

    if (LockWithinPatience(writing))
        WriteWaiting(state);
}

} // namespace logs
