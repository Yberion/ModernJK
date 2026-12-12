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

// g_pose.h -- the poses the server gives the bodies, which the cgame draws: each body but the player's at each tick, the
// player's at each of its commands, its turns (code/game/bg_turn.h) and the bones' angles they set kept for the last
// ticks, so that a frame draws the body between the two poses around its time. The same in Jedi Academy and Jedi
// Outcast, included after the game's own headers (as <code/game/g_pose.h> by the files Jedi Outcast's module compiles);
// each game's own part is CG_G2PlayerAngles (cgame/cg_players.cpp), its turns' rules, which code/cgame/cg_pose.cpp's
// CG_PoseBody calls.
#pragma once

inline constexpr int POSE_MAX_BONES = 8;   // the bones a body's turns set (cranium, cervical, thoracic, the lumbars)
inline constexpr int POSE_RECORDS = 3;     // a frame's time is up to a tick and a frame behind the newest pose
inline constexpr int POSE_FIRST_MSEC = 50; // a body's first pose turns as over a tick
inline constexpr int POSE_SABERS = 2;      // the sabers and blades whose lengths a pose keeps
inline constexpr int POSE_BLADES = 8;

struct poseBone_t {
    int bone;
    vec3_t angles;
    boneFlags_t flags;
    orientations_t up, right, forward;
};

struct poseRecord_t {
    int time;
    int animTime;  // the time its animations are evaluated at (CG_AnimationStartTime, Raven's clock)
    vec3_t angles; // the model's orientation
    int numBones;
    poseBone_t bones[POSE_MAX_BONES];
    float bladeLength[POSE_SABERS][POSE_BLADES]; // drawn between two poses
};

// the time of the pose being made and the time it turns over (read while a pose is made)
int G_PoseTime();
int G_PoseMsec();
// the same in real time, the game's divided by the timescale (the force speed's slow motion): the turns Raven moved at
// each drawn frame, which a slow motion did not slow
float G_PoseRealMsec();
// every body but the player's posed at the tick (G_RunFrame); the player's at each command (ClientThink); a body that
// moves posed again after its move, before its shots and its saber's trace (ClientThink_real), at the same time
void G_PoseBodies();
void G_PosePlayer(gentity_t* player);
void G_PoseMoved(gentity_t* ent);
// the pose of a body at a time, between the two poses around it: false when the body has none
bool G_PoseAt(int entityNum, int time, poseRecord_t& out);
// while a pose is made, a blade's length kept with it; a blade's length at a time, between the two poses around it
// (false when the body has none)
void G_PoseBlade(int saberNum, int bladeNum, float length);
bool G_PoseBladeAt(int entityNum, int time, int saberNum, int bladeNum, float& out);
// the Ghoul2 test of the hits (the server's, game_export_t::PoseForHitTest): a body's newest pose, its bones set on its
// model, its angles, its place raised as the drawing raises a scaled model and its animations' time given back; false
// when it has none
bool G_PoseForHitTest(int entityNum, vec3_t angles, vec3_t origin, int* time);
// a frame drawn: the bodies a test poses while it is drawn (the force speed's slow motion runs the saber's trace in the
// drawing) given their drawn bones again before its scene is rendered, which reads them
// at the game's shutdown (a level's end, a load): the logs closed and the poses forgotten, whether the module is unloaded
// or kept (a library GCC's unique symbols hold)
void G_PoseShutdown();
void G_PoseFrameStart();
void G_PoseFrameRender();
// the poses' logs, in the game folder of the home path, a second call closing the file: posetruth (the game's command),
// each body's pose as the server makes it, in posetruth.txt; posedrawn (the cgame's command), each body as drawn at
// cg.time and each frame's local player and other entities, in posedrawn.txt. The multiplayer's lines (p, b) for
// docs/modernization/tools/predict/pose_cmp.py (--tick 50), the frames' (f, e) for sp_cmp.py beside it
void G_PoseTruth_f();
void G_PoseTruthBlade(int entityNum, int saberNum, int bladeNum, const vec3_t base, const vec3_t dir);
void CG_PoseDrawn_f();
void CG_PoseDrawnBody(struct centity_s* cent);
void CG_PoseDrawnBlade(const struct centity_s* cent, int saberNum, int bladeNum, const vec3_t base, const vec3_t dir);
void CG_PoseDrawnFrame();

// the body's turns at the pose's time over its msec, the bones set by BG_G2SetBoneAngles, its model's orientation (its
// legs' axis) given back (code/cgame/cg_pose.cpp, by the game's own turns' rules); its turns' state set to its angles
// before its first pose
void CG_PoseBody(gentity_t* gent, vec3_t legs[3]);
void CG_PoseResetTurns(gentity_t* gent, const vec3_t angles);
// the game's own part: what the drawing keeps of the body at its number cleared for a body new at it (its drawn blades'
// lengths, whose growth from none plays the turn on's sound)
void CG_PoseNewBody(gentity_t* gent);
// the game's own part: the body's points at the pose (its legs' yaw, hands, feet, eyes, head, torso and crotch, its
// blades, its muzzle) from the server's place and the pose's angles, written into the game's state
void CG_PosePoints(gentity_t* gent, const vec3_t angles);
