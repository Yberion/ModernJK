# The clients' shared code

The code the multiplayer's client and the single player's (which builds Jedi Academy and Jedi Outcast) have in common, written once: one static library, `modernjk_client`, which needs no engine, and the engines' own code made one (`engine/`), which each client compiles against its own headers. Each tree keeps a small part of its own, in its `client/` folder.

## In the game

The console's line, the chat's (the multiplayer's), the menus' text fields and the binds work the same in the three games. A long line typed in the console keeps its cursor in view: End or Ctrl-E shows the line's last characters, Home or Ctrl-A its first ones, a character typed in the middle moves the cursor and not the text; the keypad without num lock moves and deletes as the arrows, Home, End and Delete do. The cursor is a thin bar between two characters, an underscore under the next one in overstrike, the same in the console, the chat and the menus; a click on the console's line puts it there. The right Shift, Ctrl and Alt are keys of their own everywhere (`RSHIFT`, `RCTRL`, `RALT`), so a bind on one of them comes back on it when the game starts again; the single player used to write it under the left key's name. The view turns the same way in the three games, at every frame, by the keys, the mouse (with either of the two accelerations, `cl_mouseAccelStyle`) and the gamepad's sticks; a movement key held for a third of a command's span moves the player a third as far, to the nanosecond.

## Files

| file | what it does |
|---|---|
| `button.h`, `button.cpp` | a button of the game's commands (`kbutton_t`, one definition for the trees): a key pressed on it and released from it, up to two keys holding it, and the share of a span it was held, from the keys' times in nanoseconds |
| `stick.h`, `stick.cpp` | a gamepad's stick as the game reads it: the scaled radial dead zone (nothing near the centre, then the length from 0 to 1, in the stick's own direction), the response curve (the length as it is, squared or cubed), the stick made square for the game's movement (the full speed on a diagonal), a command's value, and an axis read as a key (pressed at one threshold, released under a lower one) |
| `rumble.h`, `rumble.cpp` | the shakes the game asks of a gamepad: those that last are kept, and each motor runs the strongest of them, so that a shot's short buzz does not cut an explosion's long rumble |
| `frame_times.h`, `frame_times.cpp` | how long the processor, in parts, and the graphics card worked on each of the last images: the mean of each slice of 50 ms of real time, and the average of the 4.8 seconds kept and the graph's height, which leave out one slice of twenty, the longest |
| `field.h`, `field.cpp` | a line of text being typed (`field_t`, one definition for the trees): what a key (Delete, the arrows, Home, End, Insert, the keypad's period, 4, 6, 7, 1 and 0 without num lock) or a character (a printable one, Ctrl-H, Ctrl-C, Ctrl-V, Ctrl-A, Ctrl-E) does to it, within its limits (`FieldLimits`: the console's room for a leading slash, a menu field's own count of characters, digits alone), and which part of it is drawn; the clipboard and the overstrike switch are asked of the engine by what the functions return. The menus' fields are edited with it (`src/shared/ui/ui_shared.cpp`), the part shown kept in pixels by the menus |
| `keynames.h`, `keynames.cpp` | the engine's table of the keys (`keyname_t`, `keyNames_t`), the name a bind writes for a key and the key a name gives back, and the sixteen free codes the keys without a code of their own take with their names (`DynamicKeys`) |
| `engine/input.h`, `engine/cl_input.cpp` | the input as a client runs it, compiled by each client: the buttons and their common commands, the view turned at every frame, a command's movement over its span, the mouse's movement gathered until the next command |
| `engine/frame_graph.h`, `engine/frame_graph.cpp` | the graph of these times (`cl_frameGraph`), compiled by each client: the main loop, the window's swap and the renderer each tell it when the main thread goes to another part of the frame, so that the parts add up to it |
| `engine/keys.h`, `engine/cl_keys.cpp` | the keys as a client runs them, compiled by each client: the keys' states and binds, the console's line and its history, the edit fields drawn (their cursor a bar of a twelfth of a character's height, on whole pixels), a click placing the console's cursor (`Console_PointerMoved` from each tree's `CL_PointerEvent`), the bind commands, a key or a character given to the console or to what the tree names |

Each tree's `client/cl_keys.cpp` writes the functions `engine/keys.h` lists under "each tree's client/cl_keys.cpp": what a key does while a video plays, what Escape closes or opens, and where a key or a character goes beside the console (the multiplayer's download question, UI module, cgame module and chat; the single player's UI). Its `client/cl_input.cpp` writes the four functions `engine/input.h` lists the same way (the view centred, the map view's keys and mouse, the mouse's pitch factor) and makes the commands, and its `client.h` gives its game's values (`CL_OVERRIDE_MOUSE_SENSITIVITY`, `CL_WALK_MOVESPEED`).

## Rules

- `modernjk_client` follows the C++ Core Guidelines (GUIDELINES section 5), with the strict warnings netcodec has and clang-tidy at zero (`.clang-tidy` here); its types at the engines' boundary keep the engines' shape (`field_t`'s C string, `keyname_t`).
- `engine/` is the engines' own code, made one: it keeps the engines' style, and is not run through clang-tidy.
- A function of the shared files exists once, with one behaviour in the three games; a tree's part is kept to small functions of the same name in each tree, which call that tree's own modules (GUIDELINES section 6).
- After every key and character, a field's cursor is in view (its column between 0 and the field's last) and the line is scrolled no further than it needs; what a field shows stays in its line whatever the field holds.
- The clipboard is typed into a field one printable character at a time: a control character of the clipboard is left out, since it would act as its key.
- No two keys of the table share a name, and a key's name reads back as the key.

## Example

```cpp
// a character the player typed, into the console's line
if (client_input::TypeCharacter(g_consoleField, character, kg.key_overstrikeMode) == client_input::FieldRequest::Paste) {
    Field_Paste(&g_consoleField);
}

// the right Ctrl's name in a bind, and back
const client_input::KeyText text = client_input::NameOfKey(keynames, fakeAscii_t::A_CTRL2); // "RCTRL"
const std::optional<fakeAscii_t> key = client_input::KeyOfName(keynames, text.c_str());   // fakeAscii_t::A_CTRL2
```

## Tests

`test/client` (`modernjk.client` in `ctest`): a button's presses and releases (a repeat, two keys, a third refused, the console's command) and the share of a span it was held (held through it, pressed in it, a tap, a release without a time, a press without one, clamped to 0 and 1); characters typed, inserted and put in place, the line's room; the control characters; the keys; the cursor kept in view on a line longer than the field (End and Ctrl-E showing the last characters, a short line ended then typed past the field never scrolled from a negative place); what a field shows whatever it holds; no two keys of the table named alike; every key's name read back as the key; the names' forms (one character, a name in any case, `0x` and two digits); the free codes given, found again, taken back, none left. A gamepad's stick (`stick.cpp`): the dead zone's edges and its stretch, the direction kept on a diagonal, the three curves, the full speed on a diagonal, a command's values, an axis read as a key. A gamepad's shakes (`rumble.cpp`): one until its end, two at once, more than are kept. The last images' times (`frame_times.cpp`): a slice's mean, the processor's time without the swap, the slices out of the graph, its average and its height with a load, with a few hitches and with many.
