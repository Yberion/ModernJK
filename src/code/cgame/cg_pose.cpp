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

// cg_pose.cpp -- the bodies' poses on the cgame's side, the same in Jedi Academy and Jedi Outcast and compiled by each
// game module against its own headers: the turns the server's pose computes (code/game/g_pose.h), the body drawn between
// two poses, the points of a body at a time (the server's pose and the drawing take the same rule). Each tree's own parts
// are small functions of the same name in its cgame/cg_players.cpp: CG_G2PlayerAngles (the turns' rules),
// CG_DrawnAnglesFlat, CG_EyeForwardAxis.

#include <cgame/cg_local.h>
#include <game/g_local.h>
#include <code/game/g_pose.h>
#include <cgame/cg_media.h>

// a body's turns' state set to its angles, as a body that turns from none: a body new at its number, a teleport
void CG_PoseResetTurns(gentity_t* gent, const vec3_t angles)
{
    centity_t* cent = &cg_entities[gent->s.number];
    memset(&cent->pe.legs, 0, sizeof(cent->pe.legs));
    cent->pe.legs.yawAngle = angles[YAW];
    memset(&cent->pe.torso, 0, sizeof(cent->pe.torso));
    cent->pe.torso.yawAngle = angles[YAW];
    cent->pe.torso.pitchAngle = angles[PITCH];
}

// the body's turns at the pose's time over its msec (code/game/g_pose.h), from the server's state: its place, its angles
// and its entity state at the pose's time, the turns' state kept in its centity_t; the bones set by BG_G2SetBoneAngles,
// its legs' axis given back
void CG_PoseBody(gentity_t* gent, vec3_t legs[3])
{
    centity_t* cent = &cg_entities[gent->s.number];
    if (!cent->gent) {
        cent->gent = gent;
    }
    const entityState_t drawnState = cent->currentState;
    vec3_t drawnOrigin, drawnAngles, angles;
    VectorCopy(cent->lerpOrigin, drawnOrigin);
    VectorCopy(cent->lerpAngles, drawnAngles);
    cent->currentState = gent->s;
    VectorCopy(gent->client->ps.origin, cent->lerpOrigin);
    VectorCopy(gent->s.number == 0 ? gent->client->ps.viewangles : gent->s.apos.trBase, cent->lerpAngles);
    CG_G2PlayerAngles(cent, legs, angles);
    cent->currentState = drawnState;
    VectorCopy(drawnOrigin, cent->lerpOrigin);
    VectorCopy(drawnAngles, cent->lerpAngles);
}

// the body as the server posed it, between its two poses around cg.time (code/game/g_pose.h): its bones' angles set at
// cg.time, its legs' axis and orientation given back
void CG_PoseDrawn(centity_t* cent, vec3_t legs[3], vec3_t angles)
{
    poseRecord_t pose;
    if (!G_PoseAt(cent->currentState.number, cg.time, pose)) { // not posed yet (a level's first frames): as it stands
        VectorCopy(cent->lerpAngles, angles);
        angles[PITCH] = 0;
        AnglesToAxis(angles, legs);
        return;
    }
    for (int i = 0; i < pose.numBones; i++) {
        const poseBone_t& b = pose.bones[i];
        gi.G2API_SetBoneAnglesIndex(&cent->gent->ghoul2[0], b.bone, b.angles, b.flags, b.up, b.right, b.forward, cgs.model_draw, 0, cg.time);
    }
    VectorCopy(pose.angles, angles);
    AnglesToAxis(angles, legs);
    if (CG_DrawnAnglesFlat(cent->gent)) { // its drawn angles flattened as the pose flattened them
        cent->lerpAngles[PITCH] = cent->lerpAngles[ROLL] = 0;
    }
}

// a body's points at a time, from its place, its angles (its legs') and its view's angles: its hands and feet, and its
// eyes, head, torso and crotch from the body when bodyEyes (in the first person view, the view's). The one rule of the
// drawing and of the server's pose (CG_PosePoints).
void CG_BodyPoints(gentity_t* gent, const vec3_t origin, const vec3_t angles, const vec3_t viewAngles, int time, const vec3_t modelScale, bool bodyEyes,
                   renderInfo_t& out)
{
    // Initialize all these to *some* valid data
    VectorCopy(origin, out.headPoint);
    VectorCopy(origin, out.handRPoint);
    VectorCopy(origin, out.handLPoint);
    VectorCopy(origin, out.footRPoint);
    VectorCopy(origin, out.footLPoint);
    VectorCopy(origin, out.torsoPoint);
    VectorCopy(viewAngles, out.torsoAngles);
    VectorCopy(origin, out.crotchPoint);
    if (bodyEyes) { // in some third person mode or NPC
        // we don't override thes in pure 1st person because they will be set before this func
        VectorCopy(origin, out.eyePoint);
        VectorCopy(viewAngles, out.eyeAngles);
    }
    // now try to get the right data

    mdxaBone_t boltMatrix;
    vec3_t tempAxis, G2Angles = {0, angles[YAW], 0};

    if (gent->handRBolt != -1) {
        // Get handRPoint
        gi.G2API_GetBoltMatrix(gent->ghoul2, gent->playerModel, gent->handRBolt, &boltMatrix, G2Angles, origin, time, cgs.model_draw, modelScale);
        gi.G2API_GiveMeVectorFromMatrix(boltMatrix, orientations_t::ORIGIN, out.handRPoint);
    }
    if (gent->handLBolt != -1) {
        // always get handLPoint too...?
        gi.G2API_GetBoltMatrix(gent->ghoul2, gent->playerModel, gent->handLBolt, &boltMatrix, G2Angles, origin, time, cgs.model_draw, modelScale);
        gi.G2API_GiveMeVectorFromMatrix(boltMatrix, orientations_t::ORIGIN, out.handLPoint);
    }
    if (gent->footLBolt != -1) {
        // get the feet
        gi.G2API_GetBoltMatrix(gent->ghoul2, gent->playerModel, gent->footLBolt, &boltMatrix, G2Angles, origin, time, cgs.model_draw, modelScale);
        gi.G2API_GiveMeVectorFromMatrix(boltMatrix, orientations_t::ORIGIN, out.footLPoint);
    }

    if (gent->footRBolt != -1) {
        gi.G2API_GetBoltMatrix(gent->ghoul2, gent->playerModel, gent->footRBolt, &boltMatrix, G2Angles, origin, time, cgs.model_draw, modelScale);
        gi.G2API_GiveMeVectorFromMatrix(boltMatrix, orientations_t::ORIGIN, out.footRPoint);
    }

    if (!bodyEyes) { // if NPC, third person, or dead, unless using saber
        return;
    }
    // Get eyePoint & eyeAngles
    /*
    if ( cg.snap->ps.viewEntity > 0
        && cg.snap->ps.viewEntity < ENTITYNUM_WORLD
        && cg.snap->ps.viewEntity == gent->s.number )
    {//player is in an entity camera view, ME
        VectorCopy( origin, out.eyePoint );
        VectorCopy( angles, out.eyeAngles );
        VectorCopy( origin, out.headPoint );
    }
    else
    */
    if (gent->headBolt == -1) { // no headBolt
        VectorCopy(origin, out.eyePoint);
        VectorCopy(angles, out.eyeAngles);
        VectorCopy(origin, out.headPoint);
    }
    else {
        // FIXME: if head is missing, we should let the dismembered head set our eyePoint...
        gi.G2API_GetBoltMatrix(gent->ghoul2, gent->playerModel, gent->headBolt, &boltMatrix, angles, origin, time, cgs.model_draw, modelScale);
        gi.G2API_GiveMeVectorFromMatrix(boltMatrix, orientations_t::ORIGIN, out.eyePoint);
        gi.G2API_GiveMeVectorFromMatrix(boltMatrix, CG_EyeForwardAxis(gent), tempAxis);
        vectoangles(tempAxis, out.eyeAngles);
        // estimate where the neck would be...
        gi.G2API_GiveMeVectorFromMatrix(boltMatrix, orientations_t::NEGATIVE_Z, tempAxis); // go down to find neck
        VectorMA(out.eyePoint, 8, tempAxis, out.headPoint);
    }
    // Get torsoPoint & torsoAngles
    if (gent->chestBolt >= 0) {
        gi.G2API_GetBoltMatrix(gent->ghoul2, gent->playerModel, gent->chestBolt, &boltMatrix, angles, origin, time, cgs.model_draw, modelScale);
        gi.G2API_GiveMeVectorFromMatrix(boltMatrix, orientations_t::ORIGIN, out.torsoPoint);
        gi.G2API_GiveMeVectorFromMatrix(boltMatrix, orientations_t::NEGATIVE_Z, tempAxis);
        vectoangles(tempAxis, out.torsoAngles);
    }
    else {
        VectorCopy(origin, out.torsoPoint);
        VectorClear(out.torsoAngles);
    }
    // get crotchPoint
    if (gent->crotchBolt >= 0) {
        gi.G2API_GetBoltMatrix(gent->ghoul2, gent->playerModel, gent->crotchBolt, &boltMatrix, angles, origin, time, cgs.model_draw, modelScale);
        gi.G2API_GiveMeVectorFromMatrix(boltMatrix, orientations_t::ORIGIN, out.crotchPoint);
    }
    else {
        VectorCopy(origin, out.crotchPoint);
    }
}
