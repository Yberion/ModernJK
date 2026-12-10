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

// bg_turn.h -- the single player's turns of the bodies (the legs, the look, a talking head's bob, a droid's head) by
// time, at the look they had at 85 frames per second, Raven's default frame cap (com_maxfps 85): a rule that moved a part
// of the way or a number of degrees at each frame moves as far over the same time at any frame rate. The same in Jedi
// Academy and Jedi Outcast, included by both games' modules as <code/game/bg_turn.h>.
#pragma once

#include <shared/qcommon/q_libm.h>

#include <algorithm>

inline constexpr float TURN_REFERENCE_FPS = 85.0f;

// the part of the way left that a rule moving perFrame of it at each frame covers in msec
inline float BG_TurnFraction(float perFrame, int msec)
{
    return 1.0f - Q_powf(1.0f - std::clamp(perFrame, 0.0f, 1.0f), static_cast<float>(msec) * TURN_REFERENCE_FPS / 1000.0f);
}

// the degrees a rule moving at most perFrame degrees at each frame covers in msec
inline float BG_TurnLimit(float perFrame, int msec)
{
    return perFrame * static_cast<float>(msec) * TURN_REFERENCE_FPS / 1000.0f;
}

// the part of the way between two snapshots a frame stood at on average (the rules weighted by cg.frameInterpolation)
inline constexpr float TURN_MEAN_INTERPOLATION = 0.5f;

// the signed turn over msec of a rule that moved min(|diff| * f, cap) degrees at each frame towards its target, f the
// frame's part of the way between two snapshots (cg.frameInterpolation, even over [0, 1)): its mean at each 85th of a
// second, |diff| / 2 under the cap, cap - cap² / (2 |diff|) above it, a frame's part of an 85th taken at its share
inline float BG_TurnCapped(float diff, float cap, int msec)
{
    float left = Q_fabsf(diff);
    for (float frames = static_cast<float>(msec) * TURN_REFERENCE_FPS / 1000.0f; frames > 0.0f && left > 0.0f; frames -= 1.0f) {
        const float step = left <= cap ? left * 0.5f : cap - cap * cap / (2.0f * left);
        left -= step * std::min(frames, 1.0f);
    }
    return diff < 0.0f ? -(Q_fabsf(diff) - left) : Q_fabsf(diff) - left;
}
