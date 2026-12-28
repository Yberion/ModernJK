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

// gamepad.h -- the gamepads: every gamepad the system knows the layout of is opened when it is plugged and closed
// when it is unplugged, while the program runs. While none is plugged the system is asked for one once a second,
// and nothing else of a gamepad is done. A button is named by its place on the gamepad, the same on every
// gamepad; the letter or the sign printed on a face button is asked apart (Label). The sticks and the triggers come as
// they are read, without a dead zone. The events come through platform::Input::Poll, among the others and in order.
// Example: an engine tells the player which gamepad he plugged, and reads its buttons:
//     for (const platform::Event& event : input.Poll()) {
//         if (const auto* change = std::get_if<platform::GamepadChangeEvent>(&event)) { /* input.Pads().Name(change->gamepad) */ }
//         if (const auto* button = std::get_if<platform::GamepadButtonEvent>(&event)) { /* button->button, button->down */ }
//     }
#pragma once

#include <shared/platform/platform.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>

struct SDL_Gamepad;
union SDL_Event;

namespace platform {

// A gamepad while it is plugged: a number the system gives it, never given again to another while the program runs.
using GamepadId = std::uint32_t;

// A gamepad's buttons, by their place.
enum class GamepadButton {
    // the four face buttons: the bottom one (A on an Xbox gamepad, the cross on a PlayStation one), the right one, the
    // left one, the top one
    South,
    East,
    West,
    North,
    Back,
    Guide,
    Start,
    // a press on a stick
    LeftStick,
    RightStick,
    LeftShoulder,
    RightShoulder,
    DpadUp,
    DpadDown,
    DpadLeft,
    DpadRight,
    // the share, capture or microphone button
    Misc1,
    // the paddles under the gamepad: the upper and the lower one of each hand
    RightPaddle1,
    LeftPaddle1,
    RightPaddle2,
    LeftPaddle2,
    Touchpad,
    Misc2,
    Misc3,
    Misc4,
    Misc5,
    Misc6,
};

// how many buttons a gamepad can have
inline constexpr int kGamepadButtons = 26;

// What is printed on a face button of a gamepad.
enum class GamepadLabel { None, A, B, X, Y, Cross, Circle, Square, Triangle };

// A gamepad's sticks and triggers.
enum class GamepadAxis { LeftX, LeftY, RightX, RightY, LeftTrigger, RightTrigger };

// how many sticks' axes and triggers a gamepad has
inline constexpr int kGamepadAxes = 6;

// The strength of a gamepad's two motors, each from 0, still, to 1: the heavy one (a low rumble) and the light one (a
// high buzz).
struct GamepadMotors {
    float low = 0.0F;
    float high = 0.0F;
};

// A button pressed or released.
struct GamepadButtonEvent {
    Time time{};
    GamepadId gamepad = 0;
    GamepadButton button{};
    bool down = false;
};

// A stick or a trigger moved.
struct GamepadAxisEvent {
    Time time{};
    GamepadId gamepad = 0;
    GamepadAxis axis{};
    // a stick from -1 to 1, to the right and down; a trigger from 0, released, to 1
    float value = 0.0F;
};

// A gamepad plugged, or found plugged when the layer starts, or unplugged.
struct GamepadChangeEvent {
    Time time{};
    GamepadId gamepad = 0;
    bool plugged = false;
};

using GamepadEvent = std::variant<GamepadButtonEvent, GamepadAxisEvent, GamepadChangeEvent>;

// Whether the system has a driver of its own for the gamepads older than today's: Windows has DirectInput, for the
// gamepads from before XInput. The layer leaves it out unless asked (Gamepads::Restart): listing its devices slows
// every start of the program.
[[nodiscard]] bool HasOldGamepadDriver() noexcept;

// Which gamepads are read: none, the system's gamepads then stopped; today's; today's and those the old driver reads.
enum class GamepadsRead { None, Current, WithOld };

// The gamepads plugged, each open while it is.
class Gamepads {
public:
    // Reads the gamepads, before their events are taken: at every call while one is open; while none is, once a
    // second, which is how soon a gamepad plugged is found.
    void Update(Time now);

    // Closes every gamepad: those it closed, which the program is to take as unplugged.
    [[nodiscard]] std::vector<GamepadId> CloseAll();

    // Stops the system's gamepads, once every gamepad is closed, and starts them again when some are to be read: the
    // gamepads plugged are then told again as they are found. False when the system's gamepads did not start again:
    // none is read then.
    [[nodiscard]] bool Restart(GamepadsRead read);

    // What an event of SDL's says of a gamepad, opening the one plugged and closing the one unplugged; nothing for
    // any other event.
    [[nodiscard]] std::optional<GamepadEvent> Take(const SDL_Event& event);

    // The name the system gives a gamepad ("Xbox Series X Controller"); empty for one that is not plugged.
    [[nodiscard]] std::string Name(GamepadId gamepad) const;

    // What is printed on a face button of a gamepad; None for another button and for a gamepad that is not plugged.
    [[nodiscard]] GamepadLabel Label(GamepadId gamepad, GamepadButton button) const;

    // Shakes a gamepad for a duration. It replaces the shake asked before; both motors at 0 stop it. False for a
    // gamepad that has no motor or is not plugged.
    [[nodiscard]] bool Rumble(GamepadId gamepad, GamepadMotors motors, Time duration);

private:
    struct Closer {
        void operator()(SDL_Gamepad* gamepad) const noexcept;
    };

    // the open gamepad of that number; nullptr when there is none
    [[nodiscard]] SDL_Gamepad* Find(GamepadId gamepad) const noexcept;

    std::vector<std::unique_ptr<SDL_Gamepad, Closer>> open_;
    // when the system is next asked for a gamepad, while none is open
    Time searchAt_{};
};

} // namespace platform
