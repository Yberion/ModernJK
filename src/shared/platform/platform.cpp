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

// platform.cpp -- the layer's start and stop, its clock, the clipboard and the error's message box, over SDL 3. The
// clock is SDL's (SDL_GetTicksNS), the one its events are dated on, so that an event's time and the program's time
// compare without a conversion.
#include "platform.h"

#include <fmt/format.h>
#include <SDL3/SDL_clipboard.h>
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_messagebox.h>
#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_timer.h>
#include <SDL3/SDL_version.h>
#include <SDL3/SDL_video.h>

#include <memory>
#include <expected>
#include <string>

namespace platform {

// The time now, on SDL's clock.
Time Now() noexcept
{
    return Time{static_cast<Time::rep>(SDL_GetTicksNS())};
}

// SDL_DelayNS: on Windows a waitable timer of high resolution (Windows 10 1803 and later), nanosleep elsewhere.
void SleepFor(Time duration) noexcept
{
    if (duration > Time::zero()) {
        SDL_DelayNS(static_cast<Uint64>(duration.count()));
    }
}

// Starts SDL's video (its events with it) and its gamepads, which it then tells of as they are plugged. On Windows the keyboard is read raw, on SDL's own
// thread, which dates each key when it arrives instead of when the program reads its messages.
std::expected<void, std::string> Start(const std::string& name, const std::string& version)
{
    SDL_SetAppMetadata(name.c_str(), version.c_str(), nullptr);
    SDL_SetHint(SDL_HINT_WINDOWS_RAW_KEYBOARD, "1");
    // On Windows the gamepads are read through XInput and SDL's own HID drivers (the Xbox, PlayStation and Nintendo
    // gamepads and those made after them); DirectInput, for the gamepads older than XInput, is left out: listing its
    // devices takes 54 ms of every start, measured, against 2 ms without it. A program turns it on for the player
    // who has such a gamepad (Input::SetOldGamepadsRead).
    SDL_SetHint(SDL_HINT_JOYSTICK_DIRECTINPUT, "0");
    // SDL reads the gamepads and looks for new ones at every poll of its events unless told not to: the layer does
    // it itself, once a second while no gamepad is plugged (gamepad/gamepad.cpp)
    SDL_SetHint(SDL_HINT_AUTO_UPDATE_JOYSTICKS, "0");

    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
        return std::unexpected(fmt::format("the system's video and gamepads could not be started: {}", SDL_GetError()));
    }

    return {};
}

// Closes SDL.
void Stop() noexcept
{
    SDL_Quit();
}

// The library's version and revision, and the video driver once started.
std::string Description()
{
    const int version = SDL_GetVersion();
    const char* const driver = SDL_GetCurrentVideoDriver();
    return fmt::format("SDL {}.{}.{} ({}), video driver {}", SDL_VERSIONNUM_MAJOR(version), SDL_VERSIONNUM_MINOR(version), SDL_VERSIONNUM_MICRO(version),
                       SDL_GetRevision(), driver != nullptr ? driver : "none");
}

// The clipboard's text; SDL returns a copy to free, empty when there is none.
std::string ClipboardText()
{
    const std::unique_ptr<char, void (*)(void*)> text(SDL_GetClipboardText(), SDL_free);
    return text ? std::string(text.get()) : std::string();
}

// The system's message box; without a display SDL fails, and the text is already in the program's log.
void ShowError(const std::string& title, const std::string& text) noexcept
{
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, title.c_str(), text.c_str(), nullptr);
}

} // namespace platform
