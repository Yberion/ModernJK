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

// cg_rumble.h -- what shakes the player's gamepad, the same in the three games: the camera's shake the game computes
// (an explosion close by, a heavy landing), the damage the player takes, his own shot, a clash of sabers on him. The
// heavy motor gives the weight (the camera's shake, the damage), the light one the texture (a shot, a clash); the
// damage is the strongest and the only one on both motors. Nothing is told by a shake alone: each comes with its
// picture and its sound. Each cgame asks its engine for the shake (CG_Rumble); the engine runs the strongest of those
// that last.
// Example: a thermal detonator bursts close to the player, the camera shakes by 1.5 for 750 ms:
//     CG_Rumble(cg_rumble::OfCameraShake(1.5F, 750)); // the heavy motor at 0.75 for 750 ms
#pragma once

#include <algorithm>

namespace cg_rumble {

// A shake of the gamepad: its heavy motor's strength (a low rumble) and its light one's (a high buzz), each from 0,
// still, to 1, for a time in milliseconds.
struct Shake {
    float low = 0.0F;
    float high = 0.0F;
    int milliseconds = 0;
};

// the camera's shake from which the heavy motor is at its strongest: an explosion at the player's feet
inline constexpr float kStrongCameraShake = 2.0F;
// the damage's shake: its strength for the lightest hit, the damage from which it is at its strongest, and how long
// it lasts
inline constexpr float kLightDamageShake = 0.5F;
inline constexpr float kHeavyDamage = 50.0F;
inline constexpr int kDamageMilliseconds = 250;
// the player's own shot, its main fire and its alternate one, and a clash of sabers: short buzzes of the light motor
inline constexpr Shake kShot{.low = 0.0F, .high = 0.35F, .milliseconds = 80};
inline constexpr Shake kAltShot{.low = 0.0F, .high = 0.5F, .milliseconds = 120};
inline constexpr Shake kSaberClash{.low = 0.0F, .high = 0.6F, .milliseconds = 100};
// how far from the player a clash of sabers is still his, in the game's units: a saber's reach
inline constexpr float kSaberClashReach = 96.0F;

// The shake of the camera's own: the heavy motor by the camera's shake, for as long.
[[nodiscard]] constexpr Shake OfCameraShake(float intensity, int milliseconds) noexcept
{
    return {.low = std::clamp(intensity / kStrongCameraShake, 0.0F, 1.0F), .high = 0.0F, .milliseconds = milliseconds};
}

// The shake of a damage taken: both motors, stronger with the damage.
[[nodiscard]] constexpr Shake OfDamage(int damage) noexcept
{
    const float share = std::clamp(static_cast<float>(damage) / kHeavyDamage, 0.0F, 1.0F);
    const float strength = kLightDamageShake + ((1.0F - kLightDamageShake) * share);
    return {.low = strength, .high = strength, .milliseconds = kDamageMilliseconds};
}

} // namespace cg_rumble
