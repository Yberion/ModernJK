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

// cg_snapshot.cpp -- things that happen on snapshot transition,
// not necessarily every single rendered frame

#include "cg_local.h"

/*
==================
CG_ResetEntity
==================
*/
static void CG_ResetEntity(centity_t* cent)
{
    // if the previous snapshot this entity was updated in is at least
    // an event window back in time then we can reset the previous event
    if (cent->snapShotTime < cg.time - EVENT_VALID_MSEC) {
        cent->previousEvent = 0;
    }

    cent->trailTime = cg.snap->serverTime;

    VectorCopy(cent->currentState.origin, cent->lerpOrigin);
    VectorCopy(cent->currentState.angles, cent->lerpAngles);
    cent->modelAnglesDrawn = false; // not drawn since it came back

    if (Any(cent->currentState.eFlags & entityFlags_t::EF_G2ANIMATING)) { // reset the animation state
        cent->pe.torso.animationNumber = -1;
        cent->pe.legs.animationNumber = -1;
    }

#if 0
	if (cent->isRagging && Any(cent->currentState.eFlags & entityFlags_t::EF_DEAD))
	{
		VectorAdd(cent->lerpOrigin, cent->lerpOriginOffset, cent->lerpOrigin);
	}
#endif

    if (cent->currentState.eType == entityType_t::ET_PLAYER || cent->currentState.eType == entityType_t::ET_NPC) {
        CG_ResetPlayerEntity(cent);
    }
}

/*
===============
CG_TransitionEntity

cent->nextState is moved to cent->currentState and events are fired
===============
*/
static void CG_TransitionEntity(centity_t* cent)
{
    const entityState_t& from = cent->currentState;
    const entityState_t& to = cent->nextState;
    // the piloted vehicle's changes are dated by its prediction (CG_PilotedVehicleAnimTimes): its drawn state is predicted;
    // in a demo, following a player or without the prediction (cg_noPredict) by the snapshots, as the others'
    const bool predicting = !cg.demoPlayback && !Any(cg.snap->ps.pm_flags & pmoveFlags_t::PMF_FOLLOW) && !cg_noPredict.integer;
    const bool piloted = predicting && cent->currentState.number == cg.predictedPlayerState.m_iVehicleNum && to.owner == cg.predictedPlayerState.clientNum;
    if (!piloted && (!cent->interpolate || to.legsAnim != from.legsAnim || to.legsFlip != from.legsFlip)) {
        cent->legsAnimTime = cg.snap->serverTime;
    }
    if (!piloted && (!cent->interpolate || to.torsoAnim != from.torsoAnim || to.torsoFlip != from.torsoFlip)) {
        cent->torsoAnimTime = cg.snap->serverTime;
    }
    if (!piloted && (!cent->interpolate || to.forcePowersActive != from.forcePowersActive || to.fireflag != from.fireflag || to.weapon != from.weapon ||
                     to.brokenLimbs != from.brokenLimbs)) {
        cent->animSpeedTime = cg.snap->serverTime;
    }
    if (!piloted && (!cent->interpolate || to.forceFrame != from.forceFrame)) {
        cent->forceFrameTime = cg.snap->serverTime;
    }
    if (!piloted && !cent->interpolate) {
        cent->animTimesSet = true;
    }
    if (cent->nextSwing.swung && cent->nextSwing.time == cg.snap->serverTime) { // swung when the snapshot came (CG_SetNextSnap)
        cent->swing = cent->nextSwing;
    }
    cent->currentState = cent->nextState;
    cent->currentValid = true;

    // reset if the entity wasn't in the last frame or was teleported
    if (!cent->interpolate) {
        CG_ResetEntity(cent);
    }

    // clear the next state.  if will be set by the next CG_SetNextSnap
    cent->interpolate = false;

    // check for events
    CG_CheckEvents(cent);
}

/*
==================
CG_SetInitialSnapshot

This will only happen on the very first snapshot, or
on tourney restarts.  All other times will use
CG_TransitionSnapshot instead.

FIXME: Also called by map_restart?
==================
*/
void CG_SetInitialSnapshot(snapshot_t* snap)
{
    int i;
    centity_t* cent;
    entityState_t* state;

    cg.snap = snap;

    if ((cg_entities[snap->ps.clientNum].ghoul2 == nullptr) && trap->G2_HaveWeGhoul2Models(cgs.clientinfo[snap->ps.clientNum].ghoul2Model)) {
        trap->G2API_DuplicateGhoul2Instance(cgs.clientinfo[snap->ps.clientNum].ghoul2Model, &cg_entities[snap->ps.clientNum].ghoul2);
        CG_CopyG2WeaponInstance(&cg_entities[snap->ps.clientNum], FIRST_WEAPON, cg_entities[snap->ps.clientNum].ghoul2);

        if (trap->G2API_AddBolt(cg_entities[snap->ps.clientNum].ghoul2, 0, "face") == -1) { // check now to see if we have this bone for setting anims and such
            cg_entities[snap->ps.clientNum].noFace = true;
        }
    }
    BG_PlayerStateToEntityState(&snap->ps, &cg_entities[snap->ps.clientNum].currentState, false);

    // sort out solid entities
    CG_BuildSolidList();

    CG_ExecuteNewServerCommands(snap->serverCommandSequence);

    // set our local weapon selection pointer to
    // what the server has indicated the current weapon is
    CG_Respawn();

    for (i = 0; i < cg.snap->numEntities; i++) {
        state = &cg.snap->entities[i];
        cent = &cg_entities[state->number];

        memcpy(&cent->currentState, state, sizeof(entityState_t));
        // cent->currentState = *state;
        cent->extrapNewest = {};
        CG_ReceivePlayerState(cent, &cent->currentState, snap->serverTime);
        cent->interpolate = false;
        cent->currentValid = true;
        cent->legsAnimTime = cent->torsoAnimTime = cent->animSpeedTime = cent->forceFrameTime = snap->serverTime;
        cent->animTimesSet = true;
        cent->swing = {};
        CG_PlayerSwingAt(cent, &cent->swing, &cent->currentState, snap->serverTime);

        CG_ResetEntity(cent);

        // check for events
        CG_CheckEvents(cent);
    }
}

/*
===================
CG_TransitionSnapshot

The transition point from snap to nextSnap has passed
===================
*/
extern bool CG_UsingEWeb(void); // cg_predict.cpp
static void CG_TransitionSnapshot(void)
{
    centity_t* cent;
    snapshot_t* oldFrame;
    int i;

    if (!cg.snap) {
        Q_Error(errorParm_t::ERR_DROP, "CG_TransitionSnapshot: NULL cg.snap");
    }
    if (!cg.nextSnap) {
        Q_Error(errorParm_t::ERR_DROP, "CG_TransitionSnapshot: NULL cg.nextSnap");
    }

    // execute any server string commands before transitioning entities
    CG_ExecuteNewServerCommands(cg.nextSnap->serverCommandSequence);

    // if we had a map_restart, set everthing with initial
    if (!cg.snap) {
    }

    // clear the currentValid flag for all entities in the existing snapshot
    for (i = 0; i < cg.snap->numEntities; i++) {
        cent = &cg_entities[cg.snap->entities[i].number];
        cent->currentValid = false;
    }

    // move nextSnap to snap and do the transitions
    oldFrame = cg.snap;
    cg.snap = cg.nextSnap;

    // CG_CheckPlayerG2Weapons(&cg.snap->ps, &cg_entities[cg.snap->ps.clientNum]);
    // CG_CheckPlayerG2Weapons(&cg.snap->ps, &cg.predictedPlayerEntity);
    BG_PlayerStateToEntityState(&cg.snap->ps, &cg_entities[cg.snap->ps.clientNum].currentState, false);
    cg_entities[cg.snap->ps.clientNum].interpolate = false;

    for (i = 0; i < cg.snap->numEntities; i++) {
        cent = &cg_entities[cg.snap->entities[i].number];
        CG_TransitionEntity(cent);

        // remember time of snapshot this entity was last updated in
        cent->snapShotTime = cg.snap->serverTime;
    }

    cg.nextSnap = nullptr;

    // check for playerstate transition events
    if (oldFrame) {
        playerState_t *ops, *ps;

        ops = &oldFrame->ps;
        ps = &cg.snap->ps;
        // teleporting checks are irrespective of prediction
        if (Any((ps->eFlags ^ ops->eFlags) & entityFlags_t::EF_TELEPORT_BIT)) {
            cg.thisFrameTeleport = true; // will be cleared by prediction code
        }

        // if we are not doing client side movement prediction for any
        // reason, then the client events and view changes will be issued now
        if (cg.demoPlayback || Any(cg.snap->ps.pm_flags & pmoveFlags_t::PMF_FOLLOW) || cg_noPredict.integer || CG_UsingEWeb()) {
            CG_TransitionPlayerState(ps, ops);
        }
    }
}

/*
===================
CG_SetNextSnap

A new snapshot has just been read in from the client system.
===================
*/
static void CG_SetNextSnap(snapshot_t* snap)
{
    int num;
    entityState_t* es;
    centity_t* cent;

    cg.nextSnap = snap;

    // CG_CheckPlayerG2Weapons(&cg.snap->ps, &cg_entities[cg.snap->ps.clientNum]);
    // CG_CheckPlayerG2Weapons(&cg.snap->ps, &cg.predictedPlayerEntity);
    BG_PlayerStateToEntityState(&snap->ps, &cg_entities[snap->ps.clientNum].nextState, false);
    // cg_entities[ cg.snap->ps.clientNum ].interpolate = true;
    // No longer want to do this, as the cg_entities[clnum] and cg.predictedPlayerEntity are one in the same.

    // check for extrapolation errors
    for (num = 0; num < snap->numEntities; num++) {
        es = &snap->entities[num];
        cent = &cg_entities[es->number];

        memcpy(&cent->nextState, es, sizeof(entityState_t));
        // cent->nextState = *es;
        CG_ReceivePlayerState(cent, &cent->nextState, snap->serverTime);

        // a player's or an NPC's swings at this snapshot's tick, from those at the current one's: a step at each tick of a
        // gap (a lost snapshot) from this snapshot's state, as the server swings at each tick; after a gap longer than the
        // restart's pause they start again
        cent->nextSwing = cent->swing;
        if (cent->swing.swung && snap->serverTime - cent->swing.time <= SWING_RESTART_MSEC) {
            for (int t = cent->swing.time + TICK_MSEC; t < snap->serverTime; t += TICK_MSEC) {
                CG_PlayerSwingAt(cent, &cent->nextSwing, &cent->nextState, t);
            }
        }
        CG_PlayerSwingAt(cent, &cent->nextSwing, &cent->nextState, snap->serverTime);

        // if this frame is a teleport, or the entity wasn't in the
        // previous frame, don't interpolate
        if (!cent->currentValid || Any((cent->currentState.eFlags ^ es->eFlags) & entityFlags_t::EF_TELEPORT_BIT)) {
            cent->interpolate = false;
        }
        else {
            cent->interpolate = true;
        }
    }

    // if the next frame is a teleport for the playerstate, we
    // can't interpolate during demos
    if (cg.snap && Any((snap->ps.eFlags ^ cg.snap->ps.eFlags) & entityFlags_t::EF_TELEPORT_BIT)) {
        cg.nextFrameTeleport = true;
    }
    else {
        cg.nextFrameTeleport = false;
    }

    // if changing follow mode, don't interpolate
    if (cg.nextSnap->ps.clientNum != cg.snap->ps.clientNum) {
        cg.nextFrameTeleport = true;
    }

    // if changing server restarts, don't interpolate
    if (Any((cg.nextSnap->snapFlags ^ cg.snap->snapFlags) & snapFlags_t::SNAPFLAG_SERVERCOUNT)) {
        cg.nextFrameTeleport = true;
    }

    // sort out solid entities
    CG_BuildSolidList();

    CG_ExtrapMissSnapshot(snap); // the command extrapmiss
}

/*
========================
CG_ReadNextSnapshot

This is the only place new snapshots are requested
This may increment cgs.processedSnapshotNum multiple
times if the client system fails to return a
valid snapshot.
========================
*/
static snapshot_t* CG_ReadNextSnapshot(void)
{
    bool r;
    snapshot_t* dest;

    if (cg.latestSnapshotNum > cgs.processedSnapshotNum + 1000) {
        Q_PrintlnWarning("CG_ReadNextSnapshot: way out of range, {} > {}", cg.latestSnapshotNum, cgs.processedSnapshotNum);
    }

    while (cgs.processedSnapshotNum < cg.latestSnapshotNum) {
        // decide which of the two slots to load it into
        if (cg.snap == &cg.activeSnapshots[0]) {
            dest = &cg.activeSnapshots[1];
        }
        else {
            dest = &cg.activeSnapshots[0];
        }

        // try to read the snapshot from the client system
        cgs.processedSnapshotNum++;
        r = trap->GetSnapshot(cgs.processedSnapshotNum, dest);

        // FIXME: why would trap->GetSnapshot return a snapshot with the same server time
        if (cg.snap && r && dest->serverTime == cg.snap->serverTime) {
            //[BugFix30]
            // According to dumbledore, this situation occurs when you're playing back a demo that was record when
            // the game was running in local mode.  As such, we need to skip those snaps or the demo looks laggy.
            if (cg.demoPlayback) {
                continue;
            }
            //[/BugFix30]
        }

        // if it succeeded, return
        if (r) {
            CG_AddLagometerSnapshotInfo(dest);
            return dest;
        }

        // a GetSnapshot will return failure if the snapshot
        // never arrived, or  is so old that its entities
        // have been shoved off the end of the circular
        // buffer in the client system.

        // record as a dropped packet
        CG_AddLagometerSnapshotInfo(nullptr);

        // If there are additional snapshots, continue trying to
        // read them.
    }

    // nothing left to read
    return nullptr;
}

/*
============
CG_ProcessSnapshots

We are trying to set up a renderable view, so determine
what the simulated time is, and try to get snapshots
both before and after that time if available.

If we don't have a valid cg.snap after exiting this function,
then a 3D game view cannot be rendered.  This should only happen
right after the initial connection.  After cg.snap has been valid
once, it will never turn invalid.

Even if cg.snap is valid, cg.nextSnap may not be, if the snapshot
hasn't arrived yet (it becomes an extrapolating situation instead
of an interpolating one)

============
*/
void CG_ProcessSnapshots(void)
{
    snapshot_t* snap;
    int n;

    // see what the latest snapshot the client system has is
    trap->GetCurrentSnapshotNumber(&n, &cg.latestSnapshotTime);
    if (n != cg.latestSnapshotNum) {
        if (n < cg.latestSnapshotNum) {
            // this should never happen
            Q_Error(errorParm_t::ERR_DROP, "CG_ProcessSnapshots: n < cg.latestSnapshotNum");
        }
        cg.latestSnapshotNum = n;
    }

    // If we have yet to receive a snapshot, check for it.
    // Once we have gotten the first snapshot, cg.snap will
    // always have valid data for the rest of the game
    while (!cg.snap) {
        snap = CG_ReadNextSnapshot();
        if (!snap) {
            // we can't continue until we get a snapshot
            return;
        }

        // set our weapon selection to what
        // the playerstate is currently using
        if (!Any(snap->snapFlags & snapFlags_t::SNAPFLAG_NOT_ACTIVE)) {
            CG_SetInitialSnapshot(snap);
        }
    }

    // loop until we either have a valid nextSnap with a serverTime
    // greater than cg.time to interpolate towards, or we run
    // out of available snapshots
    do {
        // if we don't have a nextframe, try and read a new one in
        if (!cg.nextSnap) {
            snap = CG_ReadNextSnapshot();

            // if we still don't have a nextframe, we will just have to
            // extrapolate
            if (!snap) {
                break;
            }

            CG_SetNextSnap(snap);

            // if time went backwards, we have a level restart
            if (cg.nextSnap->serverTime < cg.snap->serverTime) {
                Q_Error(errorParm_t::ERR_DROP, "CG_ProcessSnapshots: Server time went backwards");
            }
        }

        // if our time is < nextFrame's, we have a nice interpolating state
        if (cg.time >= cg.snap->serverTime && cg.time < cg.nextSnap->serverTime) {
            break;
        }

        // we have passed the transition from nextFrame to frame
        CG_TransitionSnapshot();
    } while (1);

    // assert our valid conditions upon exiting
    if (cg.snap == nullptr) {
        Q_Error(errorParm_t::ERR_DROP, "CG_ProcessSnapshots: cg.snap == NULL");
    }
    if (cg.time < cg.snap->serverTime) {
        // this can happen right after a vid_restart
        cg.time = cg.snap->serverTime;
    }
    if (cg.nextSnap != nullptr && cg.nextSnap->serverTime <= cg.time) {
        Q_Error(errorParm_t::ERR_DROP, "CG_ProcessSnapshots: cg.nextSnap->serverTime <= cg.time");
    }
}
