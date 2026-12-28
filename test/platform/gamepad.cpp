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

// The tests of src/shared/platform/gamepad, on a gamepad SDL makes in memory (its virtual joystick, of the one device
// the tests' start lets through): plugged, it is told with its name; its face buttons' labels; its motors, by what the
// virtual gamepad is asked; unplugged, it is told and no longer answers. Its buttons and axes are events pushed into
// SDL's queue at chosen times: a button by its place with its own time, a stick's ends as -1 and 1, a trigger's half, a
// button and an axis the layer does not know left out; the gamepad's own state read at a poll; the system's
// gamepads stopped, the gamepad plugged told unplugged, then started again, and one plugged after found. The pointer hidden and shown.
#include "platform.h"

#include <check.h>

#include <shared/platform/gamepad/gamepad.h>
#include <shared/platform/input/input.h>
#include <shared/platform/window/window.h>

#include <SDL3/SDL.h>

#include <chrono>
#include <span>
#include <variant>

namespace {

using namespace std::chrono_literals;

// what the virtual gamepad's motors were last asked
struct Motors {
    Uint16 low = 0;
    Uint16 high = 0;
    int asked = 0;
};

// the virtual gamepad's rumble: keeps what it is asked
bool SDLCALL OnRumble(void* userdata, Uint16 low, Uint16 high)
{
    auto* const motors = static_cast<Motors*>(userdata);
    motors->low = low;
    motors->high = high;
    ++motors->asked;
    return true;
}

// plugs a gamepad made in memory, of the device the tests let through; 0, with a failed check, when SDL refuses
SDL_JoystickID Plug(Motors& motors)
{
    SDL_VirtualJoystickDesc description;
    SDL_INIT_INTERFACE(&description);
    description.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    description.vendor_id = kTestGamepadVendor;
    description.product_id = kTestGamepadProduct;
    description.naxes = SDL_GAMEPAD_AXIS_COUNT;
    description.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    description.name = "Test Pad";
    description.userdata = &motors;
    description.Rumble = OnRumble;
    const SDL_JoystickID id = SDL_AttachVirtualJoystick(&description);
    CHECK(id != 0);
    return id;
}

// the one event of a list as the type expected; nullptr, with a failed check, when it is not that
template <typename T> const T* Only(std::span<const platform::Event> events)
{
    CHECK_EQUAL(events.size(), 1U);

    if (events.size() != 1) {
        return nullptr;
    }

    const T* const event = std::get_if<T>(&events.front());
    CHECK(event != nullptr);
    return event;
}

// pushes a gamepad's button dated at a number of nanoseconds
void PushButton(SDL_JoystickID gamepad, Uint8 button, bool down, Uint64 timestamp)
{
    SDL_Event event{};
    event.gbutton.type = down ? SDL_EVENT_GAMEPAD_BUTTON_DOWN : SDL_EVENT_GAMEPAD_BUTTON_UP;
    event.gbutton.timestamp = timestamp;
    event.gbutton.which = gamepad;
    event.gbutton.button = button;
    event.gbutton.down = down;
    CHECK(SDL_PushEvent(&event));
}

// pushes a gamepad's axis dated at a number of nanoseconds
void PushAxis(SDL_JoystickID gamepad, Uint8 axis, Sint16 value, Uint64 timestamp)
{
    SDL_Event event{};
    event.gaxis.type = SDL_EVENT_GAMEPAD_AXIS_MOTION;
    event.gaxis.timestamp = timestamp;
    event.gaxis.which = gamepad;
    event.gaxis.axis = axis;
    event.gaxis.value = value;
    CHECK(SDL_PushEvent(&event));
}

// an axis pushed and read back: its value, or 99 with a failed check
float Axis(platform::Input& input, SDL_JoystickID gamepad, SDL_GamepadAxis axis, Sint16 value)
{
    PushAxis(gamepad, static_cast<Uint8>(axis), value, 5);
    const auto* const event = Only<platform::GamepadAxisEvent>(input.Poll());
    return event != nullptr ? event->value : 99.0F;
}

// the buttons and the axes, as events at chosen times
void CheckButtonsAndAxes(platform::Input& input, SDL_JoystickID gamepad)
{
    PushButton(gamepad, SDL_GAMEPAD_BUTTON_EAST, true, 1234);

    if (const auto* const button = Only<platform::GamepadButtonEvent>(input.Poll())) {
        CHECK(button->time == 1234ns);
        CHECK_EQUAL(button->gamepad, gamepad);
        CHECK(button->button == platform::GamepadButton::East);
        CHECK(button->down);
    }

    PushButton(gamepad, SDL_GAMEPAD_BUTTON_MISC6, false, 2'000'000);

    if (const auto* const button = Only<platform::GamepadButtonEvent>(input.Poll())) {
        CHECK(button->time == 2'000'000ns);
        CHECK(button->button == platform::GamepadButton::Misc6);
        CHECK(!button->down);
    }

    // a stick from -1 to 1, SDL's lowest value being -1 too; a trigger from 0 to 1
    CHECK(Axis(input, gamepad, SDL_GAMEPAD_AXIS_LEFTX, 32767) == 1.0F);
    CHECK(Axis(input, gamepad, SDL_GAMEPAD_AXIS_RIGHTY, -32768) == -1.0F);
    CHECK(Axis(input, gamepad, SDL_GAMEPAD_AXIS_RIGHTY, 0) == 0.0F);
    const float half = Axis(input, gamepad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 16384);
    CHECK(half > 0.49F && half < 0.51F);

    PushAxis(gamepad, SDL_GAMEPAD_AXIS_LEFTY, 100, 77);

    if (const auto* const axis = Only<platform::GamepadAxisEvent>(input.Poll())) {
        CHECK(axis->time == 77ns);
        CHECK(axis->axis == platform::GamepadAxis::LeftY);
        CHECK_EQUAL(axis->gamepad, gamepad);
    }

    // a button and an axis SDL may add after this version
    PushButton(gamepad, SDL_GAMEPAD_BUTTON_COUNT, true, 3);
    PushAxis(gamepad, SDL_GAMEPAD_AXIS_COUNT, 5, 4);
    CHECK(input.Poll().empty());
}

// the gamepad's own state, read by the layer at a poll: SDL no longer reads it by itself
void CheckRead(platform::Input& input, SDL_JoystickID gamepad)
{
    SDL_Joystick* const joystick = SDL_GetJoystickFromID(gamepad);
    CHECK(joystick != nullptr);

    if (joystick == nullptr) {
        return;
    }

    CHECK(SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_NORTH, true));

    if (const auto* const button = Only<platform::GamepadButtonEvent>(input.Poll())) {
        CHECK(button->button == platform::GamepadButton::North);
        CHECK(button->down);
    }

    CHECK(SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_NORTH, false));

    if (const auto* const button = Only<platform::GamepadButtonEvent>(input.Poll())) {
        CHECK(!button->down);
    }
}

// what a gamepad is asked: its name, its face buttons' labels, its motors
void CheckAsked(platform::Input& input, SDL_JoystickID gamepad, const Motors& motors)
{
    platform::Gamepads& pads = input.Pads();
    CHECK_EQUAL(pads.Name(gamepad), "Test Pad");
    CHECK(pads.Name(gamepad + 1000).empty());

    // a gamepad of no known maker has an Xbox gamepad's letters
    CHECK(pads.Label(gamepad, platform::GamepadButton::South) == platform::GamepadLabel::A);
    CHECK(pads.Label(gamepad, platform::GamepadButton::North) == platform::GamepadLabel::Y);
    CHECK(pads.Label(gamepad, platform::GamepadButton::Start) == platform::GamepadLabel::None);
    CHECK(pads.Label(gamepad + 1000, platform::GamepadButton::South) == platform::GamepadLabel::None);

    CHECK(pads.Rumble(gamepad, {.low = 0.5F, .high = 2.0F}, 100ms));
    CHECK_EQUAL(motors.asked, 1);
    CHECK(motors.low > 32000 && motors.low < 33000);
    CHECK_EQUAL(motors.high, 65535);
    CHECK(pads.Rumble(gamepad, {.low = -1.0F, .high = 0.0F}, 0ms));
    CHECK_EQUAL(motors.low, 0);
    CHECK_EQUAL(motors.high, 0);
    CHECK(!pads.Rumble(gamepad + 1000, {.low = 1.0F, .high = 1.0F}, 100ms));
}

// a gamepad plugged, read, asked and unplugged
void CheckGamepad(platform::Input& input)
{
    Motors motors;
    const SDL_JoystickID gamepad = Plug(motors);

    if (gamepad == 0) {
        return;
    }

    if (const auto* const change = Only<platform::GamepadChangeEvent>(input.Poll())) {
        CHECK_EQUAL(change->gamepad, gamepad);
        CHECK(change->plugged);
    }

    CheckButtonsAndAxes(input, gamepad);
    CheckRead(input, gamepad);
    CheckAsked(input, gamepad, motors);

    CHECK(SDL_DetachVirtualJoystick(gamepad));

    if (const auto* const change = Only<platform::GamepadChangeEvent>(input.Poll())) {
        CHECK_EQUAL(change->gamepad, gamepad);
        CHECK(!change->plugged);
    }

    CHECK(input.Pads().Name(gamepad).empty());
    CHECK(!input.Pads().Rumble(gamepad, {.low = 1.0F, .high = 1.0F}, 100ms));
}

// the system's gamepads stopped, the gamepad plugged told unplugged and nothing read, then started again, and one
// plugged after found
void CheckRestart(platform::Input& input)
{
#ifdef SDL_PLATFORM_WINDOWS
    CHECK(platform::HasOldGamepadDriver());
#else
    CHECK(!platform::HasOldGamepadDriver());
#endif

    Motors motors;
    const SDL_JoystickID before = Plug(motors);

    if (const auto* const change = Only<platform::GamepadChangeEvent>(input.Poll())) {
        CHECK(change->plugged);
    }

    CHECK(input.SetGamepadsRead(platform::GamepadsRead::None));

    if (const auto* const change = Only<platform::GamepadChangeEvent>(input.Poll())) {
        CHECK_EQUAL(change->gamepad, before);
        CHECK(!change->plugged);
    }

    CHECK(input.Pads().Name(before).empty());
    CHECK(SDL_WasInit(SDL_INIT_JOYSTICK | SDL_INIT_GAMEPAD) == 0);
    CHECK(input.Poll().empty());

    // SDL's gamepad made in memory goes with SDL's gamepads: it is not found again
    CHECK(input.SetGamepadsRead(platform::GamepadsRead::Current));
    CHECK(input.Poll().empty());
    const SDL_JoystickID after = Plug(motors);

    if (const auto* const change = Only<platform::GamepadChangeEvent>(input.Poll())) {
        CHECK_EQUAL(change->gamepad, after);
        CHECK(change->plugged);
    }

    CHECK_EQUAL(input.Pads().Name(after), "Test Pad");
    CHECK(SDL_DetachVirtualJoystick(after));
    static_cast<void>(input.Poll());

    // stopped before the gamepad plugged was told, as at a start with the gamepads off: it never is
    static_cast<void>(Plug(motors));
    CHECK(input.SetGamepadsRead(platform::GamepadsRead::None));
    CHECK(input.Poll().empty());
    CHECK(input.SetGamepadsRead(platform::GamepadsRead::Current));
    static_cast<void>(input.Poll());
}

} // namespace

void RunGamepadTests()
{
    if (!StartOnDummyDriver()) {
        return;
    }

    {
        auto window =
            platform::Window::Open("modernjk_test_platform", platform::WindowSettings{.state = platform::DisplayState::Window}, platform::Context::None);
        CHECK(window.has_value());

        if (window) {
            platform::Input input(*window);
            // what the window's opening put in the queue is not this test's
            static_cast<void>(input.Poll());
            CheckGamepad(input);
            CheckRestart(input);

            // the pointer hidden and shown, and asked again for the state it has
            CHECK(input.SetPointerShown(false));
            CHECK(input.SetPointerShown(false));
            CHECK(input.SetPointerShown(true));
        }
    }

    platform::Stop();
}
