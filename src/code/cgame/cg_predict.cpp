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

// cg_predict.cpp -- the single player's local player and the cgame's traces, the same in Jedi Academy and Jedi Outcast
// and compiled by each game module against its own headers (Jedi Outcast's from this tree, as its engine): the player
// drawn as the game holds it (the cgame and the game are one module, the server runs the frame's command before the frame
// is drawn), the traces against the entities by the server's rules. Each tree's own parts are small functions of the
// same name in its cgame: CG_AddPermanentSolids (cg_ents.cpp), CG_VehicleModifyUCmd (cg_view.cpp).

#include <cgame/cg_local.h>
#include <game/g_local.h>
#include <shared/qcommon/q_trace_merge.h>

#include <algorithm>

static int cg_numSolidEntities;
static centity_t* cg_solidEntities[MAX_ENTITIES_IN_SNAPSHOT];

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
    cg_numSolidEntities = 0;

    if (!cg.snap) {
        return;
    }

    for (int i = 0; i < cg.snap->numEntities; i++) {
        if (cg.snap->entities[i].number < ENTITYNUM_WORLD) {
            centity_t* cent = &cg_entities[cg.snap->entities[i].number];

            if (cent->gent != nullptr && cent->gent->s.solid) {
                cg_solidEntities[cg_numSolidEntities] = cent;
                cg_numSolidEntities++;
            }
        }
    }
    cg_numSolidEntities = CG_AddPermanentSolids(cg_solidEntities, cg_numSolidEntities);

    // in the order of their numbers, as the server tests them (SV_ClipMoveToEntities)
    std::sort(cg_solidEntities, cg_solidEntities + cg_numSolidEntities,
              [](const centity_t* a, const centity_t* b) { return a->currentState.number < b->currentState.number; });
}

/*
====================
CG_ClipMoveToEntities

The server's rules (SV_ClipMoveToEntities): the entities in the order of their
numbers, each tested as the server tests it from the game's entity the cgame shares
(its contents against the mask, a box's exact size and contents), merged by the rules
of q_trace_merge.h, the contents of what the box starts in added to startContents
====================
*/
static void CG_ClipMoveToEntities(const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, int skipNumber, contentsFlags_t mask, trace_t* tr,
                                  contentsFlags_t* startContents)
{
    trace_t trace;
    clipHandle_t cmodel;
    vec3_t bmins, bmaxs;
    vec3_t origin, angles;
    TraceMerge<trace_t> merge(*tr, *startContents, false);

    for (int i = 0; i < cg_numSolidEntities; i++) {
        centity_t* cent = cg_solidEntities[i];
        const entityState_t* ent = &cent->currentState;

        if (ent->number == skipNumber) {
            continue;
        }

        if (ent->eType == entityType_t::ET_PUSH_TRIGGER) {
            continue;
        }
        if (ent->eType == entityType_t::ET_TELEPORT_TRIGGER) {
            continue;
        }

        // if it doesn't have any brushes of a type we are looking for, ignore it: the game's entity, which the cgame
        // shares with the server, as the server tests it
        if (!Any(mask & cent->gent->contents)) {
            continue;
        }

        if (ent->solid == SOLID_BMODEL) {
            // special value for bmodel
            cmodel = cgi_CM_InlineModel(ent->modelindex);
            VectorCopy(cent->lerpAngles, angles);

            // Hmm... this would cause traces against brush movers to snap at 20fps (as with the third person camera)...
            // Let's use the lerpOrigin for now and see if it breaks anything...
            // EvaluateTrajectory( &cent->currentState.pos, cg.snap->serverTime, origin );
            VectorCopy(cent->lerpOrigin, origin);
        }
        else {
            // the game entity's box, exact, with its contents, where the entity is drawn
            VectorCopy(cent->gent->mins, bmins);
            VectorCopy(cent->gent->maxs, bmaxs);
            cmodel = cgi_CM_TempBoxModel(bmins, bmaxs, cent->gent->contents);
            VectorCopy(vec3_origin, angles);
            VectorCopy(cent->lerpOrigin, origin);
        }

        traceDetails_t details;
        cgi_CM_TransformedBoxTrace(&trace, start, end, mins, maxs, cmodel, mask, origin, angles, &details);
        // the trace names the entity only when its box is hit nearest or holds the start
        merge.Add(trace, details, ent->number);
    }

    // the entity the box starts deepest in named, when it starts in one
    merge.NameStartEntity();
}

/*
================
CG_Trace

The world, then the entities, as the server traces them (SV_Trace)
================
*/
void CG_Trace(trace_t* result, const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, const int skipNumber, const contentsFlags_t mask,
              const EG2_Collision eG2TraceType /*=EG2_Collision::G2_NOCOLLIDE*/)
{
    trace_t t;
    contentsFlags_t startContents = contentsFlags_t::CONTENTS_NONE;

    cgi_CM_BoxTrace(&t, start, end, mins, maxs, 0, mask, &startContents);
    t.entityNum = t.fraction != 1.0 ? ENTITYNUM_WORLD : ENTITYNUM_NONE;
    if (t.fraction == 0) {
        *result = t;
        return; // blocked immediately by the world
    }
    // check all other solid models
    CG_ClipMoveToEntities(start, mins, maxs, end, skipNumber, mask, &t, &startContents);

    // the contents of what is hit nearest, and of everything the box starts in
    t.contents |= startContents;
    *result = t;
}

/*
================
CG_PointContents

The server's (SV_PointContents): the world and every entity at its current place,
the boxes with their entities' contents
================
*/
contentsFlags_t CG_PointContents(const vec3_t point, int passEntityNum)
{
    return gi.pointcontents(point, passEntityNum);
}

void CG_SetClientViewAngles(vec3_t angles, bool overrideViewEnt)
{
    if (cg.snap->ps.viewEntity <= 0 || cg.snap->ps.viewEntity >= ENTITYNUM_WORLD || overrideViewEnt) { // don't clamp angles when looking through a viewEntity
        for (int i = 0; i < 3; i++) {
            cg.predicted_player_state.viewangles[i] = angles[i];
            cg.predicted_player_state.delta_angles[i] = 0;
            cg.snap->ps.viewangles[i] = angles[i];
            cg.snap->ps.delta_angles[i] = 0;
            g_entities[0].client->pers.cmd_angles[i] = ANGLE2SHORT(angles[i]);
        }
        cgi_SetUserCmdAngles(angles[PITCH], angles[YAW], angles[ROLL]);
    }
}

extern bool PM_AdjustAnglesToGripper(gentity_t* gent, usercmd_t* cmd);
extern bool PM_AdjustAnglesForSpinningFlip(gentity_t* ent, usercmd_t* ucmd, bool anglesOnly);
extern bool G_CheckClampUcmd(gentity_t* ent, usercmd_t* ucmd);
bool CG_CheckModifyUCmd(usercmd_t* cmd, vec3_t viewangles)
{
    bool overridAngles = false;
    if (cg.snap->ps.viewEntity > 0 && cg.snap->ps.viewEntity < ENTITYNUM_WORLD) { // controlling something else
        memset(cmd, 0, sizeof(usercmd_t));
        /*
        //to keep pointing in same dir, need to set cmd.angles
        cmd->angles[PITCH] = ANGLE2SHORT( cg.snap->ps.viewangles[PITCH] ) - cg.snap->ps.delta_angles[PITCH];
        cmd->angles[YAW] = ANGLE2SHORT( cg.snap->ps.viewangles[YAW] ) - cg.snap->ps.delta_angles[YAW];
        cmd->angles[ROLL] = 0;
        */
        VectorCopy(g_entities[0].pos4, viewangles);
        overridAngles = true;
        // CG_SetClientViewAngles( g_entities[cg.snap->ps.viewEntity].client->ps.viewangles, true );
    }
    else if (CG_VehicleModifyUCmd(cmd)) {
        overridAngles = true;
    }

    if (g_entities[0].inuse && g_entities[0].client) {
        if (!PM_AdjustAnglesToGripper(&g_entities[0], cmd)) {
            if (PM_AdjustAnglesForSpinningFlip(&g_entities[0], cmd, true)) {
                CG_SetClientViewAngles(g_entities[0].client->ps.viewangles, false);
                if (viewangles) {
                    VectorCopy(g_entities[0].client->ps.viewangles, viewangles);
                    overridAngles = true;
                }
            }
        }
        else {
            CG_SetClientViewAngles(g_entities[0].client->ps.viewangles, false);
            if (viewangles) {
                VectorCopy(g_entities[0].client->ps.viewangles, viewangles);
                overridAngles = true;
            }
        }
        if (G_CheckClampUcmd(&g_entities[0], cmd)) {
            CG_SetClientViewAngles(g_entities[0].client->ps.viewangles, false);
            if (viewangles) {
                VectorCopy(g_entities[0].client->ps.viewangles, viewangles);
                overridAngles = true;
            }
        }
    }
    return overridAngles;
}

bool CG_OnMovingPlat(playerState_t* ps)
{
    if (ps->groundEntityNum != ENTITYNUM_NONE) {
        entityState_t* es = &cg_entities[ps->groundEntityNum].currentState;
        if (es->eType == entityType_t::ET_MOVER) { // on a mover
            if (es->pos.trType != trType_t::TR_STATIONARY) {
                if (es->pos.trType != trType_t::TR_LINEAR_STOP && es->pos.trType != trType_t::TR_NONLINEAR_STOP) { // a constant mover
                    if (!VectorCompare(vec3_origin, es->pos.trDelta)) {                                            // is moving
                        return true;
                    }
                }
                else {                                                   // a linear-stop mover
                    if (es->pos.trTime + es->pos.trDuration > cg.time) { // still moving
                        return true;
                    }
                }
            }
        }
    }
    return false;
}

// the time an animation set now starts at: the player's newest command's, which its state is at and which the frame
// draws it at (CL_Frame); the others' the last frame's
int CG_AnimationStartTime(const gentity_t* gent)
{
    if (gent->s.number == 0 && gent->client && gent->client->usercmd.serverTime) {
        return gent->client->usercmd.serverTime;
    }
    return cg.time ? cg.time : level.time;
}

/*
=================
CG_PredictPlayerState

Generates cg.predicted_player_state for the current cg.time: the local player as the
game holds it, which the cgame shares, after the newest command the server ran (the
frame's own, made at cg.time and run before the frame is drawn: CL_Frame), with the
view angles of the newest command. Its events and view changes are issued as the
game makes them, at each frame, not when a snapshot comes.
=================
*/
void CG_PredictPlayerState(void)
{
    static playerState_t lastGameState; // the game's state at the last frame, for the transitions
    const gentity_t* const player = &g_entities[0];
    playerState_t* const out = &cg.predicted_player_state;

    if (!player->inuse || !player->client) { // not in the game yet: the snapshot's
        *out = cg.snap->ps;
        return;
    }
    *out = player->client->ps;

    // the view angles of the newest command
    usercmd_t cmd;
    cgi_GetUserCmd(cgi_GetCurrentCmdNumber(), &cmd);
    if (!CG_CheckModifyUCmd(&cmd, out->viewangles)) {
        // nullptr so that it doesn't execute a block of code that must be run from game
        PM_UpdateViewAngles(out, &cmd, nullptr);
    }

    // on a moving mover, which the server moves at its ticks and carries the player with (G_MoverPush) while the mover
    // is drawn at cg.time from its trajectory (CG_CalcEntityLerpPositions): moved as far as the drawn mover is from the
    // server's, so that the player stays where it stands on the drawn mover
    if (out->groundEntityNum > 0 && out->groundEntityNum < ENTITYNUM_WORLD) {
        const gentity_t* const mover = &g_entities[out->groundEntityNum];
        if (mover->inuse && mover->s.eType == entityType_t::ET_MOVER && !Any(mover->s.eFlags & entityFlags_t::EF_BLOCKED_MOVER) &&
            mover->s.pos.trType != trType_t::TR_STATIONARY) {
            vec3_t server, drawn;
            EvaluateTrajectory(&mover->s.pos, level.time, server);
            EvaluateTrajectory(&mover->s.pos, cg.time, drawn);
            for (int i = 0; i < 3; i++) {
                out->origin[i] += drawn[i] - server[i];
            }
        }
    }

    // carried by a vehicle it rides or a monster that holds it (the game's own part, CG_PlayerCarrierOffset), which the
    // server moves at its ticks and the frame draws between two snapshots: moved as far as the drawn carrier is from the
    // server's, so that the view stays on the carrier as the frame draws it, the body drawn at its drawn bolt
    vec3_t carried;
    if (CG_PlayerCarrierOffset(carried)) {
        VectorAdd(out->origin, carried, out->origin);
    }

    // fire events and other transition triggered things, from the game's state at the last frame
    playerState_t gameState = player->client->ps;
    if (cg.validPPS) {
        CG_TransitionPlayerState(&gameState, &lastGameState);
    }
    cg.validPPS = true;
    lastGameState = gameState;
}
