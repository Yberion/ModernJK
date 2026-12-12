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

#include "g_local.h"
#include "w_saber.h"
#include <qcommon/q_shared.h>

[[maybe_unused]] constexpr int MISSILE_PRESTEP_TIME = 50;

extern void laserTrapStick(gentity_t* ent, vec3_t endpos, vec3_t normal);
extern void Jedi_Decloak(gentity_t* self);

extern bool FighterIsLanded(Vehicle_t* pVeh, playerState_t* parentPS);

/*
================
G_ReflectMissile

  Reflect the missile roughly back at it's owner
================
*/
void G_ReflectMissile(gentity_t* ent, gentity_t* missile, vec3_t forward)
{
    vec3_t bounce_dir;
    int i;
    float speed;
    int isowner = 0;

    if (missile->r.ownerNum == ent->s.number) { // the original owner is bouncing the missile, so don't try to bounce it back at him
        isowner = 1;
    }

    // save the original speed
    speed = VectorNormalize(missile->s.pos.trDelta);

    if (missile->s.weapon != weapon_t::WP_SABER && missile->s.weapon != weapon_t::G2_MODEL_PART && !isowner) { // bounce back at them if you can
        VectorSubtract(g_entities[missile->r.ownerNum].r.currentOrigin, missile->r.currentOrigin, bounce_dir);
        VectorNormalize(bounce_dir);
    }
    else if (isowner) { // in this case, actually push the missile away from me, and since we're giving boost to our own missile by pushing it, up the velocity
        vec3_t missile_dir;

        speed *= 1.5;

        VectorSubtract(missile->r.currentOrigin, ent->r.currentOrigin, missile_dir);
        VectorCopy(missile->s.pos.trDelta, bounce_dir);
        VectorScale(bounce_dir, DotProduct(forward, missile_dir), bounce_dir);
        VectorNormalize(bounce_dir);
    }
    else {
        vec3_t missile_dir;

        VectorSubtract(ent->r.currentOrigin, missile->r.currentOrigin, missile_dir);
        VectorCopy(missile->s.pos.trDelta, bounce_dir);
        VectorScale(bounce_dir, DotProduct(forward, missile_dir), bounce_dir);
        VectorNormalize(bounce_dir);
    }
    for (i = 0; i < 3; i++) {
        bounce_dir[i] += Q_flrand(-0.2f, 0.2f);
    }

    VectorNormalize(bounce_dir);
    VectorScale(bounce_dir, speed, missile->s.pos.trDelta);
    missile->s.pos.trTime = level.tickTime; // move a bit on the very first frame
    VectorCopy(missile->r.currentOrigin, missile->s.pos.trBase);
    if (missile->s.weapon != weapon_t::WP_SABER && missile->s.weapon != weapon_t::G2_MODEL_PART) { // you are mine, now!
        missile->r.ownerNum = ent->s.number;
    }
    if (missile->s.weapon == weapon_t::WP_ROCKET_LAUNCHER) { // stop homing
        missile->think = nullptr;
        missile->nextthink = 0;
    }
}

void G_DeflectMissile(gentity_t* ent, gentity_t* missile, vec3_t forward)
{
    vec3_t bounce_dir;
    int i;
    float speed;
    vec3_t missile_dir;

    // save the original speed
    speed = VectorNormalize(missile->s.pos.trDelta);

    if (ent->client) {
        // VectorSubtract( ent->r.currentOrigin, missile->r.currentOrigin, missile_dir );
        AngleVectors(ent->client->ps.viewangles, missile_dir, nullptr, nullptr);
        VectorCopy(missile_dir, bounce_dir);
        // VectorCopy( missile->s.pos.trDelta, bounce_dir );
        VectorScale(bounce_dir, DotProduct(forward, missile_dir), bounce_dir);
        VectorNormalize(bounce_dir);
    }
    else {
        VectorCopy(forward, bounce_dir);
        VectorNormalize(bounce_dir);
    }

    for (i = 0; i < 3; i++) {
        bounce_dir[i] += Q_flrand(-1.0f, 1.0f);
    }

    VectorNormalize(bounce_dir);
    VectorScale(bounce_dir, speed, missile->s.pos.trDelta);
    missile->s.pos.trTime = level.tickTime; // move a bit on the very first frame
    VectorCopy(missile->r.currentOrigin, missile->s.pos.trBase);
    if (missile->s.weapon != weapon_t::WP_SABER && missile->s.weapon != weapon_t::G2_MODEL_PART) { // you are mine, now!
        missile->r.ownerNum = ent->s.number;
    }
    if (missile->s.weapon == weapon_t::WP_ROCKET_LAUNCHER) { // stop homing
        missile->think = nullptr;
        missile->nextthink = 0;
    }
}

// the time a missile's or an item's trace of this tick starts at, which its place is at: its launch's in the first tick
// after it (launched on the logic clock, up to 40 ms before the previous tick), the previous tick's after; taken once,
// at the start of the tick's step
void G_StartTickTrace(gentity_t* ent)
{
    ent->tickTraceStart = ent->launchedOnLogicClock ? ent->s.pos.trTime : level.previousTickTime;
    ent->launchedOnLogicClock = false;
}

/*
================
G_BounceMissile

================
*/
void G_BounceMissile(gentity_t* ent, trace_t* trace)
{
    vec3_t velocity;
    float dot;
    int hitTime;

    // reflect the velocity on the trace plane
    hitTime = ent->tickTraceStart + (level.tickTime - ent->tickTraceStart) * trace->fraction;
    BG_EvaluateTrajectoryDelta(&ent->s.pos, hitTime, velocity);
    dot = DotProduct(velocity, trace->plane.normal);
    VectorMA(velocity, -2 * dot, trace->plane.normal, ent->s.pos.trDelta);

    if (Any(ent->flags & gentityFlags_t::FL_BOUNCE_SHRAPNEL)) {
        VectorScale(ent->s.pos.trDelta, 0.25f, ent->s.pos.trDelta);
        ent->s.pos.trType = trType_t::TR_GRAVITY;

        // check for stop
        if (trace->plane.normal[2] > 0.7 && ent->s.pos.trDelta[2] < 40) // this can happen even on very slightly sloped walls, so changed it from > 0 to > 0.7
        {
            G_SetOrigin(ent, trace->endpos);
            ent->nextthink = level.time + 100;
            return;
        }
    }
    else if (Any(ent->flags & gentityFlags_t::FL_BOUNCE_HALF)) {
        VectorScale(ent->s.pos.trDelta, 0.65f, ent->s.pos.trDelta);
        // check for stop
        if (trace->plane.normal[2] > 0.2 && VectorLength(ent->s.pos.trDelta) < 40) {
            G_SetOrigin(ent, trace->endpos);
            return;
        }
    }

    if (ent->s.weapon == weapon_t::WP_THERMAL) { // slight hack for hit sound
        G_Sound(ent, sound::SoundClass::World, sound::Slot::None, G_SoundIndex(Q_Format("sound/weapons/thermal/bounce{}.wav", Q_irand(1, 2)).c_str()));
    }
    else if (ent->s.weapon == weapon_t::WP_SABER) {
        G_Sound(ent, sound::SoundClass::Saber, sound::Slot::None, G_SoundIndex(Q_Format("sound/weapons/saber/bounce{}.wav", Q_irand(1, 3)).c_str()));
    }
    else if (ent->s.weapon == weapon_t::G2_MODEL_PART) {
        // Limb bounce sound?
    }

    VectorAdd(ent->r.currentOrigin, trace->plane.normal, ent->r.currentOrigin);
    VectorCopy(ent->r.currentOrigin, ent->s.pos.trBase);
    ent->s.pos.trTime = level.tickTime;

    if (ent->bounceCount != -5) {
        ent->bounceCount--;
    }
}

/*
================
G_ExplodeMissile

Explode a missile without an impact
================
*/
void G_ExplodeMissile(gentity_t* ent)
{
    vec3_t dir;
    vec3_t origin;

    BG_EvaluateTrajectory(&ent->s.pos, level.tickTime, origin);
    G_SetOrigin(ent, origin);

    // we don't have a valid direction, so just point straight up
    dir[0] = dir[1] = 0;
    dir[2] = 1;

    ent->s.eType = entityType_t::ET_GENERAL;
    G_AddEvent(ent, entity_event_t::EV_MISSILE_MISS, DirToByte(dir));

    ent->freeAfterEvent = true;

    ent->takedamage = false;
    // splash damage
    if (ent->splashDamage) {
        if (G_RadiusDamage(ent->r.currentOrigin, ent->parent, ent->splashDamage, ent->splashRadius, ent, ent, ent->splashMethodOfDeath)) {
            if (ent->parent) {
                g_entities[ent->parent->s.number].client->accuracy_hits++;
            }
            else if (ent->activator) {
                g_entities[ent->activator->s.number].client->accuracy_hits++;
            }
        }
    }

    trap->LinkEntity((sharedEntity_t*)ent);
}

void G_RunStuckMissile(gentity_t* ent)
{
    if (ent->takedamage) {
        if (ent->s.groundEntityNum >= 0 && ent->s.groundEntityNum < ENTITYNUM_WORLD) {
            gentity_t* other = &g_entities[ent->s.groundEntityNum];

            if ((!VectorCompare(vec3_origin, other->s.pos.trDelta) && other->s.pos.trType != trType_t::TR_STATIONARY) ||
                (!VectorCompare(vec3_origin, other->s.apos.trDelta) &&
                 other->s.apos.trType != trType_t::TR_STATIONARY)) { // thing I stuck to is moving or rotating now, kill me
                G_Damage(ent, other, other, nullptr, nullptr, 99999, damageFlags_t::DAMAGE_NORMAL, meansOfDeath_t::MOD_CRUSH);
                return;
            }
        }
    }
    // check think function
    G_RunThink(ent);
}

/*
================
G_BounceProjectile
================
*/
void G_BounceProjectile(vec3_t start, vec3_t impact, vec3_t dir, vec3_t endout)
{
    vec3_t v, newv;
    float dot;

    VectorSubtract(impact, start, v);
    dot = DotProduct(v, dir);
    VectorMA(v, -2 * dot, dir, newv);

    VectorNormalize(newv);
    VectorMA(impact, 8192, newv, endout);
}

//-----------------------------------------------------------------------------
gentity_t* CreateMissile(vec3_t org, vec3_t dir, float vel, int life, gentity_t* owner, bool altFire)
//-----------------------------------------------------------------------------
{
    gentity_t* missile;

    missile = G_Spawn();

    missile->nextthink = level.time + life;
    missile->think = G_FreeEntity;
    missile->s.eType = entityType_t::ET_MISSILE;
    missile->r.svFlags = svFlags_t::SVF_USE_CURRENT_ORIGIN;
    missile->parent = owner;
    missile->r.ownerNum = owner->s.number;

    if (altFire) {
        missile->s.eFlags |= entityFlags_t::EF_ALT_FIRING;
    }

    missile->s.pos.trType = trType_t::TR_LINEAR;
    missile->s.pos.trTime = level.time; // - MISSILE_PRESTEP_TIME;	// NOTENOTE This is a Quake 3 addition over JK2
    missile->launchedOnLogicClock = true;
    missile->target_ent = nullptr;

    VectorCopy(org, missile->s.pos.trBase);
    VectorScale(dir, vel, missile->s.pos.trDelta);
    VectorCopy(org, missile->r.currentOrigin);

    return missile;
}

void G_MissileBounceEffect(gentity_t* ent, vec3_t org, vec3_t dir)
{
    // FIXME: have an EV_BOUNCE_MISSILE event that checks the s.weapon and does the appropriate effect
    switch (ent->s.weapon) {
    case weapon_t::WP_BOWCASTER:
        G_PlayEffectID(G_EffectIndex("bowcaster/deflect"), ent->r.currentOrigin, dir);
        break;
    case weapon_t::WP_BLASTER:
    case weapon_t::WP_BRYAR_PISTOL:
        G_PlayEffectID(G_EffectIndex("blaster/deflect"), ent->r.currentOrigin, dir);
        break;
    default: {
        gentity_t* te = G_TempEntity(org, entity_event_t::EV_SABER_BLOCK);
        VectorCopy(org, te->s.origin);
        VectorCopy(dir, te->s.angles);
        te->s.eventParm = 0;
        ES_SetWeaponParm(te->s, 0); // saberNum
        te->s.legsAnim = 0;         // bladeNum
    } break;
    }
}

/*
================
G_MissileImpact
================
*/
void WP_SaberBlockNonRandom(gentity_t* self, vec3_t hitloc, bool missileBlock);
void WP_flechette_alt_blow(gentity_t* ent);
void G_MissileImpact(gentity_t* ent, trace_t* trace)
{
    gentity_t* other;
    bool hitClient = false;
    bool isKnockedSaber = false;

    other = &g_entities[trace->entityNum];

    // check for bounce
    if (!other->takedamage && (ent->bounceCount > 0 || ent->bounceCount == -5) &&
        Any(ent->flags & (gentityFlags_t::FL_BOUNCE | gentityFlags_t::FL_BOUNCE_HALF))) {
        G_BounceMissile(ent, trace);
        G_AddEvent(ent, entity_event_t::EV_GRENADE_BOUNCE, 0);
        return;
    }
    else if (ent->neverFree && ent->s.weapon == weapon_t::WP_SABER && Any(ent->flags & gentityFlags_t::FL_BOUNCE_HALF)) { // this is a knocked-away saber
        if (ent->bounceCount > 0 || ent->bounceCount == -5) {
            G_BounceMissile(ent, trace);
            G_AddEvent(ent, entity_event_t::EV_GRENADE_BOUNCE, 0);
            return;
        }

        isKnockedSaber = true;
    }

    // I would glom onto the FL_BOUNCE code section above, but don't feel like risking breaking something else
    if ((!other->takedamage && (ent->bounceCount > 0 || ent->bounceCount == -5) && Any(ent->flags & (gentityFlags_t::FL_BOUNCE_SHRAPNEL))) ||
        (Any(trace->surfaceFlags & surfaceFlags_t::SURF_FORCEFIELD) && !ent->splashDamage && !ent->splashRadius &&
         (ent->bounceCount > 0 || ent->bounceCount == -5))) {
        G_BounceMissile(ent, trace);

        if (ent->bounceCount < 1) {
            ent->flags &= ~gentityFlags_t::FL_BOUNCE_SHRAPNEL;
        }
        return;
    }

    /*
    if ( !other->takedamage && ent->s.weapon == weapon_t::WP_THERMAL && !ent->alt_fire )
    {//rolling thermal det - FIXME: make this an eFlag like bounce & stick!!!
        //G_BounceRollMissile( ent, trace );
        if ( ent->owner && ent->owner->s.number == 0 )
        {
            G_MissileAddAlerts( ent );
        }
        //trap->linkentity( ent );
        return;
    }
    */

    if (Any(other->r.contents & contentsFlags_t::CONTENTS_LIGHTSABER) && !isKnockedSaber) { // hit this person's saber, so..
        gentity_t* otherOwner = &g_entities[other->r.ownerNum];

        if (otherOwner->takedamage && otherOwner->client && otherOwner->client->ps.duelInProgress && otherOwner->client->ps.duelIndex != ent->r.ownerNum) {
            goto killProj;
        }
    }
    else if (!isKnockedSaber) {
        if (other->takedamage && other->client && other->client->ps.duelInProgress && other->client->ps.duelIndex != ent->r.ownerNum) {
            goto killProj;
        }
    }

    if (Any(other->flags & gentityFlags_t::FL_DMG_BY_HEAVY_WEAP_ONLY)) {
        if (ent->methodOfDeath != meansOfDeath_t::MOD_REPEATER_ALT && ent->methodOfDeath != meansOfDeath_t::MOD_ROCKET &&
            ent->methodOfDeath != meansOfDeath_t::MOD_FLECHETTE_ALT_SPLASH && ent->methodOfDeath != meansOfDeath_t::MOD_ROCKET_HOMING &&
            ent->methodOfDeath != meansOfDeath_t::MOD_THERMAL && ent->methodOfDeath != meansOfDeath_t::MOD_THERMAL_SPLASH &&
            ent->methodOfDeath != meansOfDeath_t::MOD_TRIP_MINE_SPLASH && ent->methodOfDeath != meansOfDeath_t::MOD_TIMED_MINE_SPLASH &&
            ent->methodOfDeath != meansOfDeath_t::MOD_DET_PACK_SPLASH && ent->methodOfDeath != meansOfDeath_t::MOD_VEHICLE &&
            ent->methodOfDeath != meansOfDeath_t::MOD_CONC && ent->methodOfDeath != meansOfDeath_t::MOD_CONC_ALT &&
            ent->methodOfDeath != meansOfDeath_t::MOD_SABER && ent->methodOfDeath != meansOfDeath_t::MOD_TURBLAST) {
            vec3_t fwd;

            if (trace) {
                VectorCopy(trace->plane.normal, fwd);
            }
            else { // oh well
                AngleVectors(other->r.currentAngles, fwd, nullptr, nullptr);
            }

            G_DeflectMissile(other, ent, fwd);
            G_MissileBounceEffect(ent, ent->r.currentOrigin, fwd);
            return;
        }
    }

    if (Any(other->flags & gentityFlags_t::FL_SHIELDED) && ent->s.weapon != weapon_t::WP_ROCKET_LAUNCHER && ent->s.weapon != weapon_t::WP_THERMAL &&
        ent->s.weapon != weapon_t::WP_TRIP_MINE && ent->s.weapon != weapon_t::WP_DET_PACK && ent->s.weapon != weapon_t::WP_DEMP2 &&
        ent->s.weapon != weapon_t::WP_EMPLACED_GUN && ent->methodOfDeath != meansOfDeath_t::MOD_REPEATER_ALT &&
        ent->methodOfDeath != meansOfDeath_t::MOD_FLECHETTE_ALT_SPLASH && ent->methodOfDeath != meansOfDeath_t::MOD_TURBLAST &&
        ent->methodOfDeath != meansOfDeath_t::MOD_VEHICLE && ent->methodOfDeath != meansOfDeath_t::MOD_CONC &&
        ent->methodOfDeath != meansOfDeath_t::MOD_CONC_ALT && !Any(ent->dflags & damageFlags_t::DAMAGE_HEAVY_WEAP_CLASS)) {
        vec3_t fwd;

        if (other->client) {
            AngleVectors(other->client->ps.viewangles, fwd, nullptr, nullptr);
        }
        else {
            AngleVectors(other->r.currentAngles, fwd, nullptr, nullptr);
        }

        G_DeflectMissile(other, ent, fwd);
        G_MissileBounceEffect(ent, ent->r.currentOrigin, fwd);
        return;
    }

    if (other->takedamage && other->client && ent->s.weapon != weapon_t::WP_ROCKET_LAUNCHER && ent->s.weapon != weapon_t::WP_THERMAL &&
        ent->s.weapon != weapon_t::WP_TRIP_MINE && ent->s.weapon != weapon_t::WP_DET_PACK && ent->s.weapon != weapon_t::WP_DEMP2 &&
        ent->methodOfDeath != meansOfDeath_t::MOD_REPEATER_ALT && ent->methodOfDeath != meansOfDeath_t::MOD_FLECHETTE_ALT_SPLASH &&
        ent->methodOfDeath != meansOfDeath_t::MOD_CONC && ent->methodOfDeath != meansOfDeath_t::MOD_CONC_ALT && other->client->ps.saberBlockTime < level.time &&
        !isKnockedSaber &&
        WP_SaberCanBlock(other, ent->r.currentOrigin, damageFlags_t::DAMAGE_NORMAL, meansOfDeath_t::MOD_UNKNOWN, true,
                         0)) { // only block one projectile per 200ms (to prevent giant swarms of projectiles being blocked)
        vec3_t fwd;
        gentity_t* te;
        forcePowerLevels_t otherDefLevel = other->client->ps.fd.forcePowerLevel[forcePowers_t::FP_SABER_DEFENSE];

        te = G_TempEntity(ent->r.currentOrigin, entity_event_t::EV_SABER_BLOCK);
        VectorCopy(ent->r.currentOrigin, te->s.origin);
        VectorCopy(trace->plane.normal, te->s.angles);
        te->s.eventParm = 0;
        ES_SetWeaponParm(te->s, 0); // saberNum
        te->s.legsAnim = 0;         // bladeNum

        /*if (other->client->ps.velocity[2] > 0 ||
            other->client->pers.cmd.forwardmove ||
            other->client->pers.cmd.rightmove)
            */
        if (other->client->ps.velocity[2] > 0 ||
            other->client->pers.cmd.forwardmove < 0) // now we only do it if jumping or running backward. Should be able to full-on charge.
        {
            if (otherDefLevel > forcePowerLevels_t::FORCE_LEVEL_0) {
                otherDefLevel -= 1;
            }
        }

        AngleVectors(other->client->ps.viewangles, fwd, nullptr, nullptr);
        if (otherDefLevel == forcePowerLevels_t::FORCE_LEVEL_1) {
            // if def is only level 1, instead of deflecting the shot it should just die here
        }
        else if (otherDefLevel == forcePowerLevels_t::FORCE_LEVEL_2) {
            G_DeflectMissile(other, ent, fwd);
        }
        else {
            G_ReflectMissile(other, ent, fwd);
        }
        other->client->ps.saberBlockTime = level.time + (350 - (std::to_underlying(otherDefLevel) * 100)); // 200;

        // For jedi AI
        other->client->ps.saberEventFlags |= saberEventFlags_t::SEF_DEFLECTED;

        if (otherDefLevel == forcePowerLevels_t::FORCE_LEVEL_3) {
            other->client->ps.saberBlockTime = 0; //^_^
        }

        if (otherDefLevel == forcePowerLevels_t::FORCE_LEVEL_1) {
            goto killProj;
        }
        return;
    }
    else if (Any(other->r.contents & contentsFlags_t::CONTENTS_LIGHTSABER) && !isKnockedSaber) { // hit this person's saber, so..
        gentity_t* otherOwner = &g_entities[other->r.ownerNum];

        if (otherOwner->takedamage && otherOwner->client &&
			ent->s.weapon != weapon_t::WP_ROCKET_LAUNCHER &&
			ent->s.weapon != weapon_t::WP_THERMAL &&
			ent->s.weapon != weapon_t::WP_TRIP_MINE &&
			ent->s.weapon != weapon_t::WP_DET_PACK &&
			ent->s.weapon != weapon_t::WP_DEMP2 &&
			ent->methodOfDeath != meansOfDeath_t::MOD_REPEATER_ALT &&
			ent->methodOfDeath != meansOfDeath_t::MOD_FLECHETTE_ALT_SPLASH &&
			ent->methodOfDeath != meansOfDeath_t::MOD_CONC &&
			ent->methodOfDeath != meansOfDeath_t::MOD_CONC_ALT /*&&
			otherOwner->client->ps.saberBlockTime < level.time*/)
		{ //for now still deflect even if saberBlockTime >= level.time because it hit the actual saber
            vec3_t fwd;
            gentity_t* te;
            forcePowerLevels_t otherDefLevel = otherOwner->client->ps.fd.forcePowerLevel[forcePowers_t::FP_SABER_DEFENSE];

            // in this case, deflect it even if we can't actually block it because it hit our saber
            // WP_SaberCanBlock(otherOwner, ent->r.currentOrigin, 0, meansOfDeath_t::MOD_UNKNOWN, true, 0);
            if (otherOwner->client && otherOwner->client->ps.weaponTime <= 0) {
                WP_SaberBlockNonRandom(otherOwner, ent->r.currentOrigin, true);
            }

            te = G_TempEntity(ent->r.currentOrigin, entity_event_t::EV_SABER_BLOCK);
            VectorCopy(ent->r.currentOrigin, te->s.origin);
            VectorCopy(trace->plane.normal, te->s.angles);
            te->s.eventParm = 0;
            ES_SetWeaponParm(te->s, 0); // saberNum
            te->s.legsAnim = 0;         // bladeNum

            /*if (otherOwner->client->ps.velocity[2] > 0 ||
                otherOwner->client->pers.cmd.forwardmove ||
                otherOwner->client->pers.cmd.rightmove)*/
            if (otherOwner->client->ps.velocity[2] > 0 ||
                otherOwner->client->pers.cmd.forwardmove < 0) // now we only do it if jumping or running backward. Should be able to full-on charge.
            {
                if (otherDefLevel > forcePowerLevels_t::FORCE_LEVEL_0) {
                    otherDefLevel -= 1;
                }
            }

            AngleVectors(otherOwner->client->ps.viewangles, fwd, nullptr, nullptr);

            if (otherDefLevel == forcePowerLevels_t::FORCE_LEVEL_1) {
                // if def is only level 1, instead of deflecting the shot it should just die here
            }
            else if (otherDefLevel == forcePowerLevels_t::FORCE_LEVEL_2) {
                G_DeflectMissile(otherOwner, ent, fwd);
            }
            else {
                G_ReflectMissile(otherOwner, ent, fwd);
            }
            otherOwner->client->ps.saberBlockTime = level.time + (350 - (std::to_underlying(otherDefLevel) * 100)); // 200;

            // For jedi AI
            otherOwner->client->ps.saberEventFlags |= saberEventFlags_t::SEF_DEFLECTED;

            if (otherDefLevel == forcePowerLevels_t::FORCE_LEVEL_3) {
                otherOwner->client->ps.saberBlockTime = 0; //^_^
            }

            if (otherDefLevel == forcePowerLevels_t::FORCE_LEVEL_1) {
                goto killProj;
            }
            return;
        }
    }

    // check for sticking
    if (!other->takedamage && Any(ent->s.eFlags & entityFlags_t::EF_MISSILE_STICK)) {
        laserTrapStick(ent, trace->endpos, trace->plane.normal);
        G_AddEvent(ent, entity_event_t::EV_MISSILE_STICK, 0);
        return;
    }

    // impact damage
    if (other->takedamage && !isKnockedSaber) {
        // FIXME: wrong damage direction?
        if (ent->damage) {
            vec3_t velocity;
            bool didDmg = false;

            if (LogAccuracyHit(other, &g_entities[ent->r.ownerNum])) {
                g_entities[ent->r.ownerNum].client->accuracy_hits++;
                hitClient = true;
            }
            BG_EvaluateTrajectoryDelta(&ent->s.pos, level.tickTime, velocity);
            if (VectorLength(velocity) == 0) {
                velocity[2] = 1; // stepped on a grenade
            }

            if (ent->s.weapon == weapon_t::WP_BOWCASTER || ent->s.weapon == weapon_t::WP_FLECHETTE || ent->s.weapon == weapon_t::WP_ROCKET_LAUNCHER) {
                if (ent->s.weapon == weapon_t::WP_FLECHETTE && Any(ent->s.eFlags & entityFlags_t::EF_ALT_FIRING)) {
                    /* fix: there are rare situations where flechette did
                    explode by timeout AND by impact in the very same frame, then here
                    ent->think was set to G_FreeEntity, so the folowing think
                    did invalidate this entity, BUT it would be reused later in this
                    function for explosion event. This, then, would set ent->freeAfterEvent
                    to true, so event later, when reusing this entity by using G_InitEntity(),
                    it would have this freeAfterEvent set AND this would in case of dropped
                    item erase it from game immeadiately. THIS for example caused
                    very rare flag dissappearing bug.	 */
                    if (ent->think == WP_flechette_alt_blow)
                        ent->think(ent);
                }
                else {
                    G_Damage(other, ent, &g_entities[ent->r.ownerNum], velocity,
                             /*ent->s.origin*/ ent->r.currentOrigin, ent->damage, damageFlags_t::DAMAGE_HALF_ABSORB, ent->methodOfDeath);
                    didDmg = true;
                }
            }
            else {
                G_Damage(other, ent, &g_entities[ent->r.ownerNum], velocity,
                         /*ent->s.origin*/ ent->r.currentOrigin, ent->damage, damageFlags_t::DAMAGE_NORMAL, ent->methodOfDeath);
                didDmg = true;
            }

            if (didDmg && other && other->client) { // What I'm wondering is why this isn't in the NPC pain funcs. But this is what SP does, so whatever.
                class_t npc_class = other->client->NPC_class;

                // If we are a robot and we aren't currently doing the full body electricity...
                if (npc_class == class_t::CLASS_SEEKER || npc_class == class_t::CLASS_PROBE || npc_class == class_t::CLASS_MOUSE ||
                    npc_class == class_t::CLASS_GONK || npc_class == class_t::CLASS_R2D2 || npc_class == class_t::CLASS_R5D2 ||
                    npc_class == class_t::CLASS_REMOTE || npc_class == class_t::CLASS_MARK1 ||
                    npc_class == class_t::CLASS_MARK2 || // npc_class == class_t::CLASS_PROTOCOL ||//no protocol, looks odd
                    npc_class == class_t::CLASS_INTERROGATOR || npc_class == class_t::CLASS_ATST || npc_class == class_t::CLASS_SENTRY) {
                    // special droid only behaviors
                    if (other->client->ps.electrifyTime < level.time + 100) {
                        // ... do the effect for a split second for some more feedback
                        other->client->ps.electrifyTime = level.time + 450;
                    }
                    // FIXME: throw some sparks off droids,too
                }
            }
        }

        if (ent->s.weapon == weapon_t::WP_DEMP2) {                                              // a hit with demp2 decloaks people, disables ships
            if (other && other->client && other->client->NPC_class == class_t::CLASS_VEHICLE) { // hit a vehicle
                if (other->m_pVehicle                                                           // valid vehicle ent
                    && other->m_pVehicle->m_pVehicleInfo                                        // valid stats
                    && (other->m_pVehicle->m_pVehicleInfo->type == vehicleType_t::VH_SPEEDER    // always affect speeders
                        || (other->m_pVehicle->m_pVehicleInfo->type == vehicleType_t::VH_FIGHTER && ent->classname &&
                            Q_stricmp("vehicle_proj", ent->classname) == 0))   // only vehicle ion weapons affect a fighter in this manner
                    && !FighterIsLanded(other->m_pVehicle, &other->client->ps) // not landed
                    && !(other->spawnflags & 2))                               // and not suspended
                {                                                              // vehicles hit by "ion cannons" lose control
                    if (other->client->ps.electrifyTime > level.time) {        // add onto it
                        // FIXME: extern the length of the "out of control" time?
                        other->client->ps.electrifyTime += Q_irand(200, 500);
                        if (other->client->ps.electrifyTime > level.time + 4000) { // cap it
                            other->client->ps.electrifyTime = level.time + 4000;
                        }
                    }
                    else { // start it
                        // FIXME: extern the length of the "out of control" time?
                        other->client->ps.electrifyTime = level.time + Q_irand(200, 500);
                    }
                }
            }
            else if (other && other->client && other->client->ps.powerups[powerup_t::PW_CLOAKED]) {
                Jedi_Decloak(other);
                if (ent->methodOfDeath == meansOfDeath_t::MOD_DEMP2_ALT) { // direct hit with alt disables cloak forever
                    // permanently disable the saboteur's cloak
                    other->client->cloakToggleTime = Q3_INFINITE;
                }
                else { // temp disable
                    other->client->cloakToggleTime = level.time + Q_irand(3000, 10000);
                }
            }
        }
    }
killProj:
    // is it cheaper in bandwidth to just remove this ent and create a new
    // one, rather than changing the missile into the explosion?

    if (other->takedamage && other->client && !isKnockedSaber) {
        G_AddEvent(ent, entity_event_t::EV_MISSILE_HIT, DirToByte(trace->plane.normal));
        ent->s.otherEntityNum = other->s.number;
    }
    else if (Any(trace->surfaceFlags & surfaceFlags_t::SURF_METALSTEPS)) {
        G_AddEvent(ent, entity_event_t::EV_MISSILE_MISS_METAL, DirToByte(trace->plane.normal));
    }
    else if (ent->s.weapon != weapon_t::G2_MODEL_PART && !isKnockedSaber) {
        G_AddEvent(ent, entity_event_t::EV_MISSILE_MISS, DirToByte(trace->plane.normal));
    }

    if (!isKnockedSaber) {
        ent->freeAfterEvent = true;

        // change over to a normal entity right at the point of impact
        ent->s.eType = entityType_t::ET_GENERAL;
    }

    G_SetOrigin(ent, trace->endpos);

    ent->takedamage = false;
    // splash damage (doesn't apply to person directly hit)
    if (ent->splashDamage) {
        if (G_RadiusDamage(trace->endpos, ent->parent, ent->splashDamage, ent->splashRadius, other, ent, ent->splashMethodOfDeath)) {
            if (!hitClient && g_entities[ent->r.ownerNum].client) {
                g_entities[ent->r.ownerNum].client->accuracy_hits++;
            }
        }
    }

    if (ent->s.weapon == weapon_t::G2_MODEL_PART) {
        ent->freeAfterEvent = false; // it will free itself
    }

    trap->LinkEntity((sharedEntity_t*)ent);
}

/*
================
G_RunMissile
================
*/
void G_RunMissile(gentity_t* ent)
{
    vec3_t origin, groundSpot = {0};
    trace_t tr;
    int passent;
    bool isKnockedSaber = false;

    // a missile moves at each tick, its place at the tick's time, its trace over the tick against the targets of that tick
    // (the players' models posed at each tick, WP_SaberPose), so that the clients' drawing on its trajectory is at most a
    // tick from it; its think on the 20 Hz instants (G_RunThink, the logic clock)
    if (ent->neverFree && ent->s.weapon == weapon_t::WP_SABER && Any(ent->flags & gentityFlags_t::FL_BOUNCE_HALF)) {
        isKnockedSaber = true;
        ent->s.pos.trType = trType_t::TR_GRAVITY;
    }

    // get current position
    G_StartTickTrace(ent);
    BG_EvaluateTrajectory(&ent->s.pos, level.tickTime, origin);

    // if this missile bounced off an invulnerability sphere
    if (ent->target_ent) {
        passent = ent->target_ent->s.number;
    }
    else {
        // ignore interactions with the missile owner
        if (Any(ent->r.svFlags & svFlags_t::SVF_OWNERNOTSHARED) &&
            Any(ent->s.eFlags & entityFlags_t::EF_JETPACK_ACTIVE)) { // A vehicle missile that should be solid to its owner
            // I don't care about hitting my owner
            passent = ent->s.number;
        }
        else {
            passent = ent->r.ownerNum;
        }
    }
    // trace a line from the previous position to the current position
    if (d_projectileGhoul2Collision.integer) {
        trap->Trace(&tr, ent->r.currentOrigin, ent->r.mins, ent->r.maxs, origin, passent, ent->clipmask,
                    g2TraceFlags_t::G2TRFLAG_DOGHOULTRACE | g2TraceFlags_t::G2TRFLAG_GETSURFINDEX | g2TraceFlags_t::G2TRFLAG_THICK |
                        g2TraceFlags_t::G2TRFLAG_HITCORPSES);

        if (tr.fraction != 1.0 && tr.entityNum < ENTITYNUM_WORLD) {
            gentity_t* g2Hit = &g_entities[tr.entityNum];

            if (g2Hit->inuse && g2Hit->client && g2Hit->ghoul2) { // since we used G2TRFLAG_GETSURFINDEX, tr.surfaceFlags will actually contain the index of the
                                                                  // surface on the ghoul2 model we collided with.
                g2Hit->client->g2LastSurfaceHit = Trace_G2SurfaceIndex(tr);
                g2Hit->client->g2LastSurfaceTime = level.time;
            }

            if (g2Hit->ghoul2) {
                tr.surfaceFlags = surfaceFlags_t::SURF_NONE; // clear the surface flags after, since we actually care about them in here.
            }
        }
    }
    else {
        trap->Trace(&tr, ent->r.currentOrigin, ent->r.mins, ent->r.maxs, origin, passent, ent->clipmask, g2TraceFlags_t::G2TRFLAG_NONE);
    }

    // a trace that starts in the box of an entity whose model it tests and touches the model on its path meets the model
    // there, as one that enters the box: the box only holds the model (the trace keeps its start in the box, startsolid)
    const bool modelContact = d_projectileGhoul2Collision.integer && tr.fraction < 1.0f && tr.entityNum < ENTITYNUM_WORLD && g_entities[tr.entityNum].ghoul2;
    if ((tr.startsolid || tr.allsolid) && !modelContact) {
        // make sure the tr.entityNum is set to the entity we're stuck in
        trap->Trace(&tr, ent->r.currentOrigin, ent->r.mins, ent->r.maxs, ent->r.currentOrigin, passent, ent->clipmask, g2TraceFlags_t::G2TRFLAG_NONE);
        tr.fraction = 0;
    }
    else {
        VectorCopy(tr.endpos, ent->r.currentOrigin);
    }

    if (ent->passThroughNum && tr.entityNum == (ent->passThroughNum - 1)) {
        VectorCopy(origin, ent->r.currentOrigin);
        trap->LinkEntity((sharedEntity_t*)ent);
        goto passthrough;
    }

    trap->LinkEntity((sharedEntity_t*)ent);

    if (ent->s.weapon == weapon_t::G2_MODEL_PART && !ent->bounceCount) {
        vec3_t lowerOrg;
        trace_t trG;

        VectorCopy(ent->r.currentOrigin, lowerOrg);
        lowerOrg[2] -= 1;
        trap->Trace(&trG, ent->r.currentOrigin, ent->r.mins, ent->r.maxs, lowerOrg, passent, ent->clipmask, g2TraceFlags_t::G2TRFLAG_NONE);

        VectorCopy(trG.endpos, groundSpot);

        if (!trG.startsolid && !trG.allsolid && trG.entityNum == ENTITYNUM_WORLD) {
            ent->s.groundEntityNum = trG.entityNum;
        }
        else {
            ent->s.groundEntityNum = ENTITYNUM_NONE;
        }
    }

    if (tr.fraction != 1) {
        // never explode or bounce on sky
        if (Any(tr.surfaceFlags & surfaceFlags_t::SURF_NOIMPACT)) {
            // If grapple, reset owner
            if (ent->parent && ent->parent->client && ent->parent->client->hook == ent) {
                ent->parent->client->hook = nullptr;
            }

            if ((ent->s.weapon == weapon_t::WP_SABER && ent->isSaberEntity) || isKnockedSaber) {
                G_RunThink(ent);
                return;
            }
            else if (ent->s.weapon != weapon_t::G2_MODEL_PART) {
                G_FreeEntity(ent);
                return;
            }
        }

#if 0 // will get stomped with missile impact event...
		if (ent->s.weapon > weapon_t::WP_NONE && ent->s.weapon < weapon_t::WP_NUM_WEAPONS &&
			(tr.entityNum < MAX_CLIENTS || g_entities[tr.entityNum].s.eType == entityType_t::ET_NPC))
		{ //player or NPC, try making a mark on him
			/*
			gentity_t *evEnt = G_TempEntity(ent->r.currentOrigin, entity_event_t::EV_GHOUL2_MARK);

			evEnt->s.owner = tr.entityNum; //the entity the mark should be placed on
			evEnt->s.weapon = ent->s.weapon; //the weapon used (to determine mark type)
			VectorCopy(ent->r.currentOrigin, evEnt->s.origin); //the point of impact

			//origin2 gets the predicted trajectory-based position.
			BG_EvaluateTrajectory( &ent->s.pos, level.time, evEnt->s.origin2 );

			//If they are the same, there will be problems.
			if (VectorCompare(evEnt->s.origin, evEnt->s.origin2))
			{
				evEnt->s.origin2[2] += 2; //whatever, at least it won't mess up.
			}
			*/
			//ok, let's try adding it to the missile ent instead (tempents bad!)
			G_AddEvent(ent, entity_event_t::EV_GHOUL2_MARK, 0);

			//copy current pos to s.origin, and current projected traj to origin2
			VectorCopy(ent->r.currentOrigin, ent->s.origin);
			BG_EvaluateTrajectory( &ent->s.pos, level.time, ent->s.origin2 );

			//the index for whoever we are hitting
			ent->s.otherEntityNum = tr.entityNum;

			if (VectorCompare(ent->s.origin, ent->s.origin2))
			{
				ent->s.origin2[2] += 2.0f; //whatever, at least it won't mess up.
			}
		}
#else
        if (ent->s.weapon > weapon_t::WP_NONE && ent->s.weapon < weapon_t::WP_NUM_WEAPONS &&
            (tr.entityNum < MAX_CLIENTS || g_entities[tr.entityNum].s.eType == entityType_t::ET_NPC)) { // player or NPC, try making a mark on him
            // copy current pos to s.origin, and current projected traj to origin2
            VectorCopy(ent->r.currentOrigin, ent->s.origin);
            BG_EvaluateTrajectory(&ent->s.pos, level.tickTime, ent->s.origin2);

            if (VectorCompare(ent->s.origin, ent->s.origin2)) {
                ent->s.origin2[2] += 2.0f; // whatever, at least it won't mess up.
            }
        }
#endif

        G_MissileImpact(ent, &tr);

        if (tr.entityNum == ent->s.otherEntityNum) { // if the impact event other and the trace ent match then it's ok to do the g2 mark
            ent->s.trickedentindex = 1;
        }

        if (ent->s.eType != entityType_t::ET_MISSILE && ent->s.weapon != weapon_t::G2_MODEL_PART) {
            return; // exploded
        }
    }

passthrough:
    if (ent->s.pos.trType == trType_t::TR_STATIONARY && Any(ent->s.eFlags & entityFlags_t::EF_MISSILE_STICK)) { // stuck missiles should check some special
                                                                                                                // stuff
        G_RunStuckMissile(ent);
        return;
    }

    if (ent->s.weapon == weapon_t::G2_MODEL_PART) {
        if (ent->s.groundEntityNum == ENTITYNUM_WORLD) {
            ent->s.pos.trType = trType_t::TR_LINEAR;
            VectorClear(ent->s.pos.trDelta);
            ent->s.pos.trTime = level.tickTime;

            VectorCopy(groundSpot, ent->s.pos.trBase);
            VectorCopy(groundSpot, ent->r.currentOrigin);

            if (ent->s.apos.trType != trType_t::TR_STATIONARY) {
                ent->s.apos.trType = trType_t::TR_STATIONARY;
                ent->s.apos.trTime = level.tickTime;

                ent->s.apos.trBase[ROLL] = 0;
                ent->s.apos.trBase[PITCH] = 0;
            }
        }
    }

    // check think function after bouncing
    G_RunThink(ent);
}

//=============================================================================
