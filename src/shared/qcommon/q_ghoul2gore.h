/*
===========================================================================
Copyright (C) 2000 - 2013, Raven Software, Inc.
Copyright (C) 2001 - 2013, Activision, Inc.
Copyright (C) 2013 - 2015, OpenJK contributors
Copyright (C) 2026, ModernJK contributors

This file is part of the OpenJK source code.

OpenJK is free software; you can redistribute it and/or modify it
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

// q_ghoul2gore.h -- a gore mark a game asks of Ghoul2 (G2API_AddSkinGore), one definition for the three games: where
// the shot hits, the mark's size and its orientation (an angle, or along a direction such as a saber's swing), the
// depths along the shot it is made between, the model of the instance it starts at, its time, its growth and its life
#pragma once

#include <shared/qcommon/q_math.h>

typedef struct SSkinGoreData_s {
    vec3_t angles;
    vec3_t position;
    int currentTime;
    int entNum;
    vec3_t rayDirection; // in world space
    vec3_t hitLocation;  // in world space
    vec3_t scale;
    float SSize;      // size of splotch in the S texture direction in world units
    float TSize;      // size of splotch in the T texture direction in world units
    float theta;      // angle to rotate the splotch
    vec3_t uaxis;     // mark direction
    float depthStart; // limit marks begin depth
    float depthEnd;   // depth to stop making marks

    bool useTheta;
    bool frontFaces;
    bool backFaces;
    bool fadeRGB; // specify fade method to modify RGB (by default, the alpha is set instead)

    // growing stuff
    int growDuration;             // time over which we want this to scale up, set to -1 for no scaling
    float goreScaleStartFraction; // fraction of the final size at which we want the gore to initially appear

    int lifeTime;    // effect expires after this amount of time
    int firstModel;  // which model to start the gore on (can skip the first)
    int fadeOutTime; // specify the duration of fading, from the lifeTime (e.g. 3000 will start fading 3 seconds before removal and be faded entirely by
                     // removal)

    int shader; // shader handle

    int myIndex; // used internally
} SSkinGoreData;
