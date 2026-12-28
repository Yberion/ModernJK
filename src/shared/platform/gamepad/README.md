# The gamepads

Every gamepad the system knows the layout of (`gamepad.h`, `gamepad.cpp`), through SDL 3's gamepad API: opened when it is plugged, closed when it is unplugged, while the program runs. Its events come through `platform::Input::Poll()`, among the keyboard's and the mouse's and in order; what a gamepad is asked (its name, its buttons' labels, its motors) is asked of `Input::Pads()`.

## In the game

A player plugs a gamepad while playing and it works, with nothing to turn on; he unplugs it and the game knows. A button is the same button on every gamepad, by its place: the bottom face button jumps on an Xbox, a PlayStation and a Nintendo gamepad alike, and the menus name it by what that gamepad prints on it, A or the cross. A stick comes as it is read, so that the game alone decides its dead zone and its curve.

## The events

| event | when | what it holds |
|---|---|---|
| `GamepadChangeEvent` | a gamepad plugged, or found plugged when the layer starts, or unplugged | the gamepad, `plugged` |
| `GamepadButtonEvent` | a button pressed or released | the gamepad, the button by its place (`GamepadButton`), `down` |
| `GamepadAxisEvent` | a stick or a trigger moved | the gamepad, the axis (`GamepadAxis`), its value: a stick from -1 to 1, to the right and down; a trigger from 0 to 1 |

## Rules

- While no gamepad is plugged, the system is asked for one once a second (`Gamepads::Update`, called by `Input::Poll`), and nothing else is done: a gamepad plugged works within the second. While one is plugged the gamepads are read at every poll, so one unplugged is told at once. SDL would read them at every poll of its events in both cases (`SDL_HINT_AUTO_UPDATE_JOYSTICKS`, set to 0 by `platform::Start`): 0.04 µs a poll without a gamepad, measured on 29 November 2026, which a second's wait makes independent of the frame rate.
- A button is named by its place (`South`, `East`, `LeftShoulder`, `DpadUp`...), SDL's own names; `Gamepads::Label` gives what a gamepad prints on one of its four face buttons (`A`, `Cross`...), `None` for the others.
- The layer applies no dead zone and no curve, and reads the triggers as axes: a program that wants a trigger as a button chooses its threshold.
- An event's time is the time SDL read the gamepad at, which is when the program polls, not when the button moved: SDL reads the gamepads when asked (`SDL_UpdateGamepads`), which the layer does at each poll. A button pressed between two polls is dated at the second one.
- SDL sends nothing of a gamepad while the window has not the keyboard's focus, but the releases and the moves back to the centre; a program keeps the last values it got, so it puts the sticks at rest itself when it loses the focus.
- A joystick SDL has no layout for (a flight stick, a wheel) is not a gamepad and is not read.
- On Windows the gamepads are read through XInput and SDL's own HID drivers; DirectInput is left out (`SDL_HINT_JOYSTICK_DIRECTINPUT`, set by `platform::Start`): listing its devices took 54 ms of every start, against 2 ms without it, measured on 29 November 2026. A gamepad older than XInput, which speaks DirectInput only, is read once the program asks for it (`Input::SetGamepadsRead(GamepadsRead::WithOld)`, where `HasOldGamepadDriver()` is true): SDL's gamepads are stopped and started again with the driver, every gamepad plugged told unplugged and then found again. The hint does nothing on the other systems.
- A program that wants no gamepad stops SDL's (`Input::SetGamepadsRead(GamepadsRead::None)`): each gamepad plugged is told unplugged, its motors still, and nothing of a gamepad is read or looked for until the gamepads are read again.
- `Gamepads::Rumble` replaces the shake asked before, and SDL stops the motors when the duration ends; a gamepad without a motor returns false.
- A gamepad SDL cannot open is not told to the program.

## Example

```cpp
for (const platform::Event& event : input.Poll()) {
    if (const auto* change = std::get_if<platform::GamepadChangeEvent>(&event)) {
        if (change->plugged) {
            Print(input.Pads().Name(change->gamepad)); // "Xbox Series X Controller"
        }
    }
    else if (const auto* button = std::get_if<platform::GamepadButtonEvent>(&event)) {
        if (button->button == platform::GamepadButton::South && button->down) {
            Jump();
            // a short buzz of the light motor
            std::ignore = input.Pads().Rumble(button->gamepad, {.low = 0.0F, .high = 0.4F}, std::chrono::milliseconds(80));
        }
    }
}
```

## Tests

`test/platform/gamepad.cpp`, on a gamepad SDL makes in memory (its virtual joystick): plugged, it is told with its name; its face buttons' labels; its motors, by what the virtual gamepad is asked; unplugged, it is told and no longer answers. The buttons and the axes are events pushed into SDL's queue at chosen times: a button by its place with its own time, a stick's ends as -1 and 1, a trigger's half, a button and an axis the layer does not know left out. The tests let SDL see that one gamepad only (`SDL_HINT_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT`), so a gamepad plugged in the machine that runs them changes nothing.
