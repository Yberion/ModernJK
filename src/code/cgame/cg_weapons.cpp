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

#include "cg_headers.h"

#include "cg_media.h"
#include "FxScheduler.h"
#include <game/wp_saber.h>
#include <game/g_vehicles.h>

#include <game/anims.h>

extern void CG_LightningBolt(centity_t* cent, vec3_t origin);

extern void G_SoundOnEnt(gentity_t* ent, sound::SoundClass soundClass, sound::Slot slot, const char* soundPath);
const char* CG_DisplayBoxedText(int iBoxX, int iBoxY, int iBoxWidth, int iBoxHeight, const char* psText, int iFontHandle, float fScale, const vec4_t v4Color);

/*
=================
CG_RegisterWeapon

The server says this item is used on this level
=================
*/
void CG_RegisterWeapon(weapon_t weaponNum)
{
    weaponInfo_t* weaponInfo;
    gitem_t *item, *ammo;
    char path[MAX_QPATH];
    vec3_t mins, maxs;
    int i;

    weaponInfo = &cg_weapons[weaponNum];

    // error checking
    if (weaponNum == weapon_t::WP_NONE) {
        return;
    }

    if (weaponInfo->registered) {
        return;
    }

    // clear out the memory we use
    memset(weaponInfo, 0, sizeof(*weaponInfo));
    weaponInfo->registered = true;

    // find the weapon in the item list
    for (item = bg_itemlist.data() + 1; item->classname; item++) {
        if (item->giType == itemType_t::IT_WEAPON && GI_Weapon(*item) == weaponNum) {
            weaponInfo->item = item;
            break;
        }
    }
    // if we couldn't find which weapon this is, give us an error
    if (!item->classname) {
        Q_Error(errorParm_t::ERR_DROP, "Couldn't find item for weapon {}\nNeed to update Items.dat!", weaponData[weaponNum].classname);
    }
    CG_RegisterItemVisuals(ITEM_INDEX(item));

    // set up in view weapon model
    weaponInfo->weaponModel = cgi_R_RegisterModel(weaponData[weaponNum].weaponMdl);
    { // in case the weaponmodel isn't _w, precache the _w.glm
        char weaponModel[64];

        Q_strncpyz(weaponModel, weaponData[weaponNum].weaponMdl, sizeof(weaponModel));
        if (char* spot = strstr(weaponModel, ".md3")) {
            *spot = 0;
            spot = strstr(weaponModel, "_w"); // i'm using the in view weapon array instead of scanning the item list, so put the _w back on
            if (!spot) {
                Q_strcat(weaponModel, sizeof(weaponModel), "_w");
            }
            Q_strcat(weaponModel, sizeof(weaponModel), ".glm"); // and change to ghoul2
        }
        gi.G2API_PrecacheGhoul2Model(weaponModel); // correct way is item->world_model
    }

    if (weaponInfo->weaponModel == 0) {
        Q_Error(errorParm_t::ERR_DROP, "Couldn't find weapon model {} for weapon {}", weaponData[weaponNum].weaponMdl, weaponData[weaponNum].classname);
        return;
    }

    // calc midpoint for rotation
    cgi_R_ModelBounds(weaponInfo->weaponModel, mins, maxs);
    for (i = 0; i < 3; i++) {
        weaponInfo->weaponMidpoint[i] = mins[i] + 0.5 * (maxs[i] - mins[i]);
    }

    // setup the shader we will use for the icon
    if (weaponData[weaponNum].weaponIcon[0]) {
        weaponInfo->weaponIcon = cgi_R_RegisterShaderNoMip(weaponData[weaponNum].weaponIcon);
        weaponInfo->weaponIconNoAmmo = cgi_R_RegisterShaderNoMip(Q_Format("{}_na", weaponData[weaponNum].weaponIcon).c_str());
    }

    for (ammo = bg_itemlist.data() + 1; ammo->classname; ammo++) {
        if (ammo->giType == itemType_t::IT_AMMO && GI_Ammo(*ammo) == weaponData[weaponNum].ammoIndex) {
            break;
        }
    }

    if (ammo->classname && ammo->world_model) {
        weaponInfo->ammoModel = cgi_R_RegisterModel(ammo->world_model);
    }

    for (i = 0; i < weaponData[weaponNum].numBarrels; i++) {
        Q_strncpyz(path, weaponData[weaponNum].weaponMdl, sizeof(path));
        COM_StripExtension(path, path, sizeof(path));
        if (i) {
            // char	crap[50];
            // Q_FormatTo(crap, "_barrel{}.md3", i+1);
            // strcat ( path, crap );
            Q_strcat(path, sizeof(path), Q_Format("_barrel{}.md3", i + 1).c_str());
        }
        else
            Q_strcat(path, sizeof(path), "_barrel.md3");
        weaponInfo->barrelModel[i] = cgi_R_RegisterModel(path);
    }

    // set up the world model for the weapon
    weaponInfo->weaponWorldModel = cgi_R_RegisterModel(item->world_model);
    if (!weaponInfo->weaponWorldModel) {
        weaponInfo->weaponWorldModel = weaponInfo->weaponModel;
    }

    // set up the hand that holds the in view weapon - assuming we have one
    Q_strncpyz(path, weaponData[weaponNum].weaponMdl, sizeof(path));
    COM_StripExtension(path, path, sizeof(path));
    Q_strcat(path, sizeof(path), "_hand.md3");
    weaponInfo->handsModel = cgi_R_RegisterModel(path);

    if (!weaponInfo->handsModel) {
        weaponInfo->handsModel = cgi_R_RegisterModel("models/weapons2/briar_pistol/briar_pistol_hand.md3");
    }

    // register the sounds for the weapon
    if (weaponData[weaponNum].firingSnd[0]) {
        weaponInfo->firingSound = gi.sound->Register(weaponData[weaponNum].firingSnd);
    }
    if (weaponData[weaponNum].altFiringSnd[0]) {
        weaponInfo->altFiringSound = gi.sound->Register(weaponData[weaponNum].altFiringSnd);
    }
    if (weaponData[weaponNum].stopSnd[0]) {
        weaponInfo->stopSound = gi.sound->Register(weaponData[weaponNum].stopSnd);
    }
    if (weaponData[weaponNum].chargeSnd[0]) {
        weaponInfo->chargeSound = gi.sound->Register(weaponData[weaponNum].chargeSnd);
    }
    if (weaponData[weaponNum].altChargeSnd[0]) {
        weaponInfo->altChargeSound = gi.sound->Register(weaponData[weaponNum].altChargeSnd);
    }
    if (weaponData[weaponNum].selectSnd[0]) {
        weaponInfo->selectSound = gi.sound->Register(weaponData[weaponNum].selectSnd);
    }

    // give us missile models if we should
    if (weaponData[weaponNum].missileMdl[0]) {
        weaponInfo->missileModel = cgi_R_RegisterModel(weaponData[weaponNum].missileMdl);
    }
    if (weaponData[weaponNum].alt_missileMdl[0]) {
        weaponInfo->alt_missileModel = cgi_R_RegisterModel(weaponData[weaponNum].alt_missileMdl);
    }
    if (weaponData[weaponNum].missileSound[0]) {
        weaponInfo->missileSound = gi.sound->Register(weaponData[weaponNum].missileSound);
    }
    if (weaponData[weaponNum].alt_missileSound[0]) {
        weaponInfo->alt_missileSound = gi.sound->Register(weaponData[weaponNum].alt_missileSound);
    }
    if (weaponData[weaponNum].missileHitSound[0]) {
        weaponInfo->missileHitSound = gi.sound->Register(weaponData[weaponNum].missileHitSound);
    }
    if (weaponData[weaponNum].altmissileHitSound[0]) {
        weaponInfo->altmissileHitSound = gi.sound->Register(weaponData[weaponNum].altmissileHitSound);
    }
    if (weaponData[weaponNum].mMuzzleEffect[0]) {
        weaponData[weaponNum].mMuzzleEffectID = theFxScheduler.RegisterEffect(weaponData[weaponNum].mMuzzleEffect);
    }
    if (weaponData[weaponNum].mAltMuzzleEffect[0]) {
        weaponData[weaponNum].mAltMuzzleEffectID = theFxScheduler.RegisterEffect(weaponData[weaponNum].mAltMuzzleEffect);
    }

    // fixme: don't really need to copy these, should just use directly
    //  give ourselves the functions if we can
    if (weaponData[weaponNum].func) {
        weaponInfo->missileTrailFunc = (void (*)(struct centity_s*, const struct weaponInfo_s*))weaponData[weaponNum].func;
    }
    if (weaponData[weaponNum].altfunc) {
        weaponInfo->alt_missileTrailFunc = (void (*)(struct centity_s*, const struct weaponInfo_s*))weaponData[weaponNum].altfunc;
    }

    switch (weaponNum) // extra client only stuff
    {
    case weapon_t::WP_SABER:
        // saber/force FX
        theFxScheduler.RegisterEffect("sparks/spark_nosnd"); // was "sparks/spark"
        theFxScheduler.RegisterEffect("sparks/blood_sparks2");
        theFxScheduler.RegisterEffect("force/force_touch");
        theFxScheduler.RegisterEffect("saber/saber_block");
        theFxScheduler.RegisterEffect("saber/saber_cut");
        // theFxScheduler.RegisterEffect( "saber/limb_bolton" );
        theFxScheduler.RegisterEffect("saber/fizz");
        theFxScheduler.RegisterEffect("saber/boil");
        // theFxScheduler.RegisterEffect( "saber/fire" );//was "sparks/spark"

        cgs.effects.forceHeal = theFxScheduler.RegisterEffect("force/heal");
        // cgs.effects.forceInvincibility	= theFxScheduler.RegisterEffect( "force/invin" );
        cgs.effects.forceConfusion = theFxScheduler.RegisterEffect("force/confusion");
        cgs.effects.forceLightning = theFxScheduler.RegisterEffect("force/lightning");
        cgs.effects.forceLightningWide = theFxScheduler.RegisterEffect("force/lightningwide");
        // new Jedi Academy force power effects
        cgs.effects.forceDrain = theFxScheduler.RegisterEffect("mp/drain");
        cgs.effects.forceDrainWide = theFxScheduler.RegisterEffect("mp/drainwide");
        // cgs.effects.forceDrained	= theFxScheduler.RegisterEffect( "mp/drainhit");

        // saber sounds
        // gi.sound->Register( "sound/weapons/saber/saberon.wav" );
        // gi.sound->Register( "sound/weapons/saber/enemy_saber_on.wav" );
        gi.sound->Register("sound/weapons/saber/saberonquick.wav");
        // gi.sound->Register( "sound/weapons/saber/saberoff.wav" );
        // gi.sound->Register( "sound/weapons/saber/enemy_saber_off.wav" );
        gi.sound->Register("sound/weapons/saber/saberspinoff.wav");
        gi.sound->Register("sound/weapons/saber/saberoffquick.wav");
        for (i = 1; i < 4; i++) {
            gi.sound->Register(Q_Format("sound/weapons/saber/saberbounce{}.wav", i).c_str());
        }
        for (i = 1; i < 4; i++) {
            gi.sound->Register(Q_Format("sound/weapons/saber/saberhit{}.wav", i).c_str());
        }
        for (i = 1; i < 4; i++) {
            gi.sound->Register(Q_Format("sound/weapons/saber/saberhitwall{}.wav", i).c_str());
        }
        for (i = 1; i < 10; i++) {
            gi.sound->Register(Q_Format("sound/weapons/saber/saberblock{}.wav", i).c_str());
        }
        /*
        for ( i = 1; i < 6; i++ )
        {
            gi.sound->Register( Q_Format("sound/weapons/saber/saberhum{}.wav", i).c_str() );
        }
        */
        for (i = 1; i < 10; i++) {
            gi.sound->Register(Q_Format("sound/weapons/saber/saberhup{}.wav", i).c_str());
        }
        for (i = 1; i < 4; i++) {
            gi.sound->Register(Q_Format("sound/weapons/saber/saberspin{}.wav", i).c_str());
        }
        gi.sound->Register("sound/weapons/saber/saber_catch.wav");
        for (i = 1; i < 4; i++) {
            gi.sound->Register(Q_Format("sound/weapons/saber/bounce{}.wav", i).c_str());
        }
        gi.sound->Register("sound/weapons/saber/hitwater.wav");
        gi.sound->Register("sound/weapons/saber/boiling.wav");
        for (i = 1; i < 4; i++) {
            gi.sound->Register(Q_Format("sound/weapons/saber/rainfizz{}.wav", i).c_str());
        }
        gi.sound->Register("sound/movers/objects/saber_slam");

        // force sounds
        gi.sound->Register("sound/weapons/force/heal.mp3");
        gi.sound->Register("sound/weapons/force/speed.mp3");
        gi.sound->Register("sound/weapons/force/speedloop.mp3");
        for (i = 1; i < 5; i++) {
            gi.sound->Register(Q_Format("sound/weapons/force/heal{}_m.mp3", i).c_str());
            gi.sound->Register(Q_Format("sound/weapons/force/heal{}_f.mp3", i).c_str());
        }
        gi.sound->Register("sound/weapons/force/lightning.wav");
        gi.sound->Register("sound/weapons/force/lightning2.wav");
        for (i = 1; i < 4; i++) {
            gi.sound->Register(Q_Format("sound/weapons/force/lightninghit{}.wav", i).c_str());
        }
        gi.sound->Register("sound/weapons/force/push.wav");
        gi.sound->Register("sound/weapons/force/pull.wav");
        gi.sound->Register("sound/weapons/force/jump.wav");
        gi.sound->Register("sound/weapons/force/jumpbuild.wav");
        gi.sound->Register("sound/weapons/force/grip.mp3");
        // new Jedi Academy force sounds
        gi.sound->Register("sound/weapons/force/absorb.mp3");
        gi.sound->Register("sound/weapons/force/absorbhit.mp3");
        gi.sound->Register("sound/weapons/force/absorbloop.mp3");
        gi.sound->Register("sound/weapons/force/protect.mp3");
        gi.sound->Register("sound/weapons/force/protecthit.mp3");
        gi.sound->Register("sound/weapons/force/protectloop.mp3");
        gi.sound->Register("sound/weapons/force/rage.mp3");
        gi.sound->Register("sound/weapons/force/ragehit.mp3");
        gi.sound->Register("sound/weapons/force/rageloop.mp3");
        gi.sound->Register("sound/weapons/force/see.mp3");
        gi.sound->Register("sound/weapons/force/seeloop.mp3");
        gi.sound->Register("sound/weapons/force/drain.mp3");
        gi.sound->Register("sound/weapons/force/drained.mp3");
        // force graphics
        cgs.media.playerShieldDamage = cgi_R_RegisterShader("gfx/misc/personalshield");
        // cgs.media.forceSightBubble = cgi_R_RegisterShader("gfx/misc/sightbubble");
        // cgs.media.forceShell = cgi_R_RegisterShader("powerups/forceshell");
        cgs.media.forceShell = cgi_R_RegisterShader("gfx/misc/forceprotect");
        cgs.media.sightShell = cgi_R_RegisterShader("powerups/sightshell");
        cgi_R_RegisterShader("gfx/2d/jsense");
        // force effects - FIXME: only if someone has these powers?
        theFxScheduler.RegisterEffect("force/rage2");
        // theFxScheduler.RegisterEffect( "force/heal_joint" );
        theFxScheduler.RegisterEffect("force/heal2");
        theFxScheduler.RegisterEffect("force/drain_hand");

        // saber graphics
        cgs.media.saberBlurShader = cgi_R_RegisterShader("gfx/effects/sabers/saberBlur");
        cgs.media.swordTrailShader = cgi_R_RegisterShader("gfx/effects/sabers/swordTrail");
        cgs.media.yellowDroppedSaberShader = cgi_R_RegisterShader("gfx/effects/yellow_glow");
        cgi_R_RegisterShader("gfx/effects/saberDamageGlow");
        cgi_R_RegisterShader("gfx/effects/solidWhite_cull");
        cgi_R_RegisterShader("gfx/effects/forcePush");
        cgi_R_RegisterShader("gfx/effects/saberFlare");
        cgs.media.redSaberGlowShader = cgi_R_RegisterShader("gfx/effects/sabers/red_glow");
        cgs.media.redSaberCoreShader = cgi_R_RegisterShader("gfx/effects/sabers/red_line");
        cgs.media.orangeSaberGlowShader = cgi_R_RegisterShader("gfx/effects/sabers/orange_glow");
        cgs.media.orangeSaberCoreShader = cgi_R_RegisterShader("gfx/effects/sabers/orange_line");
        cgs.media.yellowSaberGlowShader = cgi_R_RegisterShader("gfx/effects/sabers/yellow_glow");
        cgs.media.yellowSaberCoreShader = cgi_R_RegisterShader("gfx/effects/sabers/yellow_line");
        cgs.media.greenSaberGlowShader = cgi_R_RegisterShader("gfx/effects/sabers/green_glow");
        cgs.media.greenSaberCoreShader = cgi_R_RegisterShader("gfx/effects/sabers/green_line");
        cgs.media.blueSaberGlowShader = cgi_R_RegisterShader("gfx/effects/sabers/blue_glow");
        cgs.media.blueSaberCoreShader = cgi_R_RegisterShader("gfx/effects/sabers/blue_line");
        cgs.media.purpleSaberGlowShader = cgi_R_RegisterShader("gfx/effects/sabers/purple_glow");
        cgs.media.purpleSaberCoreShader = cgi_R_RegisterShader("gfx/effects/sabers/purple_line");

        cgs.media.forceCoronaShader = cgi_R_RegisterShaderNoMip("gfx/hud/force_swirl");

        // new Jedi Academy force graphics
        cgs.media.drainShader = cgi_R_RegisterShader("gfx/misc/redLine");

        // for grip slamming into walls
        theFxScheduler.RegisterEffect("env/impact_dustonly");
        gi.sound->Register("sound/weapons/melee/punch1.mp3");
        gi.sound->Register("sound/weapons/melee/punch2.mp3");
        gi.sound->Register("sound/weapons/melee/punch3.mp3");
        gi.sound->Register("sound/weapons/melee/punch4.mp3");

        // For kicks with saber staff...
        theFxScheduler.RegisterEffect("melee/kick_impact");

        // Kothos beam
        cgi_R_RegisterShader("gfx/misc/dr1");
        break;

    case weapon_t::WP_BRYAR_PISTOL:
    case weapon_t::WP_BLASTER_PISTOL: // enemy version
    case weapon_t::WP_JAWA:
        cgs.effects.bryarShotEffect = theFxScheduler.RegisterEffect("bryar/shot");
        theFxScheduler.RegisterEffect("bryar/NPCshot");
        cgs.effects.bryarPowerupShotEffect = theFxScheduler.RegisterEffect("bryar/crackleShot");
        cgs.effects.bryarWallImpactEffect = theFxScheduler.RegisterEffect("bryar/wall_impact");
        cgs.effects.bryarWallImpactEffect2 = theFxScheduler.RegisterEffect("bryar/wall_impact2");
        cgs.effects.bryarWallImpactEffect3 = theFxScheduler.RegisterEffect("bryar/wall_impact3");
        cgs.effects.bryarFleshImpactEffect = theFxScheduler.RegisterEffect("bryar/flesh_impact");

        // Note....these are temp shared effects
        theFxScheduler.RegisterEffect("blaster/deflect");
        theFxScheduler.RegisterEffect("blaster/smoke_bolton"); // note: this will be called game side
        break;

    case weapon_t::WP_BLASTER:
        cgs.effects.blasterShotEffect = theFxScheduler.RegisterEffect("blaster/shot");
        theFxScheduler.RegisterEffect("blaster/NPCshot");
        //		cgs.effects.blasterOverchargeEffect		= theFxScheduler.RegisterEffect( "blaster/overcharge" );
        cgs.effects.blasterWallImpactEffect = theFxScheduler.RegisterEffect("blaster/wall_impact");
        cgs.effects.blasterFleshImpactEffect = theFxScheduler.RegisterEffect("blaster/flesh_impact");
        theFxScheduler.RegisterEffect("blaster/deflect");
        theFxScheduler.RegisterEffect("blaster/smoke_bolton"); // note: this will be called game side
        break;

    case weapon_t::WP_DISRUPTOR:
        theFxScheduler.RegisterEffect("disruptor/wall_impact");
        theFxScheduler.RegisterEffect("disruptor/flesh_impact");
        theFxScheduler.RegisterEffect("disruptor/alt_miss");
        theFxScheduler.RegisterEffect("disruptor/alt_hit");
        theFxScheduler.RegisterEffect("disruptor/line_cap");
        theFxScheduler.RegisterEffect("disruptor/death_smoke");

        cgi_R_RegisterShader("gfx/effects/redLine");
        cgi_R_RegisterShader("gfx/misc/whiteline2");
        cgi_R_RegisterShader("gfx/effects/smokeTrail");
        cgi_R_RegisterShader("gfx/effects/burn");

        cgi_R_RegisterShaderNoMip("gfx/2d/crop_charge");

        // zoom sounds
        gi.sound->Register("sound/weapons/disruptor/zoomstart.wav");
        gi.sound->Register("sound/weapons/disruptor/zoomend.wav");
        cgs.media.disruptorZoomLoop = gi.sound->Register("sound/weapons/disruptor/zoomloop.wav");

        // Disruptor gun zoom interface
        cgs.media.disruptorMask = cgi_R_RegisterShader("gfx/2d/cropCircle2");
        cgs.media.disruptorInsert = cgi_R_RegisterShader("gfx/2d/cropCircle");
        cgs.media.disruptorLight = cgi_R_RegisterShader("gfx/2d/cropCircleGlow");
        cgs.media.disruptorInsertTick = cgi_R_RegisterShader("gfx/2d/insertTick");
        break;

    case weapon_t::WP_BOWCASTER:
        cgs.effects.bowcasterShotEffect = theFxScheduler.RegisterEffect("bowcaster/shot");
        cgs.effects.bowcasterBounceEffect = theFxScheduler.RegisterEffect("bowcaster/bounce_wall");
        cgs.effects.bowcasterImpactEffect = theFxScheduler.RegisterEffect("bowcaster/explosion");
        theFxScheduler.RegisterEffect("bowcaster/deflect");
        break;

    case weapon_t::WP_REPEATER:
        theFxScheduler.RegisterEffect("repeater/muzzle_smoke");
        theFxScheduler.RegisterEffect("repeater/projectile");
        theFxScheduler.RegisterEffect("repeater/alt_projectile");
        theFxScheduler.RegisterEffect("repeater/wall_impact");
        //		theFxScheduler.RegisterEffect( "repeater/alt_wall_impact2" );
        //		theFxScheduler.RegisterEffect( "repeater/flesh_impact" );
        theFxScheduler.RegisterEffect("repeater/concussion");
        break;

    case weapon_t::WP_DEMP2:
        theFxScheduler.RegisterEffect("demp2/projectile");
        theFxScheduler.RegisterEffect("demp2/wall_impact");
        theFxScheduler.RegisterEffect("demp2/flesh_impact");
        theFxScheduler.RegisterEffect("demp2/altDetonate");
        cgi_R_RegisterModel("models/items/sphere.md3");
        cgi_R_RegisterShader("gfx/effects/demp2shell");
        break;

    case weapon_t::WP_ATST_MAIN:
        theFxScheduler.RegisterEffect("atst/shot");
        theFxScheduler.RegisterEffect("atst/wall_impact");
        theFxScheduler.RegisterEffect("atst/flesh_impact");
        theFxScheduler.RegisterEffect("atst/droid_impact");
        break;

    case weapon_t::WP_ATST_SIDE:
        // For the ALT fire
        theFxScheduler.RegisterEffect("atst/side_alt_shot");
        theFxScheduler.RegisterEffect("atst/side_alt_explosion");

        // For the regular fire
        theFxScheduler.RegisterEffect("atst/side_main_shot");
        theFxScheduler.RegisterEffect("atst/side_main_impact");
        break;

    case weapon_t::WP_FLECHETTE:
        cgs.effects.flechetteShotEffect = theFxScheduler.RegisterEffect("flechette/shot");
        cgs.effects.flechetteAltShotEffect = theFxScheduler.RegisterEffect("flechette/alt_shot");
        cgs.effects.flechetteShotDeathEffect = theFxScheduler.RegisterEffect("flechette/wall_impact"); // shot death
        cgs.effects.flechetteFleshImpactEffect = theFxScheduler.RegisterEffect("flechette/flesh_impact");
        cgs.effects.flechetteRicochetEffect = theFxScheduler.RegisterEffect("flechette/ricochet");

        //		theFxScheduler.RegisterEffect( "flechette/explosion" );
        theFxScheduler.RegisterEffect("flechette/alt_blow");
        break;

    case weapon_t::WP_ROCKET_LAUNCHER:
        theFxScheduler.RegisterEffect("rocket/shot");
        theFxScheduler.RegisterEffect("rocket/explosion");

        cgi_R_RegisterShaderNoMip("gfx/2d/wedge");
        cgi_R_RegisterShaderNoMip("gfx/2d/lock");

        gi.sound->Register("sound/weapons/rocket/lock.wav");
        gi.sound->Register("sound/weapons/rocket/tick.wav");
        break;

    case weapon_t::WP_CONCUSSION:
        // Primary
        theFxScheduler.RegisterEffect("concussion/shot");
        theFxScheduler.RegisterEffect("concussion/explosion");
        // Alt
        theFxScheduler.RegisterEffect("concussion/alt_miss");
        theFxScheduler.RegisterEffect("concussion/alt_hit");
        theFxScheduler.RegisterEffect("concussion/alt_ring");
        // not used (eventually)?
        cgi_R_RegisterShader("gfx/effects/blueLine");
        cgi_R_RegisterShader("gfx/misc/whiteline2");
        break;

    case weapon_t::WP_THERMAL:
        cgs.media.grenadeBounce1 = gi.sound->Register("sound/weapons/thermal/bounce1.wav");
        cgs.media.grenadeBounce2 = gi.sound->Register("sound/weapons/thermal/bounce2.wav");

        gi.sound->Register("sound/weapons/thermal/thermloop.wav");
        gi.sound->Register("sound/weapons/thermal/warning.wav");
        theFxScheduler.RegisterEffect("thermal/explosion");
        theFxScheduler.RegisterEffect("thermal/shockwave");
        break;

    case weapon_t::WP_TRIP_MINE:
        theFxScheduler.RegisterEffect("tripMine/explosion");
        theFxScheduler.RegisterEffect("tripMine/laser");
        theFxScheduler.RegisterEffect("tripMine/laserImpactGlow");
        theFxScheduler.RegisterEffect("tripMine/glowBit");

        cgs.media.tripMineStickSound = gi.sound->Register("sound/weapons/laser_trap/stick.wav");
        gi.sound->Register("sound/weapons/laser_trap/warning.wav");
        gi.sound->Register("sound/weapons/laser_trap/hum_loop.wav");
        break;

    case weapon_t::WP_DET_PACK:
        theFxScheduler.RegisterEffect("detpack/explosion.efx");

        cgs.media.detPackStickSound = gi.sound->Register("sound/weapons/detpack/stick.wav");
        cgi_R_RegisterModel("models/weapons2/detpack/detpack.md3");
        gi.sound->Register("sound/weapons/detpack/warning.wav");
        gi.sound->Register("sound/weapons/explosions/explode5.wav");
        break;

    case weapon_t::WP_EMPLACED_GUN:
        theFxScheduler.RegisterEffect("emplaced/shot");
        theFxScheduler.RegisterEffect("emplaced/shotNPC");
        theFxScheduler.RegisterEffect("emplaced/wall_impact");
        // E-Web, too, can't tell here which one you wanted, so...
        theFxScheduler.RegisterEffect("eweb/shot");
        theFxScheduler.RegisterEffect("eweb/shotNPC");
        theFxScheduler.RegisterEffect("eweb/wall_impact");
        theFxScheduler.RegisterEffect("eweb/flesh_impact");

        cgi_R_RegisterShader("models/map_objects/imp_mine/turret_chair_dmg");
        cgi_R_RegisterShader("models/map_objects/imp_mine/turret_chair_on");

        cgs.media.emplacedHealthBarShader = cgi_R_RegisterShaderNoMip("gfx/hud/health_frame");
        cgs.media.turretComputerOverlayShader = cgi_R_RegisterShaderNoMip("gfx/hud/generic_target");
        cgs.media.turretCrossHairShader = cgi_R_RegisterShaderNoMip("gfx/2d/panel_crosshair");
        break;

    case weapon_t::WP_MELEE:
    case weapon_t::WP_TUSKEN_STAFF:
        // TEMP
        theFxScheduler.RegisterEffect("melee/punch_impact");
        theFxScheduler.RegisterEffect("melee/kick_impact");
        gi.sound->Register("sound/weapons/melee/punch1.mp3");
        gi.sound->Register("sound/weapons/melee/punch2.mp3");
        gi.sound->Register("sound/weapons/melee/punch3.mp3");
        gi.sound->Register("sound/weapons/melee/punch4.mp3");
        break;

    case weapon_t::WP_STUN_BATON:
        cgi_R_RegisterShader("gfx/effects/stunPass");
        theFxScheduler.RegisterEffect("stunBaton/flesh_impact");
        // TEMP
        gi.sound->Register("sound/weapons/melee/punch1.mp3");
        gi.sound->Register("sound/weapons/melee/punch2.mp3");
        gi.sound->Register("sound/weapons/melee/punch3.mp3");
        gi.sound->Register("sound/weapons/melee/punch4.mp3");
        gi.sound->Register("sound/weapons/baton/fire");
        break;

    case weapon_t::WP_TURRET:
        theFxScheduler.RegisterEffect("turret/shot");
        theFxScheduler.RegisterEffect("turret/wall_impact");
        theFxScheduler.RegisterEffect("turret/flesh_impact");
        break;

    case weapon_t::WP_TUSKEN_RIFLE:
        // melee
        theFxScheduler.RegisterEffect("melee/punch_impact");
        gi.sound->Register("sound/weapons/melee/punch1.mp3");
        gi.sound->Register("sound/weapons/melee/punch2.mp3");
        gi.sound->Register("sound/weapons/melee/punch3.mp3");
        gi.sound->Register("sound/weapons/melee/punch4.mp3");
        // fire
        theFxScheduler.RegisterEffect("tusken/shot");
        theFxScheduler.RegisterEffect("tusken/hit");
        theFxScheduler.RegisterEffect("tusken/hitwall");

        break;

    case weapon_t::WP_SCEPTER:
        //???
        break;

    case weapon_t::WP_NOGHRI_STICK:
        // fire
        theFxScheduler.RegisterEffect("noghri_stick/shot");
        theFxScheduler.RegisterEffect("noghri_stick/flesh_impact");
        // explosion
        theFxScheduler.RegisterEffect("noghri_stick/gas_cloud");
        // gi.sound->Register("sound/weapons/noghri/smoke.wav");
        break;

    case weapon_t::WP_TIE_FIGHTER:
        theFxScheduler.RegisterEffect("ships/imp_blastershot");
        break;
    default:
        break;
    }
}

/*
=================
CG_RegisterItemVisuals

The server says this item is used on this level
=================
*/
void CG_RegisterItemVisuals(itemNum_t itemNum)
{
    itemInfo_t* itemInfo;
    gitem_t* item;

    itemInfo = &cg_items[itemNum];
    if (itemInfo->registered) {
        return;
    }

    item = &bg_itemlist[itemNum];

    memset(itemInfo, 0, sizeof(*itemInfo));
    itemInfo->registered = true;

    itemInfo->models = cgi_R_RegisterModel(item->world_model);

    if (item->icon && item->icon[0]) {
        itemInfo->icon = cgi_R_RegisterShaderNoMip(item->icon);
    }
    else {
        itemInfo->icon = -1;
    }

    if (item->giType == itemType_t::IT_WEAPON) {
        CG_RegisterWeapon(GI_Weapon(*item));
    }

    // some ammo types are actually the weapon, like in the case of explosives
    if (item->giType == itemType_t::IT_AMMO) {
        switch (GI_Ammo(*item)) {
        case ammo_t::AMMO_THERMAL:
            CG_RegisterWeapon(weapon_t::WP_THERMAL);
            break;
        case ammo_t::AMMO_TRIPMINE:
            CG_RegisterWeapon(weapon_t::WP_TRIP_MINE);
            break;
        case ammo_t::AMMO_DETPACK:
            CG_RegisterWeapon(weapon_t::WP_DET_PACK);
            break;

        default:
            break;
        }
    }

    if (item->giType == itemType_t::IT_HOLDABLE) {
        // This should be set up to actually work.
        switch (GI_Inventory(*item)) {
        case inventory_t::INV_SEEKER:
            gi.sound->Register("sound/chars/seeker/misc/fire.wav");
            gi.sound->Register("sound/chars/seeker/misc/hiss.wav");
            theFxScheduler.RegisterEffect("env/small_explode");

            CG_RegisterWeapon(weapon_t::WP_BLASTER);
            break;

        case inventory_t::INV_SENTRY:
            CG_RegisterWeapon(weapon_t::WP_TURRET);
            gi.sound->Register("sound/player/use_sentry");
            break;

        case inventory_t::INV_ELECTROBINOCULARS:
            // Binocular interface
            cgs.media.binocularCircle = cgi_R_RegisterShader("gfx/2d/binCircle");
            cgs.media.binocularMask = cgi_R_RegisterShader("gfx/2d/binMask");
            cgs.media.binocularArrow = cgi_R_RegisterShader("gfx/2d/binSideArrow");
            cgs.media.binocularTri = cgi_R_RegisterShader("gfx/2d/binTopTri");
            cgs.media.binocularStatic = cgi_R_RegisterShader("gfx/2d/binocularWindow");
            cgs.media.binocularOverlay = cgi_R_RegisterShader("gfx/2d/binocularNumOverlay");
            break;

        case inventory_t::INV_LIGHTAMP_GOGGLES:
            // LA Goggles Shaders
            cgs.media.laGogglesStatic = cgi_R_RegisterShader("gfx/2d/lagogglesWindow");
            cgs.media.laGogglesMask = cgi_R_RegisterShader("gfx/2d/amp_mask");
            cgs.media.laGogglesSideBit = cgi_R_RegisterShader("gfx/2d/side_bit");
            cgs.media.laGogglesBracket = cgi_R_RegisterShader("gfx/2d/bracket");
            cgs.media.laGogglesArrow = cgi_R_RegisterShader("gfx/2d/bracket2");
            break;

        case inventory_t::INV_BACTA_CANISTER:
            for (int i = 1; i < 5; i++) {
                gi.sound->Register(Q_Format("sound/weapons/force/heal{}_m.mp3", i).c_str());
                gi.sound->Register(Q_Format("sound/weapons/force/heal{}_f.mp3", i).c_str());
            }
            break;
        default:
            break;
        }
    }
}

/*
========================================================================================

VIEW WEAPON

========================================================================================
*/

/*
=================
CG_MapTorsoToWeaponFrame

animations MUST match the defined pattern!
the weapon hand animation has 3 anims,
    6 frames of attack
    4 frames of drop
    5 frames of raise

  if the torso anim does not match these lengths, it will not animate correctly!
=================
*/
extern bool ValidAnimFileIndex(int index);
int CG_MapTorsoToWeaponFrame(const clientInfo_t* ci, int frame, animNumber_t animNum, weapon_t weaponNum, bool firing)
{
    // we should use the animNum to map a weapon frame instead of relying on the torso frame
    if (!ValidAnimFileIndex(ci->animFileIndex)) {
        return 0;
    }
    auto& animations = level.knownAnimFileSets[ci->animFileIndex].animations;
    int ret = 0;

    switch (animNum) {
    case animNumber_t::TORSO_WEAPONREADY1:
    case animNumber_t::TORSO_WEAPONREADY2:
    case animNumber_t::TORSO_WEAPONREADY3:
    case animNumber_t::TORSO_WEAPONREADY4:
    case animNumber_t::TORSO_WEAPONREADY10:
        ret = 0;
        break;

    case animNumber_t::TORSO_DROPWEAP1:
        if (frame >= animations[animNum].firstFrame && frame < animations[animNum].firstFrame + 5) {
            ret = frame - animations[animNum].firstFrame + 6;
        }
        else {
            //			assert(0);
        }
        break;

    case animNumber_t::TORSO_RAISEWEAP1:
        if (frame >= animations[animNum].firstFrame && frame < animations[animNum].firstFrame + 4) {
            ret = frame - animations[animNum].firstFrame + 6 + 5;
        }
        else {
            //			assert(0);
        }
        break;

    case animNumber_t::BOTH_ATTACK1:
    case animNumber_t::BOTH_ATTACK2:
    case animNumber_t::BOTH_ATTACK3:
    case animNumber_t::BOTH_ATTACK4:
        if (frame >= animations[animNum].firstFrame && frame < animations[animNum].firstFrame + 6) {
            ret = 1 + (frame - animations[animNum].firstFrame);
        }
        else {
            //			assert(0);
        }
        break;
    default:
        break;
    }

    return ret;
}

/*
==============
CG_CalculateWeaponPosition
==============
*/
void CG_CalculateWeaponPosition(vec3_t origin, vec3_t angles)
{
    float scale;
    int delta;
    float fracsin;

    VectorCopy(cg.refdef.vieworg, origin);
    VectorCopy(cg.refdefViewAngles, angles);

    // on odd legs, invert some angles
    if (cg.bobcycle & 1) {
        scale = -cg.xyspeed;
    }
    else {
        scale = cg.xyspeed;
    }

    // gun angles from bobbing
    angles[ROLL] += scale * cg.bobfracsin * 0.0075;
    angles[YAW] += scale * cg.bobfracsin * 0.01;
    angles[PITCH] += cg.xyspeed * cg.bobfracsin * 0.0075;

    // drop the weapon when landing
    delta = cg.time - cg.landTime;
    if (delta < LAND_DEFLECT_TIME) {
        origin[2] += cg.landChange * 0.25 * delta / LAND_DEFLECT_TIME;
    }
    else if (delta < LAND_DEFLECT_TIME + LAND_RETURN_TIME) {
        origin[2] += cg.landChange * 0.25 * (LAND_DEFLECT_TIME + LAND_RETURN_TIME - delta) / LAND_RETURN_TIME;
    }

#if 0
	// drop the weapon when stair climbing
	delta = cg.time - cg.stepTime;
	if ( delta < STEP_TIME/2 ) {
		origin[2] -= cg.stepChange*0.25 * delta / (STEP_TIME/2);
	} else if ( delta < STEP_TIME ) {
		origin[2] -= cg.stepChange*0.25 * (STEP_TIME - delta) / (STEP_TIME/2);
	}
#endif

    // idle drift
    scale = /*cg.xyspeed + */ 40;
    fracsin = Q_sin(cg.time * 0.001);
    angles[ROLL] += scale * fracsin * 0.01;
    angles[YAW] += scale * fracsin * 0.01;
    angles[PITCH] += (scale * 0.5f) * fracsin * 0.01;
}

/*
======================
CG_MachinegunSpinAngle
======================
*/
/*
#define		SPIN_SPEED	0.9
#define		COAST_TIME	1000
static float	CG_MachinegunSpinAngle( centity_t *cent ) {
    int		delta;
    float	angle;
    float	speed;

    delta = cg.time - cent->pe.barrelTime;
    if ( cent->pe.barrelSpinning ) {
        angle = cent->pe.barrelAngle + delta * SPIN_SPEED;
    } else {
        if ( delta > COAST_TIME ) {
            delta = COAST_TIME;
        }

        speed = 0.5 * ( SPIN_SPEED + (float)( COAST_TIME - delta ) / COAST_TIME );
        angle = cent->pe.barrelAngle + delta * speed;
    }

    if ( cent->pe.barrelSpinning == !Any(cent->currentState.eFlags & entityFlags_t::EF_FIRING) ) {
        cent->pe.barrelTime = cg.time;
        cent->pe.barrelAngle = AngleNormalize360( angle );
        cent->pe.barrelSpinning = Any(cent->currentState.eFlags & entityFlags_t::EF_FIRING);
    }

    return angle;
}
*/
/*
Ghoul2 Insert Start
*/
// set up the appropriate ghoul2 info to a refent
void CG_SetGhoul2InfoRef(refEntity_t* ent, refEntity_t* s1)
{
    ent->ghoul2 = s1->ghoul2;
    VectorCopy(s1->modelScale, ent->modelScale);
    ent->radius = s1->radius;
    VectorCopy(s1->angles, ent->angles);
}

//--------------------------------------------------------------------------
static void CG_DoMuzzleFlash(centity_t* cent, vec3_t org, vec3_t dir, weaponData_t* wData)
{
    // Handle muzzle flashes, really this could just be a bool instead of a time.......
    if (cent->muzzleFlashTime > 0) {
        cent->muzzleFlashTime = 0;
        const char* effect = nullptr;

        //		CG_PositionEntityOnTag( &flash, &gun, gun.hModel, "tag_flash");

        // Try and get a default muzzle so we have one to fall back on
        if (wData->mMuzzleEffect[0]) {
            effect = &wData->mMuzzleEffect[0];
        }

        if (cent->altFire) {
            // We're alt-firing, so see if we need to override with a custom alt-fire effect
            if (wData->mAltMuzzleEffect[0]) {
                effect = &wData->mAltMuzzleEffect[0];
            }
        }

        if (/*( Any( cent->currentState.eFlags & entityFlags_t::EF_FIRING ) || Any( cent->currentState.eFlags & entityFlags_t::EF_ALT_FIRING ) ) &&*/ effect) {
            const CFxShooter shooter(cent->currentState.number); // the effect's sound the shooter's shot
            if ((cent->gent && cent->gent->NPC) || cg.renderingThirdPerson) {
                theFxScheduler.PlayEffect(effect, org, dir);
            }
            else {
                // We got an effect and we're firing, so let 'er rip.
                theFxScheduler.PlayEffect(effect, cent->currentState.clientNum);
            }
        }
    }
    else {
        //		CG_PositionRotatedEntityOnTag( &flash, &gun, weapon->weaponModel, "tag_flash", nullptr);
    }
}

/*
Ghoul2 Insert End
*/

/*
==============
CG_AddViewWeapon

Add the weapon, and flash for the player's view
==============
*/
extern std::optional<animNumber_t> PM_TorsoAnimForFrame(gentity_t* ent, int torsoFrame);
extern float CG_ForceSpeedFOV(void);

void CG_AddViewWeapon(playerState_t* ps)
{
    refEntity_t hand;
    refEntity_t flash;
    vec3_t angles;
    const weaponInfo_t* weapon;
    weaponData_t* wData;
    centity_t* cent;
    float fovOffset, leanOffset;

    // no gun if in third person view
    if (cg.renderingThirdPerson)
        return;

    if (ps->pm_type == pmtype_t::PM_INTERMISSION)
        return;

    cent = &cg_entities[ps->clientNum];

    if (Any(ps->eFlags & entityFlags_t::EF_LOCKED_TO_WEAPON)) {
        return;
    }

    if (cent->gent && cent->gent->client && cent->gent->client->ps.forcePowersActive & Bit(forcePowers_t::FP_LIGHTNING)) { // doing the electrocuting
        vec3_t temp;                                                                                                       // tAng, fxDir,
        // VectorSet( tAng, cent->pe.torso.pitchAngle, cent->pe.torso.yawAngle, 0 );

        VectorCopy(cent->gent->client->renderInfo.handLPoint, temp);
        VectorMA(temp, -5, cg.refdef.viewaxis[0], temp);
        if (cent->gent->client->ps.forcePowerLevel[forcePowers_t::FP_LIGHTNING] > forcePowerLevels_t::FORCE_LEVEL_2) { // arc
            // vec3_t	fxAxis[3];
            // AnglesToAxis( tAng, fxAxis );
            theFxScheduler.PlayEffect(cgs.effects.forceLightningWide, temp, cg.refdef.viewaxis);
        }
        else { // line
            // AngleVectors( tAng, fxDir, nullptr, nullptr );
            theFxScheduler.PlayEffect(cgs.effects.forceLightning, temp, cg.refdef.viewaxis[0]);
        }
    }

    if (cent->gent && cent->gent->client && cent->gent->client->ps.forcePowersActive & Bit(forcePowers_t::FP_DRAIN)) { // doing the draining
        vec3_t temp;                                                                                                   // tAng, fxDir,
        // VectorSet( tAng, cent->pe.torso.pitchAngle, cent->pe.torso.yawAngle, 0 );

        VectorCopy(cent->gent->client->renderInfo.handLPoint, temp);
        VectorMA(temp, -5, cg.refdef.viewaxis[0], temp);
        if (cent->gent->client->ps.forcePowerLevel[forcePowers_t::FP_DRAIN] > forcePowerLevels_t::FORCE_LEVEL_2) { // arc
            // vec3_t	fxAxis[3];
            // AnglesToAxis( tAng, fxAxis );
            theFxScheduler.PlayEffect(cgs.effects.forceDrainWide, temp, cg.refdef.viewaxis);
        }
        else { // line
            // AngleVectors( tAng, fxDir, nullptr, nullptr );
            theFxScheduler.PlayEffect(cgs.effects.forceDrain, temp, cg.refdef.viewaxis[0]);
        }
    }

    // allow the gun to be completely removed
    if (!cg_drawGun.integer || cg.zoomMode) {
        vec3_t origin;

        // special hack for lightning guns...
        VectorCopy(cg.refdef.vieworg, origin);
        VectorMA(origin, -10, cg.refdef.viewaxis[2], origin);
        VectorMA(origin, 16, cg.refdef.viewaxis[0], origin);
        // Doesn't look like we'll have lightning style guns.  Clean this crap up when we are sure about this.
        //		CG_LightningBolt( cent, origin );

        // We should still do muzzle flashes though...
        CG_RegisterWeapon(ps->weapon);
        weapon = &cg_weapons[ps->weapon];
        wData = &weaponData[ps->weapon];

        CG_DoMuzzleFlash(cent, origin, cg.refdef.viewaxis[0], wData);

        // If we don't update this, the muzzle flash point won't even be updated properly
        // (the first person muzzle, which its shots leave and its effects take)
        VectorCopy(origin, cent->gent->client->renderInfo.muzzlePoint);
        VectorCopy(cg.refdef.viewaxis[0], cent->gent->client->renderInfo.muzzleDir);
        VectorCopy(origin, cent->drawnInfo.muzzlePoint);
        VectorCopy(cg.refdef.viewaxis[0], cent->drawnInfo.muzzleDir);
        cg.viewWeaponMuzzle = cent->currentState.number;

        cent->gent->client->renderInfo.mPCalcTime = cg.time;
        return;
    }

    // drop gun lower at higher fov
    float actualFOV;
    if ((cg.snap->ps.forcePowersActive & Bit(forcePowers_t::FP_SPEED)) &&
        player->client->ps.forcePowerDuration[forcePowers_t::FP_SPEED]) // cg.renderingThirdPerson &&
    {
        actualFOV = CG_ForceSpeedFOV();
    }
    else {
        if (Any(cg.overrides.active & cgOverrideFlags_t::CG_OVERRIDE_FOV))
            actualFOV = cg.overrides.fov;
        else {
            actualFOV = cg_fovViewmodel.integer ? cg_fovViewmodel.value : cg_fov.value;
        }
    }

    if (cg_fovViewmodelAdjust.integer && actualFOV > 90)
        fovOffset = -0.1 * (actualFOV - 80);
    else
        fovOffset = 0;

    if (ps->leanofs != 0) { // add leaning offset
        leanOffset = ps->leanofs * 0.25f;
        fovOffset += abs(ps->leanofs) * -0.1f;
    }
    else {
        leanOffset = 0;
    }

    CG_RegisterWeapon(ps->weapon);
    weapon = &cg_weapons[ps->weapon];
    wData = &weaponData[ps->weapon];

    memset(&hand, 0, sizeof(hand));

    if (ps->weapon == weapon_t::WP_STUN_BATON || ps->weapon == weapon_t::WP_CONCUSSION) {
        CG_AddLoopingSound(cent->currentState.number, cent->lerpOrigin, weapon->firingSound, sound::SoundClass::Weapon);
    }

    // set up gun position
    CG_CalculateWeaponPosition(hand.origin, angles);

    vec3_t extraOffset;
    extraOffset[0] = extraOffset[1] = extraOffset[2] = 0.0f;

    if (ps->weapon == weapon_t::WP_TUSKEN_RIFLE || ps->weapon == weapon_t::WP_NOGHRI_STICK || ps->weapon == weapon_t::WP_TUSKEN_STAFF) {
        extraOffset[0] = 2;
        extraOffset[1] = -3;
        extraOffset[2] = -6;
    }

    VectorMA(hand.origin, cg_gun_x.value + extraOffset[0], cg.refdef.viewaxis[0], hand.origin);
    VectorMA(hand.origin, (cg_gun_y.value + leanOffset + extraOffset[1]), cg.refdef.viewaxis[1], hand.origin);
    VectorMA(hand.origin, (cg_gun_z.value + fovOffset + extraOffset[2]), cg.refdef.viewaxis[2], hand.origin);
    // VectorMA( hand.origin, 0, cg.refdef.viewaxis[0], hand.origin );
    // VectorMA( hand.origin, (0+leanOffset), cg.refdef.viewaxis[1], hand.origin );
    // VectorMA( hand.origin, (0+fovOffset), cg.refdef.viewaxis[2], hand.origin );

    AnglesToAxis(angles, hand.axis);

    if (cg_fovViewmodel.integer) {
        float fracDistFOV = Q_tanf(cg_fov.value * (Q_PI / 180) * 0.5f);
        float fracWeapFOV = (1.0f / fracDistFOV) * Q_tanf(cg_fovViewmodel.value * (Q_PI / 180) * 0.5f);
        VectorScale(hand.axis[0], fracWeapFOV, hand.axis[0]);
    }

    // map torso animations to weapon animations
#ifndef FINAL_BUILD
    if (cg_gun_frame.integer) {
        // development tool
        hand.frame = hand.oldframe = cg_gun_frame.integer;
        hand.backlerp = 0;
    }
    else
#endif
    {
        // get clientinfo for animation map
        const clientInfo_t* ci = &cent->gent->client->clientInfo;
        animNumber_t torsoAnim = cent->gent->client->ps.torsoAnim; // pe.torso.animationNumber;
        float currentFrame;
        int startFrame, endFrame;
        boneFlags_t flags;
        float animSpeed;
        if (cent->gent->lowerLumbarBone >= 0 && gi.G2API_GetBoneAnimIndex(&cent->gent->ghoul2[cent->gent->playerModel], cent->gent->lowerLumbarBone, cg.time,
                                                                          &currentFrame, &startFrame, &endFrame, &flags, &animSpeed, nullptr)) {
            hand.oldframe = CG_MapTorsoToWeaponFrame(ci, Q_floorf(currentFrame), torsoAnim, cent->currentState.weapon,
                                                     Any(cent->currentState.eFlags & entityFlags_t::EF_FIRING));
            hand.frame = CG_MapTorsoToWeaponFrame(ci, Q_ceilf(currentFrame), torsoAnim, cent->currentState.weapon,
                                                  Any(cent->currentState.eFlags & entityFlags_t::EF_FIRING));
            hand.backlerp = 1.0f - (currentFrame - Q_floorf(currentFrame));
            if (cg_debugAnim.integer == 1 && cent->currentState.clientNum == 0) {
                Q_Println("Torso frame {} to {} makes Weapon frame {} to {}", cent->pe.torso.oldFrame, cent->pe.torso.frame, hand.oldframe, hand.frame);
            }
        }
        else {
            //			assert(0); // no idea what to do here
            hand.oldframe = 0;
            hand.frame = 0;
            hand.backlerp = 0.0f;
        }
    }

    // add the weapon(s) - FIXME: allow for 2 weapons generically, not just 2 sabers?
    int numSabers = 1;
    if (cent->gent->client->ps.dualSabers) {
        numSabers = 2;
    }
    for (int saberNum = 0; saberNum < numSabers; saberNum++) {
        refEntity_t gun;
        memset(&gun, 0, sizeof(gun));

        gun.hModel = weapon->weaponModel;
        if (!gun.hModel) {
            return;
        }

        AnglesToAxis(angles, gun.axis);
        CG_PositionEntityOnTag(&gun, &hand, weapon->handsModel, "tag_weapon");

        gun.renderfx = renderFxFlags_t::RF_DEPTHHACK | renderFxFlags_t::RF_FIRST_PERSON;

        //---------
        // OK, we are making an assumption here that if we have the phaser that it is always on....
        // FIXME: if saberInFlight, need to draw empty hand guiding it
        if (cent->gent && cent->gent->client && cent->currentState.weapon == weapon_t::WP_SABER) {
            vec3_t org_, axis_[3];

            for (int bladeNum = 0; bladeNum < cent->gent->client->ps.saber[saberNum].numBlades; bladeNum++) {
                // FIXME: need to get from tag_flash2 for saberstaff's second blade?
                CG_GetTagWorldPosition(&gun, "tag_flash", org_, axis_);
                // loop this and do for both blades
                if (cent->gent->client->ps.saber[0].blade[0].active &&
                    cent->gent->client->ps.saber[0].blade[0].length < cent->gent->client->ps.saber[0].blade[0].lengthMax) {
                    cent->gent->client->ps.saber[0].blade[0].length += cg.frametime * 0.03;
                    if (cent->gent->client->ps.saber[0].blade[0].length > cent->gent->client->ps.saber[0].blade[0].lengthMax) {
                        cent->gent->client->ps.saber[0].blade[0].length = cent->gent->client->ps.saber[0].blade[0].lengthMax;
                    }
                }
                //		FX_Saber( org_, axis_[0], cent->gent->client->ps.saberLength, 2.0 + Q_flrand(-1.0f, 1.0f) * 0.2f, cent->gent->client->ps.saberColor );
                // the blades the game traces the server's pose's, from the body (CG_PosePoints)
            }
        }
        //---------

        //	CG_AddRefEntityWithPowerups( &gun, cent->currentState.powerups, cent->gent );
        cgi_R_AddRefEntityToScene(&gun);

        /*	if ( ps->weapon == weapon_t::WP_STUN_BATON )
            {
                gun.shaderRGBA[0] = gun.shaderRGBA[1] = gun.shaderRGBA[2] = 25;

                gun.customShader = cgi_R_RegisterShader( "gfx/effects/stunPass" );
                gun.renderfx = renderFxFlags_t::RF_RGB_TINT | renderFxFlags_t::RF_FIRST_PERSON | renderFxFlags_t::RF_DEPTHHACK;
                cgi_R_AddRefEntityToScene( &gun );
            }
        */
        // add the spinning barrel[s]
        for (int i = 0; (i < wData->numBarrels); i++) {
            refEntity_t barrel;
            memset(&barrel, 0, sizeof(barrel));
            barrel.hModel = weapon->barrelModel[i];

            // VectorCopy( parent->lightingOrigin, barrel.lightingOrigin );
            // barrel.shadowPlane = parent->shadowPlane;
            barrel.renderfx = gun.renderfx;
            angles[YAW] = 0;
            angles[PITCH] = 0;
            //		if ( ps->weapon == WP_TETRION_DISRUPTOR) {
            //			angles[ROLL] = CG_MachinegunSpinAngle( cent );
            //		} else {
            angles[ROLL] = 0; // CG_MachinegunSpinAngle( cent );
            //		}

            AnglesToAxis(angles, barrel.axis);
            if (!i) {
                CG_PositionRotatedEntityOnTag(&barrel, &hand, weapon->handsModel, "tag_barrel", nullptr);
            }
            else {
                CG_PositionRotatedEntityOnTag(&barrel, &hand, weapon->handsModel, Q_Format("tag_barrel{}", i + 1).c_str(), nullptr);
            }

            cgi_R_AddRefEntityToScene(&barrel);
        }

        memset(&flash, 0, sizeof(flash));

        // Seems like we should always do this in case we have an animating muzzle flash....that way we can always store the correct muzzle dir, etc.
        CG_PositionEntityOnTag(&flash, &gun, gun.hModel, "tag_flash");

        CG_DoMuzzleFlash(cent, flash.origin, flash.axis[0], wData);

        if (cent->gent && cent->gent->client &&
            cent->currentState.weapon != weapon_t::WP_SABER) { // the first person barrel, which its shots leave and its effects take (a saber's the pose's)
            if (saberNum == 0) {
                VectorCopy(flash.origin, cent->gent->client->renderInfo.muzzlePoint);
                VectorCopy(flash.axis[0], cent->gent->client->renderInfo.muzzleDir);
                VectorCopy(flash.origin, cent->drawnInfo.muzzlePoint);
                VectorCopy(flash.axis[0], cent->drawnInfo.muzzleDir);
                cg.viewWeaponMuzzle = cent->currentState.number;
            }
            //		VectorNormalize( cent->gent->client->renderInfo.muzzleDir );
            cent->gent->client->renderInfo.mPCalcTime = cg.time;

            // CG_LightningBolt( cent, flash.origin );
        }
    }

    // Do special charge bits
    //-----------------------
    if ((ps->weaponstate == weaponstate_t::WEAPON_CHARGING_ALT && ps->weapon == weapon_t::WP_BRYAR_PISTOL) ||
        (ps->weaponstate == weaponstate_t::WEAPON_CHARGING_ALT && ps->weapon == weapon_t::WP_BLASTER_PISTOL) ||
        (ps->weapon == weapon_t::WP_BOWCASTER && ps->weaponstate == weaponstate_t::WEAPON_CHARGING) ||
        (ps->weapon == weapon_t::WP_DEMP2 && ps->weaponstate == weaponstate_t::WEAPON_CHARGING_ALT)) {
        int shader = 0;
        float val = 0.0f, scale = 1.0f;
        vec3_t WHITE = {1.0f, 1.0f, 1.0f};

        if (ps->weapon == weapon_t::WP_BRYAR_PISTOL || ps->weapon == weapon_t::WP_BLASTER_PISTOL) {
            // Hardcoded max charge time of 1 second
            val = (cg.time - ps->weaponChargeTime) * 0.001f;
            shader = cgi_R_RegisterShader("gfx/effects/bryarFrontFlash");
        }
        else if (ps->weapon == weapon_t::WP_BOWCASTER) {
            // Hardcoded max charge time of 1 second
            val = (cg.time - ps->weaponChargeTime) * 0.001f;
            shader = cgi_R_RegisterShader("gfx/effects/greenFrontFlash");
        }
        else if (ps->weapon == weapon_t::WP_DEMP2) {
            // Hardcoded max charge time of 1 second
            val = (cg.time - ps->weaponChargeTime) * 0.001f;
            shader = cgi_R_RegisterShader("gfx/misc/lightningFlash");
            scale = 1.75f;
        }

        if (val < 0.0f) {
            val = 0.0f;
        }
        else if (val > 1.0f) {
            val = 1.0f;
            CGCam_Shake(0.1f, 100);
        }
        else {
            CGCam_Shake(val * val * 0.3f, 100);
        }

        val += Q_flrand(0.0f, 1.0f) * 0.5f;

        FX_AddSprite(flash.origin, nullptr, nullptr, 3.0f * val * scale, 0.0f, 0.7f, 0.7f, WHITE, WHITE, Q_flrand(0.0f, 1.0f) * 360, 0.0f, 1.0f, shader,
                     fxPrimitiveFlags_t::FX_USE_ALPHA | fxPrimitiveFlags_t::FX_DEPTH_HACK);
    }

    // Check if the heavy repeater is finishing up a sustained burst
    //-------------------------------
    if (ps->weapon == weapon_t::WP_REPEATER && ps->weaponstate == weaponstate_t::WEAPON_FIRING) {
        if (cent->gent && cent->gent->client && cent->gent->client->ps.weaponstate != weaponstate_t::WEAPON_FIRING) {
            int ct = 0;

            // the more continuous shots we've got, the more smoke we spawn
            if (cent->gent->client->ps.weaponShotCount > 60) {
                ct = 5;
            }
            else if (cent->gent->client->ps.weaponShotCount > 35) {
                ct = 3;
            }
            else if (cent->gent->client->ps.weaponShotCount > 15) {
                ct = 1;
            }

            for (int i = 0; i < ct; i++) {
                theFxScheduler.PlayEffect("repeater/muzzle_smoke", cent->currentState.clientNum);
            }

            cent->gent->client->ps.weaponShotCount = 0;
        }
    }
}

/*
==============================================================================

WEAPON SELECTION

==============================================================================
*/

/*
===================
CG_WeaponCheck
===================
*/
int CG_WeaponCheck(weapon_t weaponIndex)
{
    int value;

    if (weaponIndex == weapon_t::WP_SABER) {
        return true;
    }

    value = weaponData[weaponIndex].energyPerShot < weaponData[weaponIndex].altEnergyPerShot ? weaponData[weaponIndex].energyPerShot
                                                                                             : weaponData[weaponIndex].altEnergyPerShot;

    if (!cg.snap) {
        return false;
    }

    // check how much energy(ammo) it takes to fire this weapon against how much ammo we have
    if (value > cg.snap->ps.ammo[weaponData[weaponIndex].ammoIndex]) {
        value = false;
    }
    else {
        value = true;
    }

    return value;
}

int cgi_UI_GetItemText(char* menuFile, char* itemName, char* text);

const char* weaponDesc[13] = {
    "SABER_DESC",     "NEW_BLASTER_PISTOL_DESC", "BLASTER_RIFLE_DESC",     "DISRUPTOR_RIFLE_DESC", "BOWCASTER_DESC", "HEAVYREPEATER_DESC", "DEMP2_DESC",
    "FLECHETTE_DESC", "MERR_SONN_DESC",          "THERMAL_DETONATOR_DESC", "TRIP_MINE_DESC",       "DET_PACK_DESC",  "CONCUSSION_DESC",
};

/*
===================
CG_DrawDataPadWeaponSelect

Allows user to cycle through the various weapons currently owned and view the description
===================
*/
void CG_DrawDataPadWeaponSelect(void)
{
    weapon_t i;
    int weaponBitFlag, weaponCount;
    weapon_t weaponSelectI;
    int holdX;
    int sideLeftIconCnt, sideRightIconCnt;
    int holdCount, iconCnt;
    char text[1024] = {0};
    bool drewConc = false;

    // showing weapon select clears pickup item display, but not the blend blob
    cg.itemPickupTime = 0;

    weaponBitFlag = cg.snap->ps.stats[statIndex_t::STAT_WEAPONS];

    // count the number of weapons owned
    weaponCount = 0;
    for (i = weapon_t::WP_SABER; i < weapon_t::WP_ATST_SIDE; i++) {
        if (weaponBitFlag & Bit(i)) {
            weaponCount++;
        }
    }

    if (weaponCount == 0) // If no weapons, don't display
    {
        return;
    }

    const short sideMax = 3; // Max number of icons on the side

    // Calculate how many icons will appear to either side of the center one
    holdCount = weaponCount - 1; // -1 for the center icon
    if (holdCount == 0)          // No icons to either side
    {
        sideLeftIconCnt = 0;
        sideRightIconCnt = 0;
    }
    else if (weaponCount > (2 * sideMax)) // Go to the max on each side
    {
        sideLeftIconCnt = sideMax;
        sideRightIconCnt = sideMax;
    }
    else // Less than max, so do the calc
    {
        sideLeftIconCnt = holdCount / 2;
        sideRightIconCnt = holdCount - sideLeftIconCnt;
    }

    // This seems to be a problem if datapad comes up too early
    if (cg.DataPadWeaponSelect < FIRST_WEAPON) {
        cg.DataPadWeaponSelect = FIRST_WEAPON;
    }
    else if (cg.DataPadWeaponSelect > weapon_t::WP_CONCUSSION) {
        cg.DataPadWeaponSelect = weapon_t::WP_CONCUSSION;
    }

    // What weapon does the player currently have selected
    if (cg.DataPadWeaponSelect == weapon_t::WP_CONCUSSION) {
        weaponSelectI = weapon_t::WP_FLECHETTE;
    }
    else {
        weaponSelectI = cg.DataPadWeaponSelect - 1;
    }
    if (weaponSelectI < weapon_t::WP_SABER) {
        weaponSelectI = weapon_t::WP_CONCUSSION;
    }

    const int smallIconSize = 40;
    const int bigIconSize = 80;
    const int bigPad = 64;
    const int pad = 32;

    const int centerXPos = 320;
    const int graphicYPos = 340;

    // Left side ICONS
    // Work backwards from current icon
    holdX = centerXPos - ((bigIconSize / 2) + bigPad + smallIconSize);

    cgi_R_SetColor(colorTable[ct_table_t::CT_WHITE]);
    for (iconCnt = 1; iconCnt < (sideLeftIconCnt + 1); weaponSelectI--) {
        if (weaponSelectI == weapon_t::WP_CONCUSSION) {
            weaponSelectI--;
        }
        else if (weaponSelectI == weapon_t::WP_FLECHETTE && !drewConc && cg.DataPadWeaponSelect != weapon_t::WP_CONCUSSION) {
            weaponSelectI = weapon_t::WP_CONCUSSION;
        }

        if (weaponSelectI < weapon_t::WP_SABER) {
            weaponSelectI = weapon_t::WP_CONCUSSION;
        }

        if (!(weaponBitFlag & Bit(weaponSelectI))) // Does he have this weapon?
        {
            if (weaponSelectI == weapon_t::WP_CONCUSSION) {
                drewConc = true;
                weaponSelectI = weapon_t::WP_ROCKET_LAUNCHER;
            }
            continue;
        }

        ++iconCnt; // Good icon

        if (weaponData[weaponSelectI].weaponIcon[0]) {
            weaponInfo_t* weaponInfo;
            CG_RegisterWeapon(weaponSelectI);
            weaponInfo = &cg_weapons[weaponSelectI];

            if (!CG_WeaponCheck(weaponSelectI)) {
                CG_DrawPic(holdX, graphicYPos, smallIconSize, smallIconSize, weaponInfo->weaponIconNoAmmo);
            }
            else {
                CG_DrawPic(holdX, graphicYPos, smallIconSize, smallIconSize, weaponInfo->weaponIcon);
            }

            holdX -= (smallIconSize + pad);
        }

        if (weaponSelectI == weapon_t::WP_CONCUSSION) {
            drewConc = true;
            weaponSelectI = weapon_t::WP_ROCKET_LAUNCHER;
        }
    }

    // Current Center Icon
    cgi_R_SetColor(colorTable[ct_table_t::CT_WHITE]);

    if (weaponData[cg.DataPadWeaponSelect].weaponIcon[0]) {
        weaponInfo_t* weaponInfo;
        CG_RegisterWeapon(cg.DataPadWeaponSelect);
        weaponInfo = &cg_weapons[cg.DataPadWeaponSelect];

        // Draw graphic to show weapon has ammo or no ammo
        if (!CG_WeaponCheck(cg.DataPadWeaponSelect)) {
            CG_DrawPic(centerXPos - (bigIconSize / 2), (graphicYPos - ((bigIconSize - smallIconSize) / 2)) + 10, bigIconSize, bigIconSize,
                       weaponInfo->weaponIconNoAmmo);
        }
        else {
            CG_DrawPic(centerXPos - (bigIconSize / 2), (graphicYPos - ((bigIconSize - smallIconSize) / 2)) + 10, bigIconSize, bigIconSize,
                       weaponInfo->weaponIcon);
        }
    }

    if (cg.DataPadWeaponSelect == weapon_t::WP_CONCUSSION) {
        weaponSelectI = weapon_t::WP_ROCKET_LAUNCHER;
    }
    else {
        weaponSelectI = cg.DataPadWeaponSelect + 1;
    }

    if (weaponSelectI > weapon_t::WP_CONCUSSION) {
        weaponSelectI = weapon_t::WP_SABER;
    }

    // Right side ICONS
    // Work forwards from current icon
    cgi_R_SetColor(colorTable[ct_table_t::CT_WHITE]);
    holdX = centerXPos + (bigIconSize / 2) + bigPad;
    for (iconCnt = 1; iconCnt < (sideRightIconCnt + 1); weaponSelectI++) {
        if (weaponSelectI == weapon_t::WP_CONCUSSION) {
            weaponSelectI++;
        }
        else if (weaponSelectI == weapon_t::WP_ROCKET_LAUNCHER && !drewConc && cg.DataPadWeaponSelect != weapon_t::WP_CONCUSSION) {
            weaponSelectI = weapon_t::WP_CONCUSSION;
        }
        if (weaponSelectI > weapon_t::WP_CONCUSSION) {
            weaponSelectI = weapon_t::WP_SABER;
        }

        if (!(weaponBitFlag & Bit(weaponSelectI))) // Does he have this weapon?
        {
            if (weaponSelectI == weapon_t::WP_CONCUSSION) {
                drewConc = true;
                weaponSelectI = weapon_t::WP_FLECHETTE;
            }
            continue;
        }

        ++iconCnt; // Good icon

        if (weaponData[weaponSelectI].weaponIcon[0]) {
            weaponInfo_t* weaponInfo;
            CG_RegisterWeapon(weaponSelectI);
            weaponInfo = &cg_weapons[weaponSelectI];

            // Draw graphic to show weapon has ammo or no ammo
            if (!CG_WeaponCheck(weaponSelectI)) {
                CG_DrawPic(holdX, graphicYPos, smallIconSize, smallIconSize, weaponInfo->weaponIconNoAmmo);
            }
            else {
                CG_DrawPic(holdX, graphicYPos, smallIconSize, smallIconSize, weaponInfo->weaponIcon);
            }

            holdX += (smallIconSize + pad);
        }
        if (weaponSelectI == weapon_t::WP_CONCUSSION) {
            drewConc = true;
            weaponSelectI = weapon_t::WP_FLECHETTE;
        }
    }

    // Print the weapon description
    cgi_SP_GetStringTextString(Q_Format("SP_INGAME_{}", weaponDesc[cg.DataPadWeaponSelect - FIRST_WEAPON]).c_str(), text, sizeof(text));

    if (text[0]) {
        const short textboxXPos = 40;
        const short textboxYPos = 60;
        const int textboxWidth = 560;
        const int textboxHeight = 300;
        const float textScale = 1.0f;

        CG_DisplayBoxedText(textboxXPos, textboxYPos, textboxWidth, textboxHeight, text, CG_MagicFontToReal(4), textScale, colorTable[ct_table_t::CT_WHITE]);
    }

    cgi_R_SetColor(nullptr);
}

/*
===================
CG_DrawDataPadIconBackground

Draw the proper background graphic for the icons being displayed on the datapad
===================
*/
void CG_DrawDataPadIconBackground(const iconBackground_t backgroundType)
{
    //	const int		graphicXPos = 40;
    //	const int		graphicYPos = 340;
    //	const short		graphicHeight = 60;
    //	const short		graphicWidth = 560;
    //	qhandle_t		background;

    /*
        if (backgroundType == iconBackground_t::ICON_INVENTORY)	// Display inventory background?
        {
            background = cgs.media.inventoryIconBackground;
        }
        else if (backgroundType == iconBackground_t::ICON_WEAPONS)	// Display weapon background?
        {
            background = cgs.media.weaponIconBackground;
        }
        else 	// Display force background?
        {
            background = cgs.media.forceIconBackground;
        }

        cgi_R_SetColor( colorTable[ct_table_t::CT_WHITE] );	// Let the graphic set the color

        CG_DrawPic( graphicXPos,
            graphicYPos+(graphicHeight/2),
            graphicWidth,
            -graphicHeight,
            background);	// Top half

        CG_DrawPic( graphicXPos,
            graphicYPos+(graphicHeight/2),
            graphicWidth,
            graphicHeight,
            background);	// Bottom half

    */
}

/*
===============
SetWeaponSelectTime
===============
*/
void SetWeaponSelectTime(void)
{

    if (((cg.inventorySelectTime + WEAPON_SELECT_TIME) > cg.time) || // The Inventory HUD was currently active to just swap it out with Force HUD
        ((cg.forcepowerSelectTime + WEAPON_SELECT_TIME) > cg.time))  // The Force HUD was currently active to just swap it out with Force HUD
    {
        cg.inventorySelectTime = 0;
        cg.forcepowerSelectTime = 0;
        cg.weaponSelectTime = cg.time + 130.0f;
    }
    else {
        cg.weaponSelectTime = cg.time;
    }
}

/*
===================
CG_DrawWeaponSelect
===================
*/
extern Vehicle_t* G_IsRidingVehicle(gentity_t* ent);
extern bool G_IsRidingTurboVehicle(gentity_t* ent);

void CG_DrawWeaponSelect(void)
{
    weapon_t i;
    int bits;
    int count;
    int smallIconSize, bigIconSize;
    int holdX, x, y, x2, y2, w2, h2, pad;
    int sideLeftIconCnt, sideRightIconCnt;
    int sideMax, holdCount, iconCnt;
    // int		height;
    vec4_t calcColor;
    vec4_t textColor = {.875f, .718f, .121f, 1.0f};
    int yOffset = 0;
    bool isOnVeh = false;
    bool drewConc = false;

    if ((cg.weaponSelectTime + WEAPON_SELECT_TIME) < cg.time) // Time is up for the HUD to display
    {
        return;
    }

    // don't display if dead
    if (cg.predicted_player_state.stats[statIndex_t::STAT_HEALTH] <= 0) {
        return;
    }

    cg.iconSelectTime = cg.weaponSelectTime;

    // showing weapon select clears pickup item display, but not the blend blob
    // cg.itemPickupTime = 0;

    bits = cg.snap->ps.stats[statIndex_t::STAT_WEAPONS];

    // count the number of weapons owned
    count = 0;
    isOnVeh = (G_IsRidingVehicle(cg_entities[0].gent) != nullptr);
    for (i = weapon_t::WP_SABER; i < MAX_PLAYER_WEAPONS; i++) {
        if ((bits & Bit(i)) && (!isOnVeh || i == weapon_t::WP_NONE || i == weapon_t::WP_SABER || i == weapon_t::WP_BLASTER)) {
            count++;
        }
    }

    if (count == 0) // If no weapons, don't display
    {
        return;
    }

    sideMax = 3; // Max number of icons on the side

    // Calculate how many icons will appear to either side of the center one
    holdCount = count - 1; // -1 for the center icon
    if (holdCount == 0)    // No icons to either side
    {
        sideLeftIconCnt = 0;
        sideRightIconCnt = 0;
    }
    else if (count > (2 * sideMax)) // Go to the max on each side
    {
        sideLeftIconCnt = sideMax;
        sideRightIconCnt = sideMax;
    }
    else // Less than max, so do the calc
    {
        sideLeftIconCnt = holdCount / 2;
        sideRightIconCnt = holdCount - sideLeftIconCnt;
    }

    if (cg.weaponSelect == weapon_t::WP_CONCUSSION) {
        i = weapon_t::WP_FLECHETTE;
    }
    else {
        i = cg.weaponSelect - 1;
    }
    if (i < weapon_t::WP_SABER) {
        i = MAX_PLAYER_WEAPONS;
    }

    smallIconSize = 40;
    bigIconSize = 80;
    pad = 12;

    if (!cgi_UI_GetMenuInfo("weaponselecthud", &x2, &y2, &w2, &h2)) {
        return;
    }
    x = 320;
    y = 410;

    // Background
    memcpy(calcColor, colorTable[ct_table_t::CT_WHITE], sizeof(vec4_t));
    calcColor[3] = .60f;
    cgi_R_SetColor(calcColor);

    // Left side ICONS
    cgi_R_SetColor(calcColor);
    // Work backwards from current icon
    holdX = x - ((bigIconSize / 2) + pad + smallIconSize);
    // height = smallIconSize * cg.iconHUDPercent;
    drewConc = false;

    for (iconCnt = 1; iconCnt < (sideLeftIconCnt + 1); i--) {
        if (i == weapon_t::WP_CONCUSSION) {
            i--;
        }
        else if (i == weapon_t::WP_FLECHETTE && !drewConc && cg.weaponSelect != weapon_t::WP_CONCUSSION) {
            i = weapon_t::WP_CONCUSSION;
        }
        if (i < weapon_t::WP_SABER) {
            i = MAX_PLAYER_WEAPONS;
        }

        if (!(bits & Bit(i))) // Does he have this weapon?
        {
            if (i == weapon_t::WP_CONCUSSION) {
                drewConc = true;
                i = weapon_t::WP_ROCKET_LAUNCHER;
            }
            continue;
        }
        if (isOnVeh) {
            if (i != weapon_t::WP_NONE && i != weapon_t::WP_SABER && i != weapon_t::WP_BLASTER) {
                if (i == weapon_t::WP_CONCUSSION) {
                    drewConc = true;
                    i = weapon_t::WP_ROCKET_LAUNCHER;
                }
                continue; // Don't draw anything else if on a vehicle
            }
        }

        ++iconCnt; // Good icon

        if (weaponData[i].weaponIcon[0]) {
            weaponInfo_t* weaponInfo;
            CG_RegisterWeapon(i);
            weaponInfo = &cg_weapons[i];

            if (!CG_WeaponCheck(i)) {
                CG_DrawPic(holdX, y + 10 + yOffset, smallIconSize, smallIconSize, weaponInfo->weaponIconNoAmmo);
            }
            else {
                CG_DrawPic(holdX, y + 10 + yOffset, smallIconSize, smallIconSize, weaponInfo->weaponIcon);
            }

            holdX -= (smallIconSize + pad);
        }
        if (i == weapon_t::WP_CONCUSSION) {
            drewConc = true;
            i = weapon_t::WP_ROCKET_LAUNCHER;
        }
    }

    // Current Center Icon
    // height = bigIconSize * cg.iconHUDPercent;
    cgi_R_SetColor(nullptr);
    if (weaponData[cg.weaponSelect].weaponIcon[0]) {
        weaponInfo_t* weaponInfo;
        CG_RegisterWeapon(cg.weaponSelect);
        weaponInfo = &cg_weapons[cg.weaponSelect];

        if (!CG_WeaponCheck(cg.weaponSelect)) {
            CG_DrawPic(x - (bigIconSize / 2), (y - ((bigIconSize - smallIconSize) / 2)) + 10 + yOffset, bigIconSize, bigIconSize, weaponInfo->weaponIconNoAmmo);
        }
        else {
            CG_DrawPic(x - (bigIconSize / 2), (y - ((bigIconSize - smallIconSize) / 2)) + 10 + yOffset, bigIconSize, bigIconSize, weaponInfo->weaponIcon);
        }
    }

    if (cg.weaponSelect == weapon_t::WP_CONCUSSION) {
        i = weapon_t::WP_ROCKET_LAUNCHER;
    }
    else {
        i = cg.weaponSelect + 1;
    }
    if (i > MAX_PLAYER_WEAPONS) {
        i = weapon_t::WP_SABER;
    }

    // Right side ICONS
    // Work forwards from current icon
    cgi_R_SetColor(calcColor);
    holdX = x + (bigIconSize / 2) + pad;
    // height = smallIconSize * cg.iconHUDPercent;
    drewConc = false;
    for (iconCnt = 1; iconCnt < (sideRightIconCnt + 1); i++) {
        if (i == weapon_t::WP_CONCUSSION) {
            i++;
        }
        else if (i == weapon_t::WP_ROCKET_LAUNCHER && !drewConc && cg.weaponSelect != weapon_t::WP_CONCUSSION) {
            i = weapon_t::WP_CONCUSSION;
        }
        if (i > MAX_PLAYER_WEAPONS) {
            i = weapon_t::WP_SABER;
        }

        if (!(bits & Bit(i))) // Does he have this weapon?
        {
            if (i == weapon_t::WP_CONCUSSION) {
                drewConc = true;
                i = weapon_t::WP_FLECHETTE;
            }
            continue;
        }
        if (isOnVeh) {
            if (i != weapon_t::WP_NONE && i != weapon_t::WP_SABER && i != weapon_t::WP_BLASTER) {
                if (i == weapon_t::WP_CONCUSSION) {
                    drewConc = true;
                    i = weapon_t::WP_FLECHETTE;
                }
                continue; // Don't draw anything else if on a vehicle
            }
        }

        ++iconCnt; // Good icon

        if (weaponData[i].weaponIcon[0]) {
            weaponInfo_t* weaponInfo;
            CG_RegisterWeapon(i);
            weaponInfo = &cg_weapons[i];
            // No ammo for this weapon?
            if (!CG_WeaponCheck(i)) {
                CG_DrawPic(holdX, y + 10 + yOffset, smallIconSize, smallIconSize, weaponInfo->weaponIconNoAmmo);
            }
            else {
                CG_DrawPic(holdX, y + 10 + yOffset, smallIconSize, smallIconSize, weaponInfo->weaponIcon);
            }

            holdX += (smallIconSize + pad);
        }
        if (i == weapon_t::WP_CONCUSSION) {
            drewConc = true;
            i = weapon_t::WP_FLECHETTE;
        }
    }

    gitem_t* item = cg_weapons[cg.weaponSelect].item;

    // draw the selected name
    if (item && item->classname && item->classname[0]) {
        char text[1024];

        if (cgi_SP_GetStringTextString(Q_Format("SP_INGAME_{}", item->classname).c_str(), text, sizeof(text))) {
            int w = cgi_R_Font_StrLenPixels(text, cgs.media.qhFontSmall, 1.0f);
            int x = (SCREEN_WIDTH - w) / 2;
            cgi_R_Font_DrawString(x, (SCREEN_HEIGHT - 24) + yOffset, text, textColor, cgs.media.qhFontSmall, -1, 1.0f);
        }
    }

    cgi_R_SetColor(nullptr);
}

/*
===============
CG_WeaponSelectable
===============
*/
bool CG_WeaponSelectable(weapon_t i, weapon_t original, bool dpMode)
{
    int usage_for_weap;

    if (i > MAX_PLAYER_WEAPONS) {
#ifndef FINAL_BUILD
        Q_Println("CG_WeaponSelectable() passed illegal index of {}!", i);
#endif
        return false;
    }

    if (cg.weaponSelectTime + 200 > cg.time) { // TEMP standard weapon cycle debounce for E3 because G2 can't keep up with fast weapon changes
        return false;
    }

    // FIXME: this doesn't work below, can still cycle too fast!
    if (original == weapon_t::WP_SABER && cg.weaponSelectTime + 500 > cg.time) { // when switch to lightsaber, have to stay there for at least half a second!
        return false;
    }

    if (G_IsRidingVehicle(cg_entities[0].gent)) {
        if (G_IsRidingTurboVehicle(cg_entities[0].gent) || (i != weapon_t::WP_NONE && i != weapon_t::WP_SABER && i != weapon_t::WP_BLASTER)) {
            return false;
        }
    }

    if ((weaponData[i].ammoIndex != ammo_t::AMMO_NONE) && !dpMode) { // weapon uses ammo, see if we have any
        usage_for_weap = weaponData[i].energyPerShot < weaponData[i].altEnergyPerShot ? weaponData[i].energyPerShot : weaponData[i].altEnergyPerShot;

        if (cg.snap->ps.ammo[weaponData[i].ammoIndex] - usage_for_weap < 0) {
            if (i != weapon_t::WP_DET_PACK) // detpack can be switched to...should possibly check if there are any stuck to a wall somewhere?
            {
                // This weapon doesn't have enough ammo to shoot either the main or the alt-fire
                return false;
            }
        }
    }

    if (!(cg.snap->ps.stats[statIndex_t::STAT_WEAPONS] & Bit(i))) {
        // Don't have this weapon to start with.
        return false;
    }

    return true;
}

void CG_ToggleATSTWeapon(void)
{
    if (cg.weaponSelect == weapon_t::WP_ATST_MAIN) {
        cg.weaponSelect = weapon_t::WP_ATST_SIDE;
    }
    else {
        cg.weaponSelect = weapon_t::WP_ATST_MAIN;
    }
    //	cg.weaponSelectTime = cg.time;
    SetWeaponSelectTime();
}

void CG_PlayerLockedWeaponSpeech(int jumping)
{
    extern bool Q3_TaskIDPending(gentity_t * ent, taskID_t taskType);
    static int speechDebounceTime = 0;
    if (!in_camera) {                                                          // not in a cinematic
        if (speechDebounceTime < cg.time) {                                    // spoke more than 3 seconds ago
            if (!Q3_TaskIDPending(&g_entities[0], taskID_t::TID_CHAN_VOICE)) { // not waiting on a scripted sound to finish
                if (!jumping) {
                    if (Q_flrand(0.0f, 1.0f) > 0.5) {
                        G_SoundOnEnt(player, sound::SoundClass::Voice, sound::Slot::Voice, Q_Format("sound/chars/kyle/09kyk015.wav").c_str());
                    }
                    else {
                        G_SoundOnEnt(player, sound::SoundClass::Voice, sound::Slot::Voice, Q_Format("sound/chars/kyle/09kyk016.wav").c_str());
                    }
                }
                else {
                    G_SoundOnEnt(player, sound::SoundClass::Voice, sound::Slot::Voice, Q_Format("sound/chars/kyle/16kyk007.wav").c_str());
                }
                speechDebounceTime = cg.time + 3000;
            }
        }
    }
}
/*
===============
CG_NextWeapon_f
===============
*/
void CG_NextWeapon_f(void)
{
    int i;
    weapon_t original;

    if (!cg.snap) {
        return;
    }
    /*
    if ( Any( cg.snap->ps.pm_flags & PMF_FOLLOW ) ) {
        return;
    }
    */

    if (Any(g_entities[0].flags & gentityFlags_t::FL_LOCK_PLAYER_WEAPONS)) {
        CG_PlayerLockedWeaponSpeech(false);
        return;
    }

    if (g_entities[0].client && g_entities[0].client->NPC_class == class_t::CLASS_ATST) {
        CG_ToggleATSTWeapon();
        return;
    }

    if (Any(cg.snap->ps.eFlags & entityFlags_t::EF_LOCKED_TO_WEAPON)) {
        // can't do any sort of weapon switching when in the emplaced gun
        return;
    }

    if (cg.snap->ps.viewEntity) {
        // yeah, probably need a better check here
        if (g_entities[cg.snap->ps.viewEntity].client && (g_entities[cg.snap->ps.viewEntity].client->NPC_class == class_t::CLASS_R5D2 ||
                                                          g_entities[cg.snap->ps.viewEntity].client->NPC_class == class_t::CLASS_R2D2 ||
                                                          g_entities[cg.snap->ps.viewEntity].client->NPC_class == class_t::CLASS_MOUSE)) {
            return;
        }
    }

    original = cg.weaponSelect;

    weapon_t firstWeapon = FIRST_WEAPON;
    if (G_IsRidingVehicle(&g_entities[cg.snap->ps.viewEntity])) {
        firstWeapon = weapon_t::WP_NONE; // include WP_NONE here
    }

    for (i = 0; i <= std::to_underlying(MAX_PLAYER_WEAPONS); i++) {

        //*SIGH*... Hack to put concussion rifle before rocketlauncher
        if (cg.weaponSelect == weapon_t::WP_FLECHETTE) {
            cg.weaponSelect = weapon_t::WP_CONCUSSION;
        }
        else if (cg.weaponSelect == weapon_t::WP_CONCUSSION) {
            cg.weaponSelect = weapon_t::WP_ROCKET_LAUNCHER;
        }
        else if (cg.weaponSelect == weapon_t::WP_DET_PACK) {
            cg.weaponSelect = firstWeapon;
        }
        else {
            cg.weaponSelect++;
        }

        if (cg.weaponSelect < firstWeapon || cg.weaponSelect > MAX_PLAYER_WEAPONS) {
            cg.weaponSelect = firstWeapon;
        }

        if (CG_WeaponSelectable(cg.weaponSelect, original, false)) {
            //			cg.weaponSelectTime = cg.time;
            SetWeaponSelectTime();
            return;
        }
    }

    cg.weaponSelect = original;
}

/*
===============
CG_DPNextWeapon_f
===============
*/
void CG_DPNextWeapon_f(void)
{
    int i;
    weapon_t original;

    if (!cg.snap) {
        return;
    }
    /*
    if ( Any( cg.snap->ps.pm_flags & PMF_FOLLOW ) ) {
        return;
    }
    */

    original = cg.DataPadWeaponSelect;

    for (i = 0; i <= std::to_underlying(MAX_PLAYER_WEAPONS); i++) {

        //*SIGH*... Hack to put concussion rifle before rocketlauncher
        if (cg.DataPadWeaponSelect == weapon_t::WP_FLECHETTE) {
            cg.DataPadWeaponSelect = weapon_t::WP_CONCUSSION;
        }
        else if (cg.DataPadWeaponSelect == weapon_t::WP_CONCUSSION) {
            cg.DataPadWeaponSelect = weapon_t::WP_ROCKET_LAUNCHER;
        }
        else if (cg.DataPadWeaponSelect == weapon_t::WP_DET_PACK) {
            cg.DataPadWeaponSelect = FIRST_WEAPON;
        }
        else {
            cg.DataPadWeaponSelect++;
        }

        if (cg.DataPadWeaponSelect < FIRST_WEAPON || cg.DataPadWeaponSelect > MAX_PLAYER_WEAPONS) {
            cg.DataPadWeaponSelect = FIRST_WEAPON;
        }

        if (CG_WeaponSelectable(cg.DataPadWeaponSelect, original, true)) {
            return;
        }
    }

    cg.DataPadWeaponSelect = original;
}

/*
===============
CG_DPPrevWeapon_f
===============
*/
void CG_DPPrevWeapon_f(void)
{
    int i;
    weapon_t original;

    if (!cg.snap) {
        return;
    }

    /*
    if ( Any( cg.snap->ps.pm_flags & PMF_FOLLOW ) )
    {
        return;
    }
    */

    original = cg.DataPadWeaponSelect;

    for (i = 0; i <= std::to_underlying(MAX_PLAYER_WEAPONS); i++) {

        //*SIGH*... Hack to put concussion rifle before rocketlauncher
        if (cg.DataPadWeaponSelect == weapon_t::WP_ROCKET_LAUNCHER) {
            cg.DataPadWeaponSelect = weapon_t::WP_CONCUSSION;
        }
        else if (cg.DataPadWeaponSelect == weapon_t::WP_CONCUSSION) {
            cg.DataPadWeaponSelect = weapon_t::WP_FLECHETTE;
        }
        else if (cg.DataPadWeaponSelect == weapon_t::WP_MELEE) {
            cg.DataPadWeaponSelect = weapon_t::WP_DET_PACK;
        }
        else {
            cg.DataPadWeaponSelect--;
        }

        if (cg.DataPadWeaponSelect < FIRST_WEAPON || cg.DataPadWeaponSelect > MAX_PLAYER_WEAPONS) {
            cg.DataPadWeaponSelect = MAX_PLAYER_WEAPONS;
        }

        if (CG_WeaponSelectable(cg.DataPadWeaponSelect, original, true)) {
            return;
        }
    }

    cg.DataPadWeaponSelect = original;
}

/*
===============
CG_PrevWeapon_f
===============
*/
void CG_PrevWeapon_f(void)
{
    int i;
    weapon_t original;

    if (!cg.snap) {
        return;
    }
    /*
    if ( Any( cg.snap->ps.pm_flags & PMF_FOLLOW ) ) {
        return;
    }
    */

    if (Any(g_entities[0].flags & gentityFlags_t::FL_LOCK_PLAYER_WEAPONS)) {
        CG_PlayerLockedWeaponSpeech(false);
        return;
    }

    if (g_entities[0].client && g_entities[0].client->NPC_class == class_t::CLASS_ATST) {
        CG_ToggleATSTWeapon();
        return;
    }

    if (Any(cg.snap->ps.eFlags & entityFlags_t::EF_LOCKED_TO_WEAPON)) {
        // can't do any sort of weapon switching when in the emplaced gun
        return;
    }

    if (cg.snap->ps.viewEntity) {
        // yeah, probably need a better check here
        if (g_entities[cg.snap->ps.viewEntity].client && (g_entities[cg.snap->ps.viewEntity].client->NPC_class == class_t::CLASS_R5D2 ||
                                                          g_entities[cg.snap->ps.viewEntity].client->NPC_class == class_t::CLASS_R2D2 ||
                                                          g_entities[cg.snap->ps.viewEntity].client->NPC_class == class_t::CLASS_MOUSE)) {
            return;
        }
    }

    original = cg.weaponSelect;

    weapon_t firstWeapon = FIRST_WEAPON;
    if (G_IsRidingVehicle(&g_entities[cg.snap->ps.viewEntity])) {
        firstWeapon = weapon_t::WP_NONE; // include WP_NONE here
    }

    for (i = 0; i <= std::to_underlying(MAX_PLAYER_WEAPONS); i++) {

        //*SIGH*... Hack to put concussion rifle before rocketlauncher
        if (cg.weaponSelect == weapon_t::WP_ROCKET_LAUNCHER) {
            cg.weaponSelect = weapon_t::WP_CONCUSSION;
        }
        else if (cg.weaponSelect == weapon_t::WP_CONCUSSION) {
            cg.weaponSelect = weapon_t::WP_FLECHETTE;
        }
        else if (cg.weaponSelect == weapon_t::WP_MELEE) {
            cg.weaponSelect = weapon_t::WP_DET_PACK;
        }
        else {
            cg.weaponSelect--;
        }

        if (cg.weaponSelect < firstWeapon || cg.weaponSelect > MAX_PLAYER_WEAPONS) {
            cg.weaponSelect = MAX_PLAYER_WEAPONS;
        }

        if (CG_WeaponSelectable(cg.weaponSelect, original, false)) {
            SetWeaponSelectTime();
            //			cg.weaponSelectTime = cg.time;
            return;
        }
    }

    cg.weaponSelect = original;
}

/*
void CG_ChangeWeapon( weapon_t num )

  Meant to be called from the normal game, so checks the game-side weapon inventory data
*/
void CG_ChangeWeapon(weapon_t num)
{
    gentity_t* player = &g_entities[0];

    if (num < weapon_t::WP_NONE || num >= weapon_t::WP_NUM_WEAPONS) {
        return;
    }

    if (Any(player->flags & gentityFlags_t::FL_LOCK_PLAYER_WEAPONS)) {
        CG_PlayerLockedWeaponSpeech(false);
        return;
    }

    if (player->client != nullptr && !(player->client->ps.stats[statIndex_t::STAT_WEAPONS] & Bit(num))) {
        return; // don't have the weapon
    }

    // because we don't have an empty hand model for the thermal, don't allow selecting that weapon if it has no ammo
    if (num == weapon_t::WP_THERMAL) {
        if (cg.snap && cg.snap->ps.ammo[ammo_t::AMMO_THERMAL] <= 0) {
            return;
        }
    }

    // because we don't have an empty hand model for the thermal, don't allow selecting that weapon if it has no ammo
    if (num == weapon_t::WP_TRIP_MINE) {
        if (cg.snap && cg.snap->ps.ammo[ammo_t::AMMO_TRIPMINE] <= 0) {
            return;
        }
    }

    SetWeaponSelectTime();
    //	cg.weaponSelectTime = cg.time;
    cg.weaponSelect = num;
}

/*
===============
CG_Weapon_f
===============
*/
void CG_Weapon_f(void)
{
    weapon_t num;

    if (cg.weaponSelectTime + 200 > cg.time) {
        return;
    }

    if (!cg.snap) {
        return;
    }
    /*
    if ( Any( cg.snap->ps.pm_flags & PMF_FOLLOW ) ) {
        return;
    }
    */

    if (Any(g_entities[0].flags & gentityFlags_t::FL_LOCK_PLAYER_WEAPONS)) {
        CG_PlayerLockedWeaponSpeech(false);
        return;
    }

    if (g_entities[0].client && g_entities[0].client->NPC_class == class_t::CLASS_ATST) {
        CG_ToggleATSTWeapon();
        return;
    }

    if (Any(cg.snap->ps.eFlags & entityFlags_t::EF_LOCKED_TO_WEAPON)) {
        // can't do any sort of weapon switching when in the emplaced gun
        return;
    }

    if (cg.snap->ps.viewEntity) {
        // yeah, probably need a better check here
        if (g_entities[cg.snap->ps.viewEntity].client && (g_entities[cg.snap->ps.viewEntity].client->NPC_class == class_t::CLASS_R5D2 ||
                                                          g_entities[cg.snap->ps.viewEntity].client->NPC_class == class_t::CLASS_R2D2 ||
                                                          g_entities[cg.snap->ps.viewEntity].client->NPC_class == class_t::CLASS_MOUSE)) {
            return;
        }
    }

    num = static_cast<weapon_t>(atoi(CG_Argv(1)));

    if (num < weapon_t::WP_NONE || num >= weapon_t::WP_NUM_WEAPONS) {
        return;
    }

    if (num == weapon_t::WP_SABER) {                                      // lightsaber
        if (!(cg.snap->ps.stats[statIndex_t::STAT_WEAPONS] & Bit(num))) { // don't have saber, try stun baton
            if ((cg.snap->ps.stats[statIndex_t::STAT_WEAPONS] & Bit(weapon_t::WP_STUN_BATON))) {
                num = weapon_t::WP_STUN_BATON;
            }
            else { // don't have stun baton, use fists
                num = weapon_t::WP_MELEE;
            }
        }
        else if (num == cg.snap->ps.weapon) { // already have it up, let's try to toggle it
            if (!in_camera) {                 // player can't activate/deactivate saber when in a cinematic
                // can't toggle it if not holding it and not controlling it or dead
                if (cg.predicted_player_state.stats[statIndex_t::STAT_HEALTH] > 0 &&
                    (!cg_entities[0].gent->client->ps.saberInFlight || g_entities[cg_entities[0].gent->client->ps.saberEntityNum].s.pos.trType ==
                                                                           trType_t::TR_LINEAR)) { // it's either in-hand or it's under telekinetic control
                    if (cg_entities[0].gent->client->ps.SaberActive()) {                           // a saber is on
                        if (cg_entities[0].gent->client->ps.dualSabers &&
                            cg_entities[0].gent->client->ps.saber[1].Active()) { // 2nd saber is on, turn it off, too
                            cg_entities[0].gent->client->ps.saber[1].Deactivate();
                        }
                        cg_entities[0].gent->client->ps.saber[0].Deactivate();
                        if (cg_entities[0].gent->client->ps.saberInFlight) { // play it on the saber
                            CG_SetSoundPosition(cg_entities[0].gent->client->ps.saberEntityNum,
                                                g_entities[cg_entities[0].gent->client->ps.saberEntityNum].currentOrigin);
                            CG_StartSound(nullptr, cg_entities[0].gent->client->ps.saberEntityNum, sound::SoundClass::Saber, sound::Slot::None,
                                          cgs.sound_precache[cg_entities[0].gent->client->ps.saber[0].soundOff]);
                        }
                        else {
                            CG_StartSound(nullptr, cg.snap->ps.clientNum, sound::SoundClass::Saber, sound::Slot::None,
                                          cgs.sound_precache[cg_entities[0].gent->client->ps.saber[0].soundOff]);
                        }
                    }
                    else { // turn them both on
                        cg_entities[0].gent->client->ps.SaberActivate();
                    }
                }
            }
        }
    }
    else if (num >= weapon_t::WP_THERMAL && num <= weapon_t::WP_DET_PACK) // these weapons cycle
    {
        weapon_t weap;
        int i = 0;

        if (cg.snap->ps.weapon >= weapon_t::WP_THERMAL && cg.snap->ps.weapon <= weapon_t::WP_DET_PACK) {
            // already in cycle range so start with next cycle item
            weap = cg.snap->ps.weapon + 1;
        }
        else {
            // not in cycle range, so start with thermal detonator
            weap = weapon_t::WP_THERMAL;
        }

        // prevent an endless loop
        while (i <= 4) {
            if (weap > weapon_t::WP_DET_PACK) {
                weap = weapon_t::WP_THERMAL;
            }

            if (cg.snap->ps.ammo[weaponData[weap].ammoIndex] > 0 || weap == weapon_t::WP_DET_PACK) {
                if (CG_WeaponSelectable(weap, cg.snap->ps.weapon, false)) {
                    num = weap;
                    break;
                }
            }

            weap++;
            i++;
        }
    }

    if (!CG_WeaponSelectable(num, cg.snap->ps.weapon, false)) {
        return;
    }

    SetWeaponSelectTime();
    //	cg.weaponSelectTime = cg.time;
    cg.weaponSelect = num;
}

/*
===================
CG_OutOfAmmoChange

The current weapon has just run out of ammo
===================
*/
void CG_OutOfAmmoChange(void)
{
    weapon_t i;
    weapon_t original;

    if (cg.weaponSelectTime + 200 > cg.time)
        return;

    if (g_entities[0].client && g_entities[0].client->NPC_class == class_t::CLASS_ATST) {
        CG_ToggleATSTWeapon();
        return;
    }

    original = cg.weaponSelect;

    for (i = weapon_t::WP_ROCKET_LAUNCHER; i > weapon_t::WP_NONE; i--) {
        // We don't want the emplaced, melee, or explosive devices here
        if (original != i && CG_WeaponSelectable(i, original, false)) {
            SetWeaponSelectTime();
            cg.weaponSelect = i;
            break;
        }
    }

    if (cg_autoswitch.integer != 1) {
        // didn't have that, so try these. Start with thermal...
        for (i = weapon_t::WP_THERMAL; i <= weapon_t::WP_DET_PACK; i++) {
            // We don't want the emplaced, or melee here
            if (original != i && CG_WeaponSelectable(i, original, false)) {
                if (i == weapon_t::WP_DET_PACK && cg.snap->ps.ammo[weaponData[i].ammoIndex] <= 0) {
                    // crap, no point in switching to this
                }
                else {
                    SetWeaponSelectTime();
                    cg.weaponSelect = i;
                    break;
                }
            }
        }
    }

    // try stun baton as a last ditch effort
    if (CG_WeaponSelectable(weapon_t::WP_STUN_BATON, original, false)) {
        SetWeaponSelectTime();
        cg.weaponSelect = weapon_t::WP_STUN_BATON;
    }
}

/*
===================================================================================================

WEAPON EVENTS

===================================================================================================
*/

/*
================
CG_FireWeapon

Caused by an EV_FIRE_WEAPON event
================
*/
void CG_FireWeapon(centity_t* cent, bool alt_fire)
{
    entityState_t* ent;
    // weaponInfo_t	*weap;

    ent = &cent->currentState;
    if (ent->weapon == weapon_t::WP_NONE) {
        return;
    }
    if (ent->weapon >= weapon_t::WP_NUM_WEAPONS) {
        Q_Error(errorParm_t::ERR_DROP, "CG_FireWeapon: ent->weapon >= WP_NUM_WEAPONS");
        return;
    }

    // the player's own shot shakes his gamepad
    if (ent->number == 0) {
        CG_Rumble(alt_fire ? cg_rumble::kAltShot : cg_rumble::kShot);
    }
    if (ent->weapon == weapon_t::WP_TUSKEN_RIFLE && cent->gent->client) {
        if (cent->gent->client->ps.torsoAnim == animNumber_t::BOTH_TUSKENATTACK1 || cent->gent->client->ps.torsoAnim == animNumber_t::BOTH_TUSKENATTACK2 ||
            cent->gent->client->ps.torsoAnim == animNumber_t::BOTH_TUSKENATTACK3 || cent->gent->client->ps.torsoAnim == animNumber_t::BOTH_TUSKENLUNGE1) {
            return;
        }
    }

    // weap = &cg_weapons[ ent->weapon ];

    // mark the entity as muzzle flashing, so when it is added it will
    // append the flash to the weapon model
    cent->muzzleFlashTime = cg.time;
    cent->altFire = alt_fire;

    // lightning type guns only does this this on initial press
    if (ent->weapon == weapon_t::WP_SABER) {
        if (cent->pe.lightningFiring) {
            /*			if ( ent->weapon == WP_DREADNOUGHT )
                        {
                            cgi_FF_EnsureFX( fffx_Laser3 );
                        }
            */
            return;
        }
    }

    // Do overcharge sound that get's added to the top
    /*	if (( ent->powerups & ( 1<<PW_WEAPON_OVERCHARGE )))
        {
            if ( alt_fire )
            {
                switch( ent->weapon )
                {
                case weapon_t::WP_THERMAL:
                case weapon_t::WP_DET_PACK:
                case weapon_t::WP_TRIP_MINE:
                case weapon_t::WP_ROCKET_LAUNCHER:
                case weapon_t::WP_FLECHETTE:
                    // these weapon fires don't overcharge
                    break;

                case weapon_t::WP_BLASTER:
                    CG_StartSound(nullptr, ent->number, sound::SoundClass::Weapon, sound::Slot::None, cgs.media.overchargeFastSound);
                    break;

                default:
                    CG_StartSound(nullptr, ent->number, sound::SoundClass::Weapon, sound::Slot::None, cgs.media.overchargeSlowSound);
                    break;
                }
            }
            else
            {
                switch( ent->weapon )
                {
                case weapon_t::WP_THERMAL:
                case weapon_t::WP_DET_PACK:
                case weapon_t::WP_TRIP_MINE:
                case weapon_t::WP_ROCKET_LAUNCHER:
                    // these weapon fires don't overcharge
                    break;

                case weapon_t::WP_REPEATER:
                    CG_StartSound(nullptr, ent->number, sound::SoundClass::Weapon, sound::Slot::None, cgs.media.overchargeFastSound);
                    break;

                default:
                    CG_StartSound(nullptr, ent->number, sound::SoundClass::Weapon, sound::Slot::None, cgs.media.overchargeSlowSound);
                    break;
                }
            }
        }*/
}

/*
=================
CG_BounceEffect

Caused by an EV_BOUNCE | EV_BOUNCE_HALF event
=================
*/
void CG_BounceEffect(centity_t* cent, weapon_t weapon, vec3_t origin, vec3_t normal)
{
    switch (weapon) {
    case weapon_t::WP_THERMAL:
        if (Q_irand(0, 1)) {
            CG_StartSound(origin, ENTITYNUM_WORLD, sound::SoundClass::Weapon, sound::Slot::None, cgs.media.grenadeBounce1);
        }
        else {
            CG_StartSound(origin, ENTITYNUM_WORLD, sound::SoundClass::Weapon, sound::Slot::None, cgs.media.grenadeBounce2);
        }
        break;

    case weapon_t::WP_BOWCASTER:
        theFxScheduler.PlayEffect(cgs.effects.bowcasterBounceEffect, origin, normal);
        break;

    case weapon_t::WP_FLECHETTE:
        theFxScheduler.PlayEffect("flechette/ricochet", origin, normal);
        break;

    default:
        if (Q_irand(0, 1)) {
            CG_StartSound(origin, ENTITYNUM_WORLD, sound::SoundClass::Weapon, sound::Slot::None, cgs.media.grenadeBounce1);
        }
        else {
            CG_StartSound(origin, ENTITYNUM_WORLD, sound::SoundClass::Weapon, sound::Slot::None, cgs.media.grenadeBounce2);
        }
        break;
    }
}

//----------------------------------------------------------------------
void CG_MissileStick(centity_t* cent, weapon_t weapon, vec3_t position)
//----------------------------------------------------------------------
{
    sfxHandle_t snd = 0;

    switch (weapon) {
    case weapon_t::WP_FLECHETTE:
        snd = cgs.media.flechetteStickSound;
        break;

    case weapon_t::WP_DET_PACK:
        snd = cgs.media.detPackStickSound;
        break;

    case weapon_t::WP_TRIP_MINE:
        snd = cgs.media.tripMineStickSound;
        break;
    default:
        break;
    }

    if (snd) {
        CG_StartSound(nullptr, cent->currentState.number, sound::SoundClass::World, sound::Slot::None, snd);
    }
}

bool CG_VehicleWeaponImpact(centity_t* cent)
{ // see if this is a missile entity that's owned by a vehicle and should do a special, overridden impact effect
    if (cent->currentState.otherEntityNum2 && g_vehWeaponInfo[cent->currentState.otherEntityNum2].iImpactFX) { // missile is from a special vehWeapon
        CG_PlayEffectID(g_vehWeaponInfo[cent->currentState.otherEntityNum2].iImpactFX, cent->lerpOrigin, cent->gent->pos1);
        return true;
    }
    return false;
}

/*
=================
CG_MissileHitWall

Caused by an EV_MISSILE_MISS event, or directly by local bullet tracing
=================
*/
void CG_MissileHitWall(centity_t* cent, weapon_t weapon, vec3_t origin, vec3_t dir, bool altFire)
{
    int parm;

    switch (weapon) {
    case weapon_t::WP_BRYAR_PISTOL:
    case weapon_t::WP_BLASTER_PISTOL:
    case weapon_t::WP_JAWA:
        if (altFire) {
            parm = 0;

            if (cent->gent) {
                parm += cent->gent->count;
            }

            FX_BryarAltHitWall(origin, dir, parm);
        }
        else {
            FX_BryarHitWall(origin, dir);
        }
        break;

    case weapon_t::WP_BLASTER:
        FX_BlasterWeaponHitWall(origin, dir);
        break;

    case weapon_t::WP_BOWCASTER:
        FX_BowcasterHitWall(origin, dir);
        break;

    case weapon_t::WP_REPEATER:
        if (altFire) {
            FX_RepeaterAltHitWall(origin, dir);
        }
        else {
            FX_RepeaterHitWall(origin, dir);
        }
        break;

    case weapon_t::WP_DEMP2:
        if (altFire) {
        }
        else {
            FX_DEMP2_HitWall(origin, dir);
        }
        break;

    case weapon_t::WP_FLECHETTE:
        if (altFire) {
            theFxScheduler.PlayEffect("flechette/alt_blow", origin, dir);
        }
        else {
            FX_FlechetteWeaponHitWall(origin, dir);
        }
        break;

    case weapon_t::WP_ROCKET_LAUNCHER:
        FX_RocketHitWall(origin, dir);
        break;

    case weapon_t::WP_CONCUSSION:
        FX_ConcHitWall(origin, dir);
        break;

    case weapon_t::WP_THERMAL:
        theFxScheduler.PlayEffect("thermal/explosion", origin, dir);
        theFxScheduler.PlayEffect("thermal/shockwave", origin);
        break;

    case weapon_t::WP_EMPLACED_GUN:
        FX_EmplacedHitWall(origin, dir, (cent->gent && cent->gent->alt_fire));
        break;

    case weapon_t::WP_ATST_MAIN:
        FX_ATSTMainHitWall(origin, dir);
        break;

    case weapon_t::WP_ATST_SIDE:
        if (altFire) {
            theFxScheduler.PlayEffect("atst/side_alt_explosion", origin, dir);
        }
        else {
            theFxScheduler.PlayEffect("atst/side_main_impact", origin, dir);
        }
        break;

    case weapon_t::WP_TRIP_MINE:
        theFxScheduler.PlayEffect("tripmine/explosion", origin, dir);
        break;

    case weapon_t::WP_DET_PACK:
        theFxScheduler.PlayEffect("detpack/explosion", origin, dir);
        break;

    case weapon_t::WP_TURRET:
        theFxScheduler.PlayEffect("turret/wall_impact", origin, dir);
        break;

    case weapon_t::WP_TUSKEN_RIFLE:
        FX_TuskenShotWeaponHitWall(origin, dir);
        break;

    case weapon_t::WP_NOGHRI_STICK:
        FX_NoghriShotWeaponHitWall(origin, dir);
        break;
    default:
        break;
    }
}

/*
-------------------------
CG_MissileHitPlayer
-------------------------
*/

void CG_MissileHitPlayer(centity_t* cent, weapon_t weapon, vec3_t origin, vec3_t dir, bool altFire)
{
    gentity_t* other = nullptr;
    bool humanoid = true;

    if (cent->gent) {
        other = &g_entities[cent->gent->s.otherEntityNum];
        if (other->client) {
            class_t npc_class = other->client->NPC_class;
            // check for all droids, maybe check for certain monsters if they're considered non-humanoid..?
            if (npc_class == class_t::CLASS_SEEKER || npc_class == class_t::CLASS_PROBE || npc_class == class_t::CLASS_MOUSE ||
                npc_class == class_t::CLASS_GONK || npc_class == class_t::CLASS_R2D2 || npc_class == class_t::CLASS_R5D2 ||
                npc_class == class_t::CLASS_PROTOCOL || npc_class == class_t::CLASS_MARK1 || npc_class == class_t::CLASS_MARK2 ||
                npc_class == class_t::CLASS_INTERROGATOR || npc_class == class_t::CLASS_ATST || npc_class == class_t::CLASS_SENTRY) {
                humanoid = false;
            }
        }
    }

    switch (weapon) {
    case weapon_t::WP_BRYAR_PISTOL:
    case weapon_t::WP_BLASTER_PISTOL:
    case weapon_t::WP_JAWA:
        if (altFire) {
            FX_BryarAltHitPlayer(origin, dir, humanoid);
        }
        else {
            FX_BryarHitPlayer(origin, dir, humanoid);
        }
        break;

    case weapon_t::WP_BLASTER:
        FX_BlasterWeaponHitPlayer(other, origin, dir, humanoid);
        break;

    case weapon_t::WP_BOWCASTER:
        FX_BowcasterHitPlayer(origin, dir, humanoid);
        break;

    case weapon_t::WP_REPEATER:
        if (altFire) {
            FX_RepeaterAltHitPlayer(origin, dir, humanoid);
        }
        else {
            FX_RepeaterHitPlayer(origin, dir, humanoid);
        }
        break;

    case weapon_t::WP_DEMP2:
        if (!altFire) {
            FX_DEMP2_HitPlayer(origin, dir, humanoid);
        }

        // Do a full body effect here for some more feedback
        if (other && other->client) {
            other->s.powerups |= Bit(powerup_t::PW_SHOCKED);
            other->client->ps.powerups[powerup_t::PW_SHOCKED] = cg.time + 1000;
        }
        break;

    case weapon_t::WP_FLECHETTE:
        if (altFire) {
            theFxScheduler.PlayEffect("flechette/alt_blow", origin, dir);
        }
        else {
            FX_FlechetteWeaponHitPlayer(origin, dir, humanoid);
        }
        break;

    case weapon_t::WP_ROCKET_LAUNCHER:
        FX_RocketHitPlayer(origin, dir, humanoid);
        break;

    case weapon_t::WP_CONCUSSION:
        FX_ConcHitPlayer(origin, dir, humanoid);
        break;

    case weapon_t::WP_THERMAL:
        theFxScheduler.PlayEffect("thermal/explosion", origin, dir);
        theFxScheduler.PlayEffect("thermal/shockwave", origin);
        break;

    case weapon_t::WP_EMPLACED_GUN:
        FX_EmplacedHitPlayer(origin, dir, (cent->gent && cent->gent->alt_fire));
        break;

    case weapon_t::WP_TRIP_MINE:
        theFxScheduler.PlayEffect("tripmine/explosion", origin, dir);
        break;

    case weapon_t::WP_DET_PACK:
        theFxScheduler.PlayEffect("detpack/explosion", origin, dir);
        break;

    case weapon_t::WP_TURRET:
        theFxScheduler.PlayEffect("turret/flesh_impact", origin, dir);
        break;

    case weapon_t::WP_ATST_MAIN:
        FX_EmplacedHitWall(origin, dir, false);
        break;

    case weapon_t::WP_ATST_SIDE:
        if (altFire) {
            theFxScheduler.PlayEffect("atst/side_alt_explosion", origin, dir);
        }
        else {
            theFxScheduler.PlayEffect("atst/side_main_impact", origin, dir);
        }
        break;
    case weapon_t::WP_TUSKEN_RIFLE:
        FX_TuskenShotWeaponHitPlayer(other, origin, dir, humanoid);
        break;

    case weapon_t::WP_NOGHRI_STICK:
        FX_NoghriShotWeaponHitPlayer(other, origin, dir, humanoid);
        break;
    default:
        break;
    }
}
