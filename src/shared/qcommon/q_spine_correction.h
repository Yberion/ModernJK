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

#pragma once

// q_spine_correction.h -- the spine's correction for the torso's motion bone, the same in the three games: kept from one
// pose to the next, it fades in and out over the animations' blend instead of switching at once when the legs join the
// torso's animation or leave it (the motion bone it compensates is blended over that time, and a switch turned the
// spine by the bone's whole angles in one frame). A change of the legs' or the torso's animation starts a blend, its time
// given by each game's rule: the multiplayer's BG_AnimBlendTime, the single players' blends their game started on the
// bones (SpineBlendsSee).

#include <algorithm>

// the states below are trivial, without member initializers: the engines clear the structures holding them with memset
// (the multiplayer's gclient_t and clientInfo_t, the single players' centity_t), so that they start at zero
struct SpineCorrection {
    bool valid;   // false before the first pose
    bool on;      // whether the correction applies
    int since;    // the pose's time when it last changed
    int until;    // the time its fade ends: the end of the animations' blend then in progress
    float from;   // its weight then
    int blendEnd; // the time the blend of the animations' last change ends, the game's
};

// the correction's weight at a pose's time: from the weight it had when it last changed to its target, over the fade
inline float SpineCorrectionWeight(const SpineCorrection& correction, int poseTime)
{
    const float target = correction.on ? 1.0f : 0.0f;
    if (poseTime >= correction.until) {
        return target;
    }
    return correction.from +
           (target - correction.from) * (static_cast<float>(poseTime - correction.since) / static_cast<float>(correction.until - correction.since));
}

// the first pose, or a clock gone back from the last change: the correction starts at its target, without a blend;
// whether it started
inline bool SpineCorrectionStart(SpineCorrection& correction, bool doCorr, int poseTime)
{
    if (correction.valid && poseTime >= correction.since) {
        return false;
    }
    correction.valid = true;
    correction.on = doCorr;
    correction.since = correction.until = correction.blendEnd = poseTime;
    correction.from = doCorr ? 1.0f : 0.0f;
    return true;
}

// the correction switched on or off at a pose: it fades from the weight reached until the blend in progress ends, at once
// without one
inline void SpineCorrectionSwitch(SpineCorrection& correction, bool doCorr, int poseTime)
{
    if (doCorr != correction.on) {
        correction.from = SpineCorrectionWeight(correction, poseTime);
        correction.on = doCorr;
        correction.since = poseTime;
        correction.until = std::max(correction.blendEnd, poseTime);
    }
}

// the correction with the animations whose changes start its blends
template <typename Anim> struct SpineCorrectionAnims : SpineCorrection {
    Anim legsAnim; // the animations at the last pose
    Anim torsoAnim;
    int changed; // the pose's time when they last changed
};

// the correction at a pose: the end of the animations' blend when one of them changes, the change's blend time by the
// game's rule, blendTime(legsChanged, oldLegs, newLegs, torsoChanged, oldTorso, newTorso); then its switch, if any
template <typename Anim, typename BlendTime>
void SpineCorrectionUpdate(SpineCorrectionAnims<Anim>& correction, Anim legsAnim, Anim torsoAnim, bool doCorr, int poseTime, const BlendTime& blendTime)
{
    if (SpineCorrectionStart(correction, doCorr, poseTime)) {
        correction.legsAnim = legsAnim;
        correction.torsoAnim = torsoAnim;
        correction.changed = poseTime;
        return;
    }
    if (legsAnim != correction.legsAnim || torsoAnim != correction.torsoAnim) {
        correction.blendEnd = poseTime + blendTime(legsAnim != correction.legsAnim, correction.legsAnim, legsAnim, torsoAnim != correction.torsoAnim,
                                                   correction.torsoAnim, torsoAnim);
        correction.legsAnim = legsAnim;
        correction.torsoAnim = torsoAnim;
        correction.changed = poseTime;
    }
    SpineCorrectionSwitch(correction, doCorr, poseTime);
}

// the last blend a single player's game started on a body part's bone (PM_SetAnimFinal), as the cgame saw it at its poses:
// the cgame learns of a change of animation by its entity's state, a few frames after the bones took it (90 ms in the
// game's sessions), when the blend may already have ended or been cut
struct SpineBlendSeen {
    int start;
    int time;
};

// a pose of a single player's model (a gentity_t of either game): the blends its legs' and torso's bones are in, seen
template <typename Entity> void SpineBlendsSee(SpineBlendSeen& legs, SpineBlendSeen& torso, Entity& gent)
{
    if (gent.playerModel < 0 || gent.playerModel >= gent.ghoul2.size()) {
        return;
    }
    const auto& bones = gent.ghoul2[gent.playerModel].mBlist;
    const auto see = [&bones](SpineBlendSeen& seen, int bone) {
        if (bone >= 0 && bone < static_cast<int>(bones.size()) && Any(bones[bone].flags & decltype(bones[bone].flags)::BONE_ANIM_BLEND) &&
            bones[bone].blendStart != seen.start) {
            seen.start = bones[bone].blendStart;
            seen.time = bones[bone].blendTime;
        }
    };
    see(legs, gent.rootBone);
    see(torso, gent.lowerLumbarBone);
}

// the single players' blend time of a change of animation: the blend the game started on the changed part's bone since the
// last change the cgame saw, none if it started none
inline int SpineBlendTime(const SpineBlendSeen& seen, bool changed, int lastChange)
{
    return changed && seen.start >= lastChange ? seen.time : 0;
}

// a single player's model at a pose of its cgame (a gentity_t of either game): the blends its bones are in seen, then the
// correction updated with the single players' blend times
template <typename Anim, typename Entity>
void SpineCorrectionUpdateSinglePlayer(SpineCorrectionAnims<Anim>& correction, SpineBlendSeen& legs, SpineBlendSeen& torso, Entity& gent, Anim legsAnim,
                                       Anim torsoAnim, bool doCorr, int poseTime)
{
    SpineBlendsSee(legs, torso, gent);
    const int lastChange = correction.changed;
    const auto blendTime = [&legs, &torso, lastChange](bool legsChanged, Anim, Anim, bool torsoChanged, Anim, Anim) {
        return std::max(SpineBlendTime(legs, legsChanged, lastChange), SpineBlendTime(torso, torsoChanged, lastChange));
    };
    SpineCorrectionUpdate(correction, legsAnim, torsoAnim, doCorr, poseTime, blendTime);
}
