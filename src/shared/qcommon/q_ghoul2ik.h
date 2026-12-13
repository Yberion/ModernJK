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

// q_ghoul2ik.h -- the inverse kinematics' parameters a game gives Ghoul2 (G2API_SetBoneIKState, G2API_IKMove), one
// definition for the three games
#pragma once

#include <shared/qcommon/q_ghoul2flags.h>
#include <shared/qcommon/q_math.h>

// rww - update parms for ik bone stuff
typedef struct sharedIKMoveParams_s {
    char boneName[512];   // name of bone
    vec3_t desiredOrigin; // world coordinate that this bone should be attempting to reach
    vec3_t origin;        // world coordinate of the entity who owns the g2 instance that owns the bone
    float movementSpeed;  // how fast the bone should move toward the destination
} sharedIKMoveParams_t;

typedef struct sharedSetBoneIKStateParams_s {
    vec3_t pcjMins;              // ik joint limit
    vec3_t pcjMaxs;              // ik joint limit
    vec3_t origin;               // origin of caller
    vec3_t angles;               // angles of caller
    vec3_t scale;                // scale of caller
    float radius;                // bone rad
    int blendTime;               // bone blend time
    ragBoneFlags_t pcjOverrides; // override ik bone flags
    int startFrame;              // base pose start
    int endFrame;                // base pose end
    bool forceAnimOnBone; // normally if the bone has specified start/end frames already it will leave it alone.. if this is true, then the animation will be
                          // restarted on the bone with the specified frames anyway.
} sharedSetBoneIKStateParams_t;

enum class sharedEIKMoveState { IKS_NONE = 0, IKS_DYNAMIC };
