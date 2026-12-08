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

constexpr int MIN_MELEE_RANGE = 640;
constexpr int MIN_MELEE_RANGE_SQR = MIN_MELEE_RANGE * MIN_MELEE_RANGE;

constexpr int MIN_DISTANCE = 128;
constexpr int MIN_DISTANCE_SQR = MIN_DISTANCE * MIN_DISTANCE;

constexpr g2SurfaceFlags_t TURN_OFF = g2SurfaceFlags_t::G2SURFACEFLAG_NODESCENDANTS;

constexpr int LEFT_ARM_HEALTH = 40;
constexpr int RIGHT_ARM_HEALTH = 40;

extern void G_SoundOnEnt(gentity_t* ent, sound::SoundClass soundClass, sound::Slot slot, const char* soundPath);
/*
-------------------------
NPC_ATST_Precache
-------------------------
*/
void NPC_ATST_Precache(void)
{
    G_SoundIndex("sound/chars/atst/atst_damaged1");
    G_SoundIndex("sound/chars/atst/atst_damaged2");

    RegisterItem(FindItemForWeapon(weapon_t::WP_ATST_MAIN));       // precache the weapon
    RegisterItem(FindItemForWeapon(weapon_t::WP_BOWCASTER));       // precache the weapon
    RegisterItem(FindItemForWeapon(weapon_t::WP_ROCKET_LAUNCHER)); // precache the weapon

    G_EffectIndex("env/med_explode2");
    //	G_EffectIndex( "smaller_chunks" );
    G_EffectIndex("blaster/smoke_bolton");
    G_EffectIndex("droidexplosion1");
}

//-----------------------------------------------------------------
static void ATST_PlayEffect(gentity_t* self, const int boltID, const char* fx)
{
    if (boltID >= 0 && fx && fx[0]) {
        mdxaBone_t boltMatrix;
        vec3_t org, dir;

        gi.G2API_GetBoltMatrix(self->ghoul2, self->playerModel, boltID, &boltMatrix, self->currentAngles, self->currentOrigin, (cg.time ? cg.time : level.time),
                               nullptr, self->s.modelScale);

        gi.G2API_GiveMeVectorFromMatrix(boltMatrix, orientations_t::ORIGIN, org);
        gi.G2API_GiveMeVectorFromMatrix(boltMatrix, orientations_t::NEGATIVE_Y, dir);

        G_PlayEffect(fx, org, dir);
    }
}

/*
-------------------------
G_ATSTCheckPain

Called by NPC's and player in an ATST
-------------------------
*/

void G_ATSTCheckPain(gentity_t* self, gentity_t* other, vec3_t point, int damage, meansOfDeath_t mod, hitLocation_t hitLoc)
{
    int newBolt;

    if (Q_irand(0, 1)) {
        G_SoundOnEnt(self, sound::SoundClass::Vehicle, sound::Slot::None, "sound/chars/atst/atst_damaged1");
    }
    else {
        G_SoundOnEnt(self, sound::SoundClass::Vehicle, sound::Slot::None, "sound/chars/atst/atst_damaged2");
    }

    if ((hitLoc == hitLocation_t::HL_ARM_LT) && (self->locationDamage[hitLocation_t::HL_ARM_LT] > LEFT_ARM_HEALTH)) {
        if (self->locationDamage[hitLoc] >= LEFT_ARM_HEALTH) // Blow it up?
        {
            newBolt = gi.G2API_AddBolt(&self->ghoul2[self->playerModel], "*flash3");
            if (newBolt != -1) {
                //				G_PlayEffect( "small_chunks", self->playerModel, self->genericBolt1, self->s.number);
                ATST_PlayEffect(self, self->genericBolt1, "env/med_explode2");
                G_PlayEffect("blaster/smoke_bolton", self->playerModel, newBolt, self->s.number);
            }

            gi.G2API_SetSurfaceOnOff(&self->ghoul2[self->playerModel], "head_light_blaster_cann", TURN_OFF);
        }
    }
    else if ((hitLoc == hitLocation_t::HL_ARM_RT) && (self->locationDamage[hitLocation_t::HL_ARM_RT] > RIGHT_ARM_HEALTH)) // Blow it up?
    {
        if (self->locationDamage[hitLoc] >= RIGHT_ARM_HEALTH) {
            newBolt = gi.G2API_AddBolt(&self->ghoul2[self->playerModel], "*flash4");
            if (newBolt != -1) {
                //				G_PlayEffect( "small_chunks", self->playerModel, self->genericBolt2, self->s.number);
                ATST_PlayEffect(self, self->genericBolt2, "env/med_explode2");
                G_PlayEffect("blaster/smoke_bolton", self->playerModel, newBolt, self->s.number);
            }

            gi.G2API_SetSurfaceOnOff(&self->ghoul2[self->playerModel], "head_concussion_charger", TURN_OFF);
        }
    }
}
/*
-------------------------
NPC_ATST_Pain
-------------------------
*/
void NPC_ATST_Pain(gentity_t* self, gentity_t* inflictor, gentity_t* other, vec3_t point, int damage, meansOfDeath_t mod, hitLocation_t hitLoc)
{
    G_ATSTCheckPain(self, other, point, damage, mod, hitLoc);
    NPC_Pain(self, inflictor, other, point, damage, mod);
}

/*
-------------------------
ATST_Hunt
-------------------------`
*/
void ATST_Hunt(bool visible, bool advance)
{

    if (NPCInfo->goalEntity == nullptr) { // hunt
        NPCInfo->goalEntity = NPC->enemy;
    }

    NPCInfo->combatMove = true;

    NPC_MoveToGoal(true);
}

/*
-------------------------
ATST_Ranged
-------------------------
*/
void ATST_Ranged(bool visible, bool advance, bool altAttack)
{

    if (TIMER_Done(NPC, "atkDelay") && visible) // Attack?
    {
        TIMER_Set(NPC, "atkDelay", Q_irand(500, 3000));

        if (altAttack) {
            ucmd.buttons |= buttonFlags_t::BUTTON_ATTACK | buttonFlags_t::BUTTON_ALT_ATTACK;
        }
        else {
            ucmd.buttons |= buttonFlags_t::BUTTON_ATTACK;
        }
    }

    if (Any(NPCInfo->scriptFlags & scriptFlags_t::SCF_CHASE_ENEMIES)) {
        ATST_Hunt(visible, advance);
    }
}

/*
-------------------------
ATST_Attack
-------------------------
*/
void ATST_Attack(void)
{
    bool altAttack = false;
    int weapon;
    std::optional<g2SurfaceFlags_t> blasterTest;
    std::optional<g2SurfaceFlags_t> chargerTest;

    if (NPC_CheckEnemyExt() == false) //! NPC->enemy )//
    {
        NPC->enemy = nullptr;
        return;
    }

    NPC_FaceEnemy(true);

    // Rate our distance to the target, and our visibilty
    float distance = (int)DistanceHorizontalSquared(NPC->currentOrigin, NPC->enemy->currentOrigin);
    distance_e distRate = (distance > MIN_MELEE_RANGE_SQR) ? distance_e::DIST_LONG : distance_e::DIST_MELEE;
    bool visible = NPC_ClearLOS(NPC->enemy);
    bool advance = (distance > MIN_DISTANCE_SQR);

    // If we cannot see our target, move to see it
    if (visible == false) {
        if (Any(NPCInfo->scriptFlags & scriptFlags_t::SCF_CHASE_ENEMIES)) {
            ATST_Hunt(visible, advance);
            return;
        }
    }

    // Decide what type of attack to do
    switch (distRate) {
    case distance_e::DIST_MELEE:
        NPC_ChangeWeapon(weapon_t::WP_ATST_MAIN);
        break;

    case distance_e::DIST_LONG:

        NPC_ChangeWeapon(weapon_t::WP_ATST_SIDE);

        // See if the side weapons are there
        blasterTest = gi.G2API_GetSurfaceRenderStatus(&NPC->ghoul2[NPC->playerModel], "head_light_blaster_cann");
        chargerTest = gi.G2API_GetSurfaceRenderStatus(&NPC->ghoul2[NPC->playerModel], "head_concussion_charger");

        // It has both side weapons
        if (blasterTest && !Any(*blasterTest & TURN_OFF) && chargerTest && !Any(*chargerTest & TURN_OFF)) {
            weapon = Q_irand(0, 1); // 0 is blaster, 1 is charger (ALT SIDE)

            if (weapon) // Fire charger
            {
                altAttack = true;
            }
            else {
                altAttack = false;
            }
        }
        else if (blasterTest && !Any(*blasterTest & TURN_OFF)) // Blaster is on
        {
            altAttack = false;
        }
        else if (chargerTest && !Any(*chargerTest & TURN_OFF)) // Blaster is on
        {
            altAttack = true;
        }
        else {
            NPC_ChangeWeapon(weapon_t::WP_NONE);
        }
        break;
    }

    NPC_FaceEnemy(true);

    ATST_Ranged(visible, advance, altAttack);
}

/*
-------------------------
ATST_Patrol
-------------------------
*/
void ATST_Patrol(void)
{
    if (NPC_CheckPlayerTeamStealth()) {
        NPC_UpdateAngles(true, true);
        return;
    }

    // If we have somewhere to go, then do that
    if (!NPC->enemy) {
        if (UpdateGoal()) {
            ucmd.buttons |= buttonFlags_t::BUTTON_WALKING;
            NPC_MoveToGoal(true);
            NPC_UpdateAngles(true, true);
        }
    }
}

/*
-------------------------
ATST_Idle
-------------------------
*/
void ATST_Idle(void)
{

    NPC_BSIdle();

    NPC_SetAnim(NPC, setAnimParts_t::SETANIM_BOTH, animNumber_t::BOTH_STAND1, setAnimFlags_t::SETANIM_FLAG_NORMAL);
}

/*
-------------------------
NPC_BSDroid_Default
-------------------------
*/
void NPC_BSATST_Default(void)
{
    if (NPC->enemy) {
        if (Any(NPCInfo->scriptFlags & scriptFlags_t::SCF_CHASE_ENEMIES)) {
            NPCInfo->goalEntity = NPC->enemy;
        }
        ATST_Attack();
    }
    else if (Any(NPCInfo->scriptFlags & scriptFlags_t::SCF_LOOK_FOR_ENEMIES)) {
        ATST_Patrol();
    }
    else {
        ATST_Idle();
    }
}
