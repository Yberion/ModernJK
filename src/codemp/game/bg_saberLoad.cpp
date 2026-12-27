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

// bg_saberLoad.cpp
// game and cgame, NOT ui

#include <qcommon/q_shared.h>
#include "bg_public.h"
#include "bg_local.h"
#include "w_saber.h"
#include "bg_saga.h"

#ifdef _GAME
#include "g_local.h"
#elif _CGAME
#include <cgame/cg_local.h>
#elif UI_BUILD
#include <ui/ui_local.h>
#endif

int BG_SoundIndex(const char* sound)
{
#ifdef _GAME
    return G_SoundIndex(sound);
#elif defined(_CGAME) || defined(UI_BUILD)
    return trap->sound->Register(sound);
#endif
}

extern stringID_table_t FPTable[];

constexpr int MAX_SABER_DATA_SIZE = 1024 * 1024; // 1mb, was 512kb
static char saberParms[MAX_SABER_DATA_SIZE];

stringID_table_t saberTable[] = {ENUM2STRING(saberType_t, SABER_NONE),
                                 ENUM2STRING(saberType_t, SABER_SINGLE),
                                 ENUM2STRING(saberType_t, SABER_STAFF),
                                 ENUM2STRING(saberType_t, SABER_BROAD),
                                 ENUM2STRING(saberType_t, SABER_PRONG),
                                 ENUM2STRING(saberType_t, SABER_DAGGER),
                                 ENUM2STRING(saberType_t, SABER_ARC),
                                 ENUM2STRING(saberType_t, SABER_SAI),
                                 ENUM2STRING(saberType_t, SABER_CLAW),
                                 ENUM2STRING(saberType_t, SABER_LANCE),
                                 ENUM2STRING(saberType_t, SABER_STAR),
                                 ENUM2STRING(saberType_t, SABER_TRIDENT),
                                 {"", -1}};

stringID_table_t saberMoveTable[] = {ENUM2STRING(saberMoveName_t, LS_NONE),
                                     // Attacks
                                     ENUM2STRING(saberMoveName_t, LS_A_TL2BR),
                                     ENUM2STRING(saberMoveName_t, LS_A_L2R),
                                     ENUM2STRING(saberMoveName_t, LS_A_BL2TR),
                                     ENUM2STRING(saberMoveName_t, LS_A_BR2TL),
                                     ENUM2STRING(saberMoveName_t, LS_A_R2L),
                                     ENUM2STRING(saberMoveName_t, LS_A_TR2BL),
                                     ENUM2STRING(saberMoveName_t, LS_A_T2B),
                                     ENUM2STRING(saberMoveName_t, LS_A_BACKSTAB),
                                     ENUM2STRING(saberMoveName_t, LS_A_BACK),
                                     ENUM2STRING(saberMoveName_t, LS_A_BACK_CR),
                                     ENUM2STRING(saberMoveName_t, LS_ROLL_STAB),
                                     ENUM2STRING(saberMoveName_t, LS_A_LUNGE),
                                     ENUM2STRING(saberMoveName_t, LS_A_JUMP_T__B_),
                                     ENUM2STRING(saberMoveName_t, LS_A_FLIP_STAB),
                                     ENUM2STRING(saberMoveName_t, LS_A_FLIP_SLASH),
                                     ENUM2STRING(saberMoveName_t, LS_JUMPATTACK_DUAL),
                                     ENUM2STRING(saberMoveName_t, LS_JUMPATTACK_ARIAL_LEFT),
                                     ENUM2STRING(saberMoveName_t, LS_JUMPATTACK_ARIAL_RIGHT),
                                     ENUM2STRING(saberMoveName_t, LS_JUMPATTACK_CART_LEFT),
                                     ENUM2STRING(saberMoveName_t, LS_JUMPATTACK_CART_RIGHT),
                                     ENUM2STRING(saberMoveName_t, LS_JUMPATTACK_STAFF_LEFT),
                                     ENUM2STRING(saberMoveName_t, LS_JUMPATTACK_STAFF_RIGHT),
                                     ENUM2STRING(saberMoveName_t, LS_BUTTERFLY_LEFT),
                                     ENUM2STRING(saberMoveName_t, LS_BUTTERFLY_RIGHT),
                                     ENUM2STRING(saberMoveName_t, LS_A_BACKFLIP_ATK),
                                     ENUM2STRING(saberMoveName_t, LS_SPINATTACK_DUAL),
                                     ENUM2STRING(saberMoveName_t, LS_SPINATTACK),
                                     ENUM2STRING(saberMoveName_t, LS_LEAP_ATTACK),
                                     ENUM2STRING(saberMoveName_t, LS_SWOOP_ATTACK_RIGHT),
                                     ENUM2STRING(saberMoveName_t, LS_SWOOP_ATTACK_LEFT),
                                     ENUM2STRING(saberMoveName_t, LS_TAUNTAUN_ATTACK_RIGHT),
                                     ENUM2STRING(saberMoveName_t, LS_TAUNTAUN_ATTACK_LEFT),
                                     ENUM2STRING(saberMoveName_t, LS_KICK_F),
                                     ENUM2STRING(saberMoveName_t, LS_KICK_B),
                                     ENUM2STRING(saberMoveName_t, LS_KICK_R),
                                     ENUM2STRING(saberMoveName_t, LS_KICK_L),
                                     ENUM2STRING(saberMoveName_t, LS_KICK_S),
                                     ENUM2STRING(saberMoveName_t, LS_KICK_BF),
                                     ENUM2STRING(saberMoveName_t, LS_KICK_RL),
                                     ENUM2STRING(saberMoveName_t, LS_KICK_F_AIR),
                                     ENUM2STRING(saberMoveName_t, LS_KICK_B_AIR),
                                     ENUM2STRING(saberMoveName_t, LS_KICK_R_AIR),
                                     ENUM2STRING(saberMoveName_t, LS_KICK_L_AIR),
                                     ENUM2STRING(saberMoveName_t, LS_STABDOWN),
                                     ENUM2STRING(saberMoveName_t, LS_STABDOWN_STAFF),
                                     ENUM2STRING(saberMoveName_t, LS_STABDOWN_DUAL),
                                     ENUM2STRING(saberMoveName_t, LS_DUAL_SPIN_PROTECT),
                                     ENUM2STRING(saberMoveName_t, LS_STAFF_SOULCAL),
                                     ENUM2STRING(saberMoveName_t, LS_A1_SPECIAL),
                                     ENUM2STRING(saberMoveName_t, LS_A2_SPECIAL),
                                     ENUM2STRING(saberMoveName_t, LS_A3_SPECIAL),
                                     ENUM2STRING(saberMoveName_t, LS_UPSIDE_DOWN_ATTACK),
                                     ENUM2STRING(saberMoveName_t, LS_PULL_ATTACK_STAB),
                                     ENUM2STRING(saberMoveName_t, LS_PULL_ATTACK_SWING),
                                     ENUM2STRING(saberMoveName_t, LS_SPINATTACK_ALORA),
                                     ENUM2STRING(saberMoveName_t, LS_DUAL_FB),
                                     ENUM2STRING(saberMoveName_t, LS_DUAL_LR),
                                     ENUM2STRING(saberMoveName_t, LS_HILT_BASH),
                                     {"", -1}};

// Also used in npc code
bool BG_ParseLiteral(const char** data, const char* string)
{
    const char* token;

    token = COM_ParseExt(data, true);
    if (!token[0]) {
        Q_PrintlnError("unexpected EOF");
        return true;
    }

    if (Q_stricmp(token, string)) {
        Q_PrintlnError("required string '{}' missing", string);
        return true;
    }

    return false;
}

bool BG_ParseLiteralSilent(const char** data, const char* string)
{
    const char* token;

    token = COM_ParseExt(data, true);
    if (!token[0]) {
        return true;
    }

    if (Q_stricmp(token, string)) {

        return true;
    }

    return false;
}

saber_colors_t TranslateSaberColor(const char* name)
{
    if (!Q_stricmp(name, "red"))
        return saber_colors_t::SABER_RED;
    if (!Q_stricmp(name, "orange"))
        return saber_colors_t::SABER_ORANGE;
    if (!Q_stricmp(name, "yellow"))
        return saber_colors_t::SABER_YELLOW;
    if (!Q_stricmp(name, "green"))
        return saber_colors_t::SABER_GREEN;
    if (!Q_stricmp(name, "blue"))
        return saber_colors_t::SABER_BLUE;
    if (!Q_stricmp(name, "purple"))
        return saber_colors_t::SABER_PURPLE;
    if (!Q_stricmp(name, "random"))
        return Q_irand(saber_colors_t::SABER_ORANGE, saber_colors_t::SABER_PURPLE);

    return saber_colors_t::SABER_BLUE;
}

const char* SaberColorToString(saber_colors_t color)
{
    if (color == saber_colors_t::SABER_RED)
        return "red";
    if (color == saber_colors_t::SABER_ORANGE)
        return "orange";
    if (color == saber_colors_t::SABER_YELLOW)
        return "yellow";
    if (color == saber_colors_t::SABER_GREEN)
        return "green";
    if (color == saber_colors_t::SABER_BLUE)
        return "blue";
    if (color == saber_colors_t::SABER_PURPLE)
        return "purple";

    return nullptr;
}

saber_styles_t TranslateSaberStyle(const char* name)
{
    if (!Q_stricmp(name, "fast"))
        return saber_styles_t::SS_FAST;
    if (!Q_stricmp(name, "medium"))
        return saber_styles_t::SS_MEDIUM;
    if (!Q_stricmp(name, "strong"))
        return saber_styles_t::SS_STRONG;
    if (!Q_stricmp(name, "desann"))
        return saber_styles_t::SS_DESANN;
    if (!Q_stricmp(name, "tavion"))
        return saber_styles_t::SS_TAVION;
    if (!Q_stricmp(name, "dual"))
        return saber_styles_t::SS_DUAL;
    if (!Q_stricmp(name, "staff"))
        return saber_styles_t::SS_STAFF;

    return saber_styles_t::SS_NONE;
}

saberType_t TranslateSaberType(const char* name)
{
    if (!Q_stricmp(name, "SABER_SINGLE"))
        return saberType_t::SABER_SINGLE;
    if (!Q_stricmp(name, "SABER_STAFF"))
        return saberType_t::SABER_STAFF;
    if (!Q_stricmp(name, "SABER_DAGGER"))
        return saberType_t::SABER_DAGGER;
    if (!Q_stricmp(name, "SABER_BROAD"))
        return saberType_t::SABER_BROAD;
    if (!Q_stricmp(name, "SABER_PRONG"))
        return saberType_t::SABER_PRONG;
    if (!Q_stricmp(name, "SABER_ARC"))
        return saberType_t::SABER_ARC;
    if (!Q_stricmp(name, "SABER_SAI"))
        return saberType_t::SABER_SAI;
    if (!Q_stricmp(name, "SABER_CLAW"))
        return saberType_t::SABER_CLAW;
    if (!Q_stricmp(name, "SABER_LANCE"))
        return saberType_t::SABER_LANCE;
    if (!Q_stricmp(name, "SABER_STAR"))
        return saberType_t::SABER_STAR;
    if (!Q_stricmp(name, "SABER_TRIDENT"))
        return saberType_t::SABER_TRIDENT;
    if (!Q_stricmp(name, "SABER_SITH_SWORD"))
        return saberType_t::SABER_SITH_SWORD;

    return saberType_t::SABER_SINGLE;
}

bool WP_SaberBladeUseSecondBladeStyle(saberInfo_t* saber, int bladeNum)
{
    if (saber && saber->bladeStyle2Start > 0 && bladeNum >= saber->bladeStyle2Start)
        return true;

    return false;
}

bool WP_SaberBladeDoTransitionDamage(saberInfo_t* saber, int bladeNum)
{
    // use first blade style for this blade
    if (!WP_SaberBladeUseSecondBladeStyle(saber, bladeNum) && Any(saber->saberFlags2 & saberFlags2_t::SFL2_TRANSITION_DAMAGE))
        return true;

    // use second blade style for this blade
    else if (WP_SaberBladeUseSecondBladeStyle(saber, bladeNum) && Any(saber->saberFlags2 & saberFlags2_t::SFL2_TRANSITION_DAMAGE2))
        return true;

    return false;
}

bool WP_UseFirstValidSaberStyle(saberInfo_t* saber1, saberInfo_t* saber2, int saberHolstered, saber_styles_t* saberAnimLevel)
{
    bool styleInvalid = false;
    bool saber1Active, saber2Active;
    bool dualSabers = false;
    int validStyles = 0;

    if (saber2 && saber2->model[0])
        dualSabers = true;

    // dual
    if (dualSabers) {
        if (saberHolstered > 1)
            saber1Active = saber2Active = false;
        else if (saberHolstered > 0) {
            saber1Active = true;
            saber2Active = false;
        }
        else
            saber1Active = saber2Active = true;
    }
    // single/staff
    else {
        saber2Active = false;
        if (!saber1 || !saber1->model[0])
            saber1Active = false;
        // staff
        else if (saber1->numBlades > 1) {
            if (saberHolstered > 1)
                saber1Active = false;
            else
                saber1Active = true;
        }
        // single
        else {
            if (saberHolstered)
                saber1Active = false;
            else
                saber1Active = true;
        }
    }

    // initially, all styles are valid
    validStyles = Bit(saber_styles_t::SS_NUM_SABER_STYLES) - 2; // mask off 1<<SS_NONE

    // check for invalid styles
    if (saber1Active && saber1 && saber1->model[0] && saber1->stylesForbidden) {
        if ((saber1->stylesForbidden & Bit(*saberAnimLevel))) {
            // not a valid style for first saber!
            styleInvalid = true;
            validStyles &= ~saber1->stylesForbidden;
        }
    }
    if (dualSabers) {
        if (saber2Active && saber2->stylesForbidden) {
            if ((saber2->stylesForbidden & Bit(*saberAnimLevel))) {
                // not a valid style for second saber!
                styleInvalid = true;
                // only the ones both sabers allow is valid
                validStyles &= ~saber2->stylesForbidden;
            }
        }
    }

    if (!validStyles) {
        if (dualSabers)
            Q_PrintlnWarning("No valid saber styles for {}/{}", saber1->name, saber2->name);
        else
            Q_PrintlnWarning("No valid saber styles for {}", saber1->name);
    }

    // using an invalid style and have at least one valid style to use, so switch to it
    else if (styleInvalid) {
        for (saber_styles_t styleNum = saber_styles_t::SS_FAST; styleNum < saber_styles_t::SS_NUM_SABER_STYLES; styleNum++) {
            if ((validStyles & Bit(styleNum))) {
                *saberAnimLevel = styleNum;
                return true;
            }
        }
    }
    return false;
}

bool WP_SaberStyleValidForSaber(saberInfo_t* saber1, saberInfo_t* saber2, int saberHolstered, saber_styles_t saberAnimLevel)
{
    bool saber1Active, saber2Active;
    bool dualSabers = false;

    if (saber2 && saber2->model[0])
        dualSabers = true;

    if (dualSabers) {
        if (saberHolstered > 1)
            saber1Active = saber2Active = false;
        else if (saberHolstered > 0) {
            saber1Active = true;
            saber2Active = false;
        }
        else
            saber1Active = saber2Active = true;
    }
    else {
        saber2Active = false;
        if (!saber1 || !saber1->model[0])
            saber1Active = false;

        // staff
        else if (saber1->numBlades > 1)
            saber1Active = (saberHolstered > 1) ? false : true;

        // single
        else
            saber1Active = saberHolstered ? false : true;
    }

    if (saber1Active && saber1 && saber1->model[0] && saber1->stylesForbidden) {
        if ((saber1->stylesForbidden & Bit(saberAnimLevel)))
            return false;
    }
    if (dualSabers && saber2Active && saber2 && saber2->model[0]) {
        if (saber2->stylesForbidden) {
            if ((saber2->stylesForbidden & Bit(saberAnimLevel)))
                return false;
        }
        // now: if using dual sabers, only dual and tavion (if given with this saber) are allowed
        if (saberAnimLevel != saber_styles_t::SS_DUAL) {
            if (saberAnimLevel != saber_styles_t::SS_TAVION)
                return false;
            else {
                // see if "tavion" style is okay
                if (!(saber1Active && (saber1->stylesLearned & Bit(saber_styles_t::SS_TAVION))) || !(saber2->stylesLearned & Bit(saber_styles_t::SS_TAVION)))
                    return false;
            }
        }
    }

    return true;
}

// The saber styles a player's sabers and siege class allow, set before each movement step: the style's base (the two
// sabers', the staff's) and the style, a blade or a saber switched off giving the single blade's or the fast style; on the
// server before the movement (ClientThink_real) and on the client before each predicted one, the same rule
void BG_SaberStyleForSabers(playerState_t* ps, saberInfo_t* saber, int siegeClass, gametype_t gametype)
{
    if (gametype == gametype_t::GT_SIEGE && siegeClass != -1 && bgSiegeClasses[siegeClass].saberStance) { // the class says we have to use this stance set.
        if (!(bgSiegeClasses[siegeClass].saberStance &
              Bit(ps->fd.saberAnimLevel))) { // the current stance is not in the bitmask, so find the first one that is.
            saber_styles_t i = saber_styles_t::SS_FAST;

            while (i < saber_styles_t::SS_NUM_SABER_STYLES) {
                if (bgSiegeClasses[siegeClass].saberStance & Bit(i)) {
                    if (i == saber_styles_t::SS_DUAL && ps->saberHolstered == 1) { // one saber should be off, adjust saberAnimLevel accordinly
                        ps->fd.saberAnimLevelBase = i;
                        ps->fd.saberAnimLevel = saber_styles_t::SS_FAST;
                        ps->fd.saberDrawAnimLevel = ps->fd.saberAnimLevel;
                    }
                    else if (i == saber_styles_t::SS_STAFF && ps->saberHolstered == 1 &&
                             saber[0].singleBladeStyle != saber_styles_t::SS_NONE) { // one saber or blade should be off, adjust saberAnimLevel accordinly
                        ps->fd.saberAnimLevelBase = i;
                        ps->fd.saberAnimLevel = saber[0].singleBladeStyle;
                        ps->fd.saberDrawAnimLevel = ps->fd.saberAnimLevel;
                    }
                    else {
                        ps->fd.saberAnimLevelBase = ps->fd.saberAnimLevel = i;
                        ps->fd.saberDrawAnimLevel = i;
                    }
                    break;
                }

                i++;
            }
        }
    }
    else if (saber[0].model[0] && saber[1].model[0]) { // with two sabs always use akimbo style
        if (ps->saberHolstered == 1) {                 // one saber should be off, adjust saberAnimLevel accordinly
            ps->fd.saberAnimLevelBase = saber_styles_t::SS_DUAL;
            ps->fd.saberAnimLevel = saber_styles_t::SS_FAST;
            ps->fd.saberDrawAnimLevel = ps->fd.saberAnimLevel;
        }
        else {
            if (!WP_SaberStyleValidForSaber(&saber[0], &saber[1], ps->saberHolstered,
                                            ps->fd.saberAnimLevel)) { // only use dual style if the style we're trying to use isn't valid
                ps->fd.saberAnimLevelBase = ps->fd.saberAnimLevel = saber_styles_t::SS_DUAL;
            }
            ps->fd.saberDrawAnimLevel = ps->fd.saberAnimLevel;
        }
    }
    else {
        if (saber[0].stylesLearned == Bit(saber_styles_t::SS_STAFF)) { // then *always* use the staff style
            ps->fd.saberAnimLevelBase = saber_styles_t::SS_STAFF;
        }
        if (ps->fd.saberAnimLevelBase == saber_styles_t::SS_STAFF) {                               // using staff style
            if (ps->saberHolstered == 1 && saber[0].singleBladeStyle != saber_styles_t::SS_NONE) { // one blade should be off, adjust saberAnimLevel accordinly
                ps->fd.saberAnimLevel = saber[0].singleBladeStyle;
                ps->fd.saberDrawAnimLevel = ps->fd.saberAnimLevel;
            }
            else {
                ps->fd.saberAnimLevel = saber_styles_t::SS_STAFF;
                ps->fd.saberDrawAnimLevel = ps->fd.saberAnimLevel;
            }
        }
    }
}

bool WP_SaberCanTurnOffSomeBlades(saberInfo_t* saber)
{
    if (saber->bladeStyle2Start > 0 && saber->numBlades > saber->bladeStyle2Start) {
        // check if all blades are always on
        if (Any(saber->saberFlags2 & saberFlags2_t::SFL2_NO_MANUAL_DEACTIVATE) && Any(saber->saberFlags2 & saberFlags2_t::SFL2_NO_MANUAL_DEACTIVATE2))
            return false;
    }
    else {
        // check if all blades are always on
        if (Any(saber->saberFlags2 & saberFlags2_t::SFL2_NO_MANUAL_DEACTIVATE))
            return false;
    }
    // you can turn some off
    return true;
}

void WP_SaberSetDefaults(saberInfo_t* saber)
{
    int i;

    // Set defaults so that, if it fails, there's at least something there
    for (i = 0; i < MAX_BLADES; i++) {
        saber->blade[i].color = saber_colors_t::SABER_RED;
        saber->blade[i].radius = SABER_RADIUS_STANDARD;
        saber->blade[i].lengthMax = 32;
    }

    Q_strncpyz(saber->name, DEFAULT_SABER, sizeof(saber->name));
    Q_strncpyz(saber->fullName, "lightsaber", sizeof(saber->fullName));
    Q_strncpyz(saber->model, DEFAULT_SABER_MODEL, sizeof(saber->model));
    saber->skin = 0;
    saber->soundOn = BG_SoundIndex("sound/weapons/saber/enemy_saber_on.wav");
    saber->soundLoop = BG_SoundIndex("sound/weapons/saber/saberhum3.wav");
    saber->soundOff = BG_SoundIndex("sound/weapons/saber/enemy_saber_off.wav");
    saber->numBlades = 1;
    saber->type = saberType_t::SABER_SINGLE;
    saber->stylesLearned = 0;
    saber->stylesForbidden = 0; // allow all styles
    saber->maxChain = 0;        // 0 = use default behavior
    saber->forceRestrictions = 0;
    saber->lockBonus = 0;
    saber->parryBonus = 0;
    saber->breakParryBonus = 0;
    saber->breakParryBonus2 = 0;
    saber->disarmBonus = 0;
    saber->disarmBonus2 = 0;
    saber->singleBladeStyle = saber_styles_t::SS_NONE; // makes it so that you use a different style if you only have the first blade active

    //===NEW========================================================================================
    // done in cgame (client-side code)
    saber->saberFlags = saberFlags_t::SFL_NONE;    // see all the SFL_ flags
    saber->saberFlags2 = saberFlags2_t::SFL2_NONE; // see all the SFL2_ flags

    saber->spinSound = 0;     // none - if set, plays this sound as it spins when thrown
    saber->swingSound[0] = 0; // none - if set, plays one of these 3 sounds when swung during an attack - NOTE: must provide all 3!!!
    saber->swingSound[1] = 0; // none - if set, plays one of these 3 sounds when swung during an attack - NOTE: must provide all 3!!!
    saber->swingSound[2] = 0; // none - if set, plays one of these 3 sounds when swung during an attack - NOTE: must provide all 3!!!

    // done in game (server-side code)
    saber->moveSpeedScale = 1.0f; // 1.0 - you move faster/slower when using this saber
    saber->animSpeedScale = 1.0f; // 1.0 - plays normal attack animations faster/slower

    saber->kataMove = saberMoveName_t::LS_INVALID; // LS_INVALID - if set, player will execute this move when they press both attack buttons at the same time
    saber->lungeAtkMove = saberMoveName_t::LS_INVALID;     // LS_INVALID - if set, player will execute this move when they crouch+fwd+attack
    saber->jumpAtkUpMove = saberMoveName_t::LS_INVALID;    // LS_INVALID - if set, player will execute this move when they jump+attack
    saber->jumpAtkFwdMove = saberMoveName_t::LS_INVALID;   // LS_INVALID - if set, player will execute this move when they jump+fwd+attack
    saber->jumpAtkBackMove = saberMoveName_t::LS_INVALID;  // LS_INVALID - if set, player will execute this move when they jump+back+attack
    saber->jumpAtkRightMove = saberMoveName_t::LS_INVALID; // LS_INVALID - if set, player will execute this move when they jump+rightattack
    saber->jumpAtkLeftMove = saberMoveName_t::LS_INVALID;  // LS_INVALID - if set, player will execute this move when they jump+left+attack
    saber->readyAnim = animNumber_t::ANIM_NONE;            // ANIM_NONE - anim to use when standing idle
    saber->drawAnim = animNumber_t::ANIM_NONE;             // ANIM_NONE - anim to use when drawing weapon
    saber->putawayAnim = animNumber_t::ANIM_NONE;          // ANIM_NONE - anim to use when putting weapon away
    saber->tauntAnim = animNumber_t::ANIM_NONE;            // ANIM_NONE - anim to use when hit "taunt"
    saber->bowAnim = animNumber_t::ANIM_NONE;              // ANIM_NONE - anim to use when hit "bow"
    saber->meditateAnim = animNumber_t::ANIM_NONE;         // ANIM_NONE - anim to use when hit "meditate"
    saber->flourishAnim = animNumber_t::ANIM_NONE;         // ANIM_NONE - anim to use when hit "flourish"
    saber->gloatAnim = animNumber_t::ANIM_NONE;            // ANIM_NONE - anim to use when hit "gloat"

    //***NOTE: you can only have a maximum of 2 "styles" of blades, so this next value, "bladeStyle2Start" is the number of the first blade to use these value
    // on... all blades before this use the normal values above, all blades at and after this number use the secondary values below***
    saber->bladeStyle2Start = 0; // 0 - if set, blades from this number and higher use the following values (otherwise, they use the normal values already set)

    //***The following can be different for the extra blades - not setting them individually defaults them to the value for the whole saber (and first blade)***

    //===PRIMARY BLADES=====================
    // done in cgame (client-side code)
    saber->trailStyle = 0;         // 0 - default (0) is normal, 1 is a motion blur and 2 is no trail at all (good for real-sword type mods)
    saber->g2MarksShader = 0;      // none - if set, the game will use this shader for marks on enemies instead of the default "gfx/damage/saberglowmark"
    saber->g2WeaponMarkShader = 0; // none - if set, the game will use this shader for marks on enemies instead of the default "gfx/damage/saberglowmark"
    saber->hitSound[0] = 0;        // none - if set, plays one of these 3 sounds when saber hits a person - NOTE: must provide all 3!!!
    saber->hitSound[1] = 0;        // none - if set, plays one of these 3 sounds when saber hits a person - NOTE: must provide all 3!!!
    saber->hitSound[2] = 0;        // none - if set, plays one of these 3 sounds when saber hits a person - NOTE: must provide all 3!!!
    saber->blockSound[0] = 0;      // none - if set, plays one of these 3 sounds when saber/sword hits another saber/sword - NOTE: must provide all 3!!!
    saber->blockSound[1] = 0;      // none - if set, plays one of these 3 sounds when saber/sword hits another saber/sword - NOTE: must provide all 3!!!
    saber->blockSound[2] = 0;      // none - if set, plays one of these 3 sounds when saber/sword hits another saber/sword - NOTE: must provide all 3!!!
    saber->bounceSound[0] = 0;     // none - if set, plays one of these 3 sounds when saber/sword hits a wall and bounces off (must set bounceOnWall to 1 to use
                                   // these sounds) - NOTE: must provide all 3!!!
    saber->bounceSound[1] = 0;     // none - if set, plays one of these 3 sounds when saber/sword hits a wall and bounces off (must set bounceOnWall to 1 to use
                                   // these sounds) - NOTE: must provide all 3!!!
    saber->bounceSound[2] = 0;     // none - if set, plays one of these 3 sounds when saber/sword hits a wall and bounces off (must set bounceOnWall to 1 to use
                                   // these sounds) - NOTE: must provide all 3!!!
    saber->blockEffect = 0;        // none - if set, plays this effect when the saber/sword hits another saber/sword (instead of "saber/saber_block.efx")
    saber->hitPersonEffect = 0;    // none - if set, plays this effect when the saber/sword hits a person (instead of "saber/blood_sparks_mp.efx")
    saber->hitOtherEffect = 0;     // none - if set, plays this effect when the saber/sword hits something else damagable (instead of "saber/saber_cut.efx")
    saber->bladeEffect = 0;        // none - if set, plays this effect at the blade tag

    // done in game (server-side code)
    saber->knockbackScale = 0;     // 0 - if non-zero, uses damage done to calculate an appropriate amount of knockback
    saber->damageScale = 1.0f;     // 1 - scale up or down the damage done by the saber
    saber->splashRadius = 0.0f;    // 0 - radius of splashDamage
    saber->splashDamage = 0;       // 0 - amount of splashDamage, 100% at a distance of 0, 0% at a distance = splashRadius
    saber->splashKnockback = 0.0f; // 0 - amount of splashKnockback, 100% at a distance of 0, 0% at a distance = splashRadius

    //===SECONDARY BLADES===================
    // done in cgame (client-side code)
    saber->trailStyle2 = 0;         // 0 - default (0) is normal, 1 is a motion blur and 2 is no trail at all (good for real-sword type mods)
    saber->g2MarksShader2 = 0;      // none - if set, the game will use this shader for marks on enemies instead of the default "gfx/damage/saberglowmark"
    saber->g2WeaponMarkShader2 = 0; // none - if set, the game will use this shader for marks on enemies instead of the default "gfx/damage/saberglowmark"
    saber->hit2Sound[0] = 0;        // none - if set, plays one of these 3 sounds when saber hits a person - NOTE: must provide all 3!!!
    saber->hit2Sound[1] = 0;        // none - if set, plays one of these 3 sounds when saber hits a person - NOTE: must provide all 3!!!
    saber->hit2Sound[2] = 0;        // none - if set, plays one of these 3 sounds when saber hits a person - NOTE: must provide all 3!!!
    saber->block2Sound[0] = 0;      // none - if set, plays one of these 3 sounds when saber/sword hits another saber/sword - NOTE: must provide all 3!!!
    saber->block2Sound[1] = 0;      // none - if set, plays one of these 3 sounds when saber/sword hits another saber/sword - NOTE: must provide all 3!!!
    saber->block2Sound[2] = 0;      // none - if set, plays one of these 3 sounds when saber/sword hits another saber/sword - NOTE: must provide all 3!!!
    saber->bounce2Sound[0] = 0;  // none - if set, plays one of these 3 sounds when saber/sword hits a wall and bounces off (must set bounceOnWall to 1 to use
                                 // these sounds) - NOTE: must provide all 3!!!
    saber->bounce2Sound[1] = 0;  // none - if set, plays one of these 3 sounds when saber/sword hits a wall and bounces off (must set bounceOnWall to 1 to use
                                 // these sounds) - NOTE: must provide all 3!!!
    saber->bounce2Sound[2] = 0;  // none - if set, plays one of these 3 sounds when saber/sword hits a wall and bounces off (must set bounceOnWall to 1 to use
                                 // these sounds) - NOTE: must provide all 3!!!
    saber->blockEffect2 = 0;     // none - if set, plays this effect when the saber/sword hits another saber/sword (instead of "saber/saber_block.efx")
    saber->hitPersonEffect2 = 0; // none - if set, plays this effect when the saber/sword hits a person (instead of "saber/blood_sparks_mp.efx")
    saber->hitOtherEffect2 = 0;  // none - if set, plays this effect when the saber/sword hits something else damagable (instead of "saber/saber_cut.efx")
    saber->bladeEffect2 = 0;     // none - if set, plays this effect at the blade tag

    // done in game (server-side code)
    saber->knockbackScale2 = 0;     // 0 - if non-zero, uses damage done to calculate an appropriate amount of knockback
    saber->damageScale2 = 1.0f;     // 1 - scale up or down the damage done by the saber
    saber->splashRadius2 = 0.0f;    // 0 - radius of splashDamage
    saber->splashDamage2 = 0;       // 0 - amount of splashDamage, 100% at a distance of 0, 0% at a distance = splashRadius
    saber->splashKnockback2 = 0.0f; // 0 - amount of splashKnockback, 100% at a distance of 0, 0% at a distance = splashRadius
    //=========================================================================================================================================
}

static void Saber_ParseName(saberInfo_t* saber, const char** p)
{
    const char* value;
    if (COM_ParseString(p, &value))
        return;
    Q_strncpyz(saber->fullName, value, sizeof(saber->fullName));
}
static void Saber_ParseSaberType(saberInfo_t* saber, const char** p)
{
    const char* value;
    int saberType;
    if (COM_ParseString(p, &value))
        return;
    saberType = GetIDForString(saberTable, value);
    if (saberType >= std::to_underlying(saberType_t::SABER_SINGLE) && saberType < std::to_underlying(saberType_t::NUM_SABERS))
        saber->type = (saberType_t)saberType;
}
static void Saber_ParseSaberModel(saberInfo_t* saber, const char** p)
{
    const char* value;
    if (COM_ParseString(p, &value))
        return;
    Q_strncpyz(saber->model, value, sizeof(saber->model));
}
static void Saber_ParseCustomSkin(saberInfo_t* saber, const char** p)
{
    const char* value;
    if (COM_ParseString(p, &value))
        return;
    saber->skin = trap->R_RegisterSkin(value);
}
static void Saber_ParseSoundOn(saberInfo_t* saber, const char** p)
{
    const char* value;
    if (COM_ParseString(p, &value))
        return;
    saber->soundOn = BG_SoundIndex(value);
}
static void Saber_ParseSoundLoop(saberInfo_t* saber, const char** p)
{
    const char* value;
    if (COM_ParseString(p, &value))
        return;
    saber->soundLoop = BG_SoundIndex(value);
}
static void Saber_ParseSoundOff(saberInfo_t* saber, const char** p)
{
    const char* value;
    if (COM_ParseString(p, &value))
        return;
    saber->soundOff = BG_SoundIndex(value);
}
static void Saber_ParseNumBlades(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    if (n < 1 || n > MAX_BLADES) {
        Q_Error(errorParm_t::ERR_DROP, "WP_SaberParseParms: saber {} has illegal number of blades ({}) max: {}", saber->name, n, MAX_BLADES);
        return;
    }
    saber->numBlades = n;
}
static void Saber_ParseSaberColor(saberInfo_t* saber, const char** p)
{
    const char* value;
    int i = 0;
    saber_colors_t color;

    if (COM_ParseString(p, &value))
        return;

    color = TranslateSaberColor(value);
    for (i = 0; i < MAX_BLADES; i++)
        saber->blade[i].color = color;
}
static void Saber_ParseSaberColor2(saberInfo_t* saber, const char** p)
{
    const char* value;
    saber_colors_t color;

    if (COM_ParseString(p, &value))
        return;

    color = TranslateSaberColor(value);
    saber->blade[1].color = color;
}
static void Saber_ParseSaberColor3(saberInfo_t* saber, const char** p)
{
    const char* value;
    saber_colors_t color;

    if (COM_ParseString(p, &value))
        return;

    color = TranslateSaberColor(value);
    saber->blade[2].color = color;
}
static void Saber_ParseSaberColor4(saberInfo_t* saber, const char** p)
{
    const char* value;
    saber_colors_t color;

    if (COM_ParseString(p, &value))
        return;

    color = TranslateSaberColor(value);
    saber->blade[3].color = color;
}
static void Saber_ParseSaberColor5(saberInfo_t* saber, const char** p)
{
    const char* value;
    saber_colors_t color;

    if (COM_ParseString(p, &value))
        return;

    color = TranslateSaberColor(value);
    saber->blade[4].color = color;
}
static void Saber_ParseSaberColor6(saberInfo_t* saber, const char** p)
{
    const char* value;
    saber_colors_t color;

    if (COM_ParseString(p, &value))
        return;

    color = TranslateSaberColor(value);
    saber->blade[5].color = color;
}
static void Saber_ParseSaberColor7(saberInfo_t* saber, const char** p)
{
    const char* value;
    saber_colors_t color;

    if (COM_ParseString(p, &value))
        return;

    color = TranslateSaberColor(value);
    saber->blade[6].color = color;
}
static void Saber_ParseSaberLength(saberInfo_t* saber, const char** p)
{
    int i = 0;
    float f;

    if (COM_ParseFloat(p, &f))
        return;

    if (f < 4.0f)
        f = 4.0f;

    for (i = 0; i < MAX_BLADES; i++)
        saber->blade[i].lengthMax = f;
}
static void Saber_ParseSaberLength2(saberInfo_t* saber, const char** p)
{
    float f;

    if (COM_ParseFloat(p, &f))
        return;

    if (f < 4.0f)
        f = 4.0f;

    saber->blade[1].lengthMax = f;
}
static void Saber_ParseSaberLength3(saberInfo_t* saber, const char** p)
{
    float f;

    if (COM_ParseFloat(p, &f))
        return;

    if (f < 4.0f)
        f = 4.0f;

    saber->blade[2].lengthMax = f;
}
static void Saber_ParseSaberLength4(saberInfo_t* saber, const char** p)
{
    float f;

    if (COM_ParseFloat(p, &f))
        return;

    if (f < 4.0f)
        f = 4.0f;

    saber->blade[3].lengthMax = f;
}
static void Saber_ParseSaberLength5(saberInfo_t* saber, const char** p)
{
    float f;

    if (COM_ParseFloat(p, &f))
        return;

    if (f < 4.0f)
        f = 4.0f;

    saber->blade[4].lengthMax = f;
}
static void Saber_ParseSaberLength6(saberInfo_t* saber, const char** p)
{
    float f;

    if (COM_ParseFloat(p, &f))
        return;

    if (f < 4.0f)
        f = 4.0f;

    saber->blade[5].lengthMax = f;
}
static void Saber_ParseSaberLength7(saberInfo_t* saber, const char** p)
{
    float f;

    if (COM_ParseFloat(p, &f))
        return;

    if (f < 4.0f)
        f = 4.0f;

    saber->blade[6].lengthMax = f;
}
static void Saber_ParseSaberRadius(saberInfo_t* saber, const char** p)
{
    int i = 0;
    float f;

    if (COM_ParseFloat(p, &f))
        return;

    if (f < 0.25f)
        f = 0.25f;

    for (i = 0; i < MAX_BLADES; i++)
        saber->blade[i].radius = f;
}
static void Saber_ParseSaberRadius2(saberInfo_t* saber, const char** p)
{
    float f;

    if (COM_ParseFloat(p, &f))
        return;

    if (f < 0.25f)
        f = 0.25f;

    saber->blade[1].radius = f;
}
static void Saber_ParseSaberRadius3(saberInfo_t* saber, const char** p)
{
    float f;

    if (COM_ParseFloat(p, &f))
        return;

    if (f < 0.25f)
        f = 0.25f;

    saber->blade[2].radius = f;
}
static void Saber_ParseSaberRadius4(saberInfo_t* saber, const char** p)
{
    float f;

    if (COM_ParseFloat(p, &f))
        return;

    if (f < 0.25f)
        f = 0.25f;

    saber->blade[3].radius = f;
}
static void Saber_ParseSaberRadius5(saberInfo_t* saber, const char** p)
{
    float f;

    if (COM_ParseFloat(p, &f))
        return;

    if (f < 0.25f)
        f = 0.25f;

    saber->blade[4].radius = f;
}
static void Saber_ParseSaberRadius6(saberInfo_t* saber, const char** p)
{
    float f;

    if (COM_ParseFloat(p, &f))
        return;

    if (f < 0.25f)
        f = 0.25f;

    saber->blade[5].radius = f;
}
static void Saber_ParseSaberRadius7(saberInfo_t* saber, const char** p)
{
    float f;

    if (COM_ParseFloat(p, &f))
        return;

    if (f < 0.25f)
        f = 0.25f;

    saber->blade[6].radius = f;
}
static void Saber_ParseSaberStyle(saberInfo_t* saber, const char** p)
{
    const char* value;
    saber_styles_t style;

    if (COM_ParseString(p, &value))
        return;

    // OLD WAY: only allowed ONE style
    style = TranslateSaberStyle(value);
    // learn only this style
    saber->stylesLearned = Bit(style);
    // forbid all other styles
    saber->stylesForbidden = 0;
    for (saber_styles_t styleNum = saber_styles_t::SS_NONE + 1; styleNum < saber_styles_t::SS_NUM_SABER_STYLES; styleNum++) {
        if (styleNum != style)
            saber->stylesForbidden |= Bit(styleNum);
    }
}
static void Saber_ParseSaberStyleLearned(saberInfo_t* saber, const char** p)
{
    const char* value;
    if (COM_ParseString(p, &value))
        return;
    saber->stylesLearned |= Bit(TranslateSaberStyle(value));
}
static void Saber_ParseSaberStyleForbidden(saberInfo_t* saber, const char** p)
{
    const char* value;
    if (COM_ParseString(p, &value))
        return;
    saber->stylesForbidden |= Bit(TranslateSaberStyle(value));
}
static void Saber_ParseMaxChain(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    saber->maxChain = n;
}
static void Saber_ParseLockable(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    if (n == 0)
        saber->saberFlags |= saberFlags_t::SFL_NOT_LOCKABLE;
}
static void Saber_ParseThrowable(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    if (n == 0)
        saber->saberFlags |= saberFlags_t::SFL_NOT_THROWABLE;
}
static void Saber_ParseDisarmable(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    if (n == 0)
        saber->saberFlags |= saberFlags_t::SFL_NOT_DISARMABLE;
}
static void Saber_ParseBlocking(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    if (n == 0)
        saber->saberFlags |= saberFlags_t::SFL_NOT_ACTIVE_BLOCKING;
}
static void Saber_ParseTwoHanded(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    if (n)
        saber->saberFlags |= saberFlags_t::SFL_TWO_HANDED;
}
static void Saber_ParseForceRestrict(saberInfo_t* saber, const char** p)
{
    const char* value;
    int fp;

    if (COM_ParseString(p, &value))
        return;

    fp = GetIDForString(FPTable, value);
    if (fp != -1)
        saber->forceRestrictions |= Bit(static_cast<forcePowers_t>(fp));
}
static void Saber_ParseLockBonus(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    saber->lockBonus = n;
}
static void Saber_ParseParryBonus(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    saber->parryBonus = n;
}
static void Saber_ParseBreakParryBonus(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    saber->breakParryBonus = n;
}
static void Saber_ParseBreakParryBonus2(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    saber->breakParryBonus2 = n;
}
static void Saber_ParseDisarmBonus(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    saber->disarmBonus = n;
}
static void Saber_ParseDisarmBonus2(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    saber->disarmBonus2 = n;
}
static void Saber_ParseSingleBladeStyle(saberInfo_t* saber, const char** p)
{
    const char* value;
    if (COM_ParseString(p, &value))
        return;
    saber->singleBladeStyle = TranslateSaberStyle(value);
}
static void Saber_ParseSingleBladeThrowable(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    if (n)
        saber->saberFlags |= saberFlags_t::SFL_SINGLE_BLADE_THROWABLE;
}
static void Saber_ParseBrokenSaber1(saberInfo_t* saber, const char** p)
{
    const char* value;
    if (COM_ParseString(p, &value))
        return;
    // saber->brokenSaber1 = G_NewString( value );
}
static void Saber_ParseBrokenSaber2(saberInfo_t* saber, const char** p)
{
    const char* value;
    if (COM_ParseString(p, &value))
        return;
    // saber->brokenSaber2 = G_NewString( value );
}
static void Saber_ParseReturnDamage(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    if (n)
        saber->saberFlags |= saberFlags_t::SFL_RETURN_DAMAGE;
}
static void Saber_ParseSpinSound(saberInfo_t* saber, const char** p)
{
    const char* value;
    if (COM_ParseString(p, &value))
        return;
    saber->spinSound = BG_SoundIndex(value);
}
static void Saber_ParseSwingSound1(saberInfo_t* saber, const char** p)
{
    const char* value;
    if (COM_ParseString(p, &value))
        return;
    saber->swingSound[0] = BG_SoundIndex(value);
}
static void Saber_ParseSwingSound2(saberInfo_t* saber, const char** p)
{
    const char* value;
    if (COM_ParseString(p, &value))
        return;
    saber->swingSound[1] = BG_SoundIndex(value);
}
static void Saber_ParseSwingSound3(saberInfo_t* saber, const char** p)
{
    const char* value;
    if (COM_ParseString(p, &value))
        return;
    saber->swingSound[2] = BG_SoundIndex(value);
}
static void Saber_ParseMoveSpeedScale(saberInfo_t* saber, const char** p)
{
    float f;
    if (COM_ParseFloat(p, &f)) {
        SkipRestOfLine(p);
        return;
    }
    saber->moveSpeedScale = f;
}
static void Saber_ParseAnimSpeedScale(saberInfo_t* saber, const char** p)
{
    float f;
    if (COM_ParseFloat(p, &f)) {
        SkipRestOfLine(p);
        return;
    }
    saber->animSpeedScale = f;
}
static void Saber_ParseBounceOnWalls(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    if (n)
        saber->saberFlags |= saberFlags_t::SFL_BOUNCE_ON_WALLS;
}
static void Saber_ParseBoltToWrist(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    if (n)
        saber->saberFlags |= saberFlags_t::SFL_BOLT_TO_WRIST;
}
// a move a saber file names; the name table holds moves only, so GetIDForString's -1 for an unknown name is LS_INVALID
static void Saber_ParseMove(saberMoveName_t& move, const char** p)
{
    const char* value;
    if (COM_ParseString(p, &value))
        return;
    const int saberMove = GetIDForString(saberMoveTable, value);
    if (saberMove >= std::to_underlying(saberMoveName_t::LS_INVALID) && saberMove < std::to_underlying(saberMoveName_t::LS_MOVE_MAX))
        move = static_cast<saberMoveName_t>(saberMove);
}
static void Saber_ParseKataMove(saberInfo_t* saber, const char** p)
{
    Saber_ParseMove(saber->kataMove, p); // LS_INVALID - if set, player will execute this move when they press both attack buttons at the same time
}
static void Saber_ParseLungeAtkMove(saberInfo_t* saber, const char** p)
{
    Saber_ParseMove(saber->lungeAtkMove, p);
}
static void Saber_ParseJumpAtkUpMove(saberInfo_t* saber, const char** p)
{
    Saber_ParseMove(saber->jumpAtkUpMove, p);
}
static void Saber_ParseJumpAtkFwdMove(saberInfo_t* saber, const char** p)
{
    Saber_ParseMove(saber->jumpAtkFwdMove, p);
}
static void Saber_ParseJumpAtkBackMove(saberInfo_t* saber, const char** p)
{
    Saber_ParseMove(saber->jumpAtkBackMove, p);
}
static void Saber_ParseJumpAtkRightMove(saberInfo_t* saber, const char** p)
{
    Saber_ParseMove(saber->jumpAtkRightMove, p);
}
static void Saber_ParseJumpAtkLeftMove(saberInfo_t* saber, const char** p)
{
    Saber_ParseMove(saber->jumpAtkLeftMove, p);
}
// an animation a saber file names; a name the table does not have leaves the saber's animation unchanged
static void Saber_ParseAnim(animNumber_t& anim, const char** p)
{
    const char* value;
    if (COM_ParseString(p, &value))
        return;
    const std::optional<animNumber_t> named = BG_AnimFromName(value);
    if (named && *named >= animNumber_t::FACE_TALK0 && *named < animNumber_t::MAX_ANIMATIONS)
        anim = *named;
}
static void Saber_ParseReadyAnim(saberInfo_t* saber, const char** p)
{
    Saber_ParseAnim(saber->readyAnim, p);
}
static void Saber_ParseDrawAnim(saberInfo_t* saber, const char** p)
{
    Saber_ParseAnim(saber->drawAnim, p);
}
static void Saber_ParsePutawayAnim(saberInfo_t* saber, const char** p)
{
    Saber_ParseAnim(saber->putawayAnim, p);
}
static void Saber_ParseTauntAnim(saberInfo_t* saber, const char** p)
{
    Saber_ParseAnim(saber->tauntAnim, p);
}
static void Saber_ParseBowAnim(saberInfo_t* saber, const char** p)
{
    Saber_ParseAnim(saber->bowAnim, p);
}
static void Saber_ParseMeditateAnim(saberInfo_t* saber, const char** p)
{
    Saber_ParseAnim(saber->meditateAnim, p);
}
static void Saber_ParseFlourishAnim(saberInfo_t* saber, const char** p)
{
    Saber_ParseAnim(saber->flourishAnim, p);
}
static void Saber_ParseGloatAnim(saberInfo_t* saber, const char** p)
{
    Saber_ParseAnim(saber->gloatAnim, p);
}
static void Saber_ParseNoRollStab(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    if (n)
        saber->saberFlags |= saberFlags_t::SFL_NO_ROLL_STAB;
}
static void Saber_ParseNoPullAttack(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    if (n)
        saber->saberFlags |= saberFlags_t::SFL_NO_PULL_ATTACK;
}
static void Saber_ParseNoBackAttack(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    if (n)
        saber->saberFlags |= saberFlags_t::SFL_NO_BACK_ATTACK;
}
static void Saber_ParseNoStabDown(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    if (n)
        saber->saberFlags |= saberFlags_t::SFL_NO_STABDOWN;
}
static void Saber_ParseNoWallRuns(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    if (n)
        saber->saberFlags |= saberFlags_t::SFL_NO_WALL_RUNS;
}
static void Saber_ParseNoWallFlips(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    if (n)
        saber->saberFlags |= saberFlags_t::SFL_NO_WALL_FLIPS;
}
static void Saber_ParseNoWallGrab(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    if (n)
        saber->saberFlags |= saberFlags_t::SFL_NO_WALL_GRAB;
}
static void Saber_ParseNoRolls(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    if (n)
        saber->saberFlags |= saberFlags_t::SFL_NO_ROLLS;
}
static void Saber_ParseNoFlips(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    if (n)
        saber->saberFlags |= saberFlags_t::SFL_NO_FLIPS;
}
static void Saber_ParseNoCartwheels(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    if (n)
        saber->saberFlags |= saberFlags_t::SFL_NO_CARTWHEELS;
}
static void Saber_ParseNoKicks(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    if (n)
        saber->saberFlags |= saberFlags_t::SFL_NO_KICKS;
}
static void Saber_ParseNoMirrorAttacks(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    if (n)
        saber->saberFlags |= saberFlags_t::SFL_NO_MIRROR_ATTACKS;
}
static void Saber_ParseOnInWater(saberInfo_t* saber, const char** p)
{
    SkipRestOfLine(p);
}
static void Saber_ParseNotInMP(saberInfo_t* saber, const char** p)
{
    SkipRestOfLine(p);
}
static void Saber_ParseBladeStyle2Start(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    saber->bladeStyle2Start = n;
}
static void Saber_ParseNoWallMarks(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    if (n)
        saber->saberFlags2 |= saberFlags2_t::SFL2_NO_WALL_MARKS;
}
static void Saber_ParseNoDLight(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    if (n)
        saber->saberFlags2 |= saberFlags2_t::SFL2_NO_DLIGHT;
}
static void Saber_ParseNoBlade(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    if (n)
        saber->saberFlags2 |= saberFlags2_t::SFL2_NO_BLADE;
}
static void Saber_ParseTrailStyle(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    saber->trailStyle = n;
}
static void Saber_ParseG2MarksShader(saberInfo_t* saber, const char** p)
{
    const char* value;
    if (COM_ParseString(p, &value)) {
        SkipRestOfLine(p);
        return;
    }
#ifdef _CGAME
    saber->g2MarksShader = trap->R_RegisterShader(value);
#else
    SkipRestOfLine(p);
#endif
}
static void Saber_ParseG2WeaponMarkShader(saberInfo_t* saber, const char** p)
{
    const char* value;
    if (COM_ParseString(p, &value)) {
        SkipRestOfLine(p);
        return;
    }
#ifdef _CGAME
    saber->g2WeaponMarkShader = trap->R_RegisterShader(value);
#else
    SkipRestOfLine(p);
#endif
}
static void Saber_ParseKnockbackScale(saberInfo_t* saber, const char** p)
{
    float f;
    if (COM_ParseFloat(p, &f)) {
        SkipRestOfLine(p);
        return;
    }
    saber->knockbackScale = f;
}
static void Saber_ParseDamageScale(saberInfo_t* saber, const char** p)
{
    float f;
    if (COM_ParseFloat(p, &f)) {
        SkipRestOfLine(p);
        return;
    }
    saber->damageScale = f;
}
static void Saber_ParseNoDismemberment(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    if (n)
        saber->saberFlags2 |= saberFlags2_t::SFL2_NO_DISMEMBERMENT;
}
static void Saber_ParseNoIdleEffect(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    if (n)
        saber->saberFlags2 |= saberFlags2_t::SFL2_NO_IDLE_EFFECT;
}
static void Saber_ParseAlwaysBlock(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    if (n)
        saber->saberFlags2 |= saberFlags2_t::SFL2_ALWAYS_BLOCK;
}
static void Saber_ParseNoManualDeactivate(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    if (n)
        saber->saberFlags2 |= saberFlags2_t::SFL2_NO_MANUAL_DEACTIVATE;
}
static void Saber_ParseTransitionDamage(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    if (n)
        saber->saberFlags2 |= saberFlags2_t::SFL2_TRANSITION_DAMAGE;
}
static void Saber_ParseSplashRadius(saberInfo_t* saber, const char** p)
{
    float f;
    if (COM_ParseFloat(p, &f)) {
        SkipRestOfLine(p);
        return;
    }
    saber->splashRadius = f;
}
static void Saber_ParseSplashDamage(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    saber->splashDamage = n;
}
static void Saber_ParseSplashKnockback(saberInfo_t* saber, const char** p)
{
    float f;
    if (COM_ParseFloat(p, &f)) {
        SkipRestOfLine(p);
        return;
    }
    saber->splashKnockback = f;
}
static void Saber_ParseHitSound1(saberInfo_t* saber, const char** p)
{
    const char* value;
    if (COM_ParseString(p, &value))
        return;
    saber->hitSound[0] = BG_SoundIndex(value);
}
static void Saber_ParseHitSound2(saberInfo_t* saber, const char** p)
{
    const char* value;
    if (COM_ParseString(p, &value))
        return;
    saber->hitSound[1] = BG_SoundIndex(value);
}
static void Saber_ParseHitSound3(saberInfo_t* saber, const char** p)
{
    const char* value;
    if (COM_ParseString(p, &value))
        return;
    saber->hitSound[2] = BG_SoundIndex(value);
}
static void Saber_ParseBlockSound1(saberInfo_t* saber, const char** p)
{
    const char* value;
    if (COM_ParseString(p, &value))
        return;
    saber->blockSound[0] = BG_SoundIndex(value);
}
static void Saber_ParseBlockSound2(saberInfo_t* saber, const char** p)
{
    const char* value;
    if (COM_ParseString(p, &value))
        return;
    saber->blockSound[1] = BG_SoundIndex(value);
}
static void Saber_ParseBlockSound3(saberInfo_t* saber, const char** p)
{
    const char* value;
    if (COM_ParseString(p, &value))
        return;
    saber->blockSound[2] = BG_SoundIndex(value);
}
static void Saber_ParseBounceSound1(saberInfo_t* saber, const char** p)
{
    const char* value;
    if (COM_ParseString(p, &value))
        return;
    saber->bounceSound[0] = BG_SoundIndex(value);
}
static void Saber_ParseBounceSound2(saberInfo_t* saber, const char** p)
{
    const char* value;
    if (COM_ParseString(p, &value))
        return;
    saber->bounceSound[1] = BG_SoundIndex(value);
}
static void Saber_ParseBounceSound3(saberInfo_t* saber, const char** p)
{
    const char* value;
    if (COM_ParseString(p, &value))
        return;
    saber->bounceSound[2] = BG_SoundIndex(value);
}
static void Saber_ParseBlockEffect(saberInfo_t* saber, const char** p)
{
    const char* value;
    if (COM_ParseString(p, &value))
        return;
#ifdef _CGAME
    saber->blockEffect = trap->FX_RegisterEffect(value);
#else
    SkipRestOfLine(p);
#endif
}
static void Saber_ParseHitPersonEffect(saberInfo_t* saber, const char** p)
{
    const char* value;
    if (COM_ParseString(p, &value))
        return;
#ifdef _CGAME
    saber->hitPersonEffect = trap->FX_RegisterEffect(value);
#else
    SkipRestOfLine(p);
#endif
}
static void Saber_ParseHitOtherEffect(saberInfo_t* saber, const char** p)
{
    const char* value;
    if (COM_ParseString(p, &value))
        return;
#ifdef _CGAME
    saber->hitOtherEffect = trap->FX_RegisterEffect(value);
#else
    SkipRestOfLine(p);
#endif
}
static void Saber_ParseBladeEffect(saberInfo_t* saber, const char** p)
{
    const char* value;
    if (COM_ParseString(p, &value))
        return;
#ifdef _CGAME
    saber->bladeEffect = trap->FX_RegisterEffect(value);
#else
    SkipRestOfLine(p);
#endif
}
static void Saber_ParseNoClashFlare(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    if (n)
        saber->saberFlags2 |= saberFlags2_t::SFL2_NO_CLASH_FLARE;
}
static void Saber_ParseNoWallMarks2(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    if (n)
        saber->saberFlags2 |= saberFlags2_t::SFL2_NO_WALL_MARKS2;
}
static void Saber_ParseNoDLight2(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    if (n)
        saber->saberFlags2 |= saberFlags2_t::SFL2_NO_DLIGHT2;
}
static void Saber_ParseNoBlade2(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    if (n)
        saber->saberFlags2 |= saberFlags2_t::SFL2_NO_BLADE2;
}
static void Saber_ParseTrailStyle2(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    saber->trailStyle2 = n;
}
static void Saber_ParseG2MarksShader2(saberInfo_t* saber, const char** p)
{
    const char* value;
    if (COM_ParseString(p, &value)) {
        SkipRestOfLine(p);
        return;
    }
#ifdef _CGAME
    saber->g2MarksShader2 = trap->R_RegisterShader(value);
#else
    SkipRestOfLine(p);
#endif
}
static void Saber_ParseG2WeaponMarkShader2(saberInfo_t* saber, const char** p)
{
    const char* value;
    if (COM_ParseString(p, &value)) {
        SkipRestOfLine(p);
        return;
    }
#ifdef _CGAME
    saber->g2WeaponMarkShader2 = trap->R_RegisterShader(value);
#else
    SkipRestOfLine(p);
#endif
}
static void Saber_ParseKnockbackScale2(saberInfo_t* saber, const char** p)
{
    float f;
    if (COM_ParseFloat(p, &f)) {
        SkipRestOfLine(p);
        return;
    }
    saber->knockbackScale2 = f;
}
static void Saber_ParseDamageScale2(saberInfo_t* saber, const char** p)
{
    float f;
    if (COM_ParseFloat(p, &f)) {
        SkipRestOfLine(p);
        return;
    }
    saber->damageScale2 = f;
}
static void Saber_ParseNoDismemberment2(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    if (n)
        saber->saberFlags2 |= saberFlags2_t::SFL2_NO_DISMEMBERMENT2;
}
static void Saber_ParseNoIdleEffect2(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    if (n)
        saber->saberFlags2 |= saberFlags2_t::SFL2_NO_IDLE_EFFECT2;
}
static void Saber_ParseAlwaysBlock2(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    if (n)
        saber->saberFlags2 |= saberFlags2_t::SFL2_ALWAYS_BLOCK2;
}
static void Saber_ParseNoManualDeactivate2(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    if (n)
        saber->saberFlags2 |= saberFlags2_t::SFL2_NO_MANUAL_DEACTIVATE2;
}
static void Saber_ParseTransitionDamage2(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    if (n)
        saber->saberFlags2 |= saberFlags2_t::SFL2_TRANSITION_DAMAGE2;
}
static void Saber_ParseSplashRadius2(saberInfo_t* saber, const char** p)
{
    float f;
    if (COM_ParseFloat(p, &f)) {
        SkipRestOfLine(p);
        return;
    }
    saber->splashRadius2 = f;
}
static void Saber_ParseSplashDamage2(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    saber->splashDamage2 = n;
}
static void Saber_ParseSplashKnockback2(saberInfo_t* saber, const char** p)
{
    float f;
    if (COM_ParseFloat(p, &f)) {
        SkipRestOfLine(p);
        return;
    }
    saber->splashKnockback2 = f;
}
static void Saber_ParseHit2Sound1(saberInfo_t* saber, const char** p)
{
    const char* value;
    if (COM_ParseString(p, &value))
        return;
    saber->hit2Sound[0] = BG_SoundIndex(value);
}
static void Saber_ParseHit2Sound2(saberInfo_t* saber, const char** p)
{
    const char* value;
    if (COM_ParseString(p, &value))
        return;
    saber->hit2Sound[1] = BG_SoundIndex(value);
}
static void Saber_ParseHit2Sound3(saberInfo_t* saber, const char** p)
{
    const char* value;
    if (COM_ParseString(p, &value))
        return;
    saber->hit2Sound[2] = BG_SoundIndex(value);
}
static void Saber_ParseBlock2Sound1(saberInfo_t* saber, const char** p)
{
    const char* value;
    if (COM_ParseString(p, &value))
        return;
    saber->block2Sound[0] = BG_SoundIndex(value);
}
static void Saber_ParseBlock2Sound2(saberInfo_t* saber, const char** p)
{
    const char* value;
    if (COM_ParseString(p, &value))
        return;
    saber->block2Sound[1] = BG_SoundIndex(value);
}
static void Saber_ParseBlock2Sound3(saberInfo_t* saber, const char** p)
{
    const char* value;
    if (COM_ParseString(p, &value))
        return;
    saber->block2Sound[2] = BG_SoundIndex(value);
}
static void Saber_ParseBounce2Sound1(saberInfo_t* saber, const char** p)
{
    const char* value;
    if (COM_ParseString(p, &value))
        return;
    saber->bounce2Sound[0] = BG_SoundIndex(value);
}
static void Saber_ParseBounce2Sound2(saberInfo_t* saber, const char** p)
{
    const char* value;
    if (COM_ParseString(p, &value))
        return;
    saber->bounce2Sound[1] = BG_SoundIndex(value);
}
static void Saber_ParseBounce2Sound3(saberInfo_t* saber, const char** p)
{
    const char* value;
    if (COM_ParseString(p, &value))
        return;
    saber->bounce2Sound[2] = BG_SoundIndex(value);
}
static void Saber_ParseBlockEffect2(saberInfo_t* saber, const char** p)
{
    const char* value;
    if (COM_ParseString(p, &value))
        return;
#ifdef _CGAME
    saber->blockEffect2 = trap->FX_RegisterEffect(value);
#else
    SkipRestOfLine(p);
#endif
}
static void Saber_ParseHitPersonEffect2(saberInfo_t* saber, const char** p)
{
    const char* value;
    if (COM_ParseString(p, &value))
        return;
#ifdef _CGAME
    saber->hitPersonEffect2 = trap->FX_RegisterEffect(value);
#else
    SkipRestOfLine(p);
#endif
}
static void Saber_ParseHitOtherEffect2(saberInfo_t* saber, const char** p)
{
    const char* value;
    if (COM_ParseString(p, &value))
        return;
#ifdef _CGAME
    saber->hitOtherEffect2 = trap->FX_RegisterEffect(value);
#else
    SkipRestOfLine(p);
#endif
}
static void Saber_ParseBladeEffect2(saberInfo_t* saber, const char** p)
{
    const char* value;
    if (COM_ParseString(p, &value))
        return;
#ifdef _CGAME
    saber->bladeEffect2 = trap->FX_RegisterEffect(value);
#else
    SkipRestOfLine(p);
#endif
}
static void Saber_ParseNoClashFlare2(saberInfo_t* saber, const char** p)
{
    int n;
    if (COM_ParseInt(p, &n)) {
        SkipRestOfLine(p);
        return;
    }
    if (n)
        saber->saberFlags2 |= saberFlags2_t::SFL2_NO_CLASH_FLARE2;
}

/*
===============
Keyword Hash
===============
*/

constexpr int KEYWORDHASH_SIZE = 512;

// internal to this file: cgame also links ui_shared.cpp, which defines another keywordHash_s
namespace {
typedef struct keywordHash_s {
    const char* keyword;
    void (*func)(saberInfo_t* saber, const char** p);

    struct keywordHash_s* next;
} keywordHash_t;
} // namespace

static int KeywordHash_Key(const char* keyword)
{
    int hash, i;

    hash = 0;
    for (i = 0; keyword[i]; i++) {
        if (keyword[i] >= 'A' && keyword[i] <= 'Z')
            hash += (keyword[i] + ('a' - 'A')) * (119 + i);
        else
            hash += keyword[i] * (119 + i);
    }

    hash = (hash ^ (hash >> 10) ^ (hash >> 20)) & (KEYWORDHASH_SIZE - 1);
    return hash;
}

static void KeywordHash_Add(keywordHash_t* table[], keywordHash_t* key)
{
    int hash = KeywordHash_Key(key->keyword);

    key->next = table[hash];
    table[hash] = key;
}

static keywordHash_t* KeywordHash_Find(keywordHash_t* table[], const char* keyword)
{
    keywordHash_t* key;
    int hash = KeywordHash_Key(keyword);

    for (key = table[hash]; key; key = key->next) {
        if (!Q_stricmp(key->keyword, keyword))
            return key;
    }

    return nullptr;
}

static keywordHash_t saberParseKeywords[] = {{"name", Saber_ParseName, nullptr},
                                             {"saberType", Saber_ParseSaberType, nullptr},
                                             {"saberModel", Saber_ParseSaberModel, nullptr},
                                             {"customSkin", Saber_ParseCustomSkin, nullptr},
                                             {"soundOn", Saber_ParseSoundOn, nullptr},
                                             {"soundLoop", Saber_ParseSoundLoop, nullptr},
                                             {"soundOff", Saber_ParseSoundOff, nullptr},
                                             {"numBlades", Saber_ParseNumBlades, nullptr},
                                             {"saberColor", Saber_ParseSaberColor, nullptr},
                                             {"saberColor2", Saber_ParseSaberColor2, nullptr},
                                             {"saberColor3", Saber_ParseSaberColor3, nullptr},
                                             {"saberColor4", Saber_ParseSaberColor4, nullptr},
                                             {"saberColor5", Saber_ParseSaberColor5, nullptr},
                                             {"saberColor6", Saber_ParseSaberColor6, nullptr},
                                             {"saberColor7", Saber_ParseSaberColor7, nullptr},
                                             {"saberLength", Saber_ParseSaberLength, nullptr},
                                             {"saberLength2", Saber_ParseSaberLength2, nullptr},
                                             {"saberLength3", Saber_ParseSaberLength3, nullptr},
                                             {"saberLength4", Saber_ParseSaberLength4, nullptr},
                                             {"saberLength5", Saber_ParseSaberLength5, nullptr},
                                             {"saberLength6", Saber_ParseSaberLength6, nullptr},
                                             {"saberLength7", Saber_ParseSaberLength7, nullptr},
                                             {"saberRadius", Saber_ParseSaberRadius, nullptr},
                                             {"saberRadius2", Saber_ParseSaberRadius2, nullptr},
                                             {"saberRadius3", Saber_ParseSaberRadius3, nullptr},
                                             {"saberRadius4", Saber_ParseSaberRadius4, nullptr},
                                             {"saberRadius5", Saber_ParseSaberRadius5, nullptr},
                                             {"saberRadius6", Saber_ParseSaberRadius6, nullptr},
                                             {"saberRadius7", Saber_ParseSaberRadius7, nullptr},
                                             {"saberStyle", Saber_ParseSaberStyle, nullptr},
                                             {"saberStyleLearned", Saber_ParseSaberStyleLearned, nullptr},
                                             {"saberStyleForbidden", Saber_ParseSaberStyleForbidden, nullptr},
                                             {"maxChain", Saber_ParseMaxChain, nullptr},
                                             {"lockable", Saber_ParseLockable, nullptr},
                                             {"throwable", Saber_ParseThrowable, nullptr},
                                             {"disarmable", Saber_ParseDisarmable, nullptr},
                                             {"blocking", Saber_ParseBlocking, nullptr},
                                             {"twoHanded", Saber_ParseTwoHanded, nullptr},
                                             {"forceRestrict", Saber_ParseForceRestrict, nullptr},
                                             {"lockBonus", Saber_ParseLockBonus, nullptr},
                                             {"parryBonus", Saber_ParseParryBonus, nullptr},
                                             {"breakParryBonus", Saber_ParseBreakParryBonus, nullptr},
                                             {"breakParryBonus2", Saber_ParseBreakParryBonus2, nullptr},
                                             {"disarmBonus", Saber_ParseDisarmBonus, nullptr},
                                             {"disarmBonus2", Saber_ParseDisarmBonus2, nullptr},
                                             {"singleBladeStyle", Saber_ParseSingleBladeStyle, nullptr},
                                             {"singleBladeThrowable", Saber_ParseSingleBladeThrowable, nullptr},
                                             {"brokenSaber1", Saber_ParseBrokenSaber1, nullptr},
                                             {"brokenSaber2", Saber_ParseBrokenSaber2, nullptr},
                                             {"returnDamage", Saber_ParseReturnDamage, nullptr},
                                             {"spinSound", Saber_ParseSpinSound, nullptr},
                                             {"swingSound1", Saber_ParseSwingSound1, nullptr},
                                             {"swingSound2", Saber_ParseSwingSound2, nullptr},
                                             {"swingSound3", Saber_ParseSwingSound3, nullptr},
                                             {"moveSpeedScale", Saber_ParseMoveSpeedScale, nullptr},
                                             {"animSpeedScale", Saber_ParseAnimSpeedScale, nullptr},
                                             {"bounceOnWalls", Saber_ParseBounceOnWalls, nullptr},
                                             {"boltToWrist", Saber_ParseBoltToWrist, nullptr},
                                             {"kataMove", Saber_ParseKataMove, nullptr},
                                             {"lungeAtkMove", Saber_ParseLungeAtkMove, nullptr},
                                             {"jumpAtkUpMove", Saber_ParseJumpAtkUpMove, nullptr},
                                             {"jumpAtkFwdMove", Saber_ParseJumpAtkFwdMove, nullptr},
                                             {"jumpAtkBackMove", Saber_ParseJumpAtkBackMove, nullptr},
                                             {"jumpAtkRightMove", Saber_ParseJumpAtkRightMove, nullptr},
                                             {"jumpAtkLeftMove", Saber_ParseJumpAtkLeftMove, nullptr},
                                             {"readyAnim", Saber_ParseReadyAnim, nullptr},
                                             {"drawAnim", Saber_ParseDrawAnim, nullptr},
                                             {"putawayAnim", Saber_ParsePutawayAnim, nullptr},
                                             {"tauntAnim", Saber_ParseTauntAnim, nullptr},
                                             {"bowAnim", Saber_ParseBowAnim, nullptr},
                                             {"meditateAnim", Saber_ParseMeditateAnim, nullptr},
                                             {"flourishAnim", Saber_ParseFlourishAnim, nullptr},
                                             {"gloatAnim", Saber_ParseGloatAnim, nullptr},
                                             {"noRollStab", Saber_ParseNoRollStab, nullptr},
                                             {"noPullAttack", Saber_ParseNoPullAttack, nullptr},
                                             {"noBackAttack", Saber_ParseNoBackAttack, nullptr},
                                             {"noStabDown", Saber_ParseNoStabDown, nullptr},
                                             {"noWallRuns", Saber_ParseNoWallRuns, nullptr},
                                             {"noWallFlips", Saber_ParseNoWallFlips, nullptr},
                                             {"noWallGrab", Saber_ParseNoWallGrab, nullptr},
                                             {"noRolls", Saber_ParseNoRolls, nullptr},
                                             {"noFlips", Saber_ParseNoFlips, nullptr},
                                             {"noCartwheels", Saber_ParseNoCartwheels, nullptr},
                                             {"noKicks", Saber_ParseNoKicks, nullptr},
                                             {"noMirrorAttacks", Saber_ParseNoMirrorAttacks, nullptr},
                                             {"onInWater", Saber_ParseOnInWater, nullptr},
                                             {"notInMP", Saber_ParseNotInMP, nullptr},
                                             {"bladeStyle2Start", Saber_ParseBladeStyle2Start, nullptr},
                                             {"noWallMarks", Saber_ParseNoWallMarks, nullptr},
                                             {"noWallMarks2", Saber_ParseNoWallMarks2, nullptr},
                                             {"noDlight", Saber_ParseNoDLight, nullptr},
                                             {"noDlight2", Saber_ParseNoDLight2, nullptr},
                                             {"noBlade", Saber_ParseNoBlade, nullptr},
                                             {"noBlade2", Saber_ParseNoBlade2, nullptr},
                                             {"trailStyle", Saber_ParseTrailStyle, nullptr},
                                             {"trailStyle2", Saber_ParseTrailStyle2, nullptr},
                                             {"g2MarksShader", Saber_ParseG2MarksShader, nullptr},
                                             {"g2MarksShader2", Saber_ParseG2MarksShader2, nullptr},
                                             {"g2WeaponMarkShader", Saber_ParseG2WeaponMarkShader, nullptr},
                                             {"g2WeaponMarkShader2", Saber_ParseG2WeaponMarkShader2, nullptr},
                                             {"knockbackScale", Saber_ParseKnockbackScale, nullptr},
                                             {"knockbackScale2", Saber_ParseKnockbackScale2, nullptr},
                                             {"damageScale", Saber_ParseDamageScale, nullptr},
                                             {"damageScale2", Saber_ParseDamageScale2, nullptr},
                                             {"noDismemberment", Saber_ParseNoDismemberment, nullptr},
                                             {"noDismemberment2", Saber_ParseNoDismemberment2, nullptr},
                                             {"noIdleEffect", Saber_ParseNoIdleEffect, nullptr},
                                             {"noIdleEffect2", Saber_ParseNoIdleEffect2, nullptr},
                                             {"alwaysBlock", Saber_ParseAlwaysBlock, nullptr},
                                             {"alwaysBlock2", Saber_ParseAlwaysBlock2, nullptr},
                                             {"noManualDeactivate", Saber_ParseNoManualDeactivate, nullptr},
                                             {"noManualDeactivate2", Saber_ParseNoManualDeactivate2, nullptr},
                                             {"transitionDamage", Saber_ParseTransitionDamage, nullptr},
                                             {"transitionDamage2", Saber_ParseTransitionDamage2, nullptr},
                                             {"splashRadius", Saber_ParseSplashRadius, nullptr},
                                             {"splashRadius2", Saber_ParseSplashRadius2, nullptr},
                                             {"splashDamage", Saber_ParseSplashDamage, nullptr},
                                             {"splashDamage2", Saber_ParseSplashDamage2, nullptr},
                                             {"splashKnockback", Saber_ParseSplashKnockback, nullptr},
                                             {"splashKnockback2", Saber_ParseSplashKnockback2, nullptr},
                                             {"hitSound1", Saber_ParseHitSound1, nullptr},
                                             {"hit2Sound1", Saber_ParseHit2Sound1, nullptr},
                                             {"hitSound2", Saber_ParseHitSound2, nullptr},
                                             {"hit2Sound2", Saber_ParseHit2Sound2, nullptr},
                                             {"hitSound3", Saber_ParseHitSound3, nullptr},
                                             {"hit2Sound3", Saber_ParseHit2Sound3, nullptr},
                                             {"blockSound1", Saber_ParseBlockSound1, nullptr},
                                             {"block2Sound1", Saber_ParseBlock2Sound1, nullptr},
                                             {"blockSound2", Saber_ParseBlockSound2, nullptr},
                                             {"block2Sound2", Saber_ParseBlock2Sound2, nullptr},
                                             {"blockSound3", Saber_ParseBlockSound3, nullptr},
                                             {"block2Sound3", Saber_ParseBlock2Sound3, nullptr},
                                             {"bounceSound1", Saber_ParseBounceSound1, nullptr},
                                             {"bounce2Sound1", Saber_ParseBounce2Sound1, nullptr},
                                             {"bounceSound2", Saber_ParseBounceSound2, nullptr},
                                             {"bounce2Sound2", Saber_ParseBounce2Sound2, nullptr},
                                             {"bounceSound3", Saber_ParseBounceSound3, nullptr},
                                             {"bounce2Sound3", Saber_ParseBounce2Sound3, nullptr},
                                             {"blockEffect", Saber_ParseBlockEffect, nullptr},
                                             {"blockEffect2", Saber_ParseBlockEffect2, nullptr},
                                             {"hitPersonEffect", Saber_ParseHitPersonEffect, nullptr},
                                             {"hitPersonEffect2", Saber_ParseHitPersonEffect2, nullptr},
                                             {"hitOtherEffect", Saber_ParseHitOtherEffect, nullptr},
                                             {"hitOtherEffect2", Saber_ParseHitOtherEffect2, nullptr},
                                             {"bladeEffect", Saber_ParseBladeEffect, nullptr},
                                             {"bladeEffect2", Saber_ParseBladeEffect2, nullptr},
                                             {"noClashFlare", Saber_ParseNoClashFlare, nullptr},
                                             {"noClashFlare2", Saber_ParseNoClashFlare2, nullptr},
                                             {nullptr, nullptr, nullptr}};
static keywordHash_t* saberParseKeywordHash[KEYWORDHASH_SIZE];
static bool hashSetup = false;

static void WP_SaberSetupKeywordHash(void)
{
    int i;

    memset(saberParseKeywordHash, 0, sizeof(saberParseKeywordHash));
    for (i = 0; saberParseKeywords[i].keyword; i++)
        KeywordHash_Add(saberParseKeywordHash, &saberParseKeywords[i]);

    hashSetup = true;
}

bool WP_SaberParseParms(const char* saberName, saberInfo_t* saber)
{
    const char *token, *p;
    char useSaber[SABER_NAME_LENGTH];
    bool triedDefault = false;
    keywordHash_t* key;

    // make sure the hash table has been setup
    if (!hashSetup)
        WP_SaberSetupKeywordHash();

    if (!saber)
        return false;

    // Set defaults so that, if it fails, there's at least something there
    WP_SaberSetDefaults(saber);

    if (!VALIDSTRING(saberName)) {
        Q_strncpyz(useSaber, DEFAULT_SABER, sizeof(useSaber));
        triedDefault = true;
    }
    else
        Q_strncpyz(useSaber, saberName, sizeof(useSaber));

    // try to parse it out
    p = saberParms;
    COM_BeginParseSession("saberinfo");

    // look for the right saber
    while (p) {
        token = COM_ParseExt(&p, true);
        if (!token[0]) {
            if (!triedDefault) {
                // fall back to default and restart, should always be there
                p = saberParms;
                COM_BeginParseSession("saberinfo");
                Q_strncpyz(useSaber, DEFAULT_SABER, sizeof(useSaber));
                triedDefault = true;
            }
            else
                return false;
        }

        if (!Q_stricmp(token, useSaber))
            break;

        SkipBracedSection(&p, 0);
    }

    // even the default saber isn't found?
    if (!p)
        return false;

    // got the name we're using for sure
    Q_strncpyz(saber->name, useSaber, sizeof(saber->name));

    if (BG_ParseLiteral(&p, "{"))
        return false;

    // parse the saber info block
    while (1) {
        token = COM_ParseExt(&p, true);
        if (!token[0]) {
            Q_PrintlnError("unexpected EOF while parsing '{}' (WP_SaberParseParms)", useSaber);
            return false;
        }

        if (!Q_stricmp(token, "}"))
            break;

        key = KeywordHash_Find(saberParseKeywordHash, token);
        if (key) {
            key->func(saber, &p);
            continue;
        }

        Q_PrintlnWarning("unknown keyword '{}' while parsing saber '{}'", token, useSaber);
        SkipRestOfLine(&p);
    }

    // FIXME: precache the saberModel(s)?

    return true;
}

bool WP_SaberParseParm(const char* saberName, const char* parmname, char* saberData)
{
    const char* token;
    const char* value;
    const char* p;

    if (!saberName || !saberName[0]) {
        return false;
    }

    // try to parse it out
    p = saberParms;
    COM_BeginParseSession("saberinfo");

    // look for the right saber
    while (p) {
        token = COM_ParseExt(&p, true);
        if (token[0] == 0) {
            return false;
        }

        if (!Q_stricmp(token, saberName)) {
            break;
        }

        SkipBracedSection(&p, 0);
    }
    if (!p) {
        return false;
    }

    if (BG_ParseLiteral(&p, "{")) {
        return false;
    }

    // parse the saber info block
    while (1) {
        token = COM_ParseExt(&p, true);
        if (!token[0]) {
            Q_PrintlnError("unexpected EOF while parsing '{}'", saberName);
            return false;
        }

        if (!Q_stricmp(token, "}")) {
            break;
        }

        if (!Q_stricmp(token, parmname)) {
            if (COM_ParseString(&p, &value)) {
                continue;
            }
            strcpy(saberData, value);
            return true;
        }

        SkipRestOfLine(&p);
        continue;
    }

    return false;
}

bool WP_SaberValidForPlayerInMP(const char* saberName)
{
    char allowed[8] = {0};
    if (!WP_SaberParseParm(saberName, "notInMP", allowed)) { // not defined, default is yes
        return true;
    }
    if (!allowed[0]) { // not defined, default is yes
        return true;
    }
    else { // return value
        return ((atoi(allowed) == 0));
    }
}

void WP_RemoveSaber(saberInfo_t* sabers, int saberNum)
{
    if (!sabers) {
        return;
    }
    // reset everything for this saber just in case
    WP_SaberSetDefaults(&sabers[saberNum]);

    strcpy(sabers[saberNum].name, "none");
    sabers[saberNum].model[0] = 0;
    // no saber, no sound: the defaults' would be played as a second saber's when the first turns on
    sabers[saberNum].soundOn = 0;
    sabers[saberNum].soundLoop = 0;
    sabers[saberNum].soundOff = 0;

    // ent->client->ps.dualSabers = false;
    BG_SI_Deactivate(&sabers[saberNum]);
    BG_SI_SetLength(&sabers[saberNum], 0.0f);
    //	if ( ent->weaponModel[saberNum] > 0 )
    //	{
    //		trap->G2API_RemoveGhoul2Model( ent->ghoul2, ent->weaponModel[saberNum] );
    //		ent->weaponModel[saberNum] = -1;
    //	}
    //	if ( saberNum == 1 )
    //	{
    //		ent->client->ps.dualSabers = false;
    //	}
}

void WP_SetSaber(int entNum, saberInfo_t* sabers, int saberNum, const char* saberName)
{
    if (!sabers) {
        return;
    }
    if (Q_stricmp("none", saberName) == 0 || Q_stricmp("remove", saberName) == 0) {
        if (saberNum != 0) { // can't remove saber 0 ever
            WP_RemoveSaber(sabers, saberNum);
        }
        return;
    }

    if (entNum < MAX_CLIENTS && !WP_SaberValidForPlayerInMP(saberName)) {
        WP_SaberParseParms(DEFAULT_SABER, &sabers[saberNum]); // get saber info
    }
    else {
        WP_SaberParseParms(saberName, &sabers[saberNum]); // get saber info
    }
    if (Any(sabers[1].saberFlags & saberFlags_t::SFL_TWO_HANDED)) { // not allowed to use a 2-handed saber as second saber
        WP_RemoveSaber(sabers, 1);
        return;
    }
    else if (Any(sabers[0].saberFlags & saberFlags_t::SFL_TWO_HANDED) &&
             sabers[1].model[0]) { // you can't use a two-handed saber with a second saber, so remove saber 2
        WP_RemoveSaber(sabers, 1);
        return;
    }
}

void WP_SaberSetColor(saberInfo_t* sabers, int saberNum, int bladeNum, char* colorName)
{
    if (!sabers) {
        return;
    }
    sabers[saberNum].blade[bladeNum].color = TranslateSaberColor(colorName);
}

static char bgSaberParseTBuffer[MAX_SABER_DATA_SIZE];

void WP_SaberLoadParms(void)
{
    int len, totallen, saberExtFNLen, fileCnt, i;
    char *holdChar, *marker;
    char saberExtensionListBuf[2048]; //	The list of file names read in
    fileHandle_t f;

    len = 0;

    // remember where to store the next one
    totallen = len;
    marker = saberParms + totallen;
    *marker = 0;

    // now load in the extra .sab extensions
    fileCnt = trap->FS_GetFileList("ext_data/sabers", ".sab", saberExtensionListBuf, sizeof(saberExtensionListBuf));

    holdChar = saberExtensionListBuf;
    for (i = 0; i < fileCnt; i++, holdChar += saberExtFNLen + 1) {
        saberExtFNLen = strlen(holdChar);

        len = trap->FS_Open(Q_Format("ext_data/sabers/{}", holdChar).c_str(), &f, fsMode_t::FS_READ);

        if (!f) {
            Q_PrintlnError("WP_SaberLoadParms: error reading file: {}", holdChar);
            continue;
        }

        if ((totallen + len + 1) >= MAX_SABER_DATA_SIZE) {
            trap->FS_Close(f);
#ifdef UI_BUILD
            Q_Error(errorParm_t::ERR_FATAL, "WP_SaberLoadParms: Saber extensions (*.sab) are too large!\nRan out of space before reading {}", holdChar);
#else
            Q_Error(errorParm_t::ERR_DROP, "WP_SaberLoadParms: Saber extensions (*.sab) are too large!\nRan out of space before reading {}", holdChar);
#endif
        }

        trap->FS_Read(bgSaberParseTBuffer, len, f);
        bgSaberParseTBuffer[len] = 0;

        len = COM_Compress(bgSaberParseTBuffer);

        Q_strcat(marker, MAX_SABER_DATA_SIZE - totallen, bgSaberParseTBuffer);
        trap->FS_Close(f);

        // get around the stupid problem of not having an endline at the bottom
        // of a sab file -rww
        Q_strcat(marker, MAX_SABER_DATA_SIZE - totallen, "\n");
        len++;

        totallen += len;
        marker = saberParms + totallen;
    }
}

#ifdef UI_BUILD
bool WP_IsSaberTwoHanded(const char* saberName)
{
    int twoHanded;
    char twoHandedString[8] = {0};
    WP_SaberParseParm(saberName, "twoHanded", twoHandedString);
    if (!twoHandedString[0]) { // not defined defaults to "no"
        return false;
    }
    twoHanded = atoi(twoHandedString);
    return ((twoHanded != 0));
}

void WP_SaberGetHiltInfo(const char* singleHilts[MAX_SABER_HILTS], const char* staffHilts[MAX_SABER_HILTS])
{
    int numSingleHilts = 0, numStaffHilts = 0;
    const char* saberName;
    const char* token;
    const char* p;

    // go through all the loaded sabers and put the valid ones in the proper list
    p = saberParms;
    COM_BeginParseSession("saberlist");

    // look for a saber
    while (p) {
        token = COM_ParseExt(&p, true);
        if (token[0] == 0) { // invalid name
            continue;
        }
        saberName = String_Alloc(token);
        // see if there's a "{" on the next line
        SkipRestOfLine(&p);

        if (BG_ParseLiteralSilent(&p, "{")) { // nope, not a name, keep looking
            continue;
        }

        // this is a saber name
        if (!WP_SaberValidForPlayerInMP(saberName)) {
            SkipBracedSection(&p, 0);
            continue;
        }

        if (WP_IsSaberTwoHanded(saberName)) {
            if (numStaffHilts < MAX_SABER_HILTS - 1) //-1 because we have to null-terminate the list
            {
                staffHilts[numStaffHilts++] = saberName;
            }
            else {
                Q_PrintlnWarning("too many two-handed sabers, ignoring saber '{}'", saberName);
            }
        }
        else {
            if (numSingleHilts < MAX_SABER_HILTS - 1) //-1 because we have to null-terminate the list
            {
                singleHilts[numSingleHilts++] = saberName;
            }
            else {
                Q_PrintlnWarning("too many one-handed sabers, ignoring saber '{}'", saberName);
            }
        }
        // skip the whole braced section and move on to the next entry
        SkipBracedSection(&p, 0);
    }
    // null terminate the list so the UI code knows where to stop listing them
    singleHilts[numSingleHilts] = nullptr;
    staffHilts[numStaffHilts] = nullptr;
}
#endif

/*
rww -
The following were struct functions in SP. Of course
we can't have that in this codebase so I'm having to
externalize them. Which is why this probably seems
structured a bit oddly. But it's to make porting stuff
easier on myself. SI indicates it was under saberinfo,
and BLADE indicates it was under bladeinfo.
*/

//---------------------------------------
void BG_BLADE_ActivateTrail(bladeInfo_t* blade, float duration)
{
    blade->trail.inAction = true;
    blade->trail.duration = duration;
}

void BG_BLADE_DeactivateTrail(bladeInfo_t* blade, float duration)
{
    blade->trail.inAction = false;
    blade->trail.duration = duration;
}
//---------------------------------------
void BG_SI_Activate(saberInfo_t* saber)
{
    int i;

    for (i = 0; i < saber->numBlades; i++) {
        saber->blade[i].active = true;
    }
}

void BG_SI_Deactivate(saberInfo_t* saber)
{
    int i;

    for (i = 0; i < saber->numBlades; i++) {
        saber->blade[i].active = false;
    }
}

// Description: Activate a specific Blade of this Saber.
// Created: 10/03/02 by Aurelio Reis, Modified: 10/03/02 by Aurelio Reis.
//	[in]		int iBlade		Which Blade to activate.
//	[in]		bool bActive	Whether to activate it (default true), or deactivate it (false).
//	[return]	void
void BG_SI_BladeActivate(saberInfo_t* saber, int iBlade, bool bActive)
{
    // Validate blade ID/Index.
    if (iBlade < 0 || iBlade >= saber->numBlades)
        return;

    saber->blade[iBlade].active = bActive;
}

bool BG_SI_Active(saberInfo_t* saber)
{
    int i;

    for (i = 0; i < saber->numBlades; i++) {
        if (saber->blade[i].active) {
            return true;
        }
    }
    return false;
}

void BG_SI_SetLength(saberInfo_t* saber, float length)
{
    int i;

    for (i = 0; i < saber->numBlades; i++) {
        saber->blade[i].length = length;
    }
}

// not in sp, added it for my own convenience
void BG_SI_SetDesiredLength(saberInfo_t* saber, float len, int bladeNum)
{
    int i, startBlade = 0, maxBlades = saber->numBlades;

    if (bladeNum >= 0 && bladeNum < saber->numBlades) { // doing this on a specific blade
        startBlade = bladeNum;
        maxBlades = bladeNum + 1;
    }
    for (i = startBlade; i < maxBlades; i++) {
        saber->blade[i].desiredLength = len;
    }
}

// also not in sp, added it for my own convenience
void BG_SI_SetLengthGradual(saberInfo_t* saber, int time)
{
    int i;
    float amt, dLen;

    for (i = 0; i < saber->numBlades; i++) {
        dLen = saber->blade[i].desiredLength;

        if (dLen == -1) { // assume we want max blade len
            dLen = saber->blade[i].lengthMax;
        }

        if (saber->blade[i].length == dLen) {
            continue;
        }

        if (saber->blade[i].length == saber->blade[i].lengthMax || saber->blade[i].length == 0) {
            saber->blade[i].extendDebounce = time;
            if (saber->blade[i].length == 0) {
                saber->blade[i].length++;
            }
            else {
                saber->blade[i].length--;
            }
        }

        amt = (time - saber->blade[i].extendDebounce) * 0.01;

        if (amt < 0.2f) {
            amt = 0.2f;
        }

        if (saber->blade[i].length < dLen) {
            saber->blade[i].length += amt;

            if (saber->blade[i].length > dLen) {
                saber->blade[i].length = dLen;
            }
            if (saber->blade[i].length > saber->blade[i].lengthMax) {
                saber->blade[i].length = saber->blade[i].lengthMax;
            }
        }
        else if (saber->blade[i].length > dLen) {
            saber->blade[i].length -= amt;

            if (saber->blade[i].length < dLen) {
                saber->blade[i].length = dLen;
            }
            if (saber->blade[i].length < 0) {
                saber->blade[i].length = 0;
            }
        }
    }
}

float BG_SI_Length(saberInfo_t* saber)
{ // return largest length
    int len1 = 0;
    int i;

    for (i = 0; i < saber->numBlades; i++) {
        if (saber->blade[i].length > len1) {
            len1 = saber->blade[i].length;
        }
    }
    return len1;
}

float BG_SI_LengthMax(saberInfo_t* saber)
{
    int len1 = 0;
    int i;

    for (i = 0; i < saber->numBlades; i++) {
        if (saber->blade[i].lengthMax > len1) {
            len1 = saber->blade[i].lengthMax;
        }
    }
    return len1;
}

void BG_SI_ActivateTrail(saberInfo_t* saber, float duration)
{
    int i;

    for (i = 0; i < saber->numBlades; i++) {
        // saber->blade[i].ActivateTrail( duration );
        BG_BLADE_ActivateTrail(&saber->blade[i], duration);
    }
}

void BG_SI_DeactivateTrail(saberInfo_t* saber, float duration)
{
    int i;

    for (i = 0; i < saber->numBlades; i++) {
        // saber->blade[i].DeactivateTrail( duration );
        BG_BLADE_DeactivateTrail(&saber->blade[i], duration);
    }
}
