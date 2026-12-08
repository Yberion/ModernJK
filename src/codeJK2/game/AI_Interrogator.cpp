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
#include "g_headers.h"

#include "b_local.h"
#include "g_nav.h"

void Interrogator_Idle(void);
void DeathFX(gentity_t* ent);
extern void G_SoundOnEnt(gentity_t* ent, sound::SoundClass soundClass, sound::Slot slot, const char* soundPath);

enum class interrogatorLocalState_t {
    LSTATE_BLADESTOP = 0,
    LSTATE_BLADEUP,
    LSTATE_BLADEDOWN,
};

/*
-------------------------
NPC_Interrogator_Precache
-------------------------
*/
void NPC_Interrogator_Precache(gentity_t* self)
{
    G_SoundIndex("sound/chars/interrogator/misc/torture_droid_lp");
    G_SoundIndex("sound/chars/mark1/misc/anger.wav");
    for (int i = 1; i < 4; i++) {
        G_SoundIndex(Q_Format("sound/chars/probe/misc/probetalk{}", i).c_str());
    }
    G_SoundIndex("sound/chars/interrogator/misc/torture_droid_inject");
    G_SoundIndex("sound/chars/interrogator/misc/int_droid_explo");
    G_EffectIndex("droidexplosion1");
}
/*
-------------------------
Interrogator_die
-------------------------
*/
void Interrogator_die(gentity_t* self, gentity_t* inflictor, gentity_t* attacker, int damage, meansOfDeath_t mod, damageFlags_t dFlags, hitLocation_t hitLoc)
{
    self->client->ps.velocity[2] = -100;
    /*
    self->locationDamage[hitLocation_t::HL_NONE] += damage;
    if (self->locationDamage[hitLocation_t::HL_NONE] > 40)
    {
        DeathFX(self);
        self->client->ps.eFlags |= entityFlags_t::EF_NODRAW;
        self->contents = contentsFlags_t::CONTENTS_CORPSE;
    }
    else
    */
    {
        self->NPC->stats.moveType = movetype_t::MT_WALK;
        self->client->ps.velocity[0] = Q_irand(-20, -10);
        self->client->ps.velocity[1] = Q_irand(-20, -10);
        self->client->ps.velocity[2] = -100;
    }
    // self->takedamage = false;
    // self->client->ps.eFlags |= entityFlags_t::EF_NODRAW;
    // self->contents = contentsFlags_t::CONTENTS_NONE;
    return;
}

/*
-------------------------
Interrogator_PartsMove
-------------------------
*/
void Interrogator_PartsMove(void)
{
    // Syringe
    if (TIMER_Done(NPC, "syringeDelay")) {
        NPC->pos1[1] = AngleNormalize360(NPC->pos1[1]);

        if ((NPC->pos1[1] < 60) || (NPC->pos1[1] > 300)) {
            NPC->pos1[1] += Q_irand(-20, 20); // Pitch
        }
        else if (NPC->pos1[1] > 180) {
            NPC->pos1[1] = Q_irand(300, 360); // Pitch
        }
        else {
            NPC->pos1[1] = Q_irand(0, 60); // Pitch
        }

        gi.G2API_SetBoneAnglesIndex(&NPC->ghoul2[NPC->playerModel], NPC->genericBone1, NPC->pos1, boneFlags_t::BONE_ANGLES_POSTMULT, orientations_t::POSITIVE_X,
                                    orientations_t::NEGATIVE_Y, orientations_t::NEGATIVE_Z, nullptr, 0, (cg.time ? cg.time : level.time));
        TIMER_Set(NPC, "syringeDelay", Q_irand(100, 1000));
    }

    // Scalpel
    if (TIMER_Done(NPC, "scalpelDelay")) {
        // Change pitch
        if (NPC_LocalState<interrogatorLocalState_t>(*NPCInfo) == interrogatorLocalState_t::LSTATE_BLADEDOWN) // Blade is moving down
        {
            NPC->pos2[0] -= 30;
            if (NPC->pos2[0] < 180) {
                NPC->pos2[0] = 180;
                NPC_SetLocalState(*NPCInfo, interrogatorLocalState_t::LSTATE_BLADEUP); // Make it move up
            }
        }
        else // Blade is coming back up
        {
            NPC->pos2[0] += 30;
            if (NPC->pos2[0] >= 360) {
                NPC->pos2[0] = 360;
                NPC_SetLocalState(*NPCInfo, interrogatorLocalState_t::LSTATE_BLADEDOWN); // Make it move down
                TIMER_Set(NPC, "scalpelDelay", Q_irand(100, 1000));
            }
        }

        NPC->pos2[0] = AngleNormalize360(NPC->pos2[0]);
        gi.G2API_SetBoneAnglesIndex(&NPC->ghoul2[NPC->playerModel], NPC->genericBone2, NPC->pos2, boneFlags_t::BONE_ANGLES_POSTMULT, orientations_t::POSITIVE_X,
                                    orientations_t::NEGATIVE_Y, orientations_t::NEGATIVE_Z, nullptr, 0, (cg.time ? cg.time : level.time));
    }

    // Claw
    NPC->pos3[1] += Q_irand(10, 30);
    NPC->pos3[1] = AngleNormalize360(NPC->pos3[1]);
    gi.G2API_SetBoneAnglesIndex(&NPC->ghoul2[NPC->playerModel], NPC->genericBone3, NPC->pos3, boneFlags_t::BONE_ANGLES_POSTMULT, orientations_t::POSITIVE_X,
                                orientations_t::NEGATIVE_Y, orientations_t::NEGATIVE_Z, nullptr, 0, (cg.time ? cg.time : level.time));
}

constexpr float VELOCITY_DECAY = 0.85f;
constexpr int HUNTER_UPWARD_PUSH = 2;

/*
-------------------------
Interrogator_MaintainHeight
-------------------------
*/
void Interrogator_MaintainHeight(void)
{
    float dif;
    //	vec3_t	endPos;
    //	trace_t	trace;

    NPC->s.loopSound = G_SoundIndex("sound/chars/interrogator/misc/torture_droid_lp");
    // Update our angles regardless
    NPC_UpdateAngles(true, true);

    // If we have an enemy, we should try to hover at about enemy eye level
    if (NPC->enemy) {
        // Find the height difference
        dif = (NPC->enemy->currentOrigin[2] + NPC->enemy->maxs[2]) - NPC->currentOrigin[2];

        // cap to prevent dramatic height shifts
        if (Q_fabsf(dif) > 2) {
            if (Q_fabsf(dif) > 16) {
                dif = (dif < 0 ? -16 : 16);
            }

            NPC->client->ps.velocity[2] = (NPC->client->ps.velocity[2] + dif) / 2;
        }
    }
    else {
        gentity_t* goal = nullptr;

        if (NPCInfo->goalEntity) // Is there a goal?
        {
            goal = NPCInfo->goalEntity;
        }
        else {
            goal = NPCInfo->lastGoalEntity;
        }
        if (goal) {
            dif = goal->currentOrigin[2] - NPC->currentOrigin[2];

            if (Q_fabsf(dif) > 24) {
                ucmd.upmove = (ucmd.upmove < 0 ? -4 : 4);
            }
            else {
                if (NPC->client->ps.velocity[2]) {
                    NPC->client->ps.velocity[2] *= VELOCITY_DECAY;

                    if (Q_fabsf(NPC->client->ps.velocity[2]) < 2) {
                        NPC->client->ps.velocity[2] = 0;
                    }
                }
            }
        }
        // Apply friction
        else if (NPC->client->ps.velocity[2]) {
            NPC->client->ps.velocity[2] *= VELOCITY_DECAY;

            if (Q_fabsf(NPC->client->ps.velocity[2]) < 1) {
                NPC->client->ps.velocity[2] = 0;
            }
        }
    }

    // Apply friction
    if (NPC->client->ps.velocity[0]) {
        NPC->client->ps.velocity[0] *= VELOCITY_DECAY;

        if (Q_fabsf(NPC->client->ps.velocity[0]) < 1) {
            NPC->client->ps.velocity[0] = 0;
        }
    }

    if (NPC->client->ps.velocity[1]) {
        NPC->client->ps.velocity[1] *= VELOCITY_DECAY;

        if (Q_fabsf(NPC->client->ps.velocity[1]) < 1) {
            NPC->client->ps.velocity[1] = 0;
        }
    }
}

constexpr int HUNTER_STRAFE_VEL = 32;
constexpr int HUNTER_STRAFE_DIS = 200;
/*
-------------------------
Interrogator_Strafe
-------------------------
*/
void Interrogator_Strafe(void)
{
    int dir;
    vec3_t end, right;
    trace_t tr;
    float dif;

    AngleVectors(NPC->client->renderInfo.eyeAngles, nullptr, right, nullptr);

    // Pick a random strafe direction, then check to see if doing a strafe would be
    //	reasonable valid
    dir = (Q_irand(0, 1)) ? -1 : 1;
    VectorMA(NPC->currentOrigin, HUNTER_STRAFE_DIS * dir, right, end);

    gi.trace(&tr, NPC->currentOrigin, nullptr, nullptr, end, NPC->s.number, MASK_SOLID, EG2_Collision::G2_NOCOLLIDE);

    // Close enough
    if (tr.fraction > 0.9f) {
        VectorMA(NPC->client->ps.velocity, HUNTER_STRAFE_VEL * dir, right, NPC->client->ps.velocity);

        // Add a slight upward push
        if (NPC->enemy) {
            // Find the height difference
            dif = (NPC->enemy->currentOrigin[2] + 32) - NPC->currentOrigin[2];

            // cap to prevent dramatic height shifts
            if (Q_fabsf(dif) > 8) {
                dif = (dif < 0 ? -HUNTER_UPWARD_PUSH : HUNTER_UPWARD_PUSH);
            }

            NPC->client->ps.velocity[2] += dif;
        }

        // Set the strafe start time
        NPC->fx_time = level.time;
        NPCInfo->standTime = level.time + 3000 + Q_flrand(0.0f, 1.0f) * 500;
    }
}

/*
-------------------------
Interrogator_Hunt
-------------------------`
*/

constexpr int HUNTER_FORWARD_BASE_SPEED = 10;
constexpr int HUNTER_FORWARD_MULTIPLIER = 2;

void Interrogator_Hunt(bool visible, bool advance)
{
    float distance, speed;
    vec3_t forward;

    Interrogator_PartsMove();

    NPC_FaceEnemy(false);

    // If we're not supposed to stand still, pursue the player
    if (NPCInfo->standTime < level.time) {
        // Only strafe when we can see the player
        if (visible) {
            Interrogator_Strafe();
            if (NPCInfo->standTime > level.time) { // successfully strafed
                return;
            }
        }
    }

    // If we don't want to advance, stop here
    if (advance == false)
        return;

    // Only try and navigate if the player is visible
    if (visible == false) {
        // Move towards our goal
        NPCInfo->goalEntity = NPC->enemy;
        NPCInfo->goalRadius = 12;

        // Get our direction from the navigator if we can't see our target
        if (NPC_GetMoveDirection(forward, &distance) == false)
            return;
    }
    else {
        VectorSubtract(NPC->enemy->currentOrigin, NPC->currentOrigin, forward);
        distance = VectorNormalize(forward);
    }

    speed = HUNTER_FORWARD_BASE_SPEED + HUNTER_FORWARD_MULTIPLIER * g_spskill->integer;
    VectorMA(NPC->client->ps.velocity, speed, forward, NPC->client->ps.velocity);
}

constexpr int MIN_DISTANCE = 64;

/*
-------------------------
Interrogator_Melee
-------------------------
*/
void Interrogator_Melee(bool visible, bool advance)
{
    if (TIMER_Done(NPC, "attackDelay")) // Attack?
    {
        // Make sure that we are within the height range before we allow any damage to happen
        if (NPC->currentOrigin[2] >= NPC->enemy->currentOrigin[2] + NPC->enemy->mins[2] &&
            NPC->currentOrigin[2] + NPC->mins[2] + 8 < NPC->enemy->currentOrigin[2] + NPC->enemy->maxs[2]) {
            TIMER_Set(NPC, "attackDelay", Q_irand(500, 3000));
            G_Damage(NPC->enemy, NPC, NPC, nullptr, nullptr, 2, damageFlags_t::DAMAGE_NO_KNOCKBACK, meansOfDeath_t::MOD_MELEE);

            NPC->enemy->client->poisonDamage = 18;
            NPC->enemy->client->poisonTime = level.time + 1000;

            // Drug our enemy up and do the wonky vision thing
            gentity_t* tent = G_TempEntity(NPC->enemy->currentOrigin, entity_event_t::EV_DRUGGED);
            tent->owner = NPC->enemy;

            G_Sound(NPC, sound::SoundClass::World, G_SoundIndex("sound/chars/interrogator/misc/torture_droid_inject.mp3"));
        }
    }

    if (Any(NPCInfo->scriptFlags & scriptFlags_t::SCF_CHASE_ENEMIES)) {
        Interrogator_Hunt(visible, advance);
    }
}

/*
-------------------------
Interrogator_Attack
-------------------------
*/
void Interrogator_Attack(void)
{
    // Always keep a good height off the ground
    Interrogator_MaintainHeight();

    // randomly talk
    if (TIMER_Done(NPC, "patrolNoise")) {
        if (TIMER_Done(NPC, "angerNoise")) {
            G_SoundOnEnt(NPC, sound::SoundClass::World, sound::Slot::None, Q_Format("sound/chars/probe/misc/probetalk{}", Q_irand(1, 3)).c_str());

            TIMER_Set(NPC, "patrolNoise", Q_irand(4000, 10000));
        }
    }

    // If we don't have an enemy, just idle
    if (NPC_CheckEnemyExt() == false) {
        Interrogator_Idle();
        return;
    }

    // Rate our distance to the target, and our visibilty
    float distance = (int)DistanceHorizontalSquared(NPC->currentOrigin, NPC->enemy->currentOrigin);
    bool visible = NPC_ClearLOS(NPC->enemy);
    bool advance = (distance > MIN_DISTANCE * MIN_DISTANCE);

    if (!visible) {
        advance = true;
    }
    if (Any(NPCInfo->scriptFlags & scriptFlags_t::SCF_CHASE_ENEMIES)) {
        Interrogator_Hunt(visible, advance);
    }

    NPC_FaceEnemy(true);

    if (!advance) {
        Interrogator_Melee(visible, advance);
    }
}

/*
-------------------------
Interrogator_Idle
-------------------------
*/
void Interrogator_Idle(void)
{
    if (NPC_CheckPlayerTeamStealth()) {
        G_SoundOnEnt(NPC, sound::SoundClass::World, sound::Slot::None, "sound/chars/mark1/misc/anger.wav");
        NPC_UpdateAngles(true, true);
        return;
    }

    Interrogator_MaintainHeight();

    NPC_BSIdle();
}

/*
-------------------------
NPC_BSInterrogator_Default
-------------------------
*/
void NPC_BSInterrogator_Default(void)
{
    // NPC->e_DieFunc = dieFunc_t::dieF_Interrogator_die;

    if (NPC->enemy) {
        Interrogator_Attack();
    }
    else {
        Interrogator_Idle();
    }
}
