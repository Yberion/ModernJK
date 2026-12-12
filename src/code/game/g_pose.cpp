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
#include "g_pose.h"
#include <cgame/cg_media.h>

namespace {

// a body's last poses, the newest at newest, count of them kept
struct poseHistory_t {
    poseRecord_t records[POSE_RECORDS];
    int count;
    int newest;
    entityFlags_t teleport; // the body's teleport bit at its newest pose
};

poseHistory_t g_poses[MAX_GENTITIES];
int g_poseTime;                   // the time of the pose being made (while g_posing is set)
int g_poseMsec;                   // the time it turns over
poseRecord_t* g_posing;           // its record, which BG_G2SetBoneAngles writes the bones into
bool g_poseTested[MAX_GENTITIES]; // the bodies a test posed while the frame is drawn
constexpr int POSE_GAP = 200;     // a body whose last pose is older is posed anew (a body new at this number)

fileHandle_t g_poseTruth; // posetruth.txt, while its command's log runs
fileHandle_t g_poseDrawn; // posedrawn.txt
// the torso's turn of each body's poses, kept beside its records only while a log is open (written then alone: the
// static memory taken when first written); a pose made before the log opened has none
struct poseTorso_t {
    float yaw;
    float pitch;
};
poseTorso_t g_poseTorso[MAX_GENTITIES][POSE_RECORDS];

void G_PoseLogClose(fileHandle_t& file)
{
    if (file) {
        gi.FS_FCloseFile(file);
        file = 0;
    }
}

void G_PoseLogToggle(fileHandle_t& file, const char* command, const char* name)
{
    if (file) {
        gi.FS_FCloseFile(file);
        file = 0;
        Q_Println("{}: {} closed", command, name);
        return;
    }
    gi.FS_FOpenFile(name, &file, fsMode_t::FS_WRITE);
    if (file) {
        Q_Println("{}: writing {}", command, name);
    }
    else {
        Q_Println("{}: could not write {}", command, name);
    }
}

void G_PoseLogWrite(fileHandle_t file, const formatText_t& line)
{
    gi.FS_Write(line.c_str(), static_cast<int>(line.size()), file);
}

// a body's line: its animations and their frames at a time (with their loops' lengths, 0 when an animation does not
// loop, when loops), its place, view angles, legs' yaw and torso's turn
void G_PoseLogBody(fileHandle_t file, gentity_t* ent, int time, int animTime, const vec3_t origin, const vec3_t view, float legsYaw, float torsoYaw,
                   float torsoPitch, bool loops)
{
    float frame[2] = {};
    int loop[2] = {};
    const char* const bones[2] = {"model_root", "lower_lumbar"};
    for (int i = 0; i < 2 && ent->playerModel >= 0; i++) {
        int startFrame = 0;
        int endFrame = 0;
        boneFlags_t flags = boneFlags_t::BONE_NONE;
        float speed;
        gi.G2API_GetBoneAnim(&ent->ghoul2[ent->playerModel], bones[i], animTime, &frame[i], &startFrame, &endFrame, &flags, &speed, cgs.model_draw);
        loop[i] = Any(flags & boneFlags_t::BONE_ANIM_OVERRIDE_LOOP) ? std::abs(endFrame - startFrame) : 0;
    }
    const playerState_t& ps = ent->client->ps;
    G_PoseLogWrite(file, Q_Format("p {} {} {} {} {:.3f} {:.3f} {:.3f} {:.3f} {:.3f} {:.3f} {:.3f} {:.3f} {:.3f} {:.3f}", time, ent->s.number,
                                  std::to_underlying(ps.legsAnim), std::to_underlying(ps.torsoAnim), frame[0], frame[1], origin[0], origin[1], origin[2],
                                  view[PITCH], view[YAW], legsYaw, torsoYaw, torsoPitch));
    G_PoseLogWrite(file, loops ? Q_Format(" {} {}\n", loop[0], loop[1]) : Q_Format("\n"));
}

void G_PoseLogBlade(fileHandle_t file, int time, int entityNum, int saberNum, int bladeNum, const vec3_t base, const vec3_t dir)
{
    G_PoseLogWrite(file, Q_Format("b {} {} {} {} {:.3f} {:.3f} {:.3f} {:.5f} {:.5f} {:.5f}\n", time, entityNum, saberNum, bladeNum, base[0], base[1], base[2],
                                  dir[0], dir[1], dir[2]));
}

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
    const bool newBody = !last || time < last->time || time - last->time > POSE_GAP; // a body new at this number, or the time turned back
    const entityFlags_t teleport = ent->client->ps.eFlags & entityFlags_t::EF_TELEPORT_BIT;
    if (newBody || teleport != h.teleport) { // its poses and turns from none, at its angles
        h.count = 0;
        last = nullptr;
        CG_PoseResetTurns(ent, ent->s.number == 0 ? ent->client->ps.viewangles : ent->s.apos.trBase);
    }
    if (newBody) {
        CG_PoseNewBody(ent);
    }
    h.teleport = teleport;
    const bool again = last && time == last->time; // the player's command at the same time: its pose made again
    const int slot = again ? h.newest : (h.count ? (h.newest + 1) % POSE_RECORDS : 0);
    const int msec = !last ? POSE_FIRST_MSEC : again ? 0 : time - last->time;
    poseRecord_t& r = h.records[slot];
    r.time = time;
    r.animTime = CG_AnimationStartTime(ent);
    r.numBones = 0;
    std::ranges::fill(&r.bladeLength[0][0], &r.bladeLength[0][0] + POSE_SABERS * POSE_BLADES, 0.0f);
    g_poseTime = time;
    g_poseMsec = msec;
    g_posing = &r;
    vec3_t legs[3];
    CG_PoseBody(ent, legs);
    G_PoseAxisAngles(legs, r.angles);
    poseTorso_t& torso = g_poseTorso[ent->s.number][slot];
    if (g_poseTruth || g_poseDrawn) { // its turns' state, which CG_PoseBody left
        const centity_t& cent = cg_entities[ent->s.number];
        torso = {cent.pe.torso.yawAngle, cent.pe.torso.pitchAngle};
    }
    CG_PosePoints(ent, r.angles);
    if (g_poseTruth) {
        G_PoseLogBody(g_poseTruth, ent, time, r.animTime, ent->client->ps.origin, ent->s.number == 0 ? ent->client->ps.viewangles : ent->s.apos.trBase,
                      r.angles[YAW], torso.yaw, torso.pitch, true);
    }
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

// a pose's bones set on the body's model
void G_PoseSetBones(gentity_t* ent, const poseRecord_t& pose, int time)
{
    for (int i = 0; i < pose.numBones; i++) {
        const poseBone_t& b = pose.bones[i];
        gi.G2API_SetBoneAnglesIndex(&ent->ghoul2[0], b.bone, b.angles, b.flags, b.up, b.right, b.forward, cgs.model_draw, 0, time);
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

float G_PoseRealMsec()
{
    return cg_timescale.value > 0.0f ? static_cast<float>(g_poseMsec) / cg_timescale.value : static_cast<float>(g_poseMsec);
}

void G_PoseShutdown()
{
    G_PoseLogClose(g_poseTruth);
    G_PoseLogClose(g_poseDrawn);
    for (poseHistory_t& h : g_poses) {
        h.count = 0;
    }
    std::ranges::fill(g_poseTested, false);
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

bool G_PoseForHitTest(int entityNum, vec3_t angles, vec3_t origin, int* time)
{
    gentity_t* ent = &g_entities[entityNum];
    const poseHistory_t& h = g_poses[entityNum];
    // none, or another body's at this number or another level's (G_PoseOne's gap: a body new at this number not posed yet)
    if (!h.count || std::abs(level.time - h.records[h.newest].time) > POSE_GAP || !ent->inuse || !ent->client || !ent->ghoul2.size()) {
        return false;
    }
    const poseRecord_t& pose = h.records[h.newest];
    G_PoseSetBones(ent, pose, pose.time);
    VectorCopy(pose.angles, angles);
    VectorCopy(ent->client->ps.origin, origin);
    if (ent->s.modelScale[2] && ent->s.modelScale[2] != 1.0f) {
        origin[2] += 24 * (ent->s.modelScale[2] - 1);
    }
    *time = pose.animTime;
    g_poseTested[entityNum] = true;
    return true;
}

void G_PoseFrameStart()
{
    std::ranges::fill(g_poseTested, false);
}

void G_PoseFrameRender()
{
    for (int i = 0; i < globals.num_entities; i++) {
        poseRecord_t pose;
        if (g_poseTested[i] && g_entities[i].inuse && g_entities[i].ghoul2.size() && G_PoseAt(i, cg.time, pose)) { // as CG_PoseDrawn set them
            G_PoseSetBones(&g_entities[i], pose, cg.time);
        }
        g_poseTested[i] = false;
    }
}

void G_PoseTruth_f()
{
    G_PoseLogToggle(g_poseTruth, "posetruth", "posetruth.txt");
}

void G_PoseTruthBlade(int entityNum, int saberNum, int bladeNum, const vec3_t base, const vec3_t dir)
{
    if (g_poseTruth) {
        G_PoseLogBlade(g_poseTruth, g_poseTime, entityNum, saberNum, bladeNum, base, dir);
    }
}

void CG_PoseDrawn_f()
{
    G_PoseLogToggle(g_poseDrawn, "posedrawn", "posedrawn.txt");
}

void CG_PoseDrawnBody(centity_t* cent)
{
    const int num = cent->currentState.number;
    poseRecord_t pose;
    const poseRecord_t* a;
    const poseRecord_t* b;
    if (!g_poseDrawn || !cent->gent || !cent->gent->client || !G_PoseAt(num, cg.time, pose) || !G_PoseAround(num, cg.time, a, b)) {
        return;
    }
    // the torso's turn between the two poses around cg.time, as the drawing turns the bones
    const poseTorso_t& ta = g_poseTorso[num][a - g_poses[num].records];
    const poseTorso_t& tb = g_poseTorso[num][b - g_poses[num].records];
    const float f = a == b ? 0.0f : static_cast<float>(cg.time - a->time) / static_cast<float>(b->time - a->time);
    G_PoseLogBody(g_poseDrawn, cent->gent, cg.time, cg.time, cent->lerpOrigin, cent->lerpAngles, pose.angles[YAW], LerpAngle(ta.yaw, tb.yaw, f),
                  LerpAngle(ta.pitch, tb.pitch, f), false);
}

void CG_PoseDrawnBlade(const centity_t* cent, int saberNum, int bladeNum, const vec3_t base, const vec3_t dir)
{
    if (g_poseDrawn) {
        G_PoseLogBlade(g_poseDrawn, cg.time, cent->currentState.number, saberNum, bladeNum, base, dir);
    }
}

// each frame: the local player drawn against the game's (f: the clock, the frame's times, the snapshots', the drawn and
// the game's place, the commands' times, the speed, a camera or a lock, the movement's type, the forward move) and each
// NPC and mover drawn against the server's place (e)
extern bool player_locked;
extern bool in_camera;
void CG_PoseDrawnFrame()
{
    if (!g_poseDrawn || !cg.snap || !g_entities[0].client) {
        return;
    }
    usercmd_t cmd = {};
    cgi_GetUserCmd(cgi_GetCurrentCmdNumber(), &cmd);
    const playerState_t& sps = g_entities[0].client->ps;
    const float* d = cg.predicted_player_state.origin;
    G_PoseLogWrite(g_poseDrawn, Q_Format("f {} {} {} {} {} {:.4f} {:.3f} {:.3f} {:.3f} {:.3f} {:.3f} {:.3f} {} {} {} {} {:.1f} {:.1f} {} {} {} {}\n",
                                         cgi_Milliseconds(), cg.time, level.time, cg.snap->serverTime, cg.nextSnap ? cg.nextSnap->serverTime : -1,
                                         cg.frameInterpolation, d[0], d[1], d[2], sps.origin[0], sps.origin[1], sps.origin[2], sps.commandTime,
                                         cg.snap->ps.commandTime, cg.nextSnap ? cg.nextSnap->ps.commandTime : -1, cmd.serverTime, sps.velocity[0],
                                         sps.velocity[1], in_camera ? 1 : 0, player_locked ? 1 : 0, std::to_underlying(sps.pm_type), cmd.forwardmove));
    for (int i = 0; i < cg.snap->numEntities; i++) {
        const int num = cg.snap->entities[i].number;
        const centity_t& cent = cg_entities[num];
        const gentity_t* gent = cent.gent;
        if (!gent || !gent->inuse) {
            continue;
        }
        if (num != 0 && (gent->client || cent.currentState.eType == entityType_t::ET_MOVER)) {
            G_PoseLogWrite(g_poseDrawn,
                           Q_Format("e {} {} {} {:.3f} {:.3f} {:.3f} {:.3f} {:.3f} {:.3f}\n", cg.time, num, gent->client ? 1 : 0, cent.lerpOrigin[0],
                                    cent.lerpOrigin[1], cent.lerpOrigin[2], gent->currentOrigin[0], gent->currentOrigin[1], gent->currentOrigin[2]));
        }
    }
}

// a bone's angles set at the pose's time while a pose is made, and kept in its record; the cgame's or the game's time
// otherwise
void BG_G2SetBoneAngles(centity_t* cent, gentity_t* gent, int boneIndex, const vec3_t angles, const boneFlags_t flags, const orientations_t up,
                        const orientations_t right, const orientations_t forward, qhandle_t* modelList)
{
    if (boneIndex == -1) {
        return;
    }
    const int time = g_posing ? g_poseTime : (cg.time ? cg.time : level.time);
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
