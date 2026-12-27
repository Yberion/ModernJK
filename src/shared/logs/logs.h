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

// The programs' logs: text files that a thread of their own writes, so that the game never waits for the disk. A text is
// copied into a buffer and the call returns; the thread writes what waits every few milliseconds, and a crash handler
// writes it at once.
//
//     logs::RescueOnCrash();                                              // once, first in the program
//     logs::Write(logs::Log::CONSOLE, "...");                             // waits for its file
//     logs::Open(logs::Log::CONSOLE, "base/qconsole.log", logs::Start::NEW_FILE);
//     logs::Write(logs::Log::CONSOLE, "^1ERROR: no such map\n");          // "ERROR: no such map" in the file
//     logs::Flush();                                                      // a line that matters: in the file now
//
// Any thread may write; the main one opens and closes. Nothing here throws, but a system without a thread left ends the
// program at the first Open. A write that the disk refuses is lost: there is nowhere to tell it.

#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace logs {

enum class Log : std::uint8_t {
    CONSOLE, // what the console shows, without its colour codes (^1)
    GAMES,   // the multiplayer's games: who joined, killed and won
    SECURITY // the multiplayer's refused commands and connections
};
inline constexpr std::size_t LOG_COUNT = 3;

enum class Start : std::uint8_t {
    NEW_FILE, // the file there was is kept beside it: qconsole.log becomes qconsole.previous.log
    APPEND    // after what the file holds
};

// The log's file, for what waits for it and what comes next. False when it cannot be opened.
[[nodiscard]] bool Open(Log log, const char* path, Start start);
// Any part of a line, or several. The texts given before the log is opened go into its file once it is; without one,
// they are dropped when the 64 KB that wait are full. Those of a full buffer are written by the caller.
void Write(Log log, std::string_view text) noexcept;
// Writes what waits, in every log, before it returns; nothing before the first log is opened
void Flush() noexcept;
void Close(Log log) noexcept;

// Has a crash of any thread write what waits, then end the program as it would have. To call once, by the main thread,
// whose stack alone gets the room the handler needs once it overflowed.
void RescueOnCrash() noexcept;
// What a crash calls. It waits for another thread that writes, 0.2 s at most: the crash may be in the writing itself.
void Rescue() noexcept;

} // namespace logs
