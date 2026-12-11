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

// g_pose.cpp -- the poses the server gives the bodies, which the cgame draws (g_pose.h). The same in Jedi Academy and
// Jedi Outcast and compiled by each game module against its own headers (Jedi Outcast's from this tree).

#include <game/g_local.h>
#include <cgame/cg_local.h>
#include <code/game/g_pose.h>

namespace {

// a body's last poses, the newest at newest, count of them kept
struct poseHistory_t {
    poseRecord_t records[POSE_RECORDS];
    int count;
    int newest;
};

poseHistory_t g_poses[MAX_GENTITIES];
int g_poseTime;               // the time of the pose being made, 0 when none
int g_poseMsec;               // the time it turns over
poseRecord_t* g_posing;       // its record, which BG_G2SetBoneAngles writes the bones into
constexpr int POSE_GAP = 200; // a body whose last pose is older is posed anew (a body new at this number)

// AnglesToAxis's inverse: the forward, left and up axes back to angles
void G_PoseAxisAngles(vec3_t axis[3], vec3_t out)
{
    out[PITCH] = RAD2DEG(-Q_asinf(std::clamp(axis[0][2], -1.0f, 1.0f)));
    out[YAW] = RAD2DEG(Q_atan2f(axis[0][1], axis[0][0]));
    out[ROLL] = RAD2DEG(Q_atan2f(axis[1][2], axis[2][2]));
}

void G_PoseOne(gentity_t* ent, int time)
{
    poseHistory_t& h = g_poses[ent->s.number];
    const poseRecord_t* last = h.count ? &h.records[h.newest] : nullptr;
    if (last && (time < last->time || time - last->time > POSE_GAP)) { // a body new at this number, or the time turned back
        h.count = 0;
        last = nullptr;
    }
    const bool again = last && time == last->time; // the player's command at the same time: its pose made again
    const int slot = again ? h.newest : (h.count ? (h.newest + 1) % POSE_RECORDS : 0);
    const int msec = !last ? POSE_FIRST_MSEC : again ? 0 : time - last->time;
    poseRecord_t& r = h.records[slot];
    r.time = time;
    r.numBones = 0;
    std::ranges::fill(&r.bladeLength[0][0], &r.bladeLength[0][0] + POSE_SABERS * POSE_BLADES, 0.0f);
    g_poseTime = time;
    g_poseMsec = msec;
    g_posing = &r;
    vec3_t legs[3];
    CG_PoseBody(ent, legs);
    G_PoseAxisAngles(legs, r.angles);
    CG_PosePoints(ent, r.angles);
    g_posing = nullptr;
    g_poseTime = 0;
    g_poseMsec = 0;
    if (!again) {
        h.newest = slot;
        h.count = std::min(h.count + 1, POSE_RECORDS);
    }
}

void G_PoseLerp(const poseRecord_t& a, const poseRecord_t& b, int time, poseRecord_t& out)
{
    const float f = static_cast<float>(time - a.time) / static_cast<float>(b.time - a.time);
    out = b;
    out.time = time;
    for (int i = 0; i < 3; i++) {
        out.angles[i] = LerpAngle(a.angles[i], b.angles[i], f);
    }
    for (int s = 0; s < POSE_SABERS; s++) {
        for (int k = 0; k < POSE_BLADES; k++) {
            out.bladeLength[s][k] = a.bladeLength[s][k] + f * (b.bladeLength[s][k] - a.bladeLength[s][k]);
        }
    }
    for (int i = 0; i < b.numBones; i++) {
        for (int j = 0; j < a.numBones; j++) {
            if (a.bones[j].bone == b.bones[i].bone) {
                for (int k = 0; k < 3; k++) {
                    out.bones[i].angles[k] = LerpAngle(a.bones[j].angles[k], b.bones[i].angles[k], f);
                }
                break;
            }
        }
    }
}

} // namespace

int G_PoseTime()
{
    return g_poseTime;
}

int G_PoseMsec()
{
    return g_poseMsec;
}

void G_PoseBodies()
{
    if (!cg.snap) { // the cgame not started yet, which the turns' rules are
        return;
    }
    for (int i = 1; i < globals.num_entities; i++) {
        gentity_t* ent = &g_entities[i];
        if (ent->inuse && ent->client && ent->ghoul2.size()) {
            G_PoseOne(ent, level.time);
        }
    }
}

void G_PosePlayer(gentity_t* player)
{
    if (cg.snap && player->inuse && player->client && player->ghoul2.size()) {
        G_PoseOne(player, player->client->ps.commandTime);
    }
}

void G_PoseMoved(gentity_t* ent)
{
    if (cg.snap && ent->inuse && ent->client && ent->ghoul2.size()) {
        G_PoseOne(ent, ent->s.number == 0 ? ent->client->ps.commandTime : level.time);
    }
}

namespace {

// the two poses around a time (the same one twice when the time is past them): false when the body has none
bool G_PoseAround(int entityNum, int time, const poseRecord_t*& a, const poseRecord_t*& b)
{
    const poseHistory_t& h = g_poses[entityNum];
    if (!h.count) {
        return false;
    }
    const poseRecord_t& newest = h.records[h.newest];
    const poseRecord_t& before = h.records[(h.newest + POSE_RECORDS - 1) % POSE_RECORDS];
    const poseRecord_t& oldest = h.records[(h.newest + POSE_RECORDS - 2) % POSE_RECORDS];
    if (h.count == 1 || time >= newest.time) {
        a = b = &newest;
    }
    else if (time >= before.time) {
        a = &before;
        b = &newest;
    }
    else if (h.count < 3) {
        a = b = &before;
    }
    else if (time >= oldest.time) {
        a = &oldest;
        b = &before;
    }
    else {
        a = b = &oldest;
    }
    return true;
}

} // namespace

bool G_PoseAt(int entityNum, int time, poseRecord_t& out)
{
    const poseRecord_t* a;
    const poseRecord_t* b;
    if (!G_PoseAround(entityNum, time, a, b)) {
        return false;
    }
    if (a == b) {
        out = *a;
    }
    else {
        G_PoseLerp(*a, *b, time, out);
    }
    return true;
}

void G_PoseBlade(int saberNum, int bladeNum, float length)
{
    if (g_posing && saberNum < POSE_SABERS && bladeNum < POSE_BLADES) {
        g_posing->bladeLength[saberNum][bladeNum] = length;
    }
}

bool G_PoseBladeAt(int entityNum, int time, int saberNum, int bladeNum, float& out)
{
    const poseRecord_t* a;
    const poseRecord_t* b;
    if (saberNum >= POSE_SABERS || bladeNum >= POSE_BLADES || !G_PoseAround(entityNum, time, a, b)) {
        return false;
    }
    out = b->bladeLength[saberNum][bladeNum];
    if (a != b) {
        const float f = static_cast<float>(time - a->time) / static_cast<float>(b->time - a->time);
        out = a->bladeLength[saberNum][bladeNum] + f * (out - a->bladeLength[saberNum][bladeNum]);
    }
    return true;
}

// a bone's angles set at the pose's time while a pose is made, and kept in its record; the cgame's or the game's time
// otherwise
void BG_G2SetBoneAngles(centity_t* cent, gentity_t* gent, int boneIndex, const vec3_t angles, const boneFlags_t flags, const orientations_t up,
                        const orientations_t right, const orientations_t forward, qhandle_t* modelList)
{
    if (boneIndex == -1) {
        return;
    }
    const int time = g_poseTime ? g_poseTime : (cg.time ? cg.time : level.time);
    gi.G2API_SetBoneAnglesIndex(&cent->gent->ghoul2[0], boneIndex, angles, flags, up, right, forward, modelList, 0, time);
    if (!g_posing) {
        return;
    }
    int i = 0;
    while (i < g_posing->numBones && g_posing->bones[i].bone != boneIndex) { // a bone set again keeps its last angles
        i++;
    }
    if (i == POSE_MAX_BONES) {
        return;
    }
    poseBone_t& b = g_posing->bones[i];
    b.bone = boneIndex;
    VectorCopy(angles, b.angles);
    b.flags = flags;
    b.up = up;
    b.right = right;
    b.forward = forward;
    g_posing->numBones = std::max(g_posing->numBones, i + 1);
}
