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

// G2_calls.h -- the values a game's Ghoul2 call gives, defined where they are first followed, the same in the three
// games' renderers: a model's bolt link decoded, an override's frames bounded, a double converted to an int only within
// an int's range. The models an instance holds at most, a game's own limit, is given by each tree's headers
// (G2_MAX_INSTANCE_MODELS)
#pragma once

#include <shared/qcommon/q_libm.h>
#include <shared/qcommon/q_renderer.h>

#include <optional>

// the model and the bolt the model modelIndex of an instance of modelCount models is bolted to by its link (its
// mModelBoltLink), or none: the model not bolted (-1), or bolted by a link naming no other model of the instance, which a
// game's call (G2API_SetBoltInfo) may give; the bolt is checked against that model's bolts where it is read
// (G2_GetBoltMatrixLow). From the values, so that the skeleton's construction reads the instance no more than it did
struct G2BoltLink {
    int model = -1;
    int bolt = -1;
};
inline std::optional<G2BoltLink> G2_BoltLinkOf(int link, int modelIndex, int modelCount)
{
    if (link == -1) {
        return std::nullopt;
    }
    const int model = (link >> MODEL_SHIFT) & MODEL_AND;
    if (model == modelIndex || model >= modelCount) {
        return std::nullopt;
    }
    return G2BoltLink{.model = model, .bolt = (link >> BOLT_SHIFT) & BOLT_AND};
}
// an animation's frames as an override holds them, any int a call gives (the game's, the ragdoll's, the inverse
// kinematics'): a start out of [0, 100000) is 0, an end out of [1, 100000) is 1, as G2API_SetBoneAnim always took them
inline void G2_BoundAnimFrames(int& startFrame, int& endFrame)
{
    if (endFrame <= 0 || endFrame >= 100000) {
        endFrame = 1;
    }
    if (startFrame < 0 || startFrame >= 100000) {
        startFrame = 0;
    }
}
// a double's whole part toward zero, as its conversion to an int gives it, or fallback beyond an int's range or for a
// NaN, whose conversion C++ leaves undefined (a game's call with a speed of 0 or a frame far beyond its animation)
inline int G2_IntOr(double value, int fallback)
{
    return Q_isnan(value) != 0 || value <= -2147483649.0 || value >= 2147483648.0 ? fallback : static_cast<int>(value);
}
