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

// gamepad.cpp -- SDL 3's gamepads turned into the layer's own. SDL knows the layout of a gamepad from its own table
// of devices: it sends an event when one is plugged, the buttons by their place and the sticks from -32768 to 32767.
// SDL sends a gamepad's buttons and axes only once the gamepad is open, so each is opened as soon as it is plugged.
// SDL reads the gamepads and looks for new ones in one call, which the layer makes itself (platform::Start asks SDL
// not to make it at every poll of its events): at every poll while a gamepad is open, once a second otherwise.
#include "gamepad.h"

#include <shared/platform/platform.h>

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_stdinc.h>

#include <algorithm>
#include <cassert>
#include <chrono>
#include <utility>
#include <optional>
#include <string>
#include <vector>

namespace platform {

namespace {

// the layer's buttons and axes are SDL's, in SDL's order
static_assert(std::to_underlying(GamepadButton::South) == SDL_GAMEPAD_BUTTON_SOUTH);
static_assert(std::to_underlying(GamepadButton::DpadRight) == SDL_GAMEPAD_BUTTON_DPAD_RIGHT);
static_assert(std::to_underlying(GamepadButton::Misc6) == SDL_GAMEPAD_BUTTON_MISC6);
static_assert(kGamepadButtons == SDL_GAMEPAD_BUTTON_COUNT);
static_assert(std::to_underlying(GamepadAxis::LeftX) == SDL_GAMEPAD_AXIS_LEFTX);
static_assert(std::to_underlying(GamepadAxis::RightTrigger) == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER);
static_assert(kGamepadAxes == SDL_GAMEPAD_AXIS_COUNT);

// an axis of SDL at its end
constexpr float kAxisEnd = 32767.0F;
// a motor of SDL at its strongest
constexpr float kMotorEnd = 65535.0F;
// how often the system is asked for a gamepad while none is open
constexpr Time kSearchInterval = std::chrono::seconds(1);

// An event's time on the layer's clock.
Time TimeOf(Uint64 timestamp) noexcept
{
    return Time{static_cast<Time::rep>(timestamp)};
}

// An axis of SDL from -1 to 1: SDL's lowest value, -32768, is -1 too.
float AxisValue(Sint16 value) noexcept
{
    return std::max(static_cast<float>(value) / kAxisEnd, -1.0F);
}

// A motor's strength as SDL takes it.
Uint16 MotorValue(float strength) noexcept
{
    return static_cast<Uint16>(std::clamp(strength, 0.0F, 1.0F) * kMotorEnd);
}

// The layer's label of one of SDL's.
GamepadLabel LabelOf(SDL_GamepadButtonLabel label) noexcept
{
    switch (label) {
    case SDL_GAMEPAD_BUTTON_LABEL_A:
        return GamepadLabel::A;
    case SDL_GAMEPAD_BUTTON_LABEL_B:
        return GamepadLabel::B;
    case SDL_GAMEPAD_BUTTON_LABEL_X:
        return GamepadLabel::X;
    case SDL_GAMEPAD_BUTTON_LABEL_Y:
        return GamepadLabel::Y;
    case SDL_GAMEPAD_BUTTON_LABEL_CROSS:
        return GamepadLabel::Cross;
    case SDL_GAMEPAD_BUTTON_LABEL_CIRCLE:
        return GamepadLabel::Circle;
    case SDL_GAMEPAD_BUTTON_LABEL_SQUARE:
        return GamepadLabel::Square;
    case SDL_GAMEPAD_BUTTON_LABEL_TRIANGLE:
        return GamepadLabel::Triangle;
    default:
        return GamepadLabel::None;
    }
}

} // namespace

// DirectInput is Windows' own.
bool HasOldGamepadDriver() noexcept
{
#ifdef SDL_PLATFORM_WINDOWS
    return true;
#else
    return false;
#endif
}

// SDL closes the gamepad it opened.
void Gamepads::Closer::operator()(SDL_Gamepad* gamepad) const noexcept
{
    SDL_CloseGamepad(gamepad);
}

// Each gamepad's number is kept before its handle is closed.
std::vector<GamepadId> Gamepads::CloseAll()
{
    std::vector<GamepadId> closed;
    closed.reserve(open_.size());

    for (const auto& open : open_) {
        closed.push_back(SDL_GetGamepadID(open.get()));
    }

    open_.clear();
    return closed;
}

// SDL reads which drivers it uses when its gamepads start, so they are stopped and started again; it then tells
// of every gamepad plugged, as at the program's start.
bool Gamepads::Restart(GamepadsRead read)
{
    assert(open_.empty());
    SDL_QuitSubSystem(SDL_INIT_GAMEPAD);

    if (read == GamepadsRead::None) {
        return true;
    }

    SDL_SetHint(SDL_HINT_JOYSTICK_DIRECTINPUT, read == GamepadsRead::WithOld ? "1" : "0");
    searchAt_ = {};
    return SDL_InitSubSystem(SDL_INIT_GAMEPAD);
}

// SDL_UpdateGamepads reads the open gamepads and tells of those plugged since its last call; it does nothing while
// SDL's gamepads are stopped.
void Gamepads::Update(Time now)
{
    if (open_.empty()) {
        if (now < searchAt_) {
            return;
        }

        searchAt_ = now + kSearchInterval;
    }

    SDL_UpdateGamepads();
}

// The open gamepads are few: looked for one by one.
SDL_Gamepad* Gamepads::Find(GamepadId gamepad) const noexcept
{
    const auto found = std::ranges::find_if(open_, [gamepad](const auto& open) { return SDL_GetGamepadID(open.get()) == gamepad; });
    return found != open_.end() ? found->get() : nullptr;
}

// A gamepad SDL cannot open is not told to the program: nothing would come from it. SDL tells again of a gamepad
// that is open when its layout changes, which opens nothing.
std::optional<GamepadEvent> Gamepads::Take(const SDL_Event& event)
{
    switch (event.type) {
    case SDL_EVENT_GAMEPAD_ADDED:
        if (Find(event.gdevice.which) == nullptr) {
            if (SDL_Gamepad* const opened = SDL_OpenGamepad(event.gdevice.which)) {
                open_.emplace_back(opened);
                return GamepadChangeEvent{.time = TimeOf(event.gdevice.timestamp), .gamepad = event.gdevice.which, .plugged = true};
            }
        }

        return std::nullopt;
    case SDL_EVENT_GAMEPAD_REMOVED:
        if (std::erase_if(open_, [&event](const auto& open) { return SDL_GetGamepadID(open.get()) == event.gdevice.which; }) != 0) {
            return GamepadChangeEvent{.time = TimeOf(event.gdevice.timestamp), .gamepad = event.gdevice.which, .plugged = false};
        }

        return std::nullopt;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
    case SDL_EVENT_GAMEPAD_BUTTON_UP:
        if (event.gbutton.button < kGamepadButtons) {
            return GamepadButtonEvent{.time = TimeOf(event.gbutton.timestamp),
                                      .gamepad = event.gbutton.which,
                                      .button = static_cast<GamepadButton>(event.gbutton.button),
                                      .down = event.gbutton.down};
        }

        return std::nullopt;
    case SDL_EVENT_GAMEPAD_AXIS_MOTION:
        if (event.gaxis.axis < kGamepadAxes) {
            return GamepadAxisEvent{.time = TimeOf(event.gaxis.timestamp),
                                    .gamepad = event.gaxis.which,
                                    .axis = static_cast<GamepadAxis>(event.gaxis.axis),
                                    .value = AxisValue(event.gaxis.value)};
        }

        return std::nullopt;
    default:
        return std::nullopt;
    }
}

// SDL's name of the gamepad, which it may not have.
std::string Gamepads::Name(GamepadId gamepad) const
{
    SDL_Gamepad* const open = Find(gamepad);
    const char* const name = open != nullptr ? SDL_GetGamepadName(open) : nullptr;
    return name != nullptr ? std::string(name) : std::string();
}

// SDL knows what a gamepad of each kind prints on its four face buttons.
GamepadLabel Gamepads::Label(GamepadId gamepad, GamepadButton button) const
{
    SDL_Gamepad* const open = Find(gamepad);
    return open != nullptr ? LabelOf(SDL_GetGamepadButtonLabel(open, static_cast<SDL_GamepadButton>(button))) : GamepadLabel::None;
}

// SDL_RumbleGamepad: each call replaces the one before, and SDL stops the motors itself when the duration ends.
bool Gamepads::Rumble(GamepadId gamepad, GamepadMotors motors, Time duration)
{
    SDL_Gamepad* const open = Find(gamepad);
    const auto milliseconds = std::chrono::duration_cast<std::chrono::milliseconds>(std::max(duration, Time::zero())).count();
    return open != nullptr && SDL_RumbleGamepad(open, MotorValue(motors.low), MotorValue(motors.high), static_cast<Uint32>(milliseconds));
}

} // namespace platform
