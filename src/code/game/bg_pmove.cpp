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

#include "common_headers.h"

#include <rd-common/tr_public.h>

// bg_pmove.cpp -- both games player movement code
// takes a playerstate and a usercmd as input and returns a modifed playerstate

// define GAME_INCLUDE so that g_public.h does not define the
// short, server-visible gclient_t and gentity_t structures,
// because we define the full size ones in this file

#define GAME_INCLUDE
#include <qcommon/q_shared.h>
#include "g_shared.h"
#include "bg_local.h"
#include "g_local.h"
#include "g_functions.h"
#include "anims.h"
#include <cgame/cg_local.h> // yeah I know this is naughty, but we're shipping soon...

#include "wp_saber.h"
#include "g_vehicles.h"
#include <float.h>

extern bool G_DoDismemberment(gentity_t* self, vec3_t point, meansOfDeath_t mod, int damage, hitLocation_t hitLoc, bool force = false);
extern bool G_EntIsUnlockedDoor(int entityNum);
extern bool G_EntIsDoor(int entityNum);
extern bool InFront(vec3_t spot, vec3_t from, vec3_t fromAngles, float threshHold = 0.0f);
extern void G_AddVoiceEvent(gentity_t* self, entity_event_t event, int speakDebounceTime);
extern bool Q3_TaskIDPending(gentity_t* ent, taskID_t taskType);
extern bool WP_SaberLose(gentity_t* self, vec3_t throwDir);
extern int Jedi_ReCalcParryTime(gentity_t* self, evasionType_t evasionType);
extern bool PM_HasAnimation(gentity_t* ent, animNumber_t animation);
extern saberMoveName_t PM_SaberAnimTransitionMove(saberMoveName_t curmove, saberMoveName_t newmove);
extern saberMoveName_t PM_AttackMoveForQuad(saberQuadrant_t quad);
extern bool PM_SaberInTransition(saberMoveName_t move);
extern bool PM_SaberInTransitionAny(saberMoveName_t move);
extern bool PM_SaberInBounce(saberMoveName_t move);
extern bool PM_SaberInSpecialAttack(animNumber_t anim);
extern bool PM_SaberInAttack(saberMoveName_t move);
extern bool PM_InAnimForSaberMove(animNumber_t anim, saberMoveName_t saberMove);
extern saberMoveName_t PM_SaberBounceForAttack(saberMoveName_t move);
extern saberMoveName_t PM_SaberAttackForMovement(int forwardmove, int rightmove, saberMoveName_t curmove);
extern saberMoveName_t PM_BrokenParryForParry(saberMoveName_t move);
extern saberMoveName_t PM_KnockawayForParry(saberBlockedType_t move);
extern bool PM_SaberInParry(saberMoveName_t move);
extern bool PM_SaberInKnockaway(saberMoveName_t move);
extern bool PM_SaberInBrokenParry(saberMoveName_t move);
extern bool PM_SaberInReflect(saberMoveName_t move);
extern bool PM_SaberInIdle(saberMoveName_t move);
extern bool PM_SaberInStart(saberMoveName_t move);
extern bool PM_SaberInReturn(saberMoveName_t move);
extern bool PM_SaberKataDone(saberMoveName_t curmove, saberMoveName_t newmove);
extern bool PM_SaberInSpecial(saberMoveName_t move);
extern bool PM_InDeathAnim(void);
extern bool PM_StandingAnim(animNumber_t anim);
extern bool PM_KickMove(saberMoveName_t move);
extern bool PM_KickingAnim(animNumber_t anim);
extern bool PM_InAirKickingAnim(animNumber_t anim);
extern bool PM_SuperBreakLoseAnim(animNumber_t anim);
extern bool PM_SuperBreakWinAnim(animNumber_t anim);
extern bool PM_InCartwheel(animNumber_t anim);
extern bool PM_InButterfly(animNumber_t anim);
extern bool PM_CanRollFromSoulCal(playerState_t* ps);
extern saberMoveName_t PM_SaberFlipOverAttackMove(void);
extern bool PM_CheckFlipOverAttackMove(bool checkEnemy);
extern saberMoveName_t PM_SaberJumpForwardAttackMove(void);
extern bool PM_CheckJumpForwardAttackMove(void);
extern saberMoveName_t PM_SaberBackflipAttackMove(void);
extern bool PM_CheckBackflipAttackMove(void);
extern saberMoveName_t PM_SaberDualJumpAttackMove(void);
extern bool PM_CheckDualJumpAttackMove(void);
extern saberMoveName_t PM_SaberLungeAttackMove(bool fallbackToNormalLunge);
extern bool PM_CheckLungeAttackMove(void);
extern bool PM_InSecondaryStyle(void);
extern bool PM_KnockDownAnimExtended(animNumber_t anim);
extern void G_StartMatrixEffect(gentity_t* ent, matrixEffectFlags_t meFlags = matrixEffectFlags_t::MEF_NONE, int length = 1000, float timeScale = 0.0f,
                                int spinTime = 0);
extern void WP_ForcePowerStop(gentity_t* self, forcePowers_t forcePower);
extern bool WP_ForcePowerAvailable(gentity_t* self, forcePowers_t forcePower, int overrideAmt);
extern void WP_ForcePowerDrain(gentity_t* self, forcePowers_t forcePower, int overrideAmt);
extern float G_ForceWallJumpStrength(void);
extern bool G_CheckRollSafety(gentity_t* self, animNumber_t anim, float testDist);
extern saberMoveName_t PM_CheckDualSpinProtect(void);
extern saberMoveName_t PM_CheckPullAttack(void);
extern bool JET_Flying(gentity_t* self);
extern void JET_FlyStart(gentity_t* self);
extern void JET_FlyStop(gentity_t* self);
extern bool PM_LockedAnim(animNumber_t anim);
extern bool G_TryingKataAttack(gentity_t* self, usercmd_t* cmd);
extern bool G_TryingCartwheel(gentity_t* self, usercmd_t* cmd);
extern bool G_TryingSpecial(gentity_t* self, usercmd_t* cmd);
extern bool G_TryingJumpAttack(gentity_t* self, usercmd_t* cmd);
extern bool G_TryingJumpForwardAttack(gentity_t* self, usercmd_t* cmd);
extern void WP_SaberSwingSound(gentity_t* ent, int saberNum, swingType_t swingType);
extern bool WP_UseFirstValidSaberStyle(gentity_t* ent, saber_styles_t* saberAnimLevel);
extern bool WP_SaberStyleValidForSaber(gentity_t* ent, saber_styles_t saberAnimLevel);

bool PM_InKnockDown(playerState_t* ps);
bool PM_InKnockDownOnGround(playerState_t* ps);
bool PM_InGetUp(playerState_t* ps);
bool PM_InRoll(playerState_t* ps);
bool PM_SpinningSaberAnim(animNumber_t anim);
bool PM_GettingUpFromKnockDown(float standheight, float crouchheight);
bool PM_SpinningAnim(animNumber_t anim);
bool PM_FlippingAnim(animNumber_t anim);
bool PM_PainAnim(animNumber_t anim);
bool PM_RollingAnim(animNumber_t anim);
bool PM_SwimmingAnim(animNumber_t anim);
bool PM_InReboundJump(animNumber_t anim);
bool PM_ForceJumpingAnim(animNumber_t anim);
void PM_CmdForRoll(playerState_t* ps, usercmd_t* pCmd);

extern EnumArray<int, forcePowerLevels_t, forcePowerLevels_t::NUM_FORCE_POWER_LEVELS> parryDebounce;
extern bool cg_usingInFrontOf;
extern bool player_locked;
extern bool MatrixMode;
bool waterForceJump;
extern cvar_t* g_timescale;
extern cvar_t* g_speederControlScheme;
extern cvar_t* d_slowmodeath;
extern cvar_t* g_debugMelee;
extern cvar_t* g_saberNewControlScheme;
extern cvar_t* g_stepSlideFix;
extern cvar_t* g_saberAutoBlocking;

static void PM_SetWaterLevelAtPoint(vec3_t org, int* waterlevel, contentsFlags_t* watertype);

#include <shared/qcommon/q_gamesets.h>
flyMode_t Flying = flyMode_t::FLY_NONE;

pmove_t* pm;
pml_t pml;

// movement parameters
const float pm_stopspeed = 100.0f;
const float pm_duckScale = 0.50f;
const float pm_swimScale = 0.50f;
float pm_ladderScale = 0.7f;

const float pm_vehicleaccelerate = 36.0f;
const float pm_accelerate = 12.0f;
const float pm_airaccelerate = 4.0f;
const float pm_wateraccelerate = 4.0f;
const float pm_flyaccelerate = 8.0f;

const float pm_friction = 6.0f;
const float pm_waterfriction = 1.0f;
const float pm_flightfriction = 3.0f;

// const float	pm_frictionModifier	= 3.0f;	//Used for "careful" mode (when pressing use)
const float pm_airDecelRate = 1.35f; // Used for air decelleration away from current movement velocity

int c_pmove = 0;

extern void PM_SetTorsoAnimTimer(gentity_t* ent, int* torsoAnimTimer, int time);
extern void PM_SetLegsAnimTimer(gentity_t* ent, int* legsAnimTimer, int time);
extern void PM_TorsoAnimation(void);
extern std::optional<animNumber_t> PM_TorsoAnimForFrame(gentity_t* ent, int torsoFrame);
extern int PM_AnimLength(int index, animNumber_t anim);
extern bool PM_InDeathAnim(void);
extern bool PM_InOnGroundAnim(playerState_t* ps);
extern EnumArray<weaponInfo_t, weapon_t, MAX_WEAPONS> cg_weapons;
extern animNumber_t PM_PickAnim(gentity_t* self, animNumber_t minAnim, animNumber_t maxAnim);

extern void DoImpact(gentity_t* self, gentity_t* other, bool damageSelf, trace_t* trace);

extern EnumArray<EnumArray<saberMoveName_t, saberQuadrant_t, saberQuadrant_t::Q_NUM_QUADS>, saberQuadrant_t, saberQuadrant_t::Q_NUM_QUADS> transitionMove;

extern Vehicle_t* G_IsRidingVehicle(gentity_t* ent);
Vehicle_t* PM_RidingVehicle(void)
{
    return (G_IsRidingVehicle(pm->gent));
}

extern bool G_ControlledByPlayer(gentity_t* self);
bool PM_ControlledByPlayer(void)
{
    return G_ControlledByPlayer(pm->gent);
}

bool BG_UnrestrainedPitchRoll(playerState_t* ps, Vehicle_t* pVeh)
{
    /*
        if ( 0 && ps->clientNum < MAX_CLIENTS //real client
            && ps->m_iVehicleNum//in a vehicle
            && pVeh //valid vehicle data pointer
            && pVeh->m_pVehicleInfo//valid vehicle info
            && pVeh->m_pVehicleInfo->type == vehicleType_t::VH_FIGHTER )//fighter
            //FIXME: specify per vehicle instead of assuming true for all fighters
            //FIXME: map/server setting?
        {//can roll and pitch without limitation!
            return true;
        }*/
    return false;
}

/*
===============
PM_AddEvent

===============
*/
void PM_AddEvent(entity_event_t newEvent)
{
    AddEventToPlayerstate(newEvent, 0, pm->ps);
}

bool PM_PredictJumpSafe(vec3_t jumpHorizDir, float jumpHorizSpeed, float jumpVertSpeed, int predictTimeLength)
{
    return true;
}

void PM_GrabWallForJump(animNumber_t anim)
{ // NOTE!!! assumes an appropriate anim is being passed in!!!
    PM_SetAnim(pm, setAnimParts_t::SETANIM_BOTH, anim,
               setAnimFlags_t::SETANIM_FLAG_RESTART | setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD, 0);
    PM_AddEvent(entity_event_t::EV_JUMP); // make sound for grab
    pm->ps->pm_flags |= pmoveFlags_t::PMF_STUCK_TO_WALL;
}

bool PM_CheckGrabWall(trace_t* trace)
{
    if (!pm->gent || !pm->gent->client) {
        return false;
    }
    if (pm->gent->health <= 0) { // must be alive
        return false;
    }
    if (pm->gent->client->ps.groundEntityNum != ENTITYNUM_NONE) { // must be in air
        return false;
    }
    if (trace->plane.normal[2] != 0) { // must be a flat wall
        return false;
    }
    if (!trace->plane.normal[0] && !trace->plane.normal[1]) { // invalid normal
        return false;
    }
    if (Any(trace->contents & (contentsFlags_t::CONTENTS_PLAYERCLIP | contentsFlags_t::CONTENTS_MONSTERCLIP))) { // can't jump off of clip brushes
        return false;
    }
    if (pm->gent->client->ps.forcePowerLevel[forcePowers_t::FP_LEVITATION] < forcePowerLevels_t::FORCE_LEVEL_1) { // must have at least FJ 1
        return false;
    }
    if ((pm->ps->clientNum < MAX_CLIENTS || PM_ControlledByPlayer()) &&
        pm->gent->client->ps.forcePowerLevel[forcePowers_t::FP_LEVITATION] < forcePowerLevels_t::FORCE_LEVEL_3) { // player must have force jump 3
        return false;
    }
    if (Any(pm->ps->saber[0].saberFlags & saberFlags_t::SFL_NO_WALL_GRAB)) {
        return false;
    }
    if (pm->ps->dualSabers && Any(pm->ps->saber[1].saberFlags & saberFlags_t::SFL_NO_WALL_GRAB)) {
        return false;
    }
    if ((pm->ps->clientNum < MAX_CLIENTS || PM_ControlledByPlayer())) { // player
        // only if we were in a longjump
        if (pm->ps->legsAnim != animNumber_t::BOTH_FORCELONGLEAP_START && pm->ps->legsAnim != animNumber_t::BOTH_FORCELONGLEAP_ATTACK) {
            return false;
        }
        // hit a flat wall during our long jump, see if we should grab it
        vec3_t moveDir;
        VectorCopy(pm->ps->velocity, moveDir);
        VectorNormalize(moveDir);
        if (DotProduct(moveDir, trace->plane.normal) > -0.65f) { // not enough of a direct impact, just slide off
            return false;
        }
        if (Q_fabsf(trace->plane.normal[2]) > MAX_WALL_GRAB_SLOPE) {
            return false;
        }
        // grab it!
        // FIXME: stop Matrix effect!
        VectorClear(pm->ps->velocity);
        // FIXME: stop slidemove!
        // NOTE: we know it's forward, so...
        PM_GrabWallForJump(animNumber_t::BOTH_FORCEWALLREBOUND_FORWARD);
        return true;
    }
    else {                                        // NPCs
        if (PM_InReboundJump(pm->ps->legsAnim)) { // already in a rebound!
            return false;
        }
        if (Any(pm->ps->eFlags & entityFlags_t::EF_FORCE_GRIPPED)) { // being gripped!
            return false;
        }
        /*
        if ( pm->gent->painDebounceTime > level.time )
        {//can't move!
            return false;
        }
        if ( Any(pm->ps->pm_flags&pmoveFlags_t::PMF_TIME_KNOCKBACK) )
        {//being thrown back!
            return false;
        }
        */
        if (pm->gent->NPC && Any(pm->gent->NPC->aiFlags & npcAiFlags_t::NPCAI_DIE_ON_IMPACT)) { // faling to our death!
            return false;
        }
        // FIXME: random chance, based on skill/rank?
        if (pm->ps->legsAnim != animNumber_t::BOTH_FORCELONGLEAP_START && pm->ps->legsAnim != animNumber_t::BOTH_FORCELONGLEAP_ATTACK) { // not in a long-jump
            if (!pm->gent->enemy) {                                                                                                      // no enemy
                return false;
            }
            else { // see if the enemy is in the direction of the wall or above us
                // if ( pm->gent->enemy->currentOrigin[2] < (pm->ps->origin[2]-128) )
                { // enemy is way below us
                    vec3_t enemyDir;
                    VectorSubtract(pm->gent->enemy->currentOrigin, pm->ps->origin, enemyDir);
                    enemyDir[2] = 0;
                    VectorNormalize(enemyDir);
                    if (DotProduct(enemyDir, trace->plane.normal) < 0.65f) { // jumping off this wall would not launch me in the general direction of my enemy
                        return false;
                    }
                }
            }
        }
        // FIXME: check for ground close beneath us?
        // FIXME: check for obstructions in the dir we're going to jump
        //		- including "do not enter" brushes!
        // hit a flat wall during our long jump, see if we should grab it
        vec3_t moveDir;
        VectorCopy(pm->ps->velocity, moveDir);
        VectorNormalize(moveDir);
        if (DotProduct(moveDir, trace->plane.normal) > -0.65f) { // not enough of a direct impact, just slide off
            return false;
        }

        // Okay, now see if jumping off this thing would send us into a do not enter brush
        if (!PM_PredictJumpSafe(trace->plane.normal, JUMP_OFF_WALL_SPEED, G_ForceWallJumpStrength(),
                                1500)) { // we would hit a do not enter brush, so don't grab the wall
            return false;
        }

        // grab it!
        // Pick the proper anim
        animNumber_t anim = animNumber_t::BOTH_FORCEWALLREBOUND_FORWARD;
        vec3_t facingAngles, wallDir, fwdDir, rtDir;
        VectorSubtract(trace->endpos, pm->gent->lastOrigin, wallDir);
        wallDir[2] = 0;
        VectorNormalize(wallDir);
        VectorSet(facingAngles, 0, pm->ps->viewangles[YAW], 0);
        AngleVectors(facingAngles, fwdDir, rtDir, nullptr);
        float fDot = DotProduct(fwdDir, wallDir);
        if (Q_fabsf(fDot) >= 0.5f) { // hit a wall in front/behind
            if (fDot > 0.0f) {       // in front
                anim = animNumber_t::BOTH_FORCEWALLREBOUND_FORWARD;
            }
            else { // behind
                anim = animNumber_t::BOTH_FORCEWALLREBOUND_BACK;
            }
        }
        else if (DotProduct(rtDir, wallDir) > 0) { // hit a wall on the right
            anim = animNumber_t::BOTH_FORCEWALLREBOUND_RIGHT;
        }
        else { // hit a wall on the left
            anim = animNumber_t::BOTH_FORCEWALLREBOUND_LEFT;
        }
        VectorClear(pm->ps->velocity);
        // FIXME: stop slidemove!
        PM_GrabWallForJump(anim);
        return true;
    }
    // return false;
}
/*
===============
bool PM_ClientImpact( trace_t *trace, bool damageSelf )

===============
*/
bool PM_ClientImpact(trace_t* trace, bool damageSelf)
{
    gentity_t* traceEnt;
    int otherEntityNum = trace->entityNum;

    if (!pm->gent) {
        return false;
    }

    traceEnt = &g_entities[otherEntityNum];

    if (otherEntityNum == ENTITYNUM_WORLD || (traceEnt->bmodel && traceEnt->s.pos.trType == trType_t::TR_STATIONARY)) { // hit world or a non-moving brush
        if (PM_CheckGrabWall(trace)) {                                                                                  // stopped on the wall
            return true;
        }
    }

    if ((VectorLength(pm->ps->velocity) * (pm->gent->mass / 10)) >= 100 &&
        (pm->gent->client->NPC_class == class_t::CLASS_VEHICLE ||
         pm->ps->lastOnGround + 100 < level.time)) // was 300 ||(other->material>=material_t::MAT_GLASS&&pm->gent->lastImpact+100<=level.time))
    {
        // the impact's damage may run another body's move (DoImpact: a vehicle that hits a wall or a body, mp/siege_desert's
        // swoops), which points pm at that move's structure and leaves it cleared: this move's put back, or the slide that
        // follows read a null gent and the game crashed
        pmove_t* const thisMove = pm;
        DoImpact(pm->gent, &g_entities[otherEntityNum], damageSelf, trace);
        pm = thisMove;
    }

    if (otherEntityNum >= ENTITYNUM_WORLD) {
        return false;
    }

    if (!traceEnt || !Any(traceEnt->contents & pm->tracemask)) { // it's dead or not in my way anymore
        return true;
    }

    return false;
}
/*
===============
PM_AddTouchEnt
===============
*/
void PM_AddTouchEnt(int entityNum)
{
    int i;

    if (entityNum == ENTITYNUM_WORLD) {
        return;
    }
    if (pm->numtouch == MAXTOUCH) {
        return;
    }

    // see if it is already added
    for (i = 0; i < pm->numtouch; i++) {
        if (pm->touchents[i] == entityNum) {
            return;
        }
    }

    // add it
    pm->touchents[pm->numtouch] = entityNum;
    pm->numtouch++;
}

/*
==================
PM_ClipVelocity

Slide off of the impacting surface

  This will pull you down onto slopes if heading away from
  them and push you up them as you go up them.
  Also stops you when you hit walls.

==================
*/
void PM_ClipVelocity(vec3_t in, vec3_t normal, vec3_t out, float overbounce)
{
    float backoff;
    float change;
    float oldInZ;
    int i;

    if (Any(pm->ps->pm_flags & pmoveFlags_t::PMF_STUCK_TO_WALL)) { // no sliding!
        VectorCopy(in, out);
        return;
    }
    oldInZ = in[2];

    backoff = DotProduct(in, normal);

    if (backoff < 0) {
        backoff *= overbounce;
    }
    else {
        backoff /= overbounce;
    }

    for (i = 0; i < 3; i++) {
        change = normal[i] * backoff;
        /*
        if ( i == 2 && Flying == flyMode_t::FLY_HOVER && change > 0 )
        {//don't pull a hovercraft down
            change = 0;
        }
        else
        */
        {
            out[i] = in[i] - change;
        }
    }
    if (g_stepSlideFix->integer) {
        if (pm->ps->clientNum < MAX_CLIENTS // normal player
            && normal[2] < MIN_WALK_NORMAL) // sliding against a steep slope
        {
            if (pm->ps->groundEntityNum != ENTITYNUM_NONE) // on the ground
            {                                              // if walking on the ground, don't slide up slopes that are too steep to walk on
                out[2] = oldInZ;
            }
        }
    }
}

/*
==================
PM_Friction

Handles both ground friction and water friction
==================
*/
static void PM_Friction(void)
{
    vec3_t vec;
    float* vel;
    float speed, newspeed, control;
    float drop, friction = pm->ps->friction;

    vel = pm->ps->velocity;

    VectorCopy(vel, vec);
    if (pml.walking) {
        vec[2] = 0; // ignore slope movement
    }

    speed = VectorLength(vec);
    if (speed < 1) {
        vel[0] = 0;
        vel[1] = 0; // allow sinking underwater
        // FIXME: still have z friction underwater?
        return;
    }

    drop = 0;

    // apply ground friction, even if on ladder
    if (pm->gent && pm->gent->client && pm->gent->client->NPC_class == class_t::CLASS_VEHICLE && pm->gent->m_pVehicle &&
        pm->gent->m_pVehicle->m_pVehicleInfo->type != vehicleType_t::VH_ANIMAL) {
        friction = pm->gent->m_pVehicle->m_pVehicleInfo->friction;

        if (pm->gent->m_pVehicle && pm->gent->m_pVehicle->m_pVehicleInfo->hoverHeight > 0) { // in a hovering vehicle, have air control
            if (Any(pm->gent->m_pVehicle->m_ulFlags & vehFlags_t::VEH_FLYING)) {
                friction = 0.10f;
            }
        }

        if (!Any(pm->ps->pm_flags & pmoveFlags_t::PMF_TIME_KNOCKBACK) && !Any(pm->ps->pm_flags & pmoveFlags_t::PMF_TIME_NOFRICTION)) {
            control = speed < pm_stopspeed ? pm_stopspeed : speed;
            drop += control * friction * pml.frametime;
            /*
            if ( Flying == flyMode_t::FLY_HOVER )
            {
                if ( pm->cmd.rightmove )
                {//if turning, increase friction
                    control *= 2.0f;
                }
                if ( pm->ps->groundEntityNum < ENTITYNUM_NONE )
                {//on the ground
                    drop += control*friction*pml.frametime;
                }
                else if ( pml.groundPlane )
                {//on a slope
                    drop += control*friction*2.0f*pml.frametime;
                }
                else
                {//in air
                    drop += control*2.0f*friction*pml.frametime;
                }
            }
            */
        }
    }
    else if (Flying != flyMode_t::FLY_NORMAL) {
        if (Any(pm->watertype & contentsFlags_t::CONTENTS_LADDER) || pm->waterlevel <= 1) {
            if (Any(pm->watertype & contentsFlags_t::CONTENTS_LADDER) || (pml.walking && !Any(pml.groundTrace.surfaceFlags & surfaceFlags_t::SURF_SLICK))) {
                // if getting knocked back, no friction
                if (!Any(pm->ps->pm_flags & pmoveFlags_t::PMF_TIME_KNOCKBACK) && !Any(pm->ps->pm_flags & pmoveFlags_t::PMF_TIME_NOFRICTION)) {
                    if (pm->ps->legsAnim == animNumber_t::BOTH_FORCELONGLEAP_START || pm->ps->legsAnim == animNumber_t::BOTH_FORCELONGLEAP_ATTACK ||
                        pm->ps->legsAnim == animNumber_t::BOTH_FORCELONGLEAP_LAND) { // super forward jump
                        if (pm->ps->groundEntityNum != ENTITYNUM_NONE) {             // not in air
                            if (pm->cmd.forwardmove < 0) {                           // trying to hold back some
                                friction *= 0.5f;                                    // 0.25f;
                            }
                            else {                // free slide
                                friction *= 0.2f; // 0.1f;
                            }
                            pm->cmd.forwardmove = pm->cmd.rightmove = 0;
                            if (pml.groundPlane && pm->ps->legsAnim == animNumber_t::BOTH_FORCELONGLEAP_LAND) {
                                // slide effect
                                G_PlayEffect("env/slide_dust", pml.groundTrace.endpos, pml.groundTrace.plane.normal);
                                // FIXME: slide sound
                            }
                        }
                    }
                    /*
                    else if ( Any( pm->cmd.buttons & buttonFlags_t::BUTTON_USE ) )
                    {//If the use key is pressed. slow the player more quickly
                        if ( pm->gent->client->NPC_class != class_t::CLASS_VEHICLE )	// if not in a vehicle...
                        {//in a vehicle, use key makes you turbo-boost
                            friction *= pm_frictionModifier;
                        }
                    }
                    */

                    control = speed < pm_stopspeed ? pm_stopspeed : speed;
                    drop += control * friction * pml.frametime;
                }
            }
        }
    }
    else if ((pm->ps->clientNum < MAX_CLIENTS || PM_ControlledByPlayer()) && pm->gent && pm->gent->client &&
             (pm->gent->client->NPC_class == class_t::CLASS_BOBAFETT || pm->gent->client->NPC_class == class_t::CLASS_ROCKETTROOPER) &&
             pm->gent->client->moveType == movetype_t::MT_FLYSWIM) { // player as Boba
        drop += speed * pm_waterfriction * pml.frametime;
    }

    if (Flying == flyMode_t::FLY_VEHICLE) {
        if (!Any(pm->ps->pm_flags & pmoveFlags_t::PMF_TIME_KNOCKBACK) && !Any(pm->ps->pm_flags & pmoveFlags_t::PMF_TIME_NOFRICTION)) {
            control = speed < pm_stopspeed ? pm_stopspeed : speed;
            drop += control * friction * pml.frametime;
        }
    }

    // apply water friction even if just wading
    if (!waterForceJump) {
        if (pm->waterlevel && !Any(pm->watertype & contentsFlags_t::CONTENTS_LADDER)) {
            drop += speed * pm_waterfriction * pm->waterlevel * pml.frametime;
        }
    }

    // apply flying friction
    if (pm->ps->pm_type == pmtype_t::PM_SPECTATOR) {
        drop += speed * pm_flightfriction * pml.frametime;
    }

    // scale the velocity
    newspeed = speed - drop;
    if (newspeed < 0)
        newspeed = 0;

    newspeed /= speed;

    vel[0] = vel[0] * newspeed;
    vel[1] = vel[1] * newspeed;
    vel[2] = vel[2] * newspeed;
}

/*
==============
PM_Accelerate

Handles user intended acceleration
==============
*/

static void PM_Accelerate(vec3_t wishdir, float wishspeed, float accel)
{
    int i;
    float addspeed, accelspeed, currentspeed;

    currentspeed = DotProduct(pm->ps->velocity, wishdir);

    addspeed = wishspeed - currentspeed;

    if (addspeed <= 0) {
        return;
    }
    accelspeed = (accel * pml.frametime) * wishspeed;

    if (accelspeed > addspeed) {
        accelspeed = addspeed;
    }
    for (i = 0; i < 3; i++) {
        pm->ps->velocity[i] += accelspeed * wishdir[i];
    }
}

/*
============
PM_CmdScale

Returns the scale factor to apply to cmd movements
This allows the clients to use axial -127 to 127 values for all directions
without getting a sqrt(2) distortion in speed.
============
*/
static float PM_CmdScale(usercmd_t* cmd)
{
    int max;
    float total;
    float scale;

    max = abs(cmd->forwardmove);

    if (abs(cmd->rightmove) > max) {
        max = abs(cmd->rightmove);
    }
    if (abs(cmd->upmove) > max) {
        max = abs(cmd->upmove);
    }
    if (!max) {
        return 0;
    }
    total = Q_sqrtf((float)((cmd->forwardmove * cmd->forwardmove) + (cmd->rightmove * cmd->rightmove) + (cmd->upmove * cmd->upmove)));

    scale = (float)pm->ps->speed * max / (127.0f * total);

    return scale;
}

/*
================
PM_SetMovementDir

Determine the rotation of the legs reletive
to the facing dir
================
*/
static void PM_SetMovementDir(void)
{
    if (pm->cmd.forwardmove || pm->cmd.rightmove) {
        if (pm->cmd.rightmove == 0 && pm->cmd.forwardmove > 0) {
            pm->ps->movementDir = 0;
        }
        else if (pm->cmd.rightmove < 0 && pm->cmd.forwardmove > 0) {
            pm->ps->movementDir = 1;
        }
        else if (pm->cmd.rightmove < 0 && pm->cmd.forwardmove == 0) {
            pm->ps->movementDir = 2;
        }
        else if (pm->cmd.rightmove < 0 && pm->cmd.forwardmove < 0) {
            pm->ps->movementDir = 3;
        }
        else if (pm->cmd.rightmove == 0 && pm->cmd.forwardmove < 0) {
            pm->ps->movementDir = 4;
        }
        else if (pm->cmd.rightmove > 0 && pm->cmd.forwardmove < 0) {
            pm->ps->movementDir = 5;
        }
        else if (pm->cmd.rightmove > 0 && pm->cmd.forwardmove == 0) {
            pm->ps->movementDir = 6;
        }
        else if (pm->cmd.rightmove > 0 && pm->cmd.forwardmove > 0) {
            pm->ps->movementDir = 7;
        }
    }
    else {
        // if they aren't actively going directly sideways,
        // change the animation to the diagonal so they
        // don't stop too crooked
        if (pm->ps->movementDir == 2) {
            pm->ps->movementDir = 1;
        }
        else if (pm->ps->movementDir == 6) {
            pm->ps->movementDir = 7;
        }
    }
}

/*
=============
PM_CheckJump
=============
*/
#define METROID_JUMP 1
bool PM_InReboundJump(animNumber_t anim)
{
    switch (anim) {
    case animNumber_t::BOTH_FORCEWALLREBOUND_FORWARD:
    case animNumber_t::BOTH_FORCEWALLREBOUND_LEFT:
    case animNumber_t::BOTH_FORCEWALLREBOUND_BACK:
    case animNumber_t::BOTH_FORCEWALLREBOUND_RIGHT:
        return true;
        break;
    default:
        break;
    }
    return false;
}

bool PM_InReboundHold(animNumber_t anim)
{
    switch (anim) {
    case animNumber_t::BOTH_FORCEWALLHOLD_FORWARD:
    case animNumber_t::BOTH_FORCEWALLHOLD_LEFT:
    case animNumber_t::BOTH_FORCEWALLHOLD_BACK:
    case animNumber_t::BOTH_FORCEWALLHOLD_RIGHT:
        return true;
        break;
    default:
        break;
    }
    return false;
}

bool PM_InReboundRelease(animNumber_t anim)
{
    switch (anim) {
    case animNumber_t::BOTH_FORCEWALLRELEASE_FORWARD:
    case animNumber_t::BOTH_FORCEWALLRELEASE_LEFT:
    case animNumber_t::BOTH_FORCEWALLRELEASE_BACK:
    case animNumber_t::BOTH_FORCEWALLRELEASE_RIGHT:
        return true;
        break;
    default:
        break;
    }
    return false;
}

bool PM_InBackFlip(animNumber_t anim)
{
    switch (anim) {
    case animNumber_t::BOTH_FLIP_BACK1:
    case animNumber_t::BOTH_FLIP_BACK2:
    case animNumber_t::BOTH_FLIP_BACK3:
    case animNumber_t::BOTH_ALORA_FLIP_B:
        return true;
        break;
    default:
        break;
    }
    return false;
}

bool PM_InSpecialJump(animNumber_t anim)
{
    switch (anim) {
    case animNumber_t::BOTH_WALL_RUN_RIGHT:
    case animNumber_t::BOTH_WALL_RUN_RIGHT_STOP:
    case animNumber_t::BOTH_WALL_RUN_RIGHT_FLIP:
    case animNumber_t::BOTH_WALL_RUN_LEFT:
    case animNumber_t::BOTH_WALL_RUN_LEFT_STOP:
    case animNumber_t::BOTH_WALL_RUN_LEFT_FLIP:
    case animNumber_t::BOTH_WALL_FLIP_RIGHT:
    case animNumber_t::BOTH_WALL_FLIP_LEFT:
    case animNumber_t::BOTH_WALL_FLIP_BACK1:
    case animNumber_t::BOTH_BUTTERFLY_LEFT:
    case animNumber_t::BOTH_BUTTERFLY_RIGHT:
    case animNumber_t::BOTH_BUTTERFLY_FL1:
    case animNumber_t::BOTH_BUTTERFLY_FR1:
    case animNumber_t::BOTH_FJSS_TR_BL:
    case animNumber_t::BOTH_FJSS_TL_BR:
    case animNumber_t::BOTH_FORCELEAP2_T__B_:
    case animNumber_t::BOTH_JUMPFLIPSLASHDOWN1: // #
    case animNumber_t::BOTH_JUMPFLIPSTABDOWN:   // #
    case animNumber_t::BOTH_JUMPATTACK6:
    case animNumber_t::BOTH_JUMPATTACK7:
    case animNumber_t::BOTH_ARIAL_LEFT:
    case animNumber_t::BOTH_ARIAL_RIGHT:
    case animNumber_t::BOTH_ARIAL_F1:
    case animNumber_t::BOTH_CARTWHEEL_LEFT:
    case animNumber_t::BOTH_CARTWHEEL_RIGHT:

    case animNumber_t::BOTH_FORCELONGLEAP_START:
    case animNumber_t::BOTH_FORCELONGLEAP_ATTACK:
    case animNumber_t::BOTH_FORCEWALLRUNFLIP_START:
    case animNumber_t::BOTH_FORCEWALLRUNFLIP_END:
    case animNumber_t::BOTH_FORCEWALLRUNFLIP_ALT:
    case animNumber_t::BOTH_FLIP_ATTACK7:
    case animNumber_t::BOTH_FLIP_HOLD7:
    case animNumber_t::BOTH_FLIP_LAND:
    case animNumber_t::BOTH_A7_SOULCAL:
        return true;
    default:
        break;
    }
    if (PM_InReboundJump(anim)) {
        return true;
    }
    if (PM_InReboundHold(anim)) {
        return true;
    }
    if (PM_InReboundRelease(anim)) {
        return true;
    }
    if (PM_InBackFlip(anim)) {
        return true;
    }
    return false;
}

extern void CG_PlayerLockedWeaponSpeech(int jumping);
bool PM_ForceJumpingUp(gentity_t* gent)
{
    if (!gent || !gent->client) {
        return false;
    }

    if (gent->NPC) {                                                                       // this is ONLY for the player
        if (player && player->client && player->client->ps.viewEntity == gent->s.number) { // okay to jump if an NPC controlled by the player
        }
        else {
            return false;
        }
    }

    if (!(gent->client->ps.forcePowersActive & Bit(forcePowers_t::FP_LEVITATION)) && gent->client->ps.forceJumpCharge) { // already jumped and let go
        return false;
    }

    if (PM_InSpecialJump(gent->client->ps.legsAnim)) {
        return false;
    }

    if (PM_InKnockDown(&gent->client->ps)) {
        return false;
    }

    if ((gent->s.number < MAX_CLIENTS || G_ControlledByPlayer(gent)) && in_camera) { // player can't use force powers in cinematic
        return false;
    }
    if (gent->client->ps.groundEntityNum == ENTITYNUM_NONE // in air
        && (Any(gent->client->ps.pm_flags & pmoveFlags_t::PMF_JUMPING) &&
            gent->client->ps.velocity[2] >
                0) // jumped & going up or at water surface///*(gent->client->ps.waterHeightLevel==WHL_SHOULDERS&&gent->client->usercmd.upmove>0) ||*/
        && gent->client->ps.forcePowerLevel[forcePowers_t::FP_LEVITATION] > forcePowerLevels_t::FORCE_LEVEL_0 // force-jump capable
        && !Any(gent->client->ps.pm_flags & pmoveFlags_t::PMF_TRIGGER_PUSHED))                                // not pushed by a trigger
    {
        if (Any(gent->flags & gentityFlags_t::FL_LOCK_PLAYER_WEAPONS)) // yes this locked weapons check also includes force powers, if we need a separate check
                                                                       // later I'll make one
        {
            CG_PlayerLockedWeaponSpeech(true);
            return false;
        }
        return true;
    }
    return false;
}

static void PM_JumpForDir(void)
{
    animNumber_t anim = animNumber_t::BOTH_JUMP1;
    if (pm->cmd.forwardmove > 0) {
        anim = animNumber_t::BOTH_JUMP1;
        pm->ps->pm_flags &= ~pmoveFlags_t::PMF_BACKWARDS_JUMP;
    }
    else if (pm->cmd.forwardmove < 0) {
        anim = animNumber_t::BOTH_JUMPBACK1;
        pm->ps->pm_flags |= pmoveFlags_t::PMF_BACKWARDS_JUMP;
    }
    else if (pm->cmd.rightmove > 0) {
        anim = animNumber_t::BOTH_JUMPRIGHT1;
        pm->ps->pm_flags &= ~pmoveFlags_t::PMF_BACKWARDS_JUMP;
    }
    else if (pm->cmd.rightmove < 0) {
        anim = animNumber_t::BOTH_JUMPLEFT1;
        pm->ps->pm_flags &= ~pmoveFlags_t::PMF_BACKWARDS_JUMP;
    }
    else {
        anim = animNumber_t::BOTH_JUMP1;
        pm->ps->pm_flags &= ~pmoveFlags_t::PMF_BACKWARDS_JUMP;
    }
    if (!PM_InDeathAnim()) {
        PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, anim, setAnimFlags_t::SETANIM_FLAG_OVERRIDE, 100); // Only blend over 100ms
    }
}

bool PM_GentCantJump(gentity_t* gent)
{ // FIXME: ugh, hacky, set a flag on NPC or something, please...
    if (gent && gent->client &&
        (gent->client->NPC_class == class_t::CLASS_ATST || gent->client->NPC_class == class_t::CLASS_GONK || gent->client->NPC_class == class_t::CLASS_MARK1 ||
         gent->client->NPC_class == class_t::CLASS_MARK2 || gent->client->NPC_class == class_t::CLASS_MOUSE ||
         gent->client->NPC_class == class_t::CLASS_PROBE || gent->client->NPC_class == class_t::CLASS_PROTOCOL ||
         gent->client->NPC_class == class_t::CLASS_R2D2 || gent->client->NPC_class == class_t::CLASS_R5D2 || gent->client->NPC_class == class_t::CLASS_SEEKER ||
         gent->client->NPC_class == class_t::CLASS_REMOTE || gent->client->NPC_class == class_t::CLASS_SENTRY)) {
        return true;
    }
    return false;
}

static bool PM_CheckJump(void)
{
    // Don't allow jump until all buttons are up
    if (Any(pm->ps->pm_flags & pmoveFlags_t::PMF_RESPAWNED)) {
        return false;
    }

    if (PM_InKnockDown(pm->ps) || PM_InRoll(pm->ps)) { // in knockdown
        return false;
    }

    if (PM_GentCantJump(pm->gent)) {
        return false;
    }

    if (PM_KickingAnim(pm->ps->legsAnim) && !PM_InAirKickingAnim(pm->ps->legsAnim)) { // can't jump when in a kicking anim
        return false;
    }
    /*
    if ( Any( pm->cmd.buttons & BUTTON_FORCEJUMP ) )
    {
        pm->ps->pm_flags |= pmoveFlags_t::PMF_JUMP_HELD;
    }
    */

#if METROID_JUMP
    if ((pm->ps->clientNum < MAX_CLIENTS || PM_ControlledByPlayer()) && pm->gent && pm->gent->client &&
        (pm->gent->client->NPC_class == class_t::CLASS_BOBAFETT ||
         pm->gent->client->NPC_class == class_t::CLASS_ROCKETTROOPER)) {                                             // player playing as boba fett
        if (pm->cmd.upmove > 0) {                                                                                    // turn on/go up
            if (pm->ps->groundEntityNum == ENTITYNUM_NONE && !Any(pm->ps->pm_flags & pmoveFlags_t::PMF_JUMP_HELD)) { // double-tap - must activate while in air
                if (!JET_Flying(pm->gent)) {
                    JET_FlyStart(pm->gent);
                }
            }
        }
        else if (pm->cmd.upmove < 0) { // turn it off (or should we just go down)?
            /*
            if ( JET_Flying( pm->gent ) )
            {
                JET_FlyStop( pm->gent );
            }
            */
        }
    }
    else if (pm->waterlevel < 3) //|| (pm->ps->waterHeightLevel==waterHeightLevel_t::WHL_SHOULDERS&&pm->cmd.upmove>0) )
    {
        if (pm->ps->gravity > 0) { // can't do this in zero-G
            if (pm->ps->legsAnim == animNumber_t::BOTH_FORCELONGLEAP_START || pm->ps->legsAnim == animNumber_t::BOTH_FORCELONGLEAP_ATTACK ||
                pm->ps->legsAnim == animNumber_t::BOTH_FORCELONGLEAP_LAND) { // in the middle of a force long-jump
                /*
                if ( pm->ps->groundEntityNum == ENTITYNUM_NONE
                    && pm->cmd.upmove > 0
                    && pm->cmd.forwardmove > 0 )
                */
                if ((pm->ps->legsAnim == animNumber_t::BOTH_FORCELONGLEAP_START || pm->ps->legsAnim == animNumber_t::BOTH_FORCELONGLEAP_ATTACK) &&
                    pm->ps->legsAnimTimer > 0) { // in the air
                    // FIXME: need an actual set time so it doesn't matter when the attack happens
                    // FIXME: make sure we don't jump further than force jump 3 allows
                    vec3_t jFwdAngs, jFwdVec;
                    VectorSet(jFwdAngs, 0, pm->ps->viewangles[YAW], 0);
                    AngleVectors(jFwdAngs, jFwdVec, nullptr, nullptr);
                    float oldZVel = pm->ps->velocity[2];
                    if (pm->ps->legsAnimTimer > 150 && oldZVel < 0) {
                        oldZVel = 0;
                    }
                    VectorScale(jFwdVec, FORCE_LONG_LEAP_SPEED, pm->ps->velocity);
                    pm->ps->velocity[2] = oldZVel;
                    pm->ps->pm_flags |= pmoveFlags_t::PMF_JUMP_HELD;
                    pm->ps->pm_flags |= pmoveFlags_t::PMF_JUMPING | pmoveFlags_t::PMF_SLOW_MO_FALL;
                    pm->ps->forcePowersActive |= Bit(forcePowers_t::FP_LEVITATION);
                    return true;
                }
                else { // landing-slide
                    if (pm->ps->legsAnim == animNumber_t::BOTH_FORCELONGLEAP_START ||
                        pm->ps->legsAnim == animNumber_t::BOTH_FORCELONGLEAP_ATTACK) { // still in start anim, but it's run out
                        pm->ps->forcePowersActive |= Bit(forcePowers_t::FP_LEVITATION);
                        if (pm->ps->groundEntityNum ==
                            ENTITYNUM_NONE) { // still in air?
                                              // hold it for another 50ms
                                              // PM_SetAnim( pm, setAnimParts_t::SETANIM_BOTH, animNumber_t::BOTH_FORCELONGLEAP_START,
                                              // setAnimFlags_t::SETANIM_FLAG_OVERRIDE|setAnimFlags_t::SETANIM_FLAG_HOLD );
                        }
                    }
                    else { // in land-slide anim
                           // FIXME: force some forward movement?  Less if holding back?
                    }
                    if (pm->ps->groundEntityNum == ENTITYNUM_NONE  // still in air
                        && pm->ps->origin[2] < pm->ps->jumpZStart) // dropped below original jump start
                    {                                              // slow down
                        pm->ps->velocity[0] *= 0.75f;
                        pm->ps->velocity[1] *= 0.75f;
                        if ((pm->ps->velocity[0] + pm->ps->velocity[1]) * 0.5f <= 10.0f) { // falling straight down
                            PM_SetAnim(pm, setAnimParts_t::SETANIM_BOTH, animNumber_t::BOTH_FORCEINAIR1, setAnimFlags_t::SETANIM_FLAG_OVERRIDE);
                        }
                    }
                    return false;
                }
            }
            else if ((pm->ps->clientNum < MAX_CLIENTS || PM_ControlledByPlayer())                                  // player-only for now
                     && pm->cmd.upmove > 0                                                                         // trying to jump
                     && pm->ps->forcePowerLevel[forcePowers_t::FP_LEVITATION] >= forcePowerLevels_t::FORCE_LEVEL_3 // force jump 3 or better
                     && pm->ps->forcePower >= FORCE_LONGJUMP_POWER                                                 // this costs 20 force to do
                     && (pm->ps->forcePowersActive & Bit(forcePowers_t::FP_SPEED))                                 // force-speed is on
                     && pm->cmd.forwardmove > 0                                                                    // pushing forward
                     && !pm->cmd.rightmove                                                                         // not strafing
                     && pm->ps->groundEntityNum != ENTITYNUM_NONE                                                  // not in mid-air
                     && !Any(pm->ps->pm_flags & pmoveFlags_t::PMF_JUMP_HELD)
                     //&& (float)(level.time-pm->ps->lastStationary) >= (3000.0f*g_timescale->value)//have to have a 3 second running start - relative to force
                     // speed slowdown
                     && (level.time - pm->ps->forcePowerDebounce[forcePowers_t::FP_SPEED]) <=
                            250     // have to have just started the force speed within the last half second
                     && pm->gent) { // start a force long-jump!
                vec3_t jFwdAngs, jFwdVec;
                // BOTH_FORCELONGLEAP_ATTACK if holding attack, too?
                PM_SetAnim(pm, setAnimParts_t::SETANIM_BOTH, animNumber_t::BOTH_FORCELONGLEAP_START,
                           setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD);
                VectorSet(jFwdAngs, 0, pm->ps->viewangles[YAW], 0);
                AngleVectors(jFwdAngs, jFwdVec, nullptr, nullptr);
                VectorScale(jFwdVec, FORCE_LONG_LEAP_SPEED, pm->ps->velocity);
                pm->ps->velocity[2] = 320;
                pml.groundPlane = false;
                pml.walking = false;
                pm->ps->groundEntityNum = ENTITYNUM_NONE;
                pm->ps->jumpZStart = pm->ps->origin[2];
                pm->ps->pm_flags |= pmoveFlags_t::PMF_JUMP_HELD;
                pm->ps->pm_flags |= pmoveFlags_t::PMF_JUMPING | pmoveFlags_t::PMF_SLOW_MO_FALL;
                // start force jump
                pm->ps->forcePowersActive |= Bit(forcePowers_t::FP_LEVITATION);
                pm->cmd.upmove = 0;
                // keep track of force jump stat
                if (pm->ps->clientNum == 0) {
                    if (pm->gent && pm->gent->client) {
                        pm->gent->client->sess.missionStats.forceUsed[forcePowers_t::FP_LEVITATION]++;
                    }
                }
                G_SoundOnEnt(pm->gent, sound::SoundClass::Force, sound::Slot::None, "sound/weapons/force/jump.wav");
                WP_ForcePowerStop(pm->gent, forcePowers_t::FP_SPEED);
                WP_ForcePowerDrain(pm->gent, forcePowers_t::FP_LEVITATION, FORCE_LONGJUMP_POWER); // drain the required force power
                G_StartMatrixEffect(pm->gent, matrixEffectFlags_t::MEF_NONE, pm->ps->legsAnimTimer + 500);
                return true;
            }
            else if (PM_InCartwheel(pm->ps->legsAnim) || PM_InButterfly(pm->ps->legsAnim)) { // can't keep jumping up in cartwheels, ariels and butterflies
            }
            // FIXME: still able to pogo-jump...
            else if (PM_ForceJumpingUp(pm->gent) &&
                     Any(pm->ps->pm_flags & pmoveFlags_t::PMF_JUMP_HELD)) //||pm->ps->waterHeightLevel==waterHeightLevel_t::WHL_SHOULDERS) )
            {                                                             // force jumping && holding jump
                /*
                if ( !pm->ps->forceJumpZStart && (pm->ps->waterHeightLevel==waterHeightLevel_t::WHL_SHOULDERS&&pm->cmd.upmove>0) )
                {
                    pm->ps->forceJumpZStart = pm->ps->origin[2];
                }
                */
                float curHeight = pm->ps->origin[2] - pm->ps->forceJumpZStart;
                // check for max force jump level and cap off & cut z vel
                if ((curHeight <= forceJumpHeight[forcePowerLevels_t::FORCE_LEVEL_0] || // still below minimum jump height
                     (pm->ps->forcePower && pm->cmd.upmove >= 10)) &&                   ////still have force power available and still trying to jump up
                    curHeight < forceJumpHeight[pm->ps->forcePowerLevel[forcePowers_t::FP_LEVITATION]]) // still below maximum jump height
                {                                                                                       // can still go up
                    // FIXME: after a certain amount of time of held jump, play force jump sound and flip if a dir is being held
                    // FIXME: if hit a wall... should we cut velocity or allow them to slide up it?
                    // FIXME: constantly drain force power at a rate by which the usage for maximum height would use up the full cost of force jump
                    if (curHeight > forceJumpHeight[forcePowerLevels_t::FORCE_LEVEL_0]) {     // passed normal jump height  *2?
                        if (!(pm->ps->forcePowersActive & Bit(forcePowers_t::FP_LEVITATION))) // haven't started forcejump yet
                        {
                            // start force jump
                            pm->ps->forcePowersActive |= Bit(forcePowers_t::FP_LEVITATION);
                            if (pm->gent) {
                                G_SoundOnEnt(pm->gent, sound::SoundClass::Force, sound::Slot::None, "sound/weapons/force/jump.wav");
                                // keep track of force jump stat
                                if (pm->ps->clientNum == 0 && pm->gent->client) {
                                    pm->gent->client->sess.missionStats.forceUsed[forcePowers_t::FP_LEVITATION]++;
                                }
                            }
                            // play flip
                            // FIXME: do this only when they stop the jump (below) or when they're just about to hit the peak of the jump
                            if (PM_InAirKickingAnim(pm->ps->legsAnim) && pm->ps->legsAnimTimer) { // still in kick
                            }
                            else if ((pm->cmd.forwardmove || pm->cmd.rightmove) && // pushing in a dir
                                                                                   // pm->ps->legsAnim != animNumber_t::BOTH_ARIAL_F1 &&//not already flipping
                                     pm->ps->legsAnim != animNumber_t::BOTH_FLIP_F && pm->ps->legsAnim != animNumber_t::BOTH_FLIP_B &&
                                     pm->ps->legsAnim != animNumber_t::BOTH_FLIP_R && pm->ps->legsAnim != animNumber_t::BOTH_FLIP_L &&
                                     pm->ps->legsAnim != animNumber_t::BOTH_ALORA_FLIP_1 && pm->ps->legsAnim != animNumber_t::BOTH_ALORA_FLIP_2 &&
                                     pm->ps->legsAnim != animNumber_t::BOTH_ALORA_FLIP_3 && cg.renderingThirdPerson // third person only
                                     && !cg.zoomMode                                                                // not zoomed in
                                     && !Any(pm->ps->saber[0].saberFlags & saberFlags_t::SFL_NO_FLIPS)              // okay to do flips with this saber
                                     &&
                                     (!pm->ps->dualSabers || !Any(pm->ps->saber[1].saberFlags & saberFlags_t::SFL_NO_FLIPS)) // okay to do flips with this saber
                            ) { // FIXME: this could end up playing twice if the jump is very long...
                                animNumber_t anim = animNumber_t::BOTH_FORCEINAIR1;
                                setAnimParts_t parts = setAnimParts_t::SETANIM_BOTH;

                                if (pm->cmd.forwardmove > 0) {
                                    /*
                                    if ( pm->ps->forcePowerLevel[forcePowers_t::FP_LEVITATION] < forcePowerLevels_t::FORCE_LEVEL_2 )
                                    {
                                        anim = animNumber_t::BOTH_ARIAL_F1;
                                    }
                                    else
                                    */
                                    if (pm->gent && pm->gent->client && pm->gent->client->NPC_class == class_t::CLASS_ALORA && Q_irand(0, 3)) {
                                        anim = Q_irand(animNumber_t::BOTH_ALORA_FLIP_1, animNumber_t::BOTH_ALORA_FLIP_3);
                                    }
                                    else {
                                        anim = animNumber_t::BOTH_FLIP_F;
                                    }
                                }
                                else if (pm->cmd.forwardmove < 0) {
                                    anim = animNumber_t::BOTH_FLIP_B;
                                }
                                else if (pm->cmd.rightmove > 0) {
                                    anim = animNumber_t::BOTH_FLIP_R;
                                }
                                else if (pm->cmd.rightmove < 0) {
                                    anim = animNumber_t::BOTH_FLIP_L;
                                }
                                if (pm->ps->weaponTime) { // FIXME: really only care if we're in a saber attack anim...
                                    parts = setAnimParts_t::SETANIM_LEGS;
                                }

                                PM_SetAnim(pm, parts, anim, setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD);
                            }
                            else if (pm->ps->forcePowerLevel[forcePowers_t::FP_LEVITATION] >
                                     forcePowerLevels_t::FORCE_LEVEL_1) { // FIXME: really want to know how far off ground we are, probably...
                                vec3_t facingFwd, facingRight, facingAngles = {0, pm->ps->viewangles[YAW], 0};
                                std::optional<animNumber_t> anim;
                                AngleVectors(facingAngles, facingFwd, facingRight, nullptr);
                                float dotR = DotProduct(facingRight, pm->ps->velocity);
                                float dotF = DotProduct(facingFwd, pm->ps->velocity);
                                if (Q_fabsf(dotR) > Q_fabsf(dotF) * 1.5) {
                                    if (dotR > 150) {
                                        anim = animNumber_t::BOTH_FORCEJUMPRIGHT1;
                                    }
                                    else if (dotR < -150) {
                                        anim = animNumber_t::BOTH_FORCEJUMPLEFT1;
                                    }
                                }
                                else {
                                    if (dotF > 150) {
                                        anim = animNumber_t::BOTH_FORCEJUMP1;
                                    }
                                    else if (dotF < -150) {
                                        anim = animNumber_t::BOTH_FORCEJUMPBACK1;
                                    }
                                }
                                if (anim) {
                                    setAnimParts_t parts = setAnimParts_t::SETANIM_BOTH;
                                    if (pm->ps->weaponTime) { // FIXME: really only care if we're in a saber attack anim...
                                        parts = setAnimParts_t::SETANIM_LEGS;
                                    }

                                    PM_SetAnim(pm, parts, *anim, setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD);
                                }
                            }
                        }
                        else {
                            if (!pm->ps->legsAnimTimer) { // not in the middle of a legsAnim
                                animNumber_t anim = pm->ps->legsAnim;
                                std::optional<animNumber_t> newAnim;
                                switch (anim) {
                                case animNumber_t::BOTH_FORCEJUMP1:
                                    newAnim = animNumber_t::BOTH_FORCELAND1; // animNumber_t::BOTH_FORCEINAIR1;
                                    break;
                                case animNumber_t::BOTH_FORCEJUMPBACK1:
                                    newAnim = animNumber_t::BOTH_FORCELANDBACK1; // animNumber_t::BOTH_FORCEINAIRBACK1;
                                    break;
                                case animNumber_t::BOTH_FORCEJUMPLEFT1:
                                    newAnim = animNumber_t::BOTH_FORCELANDLEFT1; // animNumber_t::BOTH_FORCEINAIRLEFT1;
                                    break;
                                case animNumber_t::BOTH_FORCEJUMPRIGHT1:
                                    newAnim = animNumber_t::BOTH_FORCELANDRIGHT1; // animNumber_t::BOTH_FORCEINAIRRIGHT1;
                                    break;
                                default:
                                    break;
                                }
                                if (newAnim) {
                                    setAnimParts_t parts = setAnimParts_t::SETANIM_BOTH;
                                    if (pm->ps->weaponTime) { // FIXME: really only care if we're in a saber attack anim...
                                        parts = setAnimParts_t::SETANIM_LEGS;
                                    }

                                    PM_SetAnim(pm, parts, *newAnim, setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD);
                                }
                            }
                        }
                    }

                    // need to scale this down, start with height velocity (based on max force jump height) and scale down to regular jump vel
                    pm->ps->velocity[2] = (forceJumpHeight[pm->ps->forcePowerLevel[forcePowers_t::FP_LEVITATION]] - curHeight) /
                                          forceJumpHeight[pm->ps->forcePowerLevel[forcePowers_t::FP_LEVITATION]] *
                                          forceJumpStrength[pm->ps->forcePowerLevel[forcePowers_t::FP_LEVITATION]]; // JUMP_VELOCITY;
                    pm->ps->velocity[2] /= 10;
                    pm->ps->velocity[2] += JUMP_VELOCITY;
                    pm->ps->pm_flags |= pmoveFlags_t::PMF_JUMP_HELD;
                }
                else if (curHeight > forceJumpHeight[forcePowerLevels_t::FORCE_LEVEL_0] &&
                         curHeight < forceJumpHeight[pm->ps->forcePowerLevel[forcePowers_t::FP_LEVITATION]] -
                                         forceJumpHeight[forcePowerLevels_t::FORCE_LEVEL_0]) { // still have some headroom, don't totally stop it
                    if (pm->ps->velocity[2] > JUMP_VELOCITY) {
                        pm->ps->velocity[2] = JUMP_VELOCITY;
                    }
                }
                else {
                    pm->ps->velocity[2] = 0;
                }
                pm->cmd.upmove = 0;
                return false;
            }
        }
    }

#endif

    // Not jumping
    if (pm->cmd.upmove < 10) {
        return false;
    }

    // must wait for jump to be released
    if (Any(pm->ps->pm_flags & pmoveFlags_t::PMF_JUMP_HELD)) {
        // clear upmove so cmdscale doesn't lower running speed
        pm->cmd.upmove = 0;
        return false;
    }

    if (pm->ps->gravity <= 0) { // in low grav, you push in the dir you're facing as long as there is something behind you to shove off of
        vec3_t forward, back;
        trace_t trace;

        AngleVectors(pm->ps->viewangles, forward, nullptr, nullptr);
        VectorMA(pm->ps->origin, -8, forward, back);
        pm->trace(&trace, pm->ps->origin, pm->mins, pm->maxs, back, pm->ps->clientNum,
                  pm->tracemask & ~(contentsFlags_t::CONTENTS_PLAYERCLIP | contentsFlags_t::CONTENTS_MONSTERCLIP), EG2_Collision::G2_NOCOLLIDE);

        pm->cmd.upmove = 0;

        if (trace.fraction < 1.0f) {
            VectorMA(pm->ps->velocity, JUMP_VELOCITY / 2, forward, pm->ps->velocity);
            // FIXME: kicking off wall anim?  At least check what anim we're in?
            PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_FORCEJUMP1,
                       setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD | setAnimFlags_t::SETANIM_FLAG_RESTART);
        }
        else { // else no surf close enough to push off of
            return false;
        }

        if (pm->ps->groundEntityNum == ENTITYNUM_NONE) { // need to set some things and return
            // Jumping
            pm->ps->forceJumpZStart = 0;
            pml.groundPlane = false;
            pml.walking = false;
            pm->ps->pm_flags |= (pmoveFlags_t::PMF_JUMPING | pmoveFlags_t::PMF_JUMP_HELD);
            pm->ps->groundEntityNum = ENTITYNUM_NONE;
            pm->ps->jumpZStart = pm->ps->origin[2];

            if (pm->gent) {
                if (!Q3_TaskIDPending(pm->gent, taskID_t::TID_CHAN_VOICE)) {
                    PM_AddEvent(entity_event_t::EV_JUMP);
                }
            }
            else {
                PM_AddEvent(entity_event_t::EV_JUMP);
            }

            return true;
        } // else no surf close enough to push off of
    }
    else if (pm->cmd.upmove > 0                                                                           // want to jump
             && pm->waterlevel < 2                                                                        // not in water above ankles
             && pm->ps->forcePowerLevel[forcePowers_t::FP_LEVITATION] > forcePowerLevels_t::FORCE_LEVEL_0 // have force jump ability
             && !Any(pm->ps->pm_flags & pmoveFlags_t::PMF_JUMP_HELD)                                      // not holding jump from a previous jump
             //&& !PM_InKnockDown( pm->ps )//not in a knockdown
             && pm->ps->forceRageRecoveryTime < pm->cmd.serverTime                            // not in a force Rage recovery period
             && pm->gent && WP_ForcePowerAvailable(pm->gent, forcePowers_t::FP_LEVITATION, 0) // have enough force power to jump
             && ((pm->ps->clientNum && !PM_ControlledByPlayer()) ||
                 ((pm->ps->clientNum < MAX_CLIENTS || PM_ControlledByPlayer()) && cg.renderingThirdPerson && !cg.zoomMode &&
                  !Any(pm->gent->flags & gentityFlags_t::FL_LOCK_PLAYER_WEAPONS)))) // yes this locked weapons check also includes force powers, if we need a
                                                                                    // separate check later I'll make one
    {
        if (pm->gent->NPC && pm->gent->NPC->rank != rank_t::RANK_CREWMAN &&
            pm->gent->NPC->rank <= rank_t::RANK_LT_JG) { // reborn who are not acrobats can't do any of these acrobatics
                                                         // FIXME: extern these abilities in the .npc file!
        }
        else if (pm->ps->groundEntityNum != ENTITYNUM_NONE) { // on the ground
            // check for left-wall and right-wall special jumps
            std::optional<animNumber_t> anim;
            float vertPush = 0;
            int forcePowerCostOverride = 0;

            // Cartwheels/ariels/butterflies
            if ((pm->ps->weapon == weapon_t::WP_SABER && G_TryingCartwheel(pm->gent, &pm->cmd) /*Any(pm->cmd.buttons&buttonFlags_t::BUTTON_FORCE_FOCUS)*/ &&
                 Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ATTACK)) // using saber and holding focus + attack
                //					  ||(pm->ps->weapon!=weapon_t::WP_SABER&&(Any(pm->cmd.buttons&buttonFlags_t::BUTTON_ATTACK)||Any(pm->cmd.buttons&buttonFlags_t::BUTTON_ALT_ATTACK))
                //) )//using any other weapon and hitting either attack button
                && (((pm->ps->clientNum >= MAX_CLIENTS && !PM_ControlledByPlayer()) && pm->cmd.upmove > 0 &&
                     pm->ps->velocity[2] >= 0) // jumping NPC, going up already
                    || ((pm->ps->clientNum < MAX_CLIENTS || PM_ControlledByPlayer()) &&
                        G_TryingCartwheel(pm->gent, &pm->cmd) /*Any(pm->cmd.buttons&buttonFlags_t::BUTTON_FORCE_FOCUS)*/)) // focus-holding player
                && G_EnoughPowerForSpecialMove(pm->ps->forcePower,
                                               SABER_ALT_ATTACK_POWER_LR) /*pm->ps->forcePower >= SABER_ALT_ATTACK_POWER_LR*/) // have enough power
            {                                                                                                                  // holding attack and jumping
                if (pm->cmd.rightmove > 0) {
                    // If they're using the staff we do different anims.
                    if (pm->ps->saberAnimLevel == saber_styles_t::SS_STAFF && pm->ps->weapon == weapon_t::WP_SABER) {
                        if ((pm->ps->clientNum >= MAX_CLIENTS && !PM_ControlledByPlayer()) ||
                            pm->ps->forcePowerLevel[forcePowers_t::FP_LEVITATION] > forcePowerLevels_t::FORCE_LEVEL_2) {
                            anim = animNumber_t::BOTH_BUTTERFLY_RIGHT;
                            forcePowerCostOverride = G_CostForSpecialMove(SABER_ALT_ATTACK_POWER_LR);
                        }
                    }
                    else if ((pm->ps->clientNum >= MAX_CLIENTS && !PM_ControlledByPlayer()) ||
                             pm->ps->forcePowerLevel[forcePowers_t::FP_LEVITATION] > forcePowerLevels_t::FORCE_LEVEL_1) {
                        if (!Any(pm->ps->saber[0].saberFlags & saberFlags_t::SFL_NO_CARTWHEELS) &&
                            (!pm->ps->dualSabers ||
                             !Any(pm->ps->saber[1].saberFlags & saberFlags_t::SFL_NO_CARTWHEELS))) { // okay to do cartwheels with this saber
                            if (pm->ps->clientNum < MAX_CLIENTS || PM_ControlledByPlayer()) {        // player: since we're on the ground, always do a cartwheel
                                /*
                                anim = animNumber_t::BOTH_CARTWHEEL_RIGHT;
                                forcePowerCostOverride = G_CostForSpecialMove( SABER_ALT_ATTACK_POWER_LR );
                                */
                            }
                            else {
                                vertPush = JUMP_VELOCITY;
                                if (Q_irand(0, 1)) {
                                    anim = animNumber_t::BOTH_ARIAL_RIGHT;
                                    forcePowerCostOverride = G_CostForSpecialMove(SABER_ALT_ATTACK_POWER_LR);
                                }
                                else {
                                    anim = animNumber_t::BOTH_CARTWHEEL_RIGHT;
                                    forcePowerCostOverride = G_CostForSpecialMove(SABER_ALT_ATTACK_POWER_LR);
                                }
                            }
                        }
                    }
                }
                else if (pm->cmd.rightmove < 0) {
                    // If they're using the staff we do different anims.
                    if (pm->ps->saberAnimLevel == saber_styles_t::SS_STAFF && pm->ps->weapon == weapon_t::WP_SABER) {
                        if ((pm->ps->clientNum >= MAX_CLIENTS && !PM_ControlledByPlayer()) ||
                            pm->ps->forcePowerLevel[forcePowers_t::FP_LEVITATION] > forcePowerLevels_t::FORCE_LEVEL_2) {
                            anim = animNumber_t::BOTH_BUTTERFLY_LEFT;
                            forcePowerCostOverride = G_CostForSpecialMove(SABER_ALT_ATTACK_POWER_LR);
                        }
                    }
                    else if ((pm->ps->clientNum >= MAX_CLIENTS && !PM_ControlledByPlayer()) ||
                             pm->ps->forcePowerLevel[forcePowers_t::FP_LEVITATION] > forcePowerLevels_t::FORCE_LEVEL_1) {
                        if (!Any(pm->ps->saber[0].saberFlags & saberFlags_t::SFL_NO_CARTWHEELS) &&
                            (!pm->ps->dualSabers ||
                             !Any(pm->ps->saber[1].saberFlags & saberFlags_t::SFL_NO_CARTWHEELS))) { // okay to do cartwheels with this saber
                            if (pm->ps->clientNum < MAX_CLIENTS || PM_ControlledByPlayer()) {        // player: since we're on the ground, always do a cartwheel
                                /*
                                anim = animNumber_t::BOTH_CARTWHEEL_LEFT;
                                forcePowerCostOverride = G_CostForSpecialMove( SABER_ALT_ATTACK_POWER_LR );
                                */
                            }
                            else {
                                vertPush = JUMP_VELOCITY;
                                if (Q_irand(0, 1)) {
                                    anim = animNumber_t::BOTH_ARIAL_LEFT;
                                    forcePowerCostOverride = G_CostForSpecialMove(SABER_ALT_ATTACK_POWER_LR);
                                }
                                else {
                                    anim = animNumber_t::BOTH_CARTWHEEL_LEFT;
                                    forcePowerCostOverride = G_CostForSpecialMove(SABER_ALT_ATTACK_POWER_LR);
                                }
                            }
                        }
                    }
                }
            }
            else if (pm->cmd.rightmove > 0 && pm->ps->forcePowerLevel[forcePowers_t::FP_LEVITATION] > forcePowerLevels_t::FORCE_LEVEL_1) { // strafing right
                if (pm->cmd.forwardmove > 0) {                                                                                             // wall-run
                    if (!Any(pm->ps->saber[0].saberFlags & saberFlags_t::SFL_NO_WALL_RUNS) &&
                        (!pm->ps->dualSabers || !Any(pm->ps->saber[1].saberFlags & saberFlags_t::SFL_NO_WALL_RUNS))) { // okay to do wall-runs with this saber
                        vertPush = forceJumpStrength[forcePowerLevels_t::FORCE_LEVEL_2] / 2.0f;
                        anim = animNumber_t::BOTH_WALL_RUN_RIGHT;
                    }
                }
                else if (pm->cmd.forwardmove == 0) { // wall-flip
                    if (!Any(pm->ps->saber[0].saberFlags & saberFlags_t::SFL_NO_WALL_FLIPS) &&
                        (!pm->ps->dualSabers || !Any(pm->ps->saber[1].saberFlags & saberFlags_t::SFL_NO_WALL_FLIPS))) { // okay to do wall-flips with this saber
                        vertPush = forceJumpStrength[forcePowerLevels_t::FORCE_LEVEL_2] / 2.25f;
                        anim = animNumber_t::BOTH_WALL_FLIP_RIGHT;
                    }
                }
            }
            else if (pm->cmd.rightmove < 0 && pm->ps->forcePowerLevel[forcePowers_t::FP_LEVITATION] > forcePowerLevels_t::FORCE_LEVEL_1) { // strafing left
                if (pm->cmd.forwardmove > 0) {                                                                                             // wall-run
                    if (!Any(pm->ps->saber[0].saberFlags & saberFlags_t::SFL_NO_WALL_RUNS) &&
                        (!pm->ps->dualSabers || !Any(pm->ps->saber[1].saberFlags & saberFlags_t::SFL_NO_WALL_RUNS))) { // okay to do wall-runs with this saber
                        vertPush = forceJumpStrength[forcePowerLevels_t::FORCE_LEVEL_2] / 2.0f;
                        anim = animNumber_t::BOTH_WALL_RUN_LEFT;
                    }
                }
                else if (pm->cmd.forwardmove == 0) { // wall-flip
                    if (!Any(pm->ps->saber[0].saberFlags & saberFlags_t::SFL_NO_WALL_FLIPS) &&
                        (!pm->ps->dualSabers || !Any(pm->ps->saber[1].saberFlags & saberFlags_t::SFL_NO_WALL_FLIPS))) { // okay to do wall-flips with this saber
                        vertPush = forceJumpStrength[forcePowerLevels_t::FORCE_LEVEL_2] / 2.25f;
                        anim = animNumber_t::BOTH_WALL_FLIP_LEFT;
                    }
                }
            }
            else if (                       /*pm->ps->clientNum >= MAX_CLIENTS//not the player
                                      && !PM_ControlledByPlayer() //not controlled by player
                                      &&*/ pm->cmd.forwardmove > 0 // pushing forward
                     && pm->ps->forcePowerLevel[forcePowers_t::FP_LEVITATION] > forcePowerLevels_t::FORCE_LEVEL_1) // have jump 2 or higher
            {                                                                                                      // step off wall, flip backwards
                if (VectorLengthSquared(pm->ps->velocity) >
                    40000 /*200*200*/) { // have to be moving... FIXME: make sure it's opposite the wall... or at least forward?
                    if (pm->ps->forcePowerLevel[forcePowers_t::FP_LEVITATION] > forcePowerLevels_t::FORCE_LEVEL_2) { // run all the way up wwall
                        if (!Any(pm->ps->saber[0].saberFlags & saberFlags_t::SFL_NO_WALL_RUNS) &&
                            (!pm->ps->dualSabers ||
                             !Any(pm->ps->saber[1].saberFlags & saberFlags_t::SFL_NO_WALL_RUNS))) { // okay to do wall-runs with this saber
                            vertPush = forceJumpStrength[forcePowerLevels_t::FORCE_LEVEL_2] / 2.0f;
                            anim = animNumber_t::BOTH_FORCEWALLRUNFLIP_START;
                        }
                    }
                    else { // run just a couple steps up
                        if (!Any(pm->ps->saber[0].saberFlags & saberFlags_t::SFL_NO_WALL_FLIPS) &&
                            (!pm->ps->dualSabers ||
                             !Any(pm->ps->saber[1].saberFlags & saberFlags_t::SFL_NO_WALL_FLIPS))) { // okay to do wall-flips with this saber
                            vertPush = forceJumpStrength[forcePowerLevels_t::FORCE_LEVEL_2] / 2.25f;
                            anim = animNumber_t::BOTH_WALL_FLIP_BACK1;
                        }
                    }
                }
            }
            else if (pm->cmd.forwardmove < 0                                  // pushing back
                                                                              //&& pm->ps->clientNum//not the player
                     && !Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ATTACK)) // not attacking
            {                                   // back-jump does backflip... FIXME: always?!  What about just doing a normal jump backwards?
                if (pm->ps->velocity[2] >= 0) { // must be going up already
                    if (!Any(pm->ps->saber[0].saberFlags & saberFlags_t::SFL_NO_FLIPS) &&
                        (!pm->ps->dualSabers || !Any(pm->ps->saber[1].saberFlags & saberFlags_t::SFL_NO_FLIPS))) { // okay to do backstabs with this saber
                        vertPush = JUMP_VELOCITY;
                        if (pm->gent->client && pm->gent->client->NPC_class == class_t::CLASS_ALORA && !Q_irand(0, 2)) {
                            anim = animNumber_t::BOTH_ALORA_FLIP_B;
                        }
                        else {
                            anim = PM_PickAnim(pm->gent, animNumber_t::BOTH_FLIP_BACK1, animNumber_t::BOTH_FLIP_BACK3);
                        }
                    }
                }
            }
            else if (VectorLengthSquared(pm->ps->velocity) < 256 /*16 squared*/) { // not moving
                if (pm->ps->weapon == weapon_t::WP_SABER && Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ATTACK)) {
                    saberMoveName_t overrideJumpAttackUpMove = saberMoveName_t::LS_INVALID;
                    if (pm->ps->saber[0].jumpAtkUpMove != saberMoveName_t::LS_INVALID) {
                        if (pm->ps->saber[0].jumpAtkUpMove != saberMoveName_t::LS_NONE) { // actually overriding
                            overrideJumpAttackUpMove = pm->ps->saber[0].jumpAtkUpMove;
                        }
                        else if (pm->ps->dualSabers &&
                                 pm->ps->saber[1].jumpAtkUpMove > saberMoveName_t::LS_NONE) { // would be cancelling it, but check the second saber, too
                            overrideJumpAttackUpMove = pm->ps->saber[1].jumpAtkUpMove;
                        }
                        else { // nope, just cancel it
                            overrideJumpAttackUpMove = saberMoveName_t::LS_NONE;
                        }
                    }
                    else if (pm->ps->dualSabers && pm->ps->saber[1].jumpAtkUpMove != saberMoveName_t::LS_INVALID) { // first saber not overridden, check second
                        overrideJumpAttackUpMove = pm->ps->saber[0].jumpAtkUpMove;
                    }
                    if (overrideJumpAttackUpMove != saberMoveName_t::LS_INVALID) { // do this move instead
                        if (overrideJumpAttackUpMove != saberMoveName_t::LS_NONE) {
                            anim = saberMoveData[overrideJumpAttackUpMove].animToUse;
                        }
                    }
                    else if (pm->ps->saberAnimLevel == saber_styles_t::SS_MEDIUM) {
                        /*
                        //Only tavion does these now
                        if ( pm->ps->clientNum && Q_irand( 0, 1 ) )
                        {//butterfly... FIXME: does direction matter?
                            vertPush = JUMP_VELOCITY;
                            if ( Q_irand( 0, 1 ) )
                            {
                                anim = animNumber_t::BOTH_BUTTERFLY_LEFT;
                            }
                            else
                            {
                                anim = animNumber_t::BOTH_BUTTERFLY_RIGHT;
                            }
                        }
                        else
                        */
                        if (pm->ps->clientNum >= MAX_CLIENTS && !PM_ControlledByPlayer()) // NOTE: pretty much useless, so player never does these
                        {                                                                 // jump-spin FIXME: does direction matter?
                            vertPush = forceJumpStrength[forcePowerLevels_t::FORCE_LEVEL_2] / 1.5f;
                            if (pm->gent->client && pm->gent->client->NPC_class == class_t::CLASS_ALORA) {
                                anim = animNumber_t::BOTH_ALORA_SPIN;
                            }
                            else {
                                anim = Q_irand(animNumber_t::BOTH_FJSS_TR_BL, animNumber_t::BOTH_FJSS_TL_BR);
                            }
                        }
                    }
                }
            }

            if (anim && PM_HasAnimation(pm->gent, *anim)) {
                vec3_t fwd, right, traceto, mins = {pm->mins[0], pm->mins[1], 0}, maxs = {pm->maxs[0], pm->maxs[1], 24},
                                            fwdAngles = {0, pm->ps->viewangles[YAW], 0};
                trace_t trace;
                bool doTrace = false;
                contentsFlags_t contents = contentsFlags_t::CONTENTS_SOLID;

                AngleVectors(fwdAngles, fwd, right, nullptr);

                // trace-check for a wall, if necc.
                switch (*anim) {
                case animNumber_t::BOTH_WALL_FLIP_LEFT:
                    if (g_debugMelee->integer) {
                        contents |= contentsFlags_t::CONTENTS_BODY;
                    }
                    // NOTE: purposely falls through to next case!
                case animNumber_t::BOTH_WALL_RUN_LEFT:
                    doTrace = true;
                    VectorMA(pm->ps->origin, -16, right, traceto);
                    break;

                case animNumber_t::BOTH_WALL_FLIP_RIGHT:
                    if (g_debugMelee->integer) {
                        contents |= contentsFlags_t::CONTENTS_BODY;
                    }
                    // NOTE: purposely falls through to next case!
                case animNumber_t::BOTH_WALL_RUN_RIGHT:
                    doTrace = true;
                    VectorMA(pm->ps->origin, 16, right, traceto);
                    break;

                case animNumber_t::BOTH_WALL_FLIP_BACK1:
                    if (g_debugMelee->integer) {
                        contents |= contentsFlags_t::CONTENTS_BODY;
                    }
                    doTrace = true;
                    VectorMA(pm->ps->origin, 32, fwd, traceto); // was 16
                    break;

                case animNumber_t::BOTH_FORCEWALLRUNFLIP_START:
                    if (g_debugMelee->integer) {
                        contents |= contentsFlags_t::CONTENTS_BODY;
                    }
                    doTrace = true;
                    VectorMA(pm->ps->origin, 32, fwd, traceto); // was 16
                    break;
                default:
                    break;
                }

                vec3_t idealNormal = {0}, wallNormal = {0};
                if (doTrace) {
                    // FIXME: all these jump ones should check for head clearance
                    pm->trace(&trace, pm->ps->origin, mins, maxs, traceto, pm->ps->clientNum, contents, EG2_Collision::G2_NOCOLLIDE);
                    VectorCopy(trace.plane.normal, wallNormal);
                    VectorNormalize(wallNormal);
                    VectorSubtract(pm->ps->origin, traceto, idealNormal);
                    VectorNormalize(idealNormal);
                    if (anim == animNumber_t::BOTH_WALL_FLIP_LEFT) { // sigh.. check for bottomless pit to the right
                        trace_t trace2;
                        vec3_t start;
                        VectorMA(pm->ps->origin, 128, right, traceto);
                        pm->trace(&trace2, pm->ps->origin, mins, maxs, traceto, pm->ps->clientNum, contents, EG2_Collision::G2_NOCOLLIDE);
                        if (!trace2.allsolid && !trace2.startsolid) {
                            VectorCopy(trace2.endpos, traceto);
                            VectorCopy(traceto, start);
                            traceto[2] -= 384;
                            pm->trace(&trace2, start, mins, maxs, traceto, pm->ps->clientNum, contents, EG2_Collision::G2_NOCOLLIDE);
                            if (!trace2.allsolid && !trace2.startsolid && trace2.fraction >= 1.0f) { // bottomless pit!
                                trace.fraction = 1.0f;                                               // way to stop it from doing the side-flip
                            }
                        }
                    }
                    else if (anim == animNumber_t::BOTH_WALL_FLIP_RIGHT) { // sigh.. check for bottomless pit to the left
                        trace_t trace2;
                        vec3_t start;
                        VectorMA(pm->ps->origin, -128, right, traceto);
                        pm->trace(&trace2, pm->ps->origin, mins, maxs, traceto, pm->ps->clientNum, contents, EG2_Collision::G2_NOCOLLIDE);
                        if (!trace2.allsolid && !trace2.startsolid) {
                            VectorCopy(trace2.endpos, traceto);
                            VectorCopy(traceto, start);
                            traceto[2] -= 384;
                            pm->trace(&trace2, start, mins, maxs, traceto, pm->ps->clientNum, contents, EG2_Collision::G2_NOCOLLIDE);
                            if (!trace2.allsolid && !trace2.startsolid && trace2.fraction >= 1.0f) { // bottomless pit!
                                trace.fraction = 1.0f;                                               // way to stop it from doing the side-flip
                            }
                        }
                    }
                    else {
                        if (anim == animNumber_t::BOTH_WALL_FLIP_BACK1 ||
                            anim == animNumber_t::BOTH_FORCEWALLRUNFLIP_START) { // trace up and forward a little to make sure the wall it at least 64 tall
                            if (Any(contents & contentsFlags_t::CONTENTS_BODY)   // included entitied
                                && Any(trace.contents & contentsFlags_t::CONTENTS_BODY)         // hit an entity
                                && g_entities[trace.entityNum].client)                          // hit a client
                            {                                                                   // no need to trace up, it's all good...
                                if (PM_InOnGroundAnim(&g_entities[trace.entityNum].client->ps)) // on the ground, no jump
                                {                                                               // can't jump off guys on ground
                                    trace.fraction = 1.0f;                                      // way to stop if from doing the jump
                                }
                                else if (anim == animNumber_t::BOTH_FORCEWALLRUNFLIP_START) { // instead of wall-running up, do the backflip
                                    anim = animNumber_t::BOTH_WALL_FLIP_BACK1;
                                    vertPush = forceJumpStrength[forcePowerLevels_t::FORCE_LEVEL_2] / 2.25f;
                                }
                            }
                            else if (anim == animNumber_t::BOTH_WALL_FLIP_BACK1) {
                                trace_t trace2;
                                vec3_t start;
                                VectorCopy(pm->ps->origin, start);
                                start[2] += 64;
                                VectorMA(start, 32, fwd, traceto);
                                pm->trace(&trace2, start, mins, maxs, traceto, pm->ps->clientNum, contents, EG2_Collision::G2_NOCOLLIDE);
                                if (trace2.allsolid || trace2.startsolid || trace2.fraction >= 1.0f) { // no room above or no wall in front at that height
                                    trace.fraction = 1.0f;                                             // way to stop if from doing the jump
                                }
                            }
                        }
                        if (trace.fraction < 1.0f) {                          // still valid to jump
                            if (anim == animNumber_t::BOTH_WALL_FLIP_BACK1) { // sigh.. check for bottomless pit to the rear
                                trace_t trace2;
                                vec3_t start;
                                VectorMA(pm->ps->origin, -128, fwd, traceto);
                                pm->trace(&trace2, pm->ps->origin, mins, maxs, traceto, pm->ps->clientNum, contents, EG2_Collision::G2_NOCOLLIDE);
                                if (!trace2.allsolid && !trace2.startsolid) {
                                    VectorCopy(trace2.endpos, traceto);
                                    VectorCopy(traceto, start);
                                    traceto[2] -= 384;
                                    pm->trace(&trace2, start, mins, maxs, traceto, pm->ps->clientNum, contents, EG2_Collision::G2_NOCOLLIDE);
                                    if (!trace2.allsolid && !trace2.startsolid && trace2.fraction >= 1.0f) { // bottomless pit!
                                        trace.fraction = 1.0f;                                               // way to stop it from doing the side-flip
                                    }
                                }
                            }
                        }
                    }
                }
                gentity_t* traceEnt = &g_entities[trace.entityNum];

                if (!doTrace || (trace.fraction < 1.0f && ((trace.entityNum < ENTITYNUM_WORLD && traceEnt && traceEnt->s.solid != SOLID_BMODEL) ||
                                                           DotProduct(wallNormal, idealNormal) > 0.7))) { // there is a wall there

                    if ((anim != animNumber_t::BOTH_WALL_RUN_LEFT && anim != animNumber_t::BOTH_WALL_RUN_RIGHT &&
                         anim != animNumber_t::BOTH_FORCEWALLRUNFLIP_START) ||
                        (wallNormal[2] >= 0.0f && wallNormal[2] <= MAX_WALL_RUN_Z_NORMAL)) { // wall-runs can only run on relatively flat walls, sorry.
                        if (anim == animNumber_t::BOTH_ARIAL_LEFT || anim == animNumber_t::BOTH_CARTWHEEL_LEFT) {
                            pm->ps->velocity[0] = pm->ps->velocity[1] = 0;
                            VectorMA(pm->ps->velocity, -185, right, pm->ps->velocity);
                        }
                        else if (anim == animNumber_t::BOTH_ARIAL_RIGHT || anim == animNumber_t::BOTH_CARTWHEEL_RIGHT) {
                            pm->ps->velocity[0] = pm->ps->velocity[1] = 0;
                            VectorMA(pm->ps->velocity, 185, right, pm->ps->velocity);
                        }
                        else if (anim == animNumber_t::BOTH_BUTTERFLY_LEFT) {
                            pm->ps->velocity[0] = pm->ps->velocity[1] = 0;
                            VectorMA(pm->ps->velocity, -190, right, pm->ps->velocity);
                        }
                        else if (anim == animNumber_t::BOTH_BUTTERFLY_RIGHT) {
                            pm->ps->velocity[0] = pm->ps->velocity[1] = 0;
                            VectorMA(pm->ps->velocity, 190, right, pm->ps->velocity);
                        }
                        // move me to side
                        else if (anim == animNumber_t::BOTH_WALL_FLIP_LEFT) {
                            pm->ps->velocity[0] = pm->ps->velocity[1] = 0;
                            VectorMA(pm->ps->velocity, 150, right, pm->ps->velocity);
                        }
                        else if (anim == animNumber_t::BOTH_WALL_FLIP_RIGHT) {
                            pm->ps->velocity[0] = pm->ps->velocity[1] = 0;
                            VectorMA(pm->ps->velocity, -150, right, pm->ps->velocity);
                        }
                        else if (anim == animNumber_t::BOTH_FLIP_BACK1 || anim == animNumber_t::BOTH_FLIP_BACK2 || anim == animNumber_t::BOTH_FLIP_BACK3 ||
                                 anim == animNumber_t::BOTH_ALORA_FLIP_B || anim == animNumber_t::BOTH_WALL_FLIP_BACK1) {
                            pm->ps->velocity[0] = pm->ps->velocity[1] = 0;
                            VectorMA(pm->ps->velocity, -150, fwd, pm->ps->velocity);
                        }
                        // kick if jumping off an ent
                        if (doTrace && anim != animNumber_t::BOTH_WALL_RUN_LEFT && anim != animNumber_t::BOTH_WALL_RUN_RIGHT &&
                            anim != animNumber_t::BOTH_FORCEWALLRUNFLIP_START) {
                            if (pm->gent && trace.entityNum < ENTITYNUM_WORLD) {
                                if (traceEnt && traceEnt->client && traceEnt->health > 0 && traceEnt->takedamage &&
                                    traceEnt->client->NPC_class != class_t::CLASS_GALAKMECH && traceEnt->client->NPC_class != class_t::CLASS_DESANN &&
                                    !Any(traceEnt->flags & gentityFlags_t::FL_NO_KNOCKBACK)) { // push them away and do pain
                                    vec3_t oppDir, fxDir;
                                    float strength = VectorNormalize2(pm->ps->velocity, oppDir);
                                    VectorScale(oppDir, -1, oppDir);
                                    // FIXME: need knockdown anim
                                    G_Damage(traceEnt, pm->gent, pm->gent, oppDir, traceEnt->currentOrigin, 10,
                                             damageFlags_t::DAMAGE_NO_ARMOR | damageFlags_t::DAMAGE_NO_HIT_LOC | damageFlags_t::DAMAGE_NO_KNOCKBACK,
                                             meansOfDeath_t::MOD_MELEE);
                                    VectorCopy(fwd, fxDir);
                                    VectorScale(fxDir, -1, fxDir);
                                    G_PlayEffect(G_EffectIndex("melee/kick_impact"), trace.endpos, fxDir);
                                    // G_Sound(traceEnt, sound::SoundClass::Weapon, G_SoundIndex( Q_Format("sound/weapons/melee/punch{}", Q_irand(1, 4)).c_str()
                                    // ));
                                    if (traceEnt->health > 0) { // didn't kill him
                                        if ((traceEnt->s.number == 0 && !Q_irand(0, g_spskill->integer)) ||
                                            (traceEnt->NPC != nullptr &&
                                             Q_irand(std::to_underlying(rank_t::RANK_CIVILIAN), std::to_underlying(traceEnt->NPC->rank)) + Q_irand(-2, 2) <
                                                 std::to_underlying(rank_t::RANK_ENSIGN))) {
                                            NPC_SetAnim(traceEnt, setAnimParts_t::SETANIM_BOTH, animNumber_t::BOTH_KNOCKDOWN2,
                                                        setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD);
                                            G_Throw(traceEnt, oppDir, strength);
                                        }
                                    }
                                }
                            }
                        }
                        // up
                        if (vertPush) {
                            pm->ps->velocity[2] = vertPush;
                        }
                        // animate me
                        if (anim == animNumber_t::BOTH_BUTTERFLY_RIGHT) {
                            PM_SetSaberMove(saberMoveName_t::LS_BUTTERFLY_RIGHT);
                        }
                        else if (anim == animNumber_t::BOTH_BUTTERFLY_LEFT) {
                            PM_SetSaberMove(saberMoveName_t::LS_BUTTERFLY_LEFT);
                        }
                        else { // not a proper saberMove, so do set all the details manually
                            setAnimParts_t parts = setAnimParts_t::SETANIM_LEGS;
                            if (/*anim == animNumber_t::BOTH_BUTTERFLY_LEFT ||
                               anim == animNumber_t::BOTH_BUTTERFLY_RIGHT ||*/
                                anim == animNumber_t::BOTH_FJSS_TR_BL || anim == animNumber_t::BOTH_FJSS_TL_BR) {
                                parts = setAnimParts_t::SETANIM_BOTH;
                                pm->cmd.buttons &= ~buttonFlags_t::BUTTON_ATTACK;
                                pm->ps->saberMove = saberMoveName_t::LS_NONE;
                                pm->gent->client->ps.SaberActivateTrail(300);
                            }
                            else if (!pm->ps->weaponTime) {
                                parts = setAnimParts_t::SETANIM_BOTH;
                            }
                            PM_SetAnim(pm, parts, *anim, setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD, 0);
                            if (/*anim == animNumber_t::BOTH_BUTTERFLY_LEFT
                               || anim == animNumber_t::BOTH_BUTTERFLY_RIGHT
                               ||*/ anim == animNumber_t::BOTH_FJSS_TR_BL || anim == animNumber_t::BOTH_FJSS_TL_BR ||
                                anim == animNumber_t::BOTH_FORCEWALLRUNFLIP_START) {
                                pm->ps->weaponTime = pm->ps->torsoAnimTimer;
                            }
                            else if (anim == animNumber_t::BOTH_WALL_FLIP_LEFT || anim == animNumber_t::BOTH_WALL_FLIP_RIGHT ||
                                     anim == animNumber_t::BOTH_WALL_FLIP_BACK1) { // let us do some more moves after this
                                pm->ps->saberAttackChainCount = 0;
                            }
                        }
                        pm->ps->forceJumpZStart = pm->ps->origin[2]; // so we don't take damage if we land at same height
                        pm->ps->pm_flags |= (pmoveFlags_t::PMF_JUMPING | pmoveFlags_t::PMF_SLOW_MO_FALL);
                        pm->cmd.upmove = 0;
                        G_SoundOnEnt(pm->gent, sound::SoundClass::Force, sound::Slot::None, "sound/weapons/force/jump.wav");
                        WP_ForcePowerDrain(pm->gent, forcePowers_t::FP_LEVITATION, forcePowerCostOverride);
                    }
                }
            }
        }
        else { // in the air
            animNumber_t legsAnim = pm->ps->legsAnim;

            if (legsAnim == animNumber_t::BOTH_WALL_RUN_LEFT || legsAnim == animNumber_t::BOTH_WALL_RUN_RIGHT) { // running on a wall
                vec3_t right, traceto, mins = {pm->mins[0], pm->mins[0], 0}, maxs = {pm->maxs[0], pm->maxs[0], 24}, fwdAngles = {0, pm->ps->viewangles[YAW], 0};
                trace_t trace;
                std::optional<animNumber_t> anim;

                AngleVectors(fwdAngles, nullptr, right, nullptr);

                if (legsAnim == animNumber_t::BOTH_WALL_RUN_LEFT) {
                    if (pm->ps->legsAnimTimer > 400) { // not at the end of the anim
                        float animLen = PM_AnimLength(pm->gent->client->clientInfo.animFileIndex, animNumber_t::BOTH_WALL_RUN_LEFT);
                        if (pm->ps->legsAnimTimer < animLen - 400) { // not at start of anim
                            VectorMA(pm->ps->origin, -16, right, traceto);
                            anim = animNumber_t::BOTH_WALL_RUN_LEFT_FLIP;
                        }
                    }
                }
                else if (legsAnim == animNumber_t::BOTH_WALL_RUN_RIGHT) {
                    if (pm->ps->legsAnimTimer > 400) { // not at the end of the anim
                        float animLen = PM_AnimLength(pm->gent->client->clientInfo.animFileIndex, animNumber_t::BOTH_WALL_RUN_RIGHT);
                        if (pm->ps->legsAnimTimer < animLen - 400) { // not at start of anim
                            VectorMA(pm->ps->origin, 16, right, traceto);
                            anim = animNumber_t::BOTH_WALL_RUN_RIGHT_FLIP;
                        }
                    }
                }
                if (anim) {
                    pm->trace(&trace, pm->ps->origin, mins, maxs, traceto, pm->ps->clientNum, contentsFlags_t::CONTENTS_SOLID | contentsFlags_t::CONTENTS_BODY,
                              EG2_Collision::G2_NOCOLLIDE);
                    if (trace.fraction < 1.0f) { // flip off wall
                        if (anim == animNumber_t::BOTH_WALL_RUN_LEFT_FLIP) {
                            pm->ps->velocity[0] *= 0.5f;
                            pm->ps->velocity[1] *= 0.5f;
                            VectorMA(pm->ps->velocity, 150, right, pm->ps->velocity);
                        }
                        else if (anim == animNumber_t::BOTH_WALL_RUN_RIGHT_FLIP) {
                            pm->ps->velocity[0] *= 0.5f;
                            pm->ps->velocity[1] *= 0.5f;
                            VectorMA(pm->ps->velocity, -150, right, pm->ps->velocity);
                        }
                        PM_SetAnim(pm, setAnimParts_t::SETANIM_BOTH, *anim, setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD, 0);
                        pm->ps->pm_flags |= pmoveFlags_t::PMF_JUMPING | pmoveFlags_t::PMF_SLOW_MO_FALL;
                        pm->cmd.upmove = 0;
                    }
                }
                if (pm->cmd.upmove != 0) { // jump failed, so don't try to do normal jump code, just return
                    return false;
                }
            }
            else if (pm->ps->legsAnim == animNumber_t::BOTH_FORCEWALLRUNFLIP_START) { // want to jump off wall
                vec3_t fwd, traceto, mins = {pm->mins[0], pm->mins[0], 0}, maxs = {pm->maxs[0], pm->maxs[0], 24}, fwdAngles = {0, pm->ps->viewangles[YAW], 0};
                trace_t trace;
                std::optional<animNumber_t> anim;

                AngleVectors(fwdAngles, fwd, nullptr, nullptr);

                float animLen = PM_AnimLength(pm->gent->client->clientInfo.animFileIndex, animNumber_t::BOTH_FORCEWALLRUNFLIP_START);
                if (pm->ps->legsAnimTimer < animLen - 250) // was 400
                {                                          // not at start of anim
                    VectorMA(pm->ps->origin, 16, fwd, traceto);
                    anim = animNumber_t::BOTH_FORCEWALLRUNFLIP_END;
                }
                if (anim) {
                    pm->trace(&trace, pm->ps->origin, mins, maxs, traceto, pm->ps->clientNum, contentsFlags_t::CONTENTS_SOLID | contentsFlags_t::CONTENTS_BODY,
                              EG2_Collision::G2_NOCOLLIDE);
                    if (trace.fraction < 1.0f) { // flip off wall
                        pm->ps->velocity[0] *= 0.5f;
                        pm->ps->velocity[1] *= 0.5f;
                        VectorMA(pm->ps->velocity, WALL_RUN_UP_BACKFLIP_SPEED, fwd, pm->ps->velocity);
                        pm->ps->velocity[2] += 200;
                        setAnimParts_t parts = setAnimParts_t::SETANIM_LEGS;
                        if (!pm->ps->weaponTime) { // not attacking, set anim on both
                            parts = setAnimParts_t::SETANIM_BOTH;
                        }
                        PM_SetAnim(pm, parts, *anim, setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD, 0);
                        // FIXME: do damage to traceEnt, like above?
                        pm->ps->pm_flags |= pmoveFlags_t::PMF_JUMPING | pmoveFlags_t::PMF_SLOW_MO_FALL;
                        pm->cmd.upmove = 0;
                        PM_AddEvent(entity_event_t::EV_JUMP);
                    }
                }
                if (pm->cmd.upmove != 0) { // jump failed, so don't try to do normal jump code, just return
                    return false;
                }
            }
            /*
            else if ( pm->cmd.forwardmove < 0
                && pm->ps->forcePowerLevel[forcePowers_t::FP_LEVITATION] > forcePowerLevels_t::FORCE_LEVEL_1
                && !Any(pm->ps->pm_flags&pmoveFlags_t::PMF_JUMP_HELD) //not holding jump
                && (level.time - pm->ps->lastOnGround) <= 250 //just jumped
                )//&& !Any(pm->cmd.buttons&BUTTON_ATTACK) )
            {//double-tap back-jump does backflip
                vec3_t fwd, fwdAngles = {0, pm->ps->viewangles[YAW], 0};

                AngleVectors( fwdAngles, fwd, nullptr, nullptr );
                pm->ps->velocity[0] = pm->ps->velocity[1] = 0;
                VectorMA( pm->ps->velocity, -150, fwd, pm->ps->velocity );
                //pm->ps->velocity[2] = JUMP_VELOCITY;
                setAnimParts_t parts = setAnimParts_t::SETANIM_LEGS;
                if ( !pm->ps->weaponTime )
                {
                    parts = setAnimParts_t::SETANIM_BOTH;
                }
                PM_SetAnim( pm, parts, PM_PickAnim( pm->gent, animNumber_t::BOTH_FLIP_BACK1, animNumber_t::BOTH_FLIP_BACK3 ),
            setAnimFlags_t::SETANIM_FLAG_OVERRIDE|setAnimFlags_t::SETANIM_FLAG_HOLD, 0 ); pm->ps->forceJumpZStart = pm->ps->origin[2];//so we don't take damage
            if we land at same height pm->ps->pm_flags |= pmoveFlags_t::PMF_JUMPING|pmoveFlags_t::PMF_SLOW_MO_FALL; pm->cmd.upmove = 0; G_SoundOnEnt(pm->gent,
            sound::SoundClass::Force, sound::Slot::None, "sound/weapons/force/jump.wav"); WP_ForcePowerDrain( pm->gent, forcePowers_t::FP_LEVITATION, 0 );
            }
            */
            /*
            else if ( pm->cmd.forwardmove > 0 //pushing forward
                && pm->ps->forceRageRecoveryTime < pm->cmd.serverTime	//not in a force Rage recovery period
                && pm->ps->forcePowerLevel[forcePowers_t::FP_LEVITATION] > forcePowerLevels_t::FORCE_LEVEL_1 //have force jump 2 or higher
                && (level.time - pm->ps->lastOnGround) <= 250//just jumped
                && (pm->ps->legsAnim == animNumber_t::BOTH_JUMP1 || pm->ps->legsAnim == animNumber_t::BOTH_INAIR1 )//not in a flip or spin or anything
            {//run up wall, flip backwards
                //FIXME: have to be moving... make sure it's opposite the wall... or at least forward?
                animNumber_t wallWalkAnim = animNumber_t::BOTH_WALL_FLIP_BACK1;
                setAnimParts_t parts = setAnimParts_t::SETANIM_LEGS;
                contentsFlags_t contents = contentsFlags_t::CONTENTS_SOLID;
                bool kick = true;
                if ( pm->ps->forcePowerLevel[forcePowers_t::FP_LEVITATION] > forcePowerLevels_t::FORCE_LEVEL_2 )
                {
                    wallWalkAnim = animNumber_t::BOTH_FORCEWALLRUNFLIP_START;
                    parts = setAnimParts_t::SETANIM_BOTH;
                    kick = false;
                }
                else
                {
                    contents |= contentsFlags_t::CONTENTS_BODY;
                    if ( !pm->ps->weaponTime )
                    {
                        parts = setAnimParts_t::SETANIM_BOTH;
                    }
                }
                if ( PM_HasAnimation( pm->gent, wallWalkAnim ) )
                {
                    vec3_t fwd, traceto, mins = {pm->mins[0],pm->mins[1],0}, maxs = {pm->maxs[0],pm->maxs[1],24}, fwdAngles = {0, pm->ps->viewangles[YAW], 0};
                    trace_t	trace;
                    vec3_t	idealNormal;

                    AngleVectors( fwdAngles, fwd, nullptr, nullptr );
                    VectorMA( pm->ps->origin, 32, fwd, traceto );

                    pm->trace( &trace, pm->ps->origin, mins, maxs, traceto, pm->ps->clientNum, contents );//FIXME: clip brushes too?
                    VectorSubtract( pm->ps->origin, traceto, idealNormal );
                    VectorNormalize( idealNormal );
                    gentity_t *traceEnt = &g_entities[trace.entityNum];

                    if ( trace.fraction < 1.0f
                        &&((trace.entityNum<ENTITYNUM_WORLD&&traceEnt&&traceEnt->s.solid!=SOLID_BMODEL)||DotProduct(trace.plane.normal,idealNormal)>0.7) )
                    {//there is a wall there
                        pm->ps->velocity[0] = pm->ps->velocity[1] = 0;
                        if ( wallWalkAnim == animNumber_t::BOTH_FORCEWALLRUNFLIP_START )
                        {
                            pm->ps->velocity[2] = forceJumpStrength[forcePowerLevels_t::FORCE_LEVEL_3]/2.0f;
                        }
                        else
                        {
                            VectorMA( pm->ps->velocity, -150, fwd, pm->ps->velocity );
                        }
                        //animate me
                        PM_SetAnim( pm, parts, wallWalkAnim, setAnimFlags_t::SETANIM_FLAG_OVERRIDE|setAnimFlags_t::SETANIM_FLAG_HOLD, 0 );
                        pm->ps->forceJumpZStart = pm->ps->origin[2];//so we don't take damage if we land at same height
                        pm->ps->pm_flags |= pmoveFlags_t::PMF_JUMPING|pmoveFlags_t::PMF_SLOW_MO_FALL;
                        pm->cmd.upmove = 0;
                        G_SoundOnEnt(pm->gent, sound::SoundClass::Force, sound::Slot::None, "sound/weapons/force/jump.wav");
                        WP_ForcePowerDrain( pm->gent, forcePowers_t::FP_LEVITATION, 0 );
                        //kick if jumping off an ent
                        if ( kick && pm->gent && trace.entityNum < ENTITYNUM_WORLD )
                        {
                            if ( traceEnt
                                && traceEnt->client
                                && traceEnt->health > 0
                                && traceEnt->takedamage
                                && traceEnt->client->NPC_class != class_t::CLASS_GALAKMECH
                                && traceEnt->client->NPC_class != class_t::CLASS_DESANN
                                && !Any( traceEnt->flags & gentityFlags_t::FL_NO_KNOCKBACK ) )
                            {//push them away and do pain
                                vec3_t oppDir;
                                float strength = VectorNormalize2( pm->ps->velocity, oppDir );
                                VectorScale( oppDir, -1, oppDir );
                                //FIXME: need knockdown anim
                                G_Damage( traceEnt, pm->gent, pm->gent, oppDir, traceEnt->currentOrigin, 10,
            damageFlags_t::DAMAGE_NO_ARMOR|damageFlags_t::DAMAGE_NO_HIT_LOC|damageFlags_t::DAMAGE_NO_KNOCKBACK, meansOfDeath_t::MOD_MELEE ); G_Sound(traceEnt,
            sound::SoundClass::Weapon, G_SoundIndex( Q_Format("sound/weapons/melee/punch{}", Q_irand(1, 4)).c_str() )); if ( trace.fraction <= 0.5f )
                                {//close to him
                                    if ( traceEnt->health > 0 )
                                    {//didn't kill him
                                        if ( (traceEnt->s.number==0&&!Q_irand(0,g_spskill->integer))
                                            || (traceEnt->NPC!=nullptr&&Q_irand( std::to_underlying( rank_t::RANK_CIVILIAN ), std::to_underlying(
            traceEnt->NPC->rank )
            )+Q_irand(-2,2) < std::to_underlying( rank_t::RANK_ENSIGN )) )
                                        {
                                            NPC_SetAnim( traceEnt, setAnimParts_t::SETANIM_BOTH, animNumber_t::BOTH_KNOCKDOWN2,
            setAnimFlags_t::SETANIM_FLAG_OVERRIDE|setAnimFlags_t::SETANIM_FLAG_HOLD ); G_Throw( traceEnt, oppDir, strength );
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
            */
            else if ((pm->ps->legsAnimTimer <= 100 || !PM_InSpecialJump(legsAnim) // not in a special jump anim
                      || PM_InReboundJump(legsAnim)                               // we're already in a rebound
                      || PM_InBackFlip(legsAnim))                                 // a backflip (needed so you can jump off a wall behind you)
                     //&& pm->ps->velocity[2] <= 0
                     && pm->ps->velocity[2] > -1200                          // not falling down very fast
                     && !Any(pm->ps->pm_flags & pmoveFlags_t::PMF_JUMP_HELD) // have to have released jump since last press
                     && (pm->cmd.forwardmove || pm->cmd.rightmove)           // pushing in a direction
                     //&& pm->ps->forceRageRecoveryTime < pm->cmd.serverTime	//not in a force Rage recovery period
                     && pm->ps->forcePowerLevel[forcePowers_t::FP_LEVITATION] > forcePowerLevels_t::FORCE_LEVEL_2 // level 3 jump or better
                     && pm->ps->forcePower > 10                                                                   // have enough force power to do another one
                     && (level.time - pm->ps->lastOnGround) > 250           // haven't been on the ground in the last 1/4 of a second
                     && (!Any(pm->ps->pm_flags & pmoveFlags_t::PMF_JUMPING) // not jumping
                         || ((level.time - pm->ps->lastOnGround) > 250      // we are jumping, but have been in the air for at least half a second
                             && (g_debugMelee->integer                      // if you know kung fu, no height cap on wall-grab-jumps
                                 || ((pm->ps->origin[2] - pm->ps->forceJumpZStart) <
                                     (forceJumpHeightMax[forcePowerLevels_t::FORCE_LEVEL_3] -
                                      (G_ForceWallJumpStrength() / 2.0f)))) // can fit at least one more wall jump in (yes, using "magic numbers"... for now)
                             ))
                     //&& (pm->ps->legsAnim == animNumber_t::BOTH_JUMP1 || pm->ps->legsAnim == animNumber_t::BOTH_INAIR1 ) )//not in a flip or spin or anything
            ) { // see if we're pushing at a wall and jump off it if so
                if (!Any(pm->ps->saber[0].saberFlags & saberFlags_t::SFL_NO_WALL_GRAB) &&
                    (!pm->ps->dualSabers || !Any(pm->ps->saber[1].saberFlags & saberFlags_t::SFL_NO_WALL_GRAB))) { // okay to do wall-grabs with this saber
                    // FIXME: make sure we have enough force power
                    // FIXME: check  to see if we can go any higher
                    // FIXME: limit to a certain number of these in a row?
                    // FIXME: maybe don't require a ucmd direction, just check all 4?
                    // FIXME: should stick to the wall for a second, then push off...
                    vec3_t checkDir, traceto, mins = {pm->mins[0], pm->mins[1], 0}, maxs = {pm->maxs[0], pm->maxs[1], 24},
                                              fwdAngles = {0, pm->ps->viewangles[YAW], 0};
                    trace_t trace;
                    vec3_t idealNormal;
                    std::optional<animNumber_t> anim;

                    if (pm->cmd.rightmove) {
                        if (pm->cmd.rightmove > 0) {
                            anim = animNumber_t::BOTH_FORCEWALLREBOUND_RIGHT;
                            AngleVectors(fwdAngles, nullptr, checkDir, nullptr);
                        }
                        else if (pm->cmd.rightmove < 0) {
                            anim = animNumber_t::BOTH_FORCEWALLREBOUND_LEFT;
                            AngleVectors(fwdAngles, nullptr, checkDir, nullptr);
                            VectorScale(checkDir, -1, checkDir);
                        }
                    }
                    else if (pm->cmd.forwardmove > 0) {
                        anim = animNumber_t::BOTH_FORCEWALLREBOUND_FORWARD;
                        AngleVectors(fwdAngles, checkDir, nullptr, nullptr);
                    }
                    else if (pm->cmd.forwardmove < 0) {
                        anim = animNumber_t::BOTH_FORCEWALLREBOUND_BACK;
                        AngleVectors(fwdAngles, checkDir, nullptr, nullptr);
                        VectorScale(checkDir, -1, checkDir);
                    }
                    if (anim) {                                          // trace in the dir we're pushing in and see if there's a vertical wall there
                        VectorMA(pm->ps->origin, 16, checkDir, traceto); // was 8
                        pm->trace(&trace, pm->ps->origin, mins, maxs, traceto, pm->ps->clientNum, contentsFlags_t::CONTENTS_SOLID,
                                  EG2_Collision::G2_NOCOLLIDE); // FIXME: clip brushes too?
                        VectorSubtract(pm->ps->origin, traceto, idealNormal);
                        VectorNormalize(idealNormal);
                        gentity_t* traceEnt = &g_entities[trace.entityNum];
                        if (trace.fraction < 1.0f && Q_fabsf(trace.plane.normal[2]) <= MAX_WALL_GRAB_SLOPE &&
                            ((trace.entityNum < ENTITYNUM_WORLD && traceEnt && traceEnt->s.solid != SOLID_BMODEL) ||
                             DotProduct(trace.plane.normal, idealNormal) > 0.7)) { // there is a wall there
                            float dot = DotProduct(pm->ps->velocity, trace.plane.normal);
                            if (dot < 1.0f) { // can't be heading *away* from the wall!
                                // grab it!
                                PM_GrabWallForJump(*anim);
                            }
                        }
                    }
                }
            }
            else {
                // FIXME: if in a butterfly, kick people away?
            }
        }
    }

    if (pm->gent
        //&& pm->cmd.upmove > 0
        && pm->ps->forceRageRecoveryTime < pm->cmd.serverTime // not in a force Rage recovery period
        && pm->ps->weapon == weapon_t::WP_SABER && (pm->ps->weaponTime > 0 || Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ATTACK)) &&
        ((pm->ps->clientNum && !PM_ControlledByPlayer()) || ((pm->ps->clientNum < MAX_CLIENTS || PM_ControlledByPlayer()) && cg.renderingThirdPerson &&
                                                             !cg.zoomMode))) { // okay, we just jumped and we're in an attack
        if (!PM_RollingAnim(pm->ps->legsAnim) && !PM_InKnockDown(pm->ps) && !PM_InDeathAnim() && !PM_PainAnim(pm->ps->torsoAnim) &&
            !PM_FlippingAnim(pm->ps->legsAnim) && !PM_SpinningAnim(pm->ps->legsAnim) &&
            !PM_SaberInSpecialAttack(pm->ps->torsoAnim)) {              // HMM... do NPCs need this logic?
            if (!PM_SaberInTransitionAny(pm->ps->saberMove)             // not going to/from/between an attack anim
                && !PM_SaberInAttack(pm->ps->saberMove)                 // not in attack anim
                && pm->ps->weaponTime <= 0                              // not busy
                && Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ATTACK)) // want to attack
            {                                                           // not in an attack or finishing/starting/transitioning one
                if (PM_CheckBackflipAttackMove()) {
                    PM_SetSaberMove(PM_SaberBackflipAttackMove()); // backflip attack
                }
                /*
                else if ( PM_CheckSaberDualJumpAttackMove() )
                {
                    PM_SetSaberMove( PM_SaberDualJumpAttackMove() );//jump forward sideways flip attack
                }
                */
            }
            /*
            else if ( ( PM_SaberInTransitionAny( pm->ps->saberMove ) || PM_SaberInAttack( pm->ps->saberMove ) )
                && PM_InAnimForSaberMove( pm->ps->torsoAnim, pm->ps->saberMove ) )
            {//not in an anim we shouldn't interrupt
                //see if it's not too late to start a special jump-attack
                float animLength = PM_AnimLength( g_entities[pm->ps->clientNum].client->clientInfo.animFileIndex, pm->ps->torsoAnim );
                if ( animLength - pm->ps->torsoAnimTimer < 500 )
                {//just started the saberMove
                    //check for special-case jump attacks
                    if ( PM_CheckFlipOverAttackMove( true ) )
                    {
                        PM_SetSaberMove( PM_SaberFlipOverAttackMove() );
                    }
                    else if ( PM_CheckJumpAttackMove() )
                    {
                        PM_SetSaberMove( PM_SaberJumpAttackMove() );
                    }
                }
            }
            */
        }
    }
    if (pm->ps->groundEntityNum == ENTITYNUM_NONE) {
        return false;
    }
    if (pm->cmd.upmove > 0) { // no special jumps
        /*
        gentity_t *groundEnt = &g_entities[pm->ps->groundEntityNum];
        if ( groundEnt && groundEnt->NPC )
        {//Can't jump off of someone's head
            return false;
        }
        */

        pm->ps->velocity[2] = JUMP_VELOCITY;
        pm->ps->forceJumpZStart = pm->ps->origin[2]; // so we don't take damage if we land at same height
        pm->ps->pm_flags |= pmoveFlags_t::PMF_JUMPING;
    }

    if (d_JediAI->integer) {
        if (pm->ps->clientNum && pm->ps->weapon == weapon_t::WP_SABER) {
            Q_Println("jumping");
        }
    }
    // Jumping
    pml.groundPlane = false;
    pml.walking = false;
    pm->ps->pm_flags |= pmoveFlags_t::PMF_JUMP_HELD;
    pm->ps->groundEntityNum = ENTITYNUM_NONE;
    pm->ps->jumpZStart = pm->ps->origin[2];

    if (pm->gent) {
        if (!Q3_TaskIDPending(pm->gent, taskID_t::TID_CHAN_VOICE)) {
            PM_AddEvent(entity_event_t::EV_JUMP);
        }
    }
    else {
        PM_AddEvent(entity_event_t::EV_JUMP);
    }

    // Set the animations
    if (pm->ps->gravity > 0 && !PM_InSpecialJump(pm->ps->legsAnim) && !PM_InGetUp(pm->ps)) {
        PM_JumpForDir();
    }

    return true;
}

/*
=============
PM_CheckWaterJump
=============
*/
static bool PM_CheckWaterJump(void)
{
    vec3_t spot;
    contentsFlags_t cont;
    vec3_t flatforward;

    if (pm->ps->pm_time) {
        return false;
    }

    if (pm->cmd.forwardmove <= 0 && pm->cmd.upmove <= 0) { // they must not want to get out?
        return false;
    }
    // check for water jump
    if (pm->waterlevel != 2) {
        return false;
    }

    if (Any(pm->watertype & contentsFlags_t::CONTENTS_LADDER)) {
        if (pm->ps->velocity[2] <= 0)
            return false;
    }

    flatforward[0] = pml.forward[0];
    flatforward[1] = pml.forward[1];
    flatforward[2] = 0;
    VectorNormalize(flatforward);

    VectorMA(pm->ps->origin, 30, flatforward, spot);
    spot[2] += 24;
    cont = pm->pointcontents(spot, pm->ps->clientNum);
    if (!Any(cont & contentsFlags_t::CONTENTS_SOLID)) {
        return false;
    }

    spot[2] += 16;
    cont = pm->pointcontents(spot, pm->ps->clientNum);
    if (Any(cont & (contentsFlags_t::CONTENTS_SOLID | contentsFlags_t::CONTENTS_PLAYERCLIP | contentsFlags_t::CONTENTS_WATER | contentsFlags_t::CONTENTS_SLIME |
                    contentsFlags_t::CONTENTS_LAVA | contentsFlags_t::CONTENTS_BODY))) {
        return false;
    }

    // jump out of water
    VectorScale(pml.forward, 200, pm->ps->velocity);
    pm->ps->velocity[2] = 350 + ((pm->ps->waterheight - pm->ps->origin[2]) * 2);

    pm->ps->pm_flags |= pmoveFlags_t::PMF_TIME_WATERJUMP;
    pm->ps->pm_time = 2000;

    return true;
}

//============================================================================

/*
===================
PM_WaterJumpMove

Flying out of the water
===================
*/
static void PM_WaterJumpMove(void)
{
    // waterjump has no control, but falls

    PM_StepSlideMove(1);

    pm->ps->velocity[2] -= pm->ps->gravity * pml.frametime;
    if (pm->ps->velocity[2] < 0) {
        // cancel as soon as we are falling down again
        pm->ps->pm_flags &= ~pmoveFlags_t::PMF_ALL_TIMES;
        pm->ps->pm_time = 0;
    }
}

/*
===================
PM_WaterMove

===================
*/
static void PM_WaterMove(void)
{
    int i;
    vec3_t wishvel;
    float wishspeed;
    vec3_t wishdir;
    float scale;
    float vel;

    if (PM_CheckWaterJump()) {
        PM_WaterJumpMove();
        return;
    }
    else if (pm->ps->forcePowerLevel[forcePowers_t::FP_LEVITATION] > forcePowerLevels_t::FORCE_LEVEL_0 && pm->waterlevel < 3) {
        if (PM_CheckJump()) {
            // jumped away
            return;
        }
    }
#if 0
	// jump = head for surface
	if ( pm->cmd.upmove >= 10 ) {
		if (pm->ps->velocity[2] > -300) {
			if ( pm->watertype == contentsFlags_t::CONTENTS_WATER ) {
				pm->ps->velocity[2] = 100;
			} else if (pm->watertype == contentsFlags_t::CONTENTS_SLIME) {
				pm->ps->velocity[2] = 80;
			} else {
				pm->ps->velocity[2] = 50;
			}
		}
	}
#endif
    PM_Friction();

    scale = PM_CmdScale(&pm->cmd);
    //
    // user intentions
    //
    if (!scale) {
        wishvel[0] = 0;
        wishvel[1] = 0;
        if (Any(pm->watertype & contentsFlags_t::CONTENTS_LADDER)) {
            wishvel[2] = 0;
        }
        else {
            wishvel[2] = -60; // sink towards bottom
        }
    }
    else {
        for (i = 0; i < 3; i++) {
            wishvel[i] = scale * pml.forward[i] * pm->cmd.forwardmove + scale * pml.right[i] * pm->cmd.rightmove;
        }
        wishvel[2] += scale * pm->cmd.upmove;
        if (!Any(pm->watertype & contentsFlags_t::CONTENTS_LADDER)) // ladder
        {
            float depth = (pm->ps->origin[2] + pm->gent->client->standheight) - pm->ps->waterheight;
            if (depth >= 12) {     // too high!
                wishvel[2] -= 120; // sink towards bottom
                if (wishvel[2] > 0) {
                    wishvel[2] = 0;
                }
            }
            else if (pm->ps->waterHeightLevel >= waterHeightLevel_t::WHL_UNDER) //! depth && pm->waterlevel == 3 )
            {
            }
            else if (depth < 12) { // still deep
                wishvel[2] -= 60;  // sink towards bottom
                if (wishvel[2] > 30) {
                    wishvel[2] = 30;
                }
            }
        }
    }

    VectorCopy(wishvel, wishdir);
    wishspeed = VectorNormalize(wishdir);

    if (Any(pm->watertype & contentsFlags_t::CONTENTS_LADDER)) // ladder
    {
        if (wishspeed > pm->ps->speed * pm_ladderScale) {
            wishspeed = pm->ps->speed * pm_ladderScale;
        }
        PM_Accelerate(wishdir, wishspeed, pm_flyaccelerate);
    }
    else {
        if (pm->ps->gravity < 0) { // float up
            pm->ps->velocity[2] -= pm->ps->gravity * pml.frametime;
        }
        if (wishspeed > pm->ps->speed * pm_swimScale) {
            wishspeed = pm->ps->speed * pm_swimScale;
        }
        PM_Accelerate(wishdir, wishspeed, pm_wateraccelerate);
    }

    // make sure we can go up slopes easily under water
    if (pml.groundPlane && DotProduct(pm->ps->velocity, pml.groundTrace.plane.normal) < 0) {
        vel = VectorLength(pm->ps->velocity);
        // slide along the ground plane
        PM_ClipVelocity(pm->ps->velocity, pml.groundTrace.plane.normal, pm->ps->velocity, OVERCLIP);

        VectorNormalize(pm->ps->velocity);
        VectorScale(pm->ps->velocity, vel, pm->ps->velocity);
    }

    PM_SlideMove(false);
}

/*
===================
PM_FlyVehicleMove

===================
*/
static void PM_FlyVehicleMove(void)
{
    int i;
    vec3_t wishvel;
    float wishspeed;
    vec3_t wishdir;
    float scale;
    float zVel;
    float fmove = 0.0f, smove = 0.0f;

    // We don't use these here because we pre-calculate the movedir in the vehicle update anyways, and if
    // you leave this, you get strange motion during boarding (the player can move the vehicle).
    // fmove = pm->cmd.forwardmove;
    // smove = pm->cmd.rightmove;

    // normal slowdown
    if (pm->ps->gravity && pm->ps->velocity[2] < 0 && pm->ps->groundEntityNum == ENTITYNUM_NONE) { // falling
        zVel = pm->ps->velocity[2];
        PM_Friction();
        pm->ps->velocity[2] = zVel;
    }
    else {
        PM_Friction();
        if (pm->ps->velocity[2] < 0 && pm->ps->groundEntityNum != ENTITYNUM_NONE) {
            pm->ps->velocity[2] = 0; // ignore slope movement
        }
    }

    scale = PM_CmdScale(&pm->cmd);

    // Get The WishVel And WishSpeed
    //-------------------------------
    if (pm->ps->clientNum && (USENEWNAVSYSTEM || !VectorCompare(pm->ps->moveDir, vec3_origin))) { // NPC

        // If The UCmds Were Set, But Never Converted Into A MoveDir, Then Make The WishDir From UCmds
        //--------------------------------------------------------------------------------------------
        if ((fmove != 0.0f || smove != 0.0f) && VectorCompare(pm->ps->moveDir, vec3_origin)) {
            // Q_Println("Generating MoveDir");
            for (i = 0; i < 3; i++) {
                wishvel[i] = pml.forward[i] * fmove + pml.right[i] * smove;
            }

            VectorCopy(wishvel, wishdir);
            wishspeed = VectorNormalize(wishdir);
            wishspeed *= scale;
        }
        // Otherwise, Use The Move Dir
        //-----------------------------
        else {
            wishspeed = pm->ps->speed;
            VectorScale(pm->ps->moveDir, pm->ps->speed, wishvel);
            VectorCopy(pm->ps->moveDir, wishdir);
        }
    }
    else {
        for (i = 0; i < 3; i++) {
            wishvel[i] = pml.forward[i] * fmove + pml.right[i] * smove;
        }
        // when going up or down slopes the wish velocity should Not be zero
        //	wishvel[2] = 0;

        VectorCopy(wishvel, wishdir);
        wishspeed = VectorNormalize(wishdir);
        wishspeed *= scale;
    }

    // Handle negative speed.
    if (wishspeed < 0) {
        wishspeed = wishspeed * -1.0f;
        VectorScale(wishvel, -1.0f, wishvel);
        VectorScale(wishdir, -1.0f, wishdir);
    }

    VectorCopy(wishvel, wishdir);
    wishspeed = VectorNormalize(wishdir);

    PM_Accelerate(wishdir, wishspeed, 100);

    PM_StepSlideMove(1);
}

/*
===================
PM_FlyMove

Only with the flight powerup
===================
*/
static void PM_FlyMove(void)
{
    int i;
    vec3_t wishvel;
    float wishspeed;
    vec3_t wishdir;
    float scale;
    float accel;
    bool lowGravMove = false;
    bool jetPackMove = false;

    // normal slowdown
    PM_Friction();

    if ((pm->ps->clientNum < MAX_CLIENTS || PM_ControlledByPlayer()) && pm->gent && pm->gent->client &&
        (pm->gent->client->NPC_class == class_t::CLASS_BOBAFETT || pm->gent->client->NPC_class == class_t::CLASS_ROCKETTROOPER) &&
        pm->gent->client->moveType == movetype_t::MT_FLYSWIM) { // jetpack accel
        accel = pm_flyaccelerate;
        jetPackMove = true;
    }
    else if (pm->ps->gravity <= 0 && ((pm->ps->clientNum < MAX_CLIENTS || PM_ControlledByPlayer()) ||
                                      (pm->gent && pm->gent->client && pm->gent->client->moveType == movetype_t::MT_RUNJUMP))) {
        PM_CheckJump();
        accel = 1.0f;
        pm->ps->velocity[2] -= pm->ps->gravity * pml.frametime;
        pm->ps->jumpZStart = pm->ps->origin[2]; // so we don't take a lot of damage when the gravity comes back on
        lowGravMove = true;
    }
    else {
        accel = pm_flyaccelerate;
    }

    scale = PM_CmdScale(&pm->cmd);
    //
    // user intentions
    //
    if (!scale) {
        wishvel[0] = 0;
        wishvel[1] = 0;
        wishvel[2] = 0;
    }
    else {
        for (i = 0; i < 3; i++) {
            wishvel[i] = scale * pml.forward[i] * pm->cmd.forwardmove + scale * pml.right[i] * pm->cmd.rightmove;
        }
        if (jetPackMove) {
            wishvel[2] += pm->cmd.upmove;
        }
        else if (lowGravMove) {
            wishvel[2] += scale * pm->cmd.upmove;
            VectorScale(wishvel, 0.5f, wishvel);
        }
    }

    VectorCopy(wishvel, wishdir);
    wishspeed = VectorNormalize(wishdir);

    PM_Accelerate(wishdir, wishspeed, accel);

    PM_StepSlideMove(1);
}

bool PM_GroundSlideOkay(float zNormal)
{
    if (zNormal > 0) {
        if (pm->ps->velocity[2] > 0) {
            if (pm->ps->legsAnim == animNumber_t::BOTH_WALL_RUN_RIGHT || pm->ps->legsAnim == animNumber_t::BOTH_WALL_RUN_LEFT ||
                pm->ps->legsAnim == animNumber_t::BOTH_WALL_RUN_RIGHT_STOP || pm->ps->legsAnim == animNumber_t::BOTH_WALL_RUN_LEFT_STOP ||
                pm->ps->legsAnim == animNumber_t::BOTH_FORCEWALLRUNFLIP_START || pm->ps->legsAnim == animNumber_t::BOTH_FORCELONGLEAP_START ||
                pm->ps->legsAnim == animNumber_t::BOTH_FORCELONGLEAP_ATTACK || pm->ps->legsAnim == animNumber_t::BOTH_FORCELONGLEAP_LAND ||
                PM_InReboundJump(pm->ps->legsAnim)) {
                return false;
            }
        }
    }
    return true;
}
/*
===================
PM_AirMove

===================
*/
static void PM_AirMove(void)
{
    int i;
    vec3_t wishvel;
    float fmove, smove;
    vec3_t wishdir;
    float wishspeed;
    usercmd_t cmd;
    float gravMod = 1.0f;

#if METROID_JUMP
    PM_CheckJump();
#endif

    PM_Friction();

    fmove = pm->cmd.forwardmove;
    smove = pm->cmd.rightmove;

    cmd = pm->cmd;
    PM_CmdScale(&cmd);

    // set the movementDir so clients can rotate the legs for strafing
    PM_SetMovementDir();

    // project moves down to flat plane
    pml.forward[2] = 0;
    pml.right[2] = 0;
    VectorNormalize(pml.forward);
    VectorNormalize(pml.right);

    Vehicle_t* pVeh = nullptr;

    if (pm->gent->client && pm->gent->client->NPC_class == class_t::CLASS_VEHICLE) {
        pVeh = pm->gent->m_pVehicle;
    }

    if (pVeh && pVeh->m_pVehicleInfo->hoverHeight > 0) { // in a hovering vehicle, have air control

        // Flying Or Breaking, No Control
        //--------------------------------
        if (Any(pVeh->m_ulFlags & vehFlags_t::VEH_FLYING) || Any(pVeh->m_ulFlags & vehFlags_t::VEH_SLIDEBREAKING)) {
            wishspeed = 0.0f;
            VectorClear(wishvel);
            VectorClear(wishdir);
        }

        // Out Of Control - Maintain pos3 Velocity
        //-----------------------------------------
        else if ((Any(pVeh->m_ulFlags & vehFlags_t::VEH_OUTOFCONTROL)) || (Any(pVeh->m_ulFlags & vehFlags_t::VEH_STRAFERAM))) {
            VectorCopy(pm->gent->pos3, wishvel);
            VectorCopy(wishvel, wishdir);
            wishspeed = VectorNormalize(wishdir);
        }

        // Boarding - Maintain Boarding Velocity
        //---------------------------------------
        else if (pVeh->m_iBoarding) {
            VectorCopy(pVeh->m_vBoardingVelocity, wishvel);
            VectorCopy(wishvel, wishdir);
            wishspeed = VectorNormalize(wishdir);
        }

        // Otherwise, Normal Velocity
        //----------------------------
        else {
            wishspeed = pm->ps->speed;
            VectorScale(pm->ps->moveDir, pm->ps->speed, wishvel);
            VectorCopy(pm->ps->moveDir, wishdir);
        }
    }
    else if (Any(pm->ps->pm_flags & pmoveFlags_t::PMF_SLOW_MO_FALL)) { // no air-control
        VectorClear(wishvel);
    }
    else {
        for (i = 0; i < 2; i++) {
            wishvel[i] = pml.forward[i] * fmove + pml.right[i] * smove;
        }
        wishvel[2] = 0;
    }

    VectorCopy(wishvel, wishdir);
    wishspeed = VectorNormalize(wishdir);

    if ((DotProduct(pm->ps->velocity, wishdir)) < 0.0f) { // Encourage deceleration away from the current velocity
        wishspeed *= pm_airDecelRate;
    }

    // not on ground, so little effect on velocity
    float accelerate = pm_airaccelerate;
    if (pVeh && pVeh->m_pVehicleInfo->type == vehicleType_t::VH_SPEEDER) { // speeders have more control in air
        // in mid-air
        accelerate = pVeh->m_pVehicleInfo->acceleration;
        if (pml.groundPlane) { // on a slope of some kind, shouldn't have much control and should slide a lot
            accelerate *= 0.5f;
        }
        if (Any(pVeh->m_ulFlags & vehFlags_t::VEH_SLIDEBREAKING)) {
            VectorScale(pm->ps->velocity, 0.80f, pm->ps->velocity);
        }
        if (pm->ps->velocity[2] > 1000.0f) {
            pm->ps->velocity[2] = 1000.0f;
        }
    }
    PM_Accelerate(wishdir, wishspeed, accelerate);

    // we may have a ground plane that is very steep, even
    // though we don't have a groundentity
    // slide along the steep plane
    if (pml.groundPlane) {
        if (PM_GroundSlideOkay(pml.groundTrace.plane.normal[2])) {
            PM_ClipVelocity(pm->ps->velocity, pml.groundTrace.plane.normal, pm->ps->velocity, OVERCLIP);
        }
    }

    if ((pm->ps->clientNum < MAX_CLIENTS || PM_ControlledByPlayer()) &&
        pm->ps->forcePowerLevel[forcePowers_t::FP_LEVITATION] > forcePowerLevels_t::FORCE_LEVEL_0 && pm->ps->forceJumpZStart &&
        pm->ps->velocity[2] > 0) { // I am force jumping and I'm not holding the button anymore
        float curHeight = pm->ps->origin[2] - pm->ps->forceJumpZStart + (pm->ps->velocity[2] * pml.frametime);
        float maxJumpHeight = forceJumpHeight[pm->ps->forcePowerLevel[forcePowers_t::FP_LEVITATION]];
        if (curHeight >= maxJumpHeight) { // reached top, cut velocity
            pm->ps->velocity[2] = 0;
        }
    }
    if (Any(pm->ps->pm_flags & pmoveFlags_t::PMF_STUCK_TO_WALL)) {
        gravMod = 0.0f;
    }
    PM_StepSlideMove(gravMod);

    if (pVeh && Any(pm->ps->pm_flags & pmoveFlags_t::PMF_BUMPED)) {

        /*
                // Turn Vehicle In Direction Of Collision
                //----------------------------------------
                vec3_t	nAngles;
                vectoangles(pm->ps->velocity, nAngles);
                nAngles[0] = pVeh->m_pParentEntity->client->ps.viewangles[0];
                nAngles[2] = pVeh->m_pParentEntity->client->ps.viewangles[2];

                // toggle the teleport bit so the client knows to not lerp
                player->client->ps.eFlags ^= entityFlags_t::EF_TELEPORT_BIT;

                // set angles
                SetClientViewAngle( pVeh->m_pParentEntity, nAngles );
                if (pVeh->m_pPilot)
                {
                    SetClientViewAngle( pVeh->m_pPilot, nAngles );
                }

                VectorCopy(nAngles, pVeh->m_vPrevOrientation);
                VectorCopy(nAngles, pVeh->m_vOrientation);
                pVeh->m_vAngularVelocity = 0.0f;
        */

        // Reduce "Bounce Up Wall" Velocity
        //----------------------------------
        if (pm->ps->velocity[2] > 0) {
            pm->ps->velocity[2] *= 0.1f;
        }
    }
}

/*
===================
PM_WalkMove

===================
*/
static void PM_WalkMove(void)
{
    int i;
    vec3_t wishvel;
    float fmove, smove;
    vec3_t wishdir;
    float wishspeed;
    float scale;
    usercmd_t cmd;
    float accelerate;
    float vel;

    if (pm->ps->gravity < 0) { // float away
        pm->ps->velocity[2] -= pm->ps->gravity * pml.frametime;
        pm->ps->groundEntityNum = ENTITYNUM_NONE;
        pml.groundPlane = false;
        pml.walking = false;
        if (pm->waterlevel > 1) {
            PM_WaterMove();
        }
        else {
            PM_AirMove();
        }
        return;
    }

    if (pm->waterlevel > 2 && DotProduct(pml.forward, pml.groundTrace.plane.normal) > 0) {
        // begin swimming
        PM_WaterMove();
        return;
    }

    if (PM_CheckJump()) {
        // jumped away
        if (pm->waterlevel > 1) {
            PM_WaterMove();
        }
        else {
            PM_AirMove();
        }
        return;
    }

    if (pm->ps->groundEntityNum != ENTITYNUM_NONE &&              // on ground
        pm->ps->velocity[2] <= 0 &&                               // not going up
        Any(pm->ps->pm_flags & pmoveFlags_t::PMF_TIME_KNOCKBACK)) // knockback fimter on (stops friction)
    {
        pm->ps->pm_flags &= ~pmoveFlags_t::PMF_TIME_KNOCKBACK;
    }

    bool slide = false;
    if (pm->ps->pm_type == pmtype_t::PM_DEAD) {                   // corpse
        if (g_entities[pm->ps->groundEntityNum].client) {         // on a client
            if (g_entities[pm->ps->groundEntityNum].health > 0) { // a living client
                // no friction
                slide = true;
            }
        }
    }
    if (!slide) {
        PM_Friction();
    }

    if (g_debugMelee->integer) {
        if ((pm->ps->clientNum < MAX_CLIENTS || PM_ControlledByPlayer())                          // player
            && cg.renderingThirdPerson                                                            // in third person
            && (Any(pm->cmd.buttons & buttonFlags_t::BUTTON_USE) || pm->ps->leanStopDebounceTime) // holding use or leaning
            //&& (pm->ps->forcePowersActive&Bit( forcePowers_t::FP_SPEED ))
            && pm->ps->groundEntityNum != ENTITYNUM_NONE // on ground
            && !cg_usingInFrontOf)                       // nothing to use
        {                                                // holding use stops you from moving
            return;
        }
    }
    fmove = pm->cmd.forwardmove;
    smove = pm->cmd.rightmove;

    cmd = pm->cmd;
    scale = PM_CmdScale(&cmd);

    // set the movementDir so clients can rotate the legs for strafing
    PM_SetMovementDir();

    // project moves down to flat plane
    pml.forward[2] = 0;
    pml.right[2] = 0;

    // project the forward and right directions onto the ground plane
    PM_ClipVelocity(pml.forward, pml.groundTrace.plane.normal, pml.forward, OVERCLIP);
    PM_ClipVelocity(pml.right, pml.groundTrace.plane.normal, pml.right, OVERCLIP);
    //
    VectorNormalize(pml.forward);
    VectorNormalize(pml.right);

    /*	if ( ( pm->gent && pm->gent->client && pm->gent->client->NPC_class == class_t::CLASS_VEHICLE ) && pm->gent->NPC )
        {//speeder control scheme
            vec3_t	vfwd, vrt;
            AngleVectors( ((CVehicleNPC *)pm->gent->NPC)->m_vOrientation, vfwd, vrt, nullptr );

            float speed = pm->ps->speed;
            if ( fmove < 0 )
            {//going backwards
                if ( speed < 0 )
                {//speed is negative, but since our command is reverse, make speed positive
                    speed = Q_fabsf( speed );
                }
                else if ( speed > 0 )
                {//trying to move back but speed is still positive, so keep moving forward (we'll slow down eventually)
                    speed *= -1;
                }
            }
            VectorScale( vfwd, speed*fmove/127.0f, wishvel );
            //VectorMA( wishvel, pm->ps->speed*smove/127.0f, vrt, wishvel );
            wishspeed = VectorNormalize2( wishvel, wishdir );
        }
        else*/

    // Get The WishVel And WishSpeed
    //-------------------------------
    if (pm->ps->clientNum && (USENEWNAVSYSTEM || !VectorCompare(pm->ps->moveDir, vec3_origin))) { // NPC

        // If The UCmds Were Set, But Never Converted Into A MoveDir, Then Make The WishDir From UCmds
        //--------------------------------------------------------------------------------------------
        if ((fmove != 0.0f || smove != 0.0f) && VectorCompare(pm->ps->moveDir, vec3_origin)) {
            // Q_Println("Generating MoveDir");
            for (i = 0; i < 3; i++) {
                wishvel[i] = pml.forward[i] * fmove + pml.right[i] * smove;
            }

            VectorCopy(wishvel, wishdir);
            wishspeed = VectorNormalize(wishdir);
            wishspeed *= scale;
        }
        // Otherwise, Use The Move Dir
        //-----------------------------
        else {
            wishspeed = pm->ps->speed;
            VectorScale(pm->ps->moveDir, pm->ps->speed, wishvel);
            VectorCopy(pm->ps->moveDir, wishdir);
        }
    }
    else {
        for (i = 0; i < 3; i++) {
            wishvel[i] = pml.forward[i] * fmove + pml.right[i] * smove;
        }
        // when going up or down slopes the wish velocity should Not be zero
        //	wishvel[2] = 0;

        VectorCopy(wishvel, wishdir);
        wishspeed = VectorNormalize(wishdir);
        wishspeed *= scale;
    }

    // Handle negative speed.
    if (wishspeed < 0) {
        wishspeed = wishspeed * -1.0f;
        VectorScale(wishvel, -1.0f, wishvel);
        VectorScale(wishdir, -1.0f, wishdir);
    }

    // clamp the speed lower if ducking
    if (Any(pm->ps->pm_flags & pmoveFlags_t::PMF_DUCKED) && !PM_InKnockDown(pm->ps)) {
        if (wishspeed > pm->ps->speed * pm_duckScale) {
            wishspeed = pm->ps->speed * pm_duckScale;
        }
    }

    // clamp the speed lower if wading or walking on the bottom
    if (pm->waterlevel) {
        float waterScale;

        waterScale = pm->waterlevel / 3.0;
        waterScale = 1.0 - (1.0 - pm_swimScale) * waterScale;
        if (wishspeed > pm->ps->speed * waterScale) {
            wishspeed = pm->ps->speed * waterScale;
        }
    }

    // when a player gets hit, they temporarily lose
    // full control, which allows them to be moved a bit
    if (Flying == flyMode_t::FLY_HOVER) {
        accelerate = pm_vehicleaccelerate;
    }
    else if (Any(pml.groundTrace.surfaceFlags & surfaceFlags_t::SURF_SLICK) || Any(pm->ps->pm_flags & pmoveFlags_t::PMF_TIME_KNOCKBACK) ||
             Any(pm->ps->pm_flags & pmoveFlags_t::PMF_TIME_NOFRICTION)) {
        accelerate = pm_airaccelerate;
    }
    else {
        accelerate = pm_accelerate;

        // Wind Affects Acceleration
        //===================================================
        if (wishspeed > 0.0f && pm->gent && !pml.walking) {
            if (gi.WE_GetWindGusting(pm->gent->currentOrigin)) {
                vec3_t windDir;
                if (gi.WE_GetWindVector(windDir, pm->gent->currentOrigin)) {
                    if (gi.WE_IsOutside(pm->gent->currentOrigin)) {
                        VectorScale(windDir, -1.0f, windDir);
                        accelerate *= (1.0f - (DotProduct(wishdir, windDir) * 0.55f));
                    }
                }
            }
        }
        //===================================================
    }

    PM_Accelerate(wishdir, wishspeed, accelerate);

    // Q_Println("velocity = {:1.1f} {:1.1f} {:1.1f}", pm->ps->velocity[0], pm->ps->velocity[1], pm->ps->velocity[2]);
    // Q_Println("velocity1 = {:1.1f}", VectorLength(pm->ps->velocity));

    if (Any(pml.groundTrace.surfaceFlags & surfaceFlags_t::SURF_SLICK) || Any(pm->ps->pm_flags & pmoveFlags_t::PMF_TIME_KNOCKBACK) ||
        Any(pm->ps->pm_flags & pmoveFlags_t::PMF_TIME_NOFRICTION)) {
        if (pm->ps->gravity >= 0 && pm->ps->groundEntityNum != ENTITYNUM_NONE && !VectorLengthSquared(pm->ps->velocity) &&
            pml.groundTrace.plane.normal[2] ==
                1.0) { // on ground and not moving and on level ground, no reason to do stupid fucking gravity with the clipvelocity!!!!
        }
        else {
            if (!Any(pm->ps->eFlags & entityFlags_t::EF_FORCE_GRIPPED) && !Any(pm->ps->eFlags & entityFlags_t::EF_FORCE_DRAINED)) {
                pm->ps->velocity[2] -= pm->ps->gravity * pml.frametime;
            }
        }
    }
    else {
        // don't reset the z velocity for slopes
        //		pm->ps->velocity[2] = 0;
    }

    vel = VectorLength(pm->ps->velocity);

    // slide along the ground plane
    PM_ClipVelocity(pm->ps->velocity, pml.groundTrace.plane.normal, pm->ps->velocity, OVERCLIP);

    // don't decrease velocity when going up or down a slope
    VectorNormalize(pm->ps->velocity);
    VectorScale(pm->ps->velocity, vel, pm->ps->velocity);

    // don't do anything if standing still
    if (!pm->ps->velocity[0] && !pm->ps->velocity[1]) {
        return;
    }

    if (pm->ps->gravity <= 0) { // need to apply gravity since we're going to float up from ground
        PM_StepSlideMove(1);
    }
    else {
        PM_StepSlideMove(0);
    }

    // Q_Println("velocity2 = {:1.1f}", VectorLength(pm->ps->velocity));
}

/*
==============
PM_DeadMove
==============
*/
static void PM_DeadMove(void)
{
    float forward;

    // If this is a vehicle, tell him he's dead, but give him a little while to do his things.
    /*	if ( pm->gent && pm->gent->client && pm->gent->client->NPC_class == class_t::CLASS_VEHICLE && pm->gent->NPC && pm->gent->health != -99999 )
        {
            pm->gent->health = 1;
            ((CVehicleNPC *)pm->gent->NPC)->StartDeathDelay( 0 );
        }
        else
        {
            pm->gent->health = 0;
        }*/

    if (!pml.walking) {
        return;
    }

    // extra friction

    forward = VectorLength(pm->ps->velocity);
    forward -= 20;
    if (forward <= 0) {
        VectorClear(pm->ps->velocity);
    }
    else {
        VectorNormalize(pm->ps->velocity);
        VectorScale(pm->ps->velocity, forward, pm->ps->velocity);
    }
}

/*
===============
PM_NoclipMove
===============
*/
static void PM_NoclipMove(void)
{
    float speed, drop, friction, control, newspeed;
    int i;
    vec3_t wishvel;
    float fmove, smove;
    vec3_t wishdir;
    float wishspeed;
    float scale;

    if (pm->gent && pm->gent->client) {
        pm->ps->viewheight = pm->gent->client->standheight + STANDARD_VIEWHEIGHT_OFFSET;
        //		if ( !pm->gent->mins[0] || !pm->gent->mins[1] || !pm->gent->mins[2] || !pm->gent->maxs[0] || !pm->gent->maxs[1] || !pm->gent->maxs[2] )
        //		{
        //			assert(0);
        //		}

        VectorCopy(pm->gent->mins, pm->mins);
        VectorCopy(pm->gent->maxs, pm->maxs);
    }
    else {
        pm->ps->viewheight = DEFAULT_MAXS_2 + STANDARD_VIEWHEIGHT_OFFSET; // DEFAULT_VIEWHEIGHT;

        if (!DEFAULT_MINS_0 || !DEFAULT_MINS_1 || !DEFAULT_MAXS_0 || !DEFAULT_MAXS_1 || !DEFAULT_MINS_2 || !DEFAULT_MAXS_2) {
            assert(0);
        }

        pm->mins[0] = DEFAULT_MINS_0;
        pm->mins[1] = DEFAULT_MINS_1;
        pm->mins[2] = DEFAULT_MINS_2;

        pm->maxs[0] = DEFAULT_MAXS_0;
        pm->maxs[1] = DEFAULT_MAXS_1;
        pm->maxs[2] = DEFAULT_MAXS_2;
    }

    // friction

    speed = VectorLength(pm->ps->velocity);
    if (speed < 1) {
        VectorCopy(vec3_origin, pm->ps->velocity);
    }
    else {
        drop = 0;

        friction = pm_friction * 1.5; // extra friction
        control = speed < pm_stopspeed ? pm_stopspeed : speed;
        drop += control * friction * pml.frametime;

        // scale the velocity
        newspeed = speed - drop;
        if (newspeed < 0)
            newspeed = 0;
        newspeed /= speed;

        VectorScale(pm->ps->velocity, newspeed, pm->ps->velocity);
    }

    // accelerate
    scale = PM_CmdScale(&pm->cmd);
    if (Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ATTACK)) { // turbo boost
        scale *= 10;
    }
    if (Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ALT_ATTACK)) { // turbo boost
        scale *= 10;
    }

    fmove = pm->cmd.forwardmove;
    smove = pm->cmd.rightmove;

    for (i = 0; i < 3; i++)
        wishvel[i] = pml.forward[i] * fmove + pml.right[i] * smove;
    wishvel[2] += pm->cmd.upmove;

    VectorCopy(wishvel, wishdir);
    wishspeed = VectorNormalize(wishdir);
    wishspeed *= scale;

    PM_Accelerate(wishdir, wishspeed, pm_accelerate);

    // move
    VectorMA(pm->ps->origin, pml.frametime, pm->ps->velocity, pm->ps->origin);
}

//============================================================================

static float PM_DamageForDelta(int delta)
{
    float damage = delta;
    if (pm->gent->NPC) {
        if (pm->ps->weapon == weapon_t::WP_SABER ||
            (pm->gent->client &&
             pm->gent->client->NPC_class == class_t::CLASS_REBORN)) { // FIXME: for now Jedi take no falling damage, but really they should if pushed off?
            damage = 0;
        }
    }
    else if (pm->ps->clientNum < MAX_CLIENTS) {
        if (damage < 50) {
            if (damage > 24) {
                damage = damage - 25;
            }
        }
        else {
            damage *= 0.5f;
        }
    }
    return damage * 0.5f;
}

static void PM_CrashLandDamage(int damage)
{
    if (pm->gent) {
        damageFlags_t dflags = damageFlags_t::DAMAGE_NO_ARMOR;
        if (pm->gent->NPC && Any(pm->gent->NPC->aiFlags & npcAiFlags_t::NPCAI_DIE_ON_IMPACT)) {
            damage = 1000;
            dflags |= damageFlags_t::DAMAGE_DIE_ON_IMPACT;
        }
        else {
            damage = PM_DamageForDelta(damage);

            if (Any(pm->gent->flags & gentityFlags_t::FL_NO_IMPACT_DMG))
                return;
        }

        if (damage) {
            pm->gent->painDebounceTime = level.time + 200; // no normal pain sound
            G_Damage(pm->gent, nullptr, player, nullptr, nullptr, damage, dflags, meansOfDeath_t::MOD_FALLING);
        }
    }
}

/*
static float PM_CrashLandDelta( vec3_t org, vec3_t prevOrg, vec3_t prev_vel, float grav, int waterlevel )
{
    float		delta;
    float		dist;
    float		vel, acc;
    float		t;
    float		a, b, c, den;

    // calculate the exact velocity on landing
    dist = org[2] - prevOrg[2];
    vel = prev_vel[2];
    acc = -grav;

    a = acc / 2;
    b = vel;
    c = -dist;

    den =  b * b - 4 * a * c;
    if ( den < 0 )
    {
        return 0;
    }
    t = (-b - Q_sqrtf( den ) ) / ( 2 * a );

    delta = vel + t * acc;
    delta = delta*delta * 0.0001;

    // never take falling damage if completely underwater
    if ( waterlevel == 3 )
    {
        return 0;
    }
    // reduce falling damage if there is standing water
    if ( waterlevel == 2 )
    {
        delta *= 0.25;
    }
    if ( waterlevel == 1 )
    {
        delta *= 0.5;
    }

    return delta;
}
*/

static float PM_CrashLandDelta(vec3_t prev_vel, int waterlevel)
{
    float delta;

    if (pm->waterlevel == 3) {
        return 0;
    }
    delta = Q_fabsf(prev_vel[2]) / 10; // VectorLength( prev_vel )

    // reduce falling damage if there is standing water
    if (pm->waterlevel == 2) {
        delta *= 0.25;
    }
    if (pm->waterlevel == 1) {
        delta *= 0.5;
    }

    return delta;
}

std::optional<animNumber_t> PM_GetLandingAnim(void)
{
    animNumber_t anim = pm->ps->legsAnim;

    // special cases:
    if (anim == animNumber_t::BOTH_FLIP_ATTACK7 || anim == animNumber_t::BOTH_FLIP_HOLD7) {
        return animNumber_t::BOTH_FLIP_LAND;
    }
    else if (anim == animNumber_t::BOTH_FLIP_LAND) {
        if (!g_allowBunnyhopping->integer) {
            // stick landings some
            pm->ps->velocity[0] *= 0.5f;
            pm->ps->velocity[1] *= 0.5f;
        }
        return animNumber_t::BOTH_LAND1;
    }
    else if (PM_InAirKickingAnim(anim)) {
        switch (anim) {
        case animNumber_t::BOTH_A7_KICK_F_AIR:
            return animNumber_t::BOTH_FORCELAND1;
            break;
        case animNumber_t::BOTH_A7_KICK_B_AIR:
            return animNumber_t::BOTH_FORCELANDBACK1;
            break;
        case animNumber_t::BOTH_A7_KICK_R_AIR:
            return animNumber_t::BOTH_FORCELANDRIGHT1;
            break;
        case animNumber_t::BOTH_A7_KICK_L_AIR:
            return animNumber_t::BOTH_FORCELANDLEFT1;
            break;
        default:
            break;
        }
    }

    if (PM_SpinningAnim(anim) || PM_SaberInSpecialAttack(anim)) {
        return std::nullopt;
    }
    switch (anim) {
    case animNumber_t::BOTH_FORCEJUMPLEFT1:
    case animNumber_t::BOTH_FORCEINAIRLEFT1:
        anim = animNumber_t::BOTH_FORCELANDLEFT1;
        if (!g_allowBunnyhopping->integer) {
            // stick landings some
            pm->ps->velocity[0] *= 0.5f;
            pm->ps->velocity[1] *= 0.5f;
        }
        break;
    case animNumber_t::BOTH_FORCEJUMPRIGHT1:
    case animNumber_t::BOTH_FORCEINAIRRIGHT1:
        anim = animNumber_t::BOTH_FORCELANDRIGHT1;
        if (!g_allowBunnyhopping->integer) {
            // stick landings some
            pm->ps->velocity[0] *= 0.5f;
            pm->ps->velocity[1] *= 0.5f;
        }
        break;
    case animNumber_t::BOTH_FORCEJUMP1:
    case animNumber_t::BOTH_FORCEINAIR1:
        if (!g_allowBunnyhopping->integer) {
            // stick landings some
            pm->ps->velocity[0] *= 0.5f;
            pm->ps->velocity[1] *= 0.5f;
        }
        anim = animNumber_t::BOTH_FORCELAND1;
        break;
    case animNumber_t::BOTH_FORCEJUMPBACK1:
    case animNumber_t::BOTH_FORCEINAIRBACK1:
        if (!g_allowBunnyhopping->integer) {
            // stick landings some
            pm->ps->velocity[0] *= 0.5f;
            pm->ps->velocity[1] *= 0.5f;
        }
        anim = animNumber_t::BOTH_FORCELANDBACK1;
        break;
    case animNumber_t::BOTH_JUMPLEFT1:
    case animNumber_t::BOTH_INAIRLEFT1:
        anim = animNumber_t::BOTH_LANDLEFT1;
        if (!g_allowBunnyhopping->integer) {
            // stick landings some
            pm->ps->velocity[0] *= 0.5f;
            pm->ps->velocity[1] *= 0.5f;
        }
        break;
    case animNumber_t::BOTH_JUMPRIGHT1:
    case animNumber_t::BOTH_INAIRRIGHT1:
        anim = animNumber_t::BOTH_LANDRIGHT1;
        if (!g_allowBunnyhopping->integer) {
            // stick landings some
            pm->ps->velocity[0] *= 0.5f;
            pm->ps->velocity[1] *= 0.5f;
        }
        break;
    case animNumber_t::BOTH_JUMP1:
    case animNumber_t::BOTH_INAIR1:
        anim = animNumber_t::BOTH_LAND1;
        if (!g_allowBunnyhopping->integer) {
            // stick landings some
            pm->ps->velocity[0] *= 0.5f;
            pm->ps->velocity[1] *= 0.5f;
        }
        break;
    case animNumber_t::BOTH_JUMPBACK1:
    case animNumber_t::BOTH_INAIRBACK1:
        anim = animNumber_t::BOTH_LANDBACK1;
        if (!g_allowBunnyhopping->integer) {
            // stick landings some
            pm->ps->velocity[0] *= 0.5f;
            pm->ps->velocity[1] *= 0.5f;
        }
        break;
    case animNumber_t::BOTH_BUTTERFLY_LEFT:
    case animNumber_t::BOTH_BUTTERFLY_RIGHT:
    case animNumber_t::BOTH_BUTTERFLY_FL1:
    case animNumber_t::BOTH_BUTTERFLY_FR1:
    case animNumber_t::BOTH_FJSS_TR_BL:
    case animNumber_t::BOTH_FJSS_TL_BR:
    case animNumber_t::BOTH_LUNGE2_B__T_:
    case animNumber_t::BOTH_FORCELEAP2_T__B_:
    case animNumber_t::BOTH_ARIAL_LEFT:
    case animNumber_t::BOTH_ARIAL_RIGHT:
    case animNumber_t::BOTH_ARIAL_F1:
    case animNumber_t::BOTH_CARTWHEEL_LEFT:
    case animNumber_t::BOTH_CARTWHEEL_RIGHT:
    case animNumber_t::BOTH_JUMPFLIPSLASHDOWN1: // #
    case animNumber_t::BOTH_JUMPFLIPSTABDOWN:   // #
    case animNumber_t::BOTH_JUMPATTACK6:
    case animNumber_t::BOTH_JUMPATTACK7:
    case animNumber_t::BOTH_A7_KICK_F:
    case animNumber_t::BOTH_A7_KICK_B:
    case animNumber_t::BOTH_A7_KICK_R:
    case animNumber_t::BOTH_A7_KICK_L:
    case animNumber_t::BOTH_A7_KICK_S:
    case animNumber_t::BOTH_A7_KICK_BF:
    case animNumber_t::BOTH_A7_KICK_RL:
    case animNumber_t::BOTH_A7_KICK_F_AIR:
    case animNumber_t::BOTH_A7_KICK_B_AIR:
    case animNumber_t::BOTH_A7_KICK_R_AIR:
    case animNumber_t::BOTH_A7_KICK_L_AIR:
    case animNumber_t::BOTH_STABDOWN:
    case animNumber_t::BOTH_STABDOWN_STAFF:
    case animNumber_t::BOTH_STABDOWN_DUAL:
    case animNumber_t::BOTH_A6_SABERPROTECT:
    case animNumber_t::BOTH_A7_SOULCAL:
    case animNumber_t::BOTH_A1_SPECIAL:
    case animNumber_t::BOTH_A2_SPECIAL:
    case animNumber_t::BOTH_A3_SPECIAL:
    case animNumber_t::BOTH_PULL_IMPALE_STAB:
    case animNumber_t::BOTH_PULL_IMPALE_SWING:
        return std::nullopt;
    case animNumber_t::BOTH_FORCELONGLEAP_START:
    case animNumber_t::BOTH_FORCELONGLEAP_ATTACK:
        return animNumber_t::BOTH_FORCELONGLEAP_LAND;
        break;
    case animNumber_t::BOTH_WALL_RUN_LEFT:  // #
    case animNumber_t::BOTH_WALL_RUN_RIGHT: // #
        if (pm->ps->legsAnimTimer > 500) {  // only land at end of anim
            return std::nullopt;
        }
        // NOTE: falls through on purpose!
    default:
        if (Any(pm->ps->pm_flags & pmoveFlags_t::PMF_BACKWARDS_JUMP)) {
            anim = animNumber_t::BOTH_LANDBACK1;
        }
        else {
            anim = animNumber_t::BOTH_LAND1;
        }
        if (!g_allowBunnyhopping->integer) {
            // stick landings some
            pm->ps->velocity[0] *= 0.5f;
            pm->ps->velocity[1] *= 0.5f;
        }
        break;
    }
    return anim;
}

void G_StartRoll(gentity_t* ent, animNumber_t anim)
{
    NPC_SetAnim(ent, setAnimParts_t::SETANIM_BOTH, anim,
                setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD | setAnimFlags_t::SETANIM_FLAG_HOLDLESS);
    ent->client->ps.weaponTime = ent->client->ps.torsoAnimTimer - 200; // just to make sure it's cleared when roll is done
    G_AddEvent(ent, entity_event_t::EV_ROLL, 0);
    ent->client->ps.saberMove = saberMoveName_t::LS_NONE;
}

static bool PM_TryRoll(void)
{
    float rollDist = 192; // was 64;
    if (PM_SaberInAttack(pm->ps->saberMove) || PM_SaberInSpecialAttack(pm->ps->torsoAnim) || PM_SpinningSaberAnim(pm->ps->legsAnim) ||
        ((pm->ps->clientNum < MAX_CLIENTS || PM_ControlledByPlayer()) &&
         PM_SaberInStart(pm->ps->saberMove))) { // attacking or spinning (or, if player, starting an attack)
        if (PM_CanRollFromSoulCal(pm->ps)) {    // hehe
        }
        else {
            return false;
        }
    }
    if ((pm->ps->clientNum < MAX_CLIENTS || PM_ControlledByPlayer()) && (!cg.renderingThirdPerson || cg.zoomMode)) { // player can't do this in 1st person
        return false;
    }
    if (!pm->gent) {
        return false;
    }
    if (Any(pm->ps->saber[0].saberFlags & saberFlags_t::SFL_NO_ROLLS)) {
        return false;
    }
    if (pm->ps->dualSabers && Any(pm->ps->saber[1].saberFlags & saberFlags_t::SFL_NO_ROLLS)) {
        return false;
    }
    if (pm->ps->clientNum && pm->gent->NPC) {                                     // NPC
        if (Any(pm->gent->NPC->scriptFlags & scriptFlags_t::SCF_NO_ACROBATICS)) { // scripted to never do acrobatics
            return false;
        }

        if (pm->ps->weapon == weapon_t::WP_SABER) { // jedi/reborn
            if (pm->gent->NPC->rank != rank_t::RANK_CREWMAN &&
                pm->gent->NPC->rank < rank_t::RANK_LT_JG) { // reborn/jedi who are not acrobats or fencers can't do any of these acrobatics
                return false;
            }
        }
        else {                                       // non-jedi/reborn
            if (pm->ps->weapon != weapon_t::WP_NONE) // not empty-handed...who would that be???
            {                                        // only jedi/reborn NPCs should be able to do rolls (with a few exceptions)
                if (!pm->gent || !pm->gent->client ||
                    (pm->gent->client->NPC_class != class_t::CLASS_BOBAFETT  // boba can roll with it, baby
                     && pm->gent->client->NPC_class != class_t::CLASS_REBORN // reborn using weapons other than saber can still roll
                     )) {                                                    // can't roll
                    return false;
                }
            }
        }
    }

    vec3_t fwd, right, traceto, mins = {pm->mins[0], pm->mins[1], pm->mins[2] + STEPSIZE},
                                maxs = {pm->maxs[0], pm->maxs[1], (float)pm->gent->client->crouchheight}, fwdAngles = {0, pm->ps->viewangles[YAW], 0};
    trace_t trace;
    std::optional<animNumber_t> anim;
    AngleVectors(fwdAngles, fwd, right, nullptr);
    // FIXME: trace ahead for clearance to roll
    if (pm->cmd.forwardmove) {
        if (Any(pm->ps->pm_flags & pmoveFlags_t::PMF_BACKWARDS_RUN)) {
            anim = animNumber_t::BOTH_ROLL_B;
            VectorMA(pm->ps->origin, -rollDist, fwd, traceto);
        }
        else {
            anim = animNumber_t::BOTH_ROLL_F;
            VectorMA(pm->ps->origin, rollDist, fwd, traceto);
        }
    }
    else if (pm->cmd.rightmove > 0) {
        anim = animNumber_t::BOTH_ROLL_R;
        VectorMA(pm->ps->origin, rollDist, right, traceto);
    }
    else if (pm->cmd.rightmove < 0) {
        anim = animNumber_t::BOTH_ROLL_L;
        VectorMA(pm->ps->origin, -rollDist, right, traceto);
    }
    else { //???
    }
    if (anim) {
        bool roll = false;
        contentsFlags_t clipmask = contentsFlags_t::CONTENTS_SOLID;
        if (pm->ps->clientNum) {
            clipmask |= (contentsFlags_t::CONTENTS_MONSTERCLIP | contentsFlags_t::CONTENTS_BOTCLIP);
        }
        else {
            if (pm->gent && pm->gent->enemy && pm->gent->enemy->health > 0) { // player can always roll in combat
                roll = true;
            }
            else {
                clipmask |= contentsFlags_t::CONTENTS_PLAYERCLIP;
            }
        }
        if (!roll) {
            pm->trace(&trace, pm->ps->origin, mins, maxs, traceto, pm->ps->clientNum, clipmask, EG2_Collision::G2_NOCOLLIDE);
            if (trace.fraction >= 1.0f) { // okay, clear, check for a bottomless drop
                vec3_t top;
                VectorCopy(traceto, top);
                traceto[2] -= 256;
                pm->trace(&trace, top, mins, maxs, traceto, pm->ps->clientNum, contentsFlags_t::CONTENTS_SOLID, EG2_Collision::G2_NOCOLLIDE);
                if (trace.fraction < 1.0f) { // not a bottomless drop
                    roll = true;
                }
            }
            else {                       // hit an architectural obstruction
                if (pm->ps->clientNum) { // NPCs don't care about rolling into walls, just off ledges
                    if (!Any(trace.contents & contentsFlags_t::CONTENTS_BOTCLIP)) {
                        roll = true;
                    }
                }
                else if (G_EntIsDoor(trace.entityNum)) {        // okay to roll into a door
                    if (G_EntIsUnlockedDoor(trace.entityNum)) { // if it's an auto-door
                        roll = true;
                    }
                }
                else { // check other conditions
                    gentity_t* traceEnt = &g_entities[trace.entityNum];
                    if (traceEnt && Any(traceEnt->svFlags & svFlags_t::SVF_GLASS_BRUSH)) { // okay to roll through glass
                        roll = true;
                    }
                }
            }
        }
        if (roll) {
            G_StartRoll(pm->gent, *anim);
            return true;
        }
    }
    return false;
}

extern void CG_LandingEffect(vec3_t origin, vec3_t normal, surfaceMaterial_t material);
static void PM_CrashLandEffect(void)
{
    if (pm->waterlevel) {
        return;
    }
    float delta = Q_fabsf(pml.previous_velocity[2]) / 10; // VectorLength( pml.previous_velocity );?
    if (delta >= 30) {
        vec3_t bottom = {pm->ps->origin[0], pm->ps->origin[1], pm->ps->origin[2] + pm->mins[2] + 1};
        CG_LandingEffect(bottom, pml.groundTrace.plane.normal, SURF_Material(pml.groundTrace.surfaceFlags));
    }
}
/*
=================
PM_CrashLand

Check for hard landings that generate sound events
=================
*/
static void PM_CrashLand(void)
{
    float delta = 0;
    bool forceLanding = false;

    if (pm->gent && pm->gent->client && pm->gent->client->NPC_class == class_t::CLASS_VEHICLE) {
        if (pm->gent->m_pVehicle->m_pVehicleInfo->type != vehicleType_t::VH_ANIMAL) {
            float dot = DotProduct(pm->ps->velocity, pml.groundTrace.plane.normal);
            // Q_Println("{}:crashland {:4.2f}", c_pmove, pm->ps->velocity[2]);
            if (dot < -100.0f) {
                // NOTE: never hits this anyway
                if (pm->gent->m_pVehicle->m_pVehicleInfo->iImpactFX) { // make sparks
                    if (!Q_irand(0, 3)) {                              // FIXME: debounce
                        G_PlayEffect(pm->gent->m_pVehicle->m_pVehicleInfo->iImpactFX, pm->ps->origin, pml.groundTrace.plane.normal);
                    }
                }
                int damage = Q_floorf(Q_fabsf(dot + 100) / 10.0f);
                if (damage >= 0) {
                    G_Damage(pm->gent, nullptr, nullptr, nullptr, nullptr, damage, damageFlags_t::DAMAGE_NORMAL, meansOfDeath_t::MOD_FALLING);
                }
            }
        }
        return;
    }

    if (Any(pm->ps->pm_flags & pmoveFlags_t::PMF_TRIGGER_PUSHED)) {
        delta = 21; //?
        forceLanding = true;
    }
    else {
        if (pm->gent && pm->gent->NPC &&
            Any(pm->gent->NPC->aiFlags & npcAiFlags_t::NPCAI_DIE_ON_IMPACT)) { // have to do death on impact if we are falling to our death, FIXME: should we
                                                                               // avoid any additional damage this func?
            PM_CrashLandDamage(1000);
        }
        else if (pm->gent && pm->gent->client &&
                 (pm->gent->client->NPC_class == class_t::CLASS_BOBAFETT || pm->gent->client->NPC_class == class_t::CLASS_ROCKETTROOPER)) {
            if (JET_Flying(pm->gent)) {
                if (pm->gent->client->NPC_class == class_t::CLASS_BOBAFETT ||
                    (pm->gent->client->NPC_class == class_t::CLASS_ROCKETTROOPER && pm->gent->NPC && pm->gent->NPC->rank < rank_t::RANK_LT)) {
                    JET_FlyStop(pm->gent);
                }
                else {
                    pm->ps->velocity[2] += Q_flrand(100, 200);
                }
                PM_AddEvent(entity_event_t::EV_FALL_SHORT);
            }
            if (pm->ps->forceJumpZStart) { // we were force-jumping
                forceLanding = true;
            }
            delta = 1;
        }
        else if (pm->ps->jumpZStart && (pm->ps->forcePowerLevel[forcePowers_t::FP_LEVITATION] >= forcePowerLevels_t::FORCE_LEVEL_1 ||
                                        (pm->ps->clientNum < MAX_CLIENTS || PM_ControlledByPlayer()))) { // we were force-jumping
            if (pm->ps->origin[2] >= pm->ps->jumpZStart) {                                               // we landed at same height or higher than we landed
                if (pm->ps->forceJumpZStart) {                                                           // we were force-jumping
                    forceLanding = true;
                }
                delta = 0;
            }
            else { // take off some of it, at least
                delta = (pm->ps->jumpZStart - pm->ps->origin[2]);
                float dropAllow = forceJumpHeight[pm->ps->forcePowerLevel[forcePowers_t::FP_LEVITATION]];
                if (dropAllow < 128) { // always allow a drop from 128, at least
                    dropAllow = 128;
                }
                if (delta > forceJumpHeight[forcePowerLevels_t::FORCE_LEVEL_1]) { // will have to use force jump ability to absorb some of it
                    forceLanding = true;                                          // absorbed some - just to force the correct animation to play below
                }
                delta = (delta - dropAllow) / 2;
            }
            if (delta < 1) {
                delta = 1;
            }
        }

        if (!delta) {
            delta = PM_CrashLandDelta(pml.previous_velocity, pm->waterlevel);
        }
    }

    PM_CrashLandEffect();

    if (Any(pm->ps->pm_flags & pmoveFlags_t::PMF_DUCKED) &&
        (level.time - pm->ps->lastOnGround) > 500) {                 // must be crouched and have been inthe air for half a second minimum
        if (!PM_InOnGroundAnim(pm->ps) && !PM_InKnockDown(pm->ps)) { // roll!
            if (PM_TryRoll()) {                                      // absorb some impact
                delta *= 0.5f;
            }
        }
    }

    // If he just entered the water (from a fall presumably), absorb some of the impact.
    if (pm->waterlevel >= 2) {
        delta *= 0.4f;
    }

    if (delta < 1) {
        AddSoundEvent(pm->gent, pm->ps->origin, 32, alertEventLevel_e::AEL_MINOR, false, true);
        return;
    }

    bool deadFallSound = false;
    if (!PM_InDeathAnim()) {
        if (PM_InAirKickingAnim(pm->ps->legsAnim) && pm->ps->torsoAnim == pm->ps->legsAnim) {
            const std::optional<animNumber_t> anim = PM_GetLandingAnim();
            if (anim) { // interrupting a kick clears everything
                PM_SetAnim(pm, setAnimParts_t::SETANIM_BOTH, *anim, setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD,
                           100); // Only blend over 100ms
                pm->ps->saberMove = saberMoveName_t::LS_READY;
                pm->ps->weaponTime = 0;
                if (!g_allowBunnyhopping->integer) {
                    // stick landings some
                    pm->ps->velocity[0] *= 0.5f;
                    pm->ps->velocity[1] *= 0.5f;
                }
            }
        }
        else if (pm->gent && pm->gent->client && pm->gent->client->NPC_class == class_t::CLASS_ROCKETTROOPER) { // rockettroopers are simpler
            const std::optional<animNumber_t> anim = PM_GetLandingAnim();
            if (anim) {
                if (pm->gent->NPC && pm->gent->NPC->rank < rank_t::RANK_LT) { // special case: ground-based rocket troopers *always* play land anim on whole
                                                                              // body
                    PM_SetAnim(pm, setAnimParts_t::SETANIM_BOTH, *anim, setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD,
                               100); // Only blend over 100ms
                }
                else {
                    PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, *anim, setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD,
                               100); // Only blend over 100ms
                }
            }
        }
        else if (pm->cmd.upmove >= 0 && !PM_InKnockDown(pm->ps) && !PM_InRoll(pm->ps)) { // not crouching
            if (delta > 10 || Any(pm->ps->pm_flags & pmoveFlags_t::PMF_BACKWARDS_JUMP) || (pm->ps->forcePowersActive & Bit(forcePowers_t::FP_LEVITATION)) ||
                forceLanding) // EV_FALL_SHORT or jumping back or force-land
            {                 // decide which landing animation to use
                if (pm->gent && pm->gent->client &&
                    (pm->gent->client->NPC_class == class_t::CLASS_RANCOR || pm->gent->client->NPC_class == class_t::CLASS_WAMPA)) {
                }
                else {
                    const std::optional<animNumber_t> anim = PM_GetLandingAnim();
                    if (anim) {
                        if (PM_FlippingAnim(pm->ps->torsoAnim) || PM_SpinningAnim(pm->ps->torsoAnim) ||
                            pm->ps->torsoAnim == animNumber_t::BOTH_FLIP_LAND) { // interrupt these if we're going to play a land
                            pm->ps->torsoAnimTimer = 0;
                        }
                        if (anim == animNumber_t::BOTH_FORCELONGLEAP_LAND) {
                            if (pm->gent) {
                                G_SoundOnEnt(pm->gent, sound::SoundClass::World, sound::Slot::None, "sound/player/slide.wav");
                            }
                            PM_SetAnim(pm, setAnimParts_t::SETANIM_BOTH, *anim, setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD,
                                       100); // Only blend over 100ms
                        }
                        else if (anim == animNumber_t::BOTH_FLIP_LAND || (pm->ps->torsoAnim == animNumber_t::BOTH_FLIP_LAND)) {
                            PM_SetAnim(pm, setAnimParts_t::SETANIM_BOTH, *anim, setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD,
                                       100); // Only blend over 100ms
                        }
                        else if (PM_InAirKickingAnim(pm->ps->legsAnim) && pm->ps->torsoAnim == pm->ps->legsAnim) { // interrupting a kick clears everything
                            PM_SetAnim(pm, setAnimParts_t::SETANIM_BOTH, *anim, setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD,
                                       100); // Only blend over 100ms
                            pm->ps->saberMove = saberMoveName_t::LS_READY;
                            pm->ps->weaponTime = 0;
                        }
                        else if (PM_ForceJumpingAnim(pm->ps->legsAnim) &&
                                 pm->ps->torsoAnim ==
                                     pm->ps->legsAnim) { // special case: if land during one of these, set the torso, too, if it's not doing something else
                            PM_SetAnim(pm, setAnimParts_t::SETANIM_BOTH, *anim, setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD,
                                       100); // Only blend over 100ms
                        }
                        else {
                            PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, *anim, setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD,
                                       100); // Only blend over 100ms
                        }
                    }
                }
            }
        }
    }
    else {
        pm->ps->gravity = 1.0;
        // PM_CrashLandDamage( delta );
        if (pm->gent) {
            if ((!Any(pml.groundTrace.surfaceFlags & surfaceFlags_t::SURF_NODAMAGE)) &&
                //				(!Any( pml.groundTrace.contents & contentsFlags_t::CONTENTS_NODROP )) &&
                (!Any(pm->pointcontents(pm->ps->origin, pm->ps->clientNum) & contentsFlags_t::CONTENTS_NODROP))) {
                if (pm->waterlevel < 2) { // don't play fallsplat when impact in the water
                    deadFallSound = true;
                    if (!Any(pm->ps->eFlags & entityFlags_t::EF_NODRAW)) { // no sound if no draw
                        if (delta >= 75) {
                            G_SoundOnEnt(pm->gent, sound::SoundClass::Body, sound::Slot::None, "sound/player/fallsplat.wav");
                        }
                        else {
                            G_SoundOnEnt(pm->gent, sound::SoundClass::Body, sound::Slot::None,
                                         Q_Format("sound/player/bodyfall_human{}.wav", Q_irand(1, 3)).c_str());
                        }
                    }
                }
                else {
                    G_SoundOnEnt(pm->gent, sound::SoundClass::Body, sound::Slot::None, Q_Format("sound/player/bodyfall_water{}.wav", Q_irand(1, 3)).c_str());
                }
                if (gi.sound->GetVoiceState(pm->ps->clientNum) != sound::VoiceState::NotTalking && pm->gent->NPC &&
                    Any(pm->gent->NPC->aiFlags & npcAiFlags_t::NPCAI_DIE_ON_IMPACT)) { // I was talking, so cut it off... with a jump sound?
                    if (!Any(pm->ps->eFlags & entityFlags_t::EF_NODRAW)) {             // no sound if no draw
                        G_SoundOnEnt(pm->gent, sound::SoundClass::VoiceQuiet, sound::Slot::Voice, "*pain100.wav");
                    }
                }
            }
        }
        if (pm->ps->legsAnim == animNumber_t::BOTH_FALLDEATH1 || pm->ps->legsAnim == animNumber_t::BOTH_FALLDEATH1INAIR) { // FIXME: add a little bounce?
            // FIXME: cut voice channel?
            pmtype_t old_pm_type = pm->ps->pm_type;
            pm->ps->pm_type = pmtype_t::PM_NORMAL;
            // Hack because for some reason PM_SetAnim just returns if you're dead...???
            PM_SetAnim(pm, setAnimParts_t::SETANIM_BOTH, animNumber_t::BOTH_FALLDEATH1LAND,
                       setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD);
            pm->ps->pm_type = old_pm_type;
            AddSoundEvent(pm->gent, pm->ps->origin, 256, alertEventLevel_e::AEL_SUSPICIOUS, false, true);
            return;
        }
    }

    // create a local entity event to play the sound

    if (pm->gent && pm->gent->client && pm->gent->client->respawnTime >= level.time - 500) { // just spawned in, don't make a noise
        return;
    }

    if (delta >= 75) {
        if (!deadFallSound) {
            if (!Any(pm->ps->eFlags & entityFlags_t::EF_NODRAW)) { // no sound if no draw
                PM_AddEvent(entity_event_t::EV_FALL_FAR);
            }
        }
        if (!Any(pml.groundTrace.surfaceFlags & surfaceFlags_t::SURF_NODAMAGE)) {
            PM_CrashLandDamage(delta);
        }
        if (pm->gent) {
            if (pm->gent->s.number == 0) {
                vec3_t bottom;

                VectorCopy(pm->ps->origin, bottom);
                bottom[2] += pm->mins[2];
                //	if ( pm->gent->client && pm->gent->client->playerTeam != TEAM_DISGUISE )
                {
                    AddSoundEvent(pm->gent, bottom, 256, alertEventLevel_e::AEL_SUSPICIOUS, false, true);
                }
            }
            else if (pm->ps->stats[statIndex_t::STAT_HEALTH] <= 0 && pm->gent && pm->gent->enemy) {
                AddSoundEvent(pm->gent->enemy, pm->ps->origin, 256, alertEventLevel_e::AEL_DISCOVERED, false, true);
            }
        }
    }
    else if (delta >= 50) {
        // this is a pain grunt, so don't play it if dead
        if (pm->ps->stats[statIndex_t::STAT_HEALTH] > 0) {
            if (!deadFallSound) {
                if (!Any(pm->ps->eFlags & entityFlags_t::EF_NODRAW)) { // no sound if no draw
                    PM_AddEvent(entity_event_t::EV_FALL_MEDIUM);       // damage is dealt in g_active, ClientEvents
                }
            }
            if (pm->gent) {
                if (!Any(pml.groundTrace.surfaceFlags & surfaceFlags_t::SURF_NODAMAGE)) {
                    PM_CrashLandDamage(delta);
                }
                if (pm->gent->s.number == 0) {
                    vec3_t bottom;

                    VectorCopy(pm->ps->origin, bottom);
                    bottom[2] += pm->mins[2];
                    //	if ( pm->gent->client && pm->gent->client->playerTeam != TEAM_DISGUISE )
                    {
                        AddSoundEvent(pm->gent, bottom, 256, alertEventLevel_e::AEL_MINOR, false, true);
                    }
                }
            }
        }
    }
    else if (delta >= 30) {
        if (!deadFallSound) {
            if (!Any(pm->ps->eFlags & entityFlags_t::EF_NODRAW)) { // no sound if no draw
                PM_AddEvent(entity_event_t::EV_FALL_SHORT);
            }
        }
        if (pm->gent) {
            if (pm->gent->s.number == 0) {
                vec3_t bottom;

                VectorCopy(pm->ps->origin, bottom);
                bottom[2] += pm->mins[2];
                //		if ( pm->gent->client && pm->gent->client->playerTeam != TEAM_DISGUISE )
                {
                    AddSoundEvent(pm->gent, bottom, 128, alertEventLevel_e::AEL_MINOR, false, true);
                }
            }
            else {
                if (!Any(pml.groundTrace.surfaceFlags & surfaceFlags_t::SURF_NODAMAGE)) {
                    PM_CrashLandDamage(delta);
                }
            }
        }
    }
    else {
        if (!deadFallSound) {
            if (!Any(pm->ps->pm_flags & pmoveFlags_t::PMF_DUCKED) || !Q_irand(0, 3)) { // only 25% chance of making landing alert when ducked
                AddSoundEvent(pm->gent, pm->ps->origin, 32, alertEventLevel_e::AEL_MINOR, false, true);
            }
            if (!Any(pm->ps->eFlags & entityFlags_t::EF_NODRAW)) { // no sound if no draw
                if (forceLanding) {                                // we were force-jumping
                    PM_AddEvent(entity_event_t::EV_FALL_SHORT);
                }
                else {
                    // moved to cg_player				PM_AddEvent( PM_FootstepForSurface() );
                }
            }
        }
    }

    // start footstep cycle over
    pm->ps->bobCycle = 0;
    if (pm->gent && pm->gent->client) { // stop the force push effect when you land
        pm->gent->forcePushTime = 0;
    }
}

/*
=============
PM_CorrectAllSolid
=============
*/
static void PM_CorrectAllSolid(void)
{
    if (pm->debugLevel) {
        Q_Println("{}:allsolid", c_pmove); // NOTENOTE: If this ever happens, I'd really like to see this print!
    }

    // FIXME: jitter around

    pm->ps->groundEntityNum = ENTITYNUM_NONE;
    pml.groundPlane = false;
    pml.walking = false;
}

bool FlyingCreature(gentity_t* ent)
{
    if (ent->client->ps.gravity <= 0 && Any(ent->svFlags & svFlags_t::SVF_CUSTOM_GRAVITY)) {
        return true;
    }
    return false;
}

bool PM_RocketeersAvoidDangerousFalls(void)
{
    if (pm->gent->NPC && pm->gent->client &&
        (pm->gent->client->NPC_class == class_t::CLASS_BOBAFETT ||
         pm->gent->client->NPC_class == class_t::CLASS_ROCKETTROOPER)) { // fixme:  fall through if jetpack broken?
        if (JET_Flying(pm->gent)) {
            if (pm->gent->client->NPC_class == class_t::CLASS_BOBAFETT) {
                pm->gent->client->jetPackTime = level.time + 2000;
                // Wait, what if the effect is already playing, how do we know???
                // G_PlayEffect( G_EffectIndex( "boba/jetSP" ), pm->gent->playerModel, pm->gent->genericBolt1, pm->gent->s.number, pm->gent->currentOrigin,
                // pm->gent->client->jetPackTime-level.time );
            }
            else {
                pm->gent->client->jetPackTime = Q3_INFINITE;
            }
        }
        else {
            TIMER_Set(pm->gent, "jetRecharge", 0);
            JET_FlyStart(pm->gent);
        }
        return true;
    }
    return false;
}

static void PM_FallToDeath(void)
{
    if (!pm->gent) {
        return;
    }

    if (PM_RocketeersAvoidDangerousFalls()) {
        return;
    }

    // If this is a vehicle, more precisely an animal...
    if (pm->gent->client->NPC_class == class_t::CLASS_VEHICLE && pm->gent->m_pVehicle->m_pVehicleInfo->type == vehicleType_t::VH_ANIMAL) {
        Vehicle_t* pVeh = pm->gent->m_pVehicle;
        pVeh->m_pVehicleInfo->EjectAll(pVeh);
    }
    else {
        if (PM_HasAnimation(pm->gent, animNumber_t::BOTH_FALLDEATH1)) {
            PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_FALLDEATH1,
                       setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD);
        }
        else {
            PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_DEATH1, setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD);
        }
        G_SoundOnEnt(pm->gent, sound::SoundClass::Voice, sound::Slot::Voice, "*falling1.wav"); // CHAN_VOICE_ATTEN
    }

    if (pm->gent->NPC) {
        pm->gent->NPC->aiFlags |= npcAiFlags_t::NPCAI_DIE_ON_IMPACT;
        pm->gent->NPC->nextBStateThink = Q3_INFINITE;
    }
    pm->ps->friction = 1;
}

animNumber_t PM_ForceJumpAnimForJumpAnim(animNumber_t anim)
{
    switch (anim) {
    case animNumber_t::BOTH_JUMP1:            // # Jump - wind-up and leave ground
        anim = animNumber_t::BOTH_FORCEJUMP1; // # Jump - wind-up and leave ground
        break;
    case animNumber_t::BOTH_INAIR1:            // # In air loop (from jump)
        anim = animNumber_t::BOTH_FORCEINAIR1; // # In air loop (from jump)
        break;
    case animNumber_t::BOTH_LAND1:            // # Landing (from in air loop)
        anim = animNumber_t::BOTH_FORCELAND1; // # Landing (from in air loop)
        break;
    case animNumber_t::BOTH_JUMPBACK1:            // # Jump backwards - wind-up and leave ground
        anim = animNumber_t::BOTH_FORCEJUMPBACK1; // # Jump backwards - wind-up and leave ground
        break;
    case animNumber_t::BOTH_INAIRBACK1:            // # In air loop (from jump back)
        anim = animNumber_t::BOTH_FORCEINAIRBACK1; // # In air loop (from jump back)
        break;
    case animNumber_t::BOTH_LANDBACK1:            // # Landing backwards(from in air loop)
        anim = animNumber_t::BOTH_FORCELANDBACK1; // # Landing backwards(from in air loop)
        break;
    case animNumber_t::BOTH_JUMPLEFT1:            // # Jump left - wind-up and leave ground
        anim = animNumber_t::BOTH_FORCEJUMPLEFT1; // # Jump left - wind-up and leave ground
        break;
    case animNumber_t::BOTH_INAIRLEFT1:            // # In air loop (from jump left)
        anim = animNumber_t::BOTH_FORCEINAIRLEFT1; // # In air loop (from jump left)
        break;
    case animNumber_t::BOTH_LANDLEFT1:            // # Landing left(from in air loop)
        anim = animNumber_t::BOTH_FORCELANDLEFT1; // # Landing left(from in air loop)
        break;
    case animNumber_t::BOTH_JUMPRIGHT1:            // # Jump right - wind-up and leave ground
        anim = animNumber_t::BOTH_FORCEJUMPRIGHT1; // # Jump right - wind-up and leave ground
        break;
    case animNumber_t::BOTH_INAIRRIGHT1:            // # In air loop (from jump right)
        anim = animNumber_t::BOTH_FORCEINAIRRIGHT1; // # In air loop (from jump right)
        break;
    case animNumber_t::BOTH_LANDRIGHT1:            // # Landing right(from in air loop)
        anim = animNumber_t::BOTH_FORCELANDRIGHT1; // # Landing right(from in air loop)
        break;
    default:
        break;
    }
    return anim;
}

static void PM_SetVehicleAngles(vec3_t normal)
{
    if (!pm->gent->client || pm->gent->client->NPC_class != class_t::CLASS_VEHICLE)
        return;

    Vehicle_t* pVeh = pm->gent->m_pVehicle;

    // float	curVehicleBankingSpeed;
    float vehicleBankingSpeed = pVeh->m_pVehicleInfo->bankingSpeed; // 0.25f
    vec3_t vAngles;

    if (vehicleBankingSpeed <= 0 || (pVeh->m_pVehicleInfo->pitchLimit <= 0 && pVeh->m_pVehicleInfo->rollLimit <= 0)) { // don't bother, this vehicle doesn't
                                                                                                                       // bank
        return;
    }
    // FIXME: do 3 traces to define a plane and use that... smoothes it out some, too...
    // pitch_roll_for_slope( pm->gent, normal, vAngles );
    // FIXME: maybe have some pitch control in water and/or air?

    // center of gravity affects pitch in air/water (FIXME: what about roll?)
    // float pitchBias = 90.0f*pVeh->m_pVehicleInfo->centerOfGravity[0];//if centerOfGravity is all the way back (-1.0f), vehicle pitches up 90 degrees when in
    // air

    VectorClear(vAngles);

    if (pm->waterlevel > 0 || (normal && Any(pml.groundTrace.contents & (contentsFlags_t::CONTENTS_WATER | contentsFlags_t::CONTENTS_SLIME |
                                                                         contentsFlags_t::CONTENTS_LAVA)))) { // in water
        //	vAngles[PITCH] += (pm->ps->viewangles[PITCH]-vAngles[PITCH])*0.75f + (pitchBias*0.5);
    }
    else if (normal) { // have a valid surface below me
        pitch_roll_for_slope(pm->gent, normal, vAngles);
        float deltaPitch = (vAngles[PITCH] - pVeh->m_vOrientation[PITCH]);
        if (deltaPitch < -10.0f) {
            vAngles[PITCH] = pVeh->m_vOrientation[PITCH] - 10.0f;
        }
        else if (deltaPitch > 10.0f) {
            vAngles[PITCH] = pVeh->m_vOrientation[PITCH] + 10.0f;
        }
    }
    else { // in air, let pitch match view...?
        // FIXME: take center of gravity into account
        vAngles[PITCH] = pVeh->m_vOrientation[PITCH] - 1;
        if (vAngles[PITCH] < -15) {
            vAngles[PITCH] = -15;
        }
        // don't bank so fast when in the air
        vehicleBankingSpeed *= 0.125f;
    }
    // NOTE: if angles are flat and we're moving through air (not on ground),
    //		then pitch/bank?
    if (Any(pVeh->m_ulFlags & vehFlags_t::VEH_SPINNING)) {
        vAngles[ROLL] = pVeh->m_vOrientation[ROLL] - 25;
    }
    else if (Any(pVeh->m_ulFlags & vehFlags_t::VEH_OUTOFCONTROL)) {
        // vAngles[ROLL] = pVeh->m_vOrientation[ROLL] + 5;
    }
    else if (pVeh->m_pVehicleInfo->rollLimit > 0) {
        // roll when banking
        vec3_t velocity;
        float speed;
        VectorCopy(pm->ps->velocity, velocity);
        speed = VectorNormalize(velocity);
        if (speed > 0.01f) {
            vec3_t rt, tempVAngles;
            float side, dotp;

            VectorCopy(pVeh->m_vOrientation, tempVAngles);
            tempVAngles[ROLL] = 0;
            AngleVectors(tempVAngles, nullptr, rt, nullptr);
            dotp = DotProduct(velocity, rt);
            // if (Q_fabsf(dotp)>0.5f)
            {
                speed *= dotp;

                // Magic number fun!  Speed is used for banking, so modulate the speed by a sine wave
                // FIXME: this banks too early
                // speed *= Q_sin( (150 + pml.frametime) * 0.003 );
                if (level.time < pVeh->m_iTurboTime) {
                    speed /= pVeh->m_pVehicleInfo->turboSpeed;
                }
                else {
                    speed /= pVeh->m_pVehicleInfo->speedMax;
                }

                ///	if (pm->cmd.forwardmove==0)
                //	{
                //		speed *= 0.5;
                //	}
                //	if (pm->cmd.forwardmove<0)
                //	{
                //		speed *= 0.1f;
                //	}
                if (Any(pVeh->m_ulFlags & vehFlags_t::VEH_SLIDEBREAKING)) {
                    speed *= 3.0f;
                }

                side = speed * 75.0f;
                //			if (Any( pVeh->m_ulFlags & vehFlags_t::VEH_STRAFERAM ))
                //			{
                //	 			vAngles[ROLL] += side;
                //			}
                //			else
                {
                    vAngles[ROLL] -= side;
                }

                // Q_Print("VAngles({:f})", vAngles[2]);
            }
            if (Q_fabsf(vAngles[ROLL]) < 0.001f) {
                vAngles[ROLL] = 0.0f;
            }
        }
    }

    // cap
    if (vAngles[PITCH] > pVeh->m_pVehicleInfo->pitchLimit) {
        vAngles[PITCH] = pVeh->m_pVehicleInfo->pitchLimit;
    }
    else if (vAngles[PITCH] < -pVeh->m_pVehicleInfo->pitchLimit) {
        vAngles[PITCH] = -pVeh->m_pVehicleInfo->pitchLimit;
    }

    if (!(Any(pVeh->m_ulFlags & vehFlags_t::VEH_SPINNING))) {
        if (vAngles[ROLL] > pVeh->m_pVehicleInfo->rollLimit) {
            vAngles[ROLL] = pVeh->m_pVehicleInfo->rollLimit;
        }
        else if (vAngles[ROLL] < -pVeh->m_pVehicleInfo->rollLimit) {
            vAngles[ROLL] = -pVeh->m_pVehicleInfo->rollLimit;
        }
    }

    // do it
    for (int i = 0; i < 3; i++) {
        if (i == YAW) { // yawing done elsewhere
            continue;
        }

        if (i == ROLL && Any(pVeh->m_ulFlags & vehFlags_t::VEH_STRAFERAM)) { // during strafe ram, roll is done elsewhere
            continue;
        }
        // bank faster the higher the difference is
        /*
        else if ( i == PITCH )
        {
            curVehicleBankingSpeed = vehicleBankingSpeed*Q_fabsf(AngleNormalize180(AngleSubtract( vAngles[PITCH], pVeh->m_vOrientation[PITCH]
        )))/(g_vehicleInfo[pm->ps->vehicleIndex].pitchLimit/2.0f);
        }
        else if ( i == ROLL )
        {
            curVehicleBankingSpeed = vehicleBankingSpeed*Q_fabsf(AngleNormalize180(AngleSubtract( vAngles[ROLL], pVeh->m_vOrientation[ROLL]
        )))/(g_vehicleInfo[pm->ps->vehicleIndex].rollLimit/2.0f);
        }

        if ( curVehicleBankingSpeed )
        */
        {
            //	if ( pVeh->m_vOrientation[i] >= vAngles[i] + vehicleBankingSpeed )
            //	{
            //		pVeh->m_vOrientation[i] -= vehicleBankingSpeed;
            //	}
            //	else if ( pVeh->m_vOrientation[i] <= vAngles[i] - vehicleBankingSpeed )
            //	{
            //		pVeh->m_vOrientation[i] += vehicleBankingSpeed;
            //	}
            //	else
            {
                pVeh->m_vOrientation[i] = vAngles[i];
            }
        }
    }
    // Q_Print("Orientation({:f})", pVeh->m_vOrientation[2]);
}

void BG_ExternThisSoICanRecompileInDebug(Vehicle_t* pVeh, playerState_t* riderPS)
{ /*
     float pitchSubtract, pitchDelta, yawDelta;
     //Q_Println(S_COLOR_RED"PITCH: {:4.2f}, YAW: {:4.2f}, ROLL: {:4.2f}", riderPS->viewangles[0], riderPS->viewangles[1], riderPS->viewangles[2]);
     yawDelta = AngleSubtract(riderPS->viewangles[YAW],pVeh->m_vPrevRiderViewAngles[YAW]);
 #ifndef QAGAME
     if ( !cg_paused.integer )
     {
         //Q_Println("{} - yawDelta {:4.2f}", pm->cmd.serverTime, yawDelta);
     }
 #endif
     yawDelta *= (4.0f*pVeh->m_fTimeModifier);
     pVeh->m_vOrientation[ROLL] -= yawDelta;

     pitchDelta = AngleSubtract(riderPS->viewangles[PITCH],pVeh->m_vPrevRiderViewAngles[PITCH]);
     pitchDelta *= (2.0f*pVeh->m_fTimeModifier);
     pitchSubtract = pitchDelta * (Q_fabsf(pVeh->m_vOrientation[ROLL])/90.0f);
     pVeh->m_vOrientation[PITCH] += pitchDelta-pitchSubtract;
     if ( pVeh->m_vOrientation[ROLL] > 0 )
     {
         pVeh->m_vOrientation[YAW] += pitchSubtract;
     }
     else
     {
         pVeh->m_vOrientation[YAW] -= pitchSubtract;
     }
     pVeh->m_vOrientation[PITCH] = AngleNormalize180( pVeh->m_vOrientation[PITCH] );
     pVeh->m_vOrientation[YAW] = AngleNormalize360( pVeh->m_vOrientation[YAW] );
     pVeh->m_vOrientation[ROLL] = AngleNormalize180( pVeh->m_vOrientation[ROLL] );

     VectorCopy( riderPS->viewangles, pVeh->m_vPrevRiderViewAngles );*/
}

void BG_VehicleTurnRateForSpeed(Vehicle_t* pVeh, float speed, float* mPitchOverride, float* mYawOverride)
{
    if (pVeh && pVeh->m_pVehicleInfo) {
        float speedFrac = 1.0f;
        if (pVeh->m_pVehicleInfo->speedDependantTurning) {
            if (pVeh->m_LandTrace.fraction >= 1.0f || pVeh->m_LandTrace.plane.normal[2] < MIN_LANDING_SLOPE) {
                speedFrac = (speed / (pVeh->m_pVehicleInfo->speedMax * 0.75f));
                if (speedFrac < 0.25f) {
                    speedFrac = 0.25f;
                }
                else if (speedFrac > 1.0f) {
                    speedFrac = 1.0f;
                }
            }
        }
        if (pVeh->m_pVehicleInfo->mousePitch) {
            *mPitchOverride = pVeh->m_pVehicleInfo->mousePitch * speedFrac;
        }
        if (pVeh->m_pVehicleInfo->mouseYaw) {
            *mYawOverride = pVeh->m_pVehicleInfo->mouseYaw * speedFrac;
        }
    }
}
/*
=============
PM_GroundTraceMissed

The ground trace didn't hit a surface, so we are in freefall
=============
*/
static void PM_GroundTraceMissed(void)
{
    trace_t trace;
    vec3_t point;
    bool cliff_fall = false;

    if (Flying != flyMode_t::FLY_HOVER) {
        if (!Any(pm->ps->eFlags & entityFlags_t::EF_FORCE_DRAINED)) {
            // FIXME: if in a contents_falldeath brush, play the falling death anim and sound?
            if (pm->ps->clientNum != 0 && pm->gent && pm->gent->NPC && pm->gent->client &&
                pm->gent->client->NPC_class != class_t::CLASS_DESANN) // desann never falls to his death
            {
                if (pm->ps->groundEntityNum == ENTITYNUM_NONE) {
                    if (pm->ps->stats[statIndex_t::STAT_HEALTH] > 0 && !Any(pm->gent->NPC->aiFlags & npcAiFlags_t::NPCAI_DIE_ON_IMPACT) &&
                        !Any(pm->gent->NPC->aiFlags & npcAiFlags_t::NPCAI_JUMP) // doing a path jump
                        && !Any(pm->gent->NPC->scriptFlags & scriptFlags_t::SCF_NO_FALLTODEATH) &&
                        pm->gent->NPC->behaviorState != bState_t::BS_JUMP) // not being scripted to jump
                    {
                        if ((level.time - pm->gent->client->respawnTime > 2000) // been in the world for at least 2 seconds
                            && (!pm->gent->NPC->timeOfDeath || level.time - pm->gent->NPC->timeOfDeath < 1000) &&
                            pm->gent->e_ThinkFunc != thinkFunc_t::thinkF_NPC_RemoveBody // Have to do this now because timeOfDeath is used by
                                                                                        // thinkF_NPC_RemoveBody to debounce removal checks
                            && !(pm->gent->client->ps.forcePowersActive & Bit(forcePowers_t::FP_LEVITATION))) {
                            if (!FlyingCreature(pm->gent) && g_gravity->value > 0) {
                                if (!Any(pm->gent->flags & gentityFlags_t::FL_UNDYING) && !Any(pm->gent->flags & gentityFlags_t::FL_GODMODE)) {
                                    if (!Any(pm->ps->eFlags & entityFlags_t::EF_FORCE_GRIPPED) && !Any(pm->ps->eFlags & entityFlags_t::EF_FORCE_DRAINED) &&
                                        !Any(pm->ps->pm_flags & pmoveFlags_t::PMF_TRIGGER_PUSHED)) {
                                        if (!pm->ps->forceJumpZStart ||
                                            pm->ps->forceJumpZStart >
                                                pm->ps->origin[2]) // && Q_fabsf(pm->ps->velocity[0])<10 && Q_fabsf(pm->ps->velocity[1])<10 &&
                                                                   // pm->ps->velocity[2]<0)//either not force-jumping or force-jumped and now fell below
                                                                   // original jump start height
                                        {
                                            /*if ( pm->ps->legsAnim = animNumber_t::BOTH_FALLDEATH1
                                            && pm->ps->legsAnim != animNumber_t::BOTH_DEATH1
                                            && PM_HasAnimation( pm->gent, animNumber_t::BOTH_FALLDEATH1 )*/
                                            // New method: predict impact, 400 ahead
                                            vec3_t vel;
                                            float time;

                                            VectorCopy(pm->ps->velocity, vel);
                                            float speed = VectorLength(vel);
                                            if (!speed) { // damn divide by zero
                                                speed = 1;
                                            }
                                            time = 400 / speed;
                                            vel[2] -= 0.5 * time * pm->ps->gravity;
                                            speed = VectorLength(vel);
                                            if (!speed) { // damn divide by zero
                                                speed = 1;
                                            }
                                            time = 400 / speed;
                                            VectorScale(vel, time, vel);
                                            VectorAdd(pm->ps->origin, vel, point);

                                            pm->trace(&trace, pm->ps->origin, pm->mins, pm->maxs, point, pm->ps->clientNum, pm->tracemask,
                                                      EG2_Collision::G2_NOCOLLIDE);

                                            if (Any(trace.contents & contentsFlags_t::CONTENTS_LAVA) && PM_RocketeersAvoidDangerousFalls()) { // got out of it
                                            }
                                            else if (!trace.allsolid && !trace.startsolid &&
                                                     (pm->ps->origin[2] - trace.endpos[2]) >= 128) //>=128 so we don't die on steps!
                                            {
                                                if (trace.fraction == 1.0) { // didn't hit, we're probably going to die
                                                    if (pm->ps->velocity[2] < 0 &&
                                                        pm->ps->origin[2] - point[2] > 256) { // going down, into a bottomless pit, apparently
                                                        PM_FallToDeath();
                                                        cliff_fall = true;
                                                    }
                                                }
                                                else if (trace.entityNum < ENTITYNUM_NONE && pm->ps->weapon != weapon_t::WP_SABER &&
                                                         (!pm->gent || !pm->gent->client ||
                                                          (pm->gent->client->NPC_class != class_t::CLASS_BOBAFETT &&
                                                           pm->gent->client->NPC_class != class_t::CLASS_REBORN &&
                                                           pm->gent->client->NPC_class != class_t::CLASS_ROCKETTROOPER))) { // Jedi don't scream and die if
                                                                                                                            // they're heading for a hard impact
                                                    gentity_t* traceEnt = &g_entities[trace.entityNum];
                                                    if (trace.entityNum == ENTITYNUM_WORLD ||
                                                        (traceEnt && traceEnt->bmodel)) { // hit architecture, find impact force
                                                        float dmg;

                                                        VectorCopy(pm->ps->velocity, vel);
                                                        time = Distance(trace.endpos, pm->ps->origin) / VectorLength(vel);
                                                        vel[2] -= 0.5 * time * pm->ps->gravity;

                                                        if (trace.plane.normal[2] > 0.5) { // use falling damage
                                                            int waterlevel;
                                                            contentsFlags_t junk;
                                                            PM_SetWaterLevelAtPoint(trace.endpos, &waterlevel, &junk);
                                                            dmg = PM_CrashLandDelta(vel, waterlevel);
                                                            if (dmg >= 30) { // there is a minimum fall threshhold
                                                                dmg = PM_DamageForDelta(dmg);
                                                            }
                                                            else {
                                                                dmg = 0;
                                                            }
                                                        }
                                                        else { // use impact damage
                                                            // guestimate
                                                            if (pm->gent->client && pm->gent->client->ps.forceJumpZStart) { // we were force-jumping
                                                                if (pm->gent->currentOrigin[2] >=
                                                                    pm->gent->client->ps.forceJumpZStart) { // we landed at same height or higher than we landed
                                                                    dmg = 0;
                                                                }
                                                                else { // FIXME: take off some of it, at least?
                                                                    dmg = (pm->gent->client->ps.forceJumpZStart - pm->gent->currentOrigin[2]) / 3;
                                                                }
                                                            }
                                                            dmg = 10 * VectorLength(pm->ps->velocity);
                                                            if (pm->ps->clientNum < MAX_CLIENTS) {
                                                                dmg /= 2;
                                                            }
                                                            dmg *= 0.01875f; // magic number
                                                        }
                                                        float maxDmg = pm->ps->stats[statIndex_t::STAT_HEALTH] > 20
                                                                           ? pm->ps->stats[statIndex_t::STAT_HEALTH]
                                                                           : 20; // a fall that would do less than 20 points of damage should never make us
                                                                                 // scream to our deaths
                                                        if (pm->gent && pm->gent->client &&
                                                            pm->gent->client->NPC_class ==
                                                                class_t::CLASS_HOWLER) { // howlers can survive long falls, despire their health
                                                            maxDmg *= 5;
                                                        }
                                                        if (dmg >= maxDmg) // armor?
                                                        {
                                                            PM_FallToDeath();
                                                            cliff_fall = true;
                                                        }
                                                    }
                                                }
                                            }

                                            /*
                                            vec3_t	start;
                                            //okay, kind of expensive temp hack here, but let's check to see if we should scream
                                            //FIXME: we should either do a better check (predict using actual velocity) or we should wait until they've been
                                            over a bottomless pit for a certain amount of time... VectorCopy( pm->ps->origin, start ); if (
                                            pm->ps->forceJumpZStart < start[2] )
                                            {//Jedi who are force-jumping should only do this from landing point down?
                                                start[2] = pm->ps->forceJumpZStart;
                                            }
                                            VectorCopy( start, point );
                                            point[2] -= 400;//320
                                            pm->trace (&trace, pm->ps->origin, pm->mins, pm->maxs, point, pm->ps->clientNum, pm->tracemask);
                                            //FIXME: somehow, people can still get stuck on ledges and not splat when hit...?
                                            if ( !trace.allsolid && !trace.startsolid && trace.fraction == 1.0 )
                                            {
                                                PM_FallToDeath();
                                                cliff_fall = true;
                                            }
                                            */
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
            if (!cliff_fall) {
                if (pm->ps->legsAnim == animNumber_t::BOTH_FORCELONGLEAP_START || pm->ps->legsAnim == animNumber_t::BOTH_FORCELONGLEAP_ATTACK ||
                    pm->ps->legsAnim == animNumber_t::BOTH_FORCEWALLRUNFLIP_START ||
                    pm->ps->legsAnim == animNumber_t::BOTH_FLIP_LAND) { // let it stay on this anim
                }
                else if (PM_KnockDownAnimExtended(pm->ps->legsAnim)) { // no in-air anims when in knockdown anim
                }
                else if ((pm->ps->legsAnim == animNumber_t::BOTH_WALL_RUN_RIGHT || pm->ps->legsAnim == animNumber_t::BOTH_WALL_RUN_LEFT ||
                          pm->ps->legsAnim == animNumber_t::BOTH_WALL_RUN_RIGHT_STOP || pm->ps->legsAnim == animNumber_t::BOTH_WALL_RUN_LEFT_STOP ||
                          pm->ps->legsAnim == animNumber_t::BOTH_WALL_RUN_RIGHT_FLIP || pm->ps->legsAnim == animNumber_t::BOTH_WALL_RUN_LEFT_FLIP ||
                          pm->ps->legsAnim == animNumber_t::BOTH_WALL_FLIP_RIGHT || pm->ps->legsAnim == animNumber_t::BOTH_WALL_FLIP_LEFT ||
                          pm->ps->legsAnim == animNumber_t::BOTH_FORCEWALLREBOUND_FORWARD || pm->ps->legsAnim == animNumber_t::BOTH_FORCEWALLREBOUND_LEFT ||
                          pm->ps->legsAnim == animNumber_t::BOTH_FORCEWALLREBOUND_BACK || pm->ps->legsAnim == animNumber_t::BOTH_FORCEWALLREBOUND_RIGHT ||
                          pm->ps->legsAnim == animNumber_t::BOTH_CEILING_DROP) &&
                         !pm->ps->legsAnimTimer) { // if flip anim is done, okay to use inair
                    PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_FORCEINAIR1, setAnimFlags_t::SETANIM_FLAG_OVERRIDE,
                               350); // Only blend over 100ms
                }
                else if (pm->ps->legsAnim == animNumber_t::BOTH_FLIP_ATTACK7 || pm->ps->legsAnim == animNumber_t::BOTH_FLIP_HOLD7) {
                    if (!pm->ps->legsAnimTimer) { // done?
                        PM_SetAnim(pm, setAnimParts_t::SETANIM_BOTH, animNumber_t::BOTH_FLIP_HOLD7,
                                   setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD, 350); // Only blend over 100ms
                    }
                }
                else if (PM_InCartwheel(pm->ps->legsAnim)) {
                    if (pm->ps->legsAnimTimer > 0) { // still playing on bottom
                    }
                    else {
                        PM_SetAnim(pm, setAnimParts_t::SETANIM_BOTH, animNumber_t::BOTH_INAIR1, setAnimFlags_t::SETANIM_FLAG_NORMAL, 350);
                    }
                }
                else if (PM_InAirKickingAnim(pm->ps->legsAnim)) {
                    if (pm->ps->legsAnimTimer > 0) { // still playing on bottom
                    }
                    else {
                        PM_SetAnim(pm, setAnimParts_t::SETANIM_BOTH, animNumber_t::BOTH_INAIR1, setAnimFlags_t::SETANIM_FLAG_NORMAL, 350);
                        pm->ps->saberMove = saberMoveName_t::LS_READY;
                        pm->ps->weaponTime = 0;
                    }
                }
                else if (!PM_InRoll(pm->ps) && !PM_SpinningAnim(pm->ps->legsAnim) && !PM_FlippingAnim(pm->ps->legsAnim) &&
                         !PM_InSpecialJump(pm->ps->legsAnim)) {
                    if (pm->ps->groundEntityNum != ENTITYNUM_NONE) {
                        // we just transitioned into freefall
                        if (pm->debugLevel) {
                            Q_Println("{}:lift", c_pmove);
                        }

                        // if they aren't in a jumping animation and the ground is a ways away, force into it
                        // if we didn't do the trace, the player would be backflipping down staircases
                        VectorCopy(pm->ps->origin, point);
                        point[2] -= 64;

                        pm->trace(&trace, pm->ps->origin, pm->mins, pm->maxs, point, pm->ps->clientNum, pm->tracemask, EG2_Collision::G2_NOCOLLIDE);
                        if (trace.fraction == 1.0) { // FIXME: if velocity[2] < 0 and didn't jump, use some falling anim
                            if (pm->ps->velocity[2] <= 0 && !Any(pm->ps->pm_flags & pmoveFlags_t::PMF_JUMP_HELD)) {
                                if (!PM_InDeathAnim()) {
                                    // If we're a vehicle, set our falling flag.
                                    if (pm->gent && pm->gent->client && pm->gent->client->NPC_class == class_t::CLASS_VEHICLE) {
                                        // We're flying in the air.
                                        if (pm->gent->m_pVehicle->m_pVehicleInfo->type == vehicleType_t::VH_ANIMAL) {
                                            pm->gent->m_pVehicle->m_ulFlags |= vehFlags_t::VEH_FLYING;
                                        }
                                    }
                                    else {
                                        vec3_t moveDir, lookAngles, lookDir, lookRight;
                                        animNumber_t anim = animNumber_t::BOTH_INAIR1;

                                        VectorCopy(pm->ps->velocity, moveDir);
                                        moveDir[2] = 0;
                                        VectorNormalize(moveDir);

                                        VectorCopy(pm->ps->viewangles, lookAngles);
                                        lookAngles[PITCH] = lookAngles[ROLL] = 0;
                                        AngleVectors(lookAngles, lookDir, lookRight, nullptr);

                                        float dot = DotProduct(moveDir, lookDir);
                                        if (dot > 0.5) { // redundant
                                            anim = animNumber_t::BOTH_INAIR1;
                                        }
                                        else if (dot < -0.5) {
                                            anim = animNumber_t::BOTH_INAIRBACK1;
                                        }
                                        else {
                                            dot = DotProduct(moveDir, lookRight);
                                            if (dot > 0.5) {
                                                anim = animNumber_t::BOTH_INAIRRIGHT1;
                                            }
                                            else if (dot < -0.5) {
                                                anim = animNumber_t::BOTH_INAIRLEFT1;
                                            }
                                            else { // redundant
                                                anim = animNumber_t::BOTH_INAIR1;
                                            }
                                        }
                                        if (pm->ps->forcePowersActive & Bit(forcePowers_t::FP_LEVITATION)) {
                                            anim = PM_ForceJumpAnimForJumpAnim(anim);
                                        }
                                        PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, anim, setAnimFlags_t::SETANIM_FLAG_OVERRIDE, 100); // Only blend over 100ms
                                    }
                                }
                                pm->ps->pm_flags &= ~pmoveFlags_t::PMF_BACKWARDS_JUMP;
                            }
                            else if (!(pm->ps->forcePowersActive & Bit(forcePowers_t::FP_LEVITATION))) {
                                if (pm->cmd.forwardmove >= 0) {
                                    if (!PM_InDeathAnim()) {
                                        PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_JUMP1, setAnimFlags_t::SETANIM_FLAG_OVERRIDE,
                                                   100); // Only blend over 100ms
                                    }
                                    pm->ps->pm_flags &= ~pmoveFlags_t::PMF_BACKWARDS_JUMP;
                                }
                                else if (pm->cmd.forwardmove < 0) {
                                    if (!PM_InDeathAnim()) {
                                        PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_JUMPBACK1, setAnimFlags_t::SETANIM_FLAG_OVERRIDE,
                                                   100); // Only blend over 100ms
                                    }
                                    pm->ps->pm_flags |= pmoveFlags_t::PMF_BACKWARDS_JUMP;
                                }
                            }
                        }
                        else {
                            // If we're a vehicle, set our falling flag.
                            if (pm->gent && pm->gent->client && pm->gent->client->NPC_class == class_t::CLASS_VEHICLE) {
                                // We're on the ground.
                                if (pm->gent->m_pVehicle->m_pVehicleInfo->type == vehicleType_t::VH_ANIMAL) {
                                    pm->gent->m_pVehicle->m_ulFlags &= ~vehFlags_t::VEH_FLYING;
                                }
                            }
                        }
                    }
                }
            }
        }

        if (pm->ps->groundEntityNum != ENTITYNUM_NONE) {
            pm->ps->jumpZStart = pm->ps->origin[2];
        }
    }
    pm->ps->groundEntityNum = ENTITYNUM_NONE;
    pml.groundPlane = false;
    pml.walking = false;
}

/*
=============
PM_GroundTrace
=============
*/
static void PM_GroundTrace(void)
{
    vec3_t point;
    trace_t trace;

    if (Any(pm->ps->eFlags & entityFlags_t::EF_LOCKED_TO_WEAPON) || Any(pm->ps->eFlags & entityFlags_t::EF_HELD_BY_RANCOR) ||
        Any(pm->ps->eFlags & entityFlags_t::EF_HELD_BY_WAMPA) || Any(pm->ps->eFlags & entityFlags_t::EF_HELD_BY_SAND_CREATURE) || PM_RidingVehicle()) {
        pml.groundPlane = true;
        pml.walking = true;
        pm->ps->groundEntityNum = ENTITYNUM_WORLD;
        pm->ps->lastOnGround = level.time;
        /*
        pml.groundTrace.allsolid = false;
        pml.groundTrace.contents = contentsFlags_t::CONTENTS_SOLID;
        VectorCopy( pm->ps->origin, pml.groundTrace.endpos );
        pml.groundTrace.entityNum = ENTITYNUM_WORLD;
        pml.groundTrace.fraction = 0.0f;;
        pml.groundTrace.G2CollisionMap = nullptr;
        pml.groundTrace.plane.dist = 0.0f;
        VectorSet( pml.groundTrace.plane.normal, 0, 0, 1 );
        pml.groundTrace.plane.pad = 0;
        pml.groundTrace.plane.signbits = 0;
        pml.groundTrace.plane.type = planeType_t::PLANE_X;;
        pml.groundTrace.startsolid = false;
        pml.groundTrace.surfaceFlags = surfaceFlags_t::SURF_NONE;
        */
        return;
    }
    else if (pm->ps->legsAnimTimer > 300 && (pm->ps->legsAnim == animNumber_t::BOTH_WALL_RUN_RIGHT || pm->ps->legsAnim == animNumber_t::BOTH_WALL_RUN_LEFT ||
                                             pm->ps->legsAnim == animNumber_t::BOTH_FORCEWALLRUNFLIP_START)) { // wall-running forces you to be in the air
        pml.groundPlane = false;
        pml.walking = false;
        pm->ps->groundEntityNum = ENTITYNUM_NONE;
        return;
    }

    float minNormal = (float)MIN_WALK_NORMAL;
    if (pm->gent && pm->gent->client && pm->gent->client->NPC_class == class_t::CLASS_VEHICLE) { // FIXME: extern this as part of vehicle data
        minNormal = pm->gent->m_pVehicle->m_pVehicleInfo->maxSlope;
    }

    point[0] = pm->ps->origin[0];
    point[1] = pm->ps->origin[1];
    point[2] = pm->ps->origin[2] - 0.25f;

    pm->trace(&trace, pm->ps->origin, pm->mins, pm->maxs, point, pm->ps->clientNum, pm->tracemask, EG2_Collision::G2_NOCOLLIDE);
    pml.groundTrace = trace;

    // do something corrective if the trace starts in a solid...
    if (trace.allsolid) {
        PM_CorrectAllSolid();
        return;
    }

    // if the trace didn't hit anything, we are in free fall
    if (trace.fraction == 1.0 || g_gravity->value <= 0) {
        PM_GroundTraceMissed();
        pml.groundPlane = false;
        pml.walking = false;
        /*
        if ( pm->ps->vehicleIndex != VEHICLE_NONE )
        {
            PM_SetVehicleAngles( nullptr );
        }
        */
        return;
    }

    // Not a vehicle and not riding one.
    if (pm->gent && pm->gent->client && pm->gent->client->NPC_class != class_t::CLASS_SAND_CREATURE &&
        (pm->gent->client->NPC_class != class_t::CLASS_VEHICLE && !PM_RidingVehicle())) {
        // check if getting thrown off the ground
        if (((pm->ps->velocity[2] > 0 && Any(pm->ps->pm_flags & pmoveFlags_t::PMF_TIME_KNOCKBACK)) || pm->ps->velocity[2] > 100) &&
            DotProduct(pm->ps->velocity, trace.plane.normal) >
                10) { // either thrown off ground (PMF_TIME_KNOCKBACK) or going off the ground at a large velocity
            if (pm->debugLevel) {
                Q_Println("{}:kickoff", c_pmove);
            }
            // go into jump animation
            if (PM_FlippingAnim(pm->ps->legsAnim)) { // we're flipping
            }
            else if (PM_InSpecialJump(pm->ps->legsAnim)) { // special jumps
            }
            else if (PM_InKnockDown(pm->ps)) { // in knockdown
            }
            else if (PM_InRoll(pm->ps)) { // in knockdown
            }
            else if (PM_KickingAnim(pm->ps->legsAnim)) { // in kick
            }
            else if (pm->gent && pm->gent->client &&
                     (pm->gent->client->NPC_class == class_t::CLASS_RANCOR || pm->gent->client->NPC_class == class_t::CLASS_WAMPA)) {
            }
            else {
                PM_JumpForDir();
            }

            pm->ps->groundEntityNum = ENTITYNUM_NONE;
            pml.groundPlane = false;
            pml.walking = false;
            return;
        }
    }

    /*
    if ( pm->ps->vehicleIndex != VEHICLE_NONE )
    {
        PM_SetVehicleAngles( trace.plane.normal );
    }
    */

    // slopes that are too steep will not be considered onground
    if (trace.plane.normal[2] < minNormal) {
        if (pm->debugLevel) {
            Q_Println("{}:steep", c_pmove);
        }
        // FIXME: if they can't slide down the slope, let them
        // walk (sharp crevices)
        pm->ps->groundEntityNum = ENTITYNUM_NONE;
        pml.groundPlane = true;
        pml.walking = false;
        return;
    }

    // FIXME: if the ground surface is a "cover surface (like tall grass), add a "cover" flag to me
    pml.groundPlane = true;
    pml.walking = true;

    // hitting solid ground will end a waterjump
    if (Any(pm->ps->pm_flags & pmoveFlags_t::PMF_TIME_WATERJUMP)) {
        pm->ps->pm_flags &= ~(pmoveFlags_t::PMF_TIME_WATERJUMP | pmoveFlags_t::PMF_TIME_LAND);
        pm->ps->pm_time = 0;
    }

    if (pm->ps->groundEntityNum == ENTITYNUM_NONE) {
        // just hit the ground
        if (pm->debugLevel) {
            Q_Println("{}:Land", c_pmove);
        }

        // if ( !PM_ClientImpact( trace.entityNum, true ) )
        {
            PM_CrashLand();

            // don't do landing time if we were just going down a slope
            if (pml.previous_velocity[2] < -200) {
                // don't allow another jump for a little while
                pm->ps->pm_flags |= pmoveFlags_t::PMF_TIME_LAND;
                pm->ps->pm_time = 250;
            }
            if (!pm->cmd.forwardmove && !pm->cmd.rightmove) {
                if (Flying != flyMode_t::FLY_HOVER) {
                    pm->ps->velocity[2] = 0; // wouldn't normally want this because of slopes, but we aren't tyring to move...
                }
            }
        }
    }

    pm->ps->groundEntityNum = trace.entityNum;
    pm->ps->lastOnGround = level.time;
    if ((pm->ps->clientNum < MAX_CLIENTS || PM_ControlledByPlayer())) { // if a player, clear the jumping "flag" so can't double-jump
        pm->ps->forceJumpCharge = 0;
    }

    // don't reset the z velocity for slopes
    //	pm->ps->velocity[2] = 0;

    PM_AddTouchEnt(trace.entityNum);
}

int LastMatrixJumpTime = 0;

void PM_HoverTrace(void)
{
    if (!pm->gent || !pm->gent->client || pm->gent->client->NPC_class != class_t::CLASS_VEHICLE) {
        return;
    }

    Vehicle_t* pVeh = pm->gent->m_pVehicle;
    float hoverHeight = pVeh->m_pVehicleInfo->hoverHeight;
    vec3_t point, vAng, fxAxis[3];
    trace_t* trace = &pml.groundTrace;
    contentsFlags_t traceContents = pm->tracemask;

    pml.groundPlane = false;

    float relativeWaterLevel = (pm->ps->waterheight - (pm->ps->origin[2] + pm->mins[2]));
    if (pm->waterlevel && relativeWaterLevel >= 0) {  // in water
        if (pVeh->m_pVehicleInfo->bouyancy <= 0.0f) { // sink like a rock
        }
        else { // rise up
            float floatHeight = (pVeh->m_pVehicleInfo->bouyancy * ((pm->maxs[2] - pm->mins[2]) * 0.5f)) -
                                (hoverHeight * 0.5f); // 1.0f should make you float half-in, half-out of water
            if (relativeWaterLevel > floatHeight) {   // too low, should rise up
                pm->ps->velocity[2] += (relativeWaterLevel - floatHeight) * pVeh->m_fTimeModifier;
            }
        }
        if (pm->ps->waterheight < pm->ps->origin[2] + pm->maxs[2]) {                 // part of us is sticking out of water
            if (Q_fabsf(pm->ps->velocity[0]) + Q_fabsf(pm->ps->velocity[1]) > 100) { // moving at a decent speed
                if (Q_irand(pml.frametime, 100) >= 50) {                             // splash
                    vAng[PITCH] = vAng[ROLL] = 0;
                    vAng[YAW] = pVeh->m_vOrientation[YAW];
                    AngleVectors(vAng, fxAxis[2], fxAxis[1], fxAxis[0]);
                    vec3_t wakeOrg;
                    VectorCopy(pm->ps->origin, wakeOrg);
                    wakeOrg[2] = pm->ps->waterheight;
                    if (pVeh->m_pVehicleInfo->iWakeFX) {
                        G_PlayEffect(pVeh->m_pVehicleInfo->iWakeFX, wakeOrg, fxAxis);
                    }
                }
            }
            pml.groundPlane = true;
        }
    }
    else {
        float minNormal = (float)MIN_WALK_NORMAL;
        minNormal = pVeh->m_pVehicleInfo->maxSlope;

        point[0] = pm->ps->origin[0];
        point[1] = pm->ps->origin[1];
        point[2] = pm->ps->origin[2] - (hoverHeight * 3.0f);

        // FIXME: check for water, too?  If over water, go slower and make wave effect
        //		If *in* water, go really slow and use bouyancy stat to determine how far below surface to float

        // NOTE: if bouyancy is 2.0f or higher, you float over water like it's solid ground.
        //		if it's 1.0f, you sink halfway into water.  If it's 0, you sink...
        if (pVeh->m_pVehicleInfo->bouyancy >= 2.0f) { // sit on water
            traceContents |= (contentsFlags_t::CONTENTS_WATER | contentsFlags_t::CONTENTS_SLIME | contentsFlags_t::CONTENTS_LAVA);
        }
        pm->trace(trace, pm->ps->origin, pm->mins, pm->maxs, point, pm->ps->clientNum, traceContents, EG2_Collision::G2_NOCOLLIDE);
        if (trace->plane.normal[2] >= minNormal) { // not a steep slope, so push us up
            if (trace->fraction < 0.3f) {          // push up off ground
                float hoverForce = pVeh->m_pVehicleInfo->hoverStrength;
                pm->ps->velocity[2] += (0.3f - trace->fraction) * hoverForce * pVeh->m_fTimeModifier;

                //	if (pm->ps->velocity[2]>60.0f)
                //	{
                //		pm->ps->velocity[2] = 60.0f;
                //	}

                if (Any(trace->contents & (contentsFlags_t::CONTENTS_WATER | contentsFlags_t::CONTENTS_SLIME |
                                           contentsFlags_t::CONTENTS_LAVA))) {               // hovering on water, make a spash if moving
                    if (Q_fabsf(pm->ps->velocity[0]) + Q_fabsf(pm->ps->velocity[1]) > 100) { // moving at a decent speed
                        if (Q_irand(pml.frametime, 100) >= 50) {                             // splash
                            vAng[PITCH] = vAng[ROLL] = 0;
                            vAng[YAW] = pVeh->m_vOrientation[YAW];
                            AngleVectors(vAng, fxAxis[2], fxAxis[1], fxAxis[0]);
                            if (pVeh->m_pVehicleInfo->iWakeFX) {
                                G_PlayEffect(pVeh->m_pVehicleInfo->iWakeFX, trace->endpos, fxAxis);
                            }
                        }
                    }
                }

                if (Any(pVeh->m_ulFlags & vehFlags_t::VEH_SLIDEBREAKING)) {
                    if (Q_irand(pml.frametime, 100) >= 50) { // dust
                        VectorClear(fxAxis[0]);
                        fxAxis[0][2] = 1;

                        VectorCopy(pm->ps->velocity, fxAxis[1]);
                        fxAxis[1][2] *= 0.01f;
                        VectorMA(pm->ps->origin, 0.25f, fxAxis[1], point);
                        G_PlayEffect("ships/swoop_dust", point, fxAxis[0]);
                    }
                }
                pml.groundPlane = true;
            }
        }
    }
    if (pml.groundPlane) {
        PM_SetVehicleAngles(pml.groundTrace.plane.normal);
        // We're on the ground.
        //		if (Any( pVeh->m_ulFlags & vehFlags_t::VEH_FLYING ) && level.time<pVeh->m_iTurboTime)
        //		{
        //			pVeh->m_iTurboTime = 0;	// stop turbo
        //		}
        pVeh->m_ulFlags &= ~vehFlags_t::VEH_FLYING;
        pVeh->m_vAngularVelocity = 0.0f;
    }
    else {
        PM_SetVehicleAngles(nullptr);
        // We're flying in the air.
        pVeh->m_ulFlags |= vehFlags_t::VEH_FLYING;
        // groundTrace

        if (pVeh->m_vAngularVelocity == 0.0f) {
            pVeh->m_vAngularVelocity = pVeh->m_vOrientation[YAW] - pVeh->m_vPrevOrientation[YAW];
            if (pVeh->m_vAngularVelocity < -15.0f) {
                pVeh->m_vAngularVelocity = -15.0f;
            }
            if (pVeh->m_vAngularVelocity > 15.0f) {
                pVeh->m_vAngularVelocity = 15.0f;
            }

            // BEGIN MATRIX MODE INIT FOR JUMP
            //=================================
            if (pm->gent && pm->gent->owner && (pm->gent->owner->s.number < MAX_CLIENTS || G_ControlledByPlayer(pm->gent->owner)) &&
                pVeh->m_pVehicleInfo->type == vehicleType_t::VH_SPEEDER && level.time > (LastMatrixJumpTime + 5000) && VectorLength(pm->ps->velocity) > 30.0f) {
                LastMatrixJumpTime = level.time;
                vec3_t predictedApx;
                vec3_t predictedFallVelocity;
                vec3_t predictedLandPosition;

                VectorScale(pm->ps->velocity, 2.0f, predictedFallVelocity); // take friction into account
                predictedFallVelocity[2] = -(pm->ps->gravity * 1.1f);       // take gravity into account

                VectorMA(pm->ps->origin, 0.25f, pm->ps->velocity, predictedApx);
                VectorMA(predictedApx, 0.25f, predictedFallVelocity, predictedLandPosition);

                trace_t trace2;
                gi.trace(&trace2, predictedApx, pm->mins, pm->maxs, predictedLandPosition, pm->ps->clientNum, traceContents, EG2_Collision::G2_NOCOLLIDE);
                if (!trace2.startsolid && !trace2.allsolid && trace2.fraction > 0.75 && Q_irand(0, 3) == 0) {
                    LastMatrixJumpTime += 20000;
                    G_StartMatrixEffect(pm->gent, matrixEffectFlags_t::MEF_HIT_GROUND_STOP);
                    //					CG_DrawEdge(pm->ps->origin, predictedApx,			edgeType_t::EDGE_WHITE_TWOSECOND);
                    //					CG_DrawEdge(predictedApx, predictedLandPosition,	edgeType_t::EDGE_WHITE_TWOSECOND);
                }
                //				else
                //				{
                //					CG_DrawEdge(pm->ps->origin, predictedApx,			edgeType_t::EDGE_RED_TWOSECOND);
                //					CG_DrawEdge(predictedApx, predictedLandPosition,	edgeType_t::EDGE_RED_TWOSECOND);
                //				}
            }
            //=================================
        }
        pVeh->m_vAngularVelocity *= 0.95f; // Angular Velocity Decays Over Time
    }
    PM_GroundTraceMissed();
}

/*
=============
PM_SetWaterLevelAtPoint	FIXME: avoid this twice?  certainly if not moving
=============
*/
static void PM_SetWaterLevelAtPoint(vec3_t org, int* waterlevel, contentsFlags_t* watertype)
{
    vec3_t point;
    contentsFlags_t cont;
    int sample1;
    int sample2;

    //
    // get waterlevel, accounting for ducking
    //
    *waterlevel = 0;
    *watertype = contentsFlags_t::CONTENTS_NONE;

    point[0] = org[0];
    point[1] = org[1];
    point[2] = org[2] + DEFAULT_MINS_2 + 1;
    if (Any(gi.totalMapContents() & (MASK_WATER | contentsFlags_t::CONTENTS_LADDER))) {
        cont = pm->pointcontents(point, pm->ps->clientNum);

        if (Any(cont & (MASK_WATER | contentsFlags_t::CONTENTS_LADDER))) {
            sample2 = pm->ps->viewheight - DEFAULT_MINS_2;
            sample1 = sample2 / 2;

            *watertype = cont;
            *waterlevel = 1;
            point[2] = org[2] + DEFAULT_MINS_2 + sample1;
            cont = pm->pointcontents(point, pm->ps->clientNum);
            if (Any(cont & (MASK_WATER | contentsFlags_t::CONTENTS_LADDER))) {
                *waterlevel = 2;
                point[2] = org[2] + DEFAULT_MINS_2 + sample2;
                cont = pm->pointcontents(point, pm->ps->clientNum);
                if (Any(cont & (MASK_WATER | contentsFlags_t::CONTENTS_LADDER))) {
                    *waterlevel = 3;
                }
            }
        }
    }
}

void PM_SetWaterHeight(void)
{
    pm->ps->waterHeightLevel = waterHeightLevel_t::WHL_NONE;
    if (pm->waterlevel < 1) {
        pm->ps->waterheight = pm->ps->origin[2] + DEFAULT_MINS_2 - 4;
        return;
    }
    trace_t trace;
    vec3_t top, bottom;

    VectorCopy(pm->ps->origin, top);
    VectorCopy(pm->ps->origin, bottom);
    top[2] += pm->gent->client->standheight;
    bottom[2] += DEFAULT_MINS_2;

    gi.trace(&trace, top, pm->mins, pm->maxs, bottom, pm->ps->clientNum, MASK_WATER, EG2_Collision::G2_NOCOLLIDE);

    if (trace.startsolid) { // under water
        pm->ps->waterheight = top[2] + 4;
    }
    else if (trace.fraction < 1.0f) { // partially in and partially out of water
        pm->ps->waterheight = trace.endpos[2] + pm->mins[2];
    }
    else if (Any(trace.contents & MASK_WATER)) { // water is above me
        pm->ps->waterheight = top[2] + 4;
    }
    else { // water is below me
        pm->ps->waterheight = bottom[2] - 4;
    }
    float distFromEyes = (pm->ps->origin[2] + pm->gent->client->standheight) - pm->ps->waterheight;

    if (distFromEyes < 0) {
        pm->ps->waterHeightLevel = waterHeightLevel_t::WHL_UNDER;
    }
    else if (distFromEyes < 6) {
        pm->ps->waterHeightLevel = waterHeightLevel_t::WHL_HEAD;
    }
    else if (distFromEyes < 18) {
        pm->ps->waterHeightLevel = waterHeightLevel_t::WHL_SHOULDERS;
    }
    else if (distFromEyes < pm->gent->client->standheight - 8) { // at least 8 above origin
        pm->ps->waterHeightLevel = waterHeightLevel_t::WHL_TORSO;
    }
    else {
        float distFromOrg = pm->ps->origin[2] - pm->ps->waterheight;
        if (distFromOrg < 6) {
            pm->ps->waterHeightLevel = waterHeightLevel_t::WHL_WAIST;
        }
        else if (distFromOrg < 16) {
            pm->ps->waterHeightLevel = waterHeightLevel_t::WHL_KNEES;
        }
        else if (distFromOrg > Q_fabsf(pm->mins[2])) {
            pm->ps->waterHeightLevel = waterHeightLevel_t::WHL_NONE;
        }
        else {
            pm->ps->waterHeightLevel = waterHeightLevel_t::WHL_ANKLES;
        }
    }
}

/*
==============
PM_SetBounds

Sets mins, maxs
==============
*/
static void PM_SetBounds(void)
{
    if (pm->gent && pm->gent->client) {
        if (!pm->gent->mins[0] || !pm->gent->mins[1] || !pm->gent->mins[2] || !pm->gent->maxs[0] || !pm->gent->maxs[1] || !pm->gent->maxs[2]) {
            // assert(0);
        }

        VectorCopy(pm->gent->mins, pm->mins);
        VectorCopy(pm->gent->maxs, pm->maxs);
    }
    else {
        if (!DEFAULT_MINS_0 || !DEFAULT_MINS_1 || !DEFAULT_MAXS_0 || !DEFAULT_MAXS_1 || !DEFAULT_MINS_2 || !DEFAULT_MAXS_2) {
            assert(0);
        }

        pm->mins[0] = DEFAULT_MINS_0;
        pm->mins[1] = DEFAULT_MINS_1;

        pm->maxs[0] = DEFAULT_MAXS_0;
        pm->maxs[1] = DEFAULT_MAXS_1;

        pm->mins[2] = DEFAULT_MINS_2;
        pm->maxs[2] = DEFAULT_MAXS_2;
    }
}

/*
==============
PM_CheckDuck

Sets mins, maxs, and pm->ps->viewheight
==============
*/
static void PM_CheckDuck(void)
{
    trace_t trace;
    int standheight;
    int crouchheight;
    int oldHeight;

    if (pm->gent && pm->gent->client) {
        if (!pm->gent->mins[0] || !pm->gent->mins[1] || !pm->gent->mins[2] || !pm->gent->maxs[0] || !pm->gent->maxs[1] || !pm->gent->maxs[2]) {
            // assert(0);
        }

        if (pm->ps->clientNum < MAX_CLIENTS && (pm->gent->client->NPC_class == class_t::CLASS_ATST || pm->gent->client->NPC_class == class_t::CLASS_RANCOR) &&
            !cg.renderingThirdPerson) {
            standheight = crouchheight = 128;
        }
        else {
            standheight = pm->gent->client->standheight;
            crouchheight = pm->gent->client->crouchheight;
        }
    }
    else {
        if (!DEFAULT_MINS_0 || !DEFAULT_MINS_1 || !DEFAULT_MAXS_0 || !DEFAULT_MAXS_1 || !DEFAULT_MINS_2 || !DEFAULT_MAXS_2) {
            assert(0);
        }

        standheight = DEFAULT_MAXS_2;
        crouchheight = CROUCH_MAXS_2;
    }

    if (PM_RidingVehicle() || (pm->gent && pm->gent->client && pm->gent->client->NPC_class == class_t::CLASS_VEHICLE)) { // riding a vehicle or are a vehicle
        // no ducking or rolling when on a vehicle
        // right?  not even on ones that you just ride on top of?
        pm->ps->pm_flags &= ~pmoveFlags_t::PMF_DUCKED;
        pm->maxs[2] = standheight;
        // FIXME: have a crouchviewheight and standviewheight on ent?
        pm->ps->viewheight = standheight + STANDARD_VIEWHEIGHT_OFFSET; // DEFAULT_VIEWHEIGHT;
        // NOTE: we don't clear the pm->cmd.upmove here because
        // the vehicle code may need it later... but, for riders,
        // it should have already been copied over to the vehicle, right?
        return;
    }

    if (PM_InGetUp(pm->ps)) { // can't do any kind of crouching when getting up
        if (pm->ps->legsAnim == animNumber_t::BOTH_GETUP_CROUCH_B1 || pm->ps->legsAnim == animNumber_t::BOTH_GETUP_CROUCH_F1) { // crouched still
            pm->ps->pm_flags |= pmoveFlags_t::PMF_DUCKED;
            pm->maxs[2] = crouchheight;
        }
        pm->ps->viewheight = crouchheight + STANDARD_VIEWHEIGHT_OFFSET;
        return;
    }

    oldHeight = pm->maxs[2];

    if (PM_InRoll(pm->ps)) {
        /*
        if ( pm->ps->clientNum && pm->gent && pm->gent->client )
        {
            pm->maxs[2] = pm->gent->client->renderInfo.eyePoint[2]-pm->ps->origin[2] + 4;
            if ( crouchheight > pm->maxs[2] )
            {
                pm->maxs[2] = crouchheight;
            }
        }
        else
        */
        {
            pm->maxs[2] = crouchheight;
        }
        pm->ps->viewheight = crouchheight + STANDARD_VIEWHEIGHT_OFFSET;
        pm->ps->pm_flags |= pmoveFlags_t::PMF_DUCKED;
        return;
    }
    if (PM_GettingUpFromKnockDown(standheight, crouchheight)) {
        pm->ps->viewheight = crouchheight + STANDARD_VIEWHEIGHT_OFFSET;
        return;
    }
    if (PM_InKnockDown(pm->ps)) {           // forced crouch
        if (pm->gent && pm->gent->client) { // interrupted any potential delayed weapon fires
            pm->gent->client->fireDelay = 0;
        }
        pm->maxs[2] = crouchheight;
        pm->ps->viewheight = crouchheight + STANDARD_VIEWHEIGHT_OFFSET;
        pm->ps->pm_flags |= pmoveFlags_t::PMF_DUCKED;
        return;
    }
    if (pm->cmd.upmove < 0) { // trying to duck
        pm->maxs[2] = crouchheight;
        pm->ps->viewheight = crouchheight + STANDARD_VIEWHEIGHT_OFFSET;                        // CROUCH_VIEWHEIGHT;
        if (pm->ps->groundEntityNum == ENTITYNUM_NONE && !PM_SwimmingAnim(pm->ps->legsAnim)) { // Not ducked already and trying to duck in mid-air
            // will raise your feet, unducking whilst in air will drop feet
            if (!Any(pm->ps->pm_flags & pmoveFlags_t::PMF_DUCKED)) {
                pm->ps->eFlags ^= entityFlags_t::EF_TELEPORT_BIT;
            }
            if (pm->gent) {
                pm->ps->origin[2] += oldHeight - pm->maxs[2]; // diff will be zero if were already ducking
                // Don't worry, we know we fit in a smaller size
            }
        }
        pm->ps->pm_flags |= pmoveFlags_t::PMF_DUCKED;
        if (d_JediAI->integer) {
            if (pm->ps->clientNum && pm->ps->weapon == weapon_t::WP_SABER) {
                Q_Println("ducking");
            }
        }
    }
    else {                                                      // want to stop ducking, stand up if possible
        if (Any(pm->ps->pm_flags & pmoveFlags_t::PMF_DUCKED)) { // Was ducking
            if (pm->ps->groundEntityNum == ENTITYNUM_NONE) {    // unducking whilst in air will try to drop feet
                pm->maxs[2] = standheight;
                pm->ps->origin[2] += oldHeight - pm->maxs[2];
                pm->trace(&trace, pm->ps->origin, pm->mins, pm->maxs, pm->ps->origin, pm->ps->clientNum, pm->tracemask, EG2_Collision::G2_NOCOLLIDE);
                if (!trace.allsolid) {
                    pm->ps->eFlags ^= entityFlags_t::EF_TELEPORT_BIT;
                    pm->ps->pm_flags &= ~pmoveFlags_t::PMF_DUCKED;
                }
                else { // Put us back
                    pm->ps->origin[2] -= oldHeight - pm->maxs[2];
                }
                // NOTE: this isn't the best way to check this, you may have room to unduck
                // while in air, but your feet are close to landing.  Probably won't be a
                // noticable shortcoming
            }
            else {
                // try to stand up
                pm->maxs[2] = standheight;
                pm->trace(&trace, pm->ps->origin, pm->mins, pm->maxs, pm->ps->origin, pm->ps->clientNum, pm->tracemask, EG2_Collision::G2_NOCOLLIDE);
                if (!trace.allsolid) {
                    pm->ps->pm_flags &= ~pmoveFlags_t::PMF_DUCKED;
                }
            }
        }

        if (Any(pm->ps->pm_flags & pmoveFlags_t::PMF_DUCKED)) { // Still ducking
            pm->maxs[2] = crouchheight;
            pm->ps->viewheight = crouchheight + STANDARD_VIEWHEIGHT_OFFSET; // CROUCH_VIEWHEIGHT;
        }
        else { // standing now
            pm->maxs[2] = standheight;
            // FIXME: have a crouchviewheight and standviewheight on ent?
            pm->ps->viewheight = standheight + STANDARD_VIEWHEIGHT_OFFSET; // DEFAULT_VIEWHEIGHT;
        }
    }
}

//===================================================================
bool PM_SaberLockAnim(animNumber_t anim)
{
    switch (anim) {
    case animNumber_t::BOTH_BF2LOCK:       // #
    case animNumber_t::BOTH_BF1LOCK:       // #
    case animNumber_t::BOTH_CWCIRCLELOCK:  // #
    case animNumber_t::BOTH_CCWCIRCLELOCK: // #
        return true;
    default:
        break;
    }
    return false;
}

bool PM_ForceAnim(animNumber_t anim)
{
    switch (anim) {
    case animNumber_t::BOTH_CHOKE1:         // being choked...???
    case animNumber_t::BOTH_GESTURE1:       // taunting...
    case animNumber_t::BOTH_RESISTPUSH:     // # plant yourself to resist force push/pulls.
    case animNumber_t::BOTH_FORCEPUSH:      // # Use off-hand to do force power.
    case animNumber_t::BOTH_FORCEPULL:      // # Use off-hand to do force power.
    case animNumber_t::BOTH_MINDTRICK1:     // # Use off-hand to do mind trick
    case animNumber_t::BOTH_MINDTRICK2:     // # Use off-hand to do distraction
    case animNumber_t::BOTH_FORCELIGHTNING: // # Use off-hand to do lightning
    case animNumber_t::BOTH_FORCELIGHTNING_START:
    case animNumber_t::BOTH_FORCELIGHTNING_HOLD:    // # Use off-hand to do lightning
    case animNumber_t::BOTH_FORCELIGHTNING_RELEASE: // # Use off-hand to do lightning
    case animNumber_t::BOTH_FORCEHEAL_START:        // # Healing meditation pose start
    case animNumber_t::BOTH_FORCEHEAL_STOP:         // # Healing meditation pose end
    case animNumber_t::BOTH_FORCEHEAL_QUICK:        // # Healing meditation gesture
    case animNumber_t::BOTH_FORCEGRIP1:             // # temp force-grip anim (actually re-using push)
    case animNumber_t::BOTH_FORCEGRIP_HOLD:         // # temp force-grip anim (actually re-using push)
    case animNumber_t::BOTH_FORCEGRIP_RELEASE:      // # temp force-grip anim (actually re-using push)
    // case animNumber_t::BOTH_FORCEGRIP3:		//# force-gripping
    case animNumber_t::BOTH_FORCE_RAGE:
    case animNumber_t::BOTH_FORCE_2HANDEDLIGHTNING:
    case animNumber_t::BOTH_FORCE_2HANDEDLIGHTNING_START:
    case animNumber_t::BOTH_FORCE_2HANDEDLIGHTNING_HOLD:
    case animNumber_t::BOTH_FORCE_2HANDEDLIGHTNING_RELEASE:
    case animNumber_t::BOTH_FORCE_DRAIN:
    case animNumber_t::BOTH_FORCE_DRAIN_START:
    case animNumber_t::BOTH_FORCE_DRAIN_HOLD:
    case animNumber_t::BOTH_FORCE_DRAIN_RELEASE:
    case animNumber_t::BOTH_FORCE_ABSORB:
    case animNumber_t::BOTH_FORCE_ABSORB_START:
    case animNumber_t::BOTH_FORCE_ABSORB_END:
    case animNumber_t::BOTH_FORCE_PROTECT:
    case animNumber_t::BOTH_FORCE_PROTECT_FAST:
        return true;
        break;
    default:
        break;
    }
    return false;
}

bool PM_InSaberAnim(animNumber_t anim)
{
    if (anim >= animNumber_t::BOTH_A1_T__B_ && anim <= animNumber_t::BOTH_H1_S1_BR) {
        return true;
    }
    return false;
}

bool PM_InForceGetUp(playerState_t* ps)
{
    switch (ps->legsAnim) {
    case animNumber_t::BOTH_FORCE_GETUP_F1:
    case animNumber_t::BOTH_FORCE_GETUP_F2:
    case animNumber_t::BOTH_FORCE_GETUP_B1:
    case animNumber_t::BOTH_FORCE_GETUP_B2:
    case animNumber_t::BOTH_FORCE_GETUP_B3:
    case animNumber_t::BOTH_FORCE_GETUP_B4:
    case animNumber_t::BOTH_FORCE_GETUP_B5:
    case animNumber_t::BOTH_FORCE_GETUP_B6:
    case animNumber_t::BOTH_GETUP_BROLL_B:
    case animNumber_t::BOTH_GETUP_BROLL_F:
    case animNumber_t::BOTH_GETUP_BROLL_L:
    case animNumber_t::BOTH_GETUP_BROLL_R:
    case animNumber_t::BOTH_GETUP_FROLL_B:
    case animNumber_t::BOTH_GETUP_FROLL_F:
    case animNumber_t::BOTH_GETUP_FROLL_L:
    case animNumber_t::BOTH_GETUP_FROLL_R:
        if (ps->legsAnimTimer) {
            return true;
        }
        break;
    default:
        break;
    }
    return false;
}

bool PM_InGetUp(playerState_t* ps)
{
    switch (ps->legsAnim) {
    case animNumber_t::BOTH_GETUP1:
    case animNumber_t::BOTH_GETUP2:
    case animNumber_t::BOTH_GETUP3:
    case animNumber_t::BOTH_GETUP4:
    case animNumber_t::BOTH_GETUP5:
    case animNumber_t::BOTH_GETUP_CROUCH_F1:
    case animNumber_t::BOTH_GETUP_CROUCH_B1:
    case animNumber_t::BOTH_GETUP_BROLL_B:
    case animNumber_t::BOTH_GETUP_BROLL_F:
    case animNumber_t::BOTH_GETUP_BROLL_L:
    case animNumber_t::BOTH_GETUP_BROLL_R:
    case animNumber_t::BOTH_GETUP_FROLL_B:
    case animNumber_t::BOTH_GETUP_FROLL_F:
    case animNumber_t::BOTH_GETUP_FROLL_L:
    case animNumber_t::BOTH_GETUP_FROLL_R:
        if (ps->legsAnimTimer) {
            return true;
        }
        break;
    default:
        return PM_InForceGetUp(ps);
        break;
    }
    // what the hell, redundant, but...
    return false;
}

bool PM_InGetUpNoRoll(playerState_t* ps)
{
    switch (ps->legsAnim) {
    case animNumber_t::BOTH_GETUP1:
    case animNumber_t::BOTH_GETUP2:
    case animNumber_t::BOTH_GETUP3:
    case animNumber_t::BOTH_GETUP4:
    case animNumber_t::BOTH_GETUP5:
    case animNumber_t::BOTH_GETUP_CROUCH_F1:
    case animNumber_t::BOTH_GETUP_CROUCH_B1:
    case animNumber_t::BOTH_FORCE_GETUP_F1:
    case animNumber_t::BOTH_FORCE_GETUP_F2:
    case animNumber_t::BOTH_FORCE_GETUP_B1:
    case animNumber_t::BOTH_FORCE_GETUP_B2:
    case animNumber_t::BOTH_FORCE_GETUP_B3:
    case animNumber_t::BOTH_FORCE_GETUP_B4:
    case animNumber_t::BOTH_FORCE_GETUP_B5:
    case animNumber_t::BOTH_FORCE_GETUP_B6:
        if (ps->legsAnimTimer) {
            return true;
        }
        break;
    default:
        break;
    }
    return false;
}

bool PM_InKnockDown(playerState_t* ps)
{
    switch (ps->legsAnim) {
    case animNumber_t::BOTH_KNOCKDOWN1:
    case animNumber_t::BOTH_KNOCKDOWN2:
    case animNumber_t::BOTH_KNOCKDOWN3:
    case animNumber_t::BOTH_KNOCKDOWN4:
    case animNumber_t::BOTH_KNOCKDOWN5:
    // special anims:
    case animNumber_t::BOTH_RELEASED:
        return true;
        break;
    case animNumber_t::BOTH_LK_DL_ST_T_SB_1_L:
        if (ps->legsAnimTimer < 550) {
            return true;
        }
        break;
    case animNumber_t::BOTH_PLAYER_PA_3_FLY:
        if (ps->legsAnimTimer < 300) {
            return true;
        }
        /*
        else if ( ps->clientNum < MAX_CLIENTS
            && ps->legsAnimTimer < 300 + PLAYER_KNOCKDOWN_HOLD_EXTRA_TIME )
        {
            return true;
        }
        */
        break;
    default:
        return PM_InGetUp(ps);
        break;
    }
    return false;
}

bool PM_InKnockDownNoGetup(playerState_t* ps)
{
    switch (ps->legsAnim) {
    case animNumber_t::BOTH_KNOCKDOWN1:
    case animNumber_t::BOTH_KNOCKDOWN2:
    case animNumber_t::BOTH_KNOCKDOWN3:
    case animNumber_t::BOTH_KNOCKDOWN4:
    case animNumber_t::BOTH_KNOCKDOWN5:
    // special anims:
    case animNumber_t::BOTH_RELEASED:
        return true;
        break;
    case animNumber_t::BOTH_LK_DL_ST_T_SB_1_L:
        if (ps->legsAnimTimer < 550) {
            return true;
        }
        break;
    case animNumber_t::BOTH_PLAYER_PA_3_FLY:
        if (ps->legsAnimTimer < 300) {
            return true;
        }
        /*
        else if ( ps->clientNum < MAX_CLIENTS
            && ps->legsAnimTimer < 300 + PLAYER_KNOCKDOWN_HOLD_EXTRA_TIME )
        {
            return true;
        }
        */
        break;
    default:
        break;
    }
    return false;
}

bool PM_InKnockDownOnGround(playerState_t* ps)
{
    switch (ps->legsAnim) {
    case animNumber_t::BOTH_KNOCKDOWN1:
    case animNumber_t::BOTH_KNOCKDOWN2:
    case animNumber_t::BOTH_KNOCKDOWN3:
    case animNumber_t::BOTH_KNOCKDOWN4:
    case animNumber_t::BOTH_KNOCKDOWN5:
    case animNumber_t::BOTH_RELEASED:
        // if ( PM_AnimLength( g_entities[ps->clientNum].client->clientInfo.animFileIndex, ps->legsAnim ) - ps->legsAnimTimer > 300 )
        { // at end of fall down anim
            return true;
        }
        break;
    case animNumber_t::BOTH_GETUP1:
    case animNumber_t::BOTH_GETUP2:
    case animNumber_t::BOTH_GETUP3:
    case animNumber_t::BOTH_GETUP4:
    case animNumber_t::BOTH_GETUP5:
    case animNumber_t::BOTH_GETUP_CROUCH_F1:
    case animNumber_t::BOTH_GETUP_CROUCH_B1:
    case animNumber_t::BOTH_FORCE_GETUP_F1:
    case animNumber_t::BOTH_FORCE_GETUP_F2:
    case animNumber_t::BOTH_FORCE_GETUP_B1:
    case animNumber_t::BOTH_FORCE_GETUP_B2:
    case animNumber_t::BOTH_FORCE_GETUP_B3:
    case animNumber_t::BOTH_FORCE_GETUP_B4:
    case animNumber_t::BOTH_FORCE_GETUP_B5:
    case animNumber_t::BOTH_FORCE_GETUP_B6:
        if (PM_AnimLength(g_entities[ps->clientNum].client->clientInfo.animFileIndex, ps->legsAnim) - ps->legsAnimTimer < 500) { // at beginning of getup anim
            return true;
        }
        break;
    case animNumber_t::BOTH_GETUP_BROLL_B:
    case animNumber_t::BOTH_GETUP_BROLL_F:
    case animNumber_t::BOTH_GETUP_BROLL_L:
    case animNumber_t::BOTH_GETUP_BROLL_R:
    case animNumber_t::BOTH_GETUP_FROLL_B:
    case animNumber_t::BOTH_GETUP_FROLL_F:
    case animNumber_t::BOTH_GETUP_FROLL_L:
    case animNumber_t::BOTH_GETUP_FROLL_R:
        if (PM_AnimLength(g_entities[ps->clientNum].client->clientInfo.animFileIndex, ps->legsAnim) - ps->legsAnimTimer < 500) { // at beginning of getup anim
            return true;
        }
        break;
    case animNumber_t::BOTH_LK_DL_ST_T_SB_1_L:
        if (ps->legsAnimTimer < 1000) {
            return true;
        }
        break;
    case animNumber_t::BOTH_PLAYER_PA_3_FLY:
        if (ps->legsAnimTimer < 300) {
            return true;
        }
        /*
        else if ( ps->clientNum < MAX_CLIENTS
            && ps->legsAnimTimer < 300 + PLAYER_KNOCKDOWN_HOLD_EXTRA_TIME )
        {
            return true;
        }
        */
        break;
    default:
        break;
    }
    return false;
}

bool PM_CrouchGetup(float crouchheight)
{
    pm->maxs[2] = crouchheight;
    pm->ps->viewheight = crouchheight + STANDARD_VIEWHEIGHT_OFFSET;
    std::optional<animNumber_t> anim;
    switch (pm->ps->legsAnim) {
    case animNumber_t::BOTH_KNOCKDOWN1:
    case animNumber_t::BOTH_KNOCKDOWN2:
    case animNumber_t::BOTH_KNOCKDOWN4:
    case animNumber_t::BOTH_RELEASED:
    case animNumber_t::BOTH_PLAYER_PA_3_FLY:
        anim = animNumber_t::BOTH_GETUP_CROUCH_B1;
        break;
    case animNumber_t::BOTH_KNOCKDOWN3:
    case animNumber_t::BOTH_KNOCKDOWN5:
    case animNumber_t::BOTH_LK_DL_ST_T_SB_1_L:
        anim = animNumber_t::BOTH_GETUP_CROUCH_F1;
        break;
    default:
        break;
    }
    if (!anim) {                     // WTF? stay down?
        pm->ps->legsAnimTimer = 100; // hold this anim for another 10th of a second
        return false;
    }
    else {                                      // get up into crouch anim
        if (PM_LockedAnim(pm->ps->torsoAnim)) { // need to be able to override this anim
            pm->ps->torsoAnimTimer = 0;
        }
        if (PM_LockedAnim(pm->ps->legsAnim)) { // need to be able to override this anim
            pm->ps->legsAnimTimer = 0;
        }
        PM_SetAnim(pm, setAnimParts_t::SETANIM_BOTH, *anim,
                   setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD | setAnimFlags_t::SETANIM_FLAG_HOLDLESS);
        pm->ps->saberMove = pm->ps->saberBounceMove = saberMoveName_t::LS_READY; // don't finish whatever saber anim you may have been in
        pm->ps->saberBlocked = saberBlockedType_t::BLOCKED_NONE;
        return true;
    }
}

extern bool PM_GoingToAttackDown(playerState_t* ps);
bool PM_CheckRollGetup(void)
{
    if (pm->ps->legsAnim == animNumber_t::BOTH_KNOCKDOWN1 || pm->ps->legsAnim == animNumber_t::BOTH_KNOCKDOWN2 ||
        pm->ps->legsAnim == animNumber_t::BOTH_KNOCKDOWN3 || pm->ps->legsAnim == animNumber_t::BOTH_KNOCKDOWN4 ||
        pm->ps->legsAnim == animNumber_t::BOTH_KNOCKDOWN5 || pm->ps->legsAnim == animNumber_t::BOTH_LK_DL_ST_T_SB_1_L ||
        pm->ps->legsAnim == animNumber_t::BOTH_PLAYER_PA_3_FLY || pm->ps->legsAnim == animNumber_t::BOTH_RELEASED) { // lying on back or front
        if (((pm->ps->clientNum < MAX_CLIENTS || PM_ControlledByPlayer()) &&
             (pm->cmd.rightmove || (pm->cmd.forwardmove && pm->ps->forcePowerLevel[forcePowers_t::FP_LEVITATION] >
                                                               forcePowerLevels_t::FORCE_LEVEL_0)))          // player pressing left or right
            || ((pm->ps->clientNum >= MAX_CLIENTS && !PM_ControlledByPlayer()) && pm->gent->NPC              // an NPC
                && pm->ps->forcePowerLevel[forcePowers_t::FP_LEVITATION] > forcePowerLevels_t::FORCE_LEVEL_0 // have at least force jump 1
                && pm->gent->enemy                                                                           // I have an enemy
                && pm->gent->enemy->client                                                                   // a client
                && pm->gent->enemy->enemy == pm->gent                                                        // he's mad at me!
                && (PM_GoingToAttackDown(&pm->gent->enemy->client->ps) || !Q_irand(0, 2)) // he's attacking downward! (or we just feel like doing it this time)
                && ((pm->gent->client && pm->gent->client->NPC_class == class_t::CLASS_ALORA) ||
                    Q_irand(0, std::to_underlying(rank_t::RANK_CAPTAIN)) <
                        std::to_underlying(pm->gent->NPC->rank)))) // higher rank I am, more likely I am to roll away!
        {                                                          // roll away!
            animNumber_t anim;
            bool forceGetUp = false;
            if (pm->cmd.forwardmove > 0) {
                if (pm->ps->legsAnim == animNumber_t::BOTH_KNOCKDOWN3 || pm->ps->legsAnim == animNumber_t::BOTH_KNOCKDOWN5 ||
                    pm->ps->legsAnim == animNumber_t::BOTH_LK_DL_ST_T_SB_1_L) {
                    anim = animNumber_t::BOTH_GETUP_FROLL_F;
                }
                else {
                    anim = animNumber_t::BOTH_GETUP_BROLL_F;
                }
                forceGetUp = true;
            }
            else if (pm->cmd.forwardmove < 0) {
                if (pm->ps->legsAnim == animNumber_t::BOTH_KNOCKDOWN3 || pm->ps->legsAnim == animNumber_t::BOTH_KNOCKDOWN5 ||
                    pm->ps->legsAnim == animNumber_t::BOTH_LK_DL_ST_T_SB_1_L) {
                    anim = animNumber_t::BOTH_GETUP_FROLL_B;
                }
                else {
                    anim = animNumber_t::BOTH_GETUP_BROLL_B;
                }
                forceGetUp = true;
            }
            else if (pm->cmd.rightmove > 0) {
                if (pm->ps->legsAnim == animNumber_t::BOTH_KNOCKDOWN3 || pm->ps->legsAnim == animNumber_t::BOTH_KNOCKDOWN5 ||
                    pm->ps->legsAnim == animNumber_t::BOTH_LK_DL_ST_T_SB_1_L) {
                    anim = animNumber_t::BOTH_GETUP_FROLL_R;
                }
                else {
                    anim = animNumber_t::BOTH_GETUP_BROLL_R;
                }
            }
            else if (pm->cmd.rightmove < 0) {
                if (pm->ps->legsAnim == animNumber_t::BOTH_KNOCKDOWN3 || pm->ps->legsAnim == animNumber_t::BOTH_KNOCKDOWN5 ||
                    pm->ps->legsAnim == animNumber_t::BOTH_LK_DL_ST_T_SB_1_L) {
                    anim = animNumber_t::BOTH_GETUP_FROLL_L;
                }
                else {
                    anim = animNumber_t::BOTH_GETUP_BROLL_L;
                }
            }
            else {
                if (pm->ps->legsAnim == animNumber_t::BOTH_KNOCKDOWN3 || pm->ps->legsAnim == animNumber_t::BOTH_KNOCKDOWN5 ||
                    pm->ps->legsAnim == animNumber_t::BOTH_LK_DL_ST_T_SB_1_L) { // on your front
                    anim = Q_irand(animNumber_t::BOTH_GETUP_FROLL_B, animNumber_t::BOTH_GETUP_FROLL_R);
                }
                else {
                    anim = Q_irand(animNumber_t::BOTH_GETUP_BROLL_B, animNumber_t::BOTH_GETUP_BROLL_R);
                }
            }
            if ((pm->ps->clientNum >= MAX_CLIENTS && !PM_ControlledByPlayer())) {
                if (!G_CheckRollSafety(pm->gent, anim, 64)) { // oops, try other one
                    if (pm->ps->legsAnim == animNumber_t::BOTH_KNOCKDOWN3 || pm->ps->legsAnim == animNumber_t::BOTH_KNOCKDOWN5 ||
                        pm->ps->legsAnim == animNumber_t::BOTH_LK_DL_ST_T_SB_1_L) {
                        if (anim == animNumber_t::BOTH_GETUP_FROLL_R) {
                            anim = animNumber_t::BOTH_GETUP_FROLL_L;
                        }
                        else if (anim == animNumber_t::BOTH_GETUP_FROLL_F) {
                            anim = animNumber_t::BOTH_GETUP_FROLL_B;
                        }
                        else if (anim == animNumber_t::BOTH_GETUP_FROLL_B) {
                            anim = animNumber_t::BOTH_GETUP_FROLL_F;
                        }
                        else {
                            anim = animNumber_t::BOTH_GETUP_FROLL_L;
                        }
                        if (!G_CheckRollSafety(pm->gent, anim, 64)) { // neither side is clear, screw it
                            return false;
                        }
                    }
                    else {
                        if (anim == animNumber_t::BOTH_GETUP_BROLL_R) {
                            anim = animNumber_t::BOTH_GETUP_BROLL_L;
                        }
                        else if (anim == animNumber_t::BOTH_GETUP_BROLL_F) {
                            anim = animNumber_t::BOTH_GETUP_BROLL_B;
                        }
                        else if (anim == animNumber_t::BOTH_GETUP_FROLL_B) {
                            anim = animNumber_t::BOTH_GETUP_BROLL_F;
                        }
                        else {
                            anim = animNumber_t::BOTH_GETUP_BROLL_L;
                        }
                        if (!G_CheckRollSafety(pm->gent, anim, 64)) { // neither side is clear, screw it
                            return false;
                        }
                    }
                }
            }
            pm->cmd.rightmove = pm->cmd.forwardmove = 0;
            if (PM_LockedAnim(pm->ps->torsoAnim)) { // need to be able to override this anim
                pm->ps->torsoAnimTimer = 0;
            }
            if (PM_LockedAnim(pm->ps->legsAnim)) { // need to be able to override this anim
                pm->ps->legsAnimTimer = 0;
            }
            PM_SetAnim(pm, setAnimParts_t::SETANIM_BOTH, anim,
                       setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD | setAnimFlags_t::SETANIM_FLAG_HOLDLESS);
            pm->ps->weaponTime = pm->ps->torsoAnimTimer - 300;                       // don't attack until near end of this anim
            pm->ps->saberMove = pm->ps->saberBounceMove = saberMoveName_t::LS_READY; // don't finish whatever saber anim you may have been in
            pm->ps->saberBlocked = saberBlockedType_t::BLOCKED_NONE;
            if (forceGetUp) {
                if (pm->gent && pm->gent->client && pm->gent->client->playerTeam == team_t::TEAM_ENEMY && pm->gent->NPC &&
                    pm->gent->NPC->blockedSpeechDebounceTime < level.time && !Q_irand(0, 1)) {
                    PM_AddEvent(Q_irand(entity_event_t::EV_COMBAT1, entity_event_t::EV_COMBAT3));
                    pm->gent->NPC->blockedSpeechDebounceTime = level.time + 1000;
                }
                G_SoundOnEnt(pm->gent, sound::SoundClass::Force, sound::Slot::None, "sound/weapons/force/jump.wav");
                // launch off ground?
                pm->ps->weaponTime = 300; // just to make sure it's cleared
            }
            return true;
        }
    }
    return false;
}

extern int G_MinGetUpTime(gentity_t* ent);
bool PM_GettingUpFromKnockDown(float standheight, float crouchheight)
{
    animNumber_t legsAnim = pm->ps->legsAnim;
    if (legsAnim == animNumber_t::BOTH_KNOCKDOWN1 || legsAnim == animNumber_t::BOTH_KNOCKDOWN2 || legsAnim == animNumber_t::BOTH_KNOCKDOWN3 ||
        legsAnim == animNumber_t::BOTH_KNOCKDOWN4 || legsAnim == animNumber_t::BOTH_KNOCKDOWN5 || legsAnim == animNumber_t::BOTH_PLAYER_PA_3_FLY ||
        legsAnim == animNumber_t::BOTH_LK_DL_ST_T_SB_1_L || legsAnim == animNumber_t::BOTH_RELEASED) { // in a knockdown
        int minTimeLeft = G_MinGetUpTime(pm->gent);
        if (pm->ps->legsAnimTimer <= minTimeLeft) { // if only a quarter of a second left, allow roll-aways
            if (PM_CheckRollGetup()) {
                pm->cmd.rightmove = pm->cmd.forwardmove = 0;
                return true;
            }
        }
        if (TIMER_Exists(pm->gent, "noGetUpStraight")) {
            if (!TIMER_Done2(pm->gent, "noGetUpStraight", true)) { // not allowed to do straight get-ups for another few seconds
                if (pm->ps->legsAnimTimer <= minTimeLeft) {        // hold it for a bit
                    pm->ps->legsAnimTimer = minTimeLeft + 1;
                }
            }
        }
        if (!pm->ps->legsAnimTimer ||
            (pm->ps->legsAnimTimer <= minTimeLeft &&
             (pm->cmd.upmove > 0 ||
              (pm->gent && pm->gent->client &&
               pm->gent->client->NPC_class == class_t::CLASS_ALORA)))) { // done with the knockdown - FIXME: somehow this is allowing an *instant* getup...???
            // FIXME: if trying to crouch (holding button?), just get up into a crouch?
            if (pm->cmd.upmove < 0) {
                return PM_CrouchGetup(crouchheight);
            }
            else {
                trace_t trace;
                // try to stand up
                pm->maxs[2] = standheight;
                pm->trace(&trace, pm->ps->origin, pm->mins, pm->maxs, pm->ps->origin, pm->ps->clientNum, pm->tracemask, EG2_Collision::G2_NOCOLLIDE);
                if (!trace.allsolid) { // stand up
                    animNumber_t anim = animNumber_t::BOTH_GETUP1;
                    bool forceGetUp = false;
                    pm->maxs[2] = standheight;
                    pm->ps->viewheight = standheight + STANDARD_VIEWHEIGHT_OFFSET;
                    // NOTE: the force power checks will stop fencers and grunts from getting up using force jump
                    switch (pm->ps->legsAnim) {
                    case animNumber_t::BOTH_KNOCKDOWN1:
                        if ((pm->ps->clientNum && pm->ps->forcePowerLevel[forcePowers_t::FP_LEVITATION] > forcePowerLevels_t::FORCE_LEVEL_0) ||
                            ((pm->ps->clientNum < MAX_CLIENTS || PM_ControlledByPlayer()) && pm->cmd.upmove > 0 &&
                             pm->ps->forcePowerLevel[forcePowers_t::FP_LEVITATION] > forcePowerLevels_t::FORCE_LEVEL_0)) // FORCE_LEVEL_1) )FORCE_LEVEL_1) )
                        {
                            anim = Q_irand(animNumber_t::BOTH_FORCE_GETUP_B1,
                                           animNumber_t::BOTH_FORCE_GETUP_B6); // NOTE: BOTH_FORCE_GETUP_B5 takes soe steps forward at end
                            forceGetUp = true;
                        }
                        else {
                            anim = animNumber_t::BOTH_GETUP1;
                        }
                        break;
                    case animNumber_t::BOTH_KNOCKDOWN2:
                    case animNumber_t::BOTH_PLAYER_PA_3_FLY:
                        if ((pm->ps->clientNum && pm->ps->forcePowerLevel[forcePowers_t::FP_LEVITATION] > forcePowerLevels_t::FORCE_LEVEL_0) ||
                            ((pm->ps->clientNum < MAX_CLIENTS || PM_ControlledByPlayer()) && pm->cmd.upmove > 0 &&
                             pm->ps->forcePowerLevel[forcePowers_t::FP_LEVITATION] > forcePowerLevels_t::FORCE_LEVEL_0)) // FORCE_LEVEL_1) )FORCE_LEVEL_1) )
                        {
                            anim = Q_irand(animNumber_t::BOTH_FORCE_GETUP_B1,
                                           animNumber_t::BOTH_FORCE_GETUP_B6); // NOTE: BOTH_FORCE_GETUP_B5 takes soe steps forward at end
                            forceGetUp = true;
                        }
                        else {
                            anim = animNumber_t::BOTH_GETUP2;
                        }
                        break;
                    case animNumber_t::BOTH_KNOCKDOWN3:
                        if ((pm->ps->clientNum && pm->ps->forcePowerLevel[forcePowers_t::FP_LEVITATION] > forcePowerLevels_t::FORCE_LEVEL_0) ||
                            ((pm->ps->clientNum < MAX_CLIENTS || PM_ControlledByPlayer()) && pm->cmd.upmove > 0 &&
                             pm->ps->forcePowerLevel[forcePowers_t::FP_LEVITATION] > forcePowerLevels_t::FORCE_LEVEL_0)) // FORCE_LEVEL_1) )
                        {
                            anim = Q_irand(animNumber_t::BOTH_FORCE_GETUP_F1, animNumber_t::BOTH_FORCE_GETUP_F2);
                            forceGetUp = true;
                        }
                        else {
                            anim = animNumber_t::BOTH_GETUP3;
                        }
                        break;
                    case animNumber_t::BOTH_KNOCKDOWN4:
                    case animNumber_t::BOTH_RELEASED:
                        if ((pm->ps->clientNum && pm->ps->forcePowerLevel[forcePowers_t::FP_LEVITATION] > forcePowerLevels_t::FORCE_LEVEL_0) ||
                            ((pm->ps->clientNum < MAX_CLIENTS || PM_ControlledByPlayer()) && pm->cmd.upmove > 0 &&
                             pm->ps->forcePowerLevel[forcePowers_t::FP_LEVITATION] > forcePowerLevels_t::FORCE_LEVEL_0)) // FORCE_LEVEL_1) )FORCE_LEVEL_1) )
                        {
                            anim = Q_irand(animNumber_t::BOTH_FORCE_GETUP_B1,
                                           animNumber_t::BOTH_FORCE_GETUP_B6); // NOTE: BOTH_FORCE_GETUP_B5 takes soe steps forward at end
                            forceGetUp = true;
                        }
                        else {
                            anim = animNumber_t::BOTH_GETUP4;
                        }
                        break;
                    case animNumber_t::BOTH_KNOCKDOWN5:
                    case animNumber_t::BOTH_LK_DL_ST_T_SB_1_L:
                        if ((pm->ps->clientNum && pm->ps->forcePowerLevel[forcePowers_t::FP_LEVITATION] > forcePowerLevels_t::FORCE_LEVEL_0) ||
                            ((pm->ps->clientNum < MAX_CLIENTS || PM_ControlledByPlayer()) && pm->cmd.upmove > 0 &&
                             pm->ps->forcePowerLevel[forcePowers_t::FP_LEVITATION] > forcePowerLevels_t::FORCE_LEVEL_0)) // FORCE_LEVEL_1) )FORCE_LEVEL_1) )
                        {
                            anim = Q_irand(animNumber_t::BOTH_FORCE_GETUP_F1, animNumber_t::BOTH_FORCE_GETUP_F2);
                            forceGetUp = true;
                        }
                        else {
                            anim = animNumber_t::BOTH_GETUP5;
                        }
                        break;
                    default:
                        break;
                    }
                    // Q_Println("getupanim = {}", BG_AnimName( anim ));
                    if (forceGetUp) {
                        if (pm->gent && pm->gent->client && pm->gent->client->playerTeam == team_t::TEAM_ENEMY && pm->gent->NPC &&
                            pm->gent->NPC->blockedSpeechDebounceTime < level.time && !Q_irand(0, 1)) {
                            PM_AddEvent(Q_irand(entity_event_t::EV_COMBAT1, entity_event_t::EV_COMBAT3));
                            pm->gent->NPC->blockedSpeechDebounceTime = level.time + 1000;
                        }
                        G_SoundOnEnt(pm->gent, sound::SoundClass::Force, sound::Slot::None, "sound/weapons/force/jump.wav");
                        // launch off ground?
                        pm->ps->weaponTime = 300; // just to make sure it's cleared
                    }
                    if (PM_LockedAnim(pm->ps->torsoAnim)) { // need to be able to override this anim
                        pm->ps->torsoAnimTimer = 0;
                    }
                    if (PM_LockedAnim(pm->ps->legsAnim)) { // need to be able to override this anim
                        pm->ps->legsAnimTimer = 0;
                    }
                    PM_SetAnim(pm, setAnimParts_t::SETANIM_BOTH, anim,
                               setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD | setAnimFlags_t::SETANIM_FLAG_HOLDLESS);
                    pm->ps->saberMove = pm->ps->saberBounceMove = saberMoveName_t::LS_READY; // don't finish whatever saber anim you may have been in
                    pm->ps->saberBlocked = saberBlockedType_t::BLOCKED_NONE;
                    return true;
                }
                else {
                    return PM_CrouchGetup(crouchheight);
                }
            }
        }
        else {
            if (pm->ps->legsAnim == animNumber_t::BOTH_LK_DL_ST_T_SB_1_L) {
                PM_CmdForRoll(pm->ps, &pm->cmd);
            }
            else {
                pm->cmd.rightmove = pm->cmd.forwardmove = 0;
            }
        }
    }
    return false;
}

void PM_CmdForRoll(playerState_t* ps, usercmd_t* pCmd)
{
    switch (ps->legsAnim) {
    case animNumber_t::BOTH_ROLL_F:
        pCmd->forwardmove = 127;
        pCmd->rightmove = 0;
        break;
    case animNumber_t::BOTH_ROLL_B:
        pCmd->forwardmove = -127;
        pCmd->rightmove = 0;
        break;
    case animNumber_t::BOTH_ROLL_R:
        pCmd->forwardmove = 0;
        pCmd->rightmove = 127;
        break;
    case animNumber_t::BOTH_ROLL_L:
        pCmd->forwardmove = 0;
        pCmd->rightmove = -127;
        break;

    case animNumber_t::BOTH_GETUP_BROLL_R:
        pCmd->forwardmove = 0;
        pCmd->rightmove = 48;
        // NOTE: speed is 400
        break;

    case animNumber_t::BOTH_GETUP_FROLL_R:
        if (ps->legsAnimTimer <= 250) { // end of anim
            pCmd->forwardmove = pCmd->rightmove = 0;
        }
        else {
            pCmd->forwardmove = 0;
            pCmd->rightmove = 48;
            // NOTE: speed is 400
        }
        break;

    case animNumber_t::BOTH_GETUP_BROLL_L:
        pCmd->forwardmove = 0;
        pCmd->rightmove = -48;
        // NOTE: speed is 400
        break;

    case animNumber_t::BOTH_GETUP_FROLL_L:
        if (ps->legsAnimTimer <= 250) { // end of anim
            pCmd->forwardmove = pCmd->rightmove = 0;
        }
        else {
            pCmd->forwardmove = 0;
            pCmd->rightmove = -48;
            // NOTE: speed is 400
        }
        break;

    case animNumber_t::BOTH_GETUP_BROLL_B:
        if (ps->torsoAnimTimer <= 250) { // end of anim
            pCmd->forwardmove = pCmd->rightmove = 0;
        }
        else if (PM_AnimLength(g_entities[ps->clientNum].client->clientInfo.animFileIndex, ps->legsAnim) - ps->torsoAnimTimer < 350) { // beginning of anim
            pCmd->forwardmove = pCmd->rightmove = 0;
        }
        else {
            // FIXME: ramp down over length of anim
            pCmd->forwardmove = -64;
            pCmd->rightmove = 0;
            // NOTE: speed is 400
        }
        break;

    case animNumber_t::BOTH_GETUP_FROLL_B:
        if (ps->torsoAnimTimer <= 100) { // end of anim
            pCmd->forwardmove = pCmd->rightmove = 0;
        }
        else if (PM_AnimLength(g_entities[ps->clientNum].client->clientInfo.animFileIndex, ps->legsAnim) - ps->torsoAnimTimer < 200) { // beginning of anim
            pCmd->forwardmove = pCmd->rightmove = 0;
        }
        else {
            // FIXME: ramp down over length of anim
            pCmd->forwardmove = -64;
            pCmd->rightmove = 0;
            // NOTE: speed is 400
        }
        break;

    case animNumber_t::BOTH_GETUP_BROLL_F:
        if (ps->torsoAnimTimer <= 550) { // end of anim
            pCmd->forwardmove = pCmd->rightmove = 0;
        }
        else if (PM_AnimLength(g_entities[ps->clientNum].client->clientInfo.animFileIndex, ps->legsAnim) - ps->torsoAnimTimer < 150) { // beginning of anim
            pCmd->forwardmove = pCmd->rightmove = 0;
        }
        else {
            pCmd->forwardmove = 64;
            pCmd->rightmove = 0;
            // NOTE: speed is 400
        }
        break;

    case animNumber_t::BOTH_GETUP_FROLL_F:
        if (ps->torsoAnimTimer <= 100) { // end of anim
            pCmd->forwardmove = pCmd->rightmove = 0;
        }
        else {
            // FIXME: ramp down over length of anim
            pCmd->forwardmove = 64;
            pCmd->rightmove = 0;
            // NOTE: speed is 400
        }
        break;
    case animNumber_t::BOTH_LK_DL_ST_T_SB_1_L:
        // kicked backwards
        if (ps->legsAnimTimer < 3050    // at least 10 frames in
            && ps->legsAnimTimer > 550) // at least 6 frames from end
        {                               // move backwards
            pCmd->forwardmove = -64;
            pCmd->rightmove = 0;
        }
        else {
            pCmd->forwardmove = pCmd->rightmove = 0;
        }
        break;
    default:
        break;
    }

    pCmd->upmove = 0;
}

bool PM_InRollIgnoreTimer(playerState_t* ps)
{
    switch (ps->legsAnim) {
    case animNumber_t::BOTH_ROLL_F:
    case animNumber_t::BOTH_ROLL_B:
    case animNumber_t::BOTH_ROLL_R:
    case animNumber_t::BOTH_ROLL_L:
    case animNumber_t::BOTH_GETUP_BROLL_B:
    case animNumber_t::BOTH_GETUP_BROLL_F:
    case animNumber_t::BOTH_GETUP_BROLL_L:
    case animNumber_t::BOTH_GETUP_BROLL_R:
    case animNumber_t::BOTH_GETUP_FROLL_B:
    case animNumber_t::BOTH_GETUP_FROLL_F:
    case animNumber_t::BOTH_GETUP_FROLL_L:
    case animNumber_t::BOTH_GETUP_FROLL_R:
        return true;
    default:
        break;
    }
    return false;
}

bool PM_InRoll(playerState_t* ps)
{
    if (ps->legsAnimTimer && PM_InRollIgnoreTimer(ps)) {
        return true;
    }

    return false;
}

bool PM_CrouchAnim(animNumber_t anim)
{
    switch (anim) {
    case animNumber_t::BOTH_SIT1:              // # Normal chair sit.
    case animNumber_t::BOTH_SIT2:              // # Lotus position.
    case animNumber_t::BOTH_SIT3:              // # Sitting in tired position: elbows on knees
    case animNumber_t::BOTH_CROUCH1:           // # Transition from standing to crouch
    case animNumber_t::BOTH_CROUCH1IDLE:       // # Crouching idle
    case animNumber_t::BOTH_CROUCH1WALK:       // # Walking while crouched
    case animNumber_t::BOTH_CROUCH1WALKBACK:   // # Walking while crouched
    case animNumber_t::BOTH_CROUCH2TOSTAND1:   // # going from crouch2 to stand1
    case animNumber_t::BOTH_CROUCH3:           // # Desann crouching down to Kyle (cin 9)
    case animNumber_t::BOTH_KNEES1:            // # Tavion on her knees
    case animNumber_t::BOTH_CROUCHATTACKBACK1: // FIXME: not if in middle of anim?
    case animNumber_t::BOTH_ROLL_STAB:
    //???
    case animNumber_t::BOTH_STAND_TO_KNEEL:
    case animNumber_t::BOTH_KNEEL_TO_STAND:
    case animNumber_t::BOTH_TURNCROUCH1:
    case animNumber_t::BOTH_CROUCH4:
    case animNumber_t::BOTH_KNEES2:    // # Tavion on her knees looking down
    case animNumber_t::BOTH_KNEES2TO1: // # Transition of KNEES2 to KNEES1
        return true;
        break;
    default:
        break;
    }
    return false;
}

bool PM_PainAnim(animNumber_t anim)
{
    switch (anim) {
    case animNumber_t::BOTH_PAIN1:  // # First take pain anim
    case animNumber_t::BOTH_PAIN2:  // # Second take pain anim
    case animNumber_t::BOTH_PAIN3:  // # Third take pain anim
    case animNumber_t::BOTH_PAIN4:  // # Fourth take pain anim
    case animNumber_t::BOTH_PAIN5:  // # Fifth take pain anim - from behind
    case animNumber_t::BOTH_PAIN6:  // # Sixth take pain anim - from behind
    case animNumber_t::BOTH_PAIN7:  // # Seventh take pain anim - from behind
    case animNumber_t::BOTH_PAIN8:  // # Eigth take pain anim - from behind
    case animNumber_t::BOTH_PAIN9:  // #
    case animNumber_t::BOTH_PAIN10: // #
    case animNumber_t::BOTH_PAIN11: // #
    case animNumber_t::BOTH_PAIN12: // #
    case animNumber_t::BOTH_PAIN13: // #
    case animNumber_t::BOTH_PAIN14: // #
    case animNumber_t::BOTH_PAIN15: // #
    case animNumber_t::BOTH_PAIN16: // #
    case animNumber_t::BOTH_PAIN17: // #
    case animNumber_t::BOTH_PAIN18: // #
        return true;
        break;
    default:
        break;
    }
    return false;
}

bool PM_DodgeHoldAnim(animNumber_t anim)
{
    switch (anim) {
    case animNumber_t::BOTH_DODGE_HOLD_FL:
    case animNumber_t::BOTH_DODGE_HOLD_FR:
    case animNumber_t::BOTH_DODGE_HOLD_BL:
    case animNumber_t::BOTH_DODGE_HOLD_BR:
    case animNumber_t::BOTH_DODGE_HOLD_L:
    case animNumber_t::BOTH_DODGE_HOLD_R:
        return true;
        break;
    default:
        break;
    }
    return false;
}

bool PM_DodgeAnim(animNumber_t anim)
{
    switch (anim) {
    case animNumber_t::BOTH_DODGE_FL: // # lean-dodge forward left
    case animNumber_t::BOTH_DODGE_FR: // # lean-dodge forward right
    case animNumber_t::BOTH_DODGE_BL: // # lean-dodge backwards left
    case animNumber_t::BOTH_DODGE_BR: // # lean-dodge backwards right
    case animNumber_t::BOTH_DODGE_L:  // # lean-dodge left
    case animNumber_t::BOTH_DODGE_R:  // # lean-dodge right
        return true;
        break;
    default:
        return PM_DodgeHoldAnim(anim);
        break;
    }
    // return false;
}

bool PM_ForceJumpingAnim(animNumber_t anim)
{
    switch (anim) {
    case animNumber_t::BOTH_FORCEJUMP1:       // # Jump - wind-up and leave ground
    case animNumber_t::BOTH_FORCEINAIR1:      // # In air loop (from jump)
    case animNumber_t::BOTH_FORCELAND1:       // # Landing (from in air loop)
    case animNumber_t::BOTH_FORCEJUMPBACK1:   // # Jump backwards - wind-up and leave ground
    case animNumber_t::BOTH_FORCEINAIRBACK1:  // # In air loop (from jump back)
    case animNumber_t::BOTH_FORCELANDBACK1:   // # Landing backwards(from in air loop)
    case animNumber_t::BOTH_FORCEJUMPLEFT1:   // # Jump left - wind-up and leave ground
    case animNumber_t::BOTH_FORCEINAIRLEFT1:  // # In air loop (from jump left)
    case animNumber_t::BOTH_FORCELANDLEFT1:   // # Landing left(from in air loop)
    case animNumber_t::BOTH_FORCEJUMPRIGHT1:  // # Jump right - wind-up and leave ground
    case animNumber_t::BOTH_FORCEINAIRRIGHT1: // # In air loop (from jump right)
    case animNumber_t::BOTH_FORCELANDRIGHT1:  // # Landing right(from in air loop)
        return true;
        break;
    default:
        break;
    }
    return false;
}

bool PM_JumpingAnim(animNumber_t anim)
{
    switch (anim) {
    case animNumber_t::BOTH_JUMP1:       // # Jump - wind-up and leave ground
    case animNumber_t::BOTH_INAIR1:      // # In air loop (from jump)
    case animNumber_t::BOTH_LAND1:       // # Landing (from in air loop)
    case animNumber_t::BOTH_LAND2:       // # Landing Hard (from a great height)
    case animNumber_t::BOTH_JUMPBACK1:   // # Jump backwards - wind-up and leave ground
    case animNumber_t::BOTH_INAIRBACK1:  // # In air loop (from jump back)
    case animNumber_t::BOTH_LANDBACK1:   // # Landing backwards(from in air loop)
    case animNumber_t::BOTH_JUMPLEFT1:   // # Jump left - wind-up and leave ground
    case animNumber_t::BOTH_INAIRLEFT1:  // # In air loop (from jump left)
    case animNumber_t::BOTH_LANDLEFT1:   // # Landing left(from in air loop)
    case animNumber_t::BOTH_JUMPRIGHT1:  // # Jump right - wind-up and leave ground
    case animNumber_t::BOTH_INAIRRIGHT1: // # In air loop (from jump right)
    case animNumber_t::BOTH_LANDRIGHT1:  // # Landing right(from in air loop)
        return true;
        break;
    default:
        if (PM_InAirKickingAnim(anim)) {
            return true;
        }
        return PM_ForceJumpingAnim(anim);
        break;
    }
    // return false;
}

bool PM_LandingAnim(animNumber_t anim)
{
    switch (anim) {
    case animNumber_t::BOTH_LAND1:           // # Landing (from in air loop)
    case animNumber_t::BOTH_LAND2:           // # Landing Hard (from a great height)
    case animNumber_t::BOTH_LANDBACK1:       // # Landing backwards(from in air loop)
    case animNumber_t::BOTH_LANDLEFT1:       // # Landing left(from in air loop)
    case animNumber_t::BOTH_LANDRIGHT1:      // # Landing right(from in air loop)
    case animNumber_t::BOTH_FORCELAND1:      // # Landing (from in air loop)
    case animNumber_t::BOTH_FORCELANDBACK1:  // # Landing backwards(from in air loop)
    case animNumber_t::BOTH_FORCELANDLEFT1:  // # Landing left(from in air loop)
    case animNumber_t::BOTH_FORCELANDRIGHT1: // # Landing right(from in air loop)
        return true;
        break;
    default:
        break;
    }
    return false;
}

bool PM_FlippingAnim(animNumber_t anim)
{
    switch (anim) {
    case animNumber_t::BOTH_FLIP_F: // # Flip forward
    case animNumber_t::BOTH_FLIP_B: // # Flip backwards
    case animNumber_t::BOTH_FLIP_L: // # Flip left
    case animNumber_t::BOTH_FLIP_R: // # Flip right
    case animNumber_t::BOTH_ALORA_FLIP_1:
    case animNumber_t::BOTH_ALORA_FLIP_2:
    case animNumber_t::BOTH_ALORA_FLIP_3:
    case animNumber_t::BOTH_WALL_RUN_RIGHT_FLIP:
    case animNumber_t::BOTH_WALL_RUN_LEFT_FLIP:
    case animNumber_t::BOTH_WALL_FLIP_RIGHT:
    case animNumber_t::BOTH_WALL_FLIP_LEFT:
    case animNumber_t::BOTH_FLIP_BACK1:
    case animNumber_t::BOTH_FLIP_BACK2:
    case animNumber_t::BOTH_FLIP_BACK3:
    case animNumber_t::BOTH_WALL_FLIP_BACK1:
    case animNumber_t::BOTH_ALORA_FLIP_B:
    // Not really flips, but...
    case animNumber_t::BOTH_WALL_RUN_RIGHT:
    case animNumber_t::BOTH_WALL_RUN_LEFT:
    case animNumber_t::BOTH_WALL_RUN_RIGHT_STOP:
    case animNumber_t::BOTH_WALL_RUN_LEFT_STOP:
    case animNumber_t::BOTH_BUTTERFLY_LEFT:
    case animNumber_t::BOTH_BUTTERFLY_RIGHT:
    case animNumber_t::BOTH_BUTTERFLY_FL1:
    case animNumber_t::BOTH_BUTTERFLY_FR1:
    //
    case animNumber_t::BOTH_ARIAL_LEFT:
    case animNumber_t::BOTH_ARIAL_RIGHT:
    case animNumber_t::BOTH_ARIAL_F1:
    case animNumber_t::BOTH_CARTWHEEL_LEFT:
    case animNumber_t::BOTH_CARTWHEEL_RIGHT:
    case animNumber_t::BOTH_JUMPFLIPSLASHDOWN1:
    case animNumber_t::BOTH_JUMPFLIPSTABDOWN:
    case animNumber_t::BOTH_JUMPATTACK6:
    case animNumber_t::BOTH_JUMPATTACK7:
    // JKA
    case animNumber_t::BOTH_FORCEWALLRUNFLIP_END:
    case animNumber_t::BOTH_FORCEWALLRUNFLIP_ALT:
    case animNumber_t::BOTH_FLIP_ATTACK7:
    case animNumber_t::BOTH_A7_SOULCAL:
        return true;
        break;
    default:
        break;
    }
    return false;
}

bool PM_WalkingAnim(animNumber_t anim)
{
    switch (anim) {
    case animNumber_t::BOTH_WALK1:          // # Normal walk
    case animNumber_t::BOTH_WALK2:          // # Normal walk with saber
    case animNumber_t::BOTH_WALK_STAFF:     // # Normal walk with staff
    case animNumber_t::BOTH_WALK_DUAL:      // # Normal walk with staff
    case animNumber_t::BOTH_WALK5:          // # Tavion taunting Kyle (cin 22)
    case animNumber_t::BOTH_WALK6:          // # Slow walk for Luke (cin 12)
    case animNumber_t::BOTH_WALK7:          // # Fast walk
    case animNumber_t::BOTH_WALKBACK1:      // # Walk1 backwards
    case animNumber_t::BOTH_WALKBACK2:      // # Walk2 backwards
    case animNumber_t::BOTH_WALKBACK_STAFF: // # Walk backwards with staff
    case animNumber_t::BOTH_WALKBACK_DUAL:  // # Walk backwards with dual
        return true;
        break;
    default:
        break;
    }
    return false;
}

bool PM_RunningAnim(animNumber_t anim)
{
    switch (anim) {
    case animNumber_t::BOTH_RUN1:
    case animNumber_t::BOTH_RUN2:
    case animNumber_t::BOTH_RUN4:
    case animNumber_t::BOTH_RUN_STAFF:
    case animNumber_t::BOTH_RUN_DUAL:
    case animNumber_t::BOTH_RUNBACK1:
    case animNumber_t::BOTH_RUNBACK2:
    case animNumber_t::BOTH_RUNBACK_STAFF:
    case animNumber_t::BOTH_RUN1START:        // # Start into full run1
    case animNumber_t::BOTH_RUN1STOP:         // # Stop from full run1
    case animNumber_t::BOTH_RUNSTRAFE_LEFT1:  // # Sidestep left: should loop
    case animNumber_t::BOTH_RUNSTRAFE_RIGHT1: // # Sidestep right: should loop
        return true;
        break;
    default:
        break;
    }
    return false;
}

bool PM_RollingAnim(animNumber_t anim)
{
    switch (anim) {
    case animNumber_t::BOTH_ROLL_F: // # Roll forward
    case animNumber_t::BOTH_ROLL_B: // # Roll backward
    case animNumber_t::BOTH_ROLL_L: // # Roll left
    case animNumber_t::BOTH_ROLL_R: // # Roll right
    case animNumber_t::BOTH_GETUP_BROLL_B:
    case animNumber_t::BOTH_GETUP_BROLL_F:
    case animNumber_t::BOTH_GETUP_BROLL_L:
    case animNumber_t::BOTH_GETUP_BROLL_R:
    case animNumber_t::BOTH_GETUP_FROLL_B:
    case animNumber_t::BOTH_GETUP_FROLL_F:
    case animNumber_t::BOTH_GETUP_FROLL_L:
    case animNumber_t::BOTH_GETUP_FROLL_R:
        return true;
        break;
    default:
        break;
    }
    return false;
}

bool PM_SwimmingAnim(animNumber_t anim)
{
    switch (anim) {
    case animNumber_t::BOTH_SWIM_IDLE1:   // # Swimming Idle 1
    case animNumber_t::BOTH_SWIMFORWARD:  // # Swim forward loop
    case animNumber_t::BOTH_SWIMBACKWARD: // # Swim backward loop
        return true;
        break;
    default:
        break;
    }
    return false;
}

bool PM_LeapingSaberAnim(animNumber_t anim)
{
    switch (anim) {
    // level 7
    case animNumber_t::BOTH_T7_BR_TL:
    case animNumber_t::BOTH_T7__L_BR:
    case animNumber_t::BOTH_T7__L__R:
    case animNumber_t::BOTH_T7_BL_BR:
    case animNumber_t::BOTH_T7_BL__R:
    case animNumber_t::BOTH_T7_BL_TR:
        return true;
        break;
    default:
        break;
    }
    return false;
}

bool PM_SpinningSaberAnim(animNumber_t anim)
{
    switch (anim) {
    // level 1 - FIXME: level 1 will have *no* spins
    case animNumber_t::BOTH_T1_BR_BL:
    case animNumber_t::BOTH_T1__R__L:
    case animNumber_t::BOTH_T1__R_BL:
    case animNumber_t::BOTH_T1_TR_BL:
    case animNumber_t::BOTH_T1_BR_TL:
    case animNumber_t::BOTH_T1_BR__L:
    case animNumber_t::BOTH_T1_TL_BR:
    case animNumber_t::BOTH_T1__L_BR:
    case animNumber_t::BOTH_T1__L__R:
    case animNumber_t::BOTH_T1_BL_BR:
    case animNumber_t::BOTH_T1_BL__R:
    case animNumber_t::BOTH_T1_BL_TR:
    // level 2
    case animNumber_t::BOTH_T2_BR__L:
    case animNumber_t::BOTH_T2_BR_BL:
    case animNumber_t::BOTH_T2__R_BL:
    case animNumber_t::BOTH_T2__L_BR:
    case animNumber_t::BOTH_T2_BL_BR:
    case animNumber_t::BOTH_T2_BL__R:
    // level 3
    case animNumber_t::BOTH_T3_BR__L:
    case animNumber_t::BOTH_T3_BR_BL:
    case animNumber_t::BOTH_T3__R_BL:
    case animNumber_t::BOTH_T3__L_BR:
    case animNumber_t::BOTH_T3_BL_BR:
    case animNumber_t::BOTH_T3_BL__R:
    // level 4
    case animNumber_t::BOTH_T4_BR__L:
    case animNumber_t::BOTH_T4_BR_BL:
    case animNumber_t::BOTH_T4__R_BL:
    case animNumber_t::BOTH_T4__L_BR:
    case animNumber_t::BOTH_T4_BL_BR:
    case animNumber_t::BOTH_T4_BL__R:
    // level 5
    case animNumber_t::BOTH_T5_BR_BL:
    case animNumber_t::BOTH_T5__R__L:
    case animNumber_t::BOTH_T5__R_BL:
    case animNumber_t::BOTH_T5_TR_BL:
    case animNumber_t::BOTH_T5_BR_TL:
    case animNumber_t::BOTH_T5_BR__L:
    case animNumber_t::BOTH_T5_TL_BR:
    case animNumber_t::BOTH_T5__L_BR:
    case animNumber_t::BOTH_T5__L__R:
    case animNumber_t::BOTH_T5_BL_BR:
    case animNumber_t::BOTH_T5_BL__R:
    case animNumber_t::BOTH_T5_BL_TR:
    // level 6
    case animNumber_t::BOTH_T6_BR_TL:
    case animNumber_t::BOTH_T6__R_TL:
    case animNumber_t::BOTH_T6__R__L:
    case animNumber_t::BOTH_T6__R_BL:
    case animNumber_t::BOTH_T6_TR_TL:
    case animNumber_t::BOTH_T6_TR__L:
    case animNumber_t::BOTH_T6_TR_BL:
    case animNumber_t::BOTH_T6_T__TL:
    case animNumber_t::BOTH_T6_T__BL:
    case animNumber_t::BOTH_T6_TL_BR:
    case animNumber_t::BOTH_T6__L_BR:
    case animNumber_t::BOTH_T6__L__R:
    case animNumber_t::BOTH_T6_TL__R:
    case animNumber_t::BOTH_T6_TL_TR:
    case animNumber_t::BOTH_T6__L_TR:
    case animNumber_t::BOTH_T6__L_T_:
    case animNumber_t::BOTH_T6_BL_T_:
    case animNumber_t::BOTH_T6_BR__L:
    case animNumber_t::BOTH_T6_BR_BL:
    case animNumber_t::BOTH_T6_BL_BR:
    case animNumber_t::BOTH_T6_BL__R:
    case animNumber_t::BOTH_T6_BL_TR:
    // level 7
    case animNumber_t::BOTH_T7_BR_TL:
    case animNumber_t::BOTH_T7_BR__L:
    case animNumber_t::BOTH_T7_BR_BL:
    case animNumber_t::BOTH_T7__R__L:
    case animNumber_t::BOTH_T7__R_BL:
    case animNumber_t::BOTH_T7_TR__L:
    case animNumber_t::BOTH_T7_T___R:
    case animNumber_t::BOTH_T7_TL_BR:
    case animNumber_t::BOTH_T7__L_BR:
    case animNumber_t::BOTH_T7__L__R:
    case animNumber_t::BOTH_T7_BL_BR:
    case animNumber_t::BOTH_T7_BL__R:
    case animNumber_t::BOTH_T7_BL_TR:
    case animNumber_t::BOTH_T7_TL_TR:
    case animNumber_t::BOTH_T7_T__BR:
    case animNumber_t::BOTH_T7__L_TR:
    case animNumber_t::BOTH_V7_BL_S7:
    // special
    // case animNumber_t::BOTH_A2_STABBACK1:
    case animNumber_t::BOTH_ATTACK_BACK:
    case animNumber_t::BOTH_CROUCHATTACKBACK1:
    case animNumber_t::BOTH_BUTTERFLY_LEFT:
    case animNumber_t::BOTH_BUTTERFLY_RIGHT:
    case animNumber_t::BOTH_FJSS_TR_BL:
    case animNumber_t::BOTH_FJSS_TL_BR:
    case animNumber_t::BOTH_JUMPFLIPSLASHDOWN1:
    case animNumber_t::BOTH_JUMPFLIPSTABDOWN:
        return true;
        break;
    default:
        break;
    }
    return false;
}

bool PM_SpinningAnim(animNumber_t anim)
{
    /*
    switch ( anim )
    {
    //FIXME: list any other spinning anims
    default:
        break;
    }
    */
    return PM_SpinningSaberAnim(anim);
}

void PM_ResetAnkleAngles(void)
{
    if (!pm->gent || !pm->gent->client || pm->gent->client->NPC_class != class_t::CLASS_ATST) {
        return;
    }
    if (pm->gent->footLBone != -1) {
        gi.G2API_SetBoneAnglesIndex(&pm->gent->ghoul2[0], pm->gent->footLBone, vec3_origin, boneFlags_t::BONE_ANGLES_POSTMULT, orientations_t::POSITIVE_Z,
                                    orientations_t::NEGATIVE_Y, orientations_t::NEGATIVE_X, nullptr, 0, (cg.time ? cg.time : level.time));
    }
    if (pm->gent->footRBone != -1) {
        gi.G2API_SetBoneAnglesIndex(&pm->gent->ghoul2[0], pm->gent->footRBone, vec3_origin, boneFlags_t::BONE_ANGLES_POSTMULT, orientations_t::POSITIVE_Z,
                                    orientations_t::NEGATIVE_Y, orientations_t::NEGATIVE_X, nullptr, 0, (cg.time ? cg.time : level.time));
    }
}

void PM_AnglesForSlope(const float yaw, const vec3_t slope, vec3_t angles)
{
    vec3_t nvf, ovf, ovr, new_angles;
    float pitch, mod, dot;

    VectorSet(angles, 0, yaw, 0);
    AngleVectors(angles, ovf, ovr, nullptr);

    vectoangles(slope, new_angles);
    pitch = new_angles[PITCH] + 90;
    new_angles[ROLL] = new_angles[PITCH] = 0;

    AngleVectors(new_angles, nvf, nullptr, nullptr);

    mod = DotProduct(nvf, ovr);

    if (mod < 0)
        mod = -1;
    else
        mod = 1;

    dot = DotProduct(nvf, ovf);

    angles[YAW] = 0;
    angles[PITCH] = dot * pitch;
    angles[ROLL] = ((1 - Q_fabsf(dot)) * pitch * mod);
}

void PM_FootSlopeTrace(float* pDiff, float* pInterval)
{
    vec3_t footLOrg, footROrg, footLBot, footRBot;
    trace_t trace;
    float diff, interval;
    if (pm->gent->client->NPC_class == class_t::CLASS_ATST) {
        interval = 10;
    }
    else {
        interval = 4; //?
    }

    if (pm->gent->footLBolt == -1 || pm->gent->footRBolt == -1) {
        if (pDiff != nullptr) {
            *pDiff = 0;
        }
        if (pInterval != nullptr) {
            *pInterval = interval;
        }
        return;
    }
#if 1
    for (int i = 0; i < 3; i++) {
        if (Q_isnan(pm->gent->client->renderInfo.footLPoint[i]) || Q_isnan(pm->gent->client->renderInfo.footRPoint[i])) {
            if (pDiff != nullptr) {
                *pDiff = 0;
            }
            if (pInterval != nullptr) {
                *pInterval = interval;
            }
            return;
        }
    }
#else

    // FIXME: these really should have been gotten on the cgame, but I guess sometimes they're not and we end up with qnan numbers!
    mdxaBone_t boltMatrix;
    vec3_t G2Angles = {0, pm->gent->client->ps.legsYaw, 0};
    // get the feet
    gi.G2API_GetBoltMatrix(pm->gent->ghoul2, pm->gent->playerModel, pm->gent->footLBolt, &boltMatrix, G2Angles, pm->ps->origin,
                           (cg.time ? cg.time : level.time), nullptr, pm->gent->s.modelScale);
    gi.G2API_GiveMeVectorFromMatrix(boltMatrix, orientations_t::ORIGIN, pm->gent->client->renderInfo.footLPoint);

    gi.G2API_GetBoltMatrix(pm->gent->ghoul2, pm->gent->playerModel, pm->gent->footRBolt, &boltMatrix, G2Angles, pm->ps->origin,
                           (cg.time ? cg.time : level.time), nullptr, pm->gent->s.modelScale);
    gi.G2API_GiveMeVectorFromMatrix(boltMatrix, orientations_t::ORIGIN, pm->gent->client->renderInfo.footRPoint);
#endif
    // NOTE: on AT-STs, rotating the foot moves this point, so it will wiggle...
    //		we have to do this extra work (more G2 transforms) to stop the wiggle... is it worth it?
    /*
    if ( pm->gent->client->NPC_class == class_t::CLASS_ATST )
    {
        mdxaBone_t	boltMatrix;
        vec3_t		G2Angles = {0, pm->gent->client->ps.legsYaw, 0};
        //get the feet
        gi.G2API_SetBoneAnglesIndex( &pm->gent->ghoul2[0], pm->gent->footLBone, vec3_origin, boneFlags_t::BONE_ANGLES_POSTMULT, orientations_t::POSITIVE_Z,
    orientations_t::NEGATIVE_Y, orientations_t::NEGATIVE_X, nullptr ); gi.G2API_GetBoltMatrix( pm->gent->ghoul2, pm->gent->playerModel, pm->gent->footLBolt,
                &boltMatrix, G2Angles, pm->ps->origin, (cg.time?cg.time:level.time),
                        nullptr, pm->gent->s.modelScale );
        gi.G2API_GiveMeVectorFromMatrix( boltMatrix, orientations_t::ORIGIN, pm->gent->client->renderInfo.footLPoint );

        gi.G2API_SetBoneAnglesIndex( &pm->gent->ghoul2[0], pm->gent->footRBone, vec3_origin, boneFlags_t::BONE_ANGLES_POSTMULT, orientations_t::POSITIVE_Z,
    orientations_t::NEGATIVE_Y, orientations_t::NEGATIVE_X, nullptr ); gi.G2API_GetBoltMatrix( pm->gent->ghoul2, pm->gent->playerModel, pm->gent->footRBolt,
                        &boltMatrix, G2Angles, pm->ps->origin, (cg.time?cg.time:level.time),
                        nullptr, pm->gent->s.modelScale );
        gi.G2API_GiveMeVectorFromMatrix( boltMatrix, orientations_t::ORIGIN, pm->gent->client->renderInfo.footRPoint );
    }
    */
    // get these on the cgame and store it, save ourselves a ghoul2 construct skel call
    VectorCopy(pm->gent->client->renderInfo.footLPoint, footLOrg);
    VectorCopy(pm->gent->client->renderInfo.footRPoint, footROrg);

    // step 2: adjust foot tag z height to bottom of bbox+1
    footLOrg[2] = pm->gent->currentOrigin[2] + pm->gent->mins[2] + 1;
    footROrg[2] = pm->gent->currentOrigin[2] + pm->gent->mins[2] + 1;
    VectorSet(footLBot, footLOrg[0], footLOrg[1], footLOrg[2] - interval * 10);
    VectorSet(footRBot, footROrg[0], footROrg[1], footROrg[2] - interval * 10);

    // step 3: trace down from each, find difference
    vec3_t footMins, footMaxs;
    vec3_t footLSlope, footRSlope;
    if (pm->gent->client->NPC_class == class_t::CLASS_ATST) {
        VectorSet(footMins, -16, -16, 0);
        VectorSet(footMaxs, 16, 16, 1);
    }
    else {
        VectorSet(footMins, -3, -3, 0);
        VectorSet(footMaxs, 3, 3, 1);
    }

    pm->trace(&trace, footLOrg, footMins, footMaxs, footLBot, pm->ps->clientNum, pm->tracemask, EG2_Collision::G2_NOCOLLIDE);
    VectorCopy(trace.endpos, footLBot);
    VectorCopy(trace.plane.normal, footLSlope);

    pm->trace(&trace, footROrg, footMins, footMaxs, footRBot, pm->ps->clientNum, pm->tracemask, EG2_Collision::G2_NOCOLLIDE);
    VectorCopy(trace.endpos, footRBot);
    VectorCopy(trace.plane.normal, footRSlope);

    diff = footLBot[2] - footRBot[2];

    // optional step: for atst, tilt the footpads to match the slopes under it...
    if (pm->gent->client->NPC_class == class_t::CLASS_ATST) {
        vec3_t footAngles;
        if (!VectorCompare(footLSlope, vec3_origin)) { // rotate the ATST's left foot pad to match the slope
            PM_AnglesForSlope(pm->gent->client->renderInfo.legsYaw, footLSlope, footAngles);
            // Hmm... lerp this?
            gi.G2API_SetBoneAnglesIndex(&pm->gent->ghoul2[0], pm->gent->footLBone, footAngles, boneFlags_t::BONE_ANGLES_POSTMULT, orientations_t::POSITIVE_Z,
                                        orientations_t::NEGATIVE_Y, orientations_t::NEGATIVE_X, nullptr, 0, (cg.time ? cg.time : level.time));
        }
        if (!VectorCompare(footRSlope, vec3_origin)) { // rotate the ATST's right foot pad to match the slope
            PM_AnglesForSlope(pm->gent->client->renderInfo.legsYaw, footRSlope, footAngles);
            // Hmm... lerp this?
            gi.G2API_SetBoneAnglesIndex(&pm->gent->ghoul2[0], pm->gent->footRBone, footAngles, boneFlags_t::BONE_ANGLES_POSTMULT, orientations_t::POSITIVE_Z,
                                        orientations_t::NEGATIVE_Y, orientations_t::NEGATIVE_X, nullptr, 0, (cg.time ? cg.time : level.time));
        }
    }

    if (pDiff != nullptr) {
        *pDiff = diff;
    }
    if (pInterval != nullptr) {
        *pInterval = interval;
    }
}

bool PM_InSlopeAnim(animNumber_t anim)
{
    switch (anim) {
    case animNumber_t::LEGS_LEFTUP1:  // # On a slope with left foot 4 higher than right
    case animNumber_t::LEGS_LEFTUP2:  // # On a slope with left foot 8 higher than right
    case animNumber_t::LEGS_LEFTUP3:  // # On a slope with left foot 12 higher than right
    case animNumber_t::LEGS_LEFTUP4:  // # On a slope with left foot 16 higher than right
    case animNumber_t::LEGS_LEFTUP5:  // # On a slope with left foot 20 higher than right
    case animNumber_t::LEGS_RIGHTUP1: // # On a slope with RIGHT foot 4 higher than left
    case animNumber_t::LEGS_RIGHTUP2: // # On a slope with RIGHT foot 8 higher than left
    case animNumber_t::LEGS_RIGHTUP3: // # On a slope with RIGHT foot 12 higher than left
    case animNumber_t::LEGS_RIGHTUP4: // # On a slope with RIGHT foot 16 higher than left
    case animNumber_t::LEGS_RIGHTUP5: // # On a slope with RIGHT foot 20 higher than left
    case animNumber_t::LEGS_S1_LUP1:
    case animNumber_t::LEGS_S1_LUP2:
    case animNumber_t::LEGS_S1_LUP3:
    case animNumber_t::LEGS_S1_LUP4:
    case animNumber_t::LEGS_S1_LUP5:
    case animNumber_t::LEGS_S1_RUP1:
    case animNumber_t::LEGS_S1_RUP2:
    case animNumber_t::LEGS_S1_RUP3:
    case animNumber_t::LEGS_S1_RUP4:
    case animNumber_t::LEGS_S1_RUP5:
    case animNumber_t::LEGS_S3_LUP1:
    case animNumber_t::LEGS_S3_LUP2:
    case animNumber_t::LEGS_S3_LUP3:
    case animNumber_t::LEGS_S3_LUP4:
    case animNumber_t::LEGS_S3_LUP5:
    case animNumber_t::LEGS_S3_RUP1:
    case animNumber_t::LEGS_S3_RUP2:
    case animNumber_t::LEGS_S3_RUP3:
    case animNumber_t::LEGS_S3_RUP4:
    case animNumber_t::LEGS_S3_RUP5:
    case animNumber_t::LEGS_S4_LUP1:
    case animNumber_t::LEGS_S4_LUP2:
    case animNumber_t::LEGS_S4_LUP3:
    case animNumber_t::LEGS_S4_LUP4:
    case animNumber_t::LEGS_S4_LUP5:
    case animNumber_t::LEGS_S4_RUP1:
    case animNumber_t::LEGS_S4_RUP2:
    case animNumber_t::LEGS_S4_RUP3:
    case animNumber_t::LEGS_S4_RUP4:
    case animNumber_t::LEGS_S4_RUP5:
    case animNumber_t::LEGS_S5_LUP1:
    case animNumber_t::LEGS_S5_LUP2:
    case animNumber_t::LEGS_S5_LUP3:
    case animNumber_t::LEGS_S5_LUP4:
    case animNumber_t::LEGS_S5_LUP5:
    case animNumber_t::LEGS_S5_RUP1:
    case animNumber_t::LEGS_S5_RUP2:
    case animNumber_t::LEGS_S5_RUP3:
    case animNumber_t::LEGS_S5_RUP4:
    case animNumber_t::LEGS_S5_RUP5:
    case animNumber_t::LEGS_S6_LUP1:
    case animNumber_t::LEGS_S6_LUP2:
    case animNumber_t::LEGS_S6_LUP3:
    case animNumber_t::LEGS_S6_LUP4:
    case animNumber_t::LEGS_S6_LUP5:
    case animNumber_t::LEGS_S6_RUP1:
    case animNumber_t::LEGS_S6_RUP2:
    case animNumber_t::LEGS_S6_RUP3:
    case animNumber_t::LEGS_S6_RUP4:
    case animNumber_t::LEGS_S6_RUP5:
    case animNumber_t::LEGS_S7_LUP1:
    case animNumber_t::LEGS_S7_LUP2:
    case animNumber_t::LEGS_S7_LUP3:
    case animNumber_t::LEGS_S7_LUP4:
    case animNumber_t::LEGS_S7_LUP5:
    case animNumber_t::LEGS_S7_RUP1:
    case animNumber_t::LEGS_S7_RUP2:
    case animNumber_t::LEGS_S7_RUP3:
    case animNumber_t::LEGS_S7_RUP4:
    case animNumber_t::LEGS_S7_RUP5:
        return true;
        break;
    default:
        break;
    }
    return false;
}

bool PM_SaberStanceAnim(animNumber_t anim)
{
    switch (anim) {
    case animNumber_t::BOTH_STAND1:            // not really a saberstance anim, actually... "saber off" stance
    case animNumber_t::BOTH_STAND2:            // single-saber, medium style
    case animNumber_t::BOTH_SABERFAST_STANCE:  // single-saber, fast style
    case animNumber_t::BOTH_SABERSLOW_STANCE:  // single-saber, strong style
    case animNumber_t::BOTH_SABERSTAFF_STANCE: // saber staff style
    case animNumber_t::BOTH_SABERDUAL_STANCE:  // dual saber style
        return true;
        break;
    default:
        break;
    }
    return false;
}

bool PM_SaberDrawPutawayAnim(animNumber_t anim)
{
    switch (anim) {
    case animNumber_t::BOTH_STAND1TO2:
    case animNumber_t::BOTH_STAND2TO1:
    case animNumber_t::BOTH_S1_S7:
    case animNumber_t::BOTH_S7_S1:
    case animNumber_t::BOTH_S1_S6:
    case animNumber_t::BOTH_S6_S1:
        return true;
        break;
    default:
        break;
    }
    return false;
}

constexpr int SLOPE_RECALC_INT = 100;
extern bool G_StandardHumanoid(gentity_t* self);
bool PM_AdjustStandAnimForSlope(void)
{
    if (!pm->gent || !pm->gent->client) {
        return false;
    }
    if (pm->gent->client->NPC_class != class_t::CLASS_ATST && (!pm->gent || !G_StandardHumanoid(pm->gent))) { // only ATST and player does this
        return false;
    }
    if ((pm->ps->clientNum < MAX_CLIENTS || PM_ControlledByPlayer()) && (!cg.renderingThirdPerson || cg.zoomMode)) { // first person doesn't do this
        return false;
    }
    if (pm->gent->footLBolt == -1 || pm->gent->footRBolt == -1) { // need these bolts!
        return false;
    }
    // step 1: find the 2 foot tags
    float diff;
    float interval;
    PM_FootSlopeTrace(&diff, &interval);

    // step 4: based on difference, choose one of the left/right slope-match intervals
    animNumber_t destAnim;
    if (diff >= interval * 5) {
        destAnim = animNumber_t::LEGS_LEFTUP5;
    }
    else if (diff >= interval * 4) {
        destAnim = animNumber_t::LEGS_LEFTUP4;
    }
    else if (diff >= interval * 3) {
        destAnim = animNumber_t::LEGS_LEFTUP3;
    }
    else if (diff >= interval * 2) {
        destAnim = animNumber_t::LEGS_LEFTUP2;
    }
    else if (diff >= interval) {
        destAnim = animNumber_t::LEGS_LEFTUP1;
    }
    else if (diff <= interval * -5) {
        destAnim = animNumber_t::LEGS_RIGHTUP5;
    }
    else if (diff <= interval * -4) {
        destAnim = animNumber_t::LEGS_RIGHTUP4;
    }
    else if (diff <= interval * -3) {
        destAnim = animNumber_t::LEGS_RIGHTUP3;
    }
    else if (diff <= interval * -2) {
        destAnim = animNumber_t::LEGS_RIGHTUP2;
    }
    else if (diff <= interval * -1) {
        destAnim = animNumber_t::LEGS_RIGHTUP1;
    }
    else {
        return false;
    }

    animNumber_t legsAnim = pm->ps->legsAnim;
    if (pm->gent->client->NPC_class != class_t::CLASS_ATST) {
        // adjust for current legs anim
        switch (legsAnim) {
        case animNumber_t::BOTH_STAND1:
        case animNumber_t::LEGS_S1_LUP1:
        case animNumber_t::LEGS_S1_LUP2:
        case animNumber_t::LEGS_S1_LUP3:
        case animNumber_t::LEGS_S1_LUP4:
        case animNumber_t::LEGS_S1_LUP5:
        case animNumber_t::LEGS_S1_RUP1:
        case animNumber_t::LEGS_S1_RUP2:
        case animNumber_t::LEGS_S1_RUP3:
        case animNumber_t::LEGS_S1_RUP4:
        case animNumber_t::LEGS_S1_RUP5:
            destAnim = animNumber_t::LEGS_S1_LUP1 + (destAnim - animNumber_t::LEGS_LEFTUP1);
            break;
        case animNumber_t::BOTH_STAND2:
        case animNumber_t::BOTH_SABERFAST_STANCE:
        case animNumber_t::BOTH_SABERSLOW_STANCE:
        case animNumber_t::BOTH_CROUCH1IDLE:
        case animNumber_t::BOTH_CROUCH1:
        case animNumber_t::LEGS_LEFTUP1:  // # On a slope with left foot 4 higher than right
        case animNumber_t::LEGS_LEFTUP2:  // # On a slope with left foot 8 higher than right
        case animNumber_t::LEGS_LEFTUP3:  // # On a slope with left foot 12 higher than right
        case animNumber_t::LEGS_LEFTUP4:  // # On a slope with left foot 16 higher than right
        case animNumber_t::LEGS_LEFTUP5:  // # On a slope with left foot 20 higher than right
        case animNumber_t::LEGS_RIGHTUP1: // # On a slope with RIGHT foot 4 higher than left
        case animNumber_t::LEGS_RIGHTUP2: // # On a slope with RIGHT foot 8 higher than left
        case animNumber_t::LEGS_RIGHTUP3: // # On a slope with RIGHT foot 12 higher than left
        case animNumber_t::LEGS_RIGHTUP4: // # On a slope with RIGHT foot 16 higher than left
        case animNumber_t::LEGS_RIGHTUP5: // # On a slope with RIGHT foot 20 higher than left
            // fine
            break;
        case animNumber_t::BOTH_STAND3:
        case animNumber_t::LEGS_S3_LUP1:
        case animNumber_t::LEGS_S3_LUP2:
        case animNumber_t::LEGS_S3_LUP3:
        case animNumber_t::LEGS_S3_LUP4:
        case animNumber_t::LEGS_S3_LUP5:
        case animNumber_t::LEGS_S3_RUP1:
        case animNumber_t::LEGS_S3_RUP2:
        case animNumber_t::LEGS_S3_RUP3:
        case animNumber_t::LEGS_S3_RUP4:
        case animNumber_t::LEGS_S3_RUP5:
            destAnim = animNumber_t::LEGS_S3_LUP1 + (destAnim - animNumber_t::LEGS_LEFTUP1);
            break;
        case animNumber_t::BOTH_STAND4:
        case animNumber_t::LEGS_S4_LUP1:
        case animNumber_t::LEGS_S4_LUP2:
        case animNumber_t::LEGS_S4_LUP3:
        case animNumber_t::LEGS_S4_LUP4:
        case animNumber_t::LEGS_S4_LUP5:
        case animNumber_t::LEGS_S4_RUP1:
        case animNumber_t::LEGS_S4_RUP2:
        case animNumber_t::LEGS_S4_RUP3:
        case animNumber_t::LEGS_S4_RUP4:
        case animNumber_t::LEGS_S4_RUP5:
            destAnim = animNumber_t::LEGS_S4_LUP1 + (destAnim - animNumber_t::LEGS_LEFTUP1);
            break;
        case animNumber_t::BOTH_STAND5:
        case animNumber_t::LEGS_S5_LUP1:
        case animNumber_t::LEGS_S5_LUP2:
        case animNumber_t::LEGS_S5_LUP3:
        case animNumber_t::LEGS_S5_LUP4:
        case animNumber_t::LEGS_S5_LUP5:
        case animNumber_t::LEGS_S5_RUP1:
        case animNumber_t::LEGS_S5_RUP2:
        case animNumber_t::LEGS_S5_RUP3:
        case animNumber_t::LEGS_S5_RUP4:
        case animNumber_t::LEGS_S5_RUP5:
            destAnim = animNumber_t::LEGS_S5_LUP1 + (destAnim - animNumber_t::LEGS_LEFTUP1);
            break;
        case animNumber_t::BOTH_SABERDUAL_STANCE:
        case animNumber_t::LEGS_S6_LUP1:
        case animNumber_t::LEGS_S6_LUP2:
        case animNumber_t::LEGS_S6_LUP3:
        case animNumber_t::LEGS_S6_LUP4:
        case animNumber_t::LEGS_S6_LUP5:
        case animNumber_t::LEGS_S6_RUP1:
        case animNumber_t::LEGS_S6_RUP2:
        case animNumber_t::LEGS_S6_RUP3:
        case animNumber_t::LEGS_S6_RUP4:
        case animNumber_t::LEGS_S6_RUP5:
            destAnim = animNumber_t::LEGS_S6_LUP1 + (destAnim - animNumber_t::LEGS_LEFTUP1);
            break;
        case animNumber_t::BOTH_SABERSTAFF_STANCE:
        case animNumber_t::LEGS_S7_LUP1:
        case animNumber_t::LEGS_S7_LUP2:
        case animNumber_t::LEGS_S7_LUP3:
        case animNumber_t::LEGS_S7_LUP4:
        case animNumber_t::LEGS_S7_LUP5:
        case animNumber_t::LEGS_S7_RUP1:
        case animNumber_t::LEGS_S7_RUP2:
        case animNumber_t::LEGS_S7_RUP3:
        case animNumber_t::LEGS_S7_RUP4:
        case animNumber_t::LEGS_S7_RUP5:
            destAnim = animNumber_t::LEGS_S7_LUP1 + (destAnim - animNumber_t::LEGS_LEFTUP1);
            break;
        case animNumber_t::BOTH_STAND6:
        default:
            return false;
            break;
        }
    }
    // step 5: based on the chosen interval and the current legsAnim, pick the correct anim
    // step 6: increment/decrement to the dest anim, not instant
    if ((legsAnim >= animNumber_t::LEGS_LEFTUP1 && legsAnim <= animNumber_t::LEGS_LEFTUP5) ||
        (legsAnim >= animNumber_t::LEGS_S1_LUP1 && legsAnim <= animNumber_t::LEGS_S1_LUP5) ||
        (legsAnim >= animNumber_t::LEGS_S3_LUP1 && legsAnim <= animNumber_t::LEGS_S3_LUP5) ||
        (legsAnim >= animNumber_t::LEGS_S4_LUP1 && legsAnim <= animNumber_t::LEGS_S4_LUP5) ||
        (legsAnim >= animNumber_t::LEGS_S5_LUP1 && legsAnim <= animNumber_t::LEGS_S5_LUP5) ||
        (legsAnim >= animNumber_t::LEGS_S6_LUP1 && legsAnim <= animNumber_t::LEGS_S6_LUP5) ||
        (legsAnim >= animNumber_t::LEGS_S7_LUP1 && legsAnim <= animNumber_t::LEGS_S7_LUP5)) { // already in left-side up
        if (destAnim > legsAnim && pm->gent->client->slopeRecalcTime < level.time) {
            legsAnim++;
            pm->gent->client->slopeRecalcTime = level.time + SLOPE_RECALC_INT;
        }
        else if (destAnim < legsAnim && pm->gent->client->slopeRecalcTime < level.time) {
            legsAnim--;
            pm->gent->client->slopeRecalcTime = level.time + SLOPE_RECALC_INT;
        }
        else {
            destAnim = legsAnim;
        }
    }
    else if ((legsAnim >= animNumber_t::LEGS_RIGHTUP1 && legsAnim <= animNumber_t::LEGS_RIGHTUP5) ||
             (legsAnim >= animNumber_t::LEGS_S1_RUP1 && legsAnim <= animNumber_t::LEGS_S1_RUP5) ||
             (legsAnim >= animNumber_t::LEGS_S3_RUP1 && legsAnim <= animNumber_t::LEGS_S3_RUP5) ||
             (legsAnim >= animNumber_t::LEGS_S4_RUP1 && legsAnim <= animNumber_t::LEGS_S4_RUP5) ||
             (legsAnim >= animNumber_t::LEGS_S5_RUP1 && legsAnim <= animNumber_t::LEGS_S5_RUP5) ||
             (legsAnim >= animNumber_t::LEGS_S6_RUP1 && legsAnim <= animNumber_t::LEGS_S6_RUP5) ||
             (legsAnim >= animNumber_t::LEGS_S7_RUP1 && legsAnim <= animNumber_t::LEGS_S7_RUP5)) { // already in right-side up
        if (destAnim > legsAnim && pm->gent->client->slopeRecalcTime < level.time) {
            legsAnim++;
            pm->gent->client->slopeRecalcTime = level.time + SLOPE_RECALC_INT;
        }
        else if (destAnim < legsAnim && pm->gent->client->slopeRecalcTime < level.time) {
            legsAnim--;
            pm->gent->client->slopeRecalcTime = level.time + SLOPE_RECALC_INT;
        }
        else {
            destAnim = legsAnim;
        }
    }
    else { // in a stand of some sort?
        if (pm->gent->client->NPC_class == class_t::CLASS_ATST) {
            if (legsAnim == animNumber_t::BOTH_STAND1 || legsAnim == animNumber_t::BOTH_STAND2 || legsAnim == animNumber_t::BOTH_CROUCH1IDLE) {
                if (destAnim >= animNumber_t::LEGS_LEFTUP1 && destAnim <= animNumber_t::LEGS_LEFTUP5) { // going into left side up
                    destAnim = animNumber_t::LEGS_LEFTUP1;
                    pm->gent->client->slopeRecalcTime = level.time + SLOPE_RECALC_INT;
                }
                else if (destAnim >= animNumber_t::LEGS_RIGHTUP1 && destAnim <= animNumber_t::LEGS_RIGHTUP5) { // going into right side up
                    destAnim = animNumber_t::LEGS_RIGHTUP1;
                    pm->gent->client->slopeRecalcTime = level.time + SLOPE_RECALC_INT;
                }
                else { // will never get here
                    return false;
                }
            }
        }
        else {
            switch (legsAnim) {
            case animNumber_t::BOTH_STAND1:
                if (destAnim >= animNumber_t::LEGS_S1_LUP1 && destAnim <= animNumber_t::LEGS_S1_LUP5) { // going into left side up
                    destAnim = animNumber_t::LEGS_S1_LUP1;
                    pm->gent->client->slopeRecalcTime = level.time + SLOPE_RECALC_INT;
                }
                else if (destAnim >= animNumber_t::LEGS_S1_RUP1 && destAnim <= animNumber_t::LEGS_S1_RUP5) { // going into right side up
                    destAnim = animNumber_t::LEGS_S1_RUP1;
                    pm->gent->client->slopeRecalcTime = level.time + SLOPE_RECALC_INT;
                }
                else { // will never get here
                    return false;
                }
                break;
            case animNumber_t::BOTH_STAND2:
            case animNumber_t::BOTH_SABERFAST_STANCE:
            case animNumber_t::BOTH_SABERSLOW_STANCE:
            case animNumber_t::BOTH_CROUCH1IDLE:
                if (destAnim >= animNumber_t::LEGS_LEFTUP1 && destAnim <= animNumber_t::LEGS_LEFTUP5) { // going into left side up
                    destAnim = animNumber_t::LEGS_LEFTUP1;
                    pm->gent->client->slopeRecalcTime = level.time + SLOPE_RECALC_INT;
                }
                else if (destAnim >= animNumber_t::LEGS_RIGHTUP1 && destAnim <= animNumber_t::LEGS_RIGHTUP5) { // going into right side up
                    destAnim = animNumber_t::LEGS_RIGHTUP1;
                    pm->gent->client->slopeRecalcTime = level.time + SLOPE_RECALC_INT;
                }
                else { // will never get here
                    return false;
                }
                break;
            case animNumber_t::BOTH_STAND3:
                if (destAnim >= animNumber_t::LEGS_S3_LUP1 && destAnim <= animNumber_t::LEGS_S3_LUP5) { // going into left side up
                    destAnim = animNumber_t::LEGS_S3_LUP1;
                    pm->gent->client->slopeRecalcTime = level.time + SLOPE_RECALC_INT;
                }
                else if (destAnim >= animNumber_t::LEGS_S3_RUP1 && destAnim <= animNumber_t::LEGS_S3_RUP5) { // going into right side up
                    destAnim = animNumber_t::LEGS_S3_RUP1;
                    pm->gent->client->slopeRecalcTime = level.time + SLOPE_RECALC_INT;
                }
                else { // will never get here
                    return false;
                }
                break;
            case animNumber_t::BOTH_STAND4:
                if (destAnim >= animNumber_t::LEGS_S4_LUP1 && destAnim <= animNumber_t::LEGS_S4_LUP5) { // going into left side up
                    destAnim = animNumber_t::LEGS_S4_LUP1;
                    pm->gent->client->slopeRecalcTime = level.time + SLOPE_RECALC_INT;
                }
                else if (destAnim >= animNumber_t::LEGS_S4_RUP1 && destAnim <= animNumber_t::LEGS_S4_RUP5) { // going into right side up
                    destAnim = animNumber_t::LEGS_S4_RUP1;
                    pm->gent->client->slopeRecalcTime = level.time + SLOPE_RECALC_INT;
                }
                else { // will never get here
                    return false;
                }
                break;
            case animNumber_t::BOTH_STAND5:
                if (destAnim >= animNumber_t::LEGS_S5_LUP1 && destAnim <= animNumber_t::LEGS_S5_LUP5) { // going into left side up
                    destAnim = animNumber_t::LEGS_S5_LUP1;
                    pm->gent->client->slopeRecalcTime = level.time + SLOPE_RECALC_INT;
                }
                else if (destAnim >= animNumber_t::LEGS_S5_RUP1 && destAnim <= animNumber_t::LEGS_S5_RUP5) { // going into right side up
                    destAnim = animNumber_t::LEGS_S5_RUP1;
                    pm->gent->client->slopeRecalcTime = level.time + SLOPE_RECALC_INT;
                }
                else { // will never get here
                    return false;
                }
                break;
            case animNumber_t::BOTH_SABERDUAL_STANCE:
                if (destAnim >= animNumber_t::LEGS_S6_LUP1 && destAnim <= animNumber_t::LEGS_S6_LUP5) { // going into left side up
                    destAnim = animNumber_t::LEGS_S6_LUP1;
                    pm->gent->client->slopeRecalcTime = level.time + SLOPE_RECALC_INT;
                }
                else if (destAnim >= animNumber_t::LEGS_S6_RUP1 && destAnim <= animNumber_t::LEGS_S6_RUP5) { // going into right side up
                    destAnim = animNumber_t::LEGS_S6_RUP1;
                    pm->gent->client->slopeRecalcTime = level.time + SLOPE_RECALC_INT;
                }
                else { // will never get here
                    return false;
                }
                break;
            case animNumber_t::BOTH_SABERSTAFF_STANCE:
                if (destAnim >= animNumber_t::LEGS_S7_LUP1 && destAnim <= animNumber_t::LEGS_S7_LUP5) { // going into left side up
                    destAnim = animNumber_t::LEGS_S7_LUP1;
                    pm->gent->client->slopeRecalcTime = level.time + SLOPE_RECALC_INT;
                }
                else if (destAnim >= animNumber_t::LEGS_S7_RUP1 && destAnim <= animNumber_t::LEGS_S7_RUP5) { // going into right side up
                    destAnim = animNumber_t::LEGS_S7_RUP1;
                    pm->gent->client->slopeRecalcTime = level.time + SLOPE_RECALC_INT;
                }
                else { // will never get here
                    return false;
                }
                break;
            case animNumber_t::BOTH_STAND6:
            default:
                return false;
                break;
            }
        }
    }
    // step 7: set the anim
    PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, destAnim, setAnimFlags_t::SETANIM_FLAG_NORMAL);

    return true;
}

void PM_JetPackAnim(void)
{
    if (!PM_ForceJumpingAnim(pm->ps->legsAnim)) // haven't started forcejump yet
    {
        vec3_t facingFwd, facingRight, facingAngles = {0, pm->ps->viewangles[YAW], 0};
        animNumber_t anim = animNumber_t::BOTH_FORCEJUMP1;
        AngleVectors(facingAngles, facingFwd, facingRight, nullptr);
        float dotR = DotProduct(facingRight, pm->ps->velocity);
        float dotF = DotProduct(facingFwd, pm->ps->velocity);
        if (Q_fabsf(dotR) > Q_fabsf(dotF) * 1.5) {
            if (dotR > 150) {
                anim = animNumber_t::BOTH_FORCEJUMPRIGHT1;
            }
            else if (dotR < -150) {
                anim = animNumber_t::BOTH_FORCEJUMPLEFT1;
            }
        }
        else {
            if (dotF > 150) {
                anim = animNumber_t::BOTH_FORCEJUMP1;
            }
            else if (dotF < -150) {
                anim = animNumber_t::BOTH_FORCEJUMPBACK1;
            }
        }
        setAnimParts_t parts = setAnimParts_t::SETANIM_BOTH;
        if (pm->ps->weaponTime) { // FIXME: really only care if we're in a saber attack anim...
            parts = setAnimParts_t::SETANIM_LEGS;
        }

        PM_SetAnim(pm, parts, anim, setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD);
    }
    /*
    else
    {
        if ( !pm->ps->legsAnimTimer )
        {//not in the middle of a legsAnim
            animNumber_t anim = pm->ps->legsAnim;
            std::optional<animNumber_t> newAnim;
            switch ( anim )
            {
            case animNumber_t::BOTH_FORCEJUMP1:
                newAnim = animNumber_t::BOTH_FORCELAND1;//BOTH_FORCEINAIR1;
                break;
            case animNumber_t::BOTH_FORCEJUMPBACK1:
                newAnim = animNumber_t::BOTH_FORCELANDBACK1;//BOTH_FORCEINAIRBACK1;
                break;
            case animNumber_t::BOTH_FORCEJUMPLEFT1:
                newAnim = animNumber_t::BOTH_FORCELANDLEFT1;//BOTH_FORCEINAIRLEFT1;
                break;
            case animNumber_t::BOTH_FORCEJUMPRIGHT1:
                newAnim = animNumber_t::BOTH_FORCELANDRIGHT1;//BOTH_FORCEINAIRRIGHT1;
                break;
            default:
                break;
            }
            if ( newAnim )
            {
                setAnimParts_t parts = setAnimParts_t::SETANIM_BOTH;
                if ( pm->ps->weaponTime )
                {//FIXME: really only care if we're in a saber attack anim...
                    parts = setAnimParts_t::SETANIM_LEGS;
                }

                PM_SetAnim( pm, parts, *newAnim, setAnimFlags_t::SETANIM_FLAG_OVERRIDE|setAnimFlags_t::SETANIM_FLAG_HOLD );
            }
        }
    }
    */
}
void PM_SwimFloatAnim(void)
{
    animNumber_t legsAnim = pm->ps->legsAnim;
    // FIXME: no start or stop anims
    if (pm->cmd.forwardmove || pm->cmd.rightmove || pm->cmd.upmove) {
        PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_SWIMFORWARD, setAnimFlags_t::SETANIM_FLAG_NORMAL);
    }
    else {                                                // stopping
        if (legsAnim == animNumber_t::BOTH_SWIMFORWARD) { // I was swimming
            if (!pm->ps->legsAnimTimer) {
                PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_SWIM_IDLE1, setAnimFlags_t::SETANIM_FLAG_NORMAL);
            }
        }
        else {                                                                              // idle
            if (!Any(pm->ps->pm_flags & pmoveFlags_t::PMF_DUCKED) && pm->cmd.upmove >= 0) { // not crouching
                PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_SWIM_IDLE1, setAnimFlags_t::SETANIM_FLAG_NORMAL);
            }
        }
    }
}

/*
===============
PM_Footsteps
===============
*/
static void PM_Footsteps(void)
{
    float bobmove;
    int old;
    animNumber_t oldAnim;
    bool footstep = false;
    bool validNPC = false;
    bool flipping = false;
    setAnimFlags_t setAnimFlags = setAnimFlags_t::SETANIM_FLAG_NORMAL;

    if (pm->gent == nullptr || pm->gent->client == nullptr)
        return;

    if (Any(pm->ps->eFlags & entityFlags_t::EF_HELD_BY_WAMPA)) {
        PM_SetAnim(pm, setAnimParts_t::SETANIM_BOTH, animNumber_t::BOTH_HANG_IDLE, setAnimFlags_t::SETANIM_FLAG_NORMAL);
        if (pm->ps->legsAnim == animNumber_t::BOTH_HANG_IDLE) {
            if (pm->ps->torsoAnimTimer < 100) {
                pm->ps->torsoAnimTimer = 100;
            }
            if (pm->ps->legsAnimTimer < 100) {
                pm->ps->legsAnimTimer = 100;
            }
        }
        return;
    }

    if (PM_SpinningSaberAnim(pm->ps->legsAnim) && pm->ps->legsAnimTimer) { // spinning
        return;
    }
    if (PM_InKnockDown(pm->ps) || PM_InRoll(pm->ps)) { // in knockdown
        return;
    }
    if (Any(pm->ps->eFlags & entityFlags_t::EF_FORCE_DRAINED)) { // being drained
        // PM_SetAnim( pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_HUGGEE1, setAnimFlags_t::SETANIM_FLAG_OVERRIDE|setAnimFlags_t::SETANIM_FLAG_HOLD );
        return;
    }
    if ((pm->ps->forcePowersActive & Bit(forcePowers_t::FP_DRAIN)) && pm->ps->forceDrainEntityNum < ENTITYNUM_WORLD) { // draining
        // PM_SetAnim( pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_HUGGER1, setAnimFlags_t::SETANIM_FLAG_OVERRIDE|setAnimFlags_t::SETANIM_FLAG_HOLD );
        return;
    }
    else if (pm->gent->NPC && Any(pm->gent->NPC->aiFlags & npcAiFlags_t::NPCAI_KNEEL)) { // kneeling
        return;
    }

    if (pm->gent->NPC != nullptr) {
        validNPC = true;
    }

    pm->gent->client->renderInfo.legsFpsMod = 1.0f;
    // PM_ResetAnkleAngles();

    //
    // calculate speed and cycle to be used for
    // all cyclic walking effects
    //
    pm->xyspeed = Q_sqrtf(pm->ps->velocity[0] * pm->ps->velocity[0] + pm->ps->velocity[1] * pm->ps->velocity[1]);

    if (pm->ps->legsAnim == animNumber_t::BOTH_FLIP_F || pm->ps->legsAnim == animNumber_t::BOTH_FLIP_B || pm->ps->legsAnim == animNumber_t::BOTH_FLIP_L ||
        pm->ps->legsAnim == animNumber_t::BOTH_FLIP_R || pm->ps->legsAnim == animNumber_t::BOTH_ALORA_FLIP_1 ||
        pm->ps->legsAnim == animNumber_t::BOTH_ALORA_FLIP_2 || pm->ps->legsAnim == animNumber_t::BOTH_ALORA_FLIP_3) {
        flipping = true;
    }

    if (pm->ps->groundEntityNum == ENTITYNUM_NONE || Any(pm->watertype & contentsFlags_t::CONTENTS_LADDER) ||
        pm->ps->waterHeightLevel >= waterHeightLevel_t::WHL_TORSO) { // in air or submerged in water or in ladder
        // airborne leaves position in cycle intact, but doesn't advance
        if (pm->waterlevel > 0) {
            if (Any(pm->watertype & contentsFlags_t::CONTENTS_LADDER)) { // FIXME: check for watertype, save waterlevel for whether to play
                // the get off ladder transition anim!
                if (pm->ps->velocity[2]) { // going up or down it
                    animNumber_t anim;
                    if (pm->ps->velocity[2] > 0) {
                        anim = animNumber_t::BOTH_LADDER_UP1;
                    }
                    else {
                        anim = animNumber_t::BOTH_LADDER_DWN1;
                    }
                    PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, anim, setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD);
                    if (pm->waterlevel >= 2) // arms on ladder
                    {
                        PM_SetAnim(pm, setAnimParts_t::SETANIM_TORSO, anim, setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD);
                    }
                    if (Q_fabsf(pm->ps->velocity[2]) > 5) {
                        bobmove = 0.005 * Q_fabsf(pm->ps->velocity[2]); // climbing bobs slow
                        if (bobmove > 0.3)
                            bobmove = 0.3F;
                        goto DoFootSteps;
                    }
                }
                else {
                    PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_LADDER_IDLE,
                               setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD | setAnimFlags_t::SETANIM_FLAG_RESTART);
                    pm->ps->legsAnimTimer += 300;
                    if (pm->waterlevel >= 2) // arms on ladder
                    {
                        PM_SetAnim(pm, setAnimParts_t::SETANIM_TORSO, animNumber_t::BOTH_LADDER_IDLE,
                                   setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD | setAnimFlags_t::SETANIM_FLAG_RESTART);
                        pm->ps->torsoAnimTimer += 300;
                    }
                }
                return;
            }
            else if (pm->ps->waterHeightLevel >= waterHeightLevel_t::WHL_TORSO &&
                     ((pm->ps->clientNum < MAX_CLIENTS || PM_ControlledByPlayer()) || pm->ps->weapon == weapon_t::WP_SABER ||
                      pm->ps->weapon == weapon_t::WP_NONE || pm->ps->weapon == weapon_t::WP_MELEE)) // pm->waterlevel > 1 )	//in deep water
            {
                if (!PM_ForceJumpingUp(pm->gent)) {
                    if (pm->ps->groundEntityNum != ENTITYNUM_NONE && Any(pm->ps->pm_flags & pmoveFlags_t::PMF_DUCKED)) {
                        if (!flipping) { // you can crouch under water if feet are on ground
                            if (pm->cmd.forwardmove || pm->cmd.rightmove) {
                                if (Any(pm->ps->pm_flags & pmoveFlags_t::PMF_BACKWARDS_RUN)) {
                                    PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_CROUCH1WALKBACK, setAnimFlags);
                                }
                                else {
                                    PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_CROUCH1WALK, setAnimFlags);
                                }
                            }
                            else {
                                PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_CROUCH1, setAnimFlags_t::SETANIM_FLAG_NORMAL);
                            }
                            return;
                        }
                    }
                    PM_SwimFloatAnim();
                    if (pm->ps->legsAnim != animNumber_t::BOTH_SWIM_IDLE1) { // moving
                        old = pm->ps->bobCycle;
                        bobmove = 0.15f; // swim is a slow cycle
                        pm->ps->bobCycle = (int)(old + bobmove * pml.msec) & 255;

                        // if we just crossed a cycle boundary, play an apropriate footstep event
                        if (((old + 64) ^ (pm->ps->bobCycle + 64)) & 128) {
                            PM_AddEvent(entity_event_t::EV_SWIM);
                        }
                    }
                }
                return;
            }
            else { // hmm, in water, but not high enough to swim
                // fall through to walk/run/stand
                if (pm->ps->groundEntityNum == ENTITYNUM_NONE) { // unless in the air
                    // NOTE: this is a dupe of the code just below... for when you are not in the water at all
                    if (Any(pm->ps->pm_flags & pmoveFlags_t::PMF_DUCKED)) {
                        if (!flipping) {
                            PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_CROUCH1, setAnimFlags_t::SETANIM_FLAG_NORMAL);
                        }
                    }
                    else if (pm->ps->gravity <= 0) // FIXME: or just less than normal?
                    {
                        if (pm->gent && pm->gent->client &&
                            (pm->gent->client->NPC_class == class_t::CLASS_BOBAFETT || pm->gent->client->NPC_class == class_t::CLASS_ROCKETTROOPER) &&
                            pm->gent->client->moveType == movetype_t::MT_FLYSWIM) { // flying around with jetpack
                            // do something else?
                            PM_JetPackAnim();
                        }
                        else {
                            PM_SwimFloatAnim();
                        }
                    }
                    return;
                }
            }
        }
        else {
            if (Any(pm->ps->pm_flags & pmoveFlags_t::PMF_DUCKED)) {
                if (!flipping) {
                    PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_CROUCH1, setAnimFlags_t::SETANIM_FLAG_NORMAL);
                }
            }
            else if (pm->ps->gravity <= 0) // FIXME: or just less than normal?
            {
                if (pm->gent && pm->gent->client &&
                    (pm->gent->client->NPC_class == class_t::CLASS_BOBAFETT || pm->gent->client->NPC_class == class_t::CLASS_ROCKETTROOPER) &&
                    pm->gent->client->moveType == movetype_t::MT_FLYSWIM) { // flying around with jetpack
                    // do something else?
                    PM_JetPackAnim();
                }
                else {
                    PM_SwimFloatAnim();
                }
            }
            return;
        }
    }

    if (PM_SwimmingAnim(pm->ps->legsAnim) && pm->waterlevel < 2) { // legs are in swim anim, and not swimming, be sure to override it
        setAnimFlags |= setAnimFlags_t::SETANIM_FLAG_OVERRIDE;
    }

    // if not trying to move
    if (!pm->cmd.forwardmove && !pm->cmd.rightmove) {
        if (pm->gent && pm->gent->client && pm->gent->client->NPC_class == class_t::CLASS_ATST) {
            if (!PM_AdjustStandAnimForSlope()) {
                PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_STAND1, setAnimFlags_t::SETANIM_FLAG_NORMAL);
            }
        }
        else if (Any(pm->ps->pm_flags & pmoveFlags_t::PMF_DUCKED)) {
            if (!PM_InOnGroundAnim(pm->ps)) {
                if (!PM_AdjustStandAnimForSlope()) {
                    PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_CROUCH1, setAnimFlags_t::SETANIM_FLAG_NORMAL);
                }
            }
        }
        else {
            if (pm->ps->legsAnimTimer && PM_LandingAnim(pm->ps->legsAnim)) { // still in a landing anim, let it play
                return;
            }
            if (pm->ps->legsAnimTimer && (pm->ps->legsAnim == animNumber_t::BOTH_THERMAL_READY || pm->ps->legsAnim == animNumber_t::BOTH_THERMAL_THROW ||
                                          pm->ps->legsAnim == animNumber_t::BOTH_ATTACK10)) { // still in a thermal anim, let it play
                return;
            }
            bool saberInAir = true;
            if (pm->ps->saberInFlight) { // guiding saber
                if (PM_SaberInBrokenParry(pm->ps->saberMove) || pm->ps->saberBlocked == saberBlockedType_t::BLOCKED_PARRY_BROKEN ||
                    PM_DodgeAnim(pm->ps->torsoAnim)) { // we're stuck in a broken parry
                    saberInAir = false;
                }
                if (pm->ps->saberEntityNum < ENTITYNUM_NONE && pm->ps->saberEntityNum > 0)            // player is 0
                {                                                                                     //
                    if (g_entities[pm->ps->saberEntityNum].s.pos.trType == trType_t::TR_STATIONARY) { // fell to the ground and we're not trying to pull it back
                        saberInAir = false;
                    }
                }
            }
            if (pm->gent && pm->gent->client &&
                pm->gent->client->NPC_class ==
                    class_t::CLASS_GALAKMECH) { // NOTE: stand1 is with the helmet retracted, stand1to2 is the helmet going into place
                PM_SetAnim(pm, setAnimParts_t::SETANIM_BOTH, animNumber_t::BOTH_STAND2, setAnimFlags_t::SETANIM_FLAG_NORMAL);
            }
            else if (pm->ps->weapon == weapon_t::WP_SABER && pm->ps->saberInFlight && saberInAir && (!pm->ps->dualSabers || !pm->ps->saber[1].Active())) {
                if (!PM_AdjustStandAnimForSlope()) {
                    if (pm->ps->legsAnim != animNumber_t::BOTH_LOSE_SABER || !pm->ps->legsAnimTimer) {
                        PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_SABERPULL, setAnimFlags_t::SETANIM_FLAG_NORMAL);
                    }
                }
            }
            else if ((pm->ps->weapon == weapon_t::WP_SABER && pm->ps->SaberLength() > 0 && !pm->ps->saberInFlight &&
                      !PM_SaberDrawPutawayAnim(pm->ps->legsAnim))) {
                if (!PM_AdjustStandAnimForSlope()) {
                    animNumber_t legsAnim;
                    if ((pm->ps->torsoAnim == animNumber_t::BOTH_SPINATTACK6 || pm->ps->torsoAnim == animNumber_t::BOTH_SPINATTACK7 ||
                         PM_SaberInAttack(pm->ps->saberMove) || PM_SaberInTransitionAny(pm->ps->saberMove)) &&
                        pm->ps->legsAnim != animNumber_t::BOTH_FORCELONGLEAP_LAND &&
                        (pm->ps->groundEntityNum == ENTITYNUM_NONE                                            // in air
                         || (!PM_JumpingAnim(pm->ps->torsoAnim) && !PM_InAirKickingAnim(pm->ps->torsoAnim)))) // OR: on ground and torso not in a jump anim
                    {
                        legsAnim = pm->ps->torsoAnim;
                    }
                    else {
                        switch (pm->ps->saberAnimLevel) {
                        case saber_styles_t::SS_FAST:
                        case saber_styles_t::SS_TAVION:
                            legsAnim = animNumber_t::BOTH_SABERFAST_STANCE;
                            break;
                        case saber_styles_t::SS_STRONG:
                            legsAnim = animNumber_t::BOTH_SABERSLOW_STANCE;
                            break;
                        case saber_styles_t::SS_DUAL:
                            legsAnim = animNumber_t::BOTH_SABERDUAL_STANCE;
                            break;
                        case saber_styles_t::SS_STAFF:
                            legsAnim = animNumber_t::BOTH_SABERSTAFF_STANCE;
                            break;
                        case saber_styles_t::SS_NONE:
                        case saber_styles_t::SS_MEDIUM:
                        case saber_styles_t::SS_DESANN:
                        default:
                            legsAnim = animNumber_t::BOTH_STAND2;
                            break;
                        }
                    }
                    PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, legsAnim, setAnimFlags_t::SETANIM_FLAG_NORMAL);
                }
            }
            else if ((validNPC && pm->ps->weapon > weapon_t::WP_SABER && pm->ps->weapon < weapon_t::WP_DET_PACK)) // Being careful or carrying a 2-handed weapon
            {                                                                                                     // Squadmates use BOTH_STAND3
                oldAnim = pm->ps->legsAnim;
                if (oldAnim != animNumber_t::BOTH_GUARD_LOOKAROUND1 && oldAnim != animNumber_t::BOTH_GUARD_IDLE1 && oldAnim != animNumber_t::BOTH_STAND2TO4 &&
                    oldAnim != animNumber_t::BOTH_STAND4TO2 && oldAnim != animNumber_t::BOTH_STAND4) { // Don't auto-override the guard idles
                    if (!PM_AdjustStandAnimForSlope()) {
                        PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_STAND3, setAnimFlags_t::SETANIM_FLAG_NORMAL);
                        // if(oldAnim != animNumber_t::BOTH_STAND2 && pm->ps->legsAnim == animNumber_t::BOTH_STAND2)
                        //{
                        //	pm->ps->legsAnimTimer = 500;
                        // }
                    }
                }
            }
            else {
                if (!PM_AdjustStandAnimForSlope()) {
                    // FIXME: Do we need this here... The imps stand is 4, not 1...
                    if (pm->gent && pm->gent->client && pm->gent->client->NPC_class == class_t::CLASS_IMPERIAL) {
                        PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_STAND4, setAnimFlags_t::SETANIM_FLAG_NORMAL);
                    }
                    else if (pm->ps->weapon == weapon_t::WP_TUSKEN_STAFF) {
                        PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_STAND1, setAnimFlags_t::SETANIM_FLAG_NORMAL);
                    }
                    else {
                        if (pm->gent && pm->gent->client && pm->gent->client->NPC_class == class_t::CLASS_RANCOR) {
                            if (pm->gent->count) {
                                PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_STAND4, setAnimFlags_t::SETANIM_FLAG_NORMAL);
                            }
                            else if (pm->gent->enemy || pm->gent->wait) { // have an enemy or have had one since we spawned
                                PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_STAND2, setAnimFlags_t::SETANIM_FLAG_NORMAL);
                            }
                            else {
                                PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_STAND1, setAnimFlags_t::SETANIM_FLAG_NORMAL);
                            }
                        }
                        else if (pm->gent && pm->gent->client && pm->gent->client->NPC_class == class_t::CLASS_WAMPA) {
                            if (pm->gent->count) { // holding a victim
                                PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_HOLD_IDLE /*animNumber_t::BOTH_STAND2*/,
                                           setAnimFlags_t::SETANIM_FLAG_NORMAL);
                            }
                            else { // not holding a victim
                                PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_STAND1, setAnimFlags_t::SETANIM_FLAG_NORMAL);
                            }
                        }
                        else {
                            PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_STAND1, setAnimFlags_t::SETANIM_FLAG_NORMAL);
                        }
                    }
                }
            }
        }
        return;
    }

    // maybe call this every frame, even when moving?
    if (pm->gent && pm->gent->client && pm->gent->client->NPC_class == class_t::CLASS_ATST) {
        PM_FootSlopeTrace(nullptr, nullptr);
    }

    // trying to move laterally
    if (Any(pm->ps->eFlags & entityFlags_t::EF_IN_ATST) ||
        (pm->gent && pm->gent->client && pm->gent->client->NPC_class == class_t::CLASS_RANCOR)    // does this catch NPCs, too?
        || (pm->gent && pm->gent->client && pm->gent->client->NPC_class == class_t::CLASS_WAMPA)) // does this catch NPCs, too?
    { // atst, Rancor & Wampa, only override turn anims on legs (no torso)
        if (pm->ps->legsAnim == animNumber_t::BOTH_TURN_LEFT1 || pm->ps->legsAnim == animNumber_t::BOTH_TURN_RIGHT1) { // moving overrides turning
            setAnimFlags |= setAnimFlags_t::SETANIM_FLAG_OVERRIDE;
        }
    }
    else { // all other NPCs...
        if ((PM_InSaberAnim(pm->ps->legsAnim) && !PM_SpinningSaberAnim(pm->ps->legsAnim)) || PM_SaberStanceAnim(pm->ps->legsAnim) ||
            PM_SaberDrawPutawayAnim(pm->ps->legsAnim) || pm->ps->legsAnim == animNumber_t::BOTH_SPINATTACK6 // not a full-body spin, just spinning the saber
            || pm->ps->legsAnim == animNumber_t::BOTH_SPINATTACK7                                           // not a full-body spin, just spinning the saber
            || pm->ps->legsAnim == animNumber_t::BOTH_BUTTON_HOLD || pm->ps->legsAnim == animNumber_t::BOTH_BUTTON_RELEASE ||
            pm->ps->legsAnim == animNumber_t::BOTH_THERMAL_READY || pm->ps->legsAnim == animNumber_t::BOTH_THERMAL_THROW ||
            pm->ps->legsAnim == animNumber_t::BOTH_ATTACK10 || PM_LandingAnim(pm->ps->legsAnim) || PM_PainAnim(pm->ps->legsAnim) ||
            PM_ForceAnim(pm->ps->legsAnim)) { // legs are in a saber anim, and not spinning, be sure to override it
            setAnimFlags |= setAnimFlags_t::SETANIM_FLAG_OVERRIDE;
        }
    }

    if (Any(pm->ps->pm_flags & pmoveFlags_t::PMF_DUCKED)) {
        bobmove = 0.5;                 // ducked characters bob much faster
        if (!PM_InOnGroundAnim(pm->ps) // not on the ground
            && (!PM_InRollIgnoreTimer(pm->ps) ||
                (!pm->ps->legsAnimTimer && pm->cmd.upmove < 0))) // not in a roll (or you just finished one and you're still holding crouch)
        {
            bool rolled = false;
            if (PM_RunningAnim(pm->ps->legsAnim) || pm->ps->legsAnim == animNumber_t::BOTH_FORCEHEAL_START || PM_CanRollFromSoulCal(pm->ps)) { // roll!
                rolled = PM_TryRoll();
            }
            if (!rolled) {
                if (Any(pm->ps->pm_flags & pmoveFlags_t::PMF_BACKWARDS_RUN)) {
                    PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_CROUCH1WALKBACK, setAnimFlags);
                }
                else {
                    PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_CROUCH1WALK, setAnimFlags);
                }
                if (!Q_irand(0, 19)) { // 5% chance of making an alert
                    AddSoundEvent(pm->gent, pm->ps->origin, 16, alertEventLevel_e::AEL_MINOR, true, true);
                }
            }
            else { // rolling is a little noisy
                AddSoundEvent(pm->gent, pm->ps->origin, 128, alertEventLevel_e::AEL_MINOR, true, true);
            }
        }
        // ducked characters never play footsteps
    }
    else if (Any(pm->ps->pm_flags & pmoveFlags_t::PMF_BACKWARDS_RUN)) { // Moving backwards
        if (!Any(pm->cmd.buttons & buttonFlags_t::BUTTON_WALKING)) {    // running backwards
            bobmove = 0.4F;                                             // faster speeds bob faster
            if (pm->ps->weapon == weapon_t::WP_SABER && pm->ps->SaberActive()) {
                /*
                if ( pm->ps->saberAnimLevel == saber_styles_t::SS_STAFF )
                {
                    PM_SetAnim(pm,setAnimParts_t::SETANIM_LEGS,animNumber_t::BOTH_RUNBACK_STAFF,setAnimFlags);
                }
                else
                */
                {
                    PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_RUNBACK2, setAnimFlags);
                }
            }
            else if (pm->gent && pm->gent->client && pm->gent->client->NPC_class == class_t::CLASS_RANCOR) { // no run anim
                PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_WALKBACK1, setAnimFlags);
            }
            else {
                PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_RUNBACK1, setAnimFlags);
            }
            footstep = true;
        }
        else {              // walking backwards
            bobmove = 0.3F; // faster speeds bob faster
            if (pm->ps->weapon == weapon_t::WP_SABER && pm->ps->SaberActive()) {
                if (pm->ps->saberAnimLevel == saber_styles_t::SS_DUAL) {
                    PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_WALKBACK_DUAL, setAnimFlags);
                }
                else if (pm->ps->saberAnimLevel == saber_styles_t::SS_STAFF) {
                    PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_WALKBACK_STAFF, setAnimFlags);
                }
                else {
                    PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_WALKBACK2, setAnimFlags);
                }
            }
            else {
                PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_WALKBACK1, setAnimFlags);
            }
            if (!Q_irand(0, 9)) { // 10% chance of a small alert, mainly for the sand_creature
                AddSoundEvent(pm->gent, pm->ps->origin, 16, alertEventLevel_e::AEL_MINOR, true, true);
            }
        }
    }
    else {
        if (pm->gent && pm->gent->client && pm->gent->client->NPC_class == class_t::CLASS_GALAKMECH) {
            bobmove = 0.3F;                            // walking bobs slow
            if (pm->ps->weapon == weapon_t::WP_NONE) { // helmet retracted
                PM_SetAnim(pm, setAnimParts_t::SETANIM_BOTH, animNumber_t::BOTH_WALK1, setAnimFlags_t::SETANIM_FLAG_NORMAL);
            }
            else { // helmet in place
                PM_SetAnim(pm, setAnimParts_t::SETANIM_BOTH, animNumber_t::BOTH_WALK2, setAnimFlags_t::SETANIM_FLAG_NORMAL);
            }
            AddSoundEvent(pm->gent, pm->ps->origin, 128, alertEventLevel_e::AEL_SUSPICIOUS, true, true);
        }
        else {
            if (!Any(pm->cmd.buttons & buttonFlags_t::BUTTON_WALKING)) { // running
                bobmove = 0.4F;                                          // faster speeds bob faster
                if (pm->ps->weapon == weapon_t::WP_SABER && pm->ps->SaberActive()) {
                    if (pm->ps->saberAnimLevel == saber_styles_t::SS_DUAL) {
                        PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_RUN_DUAL, setAnimFlags);
                    }
                    else if (pm->ps->saberAnimLevel == saber_styles_t::SS_STAFF) {
                        PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_RUN_STAFF, setAnimFlags);
                    }
                    else {
                        PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_RUN2, setAnimFlags);
                    }
                }
                else {
                    if (pm->gent && pm->gent->client && pm->gent->client->NPC_class == class_t::CLASS_JAWA) {
                        // if ( pm->gent->enemy && (pm->ps->weapon == weapon_t::WP_NONE || pm->ps->weapon == weapon_t::WP_MELEE) )
                        {
                            PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_RUN4, setAnimFlags);
                        }
                        /*
                        else
                        {
                            PM_SetAnim(pm,setAnimParts_t::SETANIM_LEGS,animNumber_t::BOTH_RUN1,setAnimFlags);
                        }
                        */
                    }
                    else if (pm->gent && pm->gent->client && pm->gent->client->NPC_class == class_t::CLASS_ATST) {
                        if (pm->ps->legsAnim != animNumber_t::BOTH_RUN1) {
                            if (pm->ps->legsAnim !=
                                animNumber_t::BOTH_RUN1START) { // Hmm, he should really start slow and have to accelerate... also need to do this for stopping
                                PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_RUN1START, setAnimFlags | setAnimFlags_t::SETANIM_FLAG_HOLD);
                            }
                            else if (!pm->ps->legsAnimTimer) {
                                PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_RUN1, setAnimFlags);
                            }
                        }
                        else {
                            PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_RUN1, setAnimFlags);
                        }
                    }
                    else if (pm->gent && pm->gent->client && pm->gent->client->NPC_class == class_t::CLASS_WAMPA) {
                        if (pm->gent->NPC && pm->gent->NPC->stats.runSpeed == 300) { // full on run, on all fours
                            PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_RUN1, setAnimFlags_t::SETANIM_FLAG_NORMAL);
                        }
                        else { // regular, upright run
                            PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_RUN2, setAnimFlags_t::SETANIM_FLAG_NORMAL);
                        }
                    }
                    else if (pm->gent && pm->gent->client && pm->gent->client->NPC_class == class_t::CLASS_RANCOR) { // no run anim
                        PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_WALK1, setAnimFlags);
                    }
                    else {
                        PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_RUN1, setAnimFlags);
                    }
                }
                footstep = true;
            }
            else {              // walking forward
                bobmove = 0.3F; // walking bobs slow
                if (pm->ps->weapon == weapon_t::WP_SABER && pm->ps->SaberActive()) {
                    if (pm->ps->saberAnimLevel == saber_styles_t::SS_DUAL) {
                        PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_WALK_DUAL, setAnimFlags);
                    }
                    else if (pm->ps->saberAnimLevel == saber_styles_t::SS_STAFF) {
                        PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_WALK_STAFF, setAnimFlags);
                    }
                    else {
                        PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_WALK2, setAnimFlags);
                    }
                }
                else if (pm->gent && pm->gent->client && pm->gent->client->NPC_class == class_t::CLASS_WAMPA) {
                    if (pm->gent->health <= 50) { // hurt walk
                        PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_WALK2, setAnimFlags_t::SETANIM_FLAG_NORMAL);
                    }
                    else { // normal walk
                        PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_WALK1, setAnimFlags_t::SETANIM_FLAG_NORMAL);
                    }
                }
                else {
                    PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_WALK1, setAnimFlags);
                }
                // Enemy NPCs always make footsteps for the benefit of the player
                if (pm->gent && pm->gent->NPC && pm->gent->client && pm->gent->client->playerTeam != team_t::TEAM_PLAYER) {
                    footstep = true;
                }
                else if (!Q_irand(0, 9)) { // 10% chance of a small alert, mainly for the sand_creature
                    AddSoundEvent(pm->gent, pm->ps->origin, 16, alertEventLevel_e::AEL_MINOR, true, true);
                }
            }
        }
    }

    if (pm->gent != nullptr) {
        if (pm->gent->client->renderInfo.legsFpsMod > 2) {
            pm->gent->client->renderInfo.legsFpsMod = 2;
        }
        else if (pm->gent->client->renderInfo.legsFpsMod < 0.5) {
            pm->gent->client->renderInfo.legsFpsMod = 0.5;
        }
    }

DoFootSteps:

    // check for footstep / splash sounds
    old = pm->ps->bobCycle;
    pm->ps->bobCycle = (int)(old + bobmove * pml.msec) & 255;

    // if we just crossed a cycle boundary, play an apropriate footstep event
    if (((old + 64) ^ (pm->ps->bobCycle + 64)) & 128) {
        if (Any(pm->watertype & contentsFlags_t::CONTENTS_LADDER)) {
            if (!pm->noFootsteps) {
                if (pm->ps->groundEntityNum == ENTITYNUM_NONE) { // on ladder
                    PM_AddEvent(entity_event_t::EV_FOOTSTEP_METAL);
                }
                else {
                    // PM_AddEvent( PM_FootstepForSurface() );	//still on ground
                }
            }
            if (pm->gent && pm->gent->s.number == 0) {
                //					if ( pm->gent->client && pm->gent->client->playerTeam != TEAM_DISGUISE )
                {
                    AddSoundEvent(pm->gent, pm->ps->origin, 128, alertEventLevel_e::AEL_MINOR, true);
                }
            }
        }
        else if (pm->waterlevel == 0) {
            // on ground will only play sounds if running
            if (footstep) {
                if (!pm->noFootsteps) {
                    // PM_AddEvent( PM_FootstepForSurface() );
                }
                if (pm->gent && pm->gent->s.number == 0) {
                    vec3_t bottom;

                    VectorCopy(pm->ps->origin, bottom);
                    bottom[2] += pm->mins[2];
                    //					if ( pm->gent->client && pm->gent->client->playerTeam != TEAM_DISGUISE )
                    {
                        AddSoundEvent(pm->gent, bottom, 256, alertEventLevel_e::AEL_MINOR, true, true);
                    }
                }
            }
        }
        else if (pm->waterlevel == 1) {
            // splashing
            if (pm->ps->waterHeightLevel >= waterHeightLevel_t::WHL_KNEES) {
                PM_AddEvent(entity_event_t::EV_FOOTWADE);
            }
            else {
                PM_AddEvent(entity_event_t::EV_FOOTSPLASH);
            }
            if (pm->gent && pm->gent->s.number == 0) {
                vec3_t bottom;

                VectorCopy(pm->ps->origin, bottom);
                bottom[2] += pm->mins[2];
                //				if ( pm->gent->client && pm->gent->client->playerTeam != TEAM_DISGUISE )
                {
                    AddSoundEvent(pm->gent, pm->ps->origin, 384, alertEventLevel_e::AEL_SUSPICIOUS, false, true); // was bottom
                    AddSightEvent(pm->gent, pm->ps->origin, 512, alertEventLevel_e::AEL_MINOR);
                }
            }
        }
        else if (pm->waterlevel == 2) {
            // wading / swimming at surface
            /*
            if ( pm->ps->waterHeightLevel >= waterHeightLevel_t::WHL_TORSO )
            {
                PM_AddEvent( entity_event_t::EV_SWIM );
            }
            else
            */
            {
                PM_AddEvent(entity_event_t::EV_FOOTWADE);
            }
            if (pm->gent && pm->gent->s.number == 0) {
                //				if ( pm->gent->client && pm->gent->client->playerTeam != TEAM_DISGUISE )
                {
                    AddSoundEvent(pm->gent, pm->ps->origin, 256, alertEventLevel_e::AEL_MINOR, false, true);
                    AddSightEvent(pm->gent, pm->ps->origin, 512, alertEventLevel_e::AEL_SUSPICIOUS);
                }
            }
        }
        else { // or no sound when completely underwater...?
            PM_AddEvent(entity_event_t::EV_SWIM);
        }
    }
}

/*
==============
PM_WaterEvents

Generate sound events for entering and leaving water
==============
*/
static void PM_WaterEvents(void)
{ // FIXME?

    bool impact_splash = false;

    if (Any(pm->watertype & contentsFlags_t::CONTENTS_LADDER)) // fake water for ladder
    {
        return;
    }
    //
    // if just entered a water volume, play a sound
    //
    if (!pml.previous_waterlevel && pm->waterlevel) {
        if (Any(pm->watertype & contentsFlags_t::CONTENTS_LAVA)) {
            PM_AddEvent(entity_event_t::EV_LAVA_TOUCH);
        }
        else {
            PM_AddEvent(entity_event_t::EV_WATER_TOUCH);
        }
        if (pm->gent) {
            if (VectorLengthSquared(pm->ps->velocity) > 40000) {
                impact_splash = true;
            }

            if (pm->ps->clientNum < MAX_CLIENTS) {
                AddSoundEvent(pm->gent, pm->ps->origin, 384, alertEventLevel_e::AEL_SUSPICIOUS);
                AddSightEvent(pm->gent, pm->ps->origin, 512, alertEventLevel_e::AEL_SUSPICIOUS);
            }
        }
    }

    //
    // if just completely exited a water volume, play a sound
    //
    if (pml.previous_waterlevel && !pm->waterlevel) {
        if (Any(pm->watertype & contentsFlags_t::CONTENTS_LAVA)) {
            PM_AddEvent(entity_event_t::EV_LAVA_LEAVE);
        }
        else {
            PM_AddEvent(entity_event_t::EV_WATER_LEAVE);
        }
        if (pm->gent && VectorLengthSquared(pm->ps->velocity) > 40000) {
            impact_splash = true;
        }
        if (pm->gent && pm->ps->clientNum < MAX_CLIENTS) {
            AddSoundEvent(pm->gent, pm->ps->origin, 384, alertEventLevel_e::AEL_SUSPICIOUS);
            AddSightEvent(pm->gent, pm->ps->origin, 512, alertEventLevel_e::AEL_SUSPICIOUS);
        }
    }

    if (impact_splash) {
        // play the splash effect
        trace_t tr;
        vec3_t axis[3], angs, start, end;

        VectorSet(angs, 0, pm->gent->currentAngles[YAW], 0);
        AngleVectors(angs, axis[2], axis[1], axis[0]);

        VectorCopy(pm->ps->origin, start);
        VectorCopy(pm->ps->origin, end);

        // FIXME: set start and end better
        start[2] += 10;
        end[2] -= 40;

        gi.trace(&tr, start, vec3_origin, vec3_origin, end, pm->gent->s.number, MASK_WATER, EG2_Collision::G2_NOCOLLIDE);

        if (tr.fraction < 1.0f) {
            if (Any(tr.contents & contentsFlags_t::CONTENTS_LAVA)) {
                G_PlayEffect("env/lava_splash", tr.endpos, axis);
            }
            else if (Any(tr.contents & contentsFlags_t::CONTENTS_SLIME)) {
                G_PlayEffect("env/acid_splash", tr.endpos, axis);
            }
            else // must be water
            {
                G_PlayEffect("env/water_impact", tr.endpos, axis);
            }
        }
    }

    //
    // check for head just going under water
    //
    if (pml.previous_waterlevel != 3 && pm->waterlevel == 3) {
        if (Any(pm->watertype & contentsFlags_t::CONTENTS_LAVA)) {
            PM_AddEvent(entity_event_t::EV_LAVA_UNDER);
        }
        else {
            PM_AddEvent(entity_event_t::EV_WATER_UNDER);
        }

        if (pm->gent && pm->ps->clientNum < MAX_CLIENTS) {
            AddSoundEvent(pm->gent, pm->ps->origin, 256, alertEventLevel_e::AEL_MINOR);
            AddSightEvent(pm->gent, pm->ps->origin, 384, alertEventLevel_e::AEL_MINOR);
        }
    }

    //
    // check for head just coming out of water
    //
    if (pml.previous_waterlevel == 3 && pm->waterlevel != 3) {
        if (!pm->gent || !pm->gent->client || pm->gent->client->airOutTime < level.time + 2000) { // only do this if we were drowning or about to start drowning
            PM_AddEvent(entity_event_t::EV_WATER_CLEAR);
        }
        else {
            if (Any(pm->watertype & contentsFlags_t::CONTENTS_LAVA)) {
                PM_AddEvent(entity_event_t::EV_LAVA_LEAVE);
            }
            else {
                PM_AddEvent(entity_event_t::EV_WATER_LEAVE);
            }
        }
        if (pm->gent && pm->ps->clientNum < MAX_CLIENTS) {
            AddSoundEvent(pm->gent, pm->ps->origin, 256, alertEventLevel_e::AEL_MINOR);
            AddSightEvent(pm->gent, pm->ps->origin, 384, alertEventLevel_e::AEL_SUSPICIOUS);
        }
    }
}

/*
===============
PM_BeginWeaponChange
===============
*/
static void PM_BeginWeaponChange(weapon_t weapon)
{

    if (pm->gent && pm->gent->client && pm->gent->client->pers.enterTime >= level.time - 500) { // just entered map
        if (weapon == weapon_t::WP_NONE && pm->ps->weapon != weapon) {                          // don't switch to weapon none if just entered map
            return;
        }
    }

    if (weapon < weapon_t::WP_NONE || weapon >= weapon_t::WP_NUM_WEAPONS) {
        return;
    }

    if (!(pm->ps->stats[statIndex_t::STAT_WEAPONS] & Bit(weapon))) {
        return;
    }

    if (pm->ps->weaponstate == weaponstate_t::WEAPON_DROPPING) {
        return;
    }

    if (cg.time > 0) { // this way we don't get that annoying change weapon sound every time a map starts
        PM_AddEvent(entity_event_t::EV_CHANGE_WEAPON);
    }

    pm->ps->weaponstate = weaponstate_t::WEAPON_DROPPING;
    pm->ps->weaponTime += 200;
    if (!Any(pm->ps->eFlags & entityFlags_t::EF_HELD_BY_WAMPA) && !G_IsRidingVehicle(pm->gent)) {
        PM_SetAnim(pm, setAnimParts_t::SETANIM_TORSO, animNumber_t::TORSO_DROPWEAP1, setAnimFlags_t::SETANIM_FLAG_HOLD);
    }

    // turn of any kind of zooming when weapon switching....except the LA Goggles
    // eezstreet edit: also ignore if we change to WP_NONE..sorta hacky fix for binoculars using WP_SABER
    if (pm->ps->clientNum == 0 && cg.weaponSelect != weapon_t::WP_NONE) {
        if (cg.zoomMode > 0 && cg.zoomMode < 3) {
            cg.zoomMode = 0;
            cg.zoomTime = cg.time;
        }
    }

    if (pm->gent && pm->gent->client && (pm->gent->client->NPC_class == class_t::CLASS_ATST || pm->gent->client->NPC_class == class_t::CLASS_RANCOR)) {
        if (pm->ps->clientNum < MAX_CLIENTS) {
            gi.cvar_set("cg_thirdperson", "1");
        }
    }
    else if (weapon == weapon_t::WP_SABER) { // going to switch to lightsaber
    }
    else {
        if (pm->ps->weapon == weapon_t::WP_SABER) { // going to switch away from saber
            if (pm->gent) {
                G_SoundOnEnt(pm->gent, sound::SoundClass::Saber, sound::Slot::Weapon, "sound/weapons/saber/saberoffquick.wav");
            }
            if (!G_IsRidingVehicle(pm->gent)) {
                PM_SetSaberMove(saberMoveName_t::LS_PUTAWAY);
            }
        }
        // put this back in because saberActive isn't being set somewhere else anymore
        pm->ps->SaberDeactivate();
        pm->ps->SetSaberLength(0.0f);
    }
}

/*
===============
PM_FinishWeaponChange
===============
*/
static void PM_FinishWeaponChange(void)
{
    weapon_t weapon;
    bool trueSwitch = true;

    if (pm->gent && pm->gent->client && pm->gent->client->pers.enterTime >= level.time - 500) { // just entered map
        if (UC_Weapon(pm->cmd) == weapon_t::WP_NONE && pm->ps->weapon != UC_Weapon(pm->cmd)) {  // don't switch to weapon none if just entered map
            return;
        }
    }
    weapon = UC_Weapon(pm->cmd);
    if (weapon < weapon_t::WP_NONE || weapon >= weapon_t::WP_NUM_WEAPONS) {
        weapon = weapon_t::WP_NONE;
    }

    if (!(pm->ps->stats[statIndex_t::STAT_WEAPONS] & Bit(weapon))) {
        weapon = weapon_t::WP_NONE;
    }

    if (pm->ps->weapon == weapon) {
        trueSwitch = false;
    }
    // int oldWeap = pm->ps->weapon;
    pm->ps->weapon = weapon;
    pm->ps->weaponstate = weaponstate_t::WEAPON_RAISING;
    pm->ps->weaponTime += 250;

    if (pm->gent && pm->gent->client && pm->gent->client->NPC_class == class_t::CLASS_ATST) { // do nothing
    }
    else if (weapon == weapon_t::WP_SABER) { // turn on the lightsaber
        // FIXME: somehow sometimes I still end up with 2 weapons in hand... usually if I
        //		cycle weapons fast enough that I end up in 1st person lightsaber, then
        //		somehow throw the saber and switch to another weapon (all in 1st person),
        //		making my saber drop to the ground... when I switch back to the saber, it
        //		does not remove the current weapon model and then, when I pull the saber
        //		back to my hand, I have 2 weaponModels active...?
        if (pm->gent) { // remove gun if we had it.
            G_RemoveWeaponModels(pm->gent);
        }

        if (!pm->ps->saberInFlight || pm->ps->dualSabers) { // if it's not in flight or lying around, turn it on!
            // FIXME: AddSound/Sight Event
            // FIXME: don't do this if just loaded a game
            if (trueSwitch) {             // actually did switch weapons, turn it on
                if (PM_RidingVehicle()) { // only turn on the first saber's first blade...?
                    pm->ps->SaberBladeActivate(0, 0);
                }
                else {
                    pm->ps->SaberActivate();
                }
                pm->ps->SetSaberLength(0.0f);
            }

            if (pm->gent) {
                WP_SaberAddG2SaberModels(pm->gent);
            }
        }
        else { // FIXME: pull it back to us?
        }

        if (pm->gent) {
            WP_SaberInitBladeData(pm->gent);
            if ((pm->ps->clientNum < MAX_CLIENTS || PM_ControlledByPlayer())) {
                gi.cvar_set("cg_thirdperson", "1");
            }
        }
        if (trueSwitch) { // actually did switch weapons, play anim
            if (!G_IsRidingVehicle(pm->gent)) {
                PM_SetSaberMove(saberMoveName_t::LS_DRAW);
            }
        }
    }
    else { // switched away from saber
        if (pm->gent) {
            // remove the sabre if we had it.
            G_RemoveWeaponModels(pm->gent);
            if (weaponData[weapon].weaponMdl[0]) { // might be NONE, so check if it has a model
                G_CreateG2AttachedWeaponModel(pm->gent, weaponData[weapon].weaponMdl, pm->gent->handRBolt, 0);
            }
        }

        if (!Any(pm->ps->eFlags & entityFlags_t::EF_HELD_BY_WAMPA)) {
            if (pm->ps->weapon != weapon_t::WP_THERMAL && pm->ps->weapon != weapon_t::WP_TRIP_MINE && pm->ps->weapon != weapon_t::WP_DET_PACK &&
                !G_IsRidingVehicle(pm->gent)) {
                PM_SetAnim(pm, setAnimParts_t::SETANIM_TORSO, animNumber_t::TORSO_RAISEWEAP1, setAnimFlags_t::SETANIM_FLAG_HOLD);
            }
        }

        if (pm->ps->clientNum < MAX_CLIENTS && cg_gunAutoFirst.integer &&
            !PM_RidingVehicle()
            //			&& oldWeap == weapon_t::WP_SABER
            && weapon != weapon_t::WP_NONE) {
            gi.cvar_set("cg_thirdperson", "0");
        }
        pm->ps->saberMove = saberMoveName_t::LS_NONE;
        pm->ps->saberBlocking = saberBlockType_t::BLK_NO;
        pm->ps->saberBlocked = saberBlockedType_t::BLOCKED_NONE;
    }
}

std::optional<animNumber_t> PM_ReadyPoseForSaberAnimLevel(void)
{
    animNumber_t anim = animNumber_t::BOTH_STAND2;
    if (PM_RidingVehicle()) {
        return std::nullopt;
    }
    switch (pm->ps->saberAnimLevel) {
    case saber_styles_t::SS_DUAL:
        anim = animNumber_t::BOTH_SABERDUAL_STANCE;
        break;
    case saber_styles_t::SS_STAFF:
        anim = animNumber_t::BOTH_SABERSTAFF_STANCE;
        break;
    case saber_styles_t::SS_FAST:
    case saber_styles_t::SS_TAVION:
        anim = animNumber_t::BOTH_SABERFAST_STANCE;
        break;
    case saber_styles_t::SS_STRONG:
        anim = animNumber_t::BOTH_SABERSLOW_STANCE;
        break;
    case saber_styles_t::SS_NONE:
    case saber_styles_t::SS_MEDIUM:
    case saber_styles_t::SS_DESANN:
    default:
        anim = animNumber_t::BOTH_STAND2;
        break;
    }
    return anim;
}

bool PM_CanDoDualDoubleAttacks(void)
{
    if (Any(pm->ps->saber[0].saberFlags & saberFlags_t::SFL_NO_MIRROR_ATTACKS)) {
        return false;
    }
    if (pm->ps->dualSabers && Any(pm->ps->saber[1].saberFlags & saberFlags_t::SFL_NO_MIRROR_ATTACKS)) {
        return false;
    }
    // NOTE: assumes you're using SS_DUAL style and have both sabers on...
    if ((pm->ps->clientNum < MAX_CLIENTS || PM_ControlledByPlayer())) { // player
        return true;
    }
    if (pm->gent && pm->gent->NPC &&
        std::to_underlying(pm->gent->NPC->rank) >=
            Q_irand(std::to_underlying(rank_t::RANK_LT_COMM), std::to_underlying(rank_t::RANK_CAPTAIN) + 2)) { // high-rank NPC
        return true;
    }
    if (pm->gent && pm->gent->client && pm->gent->client->NPC_class == class_t::CLASS_ALORA) { // Alora
        return true;
    }
    return false;
}

void PM_SetJumped(float height, bool force)
{
    pm->ps->velocity[2] = height;
    pml.groundPlane = false;
    pml.walking = false;
    pm->ps->groundEntityNum = ENTITYNUM_NONE;
    pm->ps->pm_flags |= pmoveFlags_t::PMF_JUMP_HELD;
    pm->ps->pm_flags |= pmoveFlags_t::PMF_JUMPING;
    pm->cmd.upmove = 0;

    if (force) {
        pm->ps->jumpZStart = pm->ps->origin[2];
        pm->ps->pm_flags |= pmoveFlags_t::PMF_SLOW_MO_FALL;
        // start force jump
        pm->ps->forcePowersActive |= Bit(forcePowers_t::FP_LEVITATION);
        G_SoundOnEnt(pm->gent, sound::SoundClass::Force, sound::Slot::None, "sound/weapons/force/jump.wav");
    }
    else {
        PM_AddEvent(entity_event_t::EV_JUMP);
    }
}

void PM_SetSaberMove(saberMoveName_t newMove)
{
    setAnimFlags_t setflags;
    std::optional<animNumber_t> anim;
    setAnimParts_t parts = setAnimParts_t::SETANIM_TORSO;
    bool manualBlocking = false;

    if (newMove < saberMoveName_t::LS_NONE || newMove >= saberMoveName_t::LS_MOVE_MAX) {
        assert(0);
        return;
    }

    setflags = saberMoveData[newMove].animSetFlags;
    anim = saberMoveData[newMove].animToUse;

    if (Any(pm->ps->eFlags & entityFlags_t::EF_HELD_BY_WAMPA)) { // no anim
        return;
    }

    if (cg_debugSaber.integer & 0x01 && (newMove != saberMoveName_t::LS_READY)) {
        Q_Println("SetSaberMove:  From '{}' to '{}'", saberMoveData[pm->ps->saberMove].name, saberMoveData[newMove].name);
    }

    if (newMove == saberMoveName_t::LS_READY || newMove == saberMoveName_t::LS_A_FLIP_STAB ||
        newMove == saberMoveName_t::LS_A_FLIP_SLASH) { // finished with a kata (or in a special move) reset attack counter
        pm->ps->saberAttackChainCount = 0;
    }
    else if (PM_SaberInAttack(newMove)) { // continuing with a kata, increment attack counter
        // FIXME: maybe some contextual/style-specific logic in here
        pm->ps->saberAttackChainCount++;
    }

    if (newMove == saberMoveName_t::LS_READY) {
        if (pm->ps->saberBlockingTime > cg.time) {
            manualBlocking = true;
            if (!pm->ps->SaberActive()) { // turn on all blades and sabers if none are currently on
                pm->ps->SaberActivate();
            }
            if (pm->ps->saber[0].type == saberType_t::SABER_CLAW) {
                anim = animNumber_t::BOTH_INAIR1; // FIXME: is there a better anim for this?
            }
            else if (pm->ps->dualSabers && pm->ps->saber[1].Active()) {
                anim = animNumber_t::BOTH_INAIR1;
            }
            else {
                anim = animNumber_t::BOTH_P1_S1_T_;
            }
        }
        else if (pm->ps->saber[0].readyAnim != animNumber_t::ANIM_NONE) {
            anim = pm->ps->saber[0].readyAnim;
        }
        else if (pm->ps->dualSabers && pm->ps->saber[1].readyAnim != animNumber_t::ANIM_NONE) {
            anim = pm->ps->saber[1].readyAnim;
        }
        else if (pm->ps->saber[0].type == saberType_t::SABER_ARC) { // FIXME: need it's own style?
            anim = animNumber_t::BOTH_SABERFAST_STANCE;
        }
        else if ((pm->ps->dualSabers && pm->ps->saber[1].Active())) {
            anim = animNumber_t::BOTH_SABERDUAL_STANCE;
        }
        else if ((pm->ps->SaberStaff() && (pm->ps->saber[0].singleBladeStyle == saber_styles_t::SS_NONE ||
                                           pm->ps->saber[0].blade[1].active)) // saber staff with more than first blade active
                 || pm->ps->saber[0].type == saberType_t::SABER_ARC) {
            anim = animNumber_t::BOTH_SABERSTAFF_STANCE;
        }
        else if (pm->ps->saber[0].type == saberType_t::SABER_LANCE ||
                 pm->ps->saber[0].type == saberType_t::SABER_TRIDENT) { // FIXME: need some 2-handed forward-pointing anim
            anim = animNumber_t::BOTH_STAND1;
        }
        else {
            anim = PM_ReadyPoseForSaberAnimLevel();
        }
    }
    else if (newMove == saberMoveName_t::LS_DRAW) {
        if (PM_RunningAnim(pm->ps->torsoAnim)) {
            pm->ps->saberMove = newMove;
            return;
        }
        if (pm->ps->saber[0].drawAnim != animNumber_t::ANIM_NONE) {
            anim = pm->ps->saber[0].drawAnim;
        }
        else if (pm->ps->dualSabers && pm->ps->saber[1].drawAnim != animNumber_t::ANIM_NONE) {
            anim = pm->ps->saber[1].drawAnim;
        }
        else if (pm->ps->saber[0].stylesLearned == Bit(saber_styles_t::SS_STAFF)) {
            anim = animNumber_t::BOTH_S1_S7;
        }
        else if (pm->ps->dualSabers && !(pm->ps->saber[0].stylesForbidden & Bit(saber_styles_t::SS_DUAL)) &&
                 !(pm->ps->saber[1].stylesForbidden & Bit(saber_styles_t::SS_DUAL))) {
            anim = animNumber_t::BOTH_S1_S6;
        }
        if (pm->ps->torsoAnim == animNumber_t::BOTH_STAND1IDLE1) {
            setflags |= setAnimFlags_t::SETANIM_FLAG_OVERRIDE;
        }
    }
    else if (newMove == saberMoveName_t::LS_PUTAWAY) {
        if (pm->ps->saber[0].putawayAnim != animNumber_t::ANIM_NONE) {
            anim = pm->ps->saber[0].putawayAnim;
        }
        else if (pm->ps->dualSabers && pm->ps->saber[1].putawayAnim != animNumber_t::ANIM_NONE) {
            anim = pm->ps->saber[1].putawayAnim;
        }
        else if (pm->ps->saber[0].stylesLearned == Bit(saber_styles_t::SS_STAFF) && pm->ps->saber[0].blade[1].active) {
            anim = animNumber_t::BOTH_S7_S1;
        }
        else if (pm->ps->dualSabers && !(pm->ps->saber[0].stylesForbidden & Bit(saber_styles_t::SS_DUAL)) &&
                 !(pm->ps->saber[1].stylesForbidden & Bit(saber_styles_t::SS_DUAL)) && pm->ps->saber[1].Active()) {
            anim = animNumber_t::BOTH_S6_S1;
        }
        if (PM_SaberStanceAnim(pm->ps->legsAnim) && pm->ps->legsAnim != animNumber_t::BOTH_STAND1) {
            parts = setAnimParts_t::SETANIM_BOTH;
        }
        else {
            if (PM_RunningAnim(pm->ps->torsoAnim)) {
                pm->ps->saberMove = newMove;
                return;
            }
            parts = setAnimParts_t::SETANIM_TORSO;
        }
        // FIXME: also dual
    }
    else if (pm->ps->saberAnimLevel == saber_styles_t::SS_STAFF && newMove >= saberMoveName_t::LS_S_TL2BR &&
             newMove < saberMoveName_t::LS_REFLECT_LL) { // staff has an entirely new set of anims, besides special attacks
        // FIXME: include ready and draw/putaway?
        // FIXME: get hand-made bounces and deflections?
        if (newMove >= saberMoveName_t::LS_V1_BR && newMove <= saberMoveName_t::LS_REFLECT_LL) { // there aren't 1-7, just 1, 6 and 7, so just set it
            anim = animNumber_t::BOTH_P7_S7_T_ + (*anim - animNumber_t::BOTH_P1_S1_T_);          // shift it up to the proper set
        }
        else { // add the appropriate animLevel
            *anim += (pm->ps->saberAnimLevel - saber_styles_t::SS_FAST) * SABER_ANIM_GROUP_SIZE;
        }
    }
    else if ((pm->ps->saberAnimLevel == saber_styles_t::SS_DUAL || (pm->ps->dualSabers && pm->ps->saber[1].Active())) &&
             newMove >= saberMoveName_t::LS_S_TL2BR &&
             newMove < saberMoveName_t::LS_REFLECT_LL) { // staff has an entirely new set of anims, besides special attacks
        // FIXME: include ready and draw/putaway?
        // FIXME: get hand-made bounces and deflections?
        // FIXME: only do the dual FB & LR attacks when on ground?
        if (newMove >= saberMoveName_t::LS_V1_BR && newMove <= saberMoveName_t::LS_REFLECT_LL) { // there aren't 1-7, just 1, 6 and 7, so just set it
            anim = animNumber_t::BOTH_P6_S6_T_ + (*anim - animNumber_t::BOTH_P1_S1_T_);          // shift it up to the proper set
        }
        else if ((newMove == saberMoveName_t::LS_A_R2L || newMove == saberMoveName_t::LS_S_R2L || newMove == saberMoveName_t::LS_A_L2R ||
                  newMove == saberMoveName_t::LS_S_L2R) &&
                 PM_CanDoDualDoubleAttacks() && G_CheckEnemyPresence(pm->gent, direction_t::DIR_RIGHT, 150.0f) &&
                 G_CheckEnemyPresence(pm->gent, direction_t::DIR_LEFT, 150.0f)) { // enemy both on left and right
            newMove = saberMoveName_t::LS_DUAL_LR;
            anim = saberMoveData[newMove].animToUse;
            // probably already moved, but...
            pm->cmd.rightmove = 0;
        }
        else if ((newMove == saberMoveName_t::LS_A_T2B || newMove == saberMoveName_t::LS_S_T2B || newMove == saberMoveName_t::LS_A_BACK ||
                  newMove == saberMoveName_t::LS_A_BACK_CR) &&
                 PM_CanDoDualDoubleAttacks() && G_CheckEnemyPresence(pm->gent, direction_t::DIR_FRONT, 150.0f) &&
                 G_CheckEnemyPresence(pm->gent, direction_t::DIR_BACK, 150.0f)) { // enemy both in front and back
            newMove = saberMoveName_t::LS_DUAL_FB;
            anim = saberMoveData[newMove].animToUse;
            // probably already moved, but...
            pm->cmd.forwardmove = 0;
        }
        else { // add the appropriate animLevel
            *anim += (pm->ps->saberAnimLevel - saber_styles_t::SS_FAST) * SABER_ANIM_GROUP_SIZE;
        }
    }
    /*
    else if ( newMove == saberMoveName_t::LS_DRAW && pm->ps->saberAnimLevel == saber_styles_t::SS_STAFF )//pm->ps->SaberStaff() )
    {//hold saber out front as we turn it on
        //FIXME: need a real "draw" anim for this (and put-away)
        anim = animNumber_t::BOTH_SABERSTAFF_STANCE;
    }
    */
    else if (pm->ps->saberAnimLevel > saber_styles_t::SS_FAST && !PM_SaberInIdle(newMove) && !PM_SaberInParry(newMove) && !PM_SaberInKnockaway(newMove) &&
             !PM_SaberInBrokenParry(newMove) && !PM_SaberInReflect(newMove) &&
             !PM_SaberInSpecial(newMove)) { // readies, parries and reflections have only 1 level
        if (pm->ps->saber[0].type == saberType_t::SABER_LANCE ||
            pm->ps->saber[0].type == saberType_t::SABER_TRIDENT) { // FIXME: hack for now - these use the fast anims, but slowed down.  Should have own style
        }
        else { // increment the anim to the next level of saber anims
            *anim += (pm->ps->saberAnimLevel - saber_styles_t::SS_FAST) * SABER_ANIM_GROUP_SIZE;
        }
    }
    else if (newMove == saberMoveName_t::LS_KICK_F_AIR || newMove == saberMoveName_t::LS_KICK_B_AIR || newMove == saberMoveName_t::LS_KICK_R_AIR ||
             newMove == saberMoveName_t::LS_KICK_L_AIR) {
        if (pm->ps->groundEntityNum != ENTITYNUM_NONE) {
            PM_SetJumped(200, true);
        }
    }

    // If the move does the same animation as the last one, we need to force a restart...
    //	if ( saberMoveData[pm->ps->saberMove].animToUse == anim && newMove > saberMoveName_t::LS_PUTAWAY)
    if ((pm->ps->torsoAnim == anim || pm->ps->legsAnim == anim) && newMove > saberMoveName_t::LS_PUTAWAY) {
        setflags |= setAnimFlags_t::SETANIM_FLAG_RESTART;
    }

    if ((anim == animNumber_t::BOTH_STAND1 && (pm->ps->saber[0].type == saberType_t::SABER_ARC || (pm->ps->dualSabers && pm->ps->saber[1].Active()))) ||
        anim == animNumber_t::BOTH_STAND2
        // FIXME: temp hack to stop it from using run2 with staff
        || (0 && anim == animNumber_t::BOTH_SABERSTAFF_STANCE) || anim == animNumber_t::BOTH_SABERDUAL_STANCE || anim == animNumber_t::BOTH_SABERFAST_STANCE ||
        anim == animNumber_t::BOTH_SABERSLOW_STANCE) { // match torso anim to walk/run anim if newMove is just LS_READY
        // FIXME: play both_stand2_random1 when you've been idle for a while
        switch (pm->ps->legsAnim) {
        case animNumber_t::BOTH_WALK1:
        case animNumber_t::BOTH_WALK2:
        case animNumber_t::BOTH_WALK_STAFF:
        case animNumber_t::BOTH_WALK_DUAL:
        case animNumber_t::BOTH_WALKBACK1:
        case animNumber_t::BOTH_WALKBACK2:
        case animNumber_t::BOTH_WALKBACK_STAFF:
        case animNumber_t::BOTH_WALKBACK_DUAL:
        case animNumber_t::BOTH_RUN1:
        case animNumber_t::BOTH_RUN2:
        case animNumber_t::BOTH_RUN_STAFF:
        case animNumber_t::BOTH_RUN_DUAL:
        case animNumber_t::BOTH_RUNBACK1:
        case animNumber_t::BOTH_RUNBACK2:
        case animNumber_t::BOTH_RUNBACK_STAFF:
            anim = pm->ps->legsAnim;
            break;
        default:
            break;
        }
    }

    if (!PM_RidingVehicle()) {
        if (!manualBlocking) {
            if (newMove == saberMoveName_t::LS_A_LUNGE || newMove == saberMoveName_t::LS_A_JUMP_T__B_ || newMove == saberMoveName_t::LS_A_BACKSTAB ||
                newMove == saberMoveName_t::LS_A_BACK || newMove == saberMoveName_t::LS_A_BACK_CR || newMove == saberMoveName_t::LS_ROLL_STAB ||
                newMove == saberMoveName_t::LS_A_FLIP_STAB || newMove == saberMoveName_t::LS_A_FLIP_SLASH || newMove == saberMoveName_t::LS_JUMPATTACK_DUAL ||
                newMove == saberMoveName_t::LS_JUMPATTACK_ARIAL_LEFT || newMove == saberMoveName_t::LS_JUMPATTACK_ARIAL_RIGHT ||
                newMove == saberMoveName_t::LS_JUMPATTACK_CART_LEFT || newMove == saberMoveName_t::LS_JUMPATTACK_CART_RIGHT ||
                newMove == saberMoveName_t::LS_JUMPATTACK_STAFF_LEFT || newMove == saberMoveName_t::LS_JUMPATTACK_STAFF_RIGHT ||
                newMove == saberMoveName_t::LS_BUTTERFLY_LEFT || newMove == saberMoveName_t::LS_BUTTERFLY_RIGHT ||
                newMove == saberMoveName_t::LS_A_BACKFLIP_ATK || newMove == saberMoveName_t::LS_STABDOWN || newMove == saberMoveName_t::LS_STABDOWN_STAFF ||
                newMove == saberMoveName_t::LS_STABDOWN_DUAL || newMove == saberMoveName_t::LS_DUAL_SPIN_PROTECT ||
                newMove == saberMoveName_t::LS_STAFF_SOULCAL || newMove == saberMoveName_t::LS_A1_SPECIAL || newMove == saberMoveName_t::LS_A2_SPECIAL ||
                newMove == saberMoveName_t::LS_A3_SPECIAL || newMove == saberMoveName_t::LS_UPSIDE_DOWN_ATTACK ||
                newMove == saberMoveName_t::LS_PULL_ATTACK_STAB || newMove == saberMoveName_t::LS_PULL_ATTACK_SWING || PM_KickMove(newMove)) {
                parts = setAnimParts_t::SETANIM_BOTH;
            }
            else if (PM_SpinningSaberAnim(*anim)) { // spins must be played on entire body
                parts = setAnimParts_t::SETANIM_BOTH;
            }
            else if ((!pm->cmd.forwardmove && !pm->cmd.rightmove && !pm->cmd.upmove)) { // not trying to run, duck or jump
                if (!PM_FlippingAnim(pm->ps->legsAnim) && !PM_InRoll(pm->ps) && !PM_InKnockDown(pm->ps) && !PM_JumpingAnim(pm->ps->legsAnim) &&
                    !PM_PainAnim(pm->ps->legsAnim) && !PM_InSpecialJump(pm->ps->legsAnim) && !PM_InSlopeAnim(pm->ps->legsAnim) &&
                    //! PM_CrouchAnim( pm->ps->legsAnim ) &&
                    // pm->cmd.upmove >= 0 &&
                    !Any(pm->ps->pm_flags & pmoveFlags_t::PMF_DUCKED) && newMove != saberMoveName_t::LS_PUTAWAY) {
                    parts = setAnimParts_t::SETANIM_BOTH;
                }
                else if (!Any(pm->ps->pm_flags & pmoveFlags_t::PMF_DUCKED) &&
                         (newMove == saberMoveName_t::LS_SPINATTACK_DUAL || newMove == saberMoveName_t::LS_SPINATTACK)) {
                    parts = setAnimParts_t::SETANIM_BOTH;
                }
            }
        }
    }
    else {
        if (pm->ps->saberBlocked == saberBlockedType_t::BLOCKED_NONE) {
            parts = setAnimParts_t::SETANIM_BOTH;
            setflags &= ~setAnimFlags_t::SETANIM_FLAG_RESTART;
        }
    }
    if (anim) {
        PM_SetAnim(pm, parts, *anim, setflags, saberMoveData[newMove].blendTime);
    }

    if (pm->ps->torsoAnim == anim) { // successfully changed anims
        // special check for *starting* a saber swing
        if (pm->gent && pm->ps->SaberLength() > 1) {
            if (PM_SaberInAttack(newMove) || PM_SaberInSpecialAttack(*anim)) { // playing an attack
                if (pm->ps->saberMove != newMove) {                            // wasn't playing that attack before
                    if (PM_SaberInSpecialAttack(*anim)) {
                        WP_SaberSwingSound(pm->gent, 0, swingType_t::SWING_FAST);
                        if (!PM_InCartwheel(pm->ps->torsoAnim)) {        // can still attack during a cartwheel/arial
                            pm->ps->weaponTime = pm->ps->torsoAnimTimer; // so we know our weapon is busy
                        }
                    }
                    else {
                        switch (pm->ps->saberAnimLevel) {
                        case saber_styles_t::SS_DESANN:
                        case saber_styles_t::SS_STRONG:
                            WP_SaberSwingSound(pm->gent, 0, swingType_t::SWING_STRONG);
                            break;
                        case saber_styles_t::SS_MEDIUM:
                        case saber_styles_t::SS_DUAL:
                        case saber_styles_t::SS_STAFF:
                            WP_SaberSwingSound(pm->gent, 0, swingType_t::SWING_MEDIUM);
                            break;
                        case saber_styles_t::SS_TAVION:
                        case saber_styles_t::SS_FAST:
                            WP_SaberSwingSound(pm->gent, 0, swingType_t::SWING_FAST);
                            break;
                        default:
                            break;
                        }
                    }
                }
                else if (Any(setflags & setAnimFlags_t::SETANIM_FLAG_RESTART) &&
                         PM_SaberInSpecialAttack(*anim)) {           // sigh, if restarted a special, then set the weaponTime *again*
                    if (!PM_InCartwheel(pm->ps->torsoAnim)) {        // can still attack during a cartwheel/arial
                        pm->ps->weaponTime = pm->ps->torsoAnimTimer; // so we know our weapon is busy
                    }
                }
            }
            else if (PM_SaberInStart(newMove)) {
                // if ( g_saberRealisticCombat->integer < 1 )
                { // don't damage on the first few frames of a start anim because it may pop from one position to some drastically different one, killing the
                  // enemy without hitting them.
                    int damageDelay = 150;
                    if (pm->ps->torsoAnimTimer < damageDelay) {
                        damageDelay = pm->ps->torsoAnimTimer;
                    }
                    // ent->client->ps.saberDamageDebounceTime = level.time + damageDelay;
                }
                if (pm->ps->saberAnimLevel == saber_styles_t::SS_STRONG) {
                    WP_SaberSwingSound(pm->gent, 0, swingType_t::SWING_FAST);
                }
            }
        }

        /*
        //wtf... getting stuck with weaponTime set even though we're not in an attack...?
        if ( PM_SaberInAttack( pm->ps->saberMove )
            && !PM_SaberInAttack( newMove ) )
        {
            pm->ps->weaponTime = 0;
        }
        */

        // Some special attacks can be started when sabers are off, make sure we turn them on, first!
        switch (newMove) { // make sure the saber is on!
        case saberMoveName_t::LS_A_LUNGE:
        case saberMoveName_t::LS_ROLL_STAB:
            if (PM_InSecondaryStyle()) {  // staff as medium or dual as fast
                if (pm->ps->dualSabers) { // only force on the first saber
                    pm->ps->saber[0].Activate();
                }
                else if (pm->ps->saber[0].numBlades > 1) { // only force on the first saber's first blade
                    pm->ps->SaberBladeActivate(0, 0);
                }
            }
            else { // turn on all blades on all sabers
                pm->ps->SaberActivate();
            }
            break;
        case saberMoveName_t::LS_SPINATTACK_ALORA:
        case saberMoveName_t::LS_SPINATTACK_DUAL:
        case saberMoveName_t::LS_SPINATTACK:
        case saberMoveName_t::LS_A1_SPECIAL:
        case saberMoveName_t::LS_A2_SPECIAL:
        case saberMoveName_t::LS_A3_SPECIAL:
        case saberMoveName_t::LS_DUAL_SPIN_PROTECT:
        case saberMoveName_t::LS_STAFF_SOULCAL:
            // FIXME: probably more...
            pm->ps->SaberActivate();
            break;
        default:
            break;
        }

        pm->ps->saberMove = newMove;
        pm->ps->saberBlocking = saberMoveData[newMove].blocking;

        if (pm->ps->clientNum == 0 || PM_ControlledByPlayer()) {
            if (pm->ps->saberBlocked >= saberBlockedType_t::BLOCKED_UPPER_RIGHT_PROJ && pm->ps->saberBlocked <= saberBlockedType_t::BLOCKED_TOP_PROJ &&
                newMove >= saberMoveName_t::LS_REFLECT_UP && newMove <= saberMoveName_t::LS_REFLECT_LL) { // don't clear it when blocking projectiles
            }
            else {
                pm->ps->saberBlocked = saberBlockedType_t::BLOCKED_NONE;
            }
        }
        else if (pm->ps->saberBlocked <= saberBlockedType_t::BLOCKED_ATK_BOUNCE || !pm->ps->SaberActive() ||
                 (newMove < saberMoveName_t::LS_PARRY_UR || newMove > saberMoveName_t::LS_REFLECT_LL)) { // NPCs only clear blocked if not blocking?
            pm->ps->saberBlocked = saberBlockedType_t::BLOCKED_NONE;
        }

        if (pm->gent && pm->gent->client) {
            if (saberMoveData[newMove].trailLength > 0) {
                pm->gent->client->ps.SaberActivateTrail(
                    saberMoveData[newMove].trailLength); // saber trail lasts for 75ms...feel free to change this if you want it longer or shorter
            }
            else {
                pm->gent->client->ps.SaberDeactivateTrail(0);
            }
        }
    }
}

/*
==============
PM_Use

Generates a use event
==============
*/
constexpr int USE_DELAY = 250;

void PM_Use(void)
{
    if (pm->ps->useTime > 0) {
        pm->ps->useTime -= pml.msec;
        if (pm->ps->useTime < 0) {
            pm->ps->useTime = 0;
        }
    }

    if (pm->ps->useTime > 0) {
        return;
    }

    if (!Any(pm->cmd.buttons & buttonFlags_t::BUTTON_USE)) {
        pm->useEvent = entity_event_t::EV_NONE;
        pm->ps->useTime = 0;
        return;
    }

    pm->useEvent = entity_event_t::EV_USE;
    pm->ps->useTime = USE_DELAY;
}

extern saberMoveName_t PM_AttackForEnemyPos(bool allowFB, bool allowStabDown);
saberMoveName_t PM_NPCSaberAttackFromQuad(saberQuadrant_t quad)
{
    // FIXME: this should be an AI decision
    //  It should be based on the enemy's current LS_ move, saberAnimLevel,
    //  the jedi's difficulty level, rank and FP_OFFENSE skill...
    saberMoveName_t autoMove = saberMoveName_t::LS_NONE;
    if (pm->gent && ((pm->gent->NPC && pm->gent->NPC->rank != rank_t::RANK_ENSIGN && pm->gent->NPC->rank != rank_t::RANK_CIVILIAN) ||
                     (pm->gent->client && (pm->gent->client->NPC_class == class_t::CLASS_TAVION || pm->gent->client->NPC_class == class_t::CLASS_ALORA)))) {
        autoMove = PM_AttackForEnemyPos(true, true);
    }
    if (autoMove != saberMoveName_t::LS_NONE && PM_SaberInSpecial(autoMove)) { // if have opportunity to do a special attack, do one
        return autoMove;
    }
    else { // pick another one
        saberMoveName_t newmove = saberMoveName_t::LS_NONE;
        switch (quad) {
        case saberQuadrant_t::Q_T: // blocked top
            if (Q_irand(0, 1)) {
                newmove = saberMoveName_t::LS_A_T2B;
            }
            else {
                newmove = saberMoveName_t::LS_A_TR2BL;
            }
            break;
        case saberQuadrant_t::Q_TR:
            if (!Q_irand(0, 2)) {
                newmove = saberMoveName_t::LS_A_R2L;
            }
            else if (!Q_irand(0, 1)) {
                newmove = saberMoveName_t::LS_A_TR2BL;
            }
            else {
                newmove = saberMoveName_t::LS_T1_TR_BR;
            }
            break;
        case saberQuadrant_t::Q_TL:
            if (!Q_irand(0, 2)) {
                newmove = saberMoveName_t::LS_A_L2R;
            }
            else if (!Q_irand(0, 1)) {
                newmove = saberMoveName_t::LS_A_TL2BR;
            }
            else {
                newmove = saberMoveName_t::LS_T1_TL_BL;
            }
            break;
        case saberQuadrant_t::Q_BR:
            if (!Q_irand(0, 2)) {
                newmove = saberMoveName_t::LS_A_BR2TL;
            }
            else if (!Q_irand(0, 1)) {
                newmove = saberMoveName_t::LS_T1_BR_TR;
            }
            else {
                newmove = saberMoveName_t::LS_A_R2L;
            }
            break;
        case saberQuadrant_t::Q_BL:
            if (!Q_irand(0, 2)) {
                newmove = saberMoveName_t::LS_A_BL2TR;
            }
            else if (!Q_irand(0, 1)) {
                newmove = saberMoveName_t::LS_T1_BL_TL;
            }
            else {
                newmove = saberMoveName_t::LS_A_L2R;
            }
            break;
        case saberQuadrant_t::Q_L:
            if (!Q_irand(0, 2)) {
                newmove = saberMoveName_t::LS_A_L2R;
            }
            else if (!Q_irand(0, 1)) {
                newmove = saberMoveName_t::LS_T1__L_T_;
            }
            else {
                newmove = saberMoveName_t::LS_A_R2L;
            }
            break;
        case saberQuadrant_t::Q_R:
            if (!Q_irand(0, 2)) {
                newmove = saberMoveName_t::LS_A_R2L;
            }
            else if (!Q_irand(0, 1)) {
                newmove = saberMoveName_t::LS_T1__R_T_;
            }
            else {
                newmove = saberMoveName_t::LS_A_L2R;
            }
            break;
        case saberQuadrant_t::Q_B:
            if (pm->gent && pm->gent->NPC && pm->gent->NPC->rank >= rank_t::RANK_LT_JG) { // fencers and above can do bottom-up attack
                if (Q_irand(0, std::to_underlying(pm->gent->NPC->rank)) >= std::to_underlying(rank_t::RANK_LT_JG)) { // but not overly likely
                    newmove = PM_SaberLungeAttackMove(true);
                }
            }
            break;
        default:
            break;
        }
        return newmove;
    }
}

saberQuadrant_t PM_SaberMoveQuadrantForMovement(usercmd_t* ucmd)
{
    if (ucmd->rightmove > 0) {       // moving right
        if (ucmd->forwardmove > 0) { // forward right = TL2BR slash
            return saberQuadrant_t::Q_TL;
        }
        else if (ucmd->forwardmove < 0) { // backward right = BL2TR uppercut
            return saberQuadrant_t::Q_BL;
        }
        else { // just right is a left slice
            return saberQuadrant_t::Q_L;
        }
    }
    else if (ucmd->rightmove < 0) {  // moving left
        if (ucmd->forwardmove > 0) { // forward left = TR2BL slash
            return saberQuadrant_t::Q_TR;
        }
        else if (ucmd->forwardmove < 0) { // backward left = BR2TL uppercut
            return saberQuadrant_t::Q_BR;
        }
        else { // just left is a right slice
            return saberQuadrant_t::Q_R;
        }
    }
    else {                           // not moving left or right
        if (ucmd->forwardmove > 0) { // forward= T2B slash
            return saberQuadrant_t::Q_T;
        }
        else if (ucmd->forwardmove < 0) { // backward= T2B slash	//or B2T uppercut?
            return saberQuadrant_t::Q_T;
        }
        else // if ( curmove == saberMoveName_t::LS_READY )//???
        {    // Not moving at all
            return saberQuadrant_t::Q_R;
        }
    }
    // return saberQuadrant_t::Q_R;//????
}

void PM_SetAnimFrame(gentity_t* gent, int frame, bool torso, bool legs)
{
    if (!gi.G2API_HaveWeGhoul2Models(gent->ghoul2)) {
        return;
    }
    const int actualTime = CG_AnimationStartTime(gent);
    if (torso && gent->lowerLumbarBone != -1) // gent->upperLumbarBone
    {
        gi.G2API_SetBoneAnimIndex(&gent->ghoul2[gent->playerModel], gent->lowerLumbarBone, // gent->upperLumbarBone
                                  frame, frame + 1, boneFlags_t::BONE_ANIM_OVERRIDE_FREEZE | boneFlags_t::BONE_ANIM_BLEND, 1, actualTime, frame, 150);
        if (gent->motionBone != -1) {
            gi.G2API_SetBoneAnimIndex(&gent->ghoul2[gent->playerModel], gent->motionBone, // gent->upperLumbarBone
                                      frame, frame + 1, boneFlags_t::BONE_ANIM_OVERRIDE_FREEZE | boneFlags_t::BONE_ANIM_BLEND, 1, actualTime, frame, 150);
        }
    }
    if (legs && gent->rootBone != -1) {
        gi.G2API_SetBoneAnimIndex(&gent->ghoul2[gent->playerModel], gent->rootBone, frame, frame + 1,
                                  boneFlags_t::BONE_ANIM_OVERRIDE_FREEZE | boneFlags_t::BONE_ANIM_BLEND, 1, actualTime, frame, 150);
    }
}

std::optional<animNumber_t> PM_SaberLockWinAnim(saberLockResult_t result, saberLockType_t breakType)
{
    std::optional<animNumber_t> winAnim;
    switch (pm->ps->torsoAnim) {
        /*
            default:
        #ifndef FINAL_BUILD
                Q_Println(S_COLOR_RED"ERROR-PM_SaberLockBreak: {} not in saberlock anim, anim = ({}){}", pm->gent->NPC_type,
        pm->ps->torsoAnim , BG_AnimName( pm->ps->torsoAnim )); #endif
        */
    case animNumber_t::BOTH_BF2LOCK:
        if (breakType == saberLockType_t::SABERLOCK_SUPERBREAK) {
            winAnim = animNumber_t::BOTH_LK_S_S_T_SB_1_W;
        }
        else if (result == saberLockResult_t::LOCK_DRAW) {
            winAnim = animNumber_t::BOTH_BF1BREAK;
        }
        else {
            pm->ps->saberMove = saberMoveName_t::LS_A_T2B;
            winAnim = animNumber_t::BOTH_A3_T__B_;
        }
        break;
    case animNumber_t::BOTH_BF1LOCK:
        if (breakType == saberLockType_t::SABERLOCK_SUPERBREAK) {
            winAnim = animNumber_t::BOTH_LK_S_S_T_SB_1_W;
        }
        else if (result == saberLockResult_t::LOCK_DRAW) {
            winAnim = animNumber_t::BOTH_KNOCKDOWN4;
        }
        else {
            pm->ps->saberMove = saberMoveName_t::LS_K1_T_;
            winAnim = animNumber_t::BOTH_K1_S1_T_;
        }
        break;
    case animNumber_t::BOTH_CWCIRCLELOCK:
        if (breakType == saberLockType_t::SABERLOCK_SUPERBREAK) {
            winAnim = animNumber_t::BOTH_LK_S_S_S_SB_1_W;
        }
        else if (result == saberLockResult_t::LOCK_DRAW) {
            pm->ps->saberMove = pm->ps->saberBounceMove = saberMoveName_t::LS_V1_BL;
            pm->ps->saberBlocked = saberBlockedType_t::BLOCKED_PARRY_BROKEN;
            winAnim = animNumber_t::BOTH_V1_BL_S1;
        }
        else {
            winAnim = animNumber_t::BOTH_CWCIRCLEBREAK;
        }
        break;
    case animNumber_t::BOTH_CCWCIRCLELOCK:
        if (breakType == saberLockType_t::SABERLOCK_SUPERBREAK) {
            winAnim = animNumber_t::BOTH_LK_S_S_S_SB_1_W;
        }
        else if (result == saberLockResult_t::LOCK_DRAW) {
            pm->ps->saberMove = pm->ps->saberBounceMove = saberMoveName_t::LS_V1_BR;
            pm->ps->saberBlocked = saberBlockedType_t::BLOCKED_PARRY_BROKEN;
            winAnim = animNumber_t::BOTH_V1_BR_S1;
        }
        else {
            winAnim = animNumber_t::BOTH_CCWCIRCLEBREAK;
        }
        break;
    default:
        // must be using new system:
        break;
    }
    if (winAnim) {
        PM_SetAnim(pm, setAnimParts_t::SETANIM_BOTH, *winAnim, setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD);
        pm->ps->weaponTime = pm->ps->torsoAnimTimer;
        pm->ps->saberBlocked = saberBlockedType_t::BLOCKED_NONE;
        pm->ps->weaponstate = weaponstate_t::WEAPON_FIRING;
        if (breakType == saberLockType_t::SABERLOCK_SUPERBREAK &&
            winAnim != animNumber_t::BOTH_LK_ST_DL_T_SB_1_W) { // going to attack with saber, do a saber trail
            pm->ps->SaberActivateTrail(200);
        }
    }
    return winAnim;
}

std::optional<animNumber_t> PM_SaberLockLoseAnim(gentity_t* genemy, saberLockResult_t result, saberLockType_t breakType)
{
    std::optional<animNumber_t> loseAnim;
    switch (genemy->client->ps.torsoAnim) {
        /*
            default:
        #ifndef FINAL_BUILD
                Q_Println(S_COLOR_RED"ERROR-PM_SaberLockBreak: {} not in saberlock anim, anim = ({}){}", genemy->NPC_type,
        genemy->client->ps.torsoAnim , BG_AnimName( genemy->client->ps.torsoAnim )); #endif
        */
    case animNumber_t::BOTH_BF2LOCK:
        if (breakType == saberLockType_t::SABERLOCK_SUPERBREAK) {
            loseAnim = animNumber_t::BOTH_LK_S_S_T_SB_1_L;
        }
        else if (result == saberLockResult_t::LOCK_DRAW) {
            loseAnim = animNumber_t::BOTH_BF1BREAK;
        }
        else {
            if (result == saberLockResult_t::LOCK_STALEMATE) { // no-one won
                genemy->client->ps.saberMove = saberMoveName_t::LS_K1_T_;
                loseAnim = animNumber_t::BOTH_K1_S1_T_;
            }
            else { // FIXME: this anim needs to transition back to ready when done
                loseAnim = animNumber_t::BOTH_BF1BREAK;
            }
        }
        break;
    case animNumber_t::BOTH_BF1LOCK:
        if (breakType == saberLockType_t::SABERLOCK_SUPERBREAK) {
            loseAnim = animNumber_t::BOTH_LK_S_S_T_SB_1_L;
        }
        else if (result == saberLockResult_t::LOCK_DRAW) {
            loseAnim = animNumber_t::BOTH_KNOCKDOWN4;
        }
        else {
            if (result == saberLockResult_t::LOCK_STALEMATE) { // no-one won
                genemy->client->ps.saberMove = saberMoveName_t::LS_A_T2B;
                loseAnim = animNumber_t::BOTH_A3_T__B_;
            }
            else {
                loseAnim = animNumber_t::BOTH_KNOCKDOWN4;
            }
        }
        break;
    case animNumber_t::BOTH_CWCIRCLELOCK:
        if (breakType == saberLockType_t::SABERLOCK_SUPERBREAK) {
            loseAnim = animNumber_t::BOTH_LK_S_S_S_SB_1_L;
        }
        else if (result == saberLockResult_t::LOCK_DRAW) {
            genemy->client->ps.saberMove = genemy->client->ps.saberBounceMove = saberMoveName_t::LS_V1_BL;
            genemy->client->ps.saberBlocked = saberBlockedType_t::BLOCKED_PARRY_BROKEN;
            loseAnim = animNumber_t::BOTH_V1_BL_S1;
        }
        else {
            if (result == saberLockResult_t::LOCK_STALEMATE) { // no-one won
                loseAnim = animNumber_t::BOTH_CCWCIRCLEBREAK;
            }
            else {
                genemy->client->ps.saberMove = genemy->client->ps.saberBounceMove = saberMoveName_t::LS_V1_BL;
                genemy->client->ps.saberBlocked = saberBlockedType_t::BLOCKED_PARRY_BROKEN;
                loseAnim = animNumber_t::BOTH_V1_BL_S1;
                /*
                genemy->client->ps.saberMove = genemy->client->ps.saberBounceMove = saberMoveName_t::LS_H1_BR;
                genemy->client->ps.saberBlocked = saberBlockedType_t::BLOCKED_PARRY_BROKEN;
                loseAnim = animNumber_t::BOTH_H1_S1_BL;
                */
            }
        }
        break;
    case animNumber_t::BOTH_CCWCIRCLELOCK:
        if (breakType == saberLockType_t::SABERLOCK_SUPERBREAK) {
            loseAnim = animNumber_t::BOTH_LK_S_S_S_SB_1_L;
        }
        else if (result == saberLockResult_t::LOCK_DRAW) {
            genemy->client->ps.saberMove = genemy->client->ps.saberBounceMove = saberMoveName_t::LS_V1_BR;
            genemy->client->ps.saberBlocked = saberBlockedType_t::BLOCKED_PARRY_BROKEN;
            loseAnim = animNumber_t::BOTH_V1_BR_S1;
        }
        else {
            if (result == saberLockResult_t::LOCK_STALEMATE) { // no-one won
                loseAnim = animNumber_t::BOTH_CWCIRCLEBREAK;
            }
            else {
                genemy->client->ps.saberMove = genemy->client->ps.saberBounceMove = saberMoveName_t::LS_V1_BR;
                genemy->client->ps.saberBlocked = saberBlockedType_t::BLOCKED_PARRY_BROKEN;
                loseAnim = animNumber_t::BOTH_V1_BR_S1;
                /*
                genemy->client->ps.saberMove = genemy->client->ps.saberBounceMove = saberMoveName_t::LS_H1_BL;
                genemy->client->ps.saberBlocked = saberBlockedType_t::BLOCKED_PARRY_BROKEN;
                loseAnim = animNumber_t::BOTH_H1_S1_BR;
                */
            }
        }
        break;
    default:
        break;
    }
    if (loseAnim) {
        NPC_SetAnim(genemy, setAnimParts_t::SETANIM_BOTH, *loseAnim, setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD);
        genemy->client->ps.weaponTime = genemy->client->ps.torsoAnimTimer; // + 250;
        genemy->client->ps.saberBlocked = saberBlockedType_t::BLOCKED_NONE;
        genemy->client->ps.weaponstate = weaponstate_t::WEAPON_READY;
    }
    return loseAnim;
}

std::optional<animNumber_t> PM_SaberLockResultAnim(gentity_t* duelist, saberLockType_t lockOrBreakOrSuperBreak, saberLockType_t winOrLose)
{
    animNumber_t baseAnim = duelist->client->ps.torsoAnim;
    switch (baseAnim) {
    case animNumber_t::BOTH_LK_S_S_S_L_2: // lock if I'm using single vs. a single and other intitiated
        baseAnim = animNumber_t::BOTH_LK_S_S_S_L_1;
        break;
    case animNumber_t::BOTH_LK_S_S_T_L_2: // lock if I'm using single vs. a single and other initiated
        baseAnim = animNumber_t::BOTH_LK_S_S_T_L_1;
        break;
    case animNumber_t::BOTH_LK_DL_DL_S_L_2: // lock if I'm using dual vs. dual and other initiated
        baseAnim = animNumber_t::BOTH_LK_DL_DL_S_L_1;
        break;
    case animNumber_t::BOTH_LK_DL_DL_T_L_2: // lock if I'm using dual vs. dual and other initiated
        baseAnim = animNumber_t::BOTH_LK_DL_DL_T_L_1;
        break;
    case animNumber_t::BOTH_LK_ST_ST_S_L_2: // lock if I'm using staff vs. a staff and other initiated
        baseAnim = animNumber_t::BOTH_LK_ST_ST_S_L_1;
        break;
    case animNumber_t::BOTH_LK_ST_ST_T_L_2: // lock if I'm using staff vs. a staff and other initiated
        baseAnim = animNumber_t::BOTH_LK_ST_ST_T_L_1;
        break;
    default:
        break;
    }
    // what kind of break?
    if (lockOrBreakOrSuperBreak == saberLockType_t::SABERLOCK_BREAK) {
        baseAnim -= 2;
    }
    else if (lockOrBreakOrSuperBreak == saberLockType_t::SABERLOCK_SUPERBREAK) {
        baseAnim += 1;
    }
    else { // WTF?  Not a valid result
        return std::nullopt;
    }
    // win or lose?
    if (winOrLose == saberLockType_t::SABERLOCK_WIN) {
        baseAnim += 1;
    }
    // play the anim and hold it
    NPC_SetAnim(duelist, setAnimParts_t::SETANIM_BOTH, baseAnim, setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD);

    if (lockOrBreakOrSuperBreak == saberLockType_t::SABERLOCK_SUPERBREAK &&
        winOrLose == saberLockType_t::SABERLOCK_LOSE) { // if you lose a superbreak, you're defenseless
        // make saberent not block
        gentity_t* saberent = &g_entities[duelist->client->ps.saberEntityNum];
        if (saberent) {
            VectorClear(saberent->mins);
            VectorClear(saberent->maxs);
            G_SetOrigin(saberent, duelist->currentOrigin);
        }
        // set sabermove to none
        duelist->client->ps.saberMove = saberMoveName_t::LS_NONE;
        // Hold the anim a little longer than it is
        duelist->client->ps.torsoAnimTimer += 250;
        ;
    }

    // no attacking during this anim
    duelist->client->ps.weaponTime = duelist->client->ps.torsoAnimTimer;
    duelist->client->ps.saberBlocked = saberBlockedType_t::BLOCKED_NONE;
    if (lockOrBreakOrSuperBreak == saberLockType_t::SABERLOCK_SUPERBREAK && winOrLose == saberLockType_t::SABERLOCK_WIN &&
        baseAnim != animNumber_t::BOTH_LK_ST_DL_T_SB_1_W) { // going to attack with saber, do a saber trail
        duelist->client->ps.SaberActivateTrail(200);
    }
    return baseAnim;
}

void PM_SaberLockBreak(gentity_t* gent, gentity_t* genemy, saberLockResult_t result, int victoryStrength)
{
    std::optional<animNumber_t> loseAnim;
    std::optional<animNumber_t> winAnim;
    saberLockType_t breakType = saberLockType_t::SABERLOCK_BREAK;
    bool singleVsSingle = true;

    if (result == saberLockResult_t::LOCK_VICTORY && Q_irand(0, 7) < victoryStrength) {
        if (genemy && genemy->NPC &&
            (Any(genemy->NPC->aiFlags & npcAiFlags_t::NPCAI_BOSS_CHARACTER) || Any(genemy->NPC->aiFlags & npcAiFlags_t::NPCAI_SUBBOSS_CHARACTER) ||
             (genemy->client && genemy->client->NPC_class == class_t::CLASS_SHADOWTROOPER)) &&
            Q_irand(0, 4)) { // less of a chance of getting a superbreak against a boss
            breakType = saberLockType_t::SABERLOCK_BREAK;
        }
        else {
            breakType = saberLockType_t::SABERLOCK_SUPERBREAK;
        }
    }
    else {
        breakType = saberLockType_t::SABERLOCK_BREAK;
    }
    winAnim = PM_SaberLockWinAnim(result, breakType);
    if (winAnim) { // a single vs. single break
        if (genemy && genemy->client) {
            loseAnim = PM_SaberLockLoseAnim(genemy, result, breakType);
        }
    }
    else { // must be a saberlock that's not between single and single...
        singleVsSingle = false;
        winAnim = PM_SaberLockResultAnim(gent, breakType, saberLockType_t::SABERLOCK_WIN);
        pm->ps->weaponstate = weaponstate_t::WEAPON_FIRING;
        if (genemy && genemy->client) {
            loseAnim = PM_SaberLockResultAnim(genemy, breakType, saberLockType_t::SABERLOCK_LOSE);
            genemy->client->ps.weaponstate = weaponstate_t::WEAPON_READY;
        }
    }

    if (d_saberCombat->integer) {
        Q_Println("{} won saber lock, anim = {}!", gent->NPC_type, BG_AnimName(*winAnim));
        Q_Println("{} lost saber lock, anim = {}!", genemy->NPC_type, BG_AnimName(*loseAnim));
    }

    pm->ps->saberLockTime = genemy->client->ps.saberLockTime = 0;
    pm->ps->saberLockEnemy = genemy->client->ps.saberLockEnemy = ENTITYNUM_NONE;
    pm->ps->saberMoveNext = saberMoveName_t::LS_NONE;
    if (genemy && genemy->client) {
        genemy->client->ps.saberMoveNext = saberMoveName_t::LS_NONE;
    }

    PM_AddEvent(entity_event_t::EV_JUMP);
    if (result == saberLockResult_t::LOCK_STALEMATE) { // no-one won
        G_AddEvent(genemy, entity_event_t::EV_JUMP, 0);
    }
    else {
        if (pm->ps->clientNum) {                                        // an NPC
            pm->ps->saberEventFlags |= saberEventFlags_t::SEF_LOCK_WON; // tell the winner to press the advantage
        }
        // painDebounceTime will stop them from doing anything
        genemy->painDebounceTime = level.time + genemy->client->ps.torsoAnimTimer + 500;
        if (Q_irand(0, 1)) {
            G_AddEvent(genemy, entity_event_t::EV_PAIN, Q_irand(0, 75));
        }
        else {
            if (genemy->NPC) {
                genemy->NPC->blockedSpeechDebounceTime = 0;
            }
            G_AddVoiceEvent(genemy, Q_irand(entity_event_t::EV_PUSHED1, entity_event_t::EV_PUSHED3), 500);
        }
        if (result == saberLockResult_t::LOCK_VICTORY) { // one person won
            if (Q_irand(forcePowerLevels_t::FORCE_LEVEL_1, forcePowerLevels_t::FORCE_LEVEL_2) < pm->ps->forcePowerLevel[forcePowers_t::FP_SABER_OFFENSE]) {
                vec3_t throwDir = {0, 0, 350};
                saberMoveName_t winMove = pm->ps->saberMove;
                if (!singleVsSingle) { // all others have their own super breaks
                    // so it doesn't try to set some other anim below
                    winAnim = std::nullopt;
                }
                else if (winAnim == animNumber_t::BOTH_LK_S_S_S_SB_1_W ||
                         winAnim == animNumber_t::BOTH_LK_S_S_T_SB_1_W) { // doing a superbreak on single-vs-single, don't do the old superbreaks this time
                    // so it doesn't try to set some other anim below
                    winAnim = std::nullopt;
                }
                else { // JK2-style
                    switch (*winAnim) {
                    case animNumber_t::BOTH_A3_T__B_:
                        winAnim = animNumber_t::BOTH_D1_TL___;
                        winMove = saberMoveName_t::LS_D1_TL;
                        // FIXME: mod throwDir?
                        break;
                    case animNumber_t::BOTH_K1_S1_T_:
                        // FIXME: mod throwDir?
                        break;
                    case animNumber_t::BOTH_CWCIRCLEBREAK:
                        // FIXME: mod throwDir?
                        break;
                    case animNumber_t::BOTH_CCWCIRCLEBREAK:
                        winAnim = animNumber_t::BOTH_A1_BR_TL;
                        winMove = saberMoveName_t::LS_A_BR2TL;
                        // FIXME: mod throwDir?
                        break;
                    default:
                        break;
                    }
                    if (winAnim != animNumber_t::BOTH_CCWCIRCLEBREAK) {
                        if ((!genemy->s.number && genemy->health <= 25) // player low on health
                            || (genemy->s.number && genemy->client->NPC_class != class_t::CLASS_KYLE && genemy->client->NPC_class != class_t::CLASS_LUKE &&
                                genemy->client->NPC_class != class_t::CLASS_TAVION && genemy->client->NPC_class != class_t::CLASS_ALORA &&
                                genemy->client->NPC_class != class_t::CLASS_DESANN) // any NPC that's not a boss character
                            || (genemy->s.number && genemy->health <= 50))          // boss character with less than 50 health left
                        {                                                           // possibly knock saber out of hand OR cut hand off!
                            if (Q_irand(0, 25) < victoryStrength && ((!genemy->s.number && genemy->health <= 10) || genemy->s.number)) {
                                NPC_SetAnim(genemy, setAnimParts_t::SETANIM_BOTH, animNumber_t::BOTH_RIGHTHANDCHOPPEDOFF,
                                            setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD); // force this
                                genemy->client->dismembered = false;
                                G_DoDismemberment(genemy, genemy->client->renderInfo.handRPoint, meansOfDeath_t::MOD_SABER, 1000, hitLocation_t::HL_HAND_RT,
                                                  true);
                                G_Damage(genemy, gent, gent, throwDir, genemy->client->renderInfo.handRPoint, genemy->health + 10,
                                         damageFlags_t::DAMAGE_NO_PROTECTION | damageFlags_t::DAMAGE_NO_ARMOR | damageFlags_t::DAMAGE_NO_KNOCKBACK |
                                             damageFlags_t::DAMAGE_NO_HIT_LOC,
                                         meansOfDeath_t::MOD_SABER, hitLocation_t::HL_NONE);

                                PM_SetAnim(pm, setAnimParts_t::SETANIM_BOTH, *winAnim,
                                           setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD);
                                pm->ps->weaponTime = pm->ps->torsoAnimTimer + 500;
                                pm->ps->saberMove = winMove;
                                pm->ps->saberBlocked = saberBlockedType_t::BLOCKED_NONE;
                                pm->ps->weaponstate = weaponstate_t::WEAPON_FIRING;
                                return;
                            }
                        }
                    }
                }
                // else see if we can knock the saber out of their hand
                // FIXME: for now, always disarm the right-hand saber
                if (!Any(genemy->client->ps.saber[0].saberFlags & saberFlags_t::SFL_NOT_DISARMABLE)) {
                    // add disarmBonus into this check
                    victoryStrength += pm->ps->SaberDisarmBonus(0) * 2;
                    if (Any(genemy->client->ps.saber[0].saberFlags & saberFlags_t::SFL_TWO_HANDED) ||
                        (genemy->client->ps.dualSabers &&
                         genemy->client->ps.saber[1].Active())) { // defender gets a bonus for using a 2-handed saber or 2 sabers
                        victoryStrength -= 2;
                    }
                    if (pm->ps->forcePowersActive & Bit(forcePowers_t::FP_RAGE)) {
                        victoryStrength += std::to_underlying(gent->client->ps.forcePowerLevel[forcePowers_t::FP_RAGE]);
                    }
                    else if (pm->ps->forceRageRecoveryTime > pm->cmd.serverTime) {
                        victoryStrength--;
                    }
                    if (genemy->client->ps.forceRageRecoveryTime > pm->cmd.serverTime) {
                        victoryStrength++;
                    }
                    if (Q_irand(0, 10) < victoryStrength) {
                        if (!Any(genemy->client->ps.saber[0].saberFlags & saberFlags_t::SFL_TWO_HANDED) ||
                            !Q_irand(0, 1)) { // if it's a two-handed saber, it has a 50% chance of resisting a disarming
                            WP_SaberLose(genemy, throwDir);
                            if (winAnim) {
                                PM_SetAnim(pm, setAnimParts_t::SETANIM_BOTH, *winAnim,
                                           setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD);
                                pm->ps->weaponTime = pm->ps->torsoAnimTimer;
                                pm->ps->saberMove = winMove;
                                pm->ps->saberBlocked = saberBlockedType_t::BLOCKED_NONE;
                                pm->ps->weaponstate = weaponstate_t::WEAPON_FIRING;
                            }
                        }
                    }
                }
            }
        }
    }
}

int G_SaberLockStrength(gentity_t* gent)
{
    int strength = gent->client->ps.saber[0].lockBonus;
    if (Any(gent->client->ps.saber[0].saberFlags & saberFlags_t::SFL_TWO_HANDED)) {
        strength += 1;
    }
    if (gent->client->ps.dualSabers && gent->client->ps.saber[1].Active()) {
        strength += 1 + gent->client->ps.saber[1].lockBonus;
    }
    if (gent->client->ps.forcePowersActive & Bit(forcePowers_t::FP_RAGE)) {
        strength += std::to_underlying(gent->client->ps.forcePowerLevel[forcePowers_t::FP_RAGE]);
    }
    else if (gent->client->ps.forceRageRecoveryTime > pm->cmd.serverTime) {
        strength--;
    }
    if (gent->s.number >= MAX_CLIENTS) {
        if (gent->client->NPC_class == class_t::CLASS_DESANN || gent->client->NPC_class == class_t::CLASS_LUKE) {
            strength += 5 + Q_irand(0, g_spskill->integer);
        }
        else {
            strength += std::to_underlying(gent->client->ps.forcePowerLevel[forcePowers_t::FP_SABER_OFFENSE]) + Q_irand(0, g_spskill->integer);
            if (gent->NPC) {
                if (Any(gent->NPC->aiFlags & npcAiFlags_t::NPCAI_BOSS_CHARACTER) || Any(gent->NPC->aiFlags & npcAiFlags_t::NPCAI_ROSH) ||
                    gent->client->NPC_class == class_t::CLASS_SHADOWTROOPER) {
                    strength += Q_irand(0, 2);
                }
                else if (Any(gent->NPC->aiFlags & npcAiFlags_t::NPCAI_SUBBOSS_CHARACTER)) {
                    strength += Q_irand(-1, 1);
                }
            }
        }
    }
    else { // player
        strength += std::to_underlying(gent->client->ps.forcePowerLevel[forcePowers_t::FP_SABER_OFFENSE]) + Q_irand(0, g_spskill->integer) + Q_irand(0, 1);
    }
    return strength;
}

bool PM_InSaberLockOld(animNumber_t anim)
{
    switch (anim) {
    case animNumber_t::BOTH_BF2LOCK:
    case animNumber_t::BOTH_BF1LOCK:
    case animNumber_t::BOTH_CWCIRCLELOCK:
    case animNumber_t::BOTH_CCWCIRCLELOCK:
        return true;
    default:
        break;
    }
    return false;
}

bool PM_InSaberLock(animNumber_t anim)
{
    switch (anim) {
    case animNumber_t::BOTH_LK_S_DL_S_L_1:  // lock if I'm using single vs. a dual
    case animNumber_t::BOTH_LK_S_DL_T_L_1:  // lock if I'm using single vs. a dual
    case animNumber_t::BOTH_LK_S_ST_S_L_1:  // lock if I'm using single vs. a staff
    case animNumber_t::BOTH_LK_S_ST_T_L_1:  // lock if I'm using single vs. a staff
    case animNumber_t::BOTH_LK_S_S_S_L_1:   // lock if I'm using single vs. a single and I initiated
    case animNumber_t::BOTH_LK_S_S_T_L_1:   // lock if I'm using single vs. a single and I initiated
    case animNumber_t::BOTH_LK_DL_DL_S_L_1: // lock if I'm using dual vs. dual and I initiated
    case animNumber_t::BOTH_LK_DL_DL_T_L_1: // lock if I'm using dual vs. dual and I initiated
    case animNumber_t::BOTH_LK_DL_ST_S_L_1: // lock if I'm using dual vs. a staff
    case animNumber_t::BOTH_LK_DL_ST_T_L_1: // lock if I'm using dual vs. a staff
    case animNumber_t::BOTH_LK_DL_S_S_L_1:  // lock if I'm using dual vs. a single
    case animNumber_t::BOTH_LK_DL_S_T_L_1:  // lock if I'm using dual vs. a single
    case animNumber_t::BOTH_LK_ST_DL_S_L_1: // lock if I'm using staff vs. dual
    case animNumber_t::BOTH_LK_ST_DL_T_L_1: // lock if I'm using staff vs. dual
    case animNumber_t::BOTH_LK_ST_ST_S_L_1: // lock if I'm using staff vs. a staff and I initiated
    case animNumber_t::BOTH_LK_ST_ST_T_L_1: // lock if I'm using staff vs. a staff and I initiated
    case animNumber_t::BOTH_LK_ST_S_S_L_1:  // lock if I'm using staff vs. a single
    case animNumber_t::BOTH_LK_ST_S_T_L_1:  // lock if I'm using staff vs. a single
    case animNumber_t::BOTH_LK_S_S_S_L_2:
    case animNumber_t::BOTH_LK_S_S_T_L_2:
    case animNumber_t::BOTH_LK_DL_DL_S_L_2:
    case animNumber_t::BOTH_LK_DL_DL_T_L_2:
    case animNumber_t::BOTH_LK_ST_ST_S_L_2:
    case animNumber_t::BOTH_LK_ST_ST_T_L_2:
        return true;
        break;
    default:
        return PM_InSaberLockOld(anim);
        break;
    }
    // return false;
}

extern bool ValidAnimFileIndex(int index);
extern bool G_CheckIncrementLockAnim(animNumber_t anim, saberLockType_t winOrLose);
bool PM_SaberLocked(void)
{
    // FIXME: maybe kick out of saberlock?
    if (pm->ps->saberLockEnemy == ENTITYNUM_NONE) {
        if (PM_InSaberLock(pm->ps->torsoAnim)) { // wtf?  Maybe enemy died?
            PM_SaberLockWinAnim(saberLockResult_t::LOCK_STALEMATE, saberLockType_t::SABERLOCK_BREAK);
        }
        return false;
    }
    gentity_t* gent = pm->gent;
    if (!gent) {
        return false;
    }
    gentity_t* genemy = &g_entities[pm->ps->saberLockEnemy];
    if (!genemy) {
        return false;
    }
    if (PM_InSaberLock(pm->ps->torsoAnim) && PM_InSaberLock(genemy->client->ps.torsoAnim)) {
        if (pm->ps->saberLockTime <= level.time + 500 && pm->ps->saberLockEnemy != ENTITYNUM_NONE) { // lock just ended
            int strength = G_SaberLockStrength(gent);
            int eStrength = G_SaberLockStrength(genemy);
            if (strength > 1 && eStrength > 1 && !Q_irand(0, abs(strength - eStrength) + 1)) { // both knock each other down!
                PM_SaberLockBreak(gent, genemy, saberLockResult_t::LOCK_DRAW, 0);
            }
            else { // both "win"
                PM_SaberLockBreak(gent, genemy, saberLockResult_t::LOCK_STALEMATE, 0);
            }
            return true;
        }
        else if (pm->ps->saberLockTime < level.time) { // done... tie breaker above should have handled this, but...?
            if (PM_InSaberLock(pm->ps->torsoAnim) && pm->ps->torsoAnimTimer > 0) {
                pm->ps->torsoAnimTimer = 0;
            }
            if (PM_InSaberLock(pm->ps->legsAnim) && pm->ps->legsAnimTimer > 0) {
                pm->ps->legsAnimTimer = 0;
            }
            return false;
        }
        else if (Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ATTACK)) {   // holding attack
            if (!Any(pm->ps->pm_flags & pmoveFlags_t::PMF_ATTACK_HELD)) { // tapping
                int remaining = 0;
                if (ValidAnimFileIndex(gent->client->clientInfo.animFileIndex)) {
                    animation_t* anim;
                    float currentFrame, junk2;
                    int curFrame, junk;
                    boneFlags_t junkFlags;
                    int strength = 1;
                    anim = &level.knownAnimFileSets[gent->client->clientInfo.animFileIndex].animations[pm->ps->torsoAnim];

#ifdef _DEBUG
                    bool ret =
#endif
                        gi.G2API_GetBoneAnimIndex(&gent->ghoul2[gent->playerModel], gent->lowerLumbarBone, (cg.time ? cg.time : level.time), &currentFrame,
                                                  &junk, &junk, &junkFlags, &junk2, nullptr);
#ifdef _DEBUG
                    assert(ret); // this would be pretty bad, the below code seems to assume the call succeeds. -gil
#endif
                    strength = G_SaberLockStrength(gent);
                    if (PM_InSaberLockOld(pm->ps->torsoAnim)) { // old locks
                        if (pm->ps->torsoAnim == animNumber_t::BOTH_CCWCIRCLELOCK || pm->ps->torsoAnim == animNumber_t::BOTH_BF2LOCK) {
                            curFrame = Q_floorf(currentFrame) - strength;
                            // drop my frame one
                            if (curFrame <= anim->firstFrame) { // I won!  Break out
                                PM_SaberLockBreak(gent, genemy, saberLockResult_t::LOCK_VICTORY, strength);
                                return true;
                            }
                            else {
                                PM_SetAnimFrame(gent, curFrame, true, true);
                                remaining = curFrame - anim->firstFrame;
                                if (d_saberCombat->integer) {
                                    Q_Println("{} pushing in saber lock, {} frames to go!", gent->NPC_type, remaining);
                                }
                            }
                        }
                        else {
                            curFrame = Q_ceilf(currentFrame) + strength;
                            // advance my frame one
                            if (curFrame >= anim->firstFrame + anim->numFrames) { // I won!  Break out
                                PM_SaberLockBreak(gent, genemy, saberLockResult_t::LOCK_VICTORY, strength);
                                return true;
                            }
                            else {
                                PM_SetAnimFrame(gent, curFrame, true, true);
                                remaining = anim->firstFrame + anim->numFrames - curFrame;
                                if (d_saberCombat->integer) {
                                    Q_Println("{} pushing in saber lock, {} frames to go!", gent->NPC_type, remaining);
                                }
                            }
                        }
                    }
                    else { // new locks
                        if (G_CheckIncrementLockAnim(pm->ps->torsoAnim, saberLockType_t::SABERLOCK_WIN)) {
                            curFrame = Q_ceilf(currentFrame) + strength;
                            // advance my frame one
                            if (curFrame >= anim->firstFrame + anim->numFrames) { // I won!  Break out
                                PM_SaberLockBreak(gent, genemy, saberLockResult_t::LOCK_VICTORY, strength);
                                return true;
                            }
                            else {
                                PM_SetAnimFrame(gent, curFrame, true, true);
                                remaining = anim->firstFrame + anim->numFrames - curFrame;
                                if (d_saberCombat->integer) {
                                    Q_Println("{} pushing in saber lock, {} frames to go!", gent->NPC_type, remaining);
                                }
                            }
                        }
                        else {
                            curFrame = Q_floorf(currentFrame) - strength;
                            // drop my frame one
                            if (curFrame <= anim->firstFrame) { // I won!  Break out
                                PM_SaberLockBreak(gent, genemy, saberLockResult_t::LOCK_VICTORY, strength);
                                return true;
                            }
                            else {
                                PM_SetAnimFrame(gent, curFrame, true, true);
                                remaining = curFrame - anim->firstFrame;
                                if (d_saberCombat->integer) {
                                    Q_Println("{} pushing in saber lock, {} frames to go!", gent->NPC_type, remaining);
                                }
                            }
                        }
                    }
                    if (!Q_irand(0, 2)) {
                        if (pm->ps->clientNum < MAX_CLIENTS) {
                            if (!Q_irand(0, 3)) {
                                PM_AddEvent(entity_event_t::EV_JUMP);
                            }
                            else {
                                PM_AddEvent(Q_irand(entity_event_t::EV_PUSHED1, entity_event_t::EV_PUSHED3));
                            }
                        }
                        else {
                            if (gent->NPC && gent->NPC->blockedSpeechDebounceTime < level.time) {
                                switch (Q_irand(0, 3)) {
                                case 0:
                                    PM_AddEvent(entity_event_t::EV_JUMP);
                                    break;
                                case 1:
                                    PM_AddEvent(Q_irand(entity_event_t::EV_ANGER1, entity_event_t::EV_ANGER3));
                                    gent->NPC->blockedSpeechDebounceTime = level.time + 3000;
                                    break;
                                case 2:
                                    PM_AddEvent(Q_irand(entity_event_t::EV_TAUNT1, entity_event_t::EV_TAUNT3));
                                    gent->NPC->blockedSpeechDebounceTime = level.time + 3000;
                                    break;
                                case 3:
                                    PM_AddEvent(Q_irand(entity_event_t::EV_GLOAT1, entity_event_t::EV_GLOAT3));
                                    gent->NPC->blockedSpeechDebounceTime = level.time + 3000;
                                    break;
                                }
                            }
                        }
                    }
                }
                else {
                    return false;
                }

                if (ValidAnimFileIndex(genemy->client->clientInfo.animFileIndex)) {
                    animation_t* anim;
                    anim = &level.knownAnimFileSets[genemy->client->clientInfo.animFileIndex].animations[genemy->client->ps.torsoAnim];
                    /*
                    float		currentFrame, junk2;
                    int			junk;
                    boneFlags_t			junkFlags;

                    gi.G2API_GetBoneAnimIndex( &genemy->ghoul2[genemy->playerModel], genemy->lowerLumbarBone, (cg.time?cg.time:level.time), &currentFrame,
                    &junk, &junk, &junkFlags, &junk2, nullptr );
                    */

                    if (!Q_irand(0, 2)) {
                        switch (Q_irand(0, 3)) {
                        case 0:
                            G_AddEvent(genemy, entity_event_t::EV_PAIN, Q_floorf((float)genemy->health / genemy->max_health * 100.0f));
                            break;
                        case 1:
                            G_AddVoiceEvent(genemy, Q_irand(entity_event_t::EV_PUSHED1, entity_event_t::EV_PUSHED3), 500);
                            break;
                        case 2:
                            G_AddVoiceEvent(genemy, Q_irand(entity_event_t::EV_CHOKE1, entity_event_t::EV_CHOKE3), 500);
                            break;
                        case 3:
                            G_AddVoiceEvent(genemy, entity_event_t::EV_PUSHFAIL, 2000);
                            break;
                        }
                    }

                    if (PM_InSaberLockOld(genemy->client->ps.torsoAnim)) {
                        if (genemy->client->ps.torsoAnim == animNumber_t::BOTH_CCWCIRCLELOCK || genemy->client->ps.torsoAnim == animNumber_t::BOTH_BF2LOCK) {
                            PM_SetAnimFrame(genemy, anim->firstFrame + anim->numFrames - remaining, true, true);
                        }
                        else {
                            PM_SetAnimFrame(genemy, anim->firstFrame + remaining, true, true);
                        }
                    }
                    else { // new locks
                        //???
                        if (G_CheckIncrementLockAnim(genemy->client->ps.torsoAnim, saberLockType_t::SABERLOCK_LOSE)) {
                            PM_SetAnimFrame(genemy, anim->firstFrame + anim->numFrames - remaining, true, true);
                        }
                        else {
                            PM_SetAnimFrame(genemy, anim->firstFrame + remaining, true, true);
                        }
                    }
                }
            }
        }
        else { // FIXME: other ways out of a saberlock?
               // force-push?  (requires more force power?)
               // kick?  (requires anim ... hit jump key?)
               // roll?
               // backflip?
        }
    }
    else { // something broke us out of it
        if (gent->painDebounceTime > level.time && genemy->painDebounceTime > level.time) {
            PM_SaberLockBreak(gent, genemy, saberLockResult_t::LOCK_DRAW, 0);
        }
        else if (gent->painDebounceTime > level.time) {
            PM_SaberLockBreak(genemy, gent, saberLockResult_t::LOCK_VICTORY, 0);
        }
        else if (genemy->painDebounceTime > level.time) {
            PM_SaberLockBreak(gent, genemy, saberLockResult_t::LOCK_VICTORY, 0);
        }
        else {
            PM_SaberLockBreak(gent, genemy, saberLockResult_t::LOCK_STALEMATE, 0);
        }
    }
    return true;
}

bool G_EnemyInKickRange(gentity_t* self, gentity_t* enemy)
{
    if (!self || !enemy) {
        return false;
    }
    if (Q_fabsf(self->currentOrigin[2] - enemy->currentOrigin[2]) < 32) { // generally at same height
        if (DistanceHorizontal(self->currentOrigin, enemy->currentOrigin) <=
            (STAFF_KICK_RANGE + 8.0f + (self->maxs[0] * 1.5f) + (enemy->maxs[0] * 1.5f))) { // within kicking range!
            return true;
        }
    }
    return false;
}

bool G_CanKickEntity(gentity_t* self, gentity_t* target)
{
    if (target && target->client && !PM_InKnockDown(&target->client->ps) && G_EnemyInKickRange(self, target)) {
        return true;
    }
    return false;
}

float PM_GroundDistance(void)
{
    trace_t tr;
    vec3_t down;

    VectorCopy(pm->ps->origin, down);

    down[2] -= 4096;

    pm->trace(&tr, pm->ps->origin, pm->mins, pm->maxs, down, pm->ps->clientNum, pm->tracemask, EG2_Collision::G2_NOCOLLIDE);

    VectorSubtract(pm->ps->origin, tr.endpos, down);

    return VectorLength(down);
}

float G_GroundDistance(gentity_t* self)
{
    if (!self) { // wtf?!!
        return Q3_INFINITE;
    }
    trace_t tr;
    vec3_t down;

    VectorCopy(self->currentOrigin, down);

    down[2] -= 4096;

    gi.trace(&tr, self->currentOrigin, self->mins, self->maxs, down, self->s.number, self->clipmask, EG2_Collision::G2_NOCOLLIDE);

    VectorSubtract(self->currentOrigin, tr.endpos, down);

    return VectorLength(down);
}

saberMoveName_t G_PickAutoKick(gentity_t* self, gentity_t* enemy, bool storeMove)
{
    saberMoveName_t kickMove = saberMoveName_t::LS_NONE;
    if (!self || !self->client) {
        return saberMoveName_t::LS_NONE;
    }
    if (!enemy) {
        return saberMoveName_t::LS_NONE;
    }
    vec3_t v_fwd, v_rt, enemyDir, fwdAngs = {0, self->client->ps.viewangles[YAW], 0};
    VectorSubtract(enemy->currentOrigin, self->currentOrigin, enemyDir);
    VectorNormalize(enemyDir); // not necessary, I guess, but doesn't happen often
    AngleVectors(fwdAngs, v_fwd, v_rt, nullptr);
    float fDot = DotProduct(enemyDir, v_fwd);
    float rDot = DotProduct(enemyDir, v_rt);
    if (Q_fabsf(rDot) > 0.5f && Q_fabsf(fDot) < 0.5f) { // generally to one side
        if (rDot > 0) {                                 // kick right
            kickMove = saberMoveName_t::LS_KICK_R;
        }
        else { // kick left
            kickMove = saberMoveName_t::LS_KICK_L;
        }
    }
    else if (Q_fabsf(fDot) > 0.5f && Q_fabsf(rDot) < 0.5f) { // generally in front or behind us
        if (fDot > 0) {                                      // kick fwd
            kickMove = saberMoveName_t::LS_KICK_F;
        }
        else { // kick back
            kickMove = saberMoveName_t::LS_KICK_B;
        }
    }
    else { // diagonal to us, kick would miss
    }
    if (kickMove != saberMoveName_t::LS_NONE) {                   // have a valid one to do
        if (self->client->ps.groundEntityNum == ENTITYNUM_NONE) { // if in air, convert kick to an in-air kick
            float gDist = G_GroundDistance(self);
            // let's only allow air kicks if a certain distance from the ground
            // it's silly to be able to do them right as you land.
            // also looks wrong to transition from a non-complete flip anim...
            if ((!PM_FlippingAnim(self->client->ps.legsAnim) || self->client->ps.legsAnimTimer <= 0) && gDist > 64.0f && // strict minimum
                gDist > (-self->client->ps.velocity[2]) - 64.0f // make sure we are high to ground relative to downward velocity as well
            ) {
                switch (kickMove) {
                case saberMoveName_t::LS_KICK_F:
                    kickMove = saberMoveName_t::LS_KICK_F_AIR;
                    break;
                case saberMoveName_t::LS_KICK_B:
                    kickMove = saberMoveName_t::LS_KICK_B_AIR;
                    break;
                case saberMoveName_t::LS_KICK_R:
                    kickMove = saberMoveName_t::LS_KICK_R_AIR;
                    break;
                case saberMoveName_t::LS_KICK_L:
                    kickMove = saberMoveName_t::LS_KICK_L_AIR;
                    break;
                default: // oh well, can't do any other kick move while in-air
                    kickMove = saberMoveName_t::LS_NONE;
                    break;
                }
            }
            else {                                                         // leave it as a normal kick unless we're too high up
                if (gDist > 128.0f || self->client->ps.velocity[2] >= 0) { // off ground, but too close to ground
                    kickMove = saberMoveName_t::LS_NONE;
                }
            }
        }
        if (storeMove) {
            self->client->ps.saberMoveNext = kickMove;
        }
    }
    return kickMove;
}

saberMoveName_t PM_PickAutoKick(gentity_t* enemy)
{
    return G_PickAutoKick(pm->gent, enemy, false);
}

saberMoveName_t G_PickAutoMultiKick(gentity_t* self, bool allowSingles, bool storeMove)
{
    gentity_t* ent;
    gentity_t* entityList[MAX_GENTITIES];
    vec3_t mins, maxs;
    int i, e;
    int radius = ((self->maxs[0] * 1.5f) + (self->maxs[0] * 1.5f) + STAFF_KICK_RANGE + 24.0f); // a little wide on purpose
    vec3_t center;
    saberMoveName_t kickMove, bestKick = saberMoveName_t::LS_NONE;
    float distToEnt, bestDistToEnt = Q3_INFINITE;
    gentity_t* bestEnt = nullptr;
    int enemiesFront = 0;
    int enemiesBack = 0;
    int enemiesRight = 0;
    int enemiesLeft = 0;
    int enemiesSpin = 0;

    if (!self || !self->client) {
        return saberMoveName_t::LS_NONE;
    }

    VectorCopy(self->currentOrigin, center);

    for (i = 0; i < 3; i++) {
        mins[i] = center[i] - radius;
        maxs[i] = center[i] + radius;
    }

    int numListedEntities = gi.EntitiesInBox(mins, maxs, entityList, MAX_GENTITIES);

    for (e = 0; e < numListedEntities; e++) {
        ent = entityList[e];

        if (ent == self)
            continue;
        if (ent->owner == self)
            continue;
        if (!(ent->inuse))
            continue;
        // not a client?
        if (!ent->client)
            continue;
        // ally?
        if (ent->client->playerTeam == self->client->playerTeam)
            continue;
        // dead?
        if (ent->health <= 0)
            continue;
        // too far?
        distToEnt = DistanceSquared(ent->currentOrigin, center);
        if (distToEnt > (radius * radius))
            continue;
        kickMove = G_PickAutoKick(self, ent, false);
        if (kickMove == saberMoveName_t::LS_KICK_F_AIR || kickMove == saberMoveName_t::LS_KICK_B_AIR || kickMove == saberMoveName_t::LS_KICK_R_AIR ||
            kickMove == saberMoveName_t::LS_KICK_L_AIR) { // in air?  Can't do multikicks
        }
        else {
            switch (kickMove) {
            case saberMoveName_t::LS_KICK_F:
                enemiesFront++;
                break;
            case saberMoveName_t::LS_KICK_B:
                enemiesBack++;
                break;
            case saberMoveName_t::LS_KICK_R:
                enemiesRight++;
                break;
            case saberMoveName_t::LS_KICK_L:
                enemiesLeft++;
                break;
            default:
                enemiesSpin++;
                break;
            }
        }
        if (allowSingles) {
            if (kickMove != saberMoveName_t::LS_NONE && distToEnt < bestDistToEnt) {
                bestKick = kickMove;
                bestEnt = ent;
            }
        }
    }
    kickMove = saberMoveName_t::LS_NONE;
    if (self->client->ps.groundEntityNum != ENTITYNUM_NONE) {                                                 // can't do the multikicks in air
        if (enemiesFront && enemiesBack && (enemiesFront + enemiesBack) - (enemiesRight + enemiesLeft) > 1) { // more enemies in front/back than left/right
            kickMove = saberMoveName_t::LS_KICK_BF;
        }
        else if (enemiesRight && enemiesLeft &&
                 (enemiesRight + enemiesLeft) - (enemiesFront + enemiesBack) > 1) { // more enemies on left & right than front/back
            kickMove = saberMoveName_t::LS_KICK_RL;
        }
        else if ((enemiesFront || enemiesBack) && (enemiesRight || enemiesLeft)) { // at least 2 enemies around us, not aligned
            kickMove = saberMoveName_t::LS_KICK_S;
        }
        else if (enemiesSpin > 1) { // at least 2 enemies around us, not aligned
            kickMove = saberMoveName_t::LS_KICK_S;
        }
    }
    if (kickMove == saberMoveName_t::LS_NONE && bestKick != saberMoveName_t::LS_NONE) { // no good multi-kick move, but we do have a nice single-kick we found
        kickMove = bestKick;
        // get mad at him so he knows he's being targetted
        if ((self->s.number < MAX_CLIENTS || G_ControlledByPlayer(self)) && bestEnt != nullptr) { // player
            G_SetEnemy(self, bestEnt);
        }
    }
    if (kickMove != saberMoveName_t::LS_NONE) {
        if (storeMove) {
            self->client->ps.saberMoveNext = kickMove;
        }
    }
    return kickMove;
}

bool PM_PickAutoMultiKick(bool allowSingles)
{
    saberMoveName_t kickMove = G_PickAutoMultiKick(pm->gent, allowSingles, false);
    if (kickMove != saberMoveName_t::LS_NONE) {
        PM_SetSaberMove(kickMove);
        return true;
    }
    return false;
}

bool PM_SaberThrowable(void)
{
    // ugh, hard-coding this is bad...
    if (pm->ps->saberAnimLevel == saber_styles_t::SS_STAFF) {
        return false;
    }

    if (!Any(pm->ps->saber[0].saberFlags & saberFlags_t::SFL_NOT_THROWABLE)) { // yes, this saber is always throwable
        return true;
    }

    // saber is not normally throwable
    if (Any(pm->ps->saber[0].saberFlags & saberFlags_t::SFL_SINGLE_BLADE_THROWABLE)) { // it is throwable if only one blade is on
        if (pm->ps->saber[0].numBlades > 1) {                                          // it has more than one blade
            int numBladesActive = 0;
            for (int i = 0; i < pm->ps->saber[0].numBlades; i++) {
                if (pm->ps->saber[0].blade[i].active) {
                    numBladesActive++;
                }
            }
            if (numBladesActive == 1) { // only 1 blade is on
                return true;
            }
        }
    }
    // nope, can't throw it
    return false;
}

bool PM_CheckAltKickAttack(void)
{
    if (Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ALT_ATTACK) &&
        (!Any(pm->ps->pm_flags & pmoveFlags_t::PMF_ALT_ATTACK_HELD) || PM_SaberInReturn(pm->ps->saberMove)) &&
        (!PM_FlippingAnim(pm->ps->legsAnim) || pm->ps->legsAnimTimer <= 250) && (!PM_SaberThrowable()) && pm->ps->SaberActive() &&
        !Any(pm->ps->saber[0].saberFlags & saberFlags_t::SFL_NO_KICKS)                             // okay to do kicks with this saber
        && (!pm->ps->dualSabers || !Any(pm->ps->saber[1].saberFlags & saberFlags_t::SFL_NO_KICKS)) // okay to do kicks with this saber
    ) {
        return true;
    }
    return false;
}

bool PM_CheckUpsideDownAttack(void)
{
    if (pm->ps->saberMove != saberMoveName_t::LS_READY) {
        return false;
    }
    if (!Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ATTACK)) {
        return false;
    }
    if (pm->ps->saberAnimLevel < saber_styles_t::SS_FAST || pm->ps->saberAnimLevel > saber_styles_t::SS_STRONG) {
        return false;
    }
    if ((pm->ps->clientNum >= MAX_CLIENTS && !PM_ControlledByPlayer())) { // FIXME: check ranks?
        return false;
    }
    // FIXME: enemy below
    // FIXME: more than 64 off ground
    if (!g_debugMelee->integer) { // hmm, can't get this to work quite the way we wanted... secret move, then!
        return false;
    }

    switch (pm->ps->legsAnim) {
    case animNumber_t::BOTH_WALL_RUN_RIGHT_FLIP:
    case animNumber_t::BOTH_WALL_RUN_LEFT_FLIP:
    case animNumber_t::BOTH_WALL_FLIP_RIGHT:
    case animNumber_t::BOTH_WALL_FLIP_LEFT:
    case animNumber_t::BOTH_FLIP_BACK1:
    case animNumber_t::BOTH_FLIP_BACK2:
    case animNumber_t::BOTH_FLIP_BACK3:
    case animNumber_t::BOTH_WALL_FLIP_BACK1:
    case animNumber_t::BOTH_ALORA_FLIP_B:
    // JKA
    case animNumber_t::BOTH_FORCEWALLRUNFLIP_END: {
        float animLength = PM_AnimLength(pm->gent->client->clientInfo.animFileIndex, pm->ps->legsAnim);
        float elapsedTime = (float)(animLength - pm->ps->legsAnimTimer);
        float midPoint = animLength / 2.0f;
        if (elapsedTime < midPoint - 100.0f ||
            elapsedTime > midPoint + 100.0f) { // only a 200ms window (in middle of anim) of opportunity to do this move in these anims
            return false;
        }
    }
        // NOTE: falls through on purpose
    case animNumber_t::BOTH_FLIP_HOLD7:
        pm->ps->pm_flags |= pmoveFlags_t::PMF_SLOW_MO_FALL;
        PM_SetSaberMove(saberMoveName_t::LS_UPSIDE_DOWN_ATTACK);
        return true;
        break;
    default:
        break;
    }
    return false;
}

bool PM_SaberMoveOkayForKata(void)
{
    if (g_saberNewControlScheme->integer) {
        if (pm->ps->saberMove == saberMoveName_t::LS_READY // not doing anything
            || PM_SaberInReflect(pm->ps->saberMove))       // interrupt a projectile blocking move
        {
            return true;
        }
        else {
            return false;
        }
    }
    else {                                                                                         // old control scheme, allow it to interrupt a start or ready
        if (pm->ps->saberMove == saberMoveName_t::LS_READY || PM_SaberInReflect(pm->ps->saberMove) // interrupt a projectile blocking move
            || PM_SaberInStart(pm->ps->saberMove)) {
            return true;
        }
        else {
            return false;
        }
    }
}

bool PM_CanDoKata(void)
{
    if (PM_InSecondaryStyle()) {
        return false;
    }
    if (!pm->ps->saberInFlight // not throwing saber
        && PM_SaberMoveOkayForKata()
        /*
        && pm->ps->saberAnimLevel >= saber_styles_t::SS_FAST//fast, med or strong style
        && pm->ps->saberAnimLevel <= saber_styles_t::SS_STRONG//FIXME: Tavion, too?
        */
        && pm->ps->groundEntityNum != ENTITYNUM_NONE           // not in the air
        && Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ATTACK) // pressing attack
        && pm->cmd.forwardmove >= 0                            // not moving back (used to be !pm->cmd.forwardmove)
        && !pm->cmd.rightmove                                  // not moving r/l
        && pm->cmd.upmove <= 0                                 // not jumping...?
        && G_TryingKataAttack(pm->gent, &pm->cmd) /*Any(pm->cmd.buttons&buttonFlags_t::BUTTON_FORCE_FOCUS)*/ // holding focus
        && G_EnoughPowerForSpecialMove(pm->ps->forcePower, SABER_ALT_ATTACK_POWER,
                                       true) /*pm->ps->forcePower >= SABER_ALT_ATTACK_POWER*/) // SINGLE_SPECIAL_POWER )// have enough power
    {                                                                                          // FIXME: check rage, etc...
        return true;
    }
    return false;
}

void PM_SaberDroidWeapon(void)
{
    // make weapon function
    if (pm->ps->weaponTime > 0) {
        pm->ps->weaponTime -= pml.msec;
        if (pm->ps->weaponTime <= 0) {
            pm->ps->weaponTime = 0;
        }
    }

    // Now we react to a block action by the player's lightsaber.
    if (pm->ps->saberBlocked != saberBlockedType_t::BLOCKED_NONE) {
        switch (pm->ps->saberBlocked) {
        case saberBlockedType_t::BLOCKED_PARRY_BROKEN:
            PM_SetAnim(pm, setAnimParts_t::SETANIM_BOTH, Q_irand(animNumber_t::BOTH_PAIN1, animNumber_t::BOTH_PAIN3),
                       setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD);
            pm->ps->weaponTime = pm->ps->legsAnimTimer;
            break;
        case saberBlockedType_t::BLOCKED_ATK_BOUNCE:
            PM_SetAnim(pm, setAnimParts_t::SETANIM_BOTH, Q_irand(animNumber_t::BOTH_PAIN1, animNumber_t::BOTH_PAIN3),
                       setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD);
            pm->ps->weaponTime = pm->ps->legsAnimTimer;
            break;
        case saberBlockedType_t::BLOCKED_UPPER_RIGHT:
        case saberBlockedType_t::BLOCKED_UPPER_RIGHT_PROJ:
        case saberBlockedType_t::BLOCKED_LOWER_RIGHT:
        case saberBlockedType_t::BLOCKED_LOWER_RIGHT_PROJ:
            PM_SetAnim(pm, setAnimParts_t::SETANIM_BOTH, animNumber_t::BOTH_P1_S1_TR,
                       setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD);
            pm->ps->legsAnimTimer += Q_irand(200, 1000);
            pm->ps->weaponTime = pm->ps->legsAnimTimer;
            break;
        case saberBlockedType_t::BLOCKED_UPPER_LEFT:
        case saberBlockedType_t::BLOCKED_UPPER_LEFT_PROJ:
        case saberBlockedType_t::BLOCKED_LOWER_LEFT:
        case saberBlockedType_t::BLOCKED_LOWER_LEFT_PROJ:
            PM_SetAnim(pm, setAnimParts_t::SETANIM_BOTH, animNumber_t::BOTH_P1_S1_TL,
                       setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD);
            pm->ps->legsAnimTimer += Q_irand(200, 1000);
            pm->ps->weaponTime = pm->ps->legsAnimTimer;
            break;
        case saberBlockedType_t::BLOCKED_TOP:
        case saberBlockedType_t::BLOCKED_TOP_PROJ:
            PM_SetAnim(pm, setAnimParts_t::SETANIM_BOTH, animNumber_t::BOTH_P1_S1_T_,
                       setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD);
            pm->ps->legsAnimTimer += Q_irand(200, 1000);
            pm->ps->weaponTime = pm->ps->legsAnimTimer;
            break;
        default:
            pm->ps->saberBlocked = saberBlockedType_t::BLOCKED_NONE;
            break;
        }

        pm->ps->saberBlocked = saberBlockedType_t::BLOCKED_NONE;
        pm->ps->saberBounceMove = saberMoveName_t::LS_NONE;
        pm->ps->weaponstate = weaponstate_t::WEAPON_READY;

        // Done with block, so stop these active weapon branches.
        return;
    }
}

void PM_TryGrab(void)
{
    if (pm->ps->groundEntityNum != ENTITYNUM_NONE
        //&& !pm->ps->saberInFlight
        && pm->ps->weaponTime <= 0) //< 200 )
    {
        PM_SetAnim(pm, setAnimParts_t::SETANIM_BOTH, animNumber_t::BOTH_KYLE_GRAB, setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD);
        pm->ps->torsoAnimTimer += 200;
        pm->ps->weaponTime = pm->ps->torsoAnimTimer;
        pm->ps->saberMove = pm->ps->saberMoveNext = saberMoveName_t::LS_READY;
        VectorClear(pm->ps->velocity);
        VectorClear(pm->ps->moveDir);
        pm->cmd.rightmove = pm->cmd.forwardmove = pm->cmd.upmove = 0;
        if (pm->gent) {
            pm->gent->painDebounceTime = level.time + pm->ps->torsoAnimTimer;
        }
        pm->ps->SaberDeactivate();
    }
}

void PM_TryAirKick(saberMoveName_t kickMove)
{
    if (pm->ps->groundEntityNum < ENTITYNUM_NONE) { // just do it
        PM_SetSaberMove(kickMove);
    }
    else {
        float gDist = PM_GroundDistance();
        // let's only allow air kicks if a certain distance from the ground
        // it's silly to be able to do them right as you land.
        // also looks wrong to transition from a non-complete flip anim...
        if ((!PM_FlippingAnim(pm->ps->legsAnim) || pm->ps->legsAnimTimer <= 0) && gDist > 64.0f && // strict minimum
            gDist > (-pm->ps->velocity[2]) - 64.0f // make sure we are high to ground relative to downward velocity as well
        ) {
            PM_SetSaberMove(kickMove);
        }
        else {                                                // leave it as a normal kick unless we're too high up
            if (gDist > 128.0f || pm->ps->velocity[2] >= 0) { // off ground, but too close to ground
            }
            else { // high close enough to ground to do a normal kick, convert it
                switch (kickMove) {
                case saberMoveName_t::LS_KICK_F_AIR:
                    PM_SetSaberMove(saberMoveName_t::LS_KICK_F);
                    break;
                case saberMoveName_t::LS_KICK_B_AIR:
                    PM_SetSaberMove(saberMoveName_t::LS_KICK_B);
                    break;
                case saberMoveName_t::LS_KICK_R_AIR:
                    PM_SetSaberMove(saberMoveName_t::LS_KICK_R);
                    break;
                case saberMoveName_t::LS_KICK_L_AIR:
                    PM_SetSaberMove(saberMoveName_t::LS_KICK_L);
                    break;
                default:
                    break;
                }
            }
        }
    }
}

void PM_CheckKick(void)
{
    if (!PM_KickMove(pm->ps->saberMove)                      // not already in a kick
        && !Any(pm->ps->pm_flags & pmoveFlags_t::PMF_DUCKED) // not ducked
        && (pm->cmd.upmove >= 0))                            // not trying to duck
    {                                                        // player kicks
        // FIXME: only if forcePowers_t::FP_SABER_OFFENSE >= 3
        if (pm->cmd.rightmove) {         // kick to side
            if (pm->cmd.rightmove > 0) { // kick right
                if (pm->ps->groundEntityNum == ENTITYNUM_NONE || pm->cmd.upmove > 0) {
                    PM_TryAirKick(saberMoveName_t::LS_KICK_R_AIR);
                }
                else {
                    PM_SetSaberMove(saberMoveName_t::LS_KICK_R);
                }
            }
            else { // kick left
                if (pm->ps->groundEntityNum == ENTITYNUM_NONE || pm->cmd.upmove > 0) {
                    PM_TryAirKick(saberMoveName_t::LS_KICK_L_AIR);
                }
                else {
                    PM_SetSaberMove(saberMoveName_t::LS_KICK_L);
                }
            }
            pm->cmd.rightmove = 0;
        }
        else if (pm->cmd.forwardmove) {    // kick front/back
            if (pm->cmd.forwardmove > 0) { // kick fwd
                if (pm->ps->groundEntityNum == ENTITYNUM_NONE || pm->cmd.upmove > 0) {
                    PM_TryAirKick(saberMoveName_t::LS_KICK_F_AIR);
                }
                /*
                else if ( pm->ps->weapon == weapon_t::WP_SABER
                    && pm->ps->saberAnimLevel == saber_styles_t::SS_STAFF
                    && pm->gent
                    && G_CheckEnemyPresence( pm->gent, direction_t::DIR_FRONT, 64, 0.8f ) )
                {//FIXME: don't jump while doing this move and don't do this move if in air
                    PM_SetSaberMove( saberMoveName_t::LS_HILT_BASH );
                }
                */
                else {
                    PM_SetSaberMove(saberMoveName_t::LS_KICK_F);
                }
            }
            else if (pm->ps->groundEntityNum == ENTITYNUM_NONE || pm->cmd.upmove > 0) {
                PM_TryAirKick(saberMoveName_t::LS_KICK_B_AIR);
            }
            else { // kick back
                PM_SetSaberMove(saberMoveName_t::LS_KICK_B);
            }
            pm->cmd.forwardmove = 0;
        }
        else if (pm->gent && pm->gent->enemy && G_CanKickEntity(pm->gent, pm->gent->enemy)) { // auto-pick?
            if (                                                                              /*Any(pm->ps->pm_flags&pmoveFlags_t::PMF_ALT_ATTACK_HELD)
                                                                                             && Any(pm->cmd.buttons&buttonFlags_t::BUTTON_ATTACK)
                                                                                             &&*/
                PM_PickAutoMultiKick(false)) {                                                // kicked!
                if (pm->ps->saberMove == saberMoveName_t::LS_KICK_RL) {                       // just pull back
                    if (d_slowmodeath->integer > 3) {
                        G_StartMatrixEffect(pm->gent, matrixEffectFlags_t::MEF_NO_SPIN, pm->ps->legsAnimTimer + 500);
                    }
                }
                else { // normal spin
                    if (d_slowmodeath->integer > 3) {
                        G_StartMatrixEffect(pm->gent, matrixEffectFlags_t::MEF_NONE, pm->ps->legsAnimTimer + 500);
                    }
                }
                if (pm->ps->groundEntityNum == ENTITYNUM_NONE &&
                    (pm->ps->saberMove == saberMoveName_t::LS_KICK_S || pm->ps->saberMove == saberMoveName_t::LS_KICK_BF ||
                     pm->ps->saberMove == saberMoveName_t::LS_KICK_RL)) { // in the air and doing a jump-kick, which is a ground anim, so....
                    // cut z velocity...?
                    pm->ps->velocity[2] = 0;
                }
                pm->cmd.upmove = 0;
            }
            else {
                saberMoveName_t kickMove = PM_PickAutoKick(pm->gent->enemy);
                if (kickMove != saberMoveName_t::LS_NONE) { // Matrix?
                    PM_SetSaberMove(kickMove);
                    matrixEffectFlags_t meFlags = matrixEffectFlags_t::MEF_NONE;
                    switch (kickMove) {
                    case saberMoveName_t::LS_KICK_B:     // just pull back
                    case saberMoveName_t::LS_KICK_B_AIR: // just pull back
                        meFlags = matrixEffectFlags_t::MEF_NO_SPIN;
                        break;
                    case saberMoveName_t::LS_KICK_L:     // spin to the left
                    case saberMoveName_t::LS_KICK_L_AIR: // spin to the left
                        meFlags = matrixEffectFlags_t::MEF_REVERSE_SPIN;
                        break;
                    default:
                        break;
                    }
                    if (d_slowmodeath->integer > 3) {
                        G_StartMatrixEffect(pm->gent, meFlags, pm->ps->legsAnimTimer + 500);
                    }
                }
            }
        }
        else {
            if (PM_PickAutoMultiKick(true)) {
                matrixEffectFlags_t meFlags = matrixEffectFlags_t::MEF_NONE;
                switch (pm->ps->saberMove) {
                case saberMoveName_t::LS_KICK_RL:    // just pull back
                case saberMoveName_t::LS_KICK_B:     // just pull back
                case saberMoveName_t::LS_KICK_B_AIR: // just pull back
                    meFlags = matrixEffectFlags_t::MEF_NO_SPIN;
                    break;
                case saberMoveName_t::LS_KICK_L:     // spin to the left
                case saberMoveName_t::LS_KICK_L_AIR: // spin to the left
                    meFlags = matrixEffectFlags_t::MEF_REVERSE_SPIN;
                    break;
                default:
                    break;
                }
                if (d_slowmodeath->integer > 3) {
                    G_StartMatrixEffect(pm->gent, meFlags, pm->ps->legsAnimTimer + 500);
                }
                if (pm->ps->groundEntityNum == ENTITYNUM_NONE &&
                    (pm->ps->saberMove == saberMoveName_t::LS_KICK_S || pm->ps->saberMove == saberMoveName_t::LS_KICK_BF ||
                     pm->ps->saberMove == saberMoveName_t::LS_KICK_RL)) { // in the air and doing a jump-kick, which is a ground anim, so....
                    // cut z velocity...?
                    pm->ps->velocity[2] = 0;
                }
                pm->cmd.upmove = 0;
            }
        }
    }
}

void PM_CheckClearSaberBlock(void)
{
    if (pm->ps->clientNum < MAX_CLIENTS || PM_ControlledByPlayer()) { // player
        if (pm->ps->saberBlocked >= saberBlockedType_t::BLOCKED_UPPER_RIGHT_PROJ &&
            pm->ps->saberBlocked <= saberBlockedType_t::BLOCKED_TOP_PROJ) {                 // blocking a projectile
            if (pm->ps->forcePowerDebounce[forcePowers_t::FP_SABER_DEFENSE] < level.time) { // block is done or breaking out of it with an attack
                pm->ps->weaponTime = 0;
                pm->ps->saberBlocked = saberBlockedType_t::BLOCKED_NONE;
            }
            else if (Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ATTACK)) { // block is done or breaking out of it with an attack
                pm->ps->weaponTime = 0;
                pm->ps->saberBlocked = saberBlockedType_t::BLOCKED_NONE;
            }
        }
        else if (pm->ps->saberBlocked == saberBlockedType_t::BLOCKED_UPPER_LEFT &&
                 pm->ps->powerups[powerup_t::PW_SHOCKED] > level.time) { // probably blocking lightning
            if (Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ATTACK)) {   // trying to attack
                // allow the attack
                pm->ps->weaponTime = 0;
                pm->ps->saberBlocked = saberBlockedType_t::BLOCKED_NONE;
            }
        }
    }
}

bool PM_SaberBlocking(void)
{
    // Now we react to a block action by the player's lightsaber.
    if (pm->ps->saberBlocked != saberBlockedType_t::BLOCKED_NONE) {
        if (pm->ps->saberMove > saberMoveName_t::LS_PUTAWAY && pm->ps->saberMove <= saberMoveName_t::LS_A_BL2TR &&
            pm->ps->saberBlocked != saberBlockedType_t::BLOCKED_PARRY_BROKEN &&
            (pm->ps->saberBlocked < saberBlockedType_t::BLOCKED_UPPER_RIGHT_PROJ ||
             pm->ps->saberBlocked > saberBlockedType_t::BLOCKED_TOP_PROJ)) //&& Q_irand( 0, 2 )
        {                                                                  // we parried another lightsaber while attacking, so treat it as a bounce
            pm->ps->saberBlocked = saberBlockedType_t::BLOCKED_ATK_BOUNCE;
        }
        else if (pm->ps->clientNum < MAX_CLIENTS || PM_ControlledByPlayer()) // player
        {
            if (pm->ps->saberBlocked >= saberBlockedType_t::BLOCKED_UPPER_RIGHT_PROJ &&
                pm->ps->saberBlocked <= saberBlockedType_t::BLOCKED_TOP_PROJ) { // blocking a projectile
                if (Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ATTACK)) {      // trying to attack
                    if (pm->ps->saberMove == saberMoveName_t::LS_READY ||
                        PM_SaberInReflect(pm->ps->saberMove)) { // not already busy or already in projectile deflection
                        // trying to attack during projectile blocking, so do the attack instead
                        pm->ps->saberBlocked = saberBlockedType_t::BLOCKED_NONE;
                        pm->ps->saberBounceMove = saberMoveName_t::LS_NONE;
                        pm->ps->weaponstate = weaponstate_t::WEAPON_READY;
                        if (PM_SaberInReflect(pm->ps->saberMove) && pm->ps->weaponTime > 0) { // interrupt the current deflection move
                            pm->ps->weaponTime = 0;
                        }
                        return false;
                    }
                }
            }
        }
        /*
        else if ( Any(pm->cmd.buttons&buttonFlags_t::BUTTON_ATTACK)
            && pm->ps->saberBlocked >= saberBlockedType_t::BLOCKED_UPPER_RIGHT
            && pm->ps->saberBlocked <= saberBlockedType_t::BLOCKED_TOP
            && !PM_SaberInKnockaway( pm->ps->saberBounceMove ) )
        {//if hitting attack during a parry (not already a knockaway)
            if ( pm->ps->forcePowerLevel[forcePowers_t::FP_SABER_DEFENSE] > forcePowerLevels_t::FORCE_LEVEL_2 )
            {//have high saber defense, turn the parry into a knockaway?
                //FIXME: this could actually be bad for us...?  Leaves us open
                pm->ps->saberBounceMove = PM_KnockawayForParry( pm->ps->saberBlocked );
            }
        }
        */

        if (pm->ps->saberBlocked != saberBlockedType_t::BLOCKED_ATK_BOUNCE) { // can't attack for twice whatever your skill level's parry debounce time is
            if (pm->ps->clientNum == 0 || PM_ControlledByPlayer()) {          // player
                if (pm->ps->forcePowerLevel[forcePowers_t::FP_SABER_DEFENSE] <= forcePowerLevels_t::FORCE_LEVEL_1) {
                    pm->ps->weaponTime = parryDebounce[pm->ps->forcePowerLevel[forcePowers_t::FP_SABER_DEFENSE]];
                }
            }
            else { // NPC
                // pm->ps->weaponTime = parryDebounce[pm->ps->forcePowerLevel[forcePowers_t::FP_SABER_DEFENSE]] * 2;
                if (pm->gent) {
                    pm->ps->weaponTime = Jedi_ReCalcParryTime(pm->gent, evasionType_t::EVASION_PARRY);
                }
                else { // WTF???
                    pm->ps->weaponTime = parryDebounce[pm->ps->forcePowerLevel[forcePowers_t::FP_SABER_DEFENSE]] * 2;
                }
            }
        }
        switch (pm->ps->saberBlocked) {
        case saberBlockedType_t::BLOCKED_PARRY_BROKEN:
            // whatever parry we were is in now broken, play the appropriate knocked-away anim
            {
                saberMoveName_t nextMove;
                if (PM_SaberInBrokenParry(pm->ps->saberBounceMove)) { // already have one...?
                    nextMove = pm->ps->saberBounceMove;
                }
                else {
                    nextMove = PM_BrokenParryForParry(pm->ps->saberMove);
                }
                if (nextMove != saberMoveName_t::LS_NONE) {
                    PM_SetSaberMove(nextMove);
                    pm->ps->weaponTime = pm->ps->torsoAnimTimer;
                }
                else { // Maybe in a knockaway?
                }
                // pm->ps->saberBounceMove = saberMoveName_t::LS_NONE;
            }
            break;
        case saberBlockedType_t::BLOCKED_ATK_BOUNCE:
            // If there is absolutely no blocked move in the chart, don't even mess with the animation.
            // OR if we are already in a block or parry.
            if (pm->ps->saberMove >=
                saberMoveName_t::LS_T1_BR__R /*LS_BOUNCE_TOP*/) //|| saberMoveData[pm->ps->saberMove].bounceMove == saberMoveName_t::LS_NONE )
            {                                                   // an actual bounce?  Other bounces before this are actually transitions?
                pm->ps->saberBlocked = saberBlockedType_t::BLOCKED_NONE;
            }
            else if (PM_SaberInBounce(pm->ps->saberMove) ||
                     !PM_SaberInAttack(pm->ps->saberMove)) { // already in the bounce, go into an attack or transition to ready.. should never get here since
                                                             // can't be blocked in a bounce!
                saberMoveName_t nextMove;

                if (Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ATTACK)) { // transition to a new attack
                    if (pm->ps->clientNum && !PM_ControlledByPlayer()) {   // NPC
                        nextMove = saberMoveData[pm->ps->saberMove].chain_attack;
                    }
                    else { // player
                        saberQuadrant_t newQuad = PM_SaberMoveQuadrantForMovement(&pm->cmd);
                        while (
                            newQuad ==
                            saberMoveData[pm->ps->saberMove].startQuad) { // player is still in same attack quad, don't repeat that attack because it looks bad,
                            // FIXME: try to pick one that might look cool?
                            newQuad = Q_irand(saberQuadrant_t::Q_BR, saberQuadrant_t::Q_BL);
                            // FIXME: sanity check, just in case?
                        } // else player is switching up anyway, take the new attack dir
                        nextMove = transitionMove[saberMoveData[pm->ps->saberMove].startQuad][newQuad];
                    }
                }
                else {                                                   // return to ready
                    if (pm->ps->clientNum && !PM_ControlledByPlayer()) { // NPC
                        nextMove = saberMoveData[pm->ps->saberMove].chain_idle;
                    }
                    else { // player
                        if (saberMoveData[pm->ps->saberMove].startQuad == saberQuadrant_t::Q_T) {
                            nextMove = saberMoveName_t::LS_R_BL2TR;
                        }
                        else if (saberMoveData[pm->ps->saberMove].startQuad < saberQuadrant_t::Q_T) {
                            nextMove = saberMoveName_t::LS_R_TL2BR + (saberMoveData[pm->ps->saberMove].startQuad - saberQuadrant_t::Q_BR);
                        }
                        else // if ( saberMoveData[pm->ps->saberMove].startQuad > saberQuadrant_t::Q_T )
                        {
                            nextMove = saberMoveName_t::LS_R_BR2TL + (saberMoveData[pm->ps->saberMove].startQuad - saberQuadrant_t::Q_TL);
                        }
                    }
                }
                PM_SetSaberMove(nextMove);
                pm->ps->weaponTime = pm->ps->torsoAnimTimer;
            }
            else { // start the bounce move
                saberMoveName_t bounceMove;
                if (pm->ps->saberBounceMove != saberMoveName_t::LS_NONE) {
                    bounceMove = pm->ps->saberBounceMove;
                }
                else {
                    bounceMove = PM_SaberBounceForAttack(pm->ps->saberMove);
                }
                PM_SetSaberMove(bounceMove);
                pm->ps->weaponTime = pm->ps->torsoAnimTimer;
            }
            // clear the saberBounceMove
            // pm->ps->saberBounceMove = saberMoveName_t::LS_NONE;

            if (cg_debugSaber.integer >= 2) {
                Q_Println("Saber Block: Bounce");
            }
            break;
        case saberBlockedType_t::BLOCKED_UPPER_RIGHT:
            if (pm->ps->saberBounceMove != saberMoveName_t::LS_NONE) {
                PM_SetSaberMove(pm->ps->saberBounceMove);
                // pm->ps->saberBounceMove = saberMoveName_t::LS_NONE;
                pm->ps->weaponTime = pm->ps->torsoAnimTimer;
            }
            else {
                PM_SetSaberMove(saberMoveName_t::LS_PARRY_UR);
            }

            if (cg_debugSaber.integer >= 2) {
                Q_Println("Saber Block: Parry UR");
            }
            break;
        case saberBlockedType_t::BLOCKED_UPPER_RIGHT_PROJ:
            PM_SetSaberMove(saberMoveName_t::LS_REFLECT_UR);

            if (cg_debugSaber.integer >= 2) {
                Q_Println("Saber Block: Deflect UR");
            }
            break;
        case saberBlockedType_t::BLOCKED_UPPER_LEFT:
            if (pm->ps->saberBounceMove != saberMoveName_t::LS_NONE) {
                PM_SetSaberMove(pm->ps->saberBounceMove);
                // pm->ps->saberBounceMove = saberMoveName_t::LS_NONE;
                pm->ps->weaponTime = pm->ps->torsoAnimTimer;
            }
            else {
                PM_SetSaberMove(saberMoveName_t::LS_PARRY_UL);
            }

            if (cg_debugSaber.integer >= 2) {
                Q_Println("Saber Block: Parry UL");
            }
            break;
        case saberBlockedType_t::BLOCKED_UPPER_LEFT_PROJ:
            PM_SetSaberMove(saberMoveName_t::LS_REFLECT_UL);

            if (cg_debugSaber.integer >= 2) {
                Q_Println("Saber Block: Deflect UL");
            }
            break;
        case saberBlockedType_t::BLOCKED_LOWER_RIGHT:
            if (pm->ps->saberBounceMove != saberMoveName_t::LS_NONE) {
                PM_SetSaberMove(pm->ps->saberBounceMove);
                // pm->ps->saberBounceMove = saberMoveName_t::LS_NONE;
                pm->ps->weaponTime = pm->ps->torsoAnimTimer;
            }
            else {
                PM_SetSaberMove(saberMoveName_t::LS_PARRY_LR);
            }

            if (cg_debugSaber.integer >= 2) {
                Q_Println("Saber Block: Parry LR");
            }
            break;
        case saberBlockedType_t::BLOCKED_LOWER_RIGHT_PROJ:
            PM_SetSaberMove(saberMoveName_t::LS_REFLECT_LR);

            if (cg_debugSaber.integer >= 2) {
                Q_Println("Saber Block: Deflect LR");
            }
            break;
        case saberBlockedType_t::BLOCKED_LOWER_LEFT:
            if (pm->ps->saberBounceMove != saberMoveName_t::LS_NONE) {
                PM_SetSaberMove(pm->ps->saberBounceMove);
                // pm->ps->saberBounceMove = saberMoveName_t::LS_NONE;
                pm->ps->weaponTime = pm->ps->torsoAnimTimer;
            }
            else {
                PM_SetSaberMove(saberMoveName_t::LS_PARRY_LL);
            }

            if (cg_debugSaber.integer >= 2) {
                Q_Println("Saber Block: Parry LL");
            }
            break;
        case saberBlockedType_t::BLOCKED_LOWER_LEFT_PROJ:
            PM_SetSaberMove(saberMoveName_t::LS_REFLECT_LL);

            if (cg_debugSaber.integer >= 2) {
                Q_Println("Saber Block: Deflect LL");
            }
            break;
        case saberBlockedType_t::BLOCKED_TOP:
            if (pm->ps->saberBounceMove != saberMoveName_t::LS_NONE) {
                PM_SetSaberMove(pm->ps->saberBounceMove);
                // pm->ps->saberBounceMove = saberMoveName_t::LS_NONE;
                pm->ps->weaponTime = pm->ps->torsoAnimTimer;
            }
            else {
                PM_SetSaberMove(saberMoveName_t::LS_PARRY_UP);
            }

            if (cg_debugSaber.integer >= 2) {
                Q_Println("Saber Block: Parry Top");
            }
            break;
        case saberBlockedType_t::BLOCKED_TOP_PROJ:
            PM_SetSaberMove(saberMoveName_t::LS_REFLECT_UP);

            if (cg_debugSaber.integer >= 2) {
                Q_Println("Saber Block: Deflect Top");
            }
            break;
        default:
            pm->ps->saberBlocked = saberBlockedType_t::BLOCKED_NONE;
            break;
        }

        // Charging is like a lead-up before attacking again.  This is an appropriate use, or we can create a new weaponstate for blocking
        pm->ps->saberBounceMove = saberMoveName_t::LS_NONE;
        pm->ps->weaponstate = weaponstate_t::WEAPON_READY;

        // Done with block, so stop these active weapon branches.
        return true;
    }
    return false;
}

bool PM_NPCCheckAttackRoll(void)
{
    if (pm->ps->clientNum >= MAX_CLIENTS && !PM_ControlledByPlayer() // NPC
        && pm->gent &&
        pm->gent->NPC
        //&& Q_irand( -3, std::to_underlying( pm->gent->NPC->rank ) ) > std::to_underlying( rank_t::RANK_CREWMAN ))
        && (pm->gent->NPC->rank > rank_t::RANK_CREWMAN && !Q_irand(0, 3 - g_spskill->integer)) && pm->gent->enemy &&
        Q_fabsf(pm->gent->enemy->currentOrigin[2] - pm->ps->origin[2]) < 32 &&
        DistanceHorizontalSquared(pm->gent->enemy->currentOrigin, pm->ps->origin) < (128.0f * 128.0f) &&
        InFOV(pm->gent->enemy->currentOrigin, pm->ps->origin, pm->ps->viewangles, 30, 90)) { // stab!
        return true;
    }
    return false;
}
/*
=================
PM_WeaponLightsaber

Consults a chart to choose what to do with the lightsaber.
While this is a little different than the Quake 3 code, there is no clean way of using the Q3 code for this kind of thing.
=================
*/
// Ultimate goal is to set the sabermove to the proper next location
// Note that if the resultant animation is NONE, then the animation is essentially "idle", and is set in WP_TorsoAnim
void PM_WeaponLightsaber(void)
{
    int addTime;
    bool delayed_fire = false, animLevelOverridden = false;
    std::optional<animNumber_t> anim;
    saberMoveName_t curmove, newmove = saberMoveName_t::LS_NONE;

    if (pm->gent && pm->gent->client && pm->gent->client->NPC_class == class_t::CLASS_SABER_DROID) { // Saber droid does it's own attack logic
        PM_SaberDroidWeapon();
        return;
    }

    // don't allow attack until all buttons are up
    if (Any(pm->ps->pm_flags & pmoveFlags_t::PMF_RESPAWNED)) {
        return;
    }

    // check for dead player
    if (pm->ps->stats[statIndex_t::STAT_HEALTH] <= 0) {
        if (pm->gent) {
            pm->gent->s.loopSound = 0;
        }
        return;
    }

    // make weapon function
    if (pm->ps->weaponTime > 0) {
        pm->ps->weaponTime -= pml.msec;
        if (pm->ps->weaponTime <= 0) {
            pm->ps->weaponTime = 0;
        }
    }

    if (pm->ps->stats[statIndex_t::STAT_WEAPONS] & Bit(weapon_t::WP_SCEPTER) && !pm->ps->dualSabers && pm->gent &&
        pm->gent->weaponModel[1]) { // holding scepter in left hand, use dual style
        pm->ps->saberAnimLevel = saber_styles_t::SS_DUAL;
        animLevelOverridden = true;
    }
    else if (pm->ps->saber[0].singleBladeStyle != saber_styles_t::SS_NONE // SaberStaff()
             && !pm->ps->dualSabers && pm->ps->saber[0].blade[0].active &&
             !pm->ps->saber[0].blade[1].active) { // using a staff, but only with first blade turned on, so use is as a normal saber...?
        // override so that single-blade staff must be used with specified style
        pm->ps->saberAnimLevel = pm->ps->saber[0].singleBladeStyle; // saber_styles_t::SS_STRONG;
        animLevelOverridden = true;
    }
    else if (pm->gent && cg.saberAnimLevelPending != pm->ps->saberAnimLevel &&
             WP_SaberStyleValidForSaber(pm->gent, cg.saberAnimLevelPending)) { // go ahead and use the cg.saberAnimLevelPending below
        animLevelOverridden = false;
    }
    else if (pm->gent && (WP_SaberStyleValidForSaber(pm->gent, pm->ps->saberAnimLevel) ||
                          WP_UseFirstValidSaberStyle(pm->gent, &pm->ps->saberAnimLevel))) { // style we are using is not valid, switched us to a valid one
        animLevelOverridden = true;
    }
    /*
    else if ( pm->ps->saber[0].Active()
        && pm->ps->saber[0].stylesAllowed )
    {//one of the sabers I'm using forces me to use one of a set of styles
        if ( !(pm->ps->saber[0].stylesAllowed&(1<<pm->ps->saberAnimLevel)) )
        {//I'm not currently using a valid one
            for ( int styleNum = saber_styles_t::SS_NONE+1; styleNum < saber_styles_t::SS_NUM_SABER_STYLES; styleNum++ )
            {//loop through and use the first valid one
                if ( (pm->ps->saber[0].stylesAllowed&(1<<styleNum)) )
                {//found one we can use
                    pm->ps->saberAnimLevel = styleNum;
                    animLevelOverridden = true;
                }
            }
        }
    }
    */
    else if (pm->ps->dualSabers) {
        /*
        if ( pm->ps->saber[1].Active()
            && pm->ps->saber[1].stylesAllowed )
        {//one of the sabers I'm using forces me to use one of a set of styles
            if ( !(pm->ps->saber[1].stylesAllowed&(1<<pm->ps->saberAnimLevel)) )
            {//I'm not currently using a valid one
                for ( int styleNum = saber_styles_t::SS_NONE+1; styleNum < saber_styles_t::SS_NUM_SABER_STYLES; styleNum++ )
                {//loop through and use the first valid one
                    if ( (pm->ps->saber[1].stylesAllowed&(1<<styleNum)) )
                    {//found one we can use
                        pm->ps->saberAnimLevel = styleNum;
                        animLevelOverridden = true;
                    }
                }
            }
        }
        else*/
        if (pm->ps->saber[1].Active()) { // if second saber is on, must use dual style
            pm->ps->saberAnimLevel = saber_styles_t::SS_DUAL;
            animLevelOverridden = true;
        }
        else if (pm->ps->saber[0].Active()) { // with only one saber on, use fast style
            pm->ps->saberAnimLevel = saber_styles_t::SS_FAST;
            animLevelOverridden = true;
        }
    }
    if (!animLevelOverridden) {
        if ((pm->ps->clientNum < MAX_CLIENTS || PM_ControlledByPlayer()) && cg.saberAnimLevelPending > saber_styles_t::SS_NONE &&
            cg.saberAnimLevelPending != pm->ps->saberAnimLevel) {
            if (!PM_SaberInStart(pm->ps->saberMove) && !PM_SaberInTransition(pm->ps->saberMove) &&
                !PM_SaberInAttack(pm->ps->saberMove)) { // don't allow changes when in the middle of an attack set...(or delay the change until it's done)
                pm->ps->saberAnimLevel = cg.saberAnimLevelPending;
            }
        }
    }
    else if ((pm->ps->clientNum < MAX_CLIENTS || PM_ControlledByPlayer())) { // if overrid the player's saberAnimLevel, let the cgame know
        cg.saberAnimLevelPending = pm->ps->saberAnimLevel;
    }
    /*
    if ( PM_InForceGetUp( pm->ps ) )
    {//if mostly up, can start attack
        if ( pm->ps->torsoAnimTimer > 800 )
        {//not up enough yet
            // make weapon function
            if ( pm->ps->weaponTime > 0 ) {
                pm->ps->weaponTime -= pml.msec;
                if ( pm->ps->weaponTime <= 0 )
                {
                    pm->ps->weaponTime = 0;
                }
            }
            return;
        }
        else
        {
            if ( Any( pm->cmd.buttons & buttonFlags_t::BUTTON_ATTACK ) )
            {//let an attack interrupt the torso part of this force getup
                pm->ps->weaponTime = 0;
            }
        }
    }
    else
    */
    if (PM_InKnockDown(pm->ps) || PM_InRoll(pm->ps)) { // in knockdown
        if (pm->ps->legsAnim == animNumber_t::BOTH_ROLL_F && pm->ps->legsAnimTimer <= 250) {
            if (Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ATTACK) || PM_NPCCheckAttackRoll()) {
                if (G_EnoughPowerForSpecialMove(pm->ps->forcePower, SABER_ALT_ATTACK_POWER_FB)) {
                    if (!Any(pm->ps->saber[0].saberFlags & saberFlags_t::SFL_NO_ROLL_STAB) &&
                        (!pm->ps->dualSabers || !Any(pm->ps->saber[1].saberFlags & saberFlags_t::SFL_NO_ROLL_STAB))) { // okay to do roll-stab
                        PM_SetSaberMove(saberMoveName_t::LS_ROLL_STAB);
                        if (pm->gent) {
                            G_DrainPowerForSpecialMove(pm->gent, forcePowers_t::FP_SABER_OFFENSE, SABER_ALT_ATTACK_POWER_FB);
                        }
                    }
                }
            }
        }
        return;
    }

    if (PM_SaberLocked()) {
        pm->ps->saberMove = saberMoveName_t::LS_NONE;
        return;
    }

    if (pm->ps->torsoAnim == animNumber_t::BOTH_FORCELONGLEAP_LAND ||
        (pm->ps->torsoAnim == animNumber_t::BOTH_FORCELONGLEAP_START &&
         !Any(pm->cmd.buttons &
              buttonFlags_t::BUTTON_ATTACK))) { // if you're in the long-jump and you're not attacking (or are landing), you're not doing anything
        if (pm->ps->torsoAnimTimer) {
            return;
        }
    }

    if (pm->ps->legsAnim == animNumber_t::BOTH_FLIP_HOLD7 &&
        !Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ATTACK)) { // if you're in the upside-down attack hold, don't do anything unless you're attacking
        return;
    }

    if (PM_KickingAnim(pm->ps->legsAnim)) {
        if (pm->ps->legsAnimTimer) { // you're kicking, no interruptions
            return;
        }
        // done?  be immeditately ready to do an attack
        pm->ps->saberMove = saberMoveName_t::LS_READY;
        pm->ps->weaponTime = 0;
    }

    if (pm->ps->saberMoveNext != saberMoveName_t::LS_NONE &&
        (pm->ps->saberMove == saberMoveName_t::LS_READY || pm->ps->saberMove == saberMoveName_t::LS_NONE)) // ready for another one
    { // something is forcing us to set a specific next saberMove
        // FIXME: if this is a NPC kick, re-verify it before executing it!
        PM_SetSaberMove(pm->ps->saberMoveNext);
        pm->ps->saberMoveNext = saberMoveName_t::LS_NONE; // clear it now that we played it
        return;
    }

    if (Any(pm->ps->saberEventFlags & saberEventFlags_t::SEF_INWATER)) // saber in water
    {
        pm->cmd.buttons &= ~(buttonFlags_t::BUTTON_ATTACK | buttonFlags_t::BUTTON_ALT_ATTACK | buttonFlags_t::BUTTON_FORCE_FOCUS);
    }

    bool saberInAir = true;
    if (!PM_SaberInBrokenParry(pm->ps->saberMove) && pm->ps->saberBlocked != saberBlockedType_t::BLOCKED_PARRY_BROKEN && !PM_DodgeAnim(pm->ps->torsoAnim) &&
        pm->ps->weaponstate != weaponstate_t::WEAPON_CHARGING_ALT &&
        pm->ps->weaponstate != weaponstate_t::WEAPON_CHARGING) {                                  // we're not stuck in a broken parry
        if (pm->ps->saberInFlight) {                                                              // guiding saber
            if (pm->ps->saberEntityNum < ENTITYNUM_NONE && pm->ps->saberEntityNum > 0)            // player is 0
            {                                                                                     //
                if (g_entities[pm->ps->saberEntityNum].s.pos.trType == trType_t::TR_STATIONARY) { // fell to the ground and we're not trying to pull it back
                    saberInAir = false;
                }
            }
            if (pm->ps->weaponTime <= 0 || pm->ps->weaponstate != weaponstate_t::WEAPON_FIRING) {
                if (pm->ps->weapon != UC_Weapon(pm->cmd)) {
                    PM_BeginWeaponChange(UC_Weapon(pm->cmd));
                }
            }
            else if (pm->ps->weapon == weapon_t::WP_SABER && (!pm->ps->dualSabers || !pm->ps->saber[1].Active())) { // guiding saber
                if (saberInAir) {
                    if (!PM_ForceAnim(pm->ps->torsoAnim) || pm->ps->torsoAnimTimer < 300) { // don't interrupt a force power anim
                        if (pm->ps->torsoAnim != animNumber_t::BOTH_LOSE_SABER || !pm->ps->torsoAnimTimer) {
                            PM_SetAnim(pm, setAnimParts_t::SETANIM_TORSO, animNumber_t::BOTH_SABERPULL,
                                       setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD);
                        }
                    }
                }
                return;
            }
        }
    }

    if (pm->gent && pm->gent->client && pm->gent->client->fireDelay > 0) { // FIXME: this is going to fire off one frame before you expect, actually
        pm->gent->client->fireDelay -= pml.msec;
        if (pm->gent->client->fireDelay <= 0) { // just finished delay timer
            pm->gent->client->fireDelay = 0;
            delayed_fire = true;
        }
    }

    PM_CheckClearSaberBlock();

    if (PM_LockedAnim(pm->ps->torsoAnim) && pm->ps->torsoAnimTimer) { // can't interrupt these anims ever
        return;
    }
    if (PM_SuperBreakLoseAnim(pm->ps->torsoAnim) && pm->ps->torsoAnimTimer) { // don't interrupt these anims
        return;
    }
    if (PM_SuperBreakWinAnim(pm->ps->torsoAnim) && pm->ps->torsoAnimTimer) { // don't interrupt these anims
        return;
    }

    if (PM_SaberBlocking()) { // busy blocking, don't do attacks
        return;
    }

    // check for weapon change
    // can't change if weapon is firing, but can change again if lowering or raising
    if ((pm->ps->weaponTime <= 0 || pm->ps->weaponstate != weaponstate_t::WEAPON_FIRING) && pm->ps->weaponstate != weaponstate_t::WEAPON_CHARGING_ALT &&
        pm->ps->weaponstate != weaponstate_t::WEAPON_CHARGING) {
        if (pm->ps->weapon != UC_Weapon(pm->cmd)) {
            PM_BeginWeaponChange(UC_Weapon(pm->cmd));
        }
    }

    if (pm->ps->weaponTime > 0) {
        // FIXME: allow some window of opportunity to change your attack
        //		if it just started and your directional input is different
        //		than it was before... but only 100 milliseconds at most?
        // OR:	Make it so that attacks don't start until 100ms after you
        //		press the attack button...???
        if ((pm->ps->clientNum < MAX_CLIENTS || PM_ControlledByPlayer()) // player
            && PM_SaberInReturn(pm->ps->saberMove)                       // in a saber return move - FIXME: what about transitions?
            //&& pm->ps->torsoAnimTimer<=250//towards the end of a saber return anim
            && pm->ps->saberBlocked == saberBlockedType_t::BLOCKED_NONE // not interacting with any other saber
            && !Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ATTACK)     // not trying to swing the saber
            && (pm->cmd.forwardmove || pm->cmd.rightmove))              // trying to kick in a specific direction
        {
            if (PM_CheckAltKickAttack()) // trying to do a kick
            {                            // allow them to do the kick now!
                pm->ps->weaponTime = 0;
                PM_CheckKick();
                return;
            }
        }
        else {
            if (!pm->cmd.rightmove && !pm->cmd.forwardmove && Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ATTACK)) {
                /*
                if ( PM_CheckDualSpinProtect() != saberMoveName_t::LS_NONE )
                {//check to see if we're going to do the special dual push protect move
                    PM_SetSaberMove( saberMoveName_t::LS_DUAL_SPIN_PROTECT );
                    pm->ps->weaponstate = weaponstate_t::WEAPON_FIRING;
                    return;
                }
                else
                */
                if (!g_saberNewControlScheme->integer) {
                    saberMoveName_t pullAtk = PM_CheckPullAttack();
                    if (pullAtk != saberMoveName_t::LS_NONE) {
                        PM_SetSaberMove(pullAtk);
                        pm->ps->weaponstate = weaponstate_t::WEAPON_FIRING;
                        return;
                    }
                }
            }
            else {
                return;
            }
        }
    }

    // *********************************************************
    // WEAPON_DROPPING
    // *********************************************************

    // change weapon if time
    if (pm->ps->weaponstate == weaponstate_t::WEAPON_DROPPING) {
        PM_FinishWeaponChange();
        return;
    }

    // *********************************************************
    // WEAPON_RAISING
    // *********************************************************

    if (pm->ps->weaponstate == weaponstate_t::WEAPON_RAISING) { // Just selected the weapon
        pm->ps->weaponstate = weaponstate_t::WEAPON_IDLE;
        if (pm->gent && (pm->gent->s.number < MAX_CLIENTS || G_ControlledByPlayer(pm->gent))) {
            switch (pm->ps->legsAnim) {
            case animNumber_t::BOTH_WALK1:
            case animNumber_t::BOTH_WALK2:
            case animNumber_t::BOTH_WALK_STAFF:
            case animNumber_t::BOTH_WALK_DUAL:
            case animNumber_t::BOTH_WALKBACK1:
            case animNumber_t::BOTH_WALKBACK2:
            case animNumber_t::BOTH_WALKBACK_STAFF:
            case animNumber_t::BOTH_WALKBACK_DUAL:
            case animNumber_t::BOTH_RUN1:
            case animNumber_t::BOTH_RUN2:
            case animNumber_t::BOTH_RUN_STAFF:
            case animNumber_t::BOTH_RUN_DUAL:
            case animNumber_t::BOTH_RUNBACK1:
            case animNumber_t::BOTH_RUNBACK2:
            case animNumber_t::BOTH_RUNBACK_STAFF:
                PM_SetAnim(pm, setAnimParts_t::SETANIM_TORSO, pm->ps->legsAnim, setAnimFlags_t::SETANIM_FLAG_NORMAL);
                break;
            default:
                const std::optional<animNumber_t> anim = PM_ReadyPoseForSaberAnimLevel();
                if (anim) {
                    PM_SetAnim(pm, setAnimParts_t::SETANIM_TORSO, *anim, setAnimFlags_t::SETANIM_FLAG_NORMAL);
                }
                break;
            }
        }
        else {
            bool saberInAir = true;
            if (pm->ps->saberInFlight) { // guiding saber
                if (PM_SaberInBrokenParry(pm->ps->saberMove) || pm->ps->saberBlocked == saberBlockedType_t::BLOCKED_PARRY_BROKEN ||
                    PM_DodgeAnim(pm->ps->torsoAnim)) { // we're stuck in a broken parry
                    saberInAir = false;
                }
                if (pm->ps->saberEntityNum < ENTITYNUM_NONE && pm->ps->saberEntityNum > 0)            // player is 0
                {                                                                                     //
                    if (g_entities[pm->ps->saberEntityNum].s.pos.trType == trType_t::TR_STATIONARY) { // fell to the ground and we're not trying to pull it back
                        saberInAir = false;
                    }
                }
            }
            if (pm->ps->weapon == weapon_t::WP_SABER && pm->ps->saberInFlight && saberInAir &&
                (!pm->ps->dualSabers || !pm->ps->saber[1].Active())) {                  // guiding saber
                if (!PM_ForceAnim(pm->ps->torsoAnim) || pm->ps->torsoAnimTimer < 300) { // don't interrupt a force power anim
                    if (pm->ps->torsoAnim != animNumber_t::BOTH_LOSE_SABER || !pm->ps->torsoAnimTimer) {
                        PM_SetAnim(pm, setAnimParts_t::SETANIM_TORSO, animNumber_t::BOTH_SABERPULL,
                                   setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD);
                    }
                }
            }
            else {
                // PM_SetAnim(pm, setAnimParts_t::SETANIM_TORSO, animNumber_t::BOTH_ATTACK1, setAnimFlags_t::SETANIM_FLAG_NORMAL);
                // Select the proper idle Lightsaber attack move from the chart.
                PM_SetSaberMove(saberMoveName_t::LS_READY);
            }
        }
        return;
    }

    // *********************************************************
    // Check for WEAPON ATTACK
    // *********************************************************

    if (PM_CanDoKata()) {
        saberMoveName_t overrideMove = saberMoveName_t::LS_INVALID;
        // see if we have an overridden (or cancelled) kata move
        if (pm->ps->saber[0].kataMove != saberMoveName_t::LS_INVALID) {
            if (pm->ps->saber[0].kataMove != saberMoveName_t::LS_NONE) {
                overrideMove = pm->ps->saber[0].kataMove;
            }
        }
        if (overrideMove == saberMoveName_t::LS_INVALID) { // not overridden by first saber, check second
            if (pm->ps->dualSabers) {
                if (pm->ps->saber[1].kataMove != saberMoveName_t::LS_INVALID) {
                    if (pm->ps->saber[1].kataMove != saberMoveName_t::LS_NONE) {
                        overrideMove = pm->ps->saber[1].kataMove;
                    }
                }
            }
        }
        // no overrides, cancelled?
        if (overrideMove == saberMoveName_t::LS_INVALID) {
            if (pm->ps->saber[0].kataMove == saberMoveName_t::LS_NONE) {
                overrideMove = saberMoveName_t::LS_NONE;
            }
            else if (pm->ps->dualSabers) {
                if (pm->ps->saber[1].kataMove == saberMoveName_t::LS_NONE) {
                    overrideMove = saberMoveName_t::LS_NONE;
                }
            }
        }
        if (overrideMove == saberMoveName_t::LS_INVALID) { // not overridden
            // FIXME: make sure to turn on saber(s)!
            switch (pm->ps->saberAnimLevel) {
            case saber_styles_t::SS_FAST:
            case saber_styles_t::SS_TAVION:
                PM_SetSaberMove(saberMoveName_t::LS_A1_SPECIAL);
                break;
            case saber_styles_t::SS_MEDIUM:
                PM_SetSaberMove(saberMoveName_t::LS_A2_SPECIAL);
                break;
            case saber_styles_t::SS_STRONG:
            case saber_styles_t::SS_DESANN:
                PM_SetSaberMove(saberMoveName_t::LS_A3_SPECIAL);
                break;
            case saber_styles_t::SS_DUAL:
                PM_SetSaberMove(saberMoveName_t::LS_DUAL_SPIN_PROTECT); // PM_CheckDualSpinProtect();
                break;
            case saber_styles_t::SS_STAFF:
                PM_SetSaberMove(saberMoveName_t::LS_STAFF_SOULCAL);
                break;
            default:
                break;
            }
            pm->ps->weaponstate = weaponstate_t::WEAPON_FIRING;
            if (pm->gent) {
                G_DrainPowerForSpecialMove(pm->gent, forcePowers_t::FP_SABER_OFFENSE, SABER_ALT_ATTACK_POWER,
                                           true); // forcePowers_t::FP_SPEED, SINGLE_SPECIAL_POWER );
                // G_StartMatrixEffect( pm->gent, matrixEffectFlags_t::MEF_REVERSE_SPIN, pm->ps->torsoAnimTimer );
            }
        }
        else if (overrideMove != saberMoveName_t::LS_NONE) {
            PM_SetSaberMove(overrideMove);
            pm->ps->weaponstate = weaponstate_t::WEAPON_FIRING;
            if (pm->gent) {
                G_DrainPowerForSpecialMove(pm->gent, forcePowers_t::FP_SABER_OFFENSE, SABER_ALT_ATTACK_POWER,
                                           true); // forcePowers_t::FP_SPEED, SINGLE_SPECIAL_POWER );
                // G_StartMatrixEffect( pm->gent, matrixEffectFlags_t::MEF_REVERSE_SPIN, pm->ps->torsoAnimTimer );
            }
        }
        if (overrideMove != saberMoveName_t::LS_NONE) { // not cancelled
            return;
        }
    }

    if (PM_CheckAltKickAttack()) { // trying to do a kick
        // FIXME: in-air kicks?
        if (pm->ps->saberAnimLevel == saber_styles_t::SS_STAFF && (pm->ps->clientNum >= MAX_CLIENTS || PM_ControlledByPlayer())) { // NPCs spin the staff
            // NOTE: only NPCs can do it the easy way... they kick directly, not through ucmds...
            PM_SetSaberMove(saberMoveName_t::LS_SPINATTACK);
            return;
        }
        else {
            PM_CheckKick();
        }
        return;
    }
    // this is never a valid regular saber attack button
    // pm->cmd.buttons &= ~buttonFlags_t::BUTTON_FORCE_FOCUS;

    if (PM_CheckUpsideDownAttack()) {
        return;
    }

    if (!delayed_fire) {
        // Start with the current move, and cross index it with the current control states.
        if (pm->ps->saberMove > saberMoveName_t::LS_NONE && pm->ps->saberMove < saberMoveName_t::LS_MOVE_MAX) {
            curmove = pm->ps->saberMove;
        }
        else {
            curmove = saberMoveName_t::LS_READY;
        }
        if (curmove == saberMoveName_t::LS_A_JUMP_T__B_ ||
            pm->ps->torsoAnim == animNumber_t::BOTH_FORCELEAP2_T__B_) { // must transition back to ready from this anim
            newmove = saberMoveName_t::LS_R_T2B;
        }
        // check for fire
        else if (!Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ATTACK)) //(BUTTON_ATTACK|BUTTON_ALT_ATTACK|BUTTON_FORCE_FOCUS)) )
        {                                                              // not attacking
            pm->ps->weaponTime = 0;

            if (pm->gent && pm->gent->client && pm->gent->client->fireDelay > 0) { // Still firing
                pm->ps->weaponstate = weaponstate_t::WEAPON_FIRING;
            }
            else if (pm->ps->weaponstate != weaponstate_t::WEAPON_READY) {
                pm->ps->weaponstate = weaponstate_t::WEAPON_IDLE;
            }
            // Check for finishing an anim if necc.
            if (curmove >= saberMoveName_t::LS_S_TL2BR && curmove <= saberMoveName_t::LS_S_T2B) { // started a swing, must continue from here
                newmove = saberMoveName_t::LS_A_TL2BR + (curmove - saberMoveName_t::LS_S_TL2BR);
            }
            else if (curmove >= saberMoveName_t::LS_A_TL2BR && curmove <= saberMoveName_t::LS_A_T2B) { // finished an attack, must continue from here
                newmove = saberMoveName_t::LS_R_TL2BR + (curmove - saberMoveName_t::LS_A_TL2BR);
            }
            else if (PM_SaberInTransition(curmove)) { // in a transition, must play sequential attack
                newmove = saberMoveData[curmove].chain_attack;
            }
            else if (PM_SaberInBounce(curmove)) {                    // in a bounce
                if (pm->ps->clientNum && !PM_ControlledByPlayer()) { // NPCs must play sequential attack
                    // going into another attack...
                    // allow endless chaining in level 1 attacks, several in level 2 and only one or a few in level 3
                    if (PM_SaberKataDone(saberMoveName_t::LS_NONE, saberMoveName_t::LS_NONE)) { // done with this kata, must return to ready before attack again
                        newmove = saberMoveData[curmove].chain_idle;
                    }
                    else {                                             // okay to chain to another attack
                        newmove = saberMoveData[curmove].chain_attack; // we assume they're attacking, even if they're not
                        pm->ps->saberAttackChainCount++;
                    }
                }
                else {                                           // player gets his by directional control
                    newmove = saberMoveData[curmove].chain_idle; // oops, not attacking, so don't chain
                }
            }
            else { // FIXME: what about returning from a parry?
                // PM_SetSaberMove( saberMoveName_t::LS_READY );
                if (pm->ps->saberBlockingTime > cg.time) {
                    PM_SetSaberMove(saberMoveName_t::LS_READY);
                }
                return;
            }
        }

        // ***************************************************
        // Pressing attack, so we must look up the proper attack move.
        bool saberInAir = true;
        if (pm->ps->saberInFlight) { // guiding saber
            if (PM_SaberInBrokenParry(pm->ps->saberMove) || pm->ps->saberBlocked == saberBlockedType_t::BLOCKED_PARRY_BROKEN ||
                PM_DodgeAnim(pm->ps->torsoAnim)) { // we're stuck in a broken parry
                saberInAir = false;
            }
            if (pm->ps->saberEntityNum < ENTITYNUM_NONE && pm->ps->saberEntityNum > 0)            // player is 0
            {                                                                                     //
                if (g_entities[pm->ps->saberEntityNum].s.pos.trType == trType_t::TR_STATIONARY) { // fell to the ground and we're not trying to pull it back
                    saberInAir = false;
                }
            }
        }

        if (pm->ps->weapon == weapon_t::WP_SABER && pm->ps->saberInFlight && saberInAir &&
            (!pm->ps->dualSabers || !pm->ps->saber[1].Active())) {                  // guiding saber
            if (!PM_ForceAnim(pm->ps->torsoAnim) || pm->ps->torsoAnimTimer < 300) { // don't interrupt a force power anim
                if (pm->ps->torsoAnim != animNumber_t::BOTH_LOSE_SABER || !pm->ps->torsoAnimTimer) {
                    PM_SetAnim(pm, setAnimParts_t::SETANIM_TORSO, animNumber_t::BOTH_SABERPULL,
                               setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD);
                }
            }
        }
        else if (pm->ps->weaponTime > 0) { // Last attack is not yet complete.
            pm->ps->weaponstate = weaponstate_t::WEAPON_FIRING;
            return;
        }
        else {
            int both = false;
            if (pm->ps->torsoAnim == animNumber_t::BOTH_FORCELONGLEAP_ATTACK ||
                pm->ps->torsoAnim == animNumber_t::BOTH_FORCELONGLEAP_LAND) { // can't attack in these anims
                return;
            }
            else if (pm->ps->torsoAnim == animNumber_t::BOTH_FORCELONGLEAP_START) { // only 1 attack you can do from this anim
                if (pm->ps->torsoAnimTimer >= 200) {                                // hit it early enough to do the attack
                    PM_SetSaberMove(saberMoveName_t::LS_LEAP_ATTACK);
                }
                return;
            }
            if (curmove >= saberMoveName_t::LS_PARRY_UP &&
                curmove <= saberMoveName_t::LS_REFLECT_LL) {                        // from a parry or reflection, can go directly into an attack
                if (pm->ps->clientNum >= MAX_CLIENTS && !PM_ControlledByPlayer()) { // NPCs
                    newmove = PM_NPCSaberAttackFromQuad(saberMoveData[curmove].endQuad);
                }
                else {
                    newmove = PM_SaberAttackForMovement(pm->cmd.forwardmove, pm->cmd.rightmove, curmove);
                }
            }

            if (newmove != saberMoveName_t::LS_NONE) { // have a valid, final LS_ move picked, so skip findingt he transition move and just get the anim
                if (PM_HasAnimation(pm->gent, saberMoveData[newmove].animToUse)) {
                    anim = saberMoveData[newmove].animToUse;
                }
            }

            // FIXME: diagonal dirs use the figure-eight attacks from ready pose?
            if (!anim) {
                // FIXME: take FP_SABER_OFFENSE into account here somehow?
                if (PM_SaberInTransition(curmove)) { // in a transition, must play sequential attack
                    newmove = saberMoveData[curmove].chain_attack;
                }
                else if (curmove >= saberMoveName_t::LS_S_TL2BR && curmove <= saberMoveName_t::LS_S_T2B) { // started a swing, must continue from here
                    newmove = saberMoveName_t::LS_A_TL2BR + (curmove - saberMoveName_t::LS_S_TL2BR);
                }
                else if (PM_SaberInBrokenParry(curmove)) { // broken parries must always return to ready
                    newmove = saberMoveName_t::LS_READY;
                }
                else // if ( Any( pm->cmd.buttons&buttonFlags_t::BUTTON_ATTACK ) && !Any(pm->ps->pm_flags&pmoveFlags_t::PMF_ATTACK_HELD) )//only do this if just
                     // pressed attack button?
                {    // get attack move from movement command
                    /*
                    if ( PM_SaberKataDone() )
                    {//we came from a bounce and cannot chain to another attack because our kata is done
                        newmove = saberMoveData[curmove].chain_idle;
                    }
                    else */
                    if (pm->ps->clientNum >= MAX_CLIENTS && !PM_ControlledByPlayer() &&
                        (Q_irand(0, std::to_underlying(pm->ps->forcePowerLevel[forcePowers_t::FP_SABER_OFFENSE]) - 1) ||
                         (pm->gent && pm->gent->enemy && pm->gent->enemy->client &&
                          PM_InKnockDownOnGround(&pm->gent->enemy->client->ps)) // enemy knocked down, use some logic
                         || (pm->ps->saberAnimLevel == saber_styles_t::SS_FAST && pm->gent && pm->gent->NPC && pm->gent->NPC->rank >= rank_t::RANK_LT_JG &&
                             Q_irand(0, 1)))) // minor change to make fast-attack users use the special attacks more
                    {                         // NPCs use more randomized attacks the more skilled they are
                        newmove = PM_NPCSaberAttackFromQuad(saberMoveData[curmove].endQuad);
                    }
                    else {
                        newmove = PM_SaberAttackForMovement(pm->cmd.forwardmove, pm->cmd.rightmove, curmove);
                        if ((PM_SaberInBounce(curmove) || PM_SaberInBrokenParry(curmove)) &&
                            saberMoveData[newmove].startQuad ==
                                saberMoveData[curmove].endQuad) { // this attack would be a repeat of the last (which was blocked), so don't actually use it,
                                                                  // use the default chain attack for this bounce
                            newmove = saberMoveData[curmove].chain_attack;
                        }
                    }
                    if (PM_SaberKataDone(curmove, newmove)) { // cannot chain this time
                        newmove = saberMoveData[curmove].chain_idle;
                    }
                }
                /*
                if ( newmove == saberMoveName_t::LS_NONE )
                {//FIXME: should we allow this?  Are there some anims that you should never be able to chain into an attack?
                    //only curmove that might get in here is LS_NONE, LS_DRAW, LS_PUTAWAY and the LS_R_ returns... all of which are in Q_R
                    newmove = PM_AttackMoveForQuad( saberMoveData[curmove].endQuad );
                }
                */
                if (newmove != saberMoveName_t::LS_NONE) {
                    if (!PM_InCartwheel(pm->ps->legsAnim)) { // don't do transitions when cartwheeling - could make you spin!
                        // Now get the proper transition move
                        newmove = PM_SaberAnimTransitionMove(curmove, newmove);
                        if (PM_HasAnimation(pm->gent, saberMoveData[newmove].animToUse)) {
                            anim = saberMoveData[newmove].animToUse;
                        }
                    }
                }
            }

            if (!anim) { // not side-stepping, pick neutral anim
                if (!G_TryingSpecial(
                        pm->gent, &pm->cmd) /*Any(pm->cmd.buttons&buttonFlags_t::BUTTON_FORCE_FOCUS)*/) { // but only if not trying one of the special attacks!
                    if (PM_InCartwheel(pm->ps->legsAnim) &&
                        pm->ps->legsAnimTimer > 100) { // if in the middle of a cartwheel, the chain attack is just a normal attack
                        // NOTE: this should match the switch in PM_InCartwheel!
                        switch (pm->ps->legsAnim) {
                        case animNumber_t::BOTH_ARIAL_LEFT: // swing from l to r
                        case animNumber_t::BOTH_CARTWHEEL_LEFT:
                            newmove = saberMoveName_t::LS_A_L2R;
                            break;
                        case animNumber_t::BOTH_ARIAL_RIGHT: // swing from r to l
                        case animNumber_t::BOTH_CARTWHEEL_RIGHT:
                            newmove = saberMoveName_t::LS_A_R2L;
                            break;
                        case animNumber_t::BOTH_ARIAL_F1: // random l/r attack
                            if (Q_irand(0, 1)) {
                                newmove = saberMoveName_t::LS_A_L2R;
                            }
                            else {
                                newmove = saberMoveName_t::LS_A_R2L;
                            }
                            break;
                        default:
                            break;
                        }
                    }
                    else {
                        // Add randomness for prototype?
                        newmove = saberMoveData[curmove].chain_attack;
                    }
                    if (newmove != saberMoveName_t::LS_NONE) {
                        if (PM_HasAnimation(pm->gent, saberMoveData[newmove].animToUse)) {
                            anim = saberMoveData[newmove].animToUse;
                        }
                    }
                }

                if (!pm->cmd.forwardmove && !pm->cmd.rightmove && pm->cmd.upmove >= 0 &&
                    pm->ps->groundEntityNum != ENTITYNUM_NONE) { // not moving at all, so set the anim on entire body
                    both = true;
                }
            }

            if (!anim) {
                switch (pm->ps->legsAnim) {
                case animNumber_t::BOTH_WALK1:
                case animNumber_t::BOTH_WALK2:
                case animNumber_t::BOTH_WALK_STAFF:
                case animNumber_t::BOTH_WALK_DUAL:
                case animNumber_t::BOTH_WALKBACK1:
                case animNumber_t::BOTH_WALKBACK2:
                case animNumber_t::BOTH_WALKBACK_STAFF:
                case animNumber_t::BOTH_WALKBACK_DUAL:
                case animNumber_t::BOTH_RUN1:
                case animNumber_t::BOTH_RUN2:
                case animNumber_t::BOTH_RUN_STAFF:
                case animNumber_t::BOTH_RUN_DUAL:
                case animNumber_t::BOTH_RUNBACK1:
                case animNumber_t::BOTH_RUNBACK2:
                case animNumber_t::BOTH_RUNBACK_STAFF:
                    anim = pm->ps->legsAnim;
                    break;
                default:
                    anim = PM_ReadyPoseForSaberAnimLevel();
                    break;
                }
                newmove = saberMoveName_t::LS_READY;
            }

            if (!pm->ps->SaberActive()) { // turn on the saber if it's not on
                pm->ps->SaberActivate();
            }

            PM_SetSaberMove(newmove);

            if (both && pm->ps->legsAnim != pm->ps->torsoAnim) {
                PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, pm->ps->torsoAnim, setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD);
            }
            if (pm->gent && pm->gent->client) {
                //				pm->gent->client->saberTrail.inAction = true;
                //				pm->gent->client->saberTrail.duration = 75; // saber trail lasts for 75ms...feel free to change this if you want it longer or
                // shorter
            }
            if (!PM_InCartwheel(pm->ps->torsoAnim)) { // can still attack during a cartwheel/arial
                // don't fire again until anim is done
                pm->ps->weaponTime = pm->ps->torsoAnimTimer;
            }
            /*
            //FIXME: this may be making it so sometimes you can't swing again right away...
            if ( newmove == saberMoveName_t::LS_READY )
            {
                pm->ps->weaponTime = 500;
            }
            */
        }
    }

    // *********************************************************
    // WEAPON_FIRING
    // *********************************************************

    pm->ps->weaponstate = weaponstate_t::WEAPON_FIRING;

    if (pm->gent && pm->gent->client && pm->gent->client->fireDelay > 0) { // FIXME: this is going to fire off one frame before you expect, actually
        // Clear these out since we're not actually firing yet
        pm->ps->eFlags &= ~entityFlags_t::EF_FIRING;
        pm->ps->eFlags &= ~entityFlags_t::EF_ALT_FIRING;
        return;
    }

    addTime = pm->ps->weaponTime;
    /*if ( Any( pm->cmd.buttons & buttonFlags_t::BUTTON_ALT_ATTACK ) ) 	{
        PM_AddEvent( entity_event_t::EV_ALT_FIRE );
        if ( !addTime )
        {
            addTime = weaponData[pm->ps->weapon].altFireTime;
            if ( g_timescale != nullptr )
            {
                if ( g_timescale->value < 1.0f )
                {
                    if ( !MatrixMode )
                    {//Special test for Matrix Mode (tm)
                        if ( pm->ps->clientNum == 0 && !player_locked && (pm->ps->forcePowersActive&Bit( forcePowers_t::FP_SPEED
    )||pm->ps->forcePowersActive&Bit( forcePowers_t::FP_RAGE )) )
                        {//player always fires at normal speed
                            addTime *= g_timescale->value;
                        }
                        else if ( g_entities[pm->ps->clientNum].client && (pm->ps->forcePowersActive&Bit( forcePowers_t::FP_SPEED
    )||pm->ps->forcePowersActive&Bit( forcePowers_t::FP_RAGE )) )
                        {
                            addTime *= g_timescale->value;
                        }
                    }
                }
            }
        }
    }
    else */
    {
        PM_AddEvent(entity_event_t::EV_FIRE_WEAPON);
        if (!addTime) {
            addTime = weaponData[pm->ps->weapon].fireTime;
            if (g_timescale != nullptr) {
                if (g_timescale->value < 1.0f) {
                    if (!MatrixMode) { // Special test for Matrix Mode (tm)
                        if (pm->ps->clientNum == 0 && !player_locked &&
                            (pm->ps->forcePowersActive & Bit(forcePowers_t::FP_SPEED) ||
                             pm->ps->forcePowersActive & Bit(forcePowers_t::FP_RAGE))) { // player always fires at normal speed
                            addTime *= g_timescale->value;
                        }
                        else if (g_entities[pm->ps->clientNum].client &&
                                 (pm->ps->forcePowersActive & Bit(forcePowers_t::FP_SPEED) || pm->ps->forcePowersActive & Bit(forcePowers_t::FP_RAGE))) {
                            addTime *= g_timescale->value;
                        }
                    }
                }
            }
        }
    }

    if (pm->ps->forcePowersActive & Bit(forcePowers_t::FP_RAGE)) {
        addTime *= 0.75;
    }
    else if (pm->ps->forceRageRecoveryTime > pm->cmd.serverTime) {
        addTime *= 1.5;
    }

    // If the phaser has been fired, delay the next recharge time
    if (!PM_ControlledByPlayer()) {
        if (pm->gent && pm->gent->NPC != nullptr) { // NPCs have their own refire logic
            // FIXME: this really should be universal...
            return;
        }
    }

    if (!PM_InCartwheel(pm->ps->torsoAnim)) { // can still attack during a cartwheel/arial
        pm->ps->weaponTime = addTime;
    }
}

//---------------------------------------
static bool PM_DoChargedWeapons(void)
//---------------------------------------
{
    bool charging = false, altFire = false;

    // FIXME: make jedi aware they're being aimed at with a charged-up weapon (strafe and be evasive?)
    //  If you want your weapon to be a charging weapon, just set this bit up
    switch (pm->ps->weapon) {
    //------------------
    case weapon_t::WP_BRYAR_PISTOL:
    case weapon_t::WP_BLASTER_PISTOL:

        // alt-fire charges the weapon
        if (Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ALT_ATTACK)) {
            charging = true;
            altFire = true;
        }
        break;

    //------------------
    case weapon_t::WP_DISRUPTOR:

        // alt-fire charges the weapon...but due to zooming being controlled by the alt-button, the main button actually charges...but only when zoomed.
        //	lovely, eh?
        if ((pm->ps->clientNum < MAX_CLIENTS || PM_ControlledByPlayer())) {
            if (cg.zoomMode == 2) {
                if (Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ATTACK)) {
                    charging = true;
                    altFire = true; // believe it or not, it really is an alt-fire in this case!
                }
            }
        }
        else if (pm->gent && pm->gent->NPC) {
            if (Any(pm->gent->NPC->scriptFlags & scriptFlags_t::SCF_ALT_FIRE)) {
                if (pm->gent->fly_sound_debounce_time > level.time) {
                    charging = true;
                    altFire = true;
                }
            }
        }
        break;

    //------------------
    case weapon_t::WP_BOWCASTER:

        // main-fire charges the weapon
        if (Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ATTACK)) {
            charging = true;
        }
        break;

    //------------------
    case weapon_t::WP_DEMP2:

        // alt-fire charges the weapon
        if (Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ALT_ATTACK)) {
            charging = true;
            altFire = true;
        }
        break;

    //------------------
    case weapon_t::WP_ROCKET_LAUNCHER:

        // Not really a charge weapon, but we still want to delay fire until the button comes up so that we can
        //	implement our alt-fire locking stuff
        if (Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ALT_ATTACK)) {
            charging = true;
            altFire = true;
        }
        break;

    //------------------
    case weapon_t::WP_THERMAL:
        //			FIXME: Really should have a wind-up anim for player
        //			as he holds down the fire button to throw, then play
        //			the actual throw when he lets go...
        if (Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ALT_ATTACK)) {
            altFire = true; // override default of not being an alt-fire
            charging = true;
        }
        else if (Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ATTACK)) {
            charging = true;
        }
        break;

    default:
        break;
    } // end switch

    // set up the appropriate weapon state based on the button that's down.
    //	Note that we ALWAYS return if charging is set ( meaning the buttons are still down )
    if (charging) {

        if (altFire) {
            if (pm->ps->weaponstate != weaponstate_t::WEAPON_CHARGING_ALT && pm->ps->weaponstate != weaponstate_t::WEAPON_DROPPING) {
                if (pm->ps->ammo[weaponData[pm->ps->weapon].ammoIndex] <= 0) {
                    PM_AddEvent(entity_event_t::EV_NOAMMO);
                    pm->ps->weaponTime += 500;
                    return true;
                }

                // charge isn't started, so do it now
                pm->ps->weaponstate = weaponstate_t::WEAPON_CHARGING_ALT;
                pm->ps->weaponChargeTime = level.time;

                if (cg_weapons[pm->ps->weapon].altChargeSound) {
                    G_SoundOnEnt(pm->gent, sound::SoundClass::Weapon, sound::Slot::Weapon, weaponData[pm->ps->weapon].altChargeSnd);
                }
            }
        }
        else {

            if (pm->ps->weaponstate != weaponstate_t::WEAPON_CHARGING && pm->ps->weaponstate != weaponstate_t::WEAPON_DROPPING) {
                if (pm->ps->ammo[weaponData[pm->ps->weapon].ammoIndex] <= 0) {
                    PM_AddEvent(entity_event_t::EV_NOAMMO);
                    pm->ps->weaponTime += 500;
                    return true;
                }

                // charge isn't started, so do it now
                pm->ps->weaponstate = weaponstate_t::WEAPON_CHARGING;
                pm->ps->weaponChargeTime = level.time;

                if (cg_weapons[pm->ps->weapon].chargeSound && pm->gent && !pm->gent->NPC) // HACK: !NPC mostly for bowcaster and weequay
                {
                    G_SoundOnEnt(pm->gent, sound::SoundClass::Weapon, sound::Slot::Weapon, weaponData[pm->ps->weapon].chargeSnd);
                }
            }
        }

        return true; // short-circuit rest of weapon code
    }

    // Only charging weapons should be able to set these states...so....
    //	let's see which fire mode we need to set up now that the buttons are up
    if (pm->ps->weaponstate == weaponstate_t::WEAPON_CHARGING) {
        // weapon has a charge, so let us do an attack
        // dumb, but since we shoot a charged weapon on button-up, we need to repress this button for now
        pm->cmd.buttons |= buttonFlags_t::BUTTON_ATTACK;
        pm->ps->eFlags |= entityFlags_t::EF_FIRING;
    }
    else if (pm->ps->weaponstate == weaponstate_t::WEAPON_CHARGING_ALT) {
        // weapon has a charge, so let us do an alt-attack
        // dumb, but since we shoot a charged weapon on button-up, we need to repress this button for now
        pm->cmd.buttons |= buttonFlags_t::BUTTON_ALT_ATTACK;
        pm->ps->eFlags |= (entityFlags_t::EF_FIRING | entityFlags_t::EF_ALT_FIRING);
    }

    return false; // continue with the rest of the weapon code
}

// Specific weapons can opt to modify the ammo usage based on charges, otherwise if no special case code
//	is handled below, regular ammo usage will happen
//---------------------------------------
static int PM_DoChargingAmmoUsage(int* amount)
//---------------------------------------
{
    int count = 0;

    if (pm->ps->weapon == weapon_t::WP_BOWCASTER && !Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ALT_ATTACK)) {
        // this code is duplicated ( I know, I know ) in G_weapon.cpp for the bowcaster alt-fire
        count = (level.time - pm->ps->weaponChargeTime) / BOWCASTER_CHARGE_UNIT;

        if (count < 1) {
            count = 1;
        }
        else if (count > 5) {
            count = 5;
        }

        if (!(count & 1)) {
            // if we aren't odd, knock us down a level
            count--;
        }

        // Only bother with these checks if we don't have infinite ammo
        if (pm->ps->ammo[weaponData[pm->ps->weapon].ammoIndex] != -1) {
            int dif = pm->ps->ammo[weaponData[pm->ps->weapon].ammoIndex] - *amount * count;

            // If we have enough ammo to do the full charged shot, we are ok
            if (dif < 0) {
                // we are not ok, so hack our chargetime and ammo usage, note that DIF is going to be negative
                count += Q_floorf(dif / (float)*amount);

                if (count < 1) {
                    count = 1;
                }

                // now get a real chargeTime so the duplicated code in g_weapon doesn't get freaked
                pm->ps->weaponChargeTime = level.time - (count * BOWCASTER_CHARGE_UNIT);
            }
        }

        // now that count is cool, get the real ammo usage
        *amount *= count;
    }
    else if ((pm->ps->weapon == weapon_t::WP_BRYAR_PISTOL && Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ALT_ATTACK)) ||
             (pm->ps->weapon == weapon_t::WP_BLASTER_PISTOL && Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ALT_ATTACK))) {
        // this code is duplicated ( I know, I know ) in G_weapon.cpp for the bryar alt-fire
        count = (level.time - pm->ps->weaponChargeTime) / BRYAR_CHARGE_UNIT;

        if (count < 1) {
            count = 1;
        }
        else if (count > 5) {
            count = 5;
        }

        // Only bother with these checks if we don't have infinite ammo
        if (pm->ps->ammo[weaponData[pm->ps->weapon].ammoIndex] != -1) {
            int dif = pm->ps->ammo[weaponData[pm->ps->weapon].ammoIndex] - *amount * count;

            // If we have enough ammo to do the full charged shot, we are ok
            if (dif < 0) {
                // we are not ok, so hack our chargetime and ammo usage, note that DIF is going to be negative
                count += Q_floorf(dif / (float)*amount);

                if (count < 1) {
                    count = 1;
                }

                // now get a real chargeTime so the duplicated code in g_weapon doesn't get freaked
                pm->ps->weaponChargeTime = level.time - (count * BRYAR_CHARGE_UNIT);
            }
        }

        // now that count is cool, get the real ammo usage
        *amount *= count;
    }
    else if (pm->ps->weapon == weapon_t::WP_DEMP2 && Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ALT_ATTACK)) {
        // this code is duplicated ( I know, I know ) in G_weapon.cpp for the demp2 alt-fire
        count = (level.time - pm->ps->weaponChargeTime) / DEMP2_CHARGE_UNIT;

        if (count < 1) {
            count = 1;
        }
        else if (count > 3) {
            count = 3;
        }

        // Only bother with these checks if we don't have infinite ammo
        if (pm->ps->ammo[weaponData[pm->ps->weapon].ammoIndex] != -1) {
            int dif = pm->ps->ammo[weaponData[pm->ps->weapon].ammoIndex] - *amount * count;

            // If we have enough ammo to do the full charged shot, we are ok
            if (dif < 0) {
                // we are not ok, so hack our chargetime and ammo usage, note that DIF is going to be negative
                count += Q_floorf(dif / (float)*amount);

                if (count < 1) {
                    count = 1;
                }

                // now get a real chargeTime so the duplicated code in g_weapon doesn't get freaked
                pm->ps->weaponChargeTime = level.time - (count * DEMP2_CHARGE_UNIT);
            }
        }

        // now that count is cool, get the real ammo usage
        *amount *= count;

        // this is an after-thought.  should probably re-write the function to do this naturally.
        if (*amount > pm->ps->ammo[weaponData[pm->ps->weapon].ammoIndex]) {
            *amount = pm->ps->ammo[weaponData[pm->ps->weapon].ammoIndex];
        }
    }
    else if (pm->ps->weapon == weapon_t::WP_DISRUPTOR &&
             Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ALT_ATTACK)) // BUTTON_ATTACK will have been mapped to BUTTON_ALT_ATTACK if we are zoomed
    {
        // this code is duplicated ( I know, I know ) in G_weapon.cpp for the disruptor alt-fire
        count = (level.time - pm->ps->weaponChargeTime) / DISRUPTOR_CHARGE_UNIT;

        if (count < 1) {
            count = 1;
        }
        else if (count > 10) {
            count = 10;
        }

        // Only bother with these checks if we don't have infinite ammo
        if (pm->ps->ammo[weaponData[pm->ps->weapon].ammoIndex] != -1) {
            int dif = pm->ps->ammo[weaponData[pm->ps->weapon].ammoIndex] - *amount * count;

            // If we have enough ammo to do the full charged shot, we are ok
            if (dif < 0) {
                // we are not ok, so hack our chargetime and ammo usage, note that DIF is going to be negative
                count += Q_floorf(dif / (float)*amount);

                if (count < 1) {
                    count = 1;
                }

                // now get a real chargeTime so the duplicated code in g_weapon doesn't get freaked
                pm->ps->weaponChargeTime = level.time - (count * DISRUPTOR_CHARGE_UNIT);
            }
        }

        // now that count is cool, get the real ammo usage
        *amount *= count;

        // this is an after-thought.  should probably re-write the function to do this naturally.
        if (*amount > pm->ps->ammo[weaponData[pm->ps->weapon].ammoIndex]) {
            *amount = pm->ps->ammo[weaponData[pm->ps->weapon].ammoIndex];
        }
    }

    return count;
}

bool PM_DroidMelee(class_t npc_class)
{
    if (npc_class == class_t::CLASS_PROBE || npc_class == class_t::CLASS_SEEKER || npc_class == class_t::CLASS_INTERROGATOR ||
        npc_class == class_t::CLASS_SENTRY || npc_class == class_t::CLASS_REMOTE) {
        return true;
    }
    return false;
}

void PM_WeaponWampa(void)
{
    // make weapon function
    if (pm->ps->weaponTime > 0) {
        pm->ps->weaponTime -= pml.msec;
        if (pm->ps->weaponTime <= 0) {
            pm->ps->weaponTime = 0;
        }
    }

    // check for weapon change
    // can't change if weapon is firing, but can change again if lowering or raising
    if (pm->ps->weaponTime <= 0 || pm->ps->weaponstate != weaponstate_t::WEAPON_FIRING) {
        if (pm->ps->weapon != UC_Weapon(pm->cmd)) {
            PM_BeginWeaponChange(UC_Weapon(pm->cmd));
        }
    }

    if (pm->ps->weaponTime > 0) {
        return;
    }

    // change weapon if time
    if (pm->ps->weaponstate == weaponstate_t::WEAPON_DROPPING) {
        PM_FinishWeaponChange();
        return;
    }

    if (pm->ps->weapon == weapon_t::WP_SABER && Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ATTACK) && pm->ps->torsoAnim == animNumber_t::BOTH_HANG_IDLE) {
        pm->ps->SaberActivate();
        pm->ps->SaberActivateTrail(150);
        PM_SetAnim(pm, setAnimParts_t::SETANIM_BOTH, animNumber_t::BOTH_HANG_ATTACK, setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD);
        pm->ps->weaponstate = weaponstate_t::WEAPON_FIRING;
        pm->ps->saberBlocked = saberBlockedType_t::BLOCKED_NONE;
        pm->ps->saberMove = saberMoveName_t::LS_READY;
        pm->ps->saberMoveNext = saberMoveName_t::LS_NONE;
    }
    else if (pm->ps->torsoAnim == animNumber_t::BOTH_HANG_IDLE) {
        pm->ps->SaberDeactivateTrail(0);
        pm->ps->weaponstate = weaponstate_t::WEAPON_READY;
        pm->ps->saberMove = saberMoveName_t::LS_READY;
        pm->ps->saberMoveNext = saberMoveName_t::LS_NONE;
    }
}
/*
==============
PM_Weapon

Generates weapon events and modifes the weapon counter
==============
*/
static void PM_Weapon(void)
{
    int addTime, amount, trueCount = 1;
    bool delayed_fire = false;

    if (Any(pm->ps->eFlags & entityFlags_t::EF_HELD_BY_WAMPA)) {
        PM_WeaponWampa();
        return;
    }
    if (Any(pm->ps->eFlags & entityFlags_t::EF_FORCE_DRAINED)) { // being drained
        return;
    }
    if ((pm->ps->forcePowersActive & Bit(forcePowers_t::FP_DRAIN)) && pm->ps->forceDrainEntityNum < ENTITYNUM_WORLD) { // draining
        return;
    }
    if (pm->ps->weapon == weapon_t::WP_SABER && (cg.zoomMode == 3 || !cg.zoomMode || pm->ps->clientNum)) // WP_LIGHTSABER
    { // Separate logic for lightsaber, but not for player when zoomed
        PM_WeaponLightsaber();
        if (pm->gent && pm->gent->client && pm->ps->saber[0].Active() && pm->ps->saberInFlight) { // FIXME: put saberTrail in playerState
            if (pm->gent->client->ps.saberEntityState == saberEntityState_t::SES_RETURNING) {     // turn off the saber trail
                pm->gent->client->ps.SaberDeactivateTrail(75);
            }
            else { // turn on the saber trail
                pm->gent->client->ps.SaberActivateTrail(150);
            }
        }
        return;
    }

    if (PM_InKnockDown(pm->ps) || PM_InRoll(pm->ps)) { // in knockdown
        if (pm->ps->weaponTime > 0) {
            pm->ps->weaponTime -= pml.msec;
            if (pm->ps->weaponTime <= 0) {
                pm->ps->weaponTime = 0;
            }
        }
        return;
    }

    if (pm->gent && pm->gent->client) {
        if (pm->gent->client->fireDelay > 0) { // FIXME: this is going to fire off one frame before you expect, actually
            pm->gent->client->fireDelay -= pml.msec;
            if (pm->gent->client->fireDelay <= 0) { // just finished delay timer
                if (pm->ps->clientNum && pm->ps->weapon == weapon_t::WP_ROCKET_LAUNCHER) {
                    G_SoundOnEnt(pm->gent, sound::SoundClass::Weapon, sound::Slot::Weapon, "sound/weapons/rocket/lock.wav");
                    pm->cmd.buttons |= buttonFlags_t::BUTTON_ALT_ATTACK;
                }
                pm->gent->client->fireDelay = 0;
                delayed_fire = true;
                if ((pm->ps->clientNum < MAX_CLIENTS || PM_ControlledByPlayer()) && pm->ps->weapon == weapon_t::WP_THERMAL && pm->gent->alt_fire) {
                    pm->cmd.buttons |= buttonFlags_t::BUTTON_ALT_ATTACK;
                }
            }
            else {
                if (pm->ps->clientNum && pm->ps->weapon == weapon_t::WP_ROCKET_LAUNCHER && Q_irand(0, 1)) {
                    G_SoundOnEnt(pm->gent, sound::SoundClass::Weapon, sound::Slot::Weapon, "sound/weapons/rocket/tick.wav");
                }
            }
        }
    }

    // don't allow attack until all buttons are up
    if (Any(pm->ps->pm_flags & pmoveFlags_t::PMF_RESPAWNED)) {
        return;
    }

    // check for dead player
    if (pm->ps->stats[statIndex_t::STAT_HEALTH] <= 0) {
        if (pm->gent && pm->gent->client) {
            pm->ps->weapon = weapon_t::WP_NONE;
        }

        if (pm->gent) {
            pm->gent->s.loopSound = 0;
        }
        return;
    }

    // make weapon function
    if (pm->ps->weaponTime > 0) {
        pm->ps->weaponTime -= pml.msec;
        if (pm->ps->weaponTime <= 0) {
            pm->ps->weaponTime = 0;
        }
    }

    // check for weapon change
    // can't change if weapon is firing, but can change again if lowering or raising
    if ((pm->ps->weaponTime <= 0 || pm->ps->weaponstate != weaponstate_t::WEAPON_FIRING) && pm->ps->weaponstate != weaponstate_t::WEAPON_CHARGING_ALT &&
        pm->ps->weaponstate != weaponstate_t::WEAPON_CHARGING) {
        if (pm->ps->weapon != UC_Weapon(pm->cmd) && (!pm->ps->viewEntity || pm->ps->viewEntity >= ENTITYNUM_WORLD) && !PM_DoChargedWeapons()) {
            PM_BeginWeaponChange(UC_Weapon(pm->cmd));
        }
    }

    if (pm->ps->weaponTime > 0) {
        return;
    }

    // change weapon if time
    if (pm->ps->weaponstate == weaponstate_t::WEAPON_DROPPING) {
        PM_FinishWeaponChange();
        return;
    }

    if (pm->ps->weapon == weapon_t::WP_NONE) {
        return;
    }

    if (pm->ps->weaponstate == weaponstate_t::WEAPON_RAISING) {
        // Just selected the weapon
        pm->ps->weaponstate = weaponstate_t::WEAPON_IDLE;

        if (pm->gent && (pm->gent->s.number < MAX_CLIENTS || G_ControlledByPlayer(pm->gent))) {
            PM_SetAnim(pm, setAnimParts_t::SETANIM_TORSO, animNumber_t::BOTH_STAND1, setAnimFlags_t::SETANIM_FLAG_NORMAL);
        }
        else {
            switch (pm->ps->weapon) {
            case weapon_t::WP_BRYAR_PISTOL:
            case weapon_t::WP_BLASTER_PISTOL:
                if (pm->gent && pm->gent->weaponModel[1] > 0) { // dual pistols
                    // FIXME: should be a better way of detecting a dual-pistols user so it's not hardcoded to the saboteurcommando...
                    PM_SetAnim(pm, setAnimParts_t::SETANIM_TORSO, animNumber_t::BOTH_STAND1, setAnimFlags_t::SETANIM_FLAG_NORMAL);
                }
                else { // single pistol
                    PM_SetAnim(pm, setAnimParts_t::SETANIM_TORSO, animNumber_t::TORSO_WEAPONIDLE2, setAnimFlags_t::SETANIM_FLAG_NORMAL);
                }
                break;
            default:
                PM_SetAnim(pm, setAnimParts_t::SETANIM_TORSO, animNumber_t::TORSO_WEAPONIDLE3, setAnimFlags_t::SETANIM_FLAG_NORMAL);
                break;
            }
        }
        return;
    }

    if (pm->gent) {                                                                     // ready to throw thermal again, add it
        if (pm->ps->weapon == weapon_t::WP_THERMAL && pm->gent->weaponModel[0] == -1) { // add the thermal model back in our hand
            // remove anything if we have anything already
            G_RemoveWeaponModels(pm->gent);
            if (weaponData[pm->ps->weapon].weaponMdl[0]) { // might be NONE, so check if it has a model
                G_CreateG2AttachedWeaponModel(pm->gent, weaponData[pm->ps->weapon].weaponMdl, pm->gent->handRBolt, 0);
                // make it sound like we took another one out from... uh.. somewhere...
                if (cg.time > 0) { // this way we don't get that annoying change weapon sound every time a map starts
                    PM_AddEvent(entity_event_t::EV_CHANGE_WEAPON);
                }
            }
        }
    }

    if (!delayed_fire) { // didn't just finish a fire delay
        if (PM_DoChargedWeapons()) {
            // In some cases the charged weapon code may want us to short circuit the rest of the firing code
            return;
        }
        else {
            if (!pm->gent->client->fireDelay                                                                 // not already waiting to fire
                && (pm->ps->clientNum < MAX_CLIENTS || PM_ControlledByPlayer())                              // player
                && pm->ps->weapon == weapon_t::WP_THERMAL                                                    // holding thermal
                && pm->gent                                                                                  // gent
                && pm->gent->client                                                                          // client
                && Any(pm->cmd.buttons & (buttonFlags_t::BUTTON_ATTACK | buttonFlags_t::BUTTON_ALT_ATTACK))) // holding fire
            { // delay the actual firing of the missile until the anim has played some
                if (PM_StandingAnim(pm->ps->legsAnim) || pm->ps->legsAnim == animNumber_t::BOTH_THERMAL_READY) {
                    PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_THERMAL_THROW,
                               setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD);
                }
                PM_SetAnim(pm, setAnimParts_t::SETANIM_TORSO, animNumber_t::BOTH_THERMAL_THROW,
                           setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_RESTART | setAnimFlags_t::SETANIM_FLAG_HOLD);
                pm->gent->client->fireDelay = 300;
                pm->ps->weaponstate = weaponstate_t::WEAPON_FIRING;
                pm->gent->alt_fire = Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ALT_ATTACK);
                return;
            }
        }
    }

    if (!delayed_fire) {
        if (pm->ps->weapon == weapon_t::WP_MELEE && (pm->ps->clientNum < MAX_CLIENTS || PM_ControlledByPlayer())) { // melee
            if ((pm->cmd.buttons & (buttonFlags_t::BUTTON_ATTACK | buttonFlags_t::BUTTON_ALT_ATTACK)) !=
                (buttonFlags_t::BUTTON_ATTACK | buttonFlags_t::BUTTON_ALT_ATTACK)) {                                                // not holding both buttons
                if (Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ATTACK) && Any(pm->ps->pm_flags & pmoveFlags_t::PMF_ATTACK_HELD)) { // held button
                    // clear it
                    pm->cmd.buttons &= ~buttonFlags_t::BUTTON_ATTACK;
                }
                if (Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ALT_ATTACK) && Any(pm->ps->pm_flags & pmoveFlags_t::PMF_ALT_ATTACK_HELD)) { // held button
                    // clear it
                    pm->cmd.buttons &= ~buttonFlags_t::BUTTON_ALT_ATTACK;
                }
            }
        }
        // check for fire
        if (!Any(pm->cmd.buttons & (buttonFlags_t::BUTTON_ATTACK | buttonFlags_t::BUTTON_ALT_ATTACK))) {
            pm->ps->weaponTime = 0;

            if (pm->gent && pm->gent->client && pm->gent->client->fireDelay > 0) { // Still firing
                pm->ps->weaponstate = weaponstate_t::WEAPON_FIRING;
            }
            else if (pm->ps->weaponstate != weaponstate_t::WEAPON_READY) {
                if (!pm->gent || !pm->gent->NPC || pm->gent->attackDebounceTime < level.time) {
                    pm->ps->weaponstate = weaponstate_t::WEAPON_IDLE;
                }
            }

            if (pm->ps->weapon == weapon_t::WP_MELEE && (pm->ps->clientNum < MAX_CLIENTS || PM_ControlledByPlayer()) &&
                PM_KickMove(pm->ps->saberMove)) { // melee, not attacking, clear move
                pm->ps->saberMove = saberMoveName_t::LS_NONE;
            }
            return;
        }
        if (pm->gent->s.m_iVehicleNum != 0) {
            // No Anims if on Veh
        }

        // start the animation even if out of ammo
        else if (pm->gent && pm->gent->client && pm->gent->client->NPC_class == class_t::CLASS_ROCKETTROOPER) {
            if (pm->gent->client->moveType == movetype_t::MT_FLYSWIM) {
                PM_SetAnim(pm, setAnimParts_t::SETANIM_TORSO, animNumber_t::BOTH_ATTACK2,
                           setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_RESTART | setAnimFlags_t::SETANIM_FLAG_HOLD);
            }
            else {
                PM_SetAnim(pm, setAnimParts_t::SETANIM_TORSO, animNumber_t::BOTH_ATTACK1,
                           setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_RESTART | setAnimFlags_t::SETANIM_FLAG_HOLD);
            }
        }
#ifndef BASE_SAVE_COMPAT
        else if (pm->gent && pm->gent->client && pm->gent->client->NPC_class == class_t::CLASS_HAZARD_TROOPER) {
            // Kneel attack
            //--------------
            if (pm->cmd.upmove == -127) {
                PM_SetAnim(pm, setAnimParts_t::SETANIM_TORSO, animNumber_t::BOTH_KNEELATTACK,
                           setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_RESTART | setAnimFlags_t::SETANIM_FLAG_HOLD);
            }
            else {
                PM_SetAnim(pm, setAnimParts_t::SETANIM_TORSO, animNumber_t::BOTH_ATTACK1,
                           setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_RESTART | setAnimFlags_t::SETANIM_FLAG_HOLD);
            }

            // Standing attack
            //-----------------
        }
#endif
        else if (pm->gent && pm->gent->client && pm->gent->client->NPC_class == class_t::CLASS_ASSASSIN_DROID) {
            // Crouched Attack
            if (PM_CrouchAnim(pm->gent->client->ps.legsAnim)) {
                PM_SetAnim(pm, setAnimParts_t::SETANIM_TORSO, animNumber_t::BOTH_ATTACK2,
                           setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_RESTART | setAnimFlags_t::SETANIM_FLAG_HOLDLESS);
            }

            // Standing Attack
            //-----------------
            else {
                //	if (PM_StandingAnim(pm->gent->client->ps.legsAnim))
                //	{
                //		PM_SetAnim(pm,setAnimParts_t::SETANIM_BOTH,animNumber_t::BOTH_ATTACK3,setAnimFlags_t::SETANIM_FLAG_OVERRIDE|setAnimFlags_t::SETANIM_FLAG_RESTART|setAnimFlags_t::SETANIM_FLAG_HOLDLESS);
                //	}
                //	else
                {
                    PM_SetAnim(pm, setAnimParts_t::SETANIM_TORSO, animNumber_t::BOTH_ATTACK3,
                               setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_RESTART | setAnimFlags_t::SETANIM_FLAG_HOLDLESS);
                }
            }
        }
        else {
            switch (pm->ps->weapon) {
                /*
            case weapon_t::WP_SABER://1 - handed
                PM_SetAnim(pm,setAnimParts_t::SETANIM_TORSO,animNumber_t::BOTH_ATTACK1,setAnimFlags_t::SETANIM_FLAG_OVERRIDE|setAnimFlags_t::SETANIM_FLAG_RESTART|setAnimFlags_t::SETANIM_FLAG_HOLD);
                break;
    */
            case weapon_t::WP_BRYAR_PISTOL:                     // 1-handed
            case weapon_t::WP_BLASTER_PISTOL:                   // 1-handed
                if (pm->gent && pm->gent->weaponModel[1] > 0) { // dual pistols
                    PM_SetAnim(pm, setAnimParts_t::SETANIM_TORSO, animNumber_t::BOTH_GUNSIT1,
                               setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_RESTART | setAnimFlags_t::SETANIM_FLAG_HOLD);
                }
                else { // single pistol
                    PM_SetAnim(pm, setAnimParts_t::SETANIM_TORSO, animNumber_t::BOTH_ATTACK2,
                               setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_RESTART | setAnimFlags_t::SETANIM_FLAG_HOLD);
                }
                break;

            case weapon_t::WP_MELEE:

                // since there's no RACE_BOTS, I listed all the droids that have might have melee attacks - dmv
                if (pm->gent && pm->gent->client) {
                    if (PM_DroidMelee(pm->gent->client->NPC_class)) {
                        if (Q_irand(0, 1))
                            PM_SetAnim(pm, setAnimParts_t::SETANIM_BOTH, animNumber_t::BOTH_MELEE1,
                                       setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD);
                        else
                            PM_SetAnim(pm, setAnimParts_t::SETANIM_BOTH, animNumber_t::BOTH_MELEE2,
                                       setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD);
                    }
                    else {
                        std::optional<animNumber_t> anim;
                        if ((pm->ps->clientNum < MAX_CLIENTS || PM_ControlledByPlayer()) && g_debugMelee->integer) {
                            if (Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ALT_ATTACK)) {
                                if (Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ATTACK)) {
                                    PM_TryGrab();
                                }
                                else if (!Any(pm->ps->pm_flags & pmoveFlags_t::PMF_ALT_ATTACK_HELD)) {
                                    PM_CheckKick();
                                }
                            }
                            else if (!Any(pm->ps->pm_flags & pmoveFlags_t::PMF_ATTACK_HELD)) {
                                anim = PM_PickAnim(pm->gent, animNumber_t::BOTH_MELEE1, animNumber_t::BOTH_MELEE2);
                            }
                        }
                        else {
                            anim = PM_PickAnim(pm->gent, animNumber_t::BOTH_MELEE1, animNumber_t::BOTH_MELEE2);
                        }
                        if (anim) {
                            if (VectorCompare(pm->ps->velocity, vec3_origin) && pm->cmd.upmove >= 0) {
                                PM_SetAnim(pm, setAnimParts_t::SETANIM_BOTH, *anim,
                                           setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD | setAnimFlags_t::SETANIM_FLAG_RESTART);
                            }
                            else {
                                PM_SetAnim(pm, setAnimParts_t::SETANIM_TORSO, *anim,
                                           setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD | setAnimFlags_t::SETANIM_FLAG_RESTART);
                            }
                        }
                    }
                }
                break;

            case weapon_t::WP_TUSKEN_RIFLE:
                if (Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ALT_ATTACK)) { // shoot
                    // in alt-fire, sniper mode
                    PM_SetAnim(pm, setAnimParts_t::SETANIM_TORSO, animNumber_t::BOTH_ATTACK4,
                               setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD);
                }
                else {                                                                                                             // melee
                    animNumber_t anim = PM_PickAnim(pm->gent, animNumber_t::BOTH_TUSKENATTACK1, animNumber_t::BOTH_TUSKENATTACK3); // Rifle
                    if (VectorCompare(pm->ps->velocity, vec3_origin) && pm->cmd.upmove >= 0) {
                        PM_SetAnim(pm, setAnimParts_t::SETANIM_BOTH, anim,
                                   setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD | setAnimFlags_t::SETANIM_FLAG_RESTART);
                    }
                    else {
                        PM_SetAnim(pm, setAnimParts_t::SETANIM_TORSO, anim,
                                   setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD | setAnimFlags_t::SETANIM_FLAG_RESTART);
                    }
                }
                break;

            case weapon_t::WP_TUSKEN_STAFF:

                if (pm->gent && pm->gent->client) {
                    animNumber_t anim;
                    setAnimFlags_t flags = (setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD | setAnimFlags_t::SETANIM_FLAG_RESTART);
                    if ((pm->ps->clientNum < MAX_CLIENTS || PM_ControlledByPlayer())) { // player
                        if (Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ALT_ATTACK)) {
                            if (Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ATTACK)) {
                                anim = animNumber_t::BOTH_TUSKENATTACK3;
                            }
                            else {
                                anim = animNumber_t::BOTH_TUSKENATTACK2;
                            }
                        }
                        else {
                            anim = animNumber_t::BOTH_TUSKENATTACK1;
                        }
                    }
                    else { // npc
                        if (Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ALT_ATTACK)) {
                            anim = animNumber_t::BOTH_TUSKENLUNGE1;
                            if (pm->ps->torsoAnimTimer > 0) {
                                flags &= ~setAnimFlags_t::SETANIM_FLAG_RESTART;
                            }
                        }
                        else {
                            anim = PM_PickAnim(pm->gent, animNumber_t::BOTH_TUSKENATTACK1, animNumber_t::BOTH_TUSKENATTACK3);
                        }
                    }
                    if (VectorCompare(pm->ps->velocity, vec3_origin) && pm->cmd.upmove >= 0) {
                        PM_SetAnim(pm, setAnimParts_t::SETANIM_BOTH, anim, flags, 0);
                    }
                    else {
                        PM_SetAnim(pm, setAnimParts_t::SETANIM_TORSO, anim, flags, 0);
                    }
                }
                break;

            case weapon_t::WP_NOGHRI_STICK:

                if (pm->gent && pm->gent->client) {
                    animNumber_t anim;
                    if (Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ATTACK)) {
                        anim = animNumber_t::BOTH_ATTACK3;
                    }
                    else {
                        anim = PM_PickAnim(pm->gent, animNumber_t::BOTH_TUSKENATTACK1, animNumber_t::BOTH_TUSKENATTACK3);
                    }
                    if (anim != animNumber_t::BOTH_ATTACK3 && VectorCompare(pm->ps->velocity, vec3_origin) && pm->cmd.upmove >= 0) {
                        PM_SetAnim(pm, setAnimParts_t::SETANIM_BOTH, anim,
                                   setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD | setAnimFlags_t::SETANIM_FLAG_RESTART);
                    }
                    else {
                        PM_SetAnim(pm, setAnimParts_t::SETANIM_TORSO, anim,
                                   setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD | setAnimFlags_t::SETANIM_FLAG_RESTART);
                    }
                }
                break;

            case weapon_t::WP_BLASTER:
                PM_SetAnim(pm, setAnimParts_t::SETANIM_TORSO, animNumber_t::BOTH_ATTACK3,
                           setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD | setAnimFlags_t::SETANIM_FLAG_RESTART);
                break;

            case weapon_t::WP_DISRUPTOR:
                if (((pm->ps->clientNum >= MAX_CLIENTS && !PM_ControlledByPlayer()) && pm->gent && pm->gent->NPC &&
                     Any(pm->gent->NPC->scriptFlags & scriptFlags_t::SCF_ALT_FIRE)) ||
                    ((pm->ps->clientNum < MAX_CLIENTS || PM_ControlledByPlayer()) && cg.zoomMode == 2)) { // NPC or player in alt-fire, sniper mode
                    PM_SetAnim(pm, setAnimParts_t::SETANIM_TORSO, animNumber_t::BOTH_ATTACK4,
                               setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD);
                }
                else { // in primary fire mode
                    PM_SetAnim(pm, setAnimParts_t::SETANIM_TORSO, animNumber_t::BOTH_ATTACK3,
                               setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD | setAnimFlags_t::SETANIM_FLAG_RESTART);
                }
                break;

            case weapon_t::WP_BOT_LASER:
                PM_SetAnim(pm, setAnimParts_t::SETANIM_TORSO, animNumber_t::BOTH_ATTACK1,
                           setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_RESTART | setAnimFlags_t::SETANIM_FLAG_HOLD);
                break;

            case weapon_t::WP_THERMAL:
                if ((pm->ps->clientNum >= MAX_CLIENTS && !PM_ControlledByPlayer())) {
                    if (PM_StandingAnim(pm->ps->legsAnim)) {
                        PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_ATTACK10,
                                   setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD);
                    }
                    PM_SetAnim(pm, setAnimParts_t::SETANIM_TORSO, animNumber_t::BOTH_ATTACK10,
                               setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_RESTART | setAnimFlags_t::SETANIM_FLAG_HOLD);
                }
                else {
                    if (cg.renderingThirdPerson) {
                        if (PM_StandingAnim(pm->ps->legsAnim) || pm->ps->legsAnim == animNumber_t::BOTH_THERMAL_READY) {
                            PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_THERMAL_THROW,
                                       setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD);
                        }
                        PM_SetAnim(pm, setAnimParts_t::SETANIM_TORSO, animNumber_t::BOTH_THERMAL_THROW,
                                   setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD); //|SETANIM_FLAG_RESTART
                    }
                    else {
                        PM_SetAnim(pm, setAnimParts_t::SETANIM_TORSO, animNumber_t::BOTH_ATTACK2,
                                   setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_RESTART | setAnimFlags_t::SETANIM_FLAG_HOLD);
                    }
                }
                break;

            case weapon_t::WP_EMPLACED_GUN:
                // Guess we don't play an attack animation?  Maybe we should have a custom one??
                break;

            case weapon_t::WP_NONE:
                // no anim
                break;

            case weapon_t::WP_REPEATER:
                if (pm->gent && pm->gent->client && pm->gent->client->NPC_class == class_t::CLASS_GALAKMECH) { //
                    if (Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ALT_ATTACK)) {
                        PM_SetAnim(pm, setAnimParts_t::SETANIM_TORSO, animNumber_t::BOTH_ATTACK3,
                                   setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_RESTART | setAnimFlags_t::SETANIM_FLAG_HOLD);
                    }
                    else {
                        PM_SetAnim(pm, setAnimParts_t::SETANIM_TORSO, animNumber_t::BOTH_ATTACK1,
                                   setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_RESTART | setAnimFlags_t::SETANIM_FLAG_HOLD);
                    }
                }
                else {
                    PM_SetAnim(pm, setAnimParts_t::SETANIM_TORSO, animNumber_t::BOTH_ATTACK3,
                               setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_RESTART | setAnimFlags_t::SETANIM_FLAG_HOLD);
                }
                break;

            case weapon_t::WP_TRIP_MINE:
            case weapon_t::WP_DET_PACK:
                PM_SetAnim(pm, setAnimParts_t::SETANIM_TORSO, animNumber_t::BOTH_ATTACK11,
                           setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_RESTART | setAnimFlags_t::SETANIM_FLAG_HOLD);
                break;

            default: // 2-handed heavy weapon
                PM_SetAnim(pm, setAnimParts_t::SETANIM_TORSO, animNumber_t::BOTH_ATTACK3,
                           setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_RESTART | setAnimFlags_t::SETANIM_FLAG_HOLD);
                break;
            }
        }
    }

    if (Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ALT_ATTACK)) {
        amount = weaponData[pm->ps->weapon].altEnergyPerShot;
    }
    else {
        amount = weaponData[pm->ps->weapon].energyPerShot;
    }

    if ((pm->ps->weaponstate == weaponstate_t::WEAPON_CHARGING) || (pm->ps->weaponstate == weaponstate_t::WEAPON_CHARGING_ALT)) {
        // charging weapons may want to do their own ammo logic.
        trueCount = PM_DoChargingAmmoUsage(&amount);
    }

    pm->ps->weaponstate = weaponstate_t::WEAPON_FIRING;

    // take an ammo away if not infinite
    if (pm->ps->ammo[weaponData[pm->ps->weapon].ammoIndex] != -1) {
        // enough energy to fire this weapon?
        if ((pm->ps->ammo[weaponData[pm->ps->weapon].ammoIndex] - amount) >= 0) {
            pm->ps->ammo[weaponData[pm->ps->weapon].ammoIndex] -= amount;
        }
        else // Not enough energy
        {
            if (!Any(pm->ps->eFlags & entityFlags_t::EF_LOCKED_TO_WEAPON)) {
                // Switch weapons
                PM_AddEvent(entity_event_t::EV_NOAMMO);
                pm->ps->weaponTime += 500;
            }
            return;
        }
    }

    if (pm->gent && pm->gent->client && pm->gent->client->fireDelay > 0) { // FIXME: this is going to fire off one frame before you expect, actually
        // Clear these out since we're not actually firing yet
        pm->ps->eFlags &= ~entityFlags_t::EF_FIRING;
        pm->ps->eFlags &= ~entityFlags_t::EF_ALT_FIRING;
        return;
    }

    if (pm->ps->weapon == weapon_t::WP_EMPLACED_GUN) {
        if (pm->gent && pm->gent->owner &&
            pm->gent->owner->e_UseFunc == useFunc_t::useF_eweb_use) { // eweb always shoots alt-fire, for proper effects and sounds
            PM_AddEvent(entity_event_t::EV_ALT_FIRE);
            addTime = weaponData[pm->ps->weapon].altFireTime;
        }
        else { // emplaced gun always shoots normal fire
            PM_AddEvent(entity_event_t::EV_FIRE_WEAPON);
            addTime = weaponData[pm->ps->weapon].fireTime;
        }
    }
    else if ((pm->ps->weapon == weapon_t::WP_MELEE && (pm->ps->clientNum >= MAX_CLIENTS || !g_debugMelee->integer)) ||
             pm->ps->weapon == weapon_t::WP_TUSKEN_STAFF ||
             (pm->ps->weapon == weapon_t::WP_TUSKEN_RIFLE && !Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ALT_ATTACK))) {
        PM_AddEvent(entity_event_t::EV_FIRE_WEAPON);
        addTime = pm->ps->torsoAnimTimer;
    }
    else if (Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ALT_ATTACK)) {
        PM_AddEvent(entity_event_t::EV_ALT_FIRE);
        addTime = weaponData[pm->ps->weapon].altFireTime;
        if (pm->ps->weapon == weapon_t::WP_THERMAL) { // threw our thermal
            if (pm->gent) {                           // remove the thermal model if we had it.
                G_RemoveWeaponModels(pm->gent);
                if ((pm->ps->clientNum >= MAX_CLIENTS && !PM_ControlledByPlayer())) { // NPCs need to know when to put the thermal back in their hand
                    pm->ps->weaponTime = pm->ps->torsoAnimTimer - 500;
                }
            }
        }
    }
    else {
        if (pm->ps->clientNum                                    // NPC
            && !PM_ControlledByPlayer()                          // not under player control
            && pm->ps->weapon == weapon_t::WP_THERMAL            // using thermals
            && pm->ps->torsoAnim != animNumber_t::BOTH_ATTACK10) // not in the throw anim
        {                                                        // oops, got knocked out of the anim, don't throw the thermal
            return;
        }
        PM_AddEvent(entity_event_t::EV_FIRE_WEAPON);
        addTime = weaponData[pm->ps->weapon].fireTime;

        switch (pm->ps->weapon) {
        case weapon_t::WP_REPEATER:
            // repeater is supposed to do smoke after sustained bursts
            pm->ps->weaponShotCount++;
            break;
        case weapon_t::WP_BOWCASTER:
            addTime *= ((trueCount < 3) ? 0.35f : 1.0f); // if you only did a small charge shot with the bowcaster, use less time between shots
            break;
        case weapon_t::WP_THERMAL:
            if (pm->gent) { // remove the thermal model if we had it.
                G_RemoveWeaponModels(pm->gent);
                if ((pm->ps->clientNum >= MAX_CLIENTS && !PM_ControlledByPlayer())) { // NPCs need to know when to put the thermal back in their hand
                    pm->ps->weaponTime = pm->ps->torsoAnimTimer - 500;
                }
            }
            break;
        default:
            break;
        }
    }

    if (!PM_ControlledByPlayer()) {
        if (pm->gent && pm->gent->NPC != nullptr) { // NPCs have their own refire logic
            return;
        }
    }

    if (g_timescale != nullptr) {
        if (g_timescale->value < 1.0f) {
            if (!MatrixMode) { // Special test for Matrix Mode (tm)
                if (pm->ps->clientNum == 0 && !player_locked &&
                    (pm->ps->forcePowersActive & Bit(forcePowers_t::FP_SPEED) ||
                     pm->ps->forcePowersActive & Bit(forcePowers_t::FP_RAGE))) { // player always fires at normal speed
                    addTime *= g_timescale->value;
                }
                else if (g_entities[pm->ps->clientNum].client &&
                         (pm->ps->forcePowersActive & Bit(forcePowers_t::FP_SPEED) || pm->ps->forcePowersActive & Bit(forcePowers_t::FP_RAGE))) {
                    addTime *= g_timescale->value;
                }
            }
        }
    }

    pm->ps->weaponTime += addTime;
    pm->ps->lastShotTime = level.time; // so we know when the last time we fired our gun is

    // HACK!!!!!
    if (pm->ps->ammo[weaponData[pm->ps->weapon].ammoIndex] <= 0) {
        if (pm->ps->weapon == weapon_t::WP_THERMAL || pm->ps->weapon == weapon_t::WP_TRIP_MINE) {
            // because these weapons have the ammo attached to the hand, we should switch weapons when the last one is thrown, otherwise it will look silly
            //	NOTE: could also switch to an empty had version, but was told we aren't getting any new models at this point
            CG_OutOfAmmoChange();
            PM_SetAnim(pm, setAnimParts_t::SETANIM_TORSO, animNumber_t::TORSO_DROPWEAP1 + 2,
                       setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD); // hack weapon down!
            pm->ps->weaponTime = 50;
        }
    }
}

/*
==============
PM_VehicleWeapon

Generates weapon events and modifes the weapon counter
==============
*/
static void PM_VehicleWeapon(void)
{
    int addTime = 0;
    bool delayed_fire = false;

    if (pm->ps->weapon == weapon_t::WP_NONE) {
        return;
    }

    if (pm->gent && pm->gent->client && pm->gent->client->fireDelay > 0) { // FIXME: this is going to fire off one frame before you expect, actually
        pm->gent->client->fireDelay -= pml.msec;
        if (pm->gent->client->fireDelay <= 0) { // just finished delay timer
            if (pm->ps->clientNum && pm->ps->weapon == weapon_t::WP_ROCKET_LAUNCHER) {
                G_SoundOnEnt(pm->gent, sound::SoundClass::Weapon, sound::Slot::Weapon, "sound/weapons/rocket/lock.wav");
                pm->cmd.buttons |= buttonFlags_t::BUTTON_ALT_ATTACK;
            }
            pm->gent->client->fireDelay = 0;
            delayed_fire = true;
        }
        else {
            if (pm->ps->clientNum && pm->ps->weapon == weapon_t::WP_ROCKET_LAUNCHER && Q_irand(0, 1)) {
                G_SoundOnEnt(pm->gent, sound::SoundClass::Weapon, sound::Slot::Weapon, "sound/weapons/rocket/tick.wav");
            }
        }
    }

    // don't allow attack until all buttons are up
    if (Any(pm->ps->pm_flags & pmoveFlags_t::PMF_RESPAWNED)) {
        return;
    }

    // check for dead player
    if (pm->ps->stats[statIndex_t::STAT_HEALTH] <= 0) {
        if (pm->gent) {
            pm->gent->s.loopSound = 0;
        }
        return;
    }

    // make weapon function
    if (pm->ps->weaponTime > 0) {
        pm->ps->weaponTime -= pml.msec;
        if (pm->ps->weaponTime <= 0) {
            pm->ps->weaponTime = 0;
        }
    }

    if (pm->ps->weaponTime > 0) {
        return;
    }

    // change weapon if time
    if (pm->ps->weaponstate == weaponstate_t::WEAPON_DROPPING) {
        PM_FinishWeaponChange();
        return;
    }

    if (PM_DoChargedWeapons()) {
        // In some cases the charged weapon code may want us to short circuit the rest of the firing code
        return;
    }

    if (!delayed_fire) {
        // check for fire
        if (!Any(pm->cmd.buttons & (buttonFlags_t::BUTTON_ATTACK | buttonFlags_t::BUTTON_ALT_ATTACK))) {
            pm->ps->weaponTime = 0;

            if (pm->gent && pm->gent->client && pm->gent->client->fireDelay > 0) { // Still firing
                pm->ps->weaponstate = weaponstate_t::WEAPON_FIRING;
            }
            else if (pm->ps->weaponstate != weaponstate_t::WEAPON_READY) {
                if (!pm->gent || !pm->gent->NPC || pm->gent->attackDebounceTime < level.time) {
                    pm->ps->weaponstate = weaponstate_t::WEAPON_IDLE;
                }
            }

            return;
        }
    }

    pm->ps->weaponstate = weaponstate_t::WEAPON_FIRING;

    if (pm->gent && pm->gent->client && pm->gent->client->fireDelay > 0) { // FIXME: this is going to fire off one frame before you expect, actually
        // Clear these out since we're not actually firing yet
        pm->ps->eFlags &= ~entityFlags_t::EF_FIRING;
        pm->ps->eFlags &= ~entityFlags_t::EF_ALT_FIRING;
        return;
    }

    if (Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ALT_ATTACK)) {
        PM_AddEvent(entity_event_t::EV_ALT_FIRE);
        // addTime = weaponData[pm->ps->weapon].altFireTime;
    }
    else {
        PM_AddEvent(entity_event_t::EV_FIRE_WEAPON);
        // TODO: Use the real weapon fire time from the vehicle cfg file.
        // addTime = weaponData[pm->ps->weapon].fireTime;
    }

    /*	if(pm->gent && pm->gent->NPC != nullptr )
        {//NPCs have their own refire logic
            return;
        }*/

    if (g_timescale != nullptr) {
        if (g_timescale->value < 1.0f) {
            if (!MatrixMode) { // Special test for Matrix Mode (tm)
                if (pm->ps->clientNum == 0 && !player_locked &&
                    (pm->ps->forcePowersActive & Bit(forcePowers_t::FP_SPEED) ||
                     pm->ps->forcePowersActive & Bit(forcePowers_t::FP_RAGE))) { // player always fires at normal speed
                    addTime *= g_timescale->value;
                }
                else if (g_entities[pm->ps->clientNum].client &&
                         (pm->ps->forcePowersActive & Bit(forcePowers_t::FP_SPEED) || pm->ps->forcePowersActive & Bit(forcePowers_t::FP_RAGE))) {
                    addTime *= g_timescale->value;
                }
            }
        }
    }

    pm->ps->weaponTime += addTime;
    pm->ps->lastShotTime = level.time; // so we know when the last time we fired our gun is
}

extern void ForceHeal(gentity_t* self);
extern void ForceTelepathy(gentity_t* self);
extern void ForceRage(gentity_t* self);
extern void ForceProtect(gentity_t* self);
extern void ForceAbsorb(gentity_t* self);
extern void ForceSeeing(gentity_t* self);
void PM_CheckForceUseButton(gentity_t* ent, usercmd_t* ucmd)
{
    if (!ent) {
        return;
    }
    if (Any(ucmd->buttons & buttonFlags_t::BUTTON_USE_FORCE)) {
        if (!Any(ent->client->ps.pm_flags & pmoveFlags_t::PMF_USEFORCE_HELD)) {
            // impulse one shot
            switch (showPowers[cg.forcepowerSelect]) {
            case forcePowers_t::FP_HEAL:
                ForceHeal(ent);
                break;
            case forcePowers_t::FP_SPEED:
                ForceSpeed(ent);
                break;
            case forcePowers_t::FP_PUSH:
                ForceThrow(ent, false);
                break;
            case forcePowers_t::FP_PULL:
                ForceThrow(ent, true);
                break;
            case forcePowers_t::FP_TELEPATHY:
                ForceTelepathy(ent);
                break;
                // Added 01/20/03 by AReis.
                // New Jedi Academy powers.
            case forcePowers_t::FP_RAGE: // duration - speed, invincibility and extra damage for short period, drains your health and leaves you weak and slow
                                         // afterwards.
                ForceRage(ent);
                break;
            case forcePowers_t::FP_PROTECT: // duration - protect against physical/energy (level 1 stops blaster/energy bolts, level 2 stops projectiles, level
                                            // 3 protects against explosions)
                ForceProtect(ent);
                break;
            case forcePowers_t::FP_ABSORB: // duration - protect against dark force powers (grip, lightning, drain - maybe push/pull, too?)
                ForceAbsorb(ent);
                break;
            case forcePowers_t::FP_SEE: // duration - detect/see hidden enemies
                ForceSeeing(ent);
                break;
            default:
                break;
            }
        }
        // these stay are okay to call every frame button is down
        switch (showPowers[cg.forcepowerSelect]) {
        case forcePowers_t::FP_LEVITATION:
            ucmd->upmove = 127;
            break;
        case forcePowers_t::FP_GRIP:
            ucmd->buttons |= buttonFlags_t::BUTTON_FORCEGRIP;
            break;
        case forcePowers_t::FP_LIGHTNING:
            ucmd->buttons |= buttonFlags_t::BUTTON_FORCE_LIGHTNING;
            break;
        case forcePowers_t::FP_DRAIN:
            // FIXME! Failing at WP_ForcePowerUsable(). -AReis
            ucmd->buttons |= buttonFlags_t::BUTTON_FORCE_DRAIN;
            break;
        default:
            //			Q_Println("Use Force: Unhandled force: {}",  showPowers[cg.forcepowerSelect] );
            break;
        }
        ent->client->ps.pm_flags |= pmoveFlags_t::PMF_USEFORCE_HELD;
    }
    else // not pressing USE_FORCE
    {
        ent->client->ps.pm_flags &= ~pmoveFlags_t::PMF_USEFORCE_HELD;
    }
}

/*
================
PM_ForcePower
================
sends event to client for client side fx, not used
*/

/*
static void PM_ForcePower(void)
{
    // check for item using
    if ( Any( pm->cmd.buttons & buttonFlags_t::BUTTON_USE_FORCE ) )
    {
        if ( ! Any( pm->ps->pm_flags & PMF_USE_FORCE ) )
        {
            pm->ps->pm_flags |= PMF_USE_FORCE;
            PM_AddEvent( entity_event_t::EV_USE_FORCE);
            return;
        }
    }
    else
    {
        pm->ps->pm_flags &= ~PMF_USE_FORCE;
    }
}
*/

/*
================
PM_DropTimers
================
*/
static void PM_DropTimers(void)
{
    // drop misc timing counter
    if (pm->ps->pm_time) {
        if (pml.msec >= pm->ps->pm_time) {
            pm->ps->pm_flags &= ~pmoveFlags_t::PMF_ALL_TIMES;
            pm->ps->pm_time = 0;
        }
        else {
            pm->ps->pm_time -= pml.msec;
        }
    }

    // drop legs animation counter
    if (pm->ps->legsAnimTimer > 0) {
        int newTime = pm->ps->legsAnimTimer - pml.msec;

        if (newTime < 0) {
            newTime = 0;
        }

        PM_SetLegsAnimTimer(pm->gent, &pm->ps->legsAnimTimer, newTime);
    }

    // drop torso animation counter
    if (pm->ps->torsoAnimTimer > 0) {
        int newTime = pm->ps->torsoAnimTimer - pml.msec;

        if (newTime < 0) {
            newTime = 0;
        }

        PM_SetTorsoAnimTimer(pm->gent, &pm->ps->torsoAnimTimer, newTime);
    }
}

void PM_SetSpecialMoveValues(void)
{
    Flying = flyMode_t::FLY_NONE;
    if (pm->gent) {
        if (pm->gent->client && pm->gent->client->moveType == movetype_t::MT_FLYSWIM) {
            Flying = flyMode_t::FLY_NORMAL;
        }
        else if (pm->gent && pm->gent->client && pm->gent->client->NPC_class == class_t::CLASS_VEHICLE) {
            if (pm->gent->m_pVehicle->m_pVehicleInfo->type == vehicleType_t::VH_FIGHTER) {
                Flying = flyMode_t::FLY_VEHICLE;
            }
            else if (pm->gent->m_pVehicle->m_pVehicleInfo->hoverHeight > 0) { // FIXME: or just check for hoverHeight?
                Flying = flyMode_t::FLY_HOVER;
            }
        }
    }

    if (g_timescale != nullptr) {
        if (g_timescale->value < 1.0f) {
            if (!MatrixMode) {
                if (pm->ps->clientNum == 0 && !player_locked &&
                    (pm->ps->forcePowersActive & Bit(forcePowers_t::FP_SPEED) || pm->ps->forcePowersActive & Bit(forcePowers_t::FP_RAGE))) {
                    pml.frametime *= (1.0f / g_timescale->value);
                }
                else if (g_entities[pm->ps->clientNum].client &&
                         (pm->ps->forcePowersActive & Bit(forcePowers_t::FP_SPEED) || pm->ps->forcePowersActive & Bit(forcePowers_t::FP_RAGE))) {
                    pml.frametime *= (1.0f / g_timescale->value);
                }
            }
        }
    }
}

extern float cg_zoomFov; // from cg_view.cpp

//-------------------------------------------
void PM_AdjustAttackStates(pmove_t* pm)
//-------------------------------------------
{
    int amount;

    if (!g_saberAutoBlocking->integer && !g_saberNewControlScheme->integer && Any(pm->cmd.buttons & buttonFlags_t::BUTTON_FORCE_FOCUS)) {
        pm->ps->saberBlockingTime = pm->cmd.serverTime + 100;
        pm->cmd.buttons &= ~buttonFlags_t::BUTTON_ATTACK;
        pm->cmd.buttons &= ~buttonFlags_t::BUTTON_ALT_ATTACK;
    }
    // get ammo usage
    if (Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ALT_ATTACK)) {
        amount = pm->ps->ammo[weaponData[pm->ps->weapon].ammoIndex] - weaponData[pm->ps->weapon].altEnergyPerShot;
    }
    else {
        amount = pm->ps->ammo[weaponData[pm->ps->weapon].ammoIndex] - weaponData[pm->ps->weapon].energyPerShot;
    }

    if (pm->ps->weapon == weapon_t::WP_SABER && (!cg.zoomMode || pm->ps->clientNum)) { // don't let the alt-attack be interpreted as an actual attack command
        if (pm->ps->saberInFlight) {
            pm->cmd.buttons &= ~buttonFlags_t::BUTTON_ALT_ATTACK;
            // FIXME: what about alt-attack modifier button?
            if ((!pm->ps->dualSabers || !pm->ps->saber[1].Active())) { // saber not in hand, can't swing it
                pm->cmd.buttons &= ~buttonFlags_t::BUTTON_ATTACK;
            }
        }
        // saber staff alt-attack does a special attack anim, non-throwable sabers do kicks
        if (pm->ps->saberAnimLevel != saber_styles_t::SS_STAFF &&
            !Any(pm->ps->saber[0].saberFlags & saberFlags_t::SFL_NOT_THROWABLE)) { // using a throwable saber, so remove the saber throw button
            if (!g_saberNewControlScheme->integer && PM_CanDoKata()) {             // old control scheme - alt-attack + attack does kata
            }
            else { // new control scheme - alt-attack doesn't have anything to do with katas, safe to clear it here
                pm->cmd.buttons &= ~buttonFlags_t::BUTTON_ALT_ATTACK;
            }
        }
    }

    // disruptor alt-fire should toggle the zoom mode, but only bother doing this for the player?
    if (pm->ps->weapon == weapon_t::WP_DISRUPTOR && pm->gent && (pm->gent->s.number < MAX_CLIENTS || G_ControlledByPlayer(pm->gent)) &&
        pm->ps->weaponstate != weaponstate_t::WEAPON_DROPPING) {
        // we are not alt-firing yet, but the alt-attack button was just pressed and
        //	we either are ducking ( in which case we don't care if they are moving )...or they are not ducking...and also not moving right/forward.
        if (!Any(pm->ps->eFlags & entityFlags_t::EF_ALT_FIRING) && Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ALT_ATTACK) &&
            (pm->cmd.upmove < 0 || (!pm->cmd.forwardmove && !pm->cmd.rightmove))) {
            // We just pressed the alt-fire key
            if (cg.zoomMode == 0 || cg.zoomMode == 3) {
                G_SoundOnEnt(pm->gent, sound::SoundClass::Weapon, sound::Slot::None, "sound/weapons/disruptor/zoomstart.wav");
                // not already zooming, so do it now
                cg.zoomMode = 2;
                cg.zoomLocked = false;
                cg_zoomFov = 80.0f; // Any(cg.overrides.active&cgOverrideFlags_t::CG_OVERRIDE_FOV) ? cg.overrides.fov : cg_fov.value;
            }
            else if (cg.zoomMode == 2) {
                G_SoundOnEnt(pm->gent, sound::SoundClass::Weapon, sound::Slot::None, "sound/weapons/disruptor/zoomend.wav");
                // already zooming, so must be wanting to turn it off
                cg.zoomMode = 0;
                cg.zoomTime = cg.time;
                cg.zoomLocked = false;
            }
        }
        else if (!Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ALT_ATTACK)) {
            // Not pressing zoom any more
            if (cg.zoomMode == 2) {
                // were zooming in, so now lock the zoom
                cg.zoomLocked = true;
            }
        }

        if (Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ATTACK)) {
            // If we are zoomed, we should switch the ammo usage to the alt-fire, otherwise, we'll
            //	just use whatever ammo was selected from above
            if (cg.zoomMode == 2) {
                amount = pm->ps->ammo[weaponData[pm->ps->weapon].ammoIndex] - weaponData[pm->ps->weapon].altEnergyPerShot;
            }
        }
        else {
            // alt-fire button pressing doesn't use any ammo
            amount = 0;
        }
    }

    // Check for binocular specific mode
    if (cg.zoomMode == 1 && pm->gent && (pm->gent->s.number < MAX_CLIENTS || G_ControlledByPlayer(pm->gent))) //
    {
        if (Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ALT_ATTACK) && pm->ps->batteryCharge) {
            // zooming out
            cg.zoomLocked = false;
            cg.zoomDir = 1;
        }
        else if (Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ATTACK) && pm->ps->batteryCharge) {
            // zooming in
            cg.zoomLocked = false;
            cg.zoomDir = -1;
        }
        else {
            // if no buttons are down, we should be in a locked state
            cg.zoomLocked = true;
        }

        // kill buttons and associated firing flags so we can't fire
        pm->ps->eFlags &= ~entityFlags_t::EF_FIRING;
        pm->ps->eFlags &= ~entityFlags_t::EF_ALT_FIRING;
        pm->cmd.buttons &= ~(buttonFlags_t::BUTTON_ALT_ATTACK | buttonFlags_t::BUTTON_ATTACK);
    }

    // set the firing flag for continuous beam weapons, phaser will fire even if out of ammo
    if (((Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ATTACK) || Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ALT_ATTACK)) &&
         (amount >= 0 || pm->ps->weapon == weapon_t::WP_SABER))) {
        if (Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ALT_ATTACK)) {
            pm->ps->eFlags |= entityFlags_t::EF_ALT_FIRING;
            if (pm->ps->clientNum < MAX_CLIENTS && pm->gent && Any(pm->ps->eFlags & entityFlags_t::EF_IN_ATST)) { // switch ATST barrels
                pm->gent->alt_fire = true;
            }
        }
        else {
            pm->ps->eFlags &= ~entityFlags_t::EF_ALT_FIRING;
            if (pm->ps->clientNum < MAX_CLIENTS && pm->gent && Any(pm->ps->eFlags & entityFlags_t::EF_IN_ATST)) { // switch ATST barrels
                pm->gent->alt_fire = false;
            }
        }

        // This flag should always get set, even when alt-firing
        pm->ps->eFlags |= entityFlags_t::EF_FIRING;
    }
    else {
        //		entityFlags_t iFlags = pm->ps->eFlags;

        // Clear 'em out
        pm->ps->eFlags &= ~entityFlags_t::EF_FIRING;
        pm->ps->eFlags &= ~entityFlags_t::EF_ALT_FIRING;

        // if I don't check the flags before stopping FX then it switches them off too often, which tones down
        //	the stronger FFFX so you can hardly feel them. However, if you only do iton these flags then the
        //	repeat-fire weapons like tetrion and dreadnought don't switch off quick enough. So...
        //
        /* // Might need this for beam type weapons
                if ( pm->ps->weapon == WP_DREADNOUGHT || Any(iFlags & (entityFlags_t::EF_FIRING|entityFlags_t::EF_ALT_FIRING) )
                {
                    cgi_FF_StopAllFX();
                }
                */
    }

    // disruptor should convert a main fire to an alt-fire if the gun is currently zoomed
    if (pm->ps->weapon == weapon_t::WP_DISRUPTOR && pm->gent && (pm->gent->s.number < MAX_CLIENTS || G_ControlledByPlayer(pm->gent))) {
        if (Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ATTACK) && cg.zoomMode == 2) {
            // converting the main fire to an alt-fire
            pm->cmd.buttons |= buttonFlags_t::BUTTON_ALT_ATTACK;
            pm->ps->eFlags |= entityFlags_t::EF_ALT_FIRING;
        }
        else {
            // don't let an alt-fire through
            pm->cmd.buttons &= ~buttonFlags_t::BUTTON_ALT_ATTACK;
        }
    }
}

bool PM_WeaponOkOnVehicle(weapon_t weapon)
{
    // FIXME: check g_vehicleInfo for our vehicle?
    switch (weapon) {
    case weapon_t::WP_NONE:
    case weapon_t::WP_SABER:
    case weapon_t::WP_BLASTER:
    case weapon_t::WP_THERMAL:
        return true;
        break;
    default:
        break;
    }
    return false;
}

void PM_CheckInVehicleSaberAttackAnim(void)
{ // A bit of a hack, but makes the vehicle saber attacks act like any other saber attack...
    // make weapon function
    if (pm->ps->weaponTime > 0) {
        pm->ps->weaponTime -= pml.msec;
        if (pm->ps->weaponTime <= 0) {
            pm->ps->weaponTime = 0;
        }
    }
    PM_CheckClearSaberBlock();

    /*	if ( PM_SaberBlocking() )
        {//busy blocking, don't do attacks
            return;
        }
    */
    saberMoveName_t saberMove = saberMoveName_t::LS_INVALID;
    switch (pm->ps->torsoAnim) {
    case animNumber_t::BOTH_VS_ATR_S:
        saberMove = saberMoveName_t::LS_SWOOP_ATTACK_RIGHT;
        break;
    case animNumber_t::BOTH_VS_ATL_S:
        saberMove = saberMoveName_t::LS_SWOOP_ATTACK_LEFT;
        break;
    case animNumber_t::BOTH_VT_ATR_S:
        saberMove = saberMoveName_t::LS_TAUNTAUN_ATTACK_RIGHT;
        break;
    case animNumber_t::BOTH_VT_ATL_S:
        saberMove = saberMoveName_t::LS_TAUNTAUN_ATTACK_LEFT;
        break;
    default:
        break;
    }
    if (saberMove != saberMoveName_t::LS_INVALID) {
        if (pm->ps->saberMove == saberMove) { // already playing it
            if (!pm->ps->torsoAnimTimer) {    // anim was done, set it back to ready
                PM_SetSaberMove(saberMoveName_t::LS_READY);
                pm->ps->saberMove = saberMoveName_t::LS_READY;
                pm->ps->weaponstate = weaponstate_t::WEAPON_IDLE;
                if (Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ATTACK)) {
                    if (!pm->ps->weaponTime) {
                        PM_SetSaberMove(saberMove);
                        pm->ps->weaponstate = weaponstate_t::WEAPON_FIRING;
                        pm->ps->weaponTime = pm->ps->torsoAnimTimer;
                    }
                }
            }
        }
        else if (pm->ps->torsoAnimTimer && !pm->ps->weaponTime) {
            PM_SetSaberMove(saberMoveName_t::LS_READY);
            pm->ps->saberMove = saberMoveName_t::LS_READY;
            pm->ps->weaponstate = weaponstate_t::WEAPON_IDLE;
            PM_SetSaberMove(saberMove);
            pm->ps->weaponstate = weaponstate_t::WEAPON_FIRING;
            pm->ps->weaponTime = pm->ps->torsoAnimTimer;
        }
    }
    pm->ps->saberBlocking = saberMoveData[pm->ps->saberMove].blocking;
}

// force the vehicle to turn and travel to its forced destination point
void PM_VehForcedTurning(gentity_t* veh)
{
    gentity_t* dst = &g_entities[pm->ps->vehTurnaroundIndex];
    float pitchD, yawD;
    vec3_t dir;

    if (!veh || !veh->m_pVehicle) {
        return;
    }

    if (!dst) { // can't find dest ent?
        return;
    }

    pm->cmd.upmove = veh->m_pVehicle->m_ucmd.upmove = 127;
    pm->cmd.forwardmove = veh->m_pVehicle->m_ucmd.forwardmove = 0;
    pm->cmd.rightmove = veh->m_pVehicle->m_ucmd.rightmove = 0;

    VectorSubtract(dst->s.origin, veh->currentOrigin, dir);
    vectoangles(dir, dir);

    yawD = AngleSubtract(pm->ps->viewangles[YAW], dir[YAW]);
    pitchD = AngleSubtract(pm->ps->viewangles[PITCH], dir[PITCH]);

    yawD *= 0.2f * pml.frametime;
    pitchD *= 0.6f * pml.frametime;

    pm->ps->viewangles[YAW] = AngleSubtract(pm->ps->viewangles[YAW], yawD);
    pm->ps->viewangles[PITCH] = AngleSubtract(pm->ps->viewangles[PITCH], pitchD);

    // PM_SetPMViewAngle(pm->ps, pm->ps->viewangles, &pm->cmd);
    SetClientViewAngle(pm->gent, pm->ps->viewangles);
}
/*
================
Pmove

Can be called by either the server or the client
================
*/
void Pmove(pmove_t* pmove)
{
    Vehicle_t* pVeh = nullptr;

    pm = pmove;

    // this counter lets us debug movement problems with a journal by setting a conditional breakpoint fot the previous frame
    c_pmove++;

    // clear results
    pm->numtouch = 0;
    pm->watertype = contentsFlags_t::CONTENTS_NONE;
    pm->waterlevel = 0;

    // Clear the blocked flag
    // pm->ps->pm_flags &= ~PMF_BLOCKED;
    pm->ps->pm_flags &= ~pmoveFlags_t::PMF_BUMPED;

    // In certain situations, we may want to control which attack buttons are pressed and what kind of functionality
    //	is attached to them
    PM_AdjustAttackStates(pm);

    // clear the respawned flag if attack and use are cleared
    if (pm->ps->stats[statIndex_t::STAT_HEALTH] > 0 && !Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ATTACK)) {
        pm->ps->pm_flags &= ~pmoveFlags_t::PMF_RESPAWNED;
    }

    // clear all pmove local vars
    // all zero, groundTrace's collision records included: only their default constructor makes pml_t non-trivial
    memset((void*)&pml, 0, sizeof(pml));

    // determine the time
    pml.msec = pmove->cmd.serverTime - pm->ps->commandTime;
    if (pml.msec < 1) {
        pml.msec = 1;
    }
    else if (pml.msec > 200) {
        pml.msec = 200;
    }

    pm->ps->commandTime = pmove->cmd.serverTime;

    // save old org in case we get stuck
    VectorCopy(pm->ps->origin, pml.previous_origin);

    // save old velocity for crashlanding
    VectorCopy(pm->ps->velocity, pml.previous_velocity);

    pml.frametime = pml.msec * 0.001;

    if (pm->ps->clientNum >= MAX_CLIENTS && pm->gent && pm->gent->client && pm->gent->client->NPC_class == class_t::CLASS_VEHICLE) { // we are a vehicle
        pVeh = pm->gent->m_pVehicle;
        assert(pVeh);
        if (pVeh) {
            pVeh->m_fTimeModifier = (pml.frametime * 60.0f); // at 16.67ms (60fps), should be 1.0f
        }
    }
    else if (pm->gent && PM_RidingVehicle()) {
        if (pm->ps->vehTurnaroundIndex && pm->ps->vehTurnaroundTime > pm->cmd.serverTime) { // riding this vehicle, turn my view too
            PM_VehForcedTurning(&g_entities[pm->gent->s.m_iVehicleNum]);
        }
    }

    PM_SetSpecialMoveValues();

    // update the viewangles
    PM_UpdateViewAngles(pm->ps, &pm->cmd, pm->gent);

    AngleVectors(pm->ps->viewangles, pml.forward, pml.right, pml.up);

    if (pm->cmd.upmove < 10) {
        // not holding jump
        pm->ps->pm_flags &= ~pmoveFlags_t::PMF_JUMP_HELD;
    }

    // decide if backpedaling animations should be used
    if (pm->cmd.forwardmove < 0) {
        pm->ps->pm_flags |= pmoveFlags_t::PMF_BACKWARDS_RUN;
    }
    else if (pm->cmd.forwardmove > 0 || (pm->cmd.forwardmove == 0 && pm->cmd.rightmove)) {
        pm->ps->pm_flags &= ~pmoveFlags_t::PMF_BACKWARDS_RUN;
    }

    if (pm->ps->pm_type >= pmtype_t::PM_DEAD) {
        pm->cmd.forwardmove = 0;
        pm->cmd.rightmove = 0;
        pm->cmd.upmove = 0;
        if (pm->ps->viewheight > -12) { // slowly sink view to ground
            pm->ps->viewheight -= 1;
        }
    }

    if (pm->ps->pm_type == pmtype_t::PM_SPECTATOR) {
        PM_CheckDuck();
        PM_FlyMove();
        PM_DropTimers();
        return;
    }

    if (pm->ps->pm_type == pmtype_t::PM_NOCLIP) {
        PM_NoclipMove();
        PM_DropTimers();
        return;
    }

    if (pm->ps->pm_type == pmtype_t::PM_FREEZE) {
        return; // no movement at all
    }

    if (pm->ps->pm_type == pmtype_t::PM_INTERMISSION) {
        return; // no movement at all
    }

    if (Any(pm->ps->pm_flags & pmoveFlags_t::PMF_SLOW_MO_FALL)) { // half grav
        pm->ps->gravity *= 0.5;
    }

    // set watertype, and waterlevel
    PM_SetWaterLevelAtPoint(pm->ps->origin, &pm->waterlevel, &pm->watertype);

    PM_SetWaterHeight();

    if (!Any(pm->watertype & contentsFlags_t::CONTENTS_LADDER)) { // Don't want to remember this for ladders, is only for waterlevel change events (sounds)
        pml.previous_waterlevel = pmove->waterlevel;
    }

    waterForceJump = false;
    if (pmove->waterlevel && pm->ps->clientNum) {
        if (pm->ps->forceJumpZStart                                                 // force jumping
            || (pm->gent && pm->gent->NPC && level.time < pm->gent->NPC->jumpTime)) // TIMER_Done(pm->gent, "forceJumpChasing" )) )//force-jumping
        {
            waterForceJump = true;
        }
    }

    // set mins, maxs, and viewheight
    PM_SetBounds();

    if (Flying == flyMode_t::FLY_NONE && !Any(pm->watertype & contentsFlags_t::CONTENTS_LADDER) &&
        pm->ps->pm_type != pmtype_t::PM_DEAD) { // NOTE: noclippers shouldn't jump or duck either, no?
        PM_CheckDuck();
    }

    // set groundentity
    PM_GroundTrace();
    if (Flying == flyMode_t::FLY_HOVER) { // never stick to the ground
        PM_HoverTrace();
    }

    if (pm->ps->pm_type == pmtype_t::PM_DEAD) {
        PM_DeadMove();
    }

    PM_DropTimers();

    /*
    if ( PM_RidingVehicle() )
    {
        PM_NoclipMove();
    }
    else */
    if (pm->ps &&
        (Any(pm->ps->eFlags & entityFlags_t::EF_LOCKED_TO_WEAPON) || Any(pm->ps->eFlags & entityFlags_t::EF_HELD_BY_RANCOR) ||
         Any(pm->ps->eFlags & entityFlags_t::EF_HELD_BY_WAMPA) || Any(pm->ps->eFlags & entityFlags_t::EF_HELD_BY_SAND_CREATURE))) { // in an emplaced gun
        PM_NoclipMove();
    }
    else if (Flying == flyMode_t::FLY_NORMAL) //|| pm->ps->gravity <= 0 )
    {
        // flight powerup doesn't allow jump and has different friction
        PM_FlyMove();
    }
    else if (Flying == flyMode_t::FLY_VEHICLE) {
        PM_FlyVehicleMove();
    }
    else if (Any(pm->ps->pm_flags & pmoveFlags_t::PMF_TIME_WATERJUMP)) {
        PM_WaterJumpMove();
    }
    else if (pm->waterlevel > 1                                                                    // in water
             && ((pm->ps->clientNum < MAX_CLIENTS || PM_ControlledByPlayer()) || !waterForceJump)) // player or NPC not force jumping
    {                                                                                              // force-jumping NPCs should
        // swimming or in ladder
        PM_WaterMove();
    }
    else if (pm->gent && pm->gent->NPC && pm->gent->NPC->jumpTime != 0) {
        ucmd.forwardmove = 0;
        ucmd.rightmove = 0;
        ucmd.upmove = 0;
        pm->ps->speed = 0;
        VectorClear(pm->ps->moveDir);

        PM_AirMove();
    }
    else if (pml.walking) { // walking on ground
        vec3_t oldOrg;

        VectorCopy(pm->ps->origin, oldOrg);

        PM_WalkMove();

        float threshHold = 0.001f, movedDist = DistanceSquared(oldOrg, pm->ps->origin);
        if (PM_StandingAnim(pm->ps->legsAnim) || pm->ps->legsAnim == animNumber_t::BOTH_CROUCH1) {
            threshHold = 0.005f;
        }

        if (movedDist < threshHold) { // didn't move, play no legs anim
            //	pm->cmd.forwardmove = pm->cmd.rightmove = 0;
        }
    }
    else {
        if (pm->ps->gravity <= 0) {
            PM_FlyMove();
        }
        else {
            // airborne
            PM_AirMove();
        }
    }

    // PM_Animate();

    // If we didn't move at all, then why bother doing this again -MW.
    if (!(VectorCompare(pm->ps->origin, pml.previous_origin))) {
        PM_GroundTrace();
        if (Flying == flyMode_t::FLY_HOVER) { // never stick to the ground
            PM_HoverTrace();
        }
    }

    if (pm->ps->groundEntityNum != ENTITYNUM_NONE) { // on ground
        pm->ps->forceJumpZStart = 0;
        pm->ps->jumpZStart = 0;
        pm->ps->pm_flags &= ~pmoveFlags_t::PMF_JUMPING;
        pm->ps->pm_flags &= ~pmoveFlags_t::PMF_TRIGGER_PUSHED;
        pm->ps->pm_flags &= ~pmoveFlags_t::PMF_SLOW_MO_FALL;
    }

    // If we didn't move at all, then why bother doing this again -MW.
    // Note: ok, so long as we don't have water levels that change.
    if (!(VectorCompare(pm->ps->origin, pml.previous_origin))) {
        PM_SetWaterLevelAtPoint(pm->ps->origin, &pm->waterlevel, &pm->watertype);
        PM_SetWaterHeight();
    }

    //	PM_ForcePower(); sends event to client for client side fx, not used

    // If we're a vehicle, do our special weapon function.
    if (pm->gent && pm->gent->client && pm->gent->client->NPC_class == class_t::CLASS_VEHICLE) {
        pVeh = pm->gent->m_pVehicle;

        // Using vehicle weapon...
        // if ( UC_Weapon( pm->cmd ) == weapon_t::WP_NONE )
        {
            // PM_Weapon();
            // PM_AddEvent( entity_event_t::EV_FIRE_WEAPON );
            PM_VehicleWeapon();
        }
    }
    // If we are riding a vehicle...
    else if (PM_RidingVehicle()) {
        if (Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ALT_ATTACK)) { // alt attack always does other stuff when riding a vehicle (turbo)
        }
        else if (Any(pm->ps->eFlags & entityFlags_t::EF_NODRAW)) { // inside a vehicle?  don't do any weapon stuff
        }
        else if (pm->ps->weapon == weapon_t::WP_BLASTER                   // using blaster
                 || pm->ps->weapon == weapon_t::WP_THERMAL                // using thermal
                 || pm->ps->weaponstate == weaponstate_t::WEAPON_DROPPING // changing weapon - dropping
                 || pm->ps->weaponstate == weaponstate_t::WEAPON_RAISING  // changing weapon - raising
                 || (UC_Weapon(pm->cmd) != pm->ps->weapon &&
                     PM_WeaponOkOnVehicle(UC_Weapon(pm->cmd)))) // FIXME: make this a vehicle call to see if this new weapon is valid for this vehicle
        { // either weilding a weapon we can fire with normal weapon logic, or trying to change to a valid weapon
            // call normal weapons code... should we override the normal fire anims with vehicle fire anims in here or in a subsequent call to VehicleWeapons or
            // something?
            // Maybe break PM_Weapon into PM_Weapon and PM_WeaponAnimate (then call our own PM_VehicleWeaponAnimate)?
            PM_Weapon();
        }
        // BUT: now call Vehicle's weapon code, to handle lightsaber and (maybe) overriding weapon ready/firing anims?
    }
    // otherwise do the normal weapon function.
    else {
        // weapons
        PM_Weapon();
    }
    if (Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ATTACK)) {
        pm->ps->pm_flags |= pmoveFlags_t::PMF_ATTACK_HELD;
    }
    else {
        pm->ps->pm_flags &= ~pmoveFlags_t::PMF_ATTACK_HELD;
    }
    if (Any(pm->cmd.buttons & buttonFlags_t::BUTTON_ALT_ATTACK)) {
        pm->ps->pm_flags |= pmoveFlags_t::PMF_ALT_ATTACK_HELD;
    }
    else {
        pm->ps->pm_flags &= ~pmoveFlags_t::PMF_ALT_ATTACK_HELD;
    }
    if (Any(pm->cmd.buttons & buttonFlags_t::BUTTON_FORCE_FOCUS)) {
        pm->ps->pm_flags |= pmoveFlags_t::PMF_FORCE_FOCUS_HELD;
    }
    else {
        pm->ps->pm_flags &= ~pmoveFlags_t::PMF_FORCE_FOCUS_HELD;
    }

    if (pm->gent) //&& pm->gent->s.number == 0 )//player only?
    {
        // Use
        PM_Use();
    }

    // Calculate the resulting speed of the last pmove
    //-------------------------------------------------
    if (pm->gent) {
        pm->gent->resultspeed = ((Distance(pm->ps->origin, pm->gent->currentOrigin) / pml.msec) * 1000);
        if (pm->gent->resultspeed > 5.0f) {
            pm->gent->lastMoveTime = level.time;
        }

        // If Have Not Been Moving For A While, Stop
        //-------------------------------------------
        if (pml.walking && (level.time - pm->gent->lastMoveTime) > 1000) {
            pm->cmd.forwardmove = pm->cmd.rightmove = 0;
        }
    }

    // ANIMATION
    //================================

    // TEMPTEMPTEMPTEMPTEMPTEMPTEMPTEMPTEMPTEMPTEMPTEMPTEMPTEMPTEMP
    if (pm->gent && pm->ps && Any(pm->ps->eFlags & entityFlags_t::EF_LOCKED_TO_WEAPON)) {
        if (pm->gent->owner && pm->gent->owner->e_UseFunc == useFunc_t::useF_emplaced_gun_use) // ugly way to tell, but...
        {                                                                                      // full body
            PM_SetAnim(pm, setAnimParts_t::SETANIM_BOTH, animNumber_t::BOTH_GUNSIT1,
                       setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD); // SETANIM_FLAG_NORMAL
        }
        else { // stand (or could be overridden by strafe anims)
            PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_STAND1, setAnimFlags_t::SETANIM_FLAG_NORMAL);
        }
    }
    else if (pm->gent && pm->ps && Any(pm->ps->eFlags & entityFlags_t::EF_HELD_BY_RANCOR)) {
        PM_SetAnim(pm, setAnimParts_t::SETANIM_LEGS, animNumber_t::BOTH_SWIM_IDLE1,
                   setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD); // SETANIM_FLAG_NORMAL
    }
    // If we are a vehicle, animate...
    else if (pVeh) {
        pVeh->m_pVehicleInfo->Animate(pVeh);
    }
    // If we're riding a vehicle, don't do anything!.
    else if ((pVeh = PM_RidingVehicle()) != nullptr) {
        PM_CheckInVehicleSaberAttackAnim();
    }
    else // TEMPTEMPTEMPTEMPTEMPTEMPTEMPTEMPTEMPTEMPTEMPTEMPTEMP
    {
        // footstep events / legs animations
        PM_Footsteps();
    }
    // torso animation
    if (!pVeh) { // not riding a vehicle
        PM_TorsoAnimation();
    }

    // entering / leaving water splashes
    PM_WaterEvents();

    // snap some parts of playerstate to save network bandwidth
    // SnapVector( pm->ps->velocity );

    if (!pm->cmd.rightmove && !pm->cmd.forwardmove && pm->cmd.upmove <= 0) {
        if (VectorCompare(pm->ps->velocity, vec3_origin)) {
            pm->ps->lastStationary = level.time;
        }
    }

    if (Any(pm->ps->pm_flags & pmoveFlags_t::PMF_SLOW_MO_FALL)) { // half grav
        pm->ps->gravity *= 2;
    }
}
