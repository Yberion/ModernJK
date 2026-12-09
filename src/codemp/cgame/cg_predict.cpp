/*
===========================================================================
Copyright (C) 1999 - 2005, Id Software, Inc.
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

// cg_predict.cpp -- this file generates cg.predictedPlayerState by either
// interpolating between snapshots from the server or locally predicting
// ahead the client's movement.
// It also handles local physics interaction, like fragments bouncing off walls

#include "cg_local.h"
#include <qcommon/g2_trace.h>
#include <shared/qcommon/q_trace_merge.h>

#include <algorithm>

static pmove_t cg_pmove;

static int cg_numSolidEntities;
static centity_t* cg_solidEntities[MAX_ENTITIES_IN_SNAPSHOT];
static int cg_numTriggerEntities;
static centity_t* cg_triggerEntities[MAX_ENTITIES_IN_SNAPSHOT];
// the local player's box in its last predicted move, which its entry in the solid list carries
static bool cg_predictedBoxSet;
static vec3_t cg_predictedMins, cg_predictedMaxs;
// An entity a trace is clipped against, with the state it is clipped by
typedef struct {
    centity_t* cent;
    const entityState_t* state;
} clipEntity_t;
// The world the movement is predicted against: each solid entity as the snapshot the prediction starts from holds it (its
// state, its box, its place), the newest the client knows of where the server has it, where the drawn list
// (cg_solidEntities) holds the entities as the frames draw them, for the other traces (the camera, the effects)
static int cg_numPredictSolids;
static clipEntity_t cg_predictSolids[MAX_ENTITIES_IN_SNAPSHOT + 1 + MAX_GENTITIES]; // the snapshot's, the local player, the permanent ones
// the traces of the movement's prediction run
static bool cg_clipPredicting;
// TMP33 (cg_predictShadow): each frame's prediction run a second time from the same snapshot with the same commands and
// the candidate rules on (this flag, read by the shared code under _CGAME), compared with the server's by predictmiss
bool cg_candidateRules;

// is this client piloting this veh?
static QINLINE bool CG_Piloting(int vehNum)
{
    centity_t* veh;

    if (!vehNum) {
        return false;
    }

    veh = &cg_entities[vehNum];

    if (veh->currentState.owner != cg.predictedPlayerState.clientNum) { // the owner should be the current pilot
        return false;
    }

    return true;
}

/*
====================
CG_BuildSolidList

When a new cg.snap has been set, this function builds a sublist
of the entities that are actually solid, to make for more
efficient collision detection
====================
*/
void CG_BuildSolidList(void)
{
    int i;
    centity_t* cent;
    snapshot_t* snap;
    entityState_t* ent;
    vec3_t difference;
    float dsquared;

    cg_numSolidEntities = 0;
    cg_numTriggerEntities = 0;

    if (cg.nextSnap && !cg.nextFrameTeleport && !cg.thisFrameTeleport) {
        snap = cg.nextSnap;
    }
    else {
        snap = cg.snap;
    }

    for (i = 0; i < snap->numEntities; i++) {
        cent = &cg_entities[snap->entities[i].number];
        ent = &cent->currentState;

        if (ent->eType == entityType_t::ET_ITEM || ent->eType == entityType_t::ET_PUSH_TRIGGER || ent->eType == entityType_t::ET_TELEPORT_TRIGGER) {
            cg_triggerEntities[cg_numTriggerEntities] = cent;
            cg_numTriggerEntities++;
            continue;
        }

        if (cent->nextState.solid) {
            cg_solidEntities[cg_numSolidEntities] = cent;
            cg_numSolidEntities++;
            continue;
        }
    }

    // rww - Horrible, terrible, awful hack.
    // We don't send your client entity from the server,
    // so it isn't added into the solid list from the snapshot,
    // and in addition, it has no solid data. So we will force
    // adding it in, with the box of its last predicted move (the standing box before the first)
    if (cg_numSolidEntities < MAX_ENTITIES_IN_SNAPSHOT) {
        const vec3_t playerMins = {-15, -15, DEFAULT_MINS_2};
        const vec3_t playerMaxs = {15, 15, DEFAULT_MAXS_2};

        cg_solidEntities[cg_numSolidEntities] = &cg_entities[cg.predictedPlayerState.clientNum];
        cg_solidEntities[cg_numSolidEntities]->currentState.solid =
            cg_predictedBoxSet ? EncodeSolidBox(cg_predictedMins, cg_predictedMaxs) : EncodeSolidBox(playerMins, playerMaxs);

        cg_numSolidEntities++;
    }

    dsquared = /*RMG_distancecull.value*/ 5000 + 500;
    dsquared *= dsquared;

    for (i = 0; i < cg_numpermanents; i++) {
        cent = cg_permanents[i];
        VectorSubtract(cent->lerpOrigin, snap->ps.origin, difference);
        if (cent->currentState.eType == entityType_t::ET_TERRAIN ||
            ((difference[0] * difference[0]) + (difference[1] * difference[1]) + (difference[2] * difference[2])) <= dsquared) {
            cent->currentValid = true;
            if (cent->nextState.solid) {
                cg_solidEntities[cg_numSolidEntities] = cent;
                cg_numSolidEntities++;
            }
        }
        else {
            cent->currentValid = false;
        }
    }

    // in the order of their numbers, as the server tests them (SV_ClipMoveToEntities)
    std::sort(cg_solidEntities, cg_solidEntities + cg_numSolidEntities,
              [](const centity_t* a, const centity_t* b) { return a->currentState.number < b->currentState.number; });
}

// The prediction's world from the snapshot it starts from: its solid entities but the triggers and items, the local player
// with the box of its last predicted move (a player's own snapshot does not hold it) and the map's permanent entities, as
// the drawn list has them; in the order of their numbers, as the server tests them

// The server's logic clock while it runs the command of a tick (level.time in ClientThink): the last 20 Hz instant before
// the tick, G_RunFrame moving it on after the players' commands of the tick
static int CG_LogicTime(int commandTime)
{
    return (commandTime - TICK_MSEC) / 50 * 50;
}

// the entities' states in the snapshot the prediction starts from, by number (current while their stamp is the prediction's)
static const entityState_t* cg_baseState[MAX_GENTITIES];
static unsigned cg_baseStamp[MAX_GENTITIES];
static unsigned cg_baseStampNow;

static const entityState_t* CG_BaseState(int num)
{
    return cg_baseStamp[num] == cg_baseStampNow ? cg_baseState[num] : nullptr;
}

static void CG_BuildPredictSolids(const snapshot_t* base)
{
    cg_numPredictSolids = 0;
    cg_baseStampNow++;
    for (int i = 0; i < base->numEntities; i++) {
        const entityState_t* es = &base->entities[i];
        cg_baseState[es->number] = es;
        cg_baseStamp[es->number] = cg_baseStampNow;
        if (es->solid && es->eType != entityType_t::ET_ITEM && es->eType != entityType_t::ET_PUSH_TRIGGER && es->eType != entityType_t::ET_TELEPORT_TRIGGER) {
            cg_predictSolids[cg_numPredictSolids++] = {&cg_entities[es->number], es};
        }
    }
    centity_t* self = &cg_entities[cg.predictedPlayerState.clientNum];
    cg_predictSolids[cg_numPredictSolids++] = {self, &self->currentState}; // its box set by CG_BuildSolidList
    for (int i = 0; i < cg_numpermanents; i++) {
        centity_t* cent = cg_permanents[i];
        if (cent->currentValid && cent->nextState.solid) {
            cg_predictSolids[cg_numPredictSolids++] = {cent, &cent->currentState};
        }
    }
    std::sort(cg_predictSolids, cg_predictSolids + cg_numPredictSolids,
              [](const clipEntity_t& a, const clipEntity_t& b) { return a.state->number < b.state->number; });
}

// the entities a trace is clipped against: the prediction's while the movement is predicted, else the drawn ones
static int CG_ClipEntities(void)
{
    return cg_clipPredicting ? cg_numPredictSolids : cg_numSolidEntities;
}

static clipEntity_t CG_ClipEntity(int i)
{
    return cg_clipPredicting ? cg_predictSolids[i] : clipEntity_t{cg_solidEntities[i], &cg_solidEntities[i]->currentState};
}

static QINLINE bool CG_VehicleClipCheck(centity_t* ignored, trace_t* trace)
{
    if (!trace || trace->entityNum < 0 || trace->entityNum >= ENTITYNUM_WORLD) { // it's alright then
        return true;
    }

    if (ignored->currentState.eType != entityType_t::ET_PLAYER && ignored->currentState.eType != entityType_t::ET_NPC) { // can't possibly be valid then
        return true;
    }

    if (ignored->currentState.m_iVehicleNum) { // see if the ignore ent is a vehicle/rider - if so, see if the ent we supposedly hit is a vehicle/rider.
        // if they belong to each other, we don't want to collide them.
        centity_t* otherguy = &cg_entities[trace->entityNum];

        if (otherguy->currentState.eType != entityType_t::ET_PLAYER && otherguy->currentState.eType != entityType_t::ET_NPC) { // can't possibly be valid then
            return true;
        }

        if (otherguy->currentState.m_iVehicleNum) { // alright, both of these are either a vehicle or a player who is on a vehicle
            int index;

            if (ignored->currentState.eType == entityType_t::ET_PLAYER ||
                (ignored->currentState.eType == entityType_t::ET_NPC &&
                 ignored->currentState.NPC_class != class_t::CLASS_VEHICLE)) { // must be a player or NPC riding a vehicle
                index = ignored->currentState.m_iVehicleNum;
            }
            else { // a vehicle
                index = ignored->currentState.m_iVehicleNum - 1;
            }

            if (index == otherguy->currentState.number) { // this means we're riding or being ridden by this guy, so don't collide
                return false;
            }
            else { // see if I'm hitting one of my own passengers
                if (otherguy->currentState.eType == entityType_t::ET_PLAYER ||
                    (otherguy->currentState.eType == entityType_t::ET_NPC &&
                     otherguy->currentState.NPC_class != class_t::CLASS_VEHICLE)) {             // must be a player or NPC riding a vehicle
                    if (otherguy->currentState.m_iVehicleNum == ignored->currentState.number) { // this means we're other guy is riding the ignored ent
                        return false;
                    }
                }
            }
        }
    }

    return true;
}

/*
====================
CG_EntityClipModel

The model an entity is clipped as by the state given, and where: a brush model at its
trajectories' place and angles at cg.physicsTime, where the server has it; a box from
s.solid, a vehicle's from its type and orientation. While the movement is predicted a
player or an NPC is where its state puts it (the snapshot's), another box where its
trajectory is at cg.physicsTime, the server moving it at its instants; else where the
frame draws it (lerpOrigin)
====================
*/
extern void BG_VehicleAdjustBBoxForOrientation(Vehicle_t* veh, vec3_t origin, vec3_t mins, vec3_t maxs, int clientNum, contentsFlags_t tracemask,
                                               void (*localTrace)(trace_t* results, const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end,
                                                                  int passEntityNum, contentsFlags_t contentMask)); // bg_pmove.cpp
static clipHandle_t CG_EntityClipModel(centity_t* cent, const entityState_t* ent, vec3_t origin, vec3_t angles)
{
    if (ent->solid == SOLID_BMODEL) {
        // special value for bmodel
        BG_EvaluateTrajectory(&ent->pos, cg.physicsTime, origin);
        BG_EvaluateTrajectory(&ent->apos, cg.physicsTime, angles);
        return trap->CM_InlineModel(ent->modelindex);
    }

    // encoded bbox
    vec3_t bmins, bmaxs, place, turn;
    DecodeSolidBox(ent->solid, bmins, bmaxs);
    if (!cg_clipPredicting || ent->number == cg.predictedPlayerState.clientNum) {
        VectorCopy(cent->lerpOrigin, place);
        VectorCopy(cent->lerpAngles, turn);
    }
    else if (ent->eType == entityType_t::ET_PLAYER || ent->eType == entityType_t::ET_NPC) {
        VectorCopy(ent->pos.trBase, place);
        VectorCopy(ent->apos.trBase, turn);
    }
    else {
        BG_EvaluateTrajectory(&ent->pos, cg.physicsTime, place);
        BG_EvaluateTrajectory(&ent->apos, cg.physicsTime, turn);
    }

    if (ent->eType == entityType_t::ET_NPC && ent->NPC_class == class_t::CLASS_VEHICLE &&
        cent->m_pVehicle) { // try to dynamically adjust his bbox dynamically, if possible
        float* old = cent->m_pVehicle->m_vOrientation;
        cent->m_pVehicle->m_vOrientation = &turn[0];
        BG_VehicleAdjustBBoxForOrientation(cent->m_pVehicle, place, bmins, bmaxs, ent->number, MASK_PLAYERSOLID, nullptr);
        cent->m_pVehicle->m_vOrientation = old;
    }

    VectorCopy(vec3_origin, angles);
    VectorCopy(place, origin);
    return trap->CM_TempModel(bmins, bmaxs);
}

/*
====================
CG_ClipMoveToEntities

The server's rules (SV_ClipMoveToEntities) on what the client has: the entities in
the order of their numbers, merged by the rules of q_trace_merge.h, the contents of
what the box starts in added to startContents
====================
*/
static void CG_ClipMoveToEntities(const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, int skipNumber, contentsFlags_t mask, trace_t* tr,
                                  contentsFlags_t* startContents, g2TraceFlags_t g2Flags)
{
    trace_t trace;
    clipHandle_t cmodel;
    vec3_t origin, angles;
    centity_t* ignored = nullptr;
    TraceMerge<trace_t> merge(*tr, *startContents, Any(g2Flags & g2TraceFlags_t::G2TRFLAG_DOGHOULTRACE));

    if (skipNumber != -1 && skipNumber != ENTITYNUM_NONE) {
        ignored = &cg_entities[skipNumber];
    }

    const int count = CG_ClipEntities();
    for (int i = 0; i < count; i++) {
        const clipEntity_t clip = CG_ClipEntity(i);
        centity_t* const cent = clip.cent;
        const entityState_t* const ent = clip.state;

        if (ent->number == skipNumber) {
            continue;
        }

        if (ent->number > MAX_CLIENTS && (ent->genericenemyindex - MAX_GENTITIES == cg.predictedPlayerState.clientNum ||
                                          ent->genericenemyindex - MAX_GENTITIES == cg.predictedVehicleState.clientNum))
        //		if (ent->number > MAX_CLIENTS && cg.snap && ent->genericenemyindex && (ent->genericenemyindex-MAX_GENTITIES) == cg.snap->ps.clientNum)
        { // rww - method of keeping objects from colliding in client-prediction (in case of ownership)
            continue;
        }

        if (ignored && ignored->currentState.m_iVehicleNum) {
            // the vehicle the skipped entity rides or is ridden by, its own riders and missiles: never clipped, as the
            // server's owner rules leave them out
            trace.entityNum = ent->number;
            if (!CG_VehicleClipCheck(ignored, &trace)) {
                continue;
            }
            if (ent->eType == entityType_t::ET_MISSILE && ent->owner == ignored->currentState.number) { // hack, don't hit own missiles
                continue;
            }
        }

        cmodel = CG_EntityClipModel(cent, ent, origin, angles);

        traceDetails_t details;
        trap->CM_TransformedTrace(&trace, start, end, mins, maxs, cmodel, mask, origin, angles, &details);
        // the trace names the entity only when its box is hit nearest or holds the start
        if (!merge.Add(trace, details, ent->number)) {
            continue;
        }

        if (G2_TraceTestsModel(g2Flags, Any(ent->eFlags & entityFlags_t::EF_DEAD)) && trace.entityNum == ent->number && cent->ghoul2) {
            G2Trace_t G2Trace;
            CG_G2TestModel(G2Trace, cent, start, end, G2_TraceRadius(mins, maxs, g2Flags));
            // the model's contact, nearer than what the trace had before the entity; else that stays (the server's traces the same)
            if (!G2_TraceTakeHit(*tr, merge.Before(), G2Trace[0], ent->number, g2Flags)) {
                merge.Restore();
            }
        }
    }

    // rww - we want to get the number of an ent even if our trace starts inside it: the deepest
    merge.NameStartEntity();
}

// the world, then the entities, as the server traces them (SV_Trace)
static void CG_TraceWorldAndEntities(trace_t* result, const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, int skipNumber,
                                     contentsFlags_t mask, g2TraceFlags_t g2Flags)
{
    trace_t t;
    contentsFlags_t startContents = contentsFlags_t::CONTENTS_NONE;

    trap->CM_Trace(&t, start, end, mins, maxs, 0, mask, &startContents);
    t.entityNum = t.fraction != 1.0 ? ENTITYNUM_WORLD : ENTITYNUM_NONE;
    if (t.fraction == 0) {
        *result = t;
        return; // blocked immediately by the world
    }
    // check all other solid models
    CG_ClipMoveToEntities(start, mins, maxs, end, skipNumber, mask, &t, &startContents, g2Flags);

    // the contents of what is hit nearest, and of everything the box starts in
    t.contents |= startContents;
    *result = t;
}

/*
================
CG_Trace
================
*/
void CG_Trace(trace_t* result, const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, int skipNumber, contentsFlags_t mask)
{
    CG_TraceWorldAndEntities(result, start, mins, maxs, end, skipNumber, mask, g2TraceFlags_t::G2TRFLAG_NONE);
}

/*
================
CG_G2Trace
================
*/
void CG_G2Trace(trace_t* result, const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, int skipNumber, contentsFlags_t mask,
                g2TraceFlags_t flags)
{
    CG_TraceWorldAndEntities(result, start, mins, maxs, end, skipNumber, mask, flags);
}

/*
================
CG_PointContents
================
*/
contentsFlags_t CG_PointContents(const vec3_t point, int passEntityNum)
{
    clipHandle_t cmodel;
    contentsFlags_t contents;
    vec3_t origin, angles;

    contents = trap->CM_PointContents(point, 0);

    const int count = CG_ClipEntities();
    for (int i = 0; i < count; i++) {
        const clipEntity_t clip = CG_ClipEntity(i);

        if (clip.state->number == passEntityNum) {
            continue;
        }

        cmodel = CG_EntityClipModel(clip.cent, clip.state, origin, angles);
        if (!cmodel) {
            continue;
        }

        contents |= trap->CM_TransformedPointContents(point, cmodel, origin, angles);
    }

    return contents;
}

/*
========================
CG_InterpolatePlayerState

Generates cg.predictedPlayerState by interpolating between
cg.snap->ps and cg.nextFrame->ps
========================
*/
static void CG_InterpolatePlayerState(bool grabAngles)
{
    float f;
    int i;
    playerState_t* out;
    snapshot_t *prev, *next;
    vec3_t nextOrigin;

    out = &cg.predictedPlayerState;
    prev = cg.snap;
    next = cg.nextSnap;

    *out = cg.snap->ps;

    // if we are still allowing local input, short circuit the view angles
    if (grabAngles) {
        usercmd_t cmd;
        int cmdNum;

        cmdNum = trap->GetCurrentCmdNumber();
        trap->GetUserCmd(cmdNum, &cmd);

        PM_UpdateViewAngles(out, &cmd);
    }

    // if the next frame is a teleport, we can't lerp to it
    if (cg.nextFrameTeleport) {
        return;
    }

    if (!next || next->serverTime <= prev->serverTime) {
        return;
    }

    f = (float)(cg.time - prev->serverTime) / (next->serverTime - prev->serverTime);

    i = next->ps.bobCycle;
    if (i < prev->ps.bobCycle) {
        i += 256; // handle wraparound
    }
    out->bobCycle = prev->ps.bobCycle + f * (i - prev->ps.bobCycle);

    VectorCopy(next->ps.origin, nextOrigin);
    for (i = 0; i < 3; i++) {
        out->origin[i] = out->origin[i] + f * (nextOrigin[i] - out->origin[i]);
        if (!grabAngles) {
            out->viewangles[i] = LerpAngle(prev->ps.viewangles[i], next->ps.viewangles[i], f);
        }
        out->velocity[i] = prev->ps.velocity[i] + f * (next->ps.velocity[i] - prev->ps.velocity[i]);
    }
}

static void CG_InterpolateVehiclePlayerState(bool grabAngles)
{
    float f;
    int i;
    playerState_t* out;
    snapshot_t *prev, *next;

    out = &cg.predictedVehicleState;
    prev = cg.snap;
    next = cg.nextSnap;

    *out = cg.snap->vps;

    // if we are still allowing local input, short circuit the view angles
    if (grabAngles) {
        usercmd_t cmd;
        int cmdNum;

        cmdNum = trap->GetCurrentCmdNumber();
        trap->GetUserCmd(cmdNum, &cmd);

        PM_UpdateViewAngles(out, &cmd);
    }

    // if the next frame is a teleport, we can't lerp to it
    if (cg.nextFrameTeleport) {
        return;
    }

    if (!next || next->serverTime <= prev->serverTime) {
        return;
    }

    f = (float)(cg.time - prev->serverTime) / (next->serverTime - prev->serverTime);

    i = next->vps.bobCycle;
    if (i < prev->vps.bobCycle) {
        i += 256; // handle wraparound
    }
    out->bobCycle = prev->vps.bobCycle + f * (i - prev->vps.bobCycle);

    for (i = 0; i < 3; i++) {
        out->origin[i] = prev->vps.origin[i] + f * (next->vps.origin[i] - prev->vps.origin[i]);
        if (!grabAngles) {
            out->viewangles[i] = LerpAngle(prev->vps.viewangles[i], next->vps.viewangles[i], f);
        }
        out->velocity[i] = prev->vps.velocity[i] + f * (next->vps.velocity[i] - prev->vps.velocity[i]);
    }
}

/*
===================
CG_TouchItem
===================
*/
static void CG_TouchItem(centity_t* cent)
{
    gitem_t* item;

    if (!cg_predictItems.integer) {
        return;
    }
    // the item's state in the snapshot the prediction starts from, touched at the server's logic clock (G_TouchTriggers)
    entityState_t* itemState = &cent->currentState;
    if (CG_BaseState(cent->currentState.number)) {
        itemState = const_cast<entityState_t*>(CG_BaseState(cent->currentState.number));
    }
    if (!BG_PlayerTouchesItem(&cg.predictedPlayerState, itemState, CG_LogicTime(cg_pmove.cmd.serverTime))) {
        return;
    }

    if (cent->currentState.brokenLimbs) { // dropped item
        return;
    }

    if (Any(cent->currentState.eFlags & entityFlags_t::EF_ITEMPLACEHOLDER)) {
        return;
    }

    if (Any(cent->currentState.eFlags & entityFlags_t::EF_NODRAW)) {
        return;
    }

    // never pick an item up twice in a prediction
    if (cent->miscTime == cg.time) {
        return;
    }

    if (!BG_CanItemBeGrabbed(cgs.gametype, &cent->currentState, &cg.predictedPlayerState)) {
        return; // can't hold it
    }

    item = &bg_itemlist[cent->currentState.modelindex];

    // Currently there is no reliable way of knowing if the client has touched a certain item before another if they are next to each other, or rather
    // if the server has touched them in the same order. This results often in grabbing an item in the prediction and the server giving you the other
    // item. So for now prediction of armor, health, and ammo is disabled.
    /*
        if (item->giType == itemType_t::IT_ARMOR)
        { //rww - this will be stomped next update, but it's set so that we don't try to pick up two shields in one prediction and have the server cancel one
        //	cg.predictedPlayerState.stats[statIndex_t::STAT_ARMOR] += item->quantity;

            //FIXME: This can't be predicted properly at the moment
            return;
        }

        if (item->giType == itemType_t::IT_HEALTH)
        { //same as above, for health
        //	cg.predictedPlayerState.stats[statIndex_t::STAT_HEALTH] += item->quantity;

            //FIXME: This can't be predicted properly at the moment
            return;
        }

        if (item->giType == itemType_t::IT_AMMO)
        { //same as above, for ammo
        //	cg.predictedPlayerState.ammo[item->giTag] += item->quantity;

            //FIXME: This can't be predicted properly at the moment
            return;
        }

        if (item->giType == itemType_t::IT_HOLDABLE)
        { //same as above, for holdables
        //	cg.predictedPlayerState.stats[statIndex_t::STAT_HOLDABLE_ITEMS] |= (1 << item->giTag);
        }
    */
    // Special case for flags.
    // We don't predict touching our own flag
    // Make sure the item type is also a flag too
    if (cgs.gametype == gametype_t::GT_CTF || cgs.gametype == gametype_t::GT_CTY) {
        if (PS_Team(cg.predictedPlayerState) == team_t::TEAM_RED && item->giType == itemType_t::IT_TEAM && GI_Powerup(*item) == powerup_t::PW_REDFLAG)
            return;
        if (PS_Team(cg.predictedPlayerState) == team_t::TEAM_BLUE && item->giType == itemType_t::IT_TEAM && GI_Powerup(*item) == powerup_t::PW_BLUEFLAG)
            return;
    }

    if (item->giType == itemType_t::IT_POWERUP &&
        (GI_Powerup(*item) == powerup_t::PW_FORCE_ENLIGHTENED_LIGHT || GI_Powerup(*item) == powerup_t::PW_FORCE_ENLIGHTENED_DARK)) {
        if (GI_Powerup(*item) == powerup_t::PW_FORCE_ENLIGHTENED_LIGHT) {
            if (cg.predictedPlayerState.fd.forceSide != FORCE_LIGHTSIDE) {
                return;
            }
        }
        else {
            if (cg.predictedPlayerState.fd.forceSide != FORCE_DARKSIDE) {
                return;
            }
        }
    }

    // grab it
    BG_AddPredictableEventToPlayerstate(entity_event_t::EV_ITEM_PICKUP, cent->currentState.number, &cg.predictedPlayerState);

    // remove it from the frame so it won't be drawn
    cent->currentState.eFlags |= entityFlags_t::EF_NODRAW;

    // don't touch it again this prediction
    cent->miscTime = cg.time;

    // if its a weapon, give them some predicted ammo so the autoswitch will work
    if (item->giType == itemType_t::IT_WEAPON) {
        cg.predictedPlayerState.stats[statIndex_t::STAT_WEAPONS] |= Bit(GI_Weapon(*item));
        if (!cg.predictedPlayerState.ammo[weaponData[GI_Weapon(*item)].ammoIndex]) {
            cg.predictedPlayerState.ammo[weaponData[GI_Weapon(*item)].ammoIndex] = 1;
        }
    }
}

/*
=========================
CG_TouchTriggerPrediction

Predict push triggers and items
=========================
*/
static void CG_TouchTriggerPrediction(void)
{
    int i;
    trace_t trace;
    entityState_t* ent;
    clipHandle_t cmodel;
    centity_t* cent;
    bool spectator;

    // dead clients don't activate triggers
    if (cg.predictedPlayerState.stats[statIndex_t::STAT_HEALTH] <= 0) {
        return;
    }

    spectator = (cg.predictedPlayerState.pm_type == pmtype_t::PM_SPECTATOR);

    if (cg.predictedPlayerState.pm_type != pmtype_t::PM_NORMAL && cg.predictedPlayerState.pm_type != pmtype_t::PM_JETPACK &&
        cg.predictedPlayerState.pm_type != pmtype_t::PM_FLOAT && !spectator) {
        return;
    }

    for (i = 0; i < cg_numTriggerEntities; i++) {
        cent = cg_triggerEntities[i];
        ent = &cent->currentState;

        if (ent->eType == entityType_t::ET_ITEM && !spectator) {
            CG_TouchItem(cent);
            continue;
        }

        if (ent->solid != SOLID_BMODEL) {
            continue;
        }

        cmodel = trap->CM_InlineModel(ent->modelindex);
        if (!cmodel) {
            continue;
        }

        trap->CM_Trace(&trace, cg.predictedPlayerState.origin, cg.predictedPlayerState.origin, cg_pmove.mins, cg_pmove.maxs, cmodel,
                       contentsFlags_t::CONTENTS_ALL, nullptr);

        if (!trace.startsolid) {
            continue;
        }

        if (ent->eType == entityType_t::ET_TELEPORT_TRIGGER) {
            cg.hyperspace = true;
        }
        else if (ent->eType == entityType_t::ET_PUSH_TRIGGER) {
            BG_TouchJumpPad(&cg.predictedPlayerState, ent);
        }
    }

    // if we didn't touch a jump pad this pmove frame
    if (cg.predictedPlayerState.jumppad_frame != cg.predictedPlayerState.pmove_framecount) {
        cg.predictedPlayerState.jumppad_frame = 0;
        cg.predictedPlayerState.jumppad_ent = 0;
    }
}

#if 0
static QINLINE void CG_EntityStateToPlayerState( entityState_t *s, playerState_t *ps )
{
	//currently unused vars commented out for speed.. only uncomment if you need them.
	ps->clientNum = s->number;
	VectorCopy( s->pos.trBase, ps->origin );
	VectorCopy( s->pos.trDelta, ps->velocity );
	ps->saberLockFrame = s->forceFrame;
	ps->legsAnim = s->legsAnim;
	ps->torsoAnim = s->torsoAnim;
	ps->legsFlip = s->legsFlip;
	ps->torsoFlip = s->torsoFlip;
	ps->clientNum = s->clientNum;
	ps->saberMove = s->saberMove;

	/*
	VectorCopy( s->apos.trBase, ps->viewangles );

	ps->fd.forceMindtrickTargetIndex = s->trickedentindex;
	ps->fd.forceMindtrickTargetIndex2 = s->trickedentindex2;
	ps->fd.forceMindtrickTargetIndex3 = s->trickedentindex3;
	ps->fd.forceMindtrickTargetIndex4 = s->trickedentindex4;

	ps->electrifyTime = s->emplacedOwner;

	ps->speed = s->speed;

	ps->genericEnemyIndex = s->genericenemyindex;

	ps->activeForcePass = s->activeForcePass;

	ps->movementDir = s->angles2[YAW];

	ps->eFlags = s->eFlags;

	ps->saberInFlight = s->saberInFlight;
	ps->saberEntityNum = s->saberEntityNum;

	ps->fd.forcePowersActive = s->forcePowersActive;

	if (s->bolt1)
	{
		ps->duelInProgress = true;
	}
	else
	{
		ps->duelInProgress = false;
	}

	if (s->bolt2)
	{
		ps->dualBlade = true;
	}
	else
	{
		ps->dualBlade = false;
	}

	ps->emplacedIndex = s->otherEntityNum2;

	ps->saberHolstered = s->saberHolstered; //reuse bool in entitystate for players differently

	ps->genericEnemyIndex = -1; //no real option for this

	//The client has no knowledge of health levels (except for the client entity)
	if (Any( s->eFlags & entityFlags_t::EF_DEAD ))
	{
		ps->stats[statIndex_t::STAT_HEALTH] = 0;
	}
	else
	{
		ps->stats[statIndex_t::STAT_HEALTH] = 100;
	}

	if ( ps->externalEvent ) {
		s->event = ps->externalEvent;
		s->eventParm = ps->externalEventParm;
	} else if ( ps->entityEventSequence < ps->eventSequence ) {
		int		seq;

		if ( ps->entityEventSequence < ps->eventSequence - MAX_PS_EVENTS) {
			ps->entityEventSequence = ps->eventSequence - MAX_PS_EVENTS;
		}
		seq = ps->entityEventSequence & (MAX_PS_EVENTS-1);
		s->event = BG_PackEvent( ps->events[ seq ], ( ps->entityEventSequence & 3 ) << 8 );
		s->eventParm = ps->eventParms[ seq ];
		ps->entityEventSequence++;
	}

	ps->weapon = s->weapon;
	ps->groundEntityNum = s->groundEntityNum;

	for ( i = 0 ; i < MAX_POWERUPS ; i++ ) {
		if (s->powerups & (1 << i))
		{
			ps->powerups[i] = 30;
		}
		else
		{
			ps->powerups[i] = 0;
		}
	}

	ps->loopSound = s->loopSound;
	ps->generic1 = s->generic1;
	*/
}
#endif

playerState_t cgSendPSPool[MAX_GENTITIES];
playerState_t* cgSendPS[MAX_GENTITIES];

// What the movement code reads of the other players and NPCs (a saber lock's opponent) and may change: taken at each
// frame from the snapshot the prediction starts from (else from the drawn state), and what the prediction changes in it
// written into the entity's drawn state (the opponent's lock pose, which follows from the local player's commands)
typedef struct {
    bool set;
    animNumber_t legsAnim, torsoAnim;
    bool legsFlip, torsoFlip;
    int saberLockFrame;
    saberMoveName_t saberMove;
} sendState_t;
static sendState_t cg_sendBefore[MAX_GENTITIES], cg_sendAfter[MAX_GENTITIES];

static sendState_t CG_SendState(const playerState_t* ps)
{
    return {true, ps->legsAnim, ps->torsoAnim, ps->legsFlip, ps->torsoFlip, ps->saberLockFrame, ps->saberMove};
}

static void CG_FillSendStates(void)
{
    for (int i = 0; i < MAX_GENTITIES; i++) {
        const entityState_t* es = CG_BaseState(i);
        if (!es) {
            es = &cg_entities[i].currentState;
        }
        cg_sendBefore[i].set = false;
        if (es->eType == entityType_t::ET_PLAYER || es->eType == entityType_t::ET_NPC) {
            VectorCopy(es->pos.trBase, cgSendPS[i]->origin);
            VectorCopy(es->pos.trDelta, cgSendPS[i]->velocity);
            cgSendPS[i]->saberLockFrame = es->forceFrame;
            cgSendPS[i]->legsAnim = ES_LegsAnim(*es);
            cgSendPS[i]->torsoAnim = ES_TorsoAnim(*es);
            cgSendPS[i]->legsFlip = es->legsFlip;
            cgSendPS[i]->torsoFlip = es->torsoFlip;
            cgSendPS[i]->clientNum = es->clientNum;
            cgSendPS[i]->saberMove = es->saberMove;
            cg_sendBefore[i] = CG_SendState(cgSendPS[i]);
        }
    }
}

static bool CG_SendStateChanged(const sendState_t& before, const playerState_t* ps)
{
    return before.legsAnim != ps->legsAnim || before.torsoAnim != ps->torsoAnim || before.legsFlip != ps->legsFlip || before.torsoFlip != ps->torsoFlip ||
           before.saberLockFrame != ps->saberLockFrame || before.saberMove != ps->saberMove;
}

static void CG_SetSendState(playerState_t* ps, const sendState_t& st)
{
    ps->legsAnim = st.legsAnim;
    ps->torsoAnim = st.torsoAnim;
    ps->legsFlip = st.legsFlip;
    ps->torsoFlip = st.torsoFlip;
    ps->saberLockFrame = st.saberLockFrame;
    ps->saberMove = st.saberMove;
}

// #define _PROFILE_ES_TO_PS

#ifdef _PROFILE_ES_TO_PS
int g_cgEStoPSTime = 0;
#endif

// Assign all the entity playerstate pointers to the corresponding one
// so that we can access playerstate stuff in bg code (and then translate
// it back to entitystate data)
void CG_PmoveClientPointerUpdate()
{
    int i;

    memset(&cgSendPSPool[0], 0, sizeof(cgSendPSPool));

    for (i = 0; i < MAX_GENTITIES; i++) {
        cgSendPS[i] = &cgSendPSPool[i];

        // These will be invalid at this point on Xbox
        cg_entities[i].playerState = cgSendPS[i];
    }

    // Set up bg entity data
    cg_pmove.baseEnt = (bgEntity_t*)cg_entities;
    cg_pmove.entSize = sizeof(centity_t);

    cg_pmove.ghoul2 = nullptr;
}

// check if local client is on an eweb
bool CG_UsingEWeb(void)
{
    if (cg.predictedPlayerState.weapon == weapon_t::WP_EMPLACED_GUN && cg.predictedPlayerState.emplacedIndex &&
        cg_entities[cg.predictedPlayerState.emplacedIndex].currentState.weapon == weapon_t::WP_NONE) {
        return true;
    }

    return false;
}

/*
=================
CG_PredictPlayerState

Generates cg.predictedPlayerState for the current cg.time
cg.predictedPlayerState is guaranteed to be valid after exiting.

For demo playback, this will be an interpolation between two valid
playerState_t.

For normal gameplay, it will be the result of predicted usercmd_t on
top of the most recent playerState_t received from the server.

Each new snapshot will usually have one or more new usercmd over the last,
but we simulate all unacknowledged commands each time, not just the new ones.
This means that on an internet connection, quite a few pmoves may be issued
each frame.

OPTIMIZE: don't re-simulate unless the newly arrived snapshot playerState_t
differs from the predicted one.  Would require saving all intermediate
playerState_t during prediction.

We detect prediction errors and allow them to be decayed off over several frames
to ease the jerk.
=================
*/
extern void CG_Cube(vec3_t mins, vec3_t maxs, vec3_t color, float alpha);
extern vmCvar_t cg_showVehBounds;

// cg_showmiss: a legs or torso animation, or the crouch, shown A, then B, then A again in three successive frames, with the
// command time each frame shows: the mark of a display that takes a decision its tick does not
typedef struct {
    int legs, torso, ducked;
    int time;
} shown_t;

static void CG_CheckShownFlicker(const playerState_t* ps)
{
    static shown_t shown[2]; // the last two frames, newest first
    const shown_t now = {std::to_underlying(ps->legsAnim) | (ps->legsFlip ? 0x10000 : 0), std::to_underlying(ps->torsoAnim) | (ps->torsoFlip ? 0x10000 : 0),
                         Any(ps->pm_flags & pmoveFlags_t::PMF_DUCKED) ? 1 : 0, ps->commandTime};

    if (cg_showMiss.integer) {
        if (now.legs == shown[1].legs && now.legs != shown[0].legs) {
            Q_Println("shown flicker: legs anim {}, {}, {} at {}, {}, {}", shown[1].legs, shown[0].legs, now.legs, shown[1].time, shown[0].time, now.time);
        }
        if (now.torso == shown[1].torso && now.torso != shown[0].torso) {
            Q_Println("shown flicker: torso anim {}, {}, {} at {}, {}, {}", shown[1].torso, shown[0].torso, now.torso, shown[1].time, shown[0].time, now.time);
        }
        if (now.ducked == shown[1].ducked && now.ducked != shown[0].ducked) {
            Q_Println("shown flicker: crouch {}, {}, {} at {}, {}, {}", shown[1].ducked, shown[0].ducked, now.ducked, shown[1].time, shown[0].time, now.time);
        }
    }
    shown[1] = shown[0];
    shown[0] = now;
}

// The predicted states of the last PREDICTED_STATES command times, the server's in place of the client's once a snapshot
// holds them: the local player is drawn between the last two of them (CG_InterpolateTicks), and cg_showmiss
// compares a snapshot's animations with those the client predicted for the same command time.
constexpr int PREDICTED_STATES = 64;
constexpr int PREDICTED_TOUCH = 4;
static struct {
    playerState_t ps;
    bool valid;
    // for predictmiss: the command the tick was predicted with, the command time of the snapshot the prediction started
    // from, and the entities its movement touched (none for a snapshot's state)
    usercmd_t cmd;
    int from;
    int numTouch;
    int touch[PREDICTED_TOUCH];
    // the first prediction of the tick, the one the player saw first (from the oldest snapshot): its position, its ground
    // entity, and the command time of the snapshot it started from
    bool firstSet;
    vec3_t firstOrigin;
    int firstGround, firstFrom;
} cg_predicted[PREDICTED_STATES];

static struct {
    bool valid;
    int commandTime;
    vec3_t origin;
    int ground;
    animNumber_t legsAnim, torsoAnim;
    bool legsFlip, torsoFlip;
    float viewYaw;
    bool firstSet;
    vec3_t firstOrigin;
    int firstGround, firstFrom;
} cg_shadow[PREDICTED_STATES];

static void CG_RecordShadowMove(const playerState_t* ps, int from)
{
    const unsigned slot = (unsigned)ps->commandTime / TICK_MSEC % PREDICTED_STATES;
    if (!cg_shadow[slot].valid || cg_shadow[slot].commandTime != ps->commandTime) {
        cg_shadow[slot].firstSet = false;
    }
    cg_shadow[slot].valid = true;
    cg_shadow[slot].commandTime = ps->commandTime;
    VectorCopy(ps->origin, cg_shadow[slot].origin);
    cg_shadow[slot].ground = ps->groundEntityNum;
    cg_shadow[slot].legsAnim = ps->legsAnim;
    cg_shadow[slot].torsoAnim = ps->torsoAnim;
    cg_shadow[slot].legsFlip = ps->legsFlip;
    cg_shadow[slot].torsoFlip = ps->torsoFlip;
    cg_shadow[slot].viewYaw = ps->viewangles[YAW];
    if (!cg_shadow[slot].firstSet) {
        cg_shadow[slot].firstSet = true;
        VectorCopy(ps->origin, cg_shadow[slot].firstOrigin);
        cg_shadow[slot].firstGround = ps->groundEntityNum;
        cg_shadow[slot].firstFrom = from;
    }
}

static void CG_RecordPredicted(const playerState_t* ps)
{
    const unsigned slot = (unsigned)ps->commandTime / TICK_MSEC % PREDICTED_STATES;
    if (!cg_predicted[slot].valid || cg_predicted[slot].ps.commandTime != ps->commandTime) {
        cg_predicted[slot].firstSet = false; // another tick in the slot
    }
    cg_predicted[slot].ps = *ps;
    cg_predicted[slot].valid = true;
    cg_predicted[slot].numTouch = 0;
    cg_predicted[slot].from = ps->commandTime;
    memset(&cg_predicted[slot].cmd, 0, sizeof(cg_predicted[slot].cmd));
}

// after a predicted movement step; from: the command time of the snapshot the frame's prediction started from
static void CG_RecordPredictedMove(const pmove_t* pm, int from)
{
    const unsigned slot = (unsigned)pm->ps->commandTime / TICK_MSEC % PREDICTED_STATES;
    int i;

    CG_RecordPredicted(pm->ps);
    cg_predicted[slot].cmd = pm->cmd;
    cg_predicted[slot].from = from;
    if (!cg_predicted[slot].firstSet) {
        cg_predicted[slot].firstSet = true;
        VectorCopy(pm->ps->origin, cg_predicted[slot].firstOrigin);
        cg_predicted[slot].firstGround = pm->ps->groundEntityNum;
        cg_predicted[slot].firstFrom = from;
    }
    for (i = 0; i < pm->numtouch; i++) {
        if (pm->touchents[i] < ENTITYNUM_WORLD && cg_predicted[slot].numTouch < PREDICTED_TOUCH) {
            cg_predicted[slot].touch[cg_predicted[slot].numTouch++] = pm->touchents[i];
        }
    }
}

// the state predicted for commandTime, nullptr if it is no longer held
static const playerState_t* CG_PredictedAt(int commandTime)
{
    const unsigned slot = (unsigned)commandTime / TICK_MSEC % PREDICTED_STATES;
    return (cg_predicted[slot].valid && cg_predicted[slot].ps.commandTime == commandTime) ? &cg_predicted[slot].ps : nullptr;
}

// for predictmiss: the state of the vehicle the local player pilots, predicted for each of the player's command times
static struct {
    playerState_t ps;
    int commandTime; // the player's
    bool valid;
    // the first prediction of the tick (from the oldest snapshot): its place, the command time it started from
    bool firstSet;
    vec3_t firstOrigin;
    int firstFrom;
} cg_predictedVehicle[PREDICTED_STATES];

// The vehicle's own state the movement code keeps outside the player state (Vehicle_t: its impacts' debounce, its turbo's
// time, its flags, its angular velocity...), which the server does not send: kept at each predicted tick, the one of the
// snapshot's tick put back at the start of each prediction, so that a tick played again starts from it
static struct {
    Vehicle_t vehicle;
    int commandTime; // the player's
    int vehicleNum;
    bool valid;
} cg_keptVehicle[PREDICTED_STATES];

// The piloted vehicle is drawn from its predicted state, which starts from the newest snapshot, ahead of the drawn one: its
// animations' changes are dated by the snapshots its prediction starts from, the first that holds each (the server starts
// them at that tick); the snapshots' transition, which compares the drawn states, would not see them
static struct {
    int legs, torso, speed, lock; // the changes' ticks of the snapshot the prediction starts from
} cg_vehicleBaseAnimTimes;

static void CG_PilotedVehicleAnimTimes(const snapshot_t* base)
{
    static int lastVehicle = -1;
    static int lastTime;
    static playerState_t last;
    auto& times = cg_vehicleBaseAnimTimes;
    centity_t* veh = &cg_entities[base->ps.m_iVehicleNum];
    const playerState_t& vps = base->vps;

    if (base->serverTime != lastTime) {
        if (lastVehicle != base->ps.m_iVehicleNum || base->serverTime < lastTime) {
            times = {base->serverTime, base->serverTime, base->serverTime, base->serverTime};
        }
        else {
            if (vps.legsAnim != last.legsAnim || vps.legsFlip != last.legsFlip) {
                times.legs = base->serverTime;
            }
            if (vps.torsoAnim != last.torsoAnim || vps.torsoFlip != last.torsoFlip) {
                times.torso = base->serverTime;
            }
            if (vps.fd.forcePowersActive != last.fd.forcePowersActive || vps.fd.saberAnimLevel != last.fd.saberAnimLevel || vps.weapon != last.weapon ||
                vps.brokenLimbs != last.brokenLimbs) {
                times.speed = base->serverTime;
            }
            if (vps.saberLockFrame != last.saberLockFrame) {
                times.lock = base->serverTime;
            }
        }
        lastVehicle = base->ps.m_iVehicleNum;
        lastTime = base->serverTime;
        last = vps;
    }
    // the drawing's, which this prediction's own changes move on
    veh->legsAnimTime = times.legs;
    veh->torsoAnimTime = times.torso;
    veh->animSpeedTime = times.speed;
    veh->forceFrameTime = times.lock;
}

// The piloted vehicle's skeleton posed for a predicted tick as the server poses it: the animations of the state before
// the tick (the server poses its models after their moves, the rider attached in the move on the last pose), each started
// at the tick that changed it, blended as the server blends; a prediction starts from the skeleton as the last frame left
// it, which the frame's drawing then takes on
struct vehiclePose_t {
    bgG2Anims_t played;
    int legsTime, torsoTime, speedTime, lockTime;
    bool started;
};

static void CG_PoseVehicleTick(centity_t* veh, vehiclePose_t* pose, const playerState_t& vps)
{
    if (!veh->ghoul2) {
        return;
    }
    const bgG2AnimState_t st = {veh->currentState.number,
                                veh->localAnimIndex,
                                veh->noLumbar,
                                true,
                                vps.legsAnim,
                                vps.torsoAnim,
                                vps.legsFlip,
                                vps.torsoFlip,
                                vps.saberLockFrame,
                                vps.fd.forcePowersActive,
                                vps.weapon,
                                vps.fd.saberAnimLevel,
                                vps.brokenLimbs};
    BG_G2UpdateAnims(veh->ghoul2, &pose->played, st, pose->legsTime, pose->torsoTime, pose->speedTime, pose->lockTime, cg_animBlend.integer != 0);
    pose->started = true;
}

static void CG_KeepVehicle(const centity_t* veh, int commandTime)
{
    auto& kept = cg_keptVehicle[(unsigned)commandTime / TICK_MSEC % PREDICTED_STATES];
    kept.vehicle = *veh->m_pVehicle;
    kept.commandTime = commandTime;
    kept.vehicleNum = veh->currentState.number;
    kept.valid = true;
}

static void CG_PutBackVehicle(centity_t* veh, int commandTime)
{
    const auto& kept = cg_keptVehicle[(unsigned)commandTime / TICK_MSEC % PREDICTED_STATES];
    if (kept.valid && kept.commandTime == commandTime && kept.vehicleNum == veh->currentState.number) {
        *veh->m_pVehicle = kept.vehicle;
    }
}

static void CG_RecordPredictedVehicle(const playerState_t* vps, int commandTime, int from)
{
    auto& predicted = cg_predictedVehicle[(unsigned)commandTime / TICK_MSEC % PREDICTED_STATES];
    if (!predicted.valid || predicted.commandTime != commandTime) {
        predicted.firstSet = false;
    }
    predicted.ps = *vps;
    predicted.commandTime = commandTime;
    predicted.valid = true;
    if (!predicted.firstSet) {
        predicted.firstSet = true;
        VectorCopy(vps->origin, predicted.firstOrigin);
        predicted.firstFrom = from;
    }
}

static int CG_ShownAnim(animNumber_t anim, bool flip)
{
    return std::to_underlying(anim) | (flip ? 0x10000 : 0);
}

// cg_showmiss: a difference means the server sets the animation outside the shared movement code (the idle animation, the
// legs on a slope from the ghoul2 feet), or predicts it otherwise
static void CG_CheckPredictedAnims(const playerState_t* base)
{
    static int lastBase = -1;
    const playerState_t* predicted;

    if (!cg_showMiss.integer || base->commandTime == lastBase) {
        return;
    }
    lastBase = base->commandTime;
    predicted = CG_PredictedAt(base->commandTime);
    if (!predicted) {
        return; // not predicted (the first snapshot, a gap)
    }
    if (CG_ShownAnim(predicted->legsAnim, predicted->legsFlip) != CG_ShownAnim(base->legsAnim, base->legsFlip)) {
        Q_Println("anim miss: legs predicted {}, server {} at {}", CG_ShownAnim(predicted->legsAnim, predicted->legsFlip),
                  CG_ShownAnim(base->legsAnim, base->legsFlip), base->commandTime);
    }
    if (CG_ShownAnim(predicted->torsoAnim, predicted->torsoFlip) != CG_ShownAnim(base->torsoAnim, base->torsoFlip)) {
        Q_Println("anim miss: torso predicted {}, server {} at {}", CG_ShownAnim(predicted->torsoAnim, predicted->torsoFlip),
                  CG_ShownAnim(base->torsoAnim, base->torsoFlip), base->commandTime);
    }
}

// The player state is not sent whole: a snapshot holds 0 in the fields that are not in the field tables. Those the
// shared movement code keeps from one step to the next (the force jump's drain delay, the zoom's lock time, the use
// key's delay, the rocket lock's last time, its step count with the jump pad's) would start again from 0 at every
// snapshot, where the server's carry on: they are taken from the client's own prediction of the snapshot's tick, when
// it has one and no respawn or teleport lies between. A value the game sets outside the movement code stays unknown.
static void CG_CarryUnsentFields(playerState_t* base)
{
    const playerState_t* own = CG_PredictedAt(base->commandTime);

    if (!own || own->persistant[persEnum_t::PERS_SPAWN_COUNT] != base->persistant[persEnum_t::PERS_SPAWN_COUNT] ||
        Any((own->eFlags ^ base->eFlags) & entityFlags_t::EF_TELEPORT_BIT)) {
        return;
    }
    base->fd.forcePowerDebounce = own->fd.forcePowerDebounce;
    base->zoomLockTime = own->zoomLockTime;
    base->useTime = own->useTime;
    base->rocketLastValidTime = own->rocketLastValidTime;
    base->pmove_framecount = own->pmove_framecount;
    base->jumppad_frame = own->jumppad_frame;
}

// The newest snapshot received, when it is ahead of cgame's own next one. cgame steps through the snapshots as the drawn
// time reaches them (CG_ProcessSnapshots): its next snapshot is the first one after the drawn time, which is the newest
// received as long as the drawn time is less than an interval behind it. With loss or jitter the client draws further
// behind, and one or two newer snapshots wait. The local player's prediction does not need to wait for them: started
// from the newest, it has fewer ticks to predict and shows sooner what the server decided about the player. nullptr when
// there is none, or when a teleport, a respawn, another followed player or a restart of the map lies between: those
// stay with cgame's own transition, as before.
static snapshot_t* CG_SnapshotAhead(const snapshot_t* next)
{
    static snapshot_t ahead;
    static int aheadNum = -1;

    if (cg.latestSnapshotTime <= next->serverTime) {
        return nullptr;
    }
    if (aheadNum != cg.latestSnapshotNum) {
        aheadNum = -1;
        if (!trap->GetSnapshot(cg.latestSnapshotNum, &ahead)) {
            return nullptr;
        }
        aheadNum = cg.latestSnapshotNum;
    }
    if (ahead.serverTime <= next->serverTime || ahead.ps.clientNum != next->ps.clientNum ||
        Any((ahead.ps.eFlags ^ next->ps.eFlags) & entityFlags_t::EF_TELEPORT_BIT) ||
        ahead.ps.persistant[persEnum_t::PERS_SPAWN_COUNT] != next->ps.persistant[persEnum_t::PERS_SPAWN_COUNT] ||
        Any((ahead.snapFlags ^ next->snapFlags) & snapFlags_t::SNAPFLAG_SERVERCOUNT) || Any(ahead.ps.pm_flags & pmoveFlags_t::PMF_FOLLOW) ||
        ahead.ps.m_iVehicleNum != next->ps.m_iVehicleNum) {
        return nullptr;
    }
    return &ahead;
}

// predictmiss (console command): for every snapshot whose command time the client had predicted,
// compares the last prediction of that tick with the server's state, 32-bit word by word. A word that differs is a field
// the server sets outside the shared movement code, or computes otherwise, or does not send (the snapshot then holds 0):
// every cause of a prediction error is in that list, with the fields the client is not meant to predict. Counts nothing
// until its first call; each call writes predictmiss.txt (in the game folder of the home path) and starts again:
//  - per word (by offset in playerState_t; docs/modernization/tools/predict/ps_fields.sh puts the names), the ticks it differed in and its
//    last values; a word the server's state never held a value in is marked (a field that is not sent) and does not
//    make a tick count as differing, nor do the two words cgame writes into the snapshot's state itself;
//  - the ticks whose position differs, sorted: a teleport or a respawn; within 200 ms of a hit (a knockback, a damage
//    event); in contact with an entity (the server's or the predicted ground entity a player or a mover, one touched by
//    the predicted movement, or another player within 64 units); or none of these;
//  - the same for the first prediction of each tick (made from the oldest snapshot, the one the player saw first), whose
//    error is that of the whole horizon of the prediction, where the last one starts a single tick from the server's state;
//  - in full, the first misses of the last two kinds and the first ticks where only an animation differs: every word
//    that differs with both values, the command, the snapshot the prediction started from and its state, the entities
//    touched, the nearest player.
#define PS_WORDS (sizeof(playerState_t) / 4)
constexpr int PREDICT_MISS_POSITIONS = 80;
constexpr int PREDICT_MISS_ANIMS = 30;
// the kind of a miss: the causes of a position that differs, then an animation only
enum class predictMissKind_t { MISS_TELEPORT, MISS_HIT, MISS_ENTITY, MISS_OTHER, MISS_ANIM, MISS_KINDS };
template <> inline constexpr bool enableEnumArithmetic<predictMissKind_t> = true;
constexpr int MISS_CAUSES = std::to_underlying(predictMissKind_t::MISS_ANIM); // the causes of a position, the kinds before MISS_ANIM
static const EnumArray<const char*, predictMissKind_t, predictMissKind_t::MISS_KINDS> cg_predictMissKinds = {
    "a teleport or a respawn", "within 200 ms of a hit", "in contact with an entity", "none of these", "animation only"};

typedef struct {
    predictMissKind_t kind;
    float d;
    playerState_t predicted, server, start;
    bool haveStart;
    usercmd_t cmd;
    int numTouch, touch[PREDICTED_TOUCH];
    int nearest; // the nearest other player or NPC, -1 if none
    float nearestDist, nearestSpeed;
} predictMissDetail_t;

static struct {
    bool on;
    int checked, differing;
    int count[PS_WORDS];
    int predicted[PS_WORDS], server[PS_WORDS]; // of the last tick the word differed in
    bool set[PS_WORDS];                        // the server's state held a value there
    int lastHit;                               // the command time of the last tick that showed a hit
    EnumArray<int, predictMissKind_t, MISS_CAUSES> origin;
    EnumArray<float, predictMissKind_t, MISS_CAUSES> originSum, originMax;
    int animOnly;
    int positions, anims, details; // kept in cg_predictMissDetails
    int ahead;                     // frames whose prediction started from a snapshot ahead of cgame's
    // the first prediction of each tick (the one the player saw first) against the server's state: the ticks compared,
    // the sum of their horizons (ticks from the snapshot it started from), the position misses by cause
    int firstChecked, firstTicks;
    // the ticks in a saber lock (the server's lock time past the tick), and those with the position or an animation that differs
    int lockTicks, lockMisses;
    EnumArray<int, predictMissKind_t, MISS_CAUSES> firstOrigin;
    EnumArray<float, predictMissKind_t, MISS_CAUSES> firstOriginSum, firstOriginMax;
    // TMP33: the same for the shadow prediction (cg_predictShadow), its last and first predictions of each tick
    int shadowChecked;
    int mainAnims, shadowAnims; // the ticks whose last prediction has another animation than the server's, either prediction
    int mainViews, shadowViews; // the same for the view's yaw, more than 0.01 degree off
    // the ticks the server's state stands on a mover, and those whose position differs: the last and the first predictions,
    // the main and the shadow
    int moverTicks, moverLast, moverFirst, shadowMoverLast, shadowMoverFirst;
    // the ticks of a private duel's countdown, and those whose position differs (the last predictions, the main and the shadow)
    int duelTicks, duelLast, shadowDuelLast;
    EnumArray<int, predictMissKind_t, MISS_CAUSES> shadowLast, shadowFirst;
    EnumArray<float, predictMissKind_t, MISS_CAUSES> shadowLastSum, shadowLastMax, shadowFirstSum, shadowFirstMax;
} cg_predictMiss;
static predictMissDetail_t cg_predictMissDetails[PREDICT_MISS_POSITIONS + PREDICT_MISS_ANIMS];

// two words equal as the server sends them: delta_angles on its 16 bits (the movement code adds it to a short)
static bool CG_PredictMissWordsEqual(size_t i, int a, int b)
{
    const size_t delta = offsetof(playerState_t, delta_angles) / 4;
    if (i >= delta && i < delta + 3) {
        return static_cast<short>(a) == static_cast<short>(b);
    }
    return a == b;
}

static bool CG_PredictMissWordCounts(size_t i)
{
    return cg_predictMiss.set[i] && i != offsetof(playerState_t, entityEventSequence) / 4 && i != offsetof(playerState_t, slopeRecalcTime) / 4;
}

static void CG_KeepPredictMiss(predictMissKind_t kind, float d, const playerState_t* predicted, const playerState_t* base)
{
    const unsigned slot = (unsigned)base->commandTime / TICK_MSEC % PREDICTED_STATES;
    predictMissDetail_t* m = &cg_predictMissDetails[cg_predictMiss.details++];
    const playerState_t* start = CG_PredictedAt(cg_predicted[slot].from);
    int i;

    m->kind = kind;
    m->d = d;
    m->predicted = *predicted;
    m->server = *base;
    m->haveStart = start != nullptr && start != predicted;
    if (m->haveStart) {
        m->start = *start;
    }
    m->cmd = cg_predicted[slot].cmd;
    m->numTouch = cg_predicted[slot].numTouch;
    memcpy(m->touch, cg_predicted[slot].touch, sizeof(m->touch));
    m->nearest = -1;
    for (i = 0; i < cg.snap->numEntities; i++) {
        const centity_t* cent = &cg_entities[cg.snap->entities[i].number];

        if ((cent->currentState.eType == entityType_t::ET_PLAYER || cent->currentState.eType == entityType_t::ET_NPC) &&
            cent->currentState.number != predicted->clientNum) {
            const float dist = Distance(cent->lerpOrigin, predicted->origin);

            if (m->nearest < 0 || dist < m->nearestDist) {
                m->nearest = cent->currentState.number;
                m->nearestDist = dist;
                m->nearestSpeed = VectorLength(cent->currentState.pos.trDelta);
            }
        }
    }
}

static bool CG_PlayerWithin(const vec3_t origin, int self, float range)
{
    int i;

    for (i = 0; i < cg.snap->numEntities; i++) {
        const centity_t* cent = &cg_entities[cg.snap->entities[i].number];

        if ((cent->currentState.eType == entityType_t::ET_PLAYER || cent->currentState.eType == entityType_t::ET_NPC) && cent->currentState.number != self &&
            Distance(cent->lerpOrigin, origin) < range) {
            return true;
        }
    }
    return false;
}

// the cause of a position that differs between the client's prediction of a tick and the server's state
static predictMissKind_t CG_PredictMissCause(const playerState_t* predicted, const playerState_t* base)
{
    const unsigned slot = (unsigned)base->commandTime / TICK_MSEC % PREDICTED_STATES;

    if (Any((predicted->eFlags ^ base->eFlags) & entityFlags_t::EF_TELEPORT_BIT) ||
        predicted->persistant[persEnum_t::PERS_SPAWN_COUNT] != base->persistant[persEnum_t::PERS_SPAWN_COUNT]) {
        return predictMissKind_t::MISS_TELEPORT;
    }
    if (cg_predictMiss.lastHit && base->commandTime - cg_predictMiss.lastHit <= 200) {
        return predictMissKind_t::MISS_HIT;
    }
    if (base->groundEntityNum < ENTITYNUM_WORLD || predicted->groundEntityNum < ENTITYNUM_WORLD || cg_predicted[slot].numTouch ||
        CG_PlayerWithin(predicted->origin, predicted->clientNum, 64.0f)) {
        return predictMissKind_t::MISS_ENTITY;
    }
    return predictMissKind_t::MISS_OTHER;
}

// The first prediction of the tick, made from the oldest snapshot, against the server's state: the error of what the
// player saw over the whole horizon of the prediction, where the last one is a single tick from the server's state
static void CG_CountFirstPredictMiss(const playerState_t* predicted, const playerState_t* base)
{
    const unsigned slot = (unsigned)base->commandTime / TICK_MSEC % PREDICTED_STATES;
    vec3_t first;

    if (!cg_predicted[slot].firstSet) {
        return;
    }
    VectorCopy(cg_predicted[slot].firstOrigin, first);
    cg_predictMiss.firstChecked++;
    cg_predictMiss.firstTicks += (base->commandTime - cg_predicted[slot].firstFrom) / TICK_MSEC;
    const float d = Distance(first, base->origin);
    if (d > (VectorCompare(first, cg_predicted[slot].firstOrigin) ? 0.0f : 0.01f)) {
        const predictMissKind_t cause = CG_PredictMissCause(predicted, base);
        cg_predictMiss.firstOrigin[cause]++;
        cg_predictMiss.firstOriginSum[cause] += d;
        cg_predictMiss.firstOriginMax[cause] = Q_max(cg_predictMiss.firstOriginMax[cause], d);
    }
}

// TMP33: a position of the shadow prediction against the server's
static void CG_CountShadowOne(const vec3_t carried, const playerState_t* predicted, const playerState_t* base,
                              EnumArray<int, predictMissKind_t, MISS_CAUSES>& count, EnumArray<float, predictMissKind_t, MISS_CAUSES>& sum,
                              EnumArray<float, predictMissKind_t, MISS_CAUSES>& max)
{
    const float d = Distance(carried, base->origin);
    if (d > 0.0f) {
        const predictMissKind_t cause = CG_PredictMissCause(predicted, base);
        count[cause]++;
        sum[cause] += d;
        max[cause] = Q_max(max[cause], d);
    }
}

static void CG_CountShadowMiss(const playerState_t* predicted, const playerState_t* base)
{
    const unsigned slot = (unsigned)base->commandTime / TICK_MSEC % PREDICTED_STATES;
    if (!cg_shadow[slot].valid || cg_shadow[slot].commandTime != base->commandTime || !cg_predicted[slot].firstSet) {
        return;
    }
    cg_predictMiss.shadowChecked++;
    if (predicted->legsAnim != base->legsAnim || predicted->torsoAnim != base->torsoAnim || predicted->legsFlip != base->legsFlip ||
        predicted->torsoFlip != base->torsoFlip) {
        cg_predictMiss.mainAnims++;
    }
    if (cg_shadow[slot].legsAnim != base->legsAnim || cg_shadow[slot].torsoAnim != base->torsoAnim || cg_shadow[slot].legsFlip != base->legsFlip ||
        cg_shadow[slot].torsoFlip != base->torsoFlip) {
        cg_predictMiss.shadowAnims++;
    }
    if (base->duelInProgress && base->duelTime >= CG_LogicTime(base->commandTime)) {
        cg_predictMiss.duelTicks++;
        cg_predictMiss.duelLast += !VectorCompare(predicted->origin, base->origin);
        cg_predictMiss.shadowDuelLast += !VectorCompare(cg_shadow[slot].origin, base->origin);
    }
    if (Q_fabsf(AngleSubtract(predicted->viewangles[YAW], base->viewangles[YAW])) > 0.01f) {
        cg_predictMiss.mainViews++;
    }
    if (Q_fabsf(AngleSubtract(cg_shadow[slot].viewYaw, base->viewangles[YAW])) > 0.01f) {
        cg_predictMiss.shadowViews++;
    }
    if (base->groundEntityNum > 0 && base->groundEntityNum < ENTITYNUM_MAX_NORMAL &&
        cg_entities[base->groundEntityNum].currentState.eType == entityType_t::ET_MOVER) {
        cg_predictMiss.moverTicks++;
        cg_predictMiss.moverLast += Distance(predicted->origin, base->origin) > 0.01f;
        cg_predictMiss.moverFirst += Distance(cg_predicted[slot].firstOrigin, base->origin) > 0.01f;
        cg_predictMiss.shadowMoverLast += Distance(cg_shadow[slot].origin, base->origin) > 0.01f;
        cg_predictMiss.shadowMoverFirst += Distance(cg_shadow[slot].firstOrigin, base->origin) > 0.01f;
    }
    CG_CountShadowOne(cg_shadow[slot].origin, predicted, base, cg_predictMiss.shadowLast, cg_predictMiss.shadowLastSum, cg_predictMiss.shadowLastMax);
    CG_CountShadowOne(cg_shadow[slot].firstOrigin, predicted, base, cg_predictMiss.shadowFirst, cg_predictMiss.shadowFirstSum, cg_predictMiss.shadowFirstMax);
}

static void CG_CountPredictMiss(const playerState_t* base)
{
    static int lastBase = -1;
    const playerState_t* predicted;
    int a[PS_WORDS], b[PS_WORDS];
    bool any = false;
    vec3_t riding;
    size_t i;

    if (!cg_predictMiss.on || base->commandTime == lastBase) {
        return;
    }
    lastBase = base->commandTime;
    predicted = CG_PredictedAt(base->commandTime);
    if (!predicted) {
        return; // not predicted (the first snapshot, a gap)
    }
    memcpy(a, predicted, sizeof(a));
    memcpy(b, base, sizeof(b));
    for (i = 0; i < PS_WORDS; i++) {
        if (b[i]) {
            cg_predictMiss.set[i] = true;
        }
        if (!CG_PredictMissWordsEqual(i, a[i], b[i])) {
            cg_predictMiss.count[i]++;
            cg_predictMiss.predicted[i] = a[i];
            cg_predictMiss.server[i] = b[i];
            if (CG_PredictMissWordCounts(i)) {
                any = true;
            }
        }
    }
    cg_predictMiss.checked++;
    if (any) {
        cg_predictMiss.differing++;
    }
    if (Any(base->pm_flags & pmoveFlags_t::PMF_TIME_KNOCKBACK) || base->damageEvent != predicted->damageEvent) {
        cg_predictMiss.lastHit = base->commandTime;
    }
    // a predicted state is carried by the movers as the server's (CG_PredictMoverTick): compared as it is
    VectorCopy(predicted->origin, riding);
    CG_CountFirstPredictMiss(predicted, base);
    if (base->saberLockTime > base->commandTime) {
        cg_predictMiss.lockTicks++;
        if (!VectorCompare(predicted->origin, base->origin) || predicted->legsAnim != base->legsAnim || predicted->torsoAnim != base->torsoAnim ||
            predicted->legsFlip != base->legsFlip || predicted->torsoFlip != base->torsoFlip) {
            cg_predictMiss.lockMisses++;
        }
    }
    CG_CountShadowMiss(predicted, base);
    if (Distance(riding, base->origin) > (VectorCompare(riding, predicted->origin) ? 0.0f : 0.01f)) {
        const float d = Distance(riding, base->origin);
        const predictMissKind_t cause = CG_PredictMissCause(predicted, base);

        cg_predictMiss.origin[cause]++;
        cg_predictMiss.originSum[cause] += d;
        if (d > cg_predictMiss.originMax[cause]) {
            cg_predictMiss.originMax[cause] = d;
        }
        if (cause >= predictMissKind_t::MISS_ENTITY && cg_predictMiss.positions < PREDICT_MISS_POSITIONS) {
            cg_predictMiss.positions++;
            CG_KeepPredictMiss(cause, d, predicted, base);
        }
    }
    else if (predicted->legsAnim != base->legsAnim || predicted->torsoAnim != base->torsoAnim || predicted->legsFlip != base->legsFlip ||
             predicted->torsoFlip != base->torsoFlip) {
        cg_predictMiss.animOnly++;
        if (cg_predictMiss.anims < PREDICT_MISS_ANIMS) {
            cg_predictMiss.anims++;
            CG_KeepPredictMiss(predictMissKind_t::MISS_ANIM, 0.0f, predicted, base);
        }
    }
}

// predictmiss for the vehicle the local player pilots: its predicted state against the snapshot's (vps) at the player's
// command time, word by word as the player's, its place and its orientation (vehOrientation)
constexpr int VEHICLE_MISS_DETAILS = 30;
constexpr int VEHICLE_MISS_TICKS = 2000;
static struct {
    int checked, differing, otherTime; // otherTime: the snapshot's vehicle at another command time than the player
    int origin, orient;
    float originSum, originMax, orientMax;
    int firstChecked, firstTicks, firstOrigin; // the first prediction of each tick: its distance from its snapshot in ticks
    float firstOriginSum, firstOriginMax;
    int ticks; // the ticks whose first prediction is off, each with what the server had (vtick lines)
    struct {
        int time, from;
        float first, last, speed, predictedSpeed;
        usercmd_t cmd;
        entityFlags_t eFlags, predictedEFlags;
    } tick[VEHICLE_MISS_TICKS];
    int count[PS_WORDS], predicted[PS_WORDS], server[PS_WORDS];
    bool set[PS_WORDS];
    int details;
    struct {
        playerState_t predicted, server;
        usercmd_t cmd;
        float d;
    } detail[VEHICLE_MISS_DETAILS];
} cg_vehicleMiss;

static void CG_CountVehicleMiss(const playerState_t* base, int commandTime)
{
    static int lastBase = -1;
    const unsigned slot = (unsigned)commandTime / TICK_MSEC % PREDICTED_STATES;
    const auto& predicted = cg_predictedVehicle[slot];
    int a[PS_WORDS], b[PS_WORDS];
    bool any = false;

    if (!cg_predictMiss.on || commandTime == lastBase || !predicted.valid || predicted.commandTime != commandTime) {
        return;
    }
    lastBase = commandTime;
    if (base->commandTime != commandTime) {
        cg_vehicleMiss.otherTime++;
    }
    memcpy(a, &predicted.ps, sizeof(a));
    memcpy(b, base, sizeof(b));
    for (size_t i = 0; i < PS_WORDS; i++) {
        if (b[i]) {
            cg_vehicleMiss.set[i] = true;
        }
        if (!CG_PredictMissWordsEqual(i, a[i], b[i])) {
            cg_vehicleMiss.count[i]++;
            cg_vehicleMiss.predicted[i] = a[i];
            cg_vehicleMiss.server[i] = b[i];
            if (cg_vehicleMiss.set[i] && i != offsetof(playerState_t, entityEventSequence) / 4) {
                any = true;
            }
        }
    }
    cg_vehicleMiss.checked++;
    if (any) {
        cg_vehicleMiss.differing++;
    }
    const float d = Distance(predicted.ps.origin, base->origin);
    if (d > 0.0f) {
        cg_vehicleMiss.origin++;
        cg_vehicleMiss.originSum += d;
        cg_vehicleMiss.originMax = std::max(cg_vehicleMiss.originMax, d);
        if (cg_vehicleMiss.details < VEHICLE_MISS_DETAILS) {
            auto& m = cg_vehicleMiss.detail[cg_vehicleMiss.details++];
            m.predicted = predicted.ps;
            m.server = *base;
            m.cmd = cg_predicted[slot].cmd;
            m.d = d;
        }
    }
    if (predicted.firstSet) {
        const float first = Distance(predicted.firstOrigin, base->origin);
        cg_vehicleMiss.firstChecked++;
        cg_vehicleMiss.firstTicks += (commandTime - predicted.firstFrom) / TICK_MSEC;
        if (first > 0.0f) {
            cg_vehicleMiss.firstOrigin++;
            cg_vehicleMiss.firstOriginSum += first;
            cg_vehicleMiss.firstOriginMax = std::max(cg_vehicleMiss.firstOriginMax, first);
            if (cg_vehicleMiss.ticks < VEHICLE_MISS_TICKS) {
                auto& t = cg_vehicleMiss.tick[cg_vehicleMiss.ticks++];
                t.time = commandTime;
                t.from = predicted.firstFrom;
                t.first = first;
                t.last = d;
                t.speed = base->speed;
                t.predictedSpeed = predicted.ps.speed;
                t.cmd = cg_predicted[slot].cmd;
                t.eFlags = base->eFlags;
                t.predictedEFlags = predicted.ps.eFlags;
            }
        }
    }
    float orient = 0.0f;
    for (int k = 0; k < 3; k++) {
        orient = std::max(orient, fabsf(AngleSubtract(predicted.ps.vehOrientation[k], base->vehOrientation[k])));
    }
    if (orient > 0.0f) {
        cg_vehicleMiss.orient++;
        cg_vehicleMiss.orientMax = std::max(cg_vehicleMiss.orientMax, orient);
    }
}

static void CG_PredictMissLine(fileHandle_t f, const char* line)
{
    trap->FS_Write(line, strlen(line), f);
}

static void CG_WritePredictMiss(fileHandle_t f)
{
    char line[1024];
    size_t i;
    int n;

    Q_FormatTo(line, "predictmiss: {} ticks compared, {} with a difference in a field the server sets\n", cg_predictMiss.checked, cg_predictMiss.differing);
    CG_PredictMissLine(f, line);
    for (predictMissKind_t cause = predictMissKind_t::MISS_TELEPORT; cause < predictMissKind_t::MISS_ANIM; cause++) {
        Q_FormatTo(line, "predictmiss: position, {}: {} ticks, mean {:.2f} units, max {:.2f}\n", cg_predictMissKinds[cause], cg_predictMiss.origin[cause],
                   cg_predictMiss.origin[cause] ? cg_predictMiss.originSum[cause] / cg_predictMiss.origin[cause] : 0.0f, cg_predictMiss.originMax[cause]);
        CG_PredictMissLine(f, line);
    }
    Q_FormatTo(line, "predictmiss: an animation only: {} ticks\n", cg_predictMiss.animOnly);
    CG_PredictMissLine(f, line);
    Q_FormatTo(line, "predictmiss: {} frames predicted from a snapshot ahead of the drawn ones\n", cg_predictMiss.ahead);
    CG_PredictMissLine(f, line);
    Q_FormatTo(line, "predictmiss: in a saber lock: {} ticks, {} with the position or an animation that differs\n", cg_predictMiss.lockTicks,
               cg_predictMiss.lockMisses);
    CG_PredictMissLine(f, line);
    Q_FormatTo(line, "predictmiss: the first prediction of each tick: {} ticks compared, {:.2f} ticks from its snapshot on average\n",
               cg_predictMiss.firstChecked, cg_predictMiss.firstChecked ? (float)cg_predictMiss.firstTicks / cg_predictMiss.firstChecked : 0.0f);
    CG_PredictMissLine(f, line);
    for (predictMissKind_t cause = predictMissKind_t::MISS_TELEPORT; cause < predictMissKind_t::MISS_ANIM; cause++) {
        Q_FormatTo(line, "predictmiss: first prediction, position, {}: {} ticks, mean {:.2f} units, max {:.2f}\n", cg_predictMissKinds[cause],
                   cg_predictMiss.firstOrigin[cause],
                   cg_predictMiss.firstOrigin[cause] ? cg_predictMiss.firstOriginSum[cause] / cg_predictMiss.firstOrigin[cause] : 0.0f,
                   cg_predictMiss.firstOriginMax[cause]);
        CG_PredictMissLine(f, line);
    }
    if (cg_predictMiss.shadowChecked) { // TMP33
        Q_FormatTo(line,
                   "predictmiss: shadow prediction (the candidate rules): {} ticks compared; another animation than the server's: {} ticks, "
                   "the shadow {}\n",
                   cg_predictMiss.shadowChecked, cg_predictMiss.mainAnims, cg_predictMiss.shadowAnims);
        CG_PredictMissLine(f, line);
        Q_FormatTo(line,
                   "predictmiss: the view's yaw off: {} ticks, the shadow {}; standing on a mover: {} ticks, the position off: last {}, first {}, "
                   "the shadow's last {}, first {}\n",
                   cg_predictMiss.mainViews, cg_predictMiss.shadowViews, cg_predictMiss.moverTicks, cg_predictMiss.moverLast, cg_predictMiss.moverFirst,
                   cg_predictMiss.shadowMoverLast, cg_predictMiss.shadowMoverFirst);
        CG_PredictMissLine(f, line);
        Q_FormatTo(line, "predictmiss: in a private duel's countdown: {} ticks, the position off: {}, the shadow {}\n", cg_predictMiss.duelTicks,
                   cg_predictMiss.duelLast, cg_predictMiss.shadowDuelLast);
        CG_PredictMissLine(f, line);
        for (predictMissKind_t cause = predictMissKind_t::MISS_TELEPORT; cause < predictMissKind_t::MISS_ANIM; cause++) {
            Q_FormatTo(line, "predictmiss: shadow, position, {}: last {} ticks, mean {:.2f}, max {:.2f}; first {} ticks, mean {:.2f}, max {:.2f}\n",
                       cg_predictMissKinds[cause], cg_predictMiss.shadowLast[cause],
                       cg_predictMiss.shadowLast[cause] ? cg_predictMiss.shadowLastSum[cause] / cg_predictMiss.shadowLast[cause] : 0.0f,
                       cg_predictMiss.shadowLastMax[cause], cg_predictMiss.shadowFirst[cause],
                       cg_predictMiss.shadowFirst[cause] ? cg_predictMiss.shadowFirstSum[cause] / cg_predictMiss.shadowFirst[cause] : 0.0f,
                       cg_predictMiss.shadowFirstMax[cause]);
            CG_PredictMissLine(f, line);
        }
    }
    // per word: offset, ticks, last predicted and server values
    for (i = 0; i < PS_WORDS; i++) {
        if (cg_predictMiss.count[i]) {
            float fp, fs;

            memcpy(&fp, &cg_predictMiss.predicted[i], 4);
            memcpy(&fs, &cg_predictMiss.server[i], 4);
            Q_FormatTo(line, "field {:4} {:6}  {} ({:g})  {} ({:g}){}\n", (int)(i * 4), cg_predictMiss.count[i], cg_predictMiss.predicted[i], fp,
                       cg_predictMiss.server[i], fs, cg_predictMiss.set[i] ? "" : "  never set by the server");
            CG_PredictMissLine(f, line);
        }
    }
    for (n = 0; n < cg_predictMiss.details; n++) {
        const predictMissDetail_t* m = &cg_predictMissDetails[n];
        int a[PS_WORDS], b[PS_WORDS];

        Q_FormatTo(line,
                   "miss {}: tick {}, {}, {:.2f} units ({:.2f} {:.2f} {:.2f}); command {} {} {} buttons {:x}; touched {}: {} {} {} {}; nearest player {} at "
                   "{:.1f} units, speed {:.0f}\n",
                   n, m->server.commandTime, cg_predictMissKinds[m->kind], m->d, m->predicted.origin[0] - m->server.origin[0],
                   m->predicted.origin[1] - m->server.origin[1], m->predicted.origin[2] - m->server.origin[2], m->cmd.forwardmove, m->cmd.rightmove,
                   m->cmd.upmove, m->cmd.buttons, m->numTouch, m->numTouch > 0 ? m->touch[0] : -1, m->numTouch > 1 ? m->touch[1] : -1,
                   m->numTouch > 2 ? m->touch[2] : -1, m->numTouch > 3 ? m->touch[3] : -1, m->nearest, m->nearest < 0 ? 0.0f : m->nearestDist,
                   m->nearest < 0 ? 0.0f : m->nearestSpeed);
        CG_PredictMissLine(f, line);
        if (m->haveStart) {
            Q_FormatTo(line,
                       "  start: {} ticks before; origin {:.2f} {:.2f} {:.2f} velocity {:.2f} {:.2f} {:.2f} ground {} pm_flags {:x} pm_time {} pm_type {} legs "
                       "{} torso {} weaponTime {} saberMove {}\n",
                       (m->server.commandTime - m->start.commandTime) / TICK_MSEC, m->start.origin[0], m->start.origin[1], m->start.origin[2],
                       m->start.velocity[0], m->start.velocity[1], m->start.velocity[2], m->start.groundEntityNum, m->start.pm_flags, m->start.pm_time,
                       m->start.pm_type, m->start.legsAnim, m->start.torsoAnim, m->start.weaponTime, m->start.saberMove);
        }
        else {
            Q_FormatTo(line, "  start: not held\n");
        }
        CG_PredictMissLine(f, line);
        memcpy(a, &m->predicted, sizeof(a));
        memcpy(b, &m->server, sizeof(b));
        for (i = 0; i < PS_WORDS; i++) {
            if (!CG_PredictMissWordsEqual(i, a[i], b[i]) && CG_PredictMissWordCounts(i)) {
                float fp, fs;

                memcpy(&fp, &a[i], 4);
                memcpy(&fs, &b[i], 4);
                Q_FormatTo(line, "  diff {:4}  {} ({:g})  {} ({:g})\n", (int)(i * 4), a[i], fp, b[i], fs);
                CG_PredictMissLine(f, line);
            }
        }
    }
    if (!cg_vehicleMiss.checked) {
        return;
    }
    Q_FormatTo(line, "vehicle: {} ticks compared, {} with a difference in a field the server sets, {} with the vehicle at another command time\n",
               cg_vehicleMiss.checked, cg_vehicleMiss.differing, cg_vehicleMiss.otherTime);
    CG_PredictMissLine(f, line);
    Q_FormatTo(line, "vehicle: position: {} ticks, mean {:.2f} units, max {:.2f}; orientation: {} ticks, max {:.3f} degrees\n", cg_vehicleMiss.origin,
               cg_vehicleMiss.origin ? cg_vehicleMiss.originSum / cg_vehicleMiss.origin : 0.0f, cg_vehicleMiss.originMax, cg_vehicleMiss.orient,
               cg_vehicleMiss.orientMax);
    CG_PredictMissLine(f, line);
    Q_FormatTo(line,
               "vehicle: the first prediction of each tick: {} ticks compared, {:.2f} ticks from its snapshot on average; position: {} ticks, mean {:.2f} "
               "units, max {:.2f}\n",
               cg_vehicleMiss.firstChecked, cg_vehicleMiss.firstChecked ? (float)cg_vehicleMiss.firstTicks / cg_vehicleMiss.firstChecked : 0.0f,
               cg_vehicleMiss.firstOrigin, cg_vehicleMiss.firstOrigin ? cg_vehicleMiss.firstOriginSum / cg_vehicleMiss.firstOrigin : 0.0f,
               cg_vehicleMiss.firstOriginMax);
    CG_PredictMissLine(f, line);
    for (i = 0; i < PS_WORDS; i++) {
        if (cg_vehicleMiss.count[i]) {
            float fp, fs;

            memcpy(&fp, &cg_vehicleMiss.predicted[i], 4);
            memcpy(&fs, &cg_vehicleMiss.server[i], 4);
            Q_FormatTo(line, "vehicle field {:4} {:6}  {} ({:g})  {} ({:g}){}\n", (int)(i * 4), cg_vehicleMiss.count[i], cg_vehicleMiss.predicted[i], fp,
                       cg_vehicleMiss.server[i], fs, cg_vehicleMiss.set[i] ? "" : "  never set by the server");
            CG_PredictMissLine(f, line);
        }
    }
    for (n = 0; n < cg_vehicleMiss.ticks; n++) { // tick, from, first and last distance, the server's and the predicted speed, the command, eFlags
        const auto& t = cg_vehicleMiss.tick[n];
        Q_FormatTo(line, "vtick {} {} {:.2f} {:.2f} {:.1f} {:.1f} {} {} {} {:x} {:x} {:x}\n", t.time, t.from, t.first, t.last, t.speed, t.predictedSpeed,
                   t.cmd.forwardmove, t.cmd.rightmove, t.cmd.upmove, t.cmd.buttons, t.eFlags, t.predictedEFlags);
        CG_PredictMissLine(f, line);
    }
    for (n = 0; n < cg_vehicleMiss.details; n++) {
        const auto& m = cg_vehicleMiss.detail[n];
        int a[PS_WORDS], b[PS_WORDS];

        Q_FormatTo(line, "vehicle miss {}: tick {}, {:.2f} units ({:.2f} {:.2f} {:.2f}); command {} {} {} buttons {:x}; speed {:.1f} server {:.1f}\n", n,
                   m.server.commandTime, m.d, m.predicted.origin[0] - m.server.origin[0], m.predicted.origin[1] - m.server.origin[1],
                   m.predicted.origin[2] - m.server.origin[2], m.cmd.forwardmove, m.cmd.rightmove, m.cmd.upmove, m.cmd.buttons, m.predicted.speed,
                   m.server.speed);
        CG_PredictMissLine(f, line);
        memcpy(a, &m.predicted, sizeof(a));
        memcpy(b, &m.server, sizeof(b));
        for (i = 0; i < PS_WORDS; i++) {
            if (!CG_PredictMissWordsEqual(i, a[i], b[i]) && cg_vehicleMiss.set[i]) {
                float fp, fs;

                memcpy(&fp, &a[i], 4);
                memcpy(&fs, &b[i], 4);
                Q_FormatTo(line, "  vdiff {:4}  {} ({:g})  {} ({:g})\n", (int)(i * 4), a[i], fp, b[i], fs);
                CG_PredictMissLine(f, line);
            }
        }
    }
}

void CG_PredictMiss_f(void)
{
    if (!cg_predictMiss.on) {
        Q_Println("predictmiss: counting from now; call it again to write predictmiss.txt");
    }
    else {
        fileHandle_t f;

        Q_Println("predictmiss: {} ticks compared, {} with a difference in a field the server sets", cg_predictMiss.checked, cg_predictMiss.differing);
        for (predictMissKind_t cause = predictMissKind_t::MISS_TELEPORT; cause < predictMissKind_t::MISS_ANIM; cause++) {
            Q_Println("predictmiss: position, {}: {} ticks, mean {:.2f} units, max {:.2f}", cg_predictMissKinds[cause], cg_predictMiss.origin[cause],
                      cg_predictMiss.origin[cause] ? cg_predictMiss.originSum[cause] / cg_predictMiss.origin[cause] : 0.0f, cg_predictMiss.originMax[cause]);
        }
        Q_Println("predictmiss: an animation only: {} ticks", cg_predictMiss.animOnly);
        Q_Println("predictmiss: {} frames predicted from a snapshot ahead of the drawn ones", cg_predictMiss.ahead);
        trap->FS_Open("predictmiss.txt", &f, fsMode_t::FS_WRITE);
        if (f) {
            CG_WritePredictMiss(f);
            trap->FS_Close(f);
            Q_Println("predictmiss: {} misses in full, written to predictmiss.txt in the game folder of the home path", cg_predictMiss.details);
        }
        else {
            Q_Println("predictmiss: could not write predictmiss.txt");
        }
    }
    memset(&cg_predictMiss, 0, sizeof(cg_predictMiss));
    memset(&cg_vehicleMiss, 0, sizeof(cg_vehicleMiss));
    cg_predictMiss.on = true;
}

static void CG_BaseMoverMove(int ground, int fromTime, int toTime, vec3_t origin); // below

// The commands are made one tick ahead (CL_CreateNewCommands), so the
// tick in progress is already predicted. The local player is drawn between the last two ticks at the command clock's
// time (the engine's clock the commands are made on, ahead of the server's; cg.cmdTime), its
// position and velocity interpolated and its discrete state (animations, flags, events) the newest tick's, with the view
// angles of now (the engine's command of the frame). Nothing is guessed: every state is a full tick of 10 ms, as the server
// computes it (a partial step of the movement between two ticks gives other collisions, landings and random decisions
// than the tick that follows: the player shakes against walls, animations flicker). Not interpolated across a
// teleport or a respawn; a pilot is drawn at the newest tick.
static void CG_InterpolateTicks(playerState_t* out, int current)
{
    const playerState_t* prev = CG_PredictedAt(out->commandTime - TICK_MSEC);
    usercmd_t now;
    int i;

    // the engine's command of the frame: the view angles of now, and the command clock as its time
    const bool haveNow = trap->GetUserCmd(current + 1, &now);

    if (haveNow) {
        cg.cmdTime = now.serverTime;
    }
    if (prev && !CG_Piloting(out->m_iVehicleNum) && cg.cmdTime >= prev->commandTime && cg.cmdTime < out->commandTime &&
        !Any((prev->eFlags ^ out->eFlags) & entityFlags_t::EF_TELEPORT_BIT) &&
        prev->persistant[persEnum_t::PERS_SPAWN_COUNT] == out->persistant[persEnum_t::PERS_SPAWN_COUNT]) {
        const float f = (float)(cg.cmdTime - prev->commandTime) / TICK_MSEC;
        // each tick's state is carried by the movers to its own tick (CG_PredictMoverTick): the earlier is brought to
        // the newer's before the two are interpolated, else a rider would step back by a mover's move
        vec3_t from;
        VectorCopy(prev->origin, from);
        if (prev->groundEntityNum == out->groundEntityNum) {
            CG_BaseMoverMove(out->groundEntityNum, prev->commandTime, out->commandTime, from);
        }

        for (i = 0; i < 3; i++) {
            out->origin[i] = from[i] + f * (out->origin[i] - from[i]);
            out->velocity[i] = prev->velocity[i] + f * (out->velocity[i] - prev->velocity[i]);
        }
    }
    if (haveNow) {
        // the view angles of the frame, except on an axis the movement set in the newest tick (a wall run, a lunge, a jump
        // or back attack, a saber lock, the pitch limit: its delta_angles changed), which stays as the tick left it; else
        // the view would follow the mouse until the next tick and step back there
        // shortcut: a view held while the mouse is still is not seen as held, so the first tick of a mouse movement shows;
        // a flag set by PM_SetPMViewAngle and kept with each predicted state would close it
        vec3_t held;
        int delta[3];

        VectorCopy(out->viewangles, held);
        for (i = 0; i < 3; i++) {
            delta[i] = out->delta_angles[i];
        }
        PM_UpdateViewAngles(out, &now);
        for (i = 0; prev && i < 3; i++) {
            // on 16 bits: a snapshot's value is the server's truncated to them
            if ((short)delta[i] != (short)prev->delta_angles[i]) {
                out->viewangles[i] = held[i];
            }
        }
    }
}

// After the command of a tick that is a 20 Hz instant, the movers moved to it and the player (or its vehicle) standing on
// one carried by its move, as the server's G_RunFrame moves them after the players' commands of that tick (G_MoverPush):
// a predicted state of a tick is then where the server's state of that tick is, its movers at cg.physicsTime
// A mover's move between two times by its trajectory in the snapshot the prediction starts from (the one the prediction
// clips), added to origin; nothing if ground is not a mover
static void CG_BaseMoverMove(int ground, int fromTime, int toTime, vec3_t origin)
{
    if (ground <= 0 || ground >= ENTITYNUM_MAX_NORMAL) {
        return;
    }
    const entityState_t* es = CG_BaseState(ground);
    if (!es) {
        es = &cg_entities[ground].currentState;
    }
    if (es->eType == entityType_t::ET_MOVER) {
        vec3_t from, to;
        BG_EvaluateTrajectory(&es->pos, fromTime, from);
        BG_EvaluateTrajectory(&es->pos, toTime, to);
        for (int i = 0; i < 3; i++) {
            origin[i] += to[i] - from[i];
        }
    }
}

static void CG_PredictMoverTick(playerState_t* ps, int commandTime)
{
    if (commandTime != cg.physicsTime) {
        CG_BaseMoverMove(ps->groundEntityNum, cg.physicsTime, commandTime, ps->origin);
        cg.physicsTime = commandTime;
    }
}

// A predicted position standing on a mover, its movers at cg.physicsTime by the trajectories of the snapshot the
// prediction starts from, moved to where the frame draws that mover at toTime (its drawn state's trajectory), so that the
// player rides the mover as it is drawn
static void CG_PredictedToDrawn(const vec3_t in, int ground, int toTime, vec3_t out)
{
    VectorCopy(in, out);
    if (PS_Team(cg.predictedPlayerState) == team_t::TEAM_SPECTATOR || ground <= 0 || ground >= ENTITYNUM_MAX_NORMAL) {
        return;
    }
    const centity_t* mover = &cg_entities[ground];
    if (mover->currentState.eType == entityType_t::ET_MOVER) {
        const entityState_t* es = CG_BaseState(ground);
        vec3_t simulated, drawn;
        BG_EvaluateTrajectory(es ? &es->pos : &mover->currentState.pos, cg.physicsTime, simulated);
        BG_EvaluateTrajectory(&mover->currentState.pos, toTime, drawn);
        for (int i = 0; i < 3; i++) {
            out[i] += drawn[i] - simulated[i];
        }
    }
}

// the pmove fields set before each command (cg_pmove.ps is the predicted player state)
static void CG_PreparePmove(centity_t* pEnt, clientInfo_t* ci)
{
    cg_pmove.animations = bgAllAnims[pEnt->localAnimIndex].anims;
    cg_pmove.gametype = cgs.gametype;

    cg_pmove.debugMelee = cgs.debugMelee;
    cg_pmove.stepSlideFix = cgs.stepSlideFix;
    cg_pmove.noSpecMove = cgs.noSpecMove;

    cg_pmove.nonHumanoid = (pEnt->localAnimIndex > 0);

    // the view turned to the saber lock's opponent before the move as the server turns it (SetClientViewAngle: the view and
    // delta_angles, which the movement code's view update keeps) while the lock lasts past its logic clock, from the
    // player's place before the move and the opponent's in the snapshot the prediction starts from
    const int enemy = cg_pmove.ps->saberLockEnemy;
    if (cg_pmove.ps->saberLockTime > CG_LogicTime(cg_pmove.cmd.serverTime) && enemy >= 0 && enemy < MAX_GENTITIES && cg_sendBefore[enemy].set) {
        vec3_t lockDir, lockAng;
        VectorSubtract(cgSendPS[enemy]->origin, cg_pmove.ps->origin, lockDir);
        vectoangles(lockDir, lockAng);
        for (int i = 0; i < 3; i++) {
            cg_pmove.ps->delta_angles[i] = ANGLE2SHORT(lockAng[i]) - cg_pmove.cmd.angles[i];
        }
        VectorCopy(lockAng, cg_pmove.ps->viewangles);
    }

    // the saber styles by the server's rule, which it runs before each movement step
    BG_SaberStyleForSabers(cg_pmove.ps, ci->saber, ci->siegeIndex, cgs.gametype);

    // a private duel's countdown, as the server runs it before the move while the duel's start is not past its logic clock:
    // no move, no jump, the speed 0
    if (cg_pmove.ps->duelInProgress && cg_pmove.ps->duelTime >= CG_LogicTime(cg_pmove.cmd.serverTime)) {
        cg_pmove.ps->speed = 0;
        cg_pmove.ps->basespeed = 0;
        cg_pmove.cmd.forwardmove = 0;
        cg_pmove.cmd.rightmove = 0;
        cg_pmove.cmd.upmove = 0;
    }
}
pmove_t cg_vehPmove;
bool cg_vehPmoveSet = false;

void CG_PredictPlayerState(void)
{
    int cmdNum, current, i;
    int baseTime; // the command time of the snapshot's state the prediction starts from
    playerState_t oldPlayerState;
    playerState_t oldVehicleState = {0};
    bool moved;
    usercmd_t oldestCmd;
    usercmd_t latestCmd;
    centity_t* pEnt;
    clientInfo_t* ci;

    cg.hyperspace = false; // will be set if touching a trigger_teleport
    cg.cmdTime = cg.time;  // unless the player is predicted (CG_InterpolateTicks)

    // if this is the first frame we must guarantee
    // predictedPlayerState is valid even if there is some
    // other error condition
    if (!cg.validPPS) {
        cg.validPPS = true;
        cg.predictedPlayerState = cg.snap->ps;
        cg.predictedFullState = cg.snap->ps;
        if (CG_Piloting(cg.snap->ps.m_iVehicleNum)) {
            cg.predictedVehicleState = cg.snap->vps;
        }
    }

    // demo playback just copies the moves
    if (cg.demoPlayback || Any(cg.snap->ps.pm_flags & pmoveFlags_t::PMF_FOLLOW)) {
        CG_InterpolatePlayerState(false);
        if (CG_Piloting(cg.predictedPlayerState.m_iVehicleNum)) {
            CG_InterpolateVehiclePlayerState(false);
        }
        return;
    }

    // non-predicting local movement will grab the latest angles
    if (cg_noPredict.integer || CG_UsingEWeb()) {
        CG_InterpolatePlayerState(true);
        if (CG_Piloting(cg.predictedPlayerState.m_iVehicleNum)) {
            CG_InterpolateVehiclePlayerState(true);
        }
        return;
    }

    // prepare for pmove
    cg_pmove.ps = &cg.predictedPlayerState;
    cg_pmove.trace = CG_Trace;
    cg_pmove.pointcontents = CG_PointContents;

    pEnt = &cg_entities[cg.predictedPlayerState.clientNum];
    // rww - bgghoul2
    if (cg_pmove.ghoul2 != pEnt->ghoul2) // only update it if the g2 instance has changed
    {
        // as the server: none for a model that is not a humanoid (its feet not traced on a slope, ClientThink_real)
        if (cg.snap && pEnt->ghoul2 && pEnt->localAnimIndex <= 1 && !Any(cg.snap->ps.pm_flags & pmoveFlags_t::PMF_FOLLOW) &&
            PS_Team(cg.snap->ps) != team_t::TEAM_SPECTATOR) {
            cg_pmove.ghoul2 = pEnt->ghoul2;
            cg_pmove.g2Bolts_LFoot = trap->G2API_AddBolt(pEnt->ghoul2, 0, "*l_leg_foot");
            cg_pmove.g2Bolts_RFoot = trap->G2API_AddBolt(pEnt->ghoul2, 0, "*r_leg_foot");
        }
        else {
            cg_pmove.ghoul2 = nullptr;
        }
    }

    ci = &cgs.clientinfo[cg.predictedPlayerState.clientNum];

    // I'll just do this every frame in case the scale changes in realtime (don't need to update the g2 inst for that)
    VectorCopy(pEnt->modelScale, cg_pmove.modelScale);
    // rww end bgghoul2

    if (cg_pmove.ps->pm_type == pmtype_t::PM_DEAD) {
        cg_pmove.tracemask = MASK_PLAYERSOLID & ~contentsFlags_t::CONTENTS_BODY;
    }
    else {
        cg_pmove.tracemask = MASK_PLAYERSOLID;
    }
    if (PS_Team(cg.snap->ps) == team_t::TEAM_SPECTATOR || cg.snap->ps.pm_type == pmtype_t::PM_SPECTATOR) {
        cg_pmove.tracemask &= ~contentsFlags_t::CONTENTS_BODY; // spectators can fly through bodies
    }
    cg_pmove.noFootsteps = Any(cgs.dmflags & dmFlags_t::DF_NO_FOOTSTEPS);

    // save the state before the pmove so we can detect transitions
    oldPlayerState = cg.predictedPlayerState;
    if (CG_Piloting(cg.predictedPlayerState.m_iVehicleNum)) {
        oldVehicleState = cg.predictedVehicleState;
    }

    current = trap->GetCurrentCmdNumber();

    // if we don't have the commands right after the snapshot, we
    // can't accurately predict a current position, so just freeze at
    // the last good position we had
    cmdNum = current - CMD_BACKUP + 1;
    trap->GetUserCmd(cmdNum, &oldestCmd);
    if (oldestCmd.serverTime > cg.snap->ps.commandTime && oldestCmd.serverTime < cg.time) { // special check for map_restart
        if (cg_showMiss.integer) {
            Q_Println("exceeded PACKET_BACKUP on commands");
        }
        return;
    }

    // get the latest command so we can know which commands are from previous map_restarts
    trap->GetUserCmd(current, &latestCmd);

    // get the most recent information we have, even if
    // the server time is beyond our current cg.time,
    // because predicted player positions are going to
    // be ahead of everything else anyway
    if (cg.nextSnap && !cg.nextFrameTeleport && !cg.thisFrameTeleport) {
        snapshot_t* ahead = CG_SnapshotAhead(cg.nextSnap);
        snapshot_t* base = ahead ? ahead : cg.nextSnap;

        if (ahead) {
            cg_predictMiss.ahead++;
        }
        base->ps.slopeRecalcTime = cg.predictedPlayerState.slopeRecalcTime; // this is the only value we want to maintain seperately on server/client
        cg.predictedPlayerState = base->ps;
        if (CG_Piloting(base->ps.m_iVehicleNum)) {
            cg.predictedVehicleState = base->vps;
            CG_PilotedVehicleAnimTimes(base);
        }
        cg.physicsTime = base->serverTime;
        CG_BuildPredictSolids(base);
    }
    else {
        cg.snap->ps.slopeRecalcTime = cg.predictedPlayerState.slopeRecalcTime; // this is the only value we want to maintain seperately on server/client
        cg.predictedPlayerState = cg.snap->ps;
        if (CG_Piloting(cg.snap->ps.m_iVehicleNum)) {
            cg.predictedVehicleState = cg.snap->vps;
            CG_PilotedVehicleAnimTimes(cg.snap);
        }
        cg.physicsTime = cg.snap->serverTime;
        CG_BuildPredictSolids(cg.snap);
    }
    CG_CheckPredictedAnims(&cg.predictedPlayerState);
    CG_CountPredictMiss(&cg.predictedPlayerState);
    if (CG_Piloting(cg.predictedPlayerState.m_iVehicleNum)) {
        CG_CountVehicleMiss(&cg.predictedVehicleState, cg.predictedPlayerState.commandTime);
    }
    CG_CarryUnsentFields(&cg.predictedPlayerState);
    CG_RecordPredicted(&cg.predictedPlayerState);
    baseTime = cg.predictedPlayerState.commandTime;
    const playerState_t shadowBase = cg.predictedPlayerState; // TMP33
    vehiclePose_t vehiclePose = {};                           // the piloted vehicle's skeleton for each predicted tick
    const int shadowPhysicsTime = cg.physicsTime;             // the movers of the snapshot the prediction starts from

    CG_FillSendStates();

    if (CG_Piloting(cg.predictedPlayerState.m_iVehicleNum)) {
        cg_entities[cg.predictedPlayerState.clientNum].playerState = &cg.predictedPlayerState;
        cg_entities[cg.predictedPlayerState.m_iVehicleNum].playerState = &cg.predictedVehicleState;

        // use the player command time, because we are running with the player cmds (this is even the case
        // on the server)
        cg.predictedVehicleState.commandTime = cg.predictedPlayerState.commandTime;
        if (cg_entities[cg.predictedPlayerState.m_iVehicleNum].m_pVehicle) {
            CG_PutBackVehicle(&cg_entities[cg.predictedPlayerState.m_iVehicleNum], cg.predictedPlayerState.commandTime);
        }
        const centity_t* vehCent = &cg_entities[cg.predictedPlayerState.m_iVehicleNum];
        vehiclePose = {};
        vehiclePose.played = vehCent->g2Anims;
        vehiclePose.legsTime = cg_vehicleBaseAnimTimes.legs; // not the drawing's, which the last prediction moved ahead
        vehiclePose.torsoTime = cg_vehicleBaseAnimTimes.torso;
        vehiclePose.speedTime = cg_vehicleBaseAnimTimes.speed;
        vehiclePose.lockTime = cg_vehicleBaseAnimTimes.lock;
    }

    // run cmds; one more turn after the newest command only checks the prediction error. The check compares the state
    // this frame computes for the last frame's newest tick with the last frame's; run before each command instead, it
    // would miss a frame that brings a snapshot without a new command (the commands are made per tick): its correction
    // would be neither printed by cg_showmiss nor smoothed (cg_errorDecay)
    moved = false;
    cg_clipPredicting = true; // the player's and the vehicle's movement against the prediction's world
    for (cmdNum = current - CMD_BACKUP + 1; cmdNum <= current + 1; cmdNum++) {
        if (cmdNum <= current) {
            // get the command
            trap->GetUserCmd(cmdNum, &cg_pmove.cmd);

            // don't do anything if the time is before the snapshot player time
            if (cg_pmove.cmd.serverTime <= cg.predictedPlayerState.commandTime) {
                continue;
            }

            // don't do anything if the command was from a previous map_restart
            if (cg_pmove.cmd.serverTime > latestCmd.serverTime) {
                continue;
            }
        }

        // check for a prediction error from last frame
        // on a lan, this will often be the exact value
        // from the snapshot, but on a wan we will have
        // to predict several commands to get to the point
        // we want to compare
        if (CG_Piloting(oldPlayerState.m_iVehicleNum) && cg.predictedVehicleState.commandTime == oldVehicleState.commandTime) {
            vec3_t delta;
            float len;

            if (cg.thisFrameTeleport) {
                // a teleport will not cause an error decay
                VectorClear(cg.predictedError);
                if (cg_showVehMiss.integer) {
                    Q_Println("VEH PredictionTeleport");
                }
                cg.thisFrameTeleport = false;
            }
            else {
                vec3_t adjusted;
                CG_PredictedToDrawn(cg.predictedVehicleState.origin, cg.predictedVehicleState.groundEntityNum, cg.oldTime, adjusted);

                if (cg_showVehMiss.integer) {
                    if (!VectorCompare(oldVehicleState.origin, adjusted)) {
                        Q_Println("VEH prediction error");
                    }
                }
                VectorSubtract(oldVehicleState.origin, adjusted, delta);
                len = VectorLength(delta);
                if (len > 0.1) {
                    if (cg_showVehMiss.integer) {
                        Q_Println("VEH Prediction miss: {:f}", len);
                    }
                    if (cg_errorDecay.integer) {
                        int t;
                        float f;

                        t = cg.time - cg.predictedErrorTime;
                        f = (cg_errorDecay.value - t) / cg_errorDecay.value;
                        if (f < 0) {
                            f = 0;
                        }
                        if (f > 0 && cg_showVehMiss.integer) {
                            Q_Println("VEH Double prediction decay: {:f}", f);
                        }
                        VectorScale(cg.predictedError, f, cg.predictedError);
                    }
                    else {
                        VectorClear(cg.predictedError);
                    }
                    VectorAdd(delta, cg.predictedError, cg.predictedError);
                    cg.predictedErrorTime = cg.oldTime;
                }
                //
                if (cg_showVehMiss.integer) {
                    if (!VectorCompare(oldVehicleState.vehOrientation, cg.predictedVehicleState.vehOrientation)) {
                        Q_Println("VEH orient prediction error");
                        Q_Println("VEH pitch prediction miss: {:f}",
                                  AngleSubtract(oldVehicleState.vehOrientation[0], cg.predictedVehicleState.vehOrientation[0]));
                        Q_Println("VEH yaw prediction miss: {:f}",
                                  AngleSubtract(oldVehicleState.vehOrientation[1], cg.predictedVehicleState.vehOrientation[1]));
                        Q_Println("VEH roll prediction miss: {:f}",
                                  AngleSubtract(oldVehicleState.vehOrientation[2], cg.predictedVehicleState.vehOrientation[2]));
                    }
                }
            }
        }
        else if (!oldPlayerState.m_iVehicleNum &&                                          // don't do pred err on ps while riding veh
                 cg.predictedPlayerState.commandTime == cg.predictedFullState.commandTime) // the last frame's full tick
        {
            vec3_t delta;
            float len;

            if (cg.thisFrameTeleport) {
                // a teleport will not cause an error decay
                VectorClear(cg.predictedError);
                if (cg_showMiss.integer) {
                    Q_Println("PredictionTeleport");
                }
                cg.thisFrameTeleport = false;
            }
            else {
                vec3_t adjusted;
                CG_PredictedToDrawn(cg.predictedPlayerState.origin, cg.predictedPlayerState.groundEntityNum, cg.oldTime, adjusted);

                if (cg_showMiss.integer) {
                    if (!VectorCompare(cg.predictedFullState.origin, adjusted)) {
                        Q_Println("prediction error");
                    }
                }
                VectorSubtract(cg.predictedFullState.origin, adjusted, delta);
                len = VectorLength(delta);
                if (len > 0.1) {
                    if (cg_showMiss.integer) {
                        Q_Println("Prediction miss: {:f}", len);
                    }
                    if (cg_errorDecay.integer) {
                        int t;
                        float f;

                        t = cg.time - cg.predictedErrorTime;
                        f = (cg_errorDecay.value - t) / cg_errorDecay.value;
                        if (f < 0) {
                            f = 0;
                        }
                        if (f > 0 && cg_showMiss.integer) {
                            Q_Println("Double prediction decay: {:f}", f);
                        }
                        VectorScale(cg.predictedError, f, cg.predictedError);
                    }
                    else {
                        VectorClear(cg.predictedError);
                    }
                    VectorAdd(delta, cg.predictedError, cg.predictedError);
                    cg.predictedErrorTime = cg.oldTime;
                }
            }
        }

        if (cmdNum > current) {
            break; // the turn of the check only
        }

        CG_PreparePmove(pEnt, ci);
        Pmove(&cg_pmove);
        VectorCopy(cg_pmove.mins, cg_predictedMins);
        VectorCopy(cg_pmove.maxs, cg_predictedMaxs);
        cg_predictedBoxSet = true;

        if (CG_Piloting(cg.predictedPlayerState.m_iVehicleNum) &&
            cg.predictedPlayerState.pm_type != pmtype_t::PM_INTERMISSION) { // we're riding a vehicle, let's predict it
            centity_t* veh = &cg_entities[cg.predictedPlayerState.m_iVehicleNum];

            if (veh->m_pVehicle) { // make sure pointer is set up to go to our predicted state
                veh->m_pVehicle->m_vOrientation = &cg.predictedVehicleState.vehOrientation[0];

                // keep this updated based on what the playerstate says
                veh->m_pVehicle->m_iRemovedSurfaces = cg.predictedVehicleState.vehSurfaces;

                trap->GetUserCmd(cmdNum, &veh->m_pVehicle->m_ucmd);

                if (Any(veh->m_pVehicle->m_ucmd.buttons & buttonFlags_t::BUTTON_TALK)) { // forced input if "chat bubble" is up
                    veh->m_pVehicle->m_ucmd.buttons = buttonFlags_t::BUTTON_TALK;
                    veh->m_pVehicle->m_ucmd.forwardmove = 0;
                    veh->m_pVehicle->m_ucmd.rightmove = 0;
                    veh->m_pVehicle->m_ucmd.upmove = 0;
                }
                cg_vehPmove.ps = &cg.predictedVehicleState;
                cg_vehPmove.animations = bgAllAnims[veh->localAnimIndex].anims;

                BG_VehicleMoveCmd(&cg_vehPmove.cmd, veh->m_pVehicle->m_ucmd, cg_pmove.cmd.buttons); // as the server's

                cg_vehPmove.gametype = cgs.gametype;
                cg_vehPmove.ghoul2 = veh->ghoul2;

                cg_vehPmove.nonHumanoid = (veh->localAnimIndex > 0);

                /*
                x = (veh->currentState.solid & 255);
                zd = (veh->currentState.solid & 255);
                zu = (veh->currentState.solid & 255) - 32;

                cg_vehPmove.mins[0] = cg_vehPmove.mins[1] = -x;
                cg_vehPmove.maxs[0] = cg_vehPmove.maxs[1] = x;
                cg_vehPmove.mins[2] = -zd;
                cg_vehPmove.maxs[2] = zu;
                */
                // the box s.solid carries, as the clipping decodes it (Raven's decoding read the height 15 bits up)
                DecodeSolidBox(veh->currentState.solid, cg_vehPmove.mins, cg_vehPmove.maxs);

                VectorCopy(veh->modelScale, cg_vehPmove.modelScale);

                if (!cg_vehPmoveSet) { // do all the one-time things
                    cg_vehPmove.trace = CG_Trace;
                    cg_vehPmove.pointcontents = CG_PointContents;
                    cg_vehPmove.tracemask = MASK_PLAYERSOLID;
                    cg_vehPmove.debugLevel = 0;
                    cg_vehPmove.g2Bolts_LFoot = -1;
                    cg_vehPmove.g2Bolts_RFoot = -1;

                    cg_vehPmove.baseEnt = (bgEntity_t*)cg_entities;
                    cg_vehPmove.entSize = sizeof(centity_t);

                    cg_vehPmoveSet = true;
                }

                cg_vehPmove.noFootsteps = Any(cgs.dmflags & dmFlags_t::DF_NO_FOOTSTEPS);

                cg_entities[cg.predictedPlayerState.clientNum].playerState = &cg.predictedPlayerState;
                veh->playerState = &cg.predictedVehicleState;

                // update boarding value sent from server. boarding is not predicted, but no big deal
                veh->m_pVehicle->m_iBoarding = cg.predictedVehicleState.vehBoarding;

                const animNumber_t legsBefore = cg.predictedVehicleState.legsAnim;
                const bool flipBefore = cg.predictedVehicleState.legsFlip;
                CG_PoseVehicleTick(veh, &vehiclePose, cg.predictedVehicleState);
                Pmove(&cg_vehPmove);
                if ((cg.predictedVehicleState.legsAnim != legsBefore || cg.predictedVehicleState.legsFlip != flipBefore)) {
                    veh->legsAnimTime = cg_vehPmove.cmd.serverTime; // the server starts it at this tick's pose
                    vehiclePose.legsTime = cg_vehPmove.cmd.serverTime;
                }
                CG_KeepVehicle(veh, cg.predictedPlayerState.commandTime);
                /*
                if ( !cg_paused.integer )
                {
                    Q_Println("{} - PITCH change {:4.2f}", cg.time, AngleSubtract(veh->m_pVehicle->m_vOrientation[0],veh->m_pVehicle->m_vPrevOrientation[0]));
                }
                */
                if (cg_showVehBounds.integer) {
                    vec3_t NPCDEBUG_RED = {1.0, 0.0, 0.0};
                    vec3_t absmin, absmax;
                    VectorAdd(cg_vehPmove.ps->origin, cg_vehPmove.mins, absmin);
                    VectorAdd(cg_vehPmove.ps->origin, cg_vehPmove.maxs, absmax);
                    CG_Cube(absmin, absmax, NPCDEBUG_RED, 0.25);
                }
            }
        }

        moved = true;

        // add push trigger movement effects
        CG_TouchTriggerPrediction();
        CG_PredictMoverTick(CG_Piloting(cg.predictedPlayerState.m_iVehicleNum) ? &cg.predictedVehicleState : &cg.predictedPlayerState, cg_pmove.cmd.serverTime);
        CG_RecordPredictedMove(&cg_pmove, baseTime);
        if (CG_Piloting(cg.predictedPlayerState.m_iVehicleNum)) {
            CG_RecordPredictedVehicle(&cg.predictedVehicleState, cg.predictedPlayerState.commandTime, baseTime);
        }

        // check for predictable events that changed from previous predictions
        // CG_CheckChangedPredictableEvents(&cg.predictedPlayerState);
    }
    cg_clipPredicting = false;
    if (vehiclePose.started) { // the skeleton as the prediction left it, for the frame's drawing
        cg_entities[cg.predictedPlayerState.m_iVehicleNum].g2Anims = vehiclePose.played;
    }

    // TMP33: the shadow prediction, the same commands from the same state with the candidate rules (not on a vehicle,
    // whose state the movement code keeps outside the player state)
    if (cg_predictShadow.integer && moved && !CG_Piloting(cg.predictedPlayerState.m_iVehicleNum) && !cg.predictedPlayerState.m_iVehicleNum) {
        const playerState_t mainState = cg.predictedPlayerState;
        const int mainPhysicsTime = cg.physicsTime;
        cg.predictedPlayerState = shadowBase;
        cg.physicsTime = shadowPhysicsTime;
        for (i = 0; i < MAX_GENTITIES; i++) {
            if (cg_sendBefore[i].set) {
                cg_sendAfter[i] = CG_SendState(cgSendPS[i]);
                CG_SetSendState(cgSendPS[i], cg_sendBefore[i]);
            }
        }
        cg_candidateRules = true;
        cg_clipPredicting = true;
        for (cmdNum = current - CMD_BACKUP + 1; cmdNum <= current; cmdNum++) {
            trap->GetUserCmd(cmdNum, &cg_pmove.cmd);
            if (cg_pmove.cmd.serverTime <= cg.predictedPlayerState.commandTime || cg_pmove.cmd.serverTime > latestCmd.serverTime) {
                continue;
            }
            CG_PreparePmove(pEnt, ci);
            Pmove(&cg_pmove);
            CG_TouchTriggerPrediction();
            CG_PredictMoverTick(&cg.predictedPlayerState, cg_pmove.cmd.serverTime);
            CG_RecordShadowMove(cg_pmove.ps, baseTime);
        }
        cg_clipPredicting = false;
        cg_candidateRules = false;
        cg.predictedPlayerState = mainState;
        cg.physicsTime = mainPhysicsTime;
        for (i = 0; i < MAX_GENTITIES; i++) {
            if (cg_sendBefore[i].set) {
                CG_SetSendState(cgSendPS[i], cg_sendAfter[i]);
            }
        }
    }

    // the newest tick is the full state (the next frame measures the prediction error against it); the local player is
    // drawn between the last two ticks
    cg.predictedFullState = cg.predictedPlayerState;
    CG_InterpolateTicks(&cg.predictedPlayerState, current);

    if (cg_showMiss.integer > 1) {
        Q_Print("[{} : {}] ", cg_pmove.cmd.serverTime, cg.time);
    }

    if (!moved) {
        // with the commands made one tick ahead, the server can run the newest before the next is made (a short round
        // trip): drawn from the snapshot, interpolated as above
        if (cg_showMiss.integer > 1) {
            Q_Println("not moved");
        }
        // the events and the changes of that snapshot are still played here: while the prediction is on, the snapshot's
        // transition leaves them to this function (CG_TransitionSnapshot), and the next frame would compare with a
        // state that already holds them (a jump or a saber ignition without its sound)
        CG_TransitionPlayerState(&cg.predictedPlayerState, &oldPlayerState);
        goto revertES;
    }

    if (CG_Piloting(cg.predictedPlayerState.m_iVehicleNum)) {
        CG_PredictedToDrawn(cg.predictedVehicleState.origin, cg.predictedVehicleState.groundEntityNum, cg.time, cg.predictedVehicleState.origin);
    }
    else {
        // adjust for the movement of the groundentity
        CG_PredictedToDrawn(cg.predictedPlayerState.origin, cg.predictedPlayerState.groundEntityNum, cg.time, cg.predictedPlayerState.origin);
        CG_PredictedToDrawn(cg.predictedFullState.origin, cg.predictedFullState.groundEntityNum, cg.time, cg.predictedFullState.origin);
    }

    if (cg_showMiss.integer) {
        if (cg.predictedPlayerState.eventSequence > oldPlayerState.eventSequence + MAX_PS_EVENTS) {
            Q_PrintlnWarning("dropped event");
        }
    }

    // fire events and other transition triggered things
    CG_TransitionPlayerState(&cg.predictedPlayerState, &oldPlayerState);
    CG_CheckShownFlicker(&cg.predictedPlayerState);

    if (cg_showMiss.integer) {
        if (cg.eventSequence > cg.predictedPlayerState.eventSequence) {
            Q_PrintlnWarning("double event");
            cg.eventSequence = cg.predictedPlayerState.eventSequence;
        }
    }

    if (cg.predictedPlayerState.m_iVehicleNum && !CG_Piloting(cg.predictedPlayerState.m_iVehicleNum)) { // a passenger on this vehicle, bolt them in
        centity_t* veh = &cg_entities[cg.predictedPlayerState.m_iVehicleNum];
        VectorCopy(veh->lerpAngles, cg.predictedPlayerState.viewangles);
        VectorCopy(veh->lerpOrigin, cg.predictedPlayerState.origin);
    }

revertES:
    if (CG_Piloting(cg.predictedPlayerState.m_iVehicleNum)) {
        centity_t* veh = &cg_entities[cg.predictedPlayerState.m_iVehicleNum];

        if (veh->m_pVehicle) {
            // switch ptr back for this ent in case we stop riding it
            veh->m_pVehicle->m_vOrientation = &cgSendPS[veh->currentState.number]->vehOrientation[0];
        }

        cg_entities[cg.predictedPlayerState.clientNum].playerState = cgSendPS[cg.predictedPlayerState.clientNum];
        veh->playerState = cgSendPS[veh->currentState.number];
    }

    // what the prediction changed in the other players and NPCs, into their drawn states
    for (i = 0; i < MAX_GENTITIES; i++) {
        if (cg_sendBefore[i].set && CG_SendStateChanged(cg_sendBefore[i], cgSendPS[i])) {
            ES_SetTorsoAnim(cg_entities[i].currentState, cgSendPS[i]->torsoAnim);
            ES_SetLegsAnim(cg_entities[i].currentState, cgSendPS[i]->legsAnim);
            cg_entities[i].currentState.legsFlip = cgSendPS[i]->legsFlip;
            cg_entities[i].currentState.torsoFlip = cgSendPS[i]->torsoFlip;
            cg_entities[i].currentState.forceFrame = cgSendPS[i]->saberLockFrame;
            cg_entities[i].currentState.saberMove = cgSendPS[i]->saberMove;
        }
    }
}
