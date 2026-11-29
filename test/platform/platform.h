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

// The parts of the platform's tests, each in its own file; main.cpp runs them in this order. Each part but the menus'
// starts the layer on SDL's dummy video driver (a screen and windows in memory) and stops it; the menus' rows are
// functions of their arguments, given screens written in the test.
#pragma once

// SDL 3 as the platform layer uses it (sdl.cpp)
void RunSdlTests();
// src/shared/platform/window (window.cpp)
void RunWindowTests();
// src/shared/platform/input (input.cpp)
void RunInputTests();
// src/shared/platform/gamepad (gamepad.cpp)
void RunGamepadTests();
// src/shared/platform/menus (menus.cpp)
void RunMenusTests();
// the window on the system's own driver and screen, asked by hand (real.cpp)
void RunRealWindowTests();

// The one gamepad the tests let SDL see, by its maker's and its product's numbers: the gamepad the tests make in
// memory. A gamepad plugged in the machine that runs them is not theirs.
inline constexpr unsigned short kTestGamepadVendor = 0x1234;
inline constexpr unsigned short kTestGamepadProduct = 0x5678;

// Starts the layer on SDL's dummy video driver, the machine's own gamepads left out; false, with a failed check,
// when it does not start.
bool StartOnDummyDriver();
