/*
===========================================================================
Copyright (C) 1999 - 2005, Id Software, Inc.
Copyright (C) 2000 - 2013, Raven Software, Inc.
Copyright (C) 2001 - 2013, Activision, Inc.
Copyright (C) 2005 - 2015, ioquake3 contributors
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
#include <ghoul2/G2.h>
#include "bg_saga.h"

#include <algorithm>

// g_client.cpp -- client functions that don't happen every frame

static vec3_t playerMins = {-15, -15, DEFAULT_MINS_2};
static vec3_t playerMaxs = {15, 15, DEFAULT_MAXS_2};

extern int g_siegeRespawnCheck;

void WP_SaberAddG2Model(gentity_t* saberent, const char* saberModel, qhandle_t saberSkin);
void WP_SaberRemoveG2Model(gentity_t* saberent);
extern bool WP_SaberStyleValidForSaber(saberInfo_t* saber1, saberInfo_t* saber2, int saberHolstered, saber_styles_t saberAnimLevel);
extern bool WP_UseFirstValidSaberStyle(saberInfo_t* saber1, saberInfo_t* saber2, int saberHolstered, saber_styles_t* saberAnimLevel);

forcedata_t Client_Force[MAX_CLIENTS];

/*QUAKED info_player_duel (1 0 1) (-16 -16 -24) (16 16 32) initial
potential spawning position for duelists in duel.
Targets will be fired when someone spawns in on them.
"nobots" will prevent bots from using this spot.
"nohumans" will prevent non-bots from using this spot.
*/
void SP_info_player_duel(gentity_t* ent)
{
    int i;

    G_SpawnInt("nobots", "0", &i);
    if (i) {
        ent->flags |= gentityFlags_t::FL_NO_BOTS;
    }
    G_SpawnInt("nohumans", "0", &i);
    if (i) {
        ent->flags |= gentityFlags_t::FL_NO_HUMANS;
    }
}

/*QUAKED info_player_duel1 (1 0 1) (-16 -16 -24) (16 16 32) initial
potential spawning position for lone duelists in powerduel.
Targets will be fired when someone spawns in on them.
"nobots" will prevent bots from using this spot.
"nohumans" will prevent non-bots from using this spot.
*/
void SP_info_player_duel1(gentity_t* ent)
{
    int i;

    G_SpawnInt("nobots", "0", &i);
    if (i) {
        ent->flags |= gentityFlags_t::FL_NO_BOTS;
    }
    G_SpawnInt("nohumans", "0", &i);
    if (i) {
        ent->flags |= gentityFlags_t::FL_NO_HUMANS;
    }
}

/*QUAKED info_player_duel2 (1 0 1) (-16 -16 -24) (16 16 32) initial
potential spawning position for paired duelists in powerduel.
Targets will be fired when someone spawns in on them.
"nobots" will prevent bots from using this spot.
"nohumans" will prevent non-bots from using this spot.
*/
void SP_info_player_duel2(gentity_t* ent)
{
    int i;

    G_SpawnInt("nobots", "0", &i);
    if (i) {
        ent->flags |= gentityFlags_t::FL_NO_BOTS;
    }
    G_SpawnInt("nohumans", "0", &i);
    if (i) {
        ent->flags |= gentityFlags_t::FL_NO_HUMANS;
    }
}

/*QUAKED info_player_deathmatch (1 0 1) (-16 -16 -24) (16 16 32) initial
potential spawning position for deathmatch games.
The first time a player enters the game, they will be at an 'initial' spot.
Targets will be fired when someone spawns in on them.
"nobots" will prevent bots from using this spot.
"nohumans" will prevent non-bots from using this spot.
*/
void SP_info_player_deathmatch(gentity_t* ent)
{
    int i;

    G_SpawnInt("nobots", "0", &i);
    if (i) {
        ent->flags |= gentityFlags_t::FL_NO_BOTS;
    }
    G_SpawnInt("nohumans", "0", &i);
    if (i) {
        ent->flags |= gentityFlags_t::FL_NO_HUMANS;
    }
}

/*QUAKED info_player_start (1 0 0) (-16 -16 -24) (16 16 32)
Targets will be fired when someone spawns in on them.
equivelant to info_player_deathmatch
*/
void SP_info_player_start(gentity_t* ent)
{
    ent->classname = "info_player_deathmatch";
    SP_info_player_deathmatch(ent);
}

/*QUAKED info_player_start_red (1 0 0) (-16 -16 -24) (16 16 32) INITIAL
For Red Team DM starts

Targets will be fired when someone spawns in on them.
equivalent to info_player_deathmatch

INITIAL - The first time a player enters the game, they will be at an 'initial' spot.

"nobots" will prevent bots from using this spot.
"nohumans" will prevent non-bots from using this spot.
*/
void SP_info_player_start_red(gentity_t* ent)
{
    SP_info_player_deathmatch(ent);
}

/*QUAKED info_player_start_blue (1 0 0) (-16 -16 -24) (16 16 32) INITIAL
For Blue Team DM starts

Targets will be fired when someone spawns in on them.
equivalent to info_player_deathmatch

INITIAL - The first time a player enters the game, they will be at an 'initial' spot.

"nobots" will prevent bots from using this spot.
"nohumans" will prevent non-bots from using this spot.
*/
void SP_info_player_start_blue(gentity_t* ent)
{
    SP_info_player_deathmatch(ent);
}

void SiegePointUse(gentity_t* self, gentity_t* other, gentity_t* activator)
{
    // Toggle the point on/off
    if (self->genericValue1) {
        self->genericValue1 = 0;
    }
    else {
        self->genericValue1 = 1;
    }
}

/*QUAKED info_player_siegeteam1 (1 0 0) (-16 -16 -24) (16 16 32)
siege start point - team1
name and behavior of team1 depends on what is defined in the
.siege file for this level

startoff - if non-0 spawn point will be disabled until used
idealclass - if specified, this spawn point will be considered
"ideal" for players of this class name. Corresponds to the name
entry in the .scl (siege class) file.
Targets will be fired when someone spawns in on them.
*/
void SP_info_player_siegeteam1(gentity_t* ent)
{
    int soff = 0;

    if (level.gametype != gametype_t::GT_SIEGE) { // turn into a DM spawn if not in siege game mode
        ent->classname = "info_player_deathmatch";
        SP_info_player_deathmatch(ent);

        return;
    }

    G_SpawnInt("startoff", "0", &soff);

    if (soff) { // start disabled
        ent->genericValue1 = 0;
    }
    else {
        ent->genericValue1 = 1;
    }

    ent->use = SiegePointUse;
}

/*QUAKED info_player_siegeteam2 (0 0 1) (-16 -16 -24) (16 16 32)
siege start point - team2
name and behavior of team2 depends on what is defined in the
.siege file for this level

startoff - if non-0 spawn point will be disabled until used
idealclass - if specified, this spawn point will be considered
"ideal" for players of this class name. Corresponds to the name
entry in the .scl (siege class) file.
Targets will be fired when someone spawns in on them.
*/
void SP_info_player_siegeteam2(gentity_t* ent)
{
    int soff = 0;

    if (level.gametype != gametype_t::GT_SIEGE) { // turn into a DM spawn if not in siege game mode
        ent->classname = "info_player_deathmatch";
        SP_info_player_deathmatch(ent);

        return;
    }

    G_SpawnInt("startoff", "0", &soff);

    if (soff) { // start disabled
        ent->genericValue1 = 0;
    }
    else {
        ent->genericValue1 = 1;
    }

    ent->use = SiegePointUse;
}

/*QUAKED info_player_intermission (1 0 1) (-16 -16 -24) (16 16 32) RED BLUE
The intermission will be viewed from this point.  Target an info_notnull for the view direction.
RED - In a Siege game, the intermission will happen here if the Red (attacking) team wins
BLUE - In a Siege game, the intermission will happen here if the Blue (defending) team wins
*/
void SP_info_player_intermission(gentity_t* ent) {}

/*QUAKED info_player_intermission_red (1 0 1) (-16 -16 -24) (16 16 32)
The intermission will be viewed from this point.  Target an info_notnull for the view direction.

In a Siege game, the intermission will happen here if the Red (attacking) team wins
target - ent to look at
target2 - ents to use when this intermission point is chosen
*/
void SP_info_player_intermission_red(gentity_t* ent) {}

/*QUAKED info_player_intermission_blue (1 0 1) (-16 -16 -24) (16 16 32)
The intermission will be viewed from this point.  Target an info_notnull for the view direction.

In a Siege game, the intermission will happen here if the Blue (defending) team wins
target - ent to look at
target2 - ents to use when this intermission point is chosen
*/
void SP_info_player_intermission_blue(gentity_t* ent) {}

constexpr int JMSABER_RESPAWN_TIME = 20000; // in case it gets stuck somewhere no one can reach

void ThrowSaberToAttacker(gentity_t* self, gentity_t* attacker)
{
    gentity_t* ent = &g_entities[self->client->ps.saberIndex];
    vec3_t a;
    int altVelocity = 0;

    if (!ent || ent->enemy != self) { // something has gone very wrong (this should never happen)
                                      // but in case it does.. find the saber manually
#ifdef _DEBUG
        Q_Println("Lost the saber! Attempting to use global pointer..");
#endif
        ent = gJMSaberEnt;

        if (!ent) {
#ifdef _DEBUG
            Q_Println("The global pointer was NULL. This is a bad thing.");
#endif
            return;
        }

#ifdef _DEBUG
        Q_Println("Got it ({}). Setting enemy to client {}.", ent->s.number, self->s.number);
#endif

        ent->enemy = self;
        self->client->ps.saberIndex = ent->s.number;
    }

    trap->SetConfigstring(CS_CLIENT_JEDIMASTER, "-1");

    if (attacker && attacker->client && self->client->ps.saberInFlight) { // someone killed us and we had the saber thrown, so actually move this saber to the
                                                                          // saber location if we killed ourselves with saber thrown, however, same suicide
                                                                          // rules of respawning at spawn spot still apply.
        gentity_t* flyingsaber = &g_entities[self->client->ps.saberEntityNum];

        if (flyingsaber && flyingsaber->inuse) {
            VectorCopy(flyingsaber->s.pos.trBase, ent->s.pos.trBase);
            VectorCopy(flyingsaber->s.pos.trDelta, ent->s.pos.trDelta);
            VectorCopy(flyingsaber->s.apos.trBase, ent->s.apos.trBase);
            VectorCopy(flyingsaber->s.apos.trDelta, ent->s.apos.trDelta);

            VectorCopy(flyingsaber->r.currentOrigin, ent->r.currentOrigin);
            VectorCopy(flyingsaber->r.currentAngles, ent->r.currentAngles);
            altVelocity = 1;
        }
    }

    self->client->ps.saberInFlight = true; // say he threw it anyway in order to properly remove from dead body

    WP_SaberAddG2Model(ent, self->client->saber[0].model, self->client->saber[0].skin);

    ent->s.eFlags &= ~(entityFlags_t::EF_NODRAW);
    ent->s.modelGhoul2 = 1;
    ent->s.eType = entityType_t::ET_MISSILE;
    ent->enemy = nullptr;

    if (!attacker || !attacker->client) {
        VectorCopy(ent->s.origin2, ent->s.pos.trBase);
        VectorCopy(ent->s.origin2, ent->s.origin);
        VectorCopy(ent->s.origin2, ent->r.currentOrigin);
        ent->pos2[0] = 0;
        trap->LinkEntity((sharedEntity_t*)ent);
        return;
    }

    if (!altVelocity) {
        VectorCopy(self->s.pos.trBase, ent->s.pos.trBase);
        VectorCopy(self->s.pos.trBase, ent->s.origin);
        VectorCopy(self->s.pos.trBase, ent->r.currentOrigin);

        VectorSubtract(attacker->client->ps.origin, ent->s.pos.trBase, a);

        VectorNormalize(a);

        ent->s.pos.trDelta[0] = a[0] * 256;
        ent->s.pos.trDelta[1] = a[1] * 256;
        ent->s.pos.trDelta[2] = 256;
    }

    trap->LinkEntity((sharedEntity_t*)ent);
}

void JMSaberThink(gentity_t* ent)
{
    gJMSaberEnt = ent;

    if (ent->enemy) {
        if (!ent->enemy->client || !ent->enemy->inuse) { // disconnected?
            VectorCopy(ent->enemy->s.pos.trBase, ent->s.pos.trBase);
            VectorCopy(ent->enemy->s.pos.trBase, ent->s.origin);
            VectorCopy(ent->enemy->s.pos.trBase, ent->r.currentOrigin);
            ent->s.modelindex = G_ModelIndex(DEFAULT_SABER_MODEL);
            ent->s.eFlags &= ~(entityFlags_t::EF_NODRAW);
            ent->s.modelGhoul2 = 1;
            ent->s.eType = entityType_t::ET_MISSILE;
            ent->enemy = nullptr;

            ent->pos2[0] = 1;
            ent->pos2[1] = 0; // respawn next think
            trap->LinkEntity((sharedEntity_t*)ent);
        }
        else {
            ent->pos2[1] = level.time + JMSABER_RESPAWN_TIME;
        }
    }
    else if (ent->pos2[0] && ent->pos2[1] < level.time) {
        VectorCopy(ent->s.origin2, ent->s.pos.trBase);
        VectorCopy(ent->s.origin2, ent->s.origin);
        VectorCopy(ent->s.origin2, ent->r.currentOrigin);
        ent->pos2[0] = 0;
        trap->LinkEntity((sharedEntity_t*)ent);
    }

    ent->nextthink = level.time + 50;
    G_RunObject(ent);
}

void JMSaberTouch(gentity_t* self, gentity_t* other, trace_t* trace)
{
    forcePowers_t i = forcePowers_t::FP_FIRST;
    //	gentity_t *te;

    if (!other || !other->client || other->health < 1) {
        return;
    }

    if (self->enemy) {
        return;
    }

    if (!self->s.modelindex) {
        return;
    }

    if (other->client->ps.stats[statIndex_t::STAT_WEAPONS] & Bit(weapon_t::WP_SABER)) {
        return;
    }

    if (other->client->ps.isJediMaster) {
        return;
    }

    self->enemy = other;
    other->client->ps.stats[statIndex_t::STAT_WEAPONS] = Bit(weapon_t::WP_SABER);
    other->client->ps.weapon = weapon_t::WP_SABER;
    other->s.weapon = weapon_t::WP_SABER;
    other->client->ps.zoomMode = 0;
    G_AddEvent(other, entity_event_t::EV_BECOME_JEDIMASTER, 0);

    // Track the jedi master
    trap->SetConfigstring(CS_CLIENT_JEDIMASTER, Q_Format("{}", other->s.number).c_str());

    if (g_spawnInvulnerability.integer) {
        other->client->ps.eFlags |= entityFlags_t::EF_INVULNERABLE;
        other->client->invulnerableTimer = level.time + g_spawnInvulnerability.integer;
    }

    trap->SendServerCommand(-1, Q_Format("cp \"{} {}\n\"", other->client->pers.netname, G_GetStringEdString("MP_SVGAME", "BECOMEJM")).c_str());

    other->client->ps.isJediMaster = true;
    other->client->ps.saberIndex = self->s.number;

    if (other->health < 200 && other->health > 0) { // full health when you become the Jedi Master
        other->client->ps.stats[statIndex_t::STAT_HEALTH] = other->health = 200;
    }

    if (other->client->ps.fd.forcePower < 100) {
        other->client->ps.fd.forcePower = 100;
    }

    while (i < forcePowers_t::NUM_FORCE_POWERS) {
        other->client->ps.fd.forcePowersKnown |= Bit(i);
        other->client->ps.fd.forcePowerLevel[i] = forcePowerLevels_t::FORCE_LEVEL_3;

        i++;
    }

    self->pos2[0] = 1;
    self->pos2[1] = level.time + JMSABER_RESPAWN_TIME;

    self->s.modelindex = 0;
    self->s.eFlags |= entityFlags_t::EF_NODRAW;
    self->s.modelGhoul2 = 0;
    self->s.eType = entityType_t::ET_GENERAL;

    /*
    te = G_TempEntity( vec3_origin, entity_event_t::EV_DESTROY_GHOUL2_INSTANCE );
    te->r.svFlags |= svFlags_t::SVF_BROADCAST;
    te->s.eventParm = self->s.number;
    */
    G_KillG2Queue(self->s.number);

    return;
}

gentity_t* gJMSaberEnt = nullptr;

/*QUAKED info_jedimaster_start (1 0 0) (-16 -16 -24) (16 16 32)
"jedi master" saber spawn point
*/
void SP_info_jedimaster_start(gentity_t* ent)
{
    if (level.gametype != gametype_t::GT_JEDIMASTER) {
        gJMSaberEnt = nullptr;
        G_FreeEntity(ent);
        return;
    }

    ent->enemy = nullptr;

    ent->flags = gentityFlags_t::FL_BOUNCE_HALF;

    ent->s.modelindex = G_ModelIndex(DEFAULT_SABER_MODEL);
    ent->s.modelGhoul2 = 1;
    ent->s.g2radius = 20;
    // ent->s.eType = entityType_t::ET_GENERAL;
    ent->s.eType = entityType_t::ET_MISSILE;
    ent->s.weapon = weapon_t::WP_SABER;
    ent->s.pos.trType = trType_t::TR_GRAVITY;
    ent->s.pos.trTime = level.time;
    VectorSet(ent->r.maxs, 3, 3, 3);
    VectorSet(ent->r.mins, -3, -3, -3);
    ent->r.contents = contentsFlags_t::CONTENTS_TRIGGER;
    ent->clipmask = MASK_SOLID;

    ent->isSaberEntity = true;

    ent->bounceCount = -5;

    ent->physicsObject = true;

    VectorCopy(ent->s.pos.trBase, ent->s.origin2); // remember the spawn spot

    ent->touch = JMSaberTouch;

    trap->LinkEntity((sharedEntity_t*)ent);

    ent->think = JMSaberThink;
    ent->nextthink = level.time + 50;
}

/*
=======================================================================

  SelectSpawnPoint

=======================================================================
*/

/*
================
SpotWouldTelefrag

================
*/
bool SpotWouldTelefrag(gentity_t* spot)
{
    int i, num;
    int touch[MAX_GENTITIES];
    gentity_t* hit;
    vec3_t mins, maxs;

    VectorAdd(spot->s.origin, playerMins, mins);
    VectorAdd(spot->s.origin, playerMaxs, maxs);
    num = trap->EntitiesInBox(mins, maxs, touch, MAX_GENTITIES);

    for (i = 0; i < num; i++) {
        hit = &g_entities[touch[i]];
        // if ( hit->client && hit->client->ps.stats[statIndex_t::STAT_HEALTH] > 0 ) {
        if (hit->client) {
            return true;
        }
    }

    return false;
}

bool SpotWouldTelefrag2(gentity_t* mover, vec3_t dest)
{
    int i, num;
    int touch[MAX_GENTITIES];
    gentity_t* hit;
    vec3_t mins, maxs;

    VectorAdd(dest, mover->r.mins, mins);
    VectorAdd(dest, mover->r.maxs, maxs);
    num = trap->EntitiesInBox(mins, maxs, touch, MAX_GENTITIES);

    for (i = 0; i < num; i++) {
        hit = &g_entities[touch[i]];
        if (hit == mover) {
            continue;
        }

        if (Any(hit->r.contents & mover->r.contents)) {
            return true;
        }
    }

    return false;
}

/*
================
SelectNearestDeathmatchSpawnPoint

Find the spot that we DON'T want to use
================
*/
constexpr int MAX_SPAWN_POINTS = 128;
gentity_t* SelectNearestDeathmatchSpawnPoint(vec3_t from)
{
    gentity_t* spot;
    vec3_t delta;
    float dist, nearestDist;
    gentity_t* nearestSpot;

    nearestDist = 999999;
    nearestSpot = nullptr;
    spot = nullptr;

    while ((spot = G_Find(spot, FOFS(classname), "info_player_deathmatch")) != nullptr) {

        VectorSubtract(spot->s.origin, from, delta);
        dist = VectorLength(delta);
        if (dist < nearestDist) {
            nearestDist = dist;
            nearestSpot = spot;
        }
    }

    return nearestSpot;
}

/*
================
SelectRandomDeathmatchSpawnPoint

go to a random point that doesn't telefrag
================
*/
gentity_t* SelectRandomDeathmatchSpawnPoint(bool isbot)
{
    gentity_t* spot;
    int count;
    int selection;
    gentity_t* spots[MAX_SPAWN_POINTS];

    count = 0;
    spot = nullptr;

    while ((spot = G_Find(spot, FOFS(classname), "info_player_deathmatch")) != nullptr && count < MAX_SPAWN_POINTS) {
        if (SpotWouldTelefrag(spot)) {
            continue;
        }

        if ((Any(spot->flags & gentityFlags_t::FL_NO_BOTS) && isbot) || (Any(spot->flags & gentityFlags_t::FL_NO_HUMANS) && !isbot)) {
            // spot is not for this human/bot player
            continue;
        }

        spots[count] = spot;
        count++;
    }

    if (!count) { // no spots that won't telefrag
        return G_Find(nullptr, FOFS(classname), "info_player_deathmatch");
    }

    selection = Q_irand(0, count - 1);
    return spots[selection];
}

/*
===========
SelectRandomFurthestSpawnPoint

Chooses a player start, deathmatch start, etc
============
*/
gentity_t* SelectRandomFurthestSpawnPoint(vec3_t avoidPoint, vec3_t origin, vec3_t angles, team_t team, bool isbot)
{
    gentity_t* spot;
    vec3_t delta;
    float dist;
    float list_dist[MAX_SPAWN_POINTS];
    gentity_t* list_spot[MAX_SPAWN_POINTS];
    int numSpots, rnd, i, j;

    numSpots = 0;
    spot = nullptr;

    // in Team DM, look for a team start spot first, if any
    if (level.gametype == gametype_t::GT_TEAM && team != team_t::TEAM_FREE && team != team_t::TEAM_SPECTATOR) {
        const char* classname = nullptr;
        if (team == team_t::TEAM_RED) {
            classname = "info_player_start_red";
        }
        else {
            classname = "info_player_start_blue";
        }
        while ((spot = G_Find(spot, FOFS(classname), classname)) != nullptr) {
            if (SpotWouldTelefrag(spot)) {
                continue;
            }

            if ((Any(spot->flags & gentityFlags_t::FL_NO_BOTS) && isbot) || (Any(spot->flags & gentityFlags_t::FL_NO_HUMANS) && !isbot)) {
                // spot is not for this human/bot player
                continue;
            }

            VectorSubtract(spot->s.origin, avoidPoint, delta);
            dist = VectorLength(delta);
            for (i = 0; i < numSpots; i++) {
                if (dist > list_dist[i]) {
                    if (numSpots >= MAX_SPAWN_POINTS)
                        numSpots = MAX_SPAWN_POINTS - 1;
                    for (j = numSpots; j > i; j--) {
                        list_dist[j] = list_dist[j - 1];
                        list_spot[j] = list_spot[j - 1];
                    }
                    list_dist[i] = dist;
                    list_spot[i] = spot;
                    numSpots++;
                    break;
                }
            }
            if (i >= numSpots && numSpots < MAX_SPAWN_POINTS) {
                list_dist[numSpots] = dist;
                list_spot[numSpots] = spot;
                numSpots++;
            }
        }
    }

    if (!numSpots) { // couldn't find any of the above
        while ((spot = G_Find(spot, FOFS(classname), "info_player_deathmatch")) != nullptr) {
            if (SpotWouldTelefrag(spot)) {
                continue;
            }

            if ((Any(spot->flags & gentityFlags_t::FL_NO_BOTS) && isbot) || (Any(spot->flags & gentityFlags_t::FL_NO_HUMANS) && !isbot)) {
                // spot is not for this human/bot player
                continue;
            }

            VectorSubtract(spot->s.origin, avoidPoint, delta);
            dist = VectorLength(delta);
            for (i = 0; i < numSpots; i++) {
                if (dist > list_dist[i]) {
                    if (numSpots >= MAX_SPAWN_POINTS)
                        numSpots = MAX_SPAWN_POINTS - 1;
                    for (j = numSpots; j > i; j--) {
                        list_dist[j] = list_dist[j - 1];
                        list_spot[j] = list_spot[j - 1];
                    }
                    list_dist[i] = dist;
                    list_spot[i] = spot;
                    numSpots++;
                    break;
                }
            }
            if (i >= numSpots && numSpots < MAX_SPAWN_POINTS) {
                list_dist[numSpots] = dist;
                list_spot[numSpots] = spot;
                numSpots++;
            }
        }
        if (!numSpots) {
            spot = G_Find(nullptr, FOFS(classname), "info_player_deathmatch");
            if (!spot)
                Q_Error(errorParm_t::ERR_DROP, "Couldn't find a spawn point");
            VectorCopy(spot->s.origin, origin);
            origin[2] += 9;
            VectorCopy(spot->s.angles, angles);
            return spot;
        }
    }

    // select a random spot from the spawn points furthest away
    rnd = Q_flrand(0.0f, 1.0f) * (numSpots / 2);

    VectorCopy(list_spot[rnd]->s.origin, origin);
    origin[2] += 9;
    VectorCopy(list_spot[rnd]->s.angles, angles);

    return list_spot[rnd];
}

gentity_t* SelectDuelSpawnPoint(duelTeam_t team, vec3_t avoidPoint, vec3_t origin, vec3_t angles, bool isbot)
{
    gentity_t* spot;
    vec3_t delta;
    float dist;
    float list_dist[MAX_SPAWN_POINTS];
    gentity_t* list_spot[MAX_SPAWN_POINTS];
    int numSpots, rnd, i, j;
    const char* spotName;

    if (team == duelTeam_t::DUELTEAM_LONE) {
        spotName = "info_player_duel1";
    }
    else if (team == duelTeam_t::DUELTEAM_DOUBLE) {
        spotName = "info_player_duel2";
    }
    else if (team == duelTeam_t::DUELTEAM_SINGLE) {
        spotName = "info_player_duel";
    }
    else {
        spotName = "info_player_deathmatch";
    }
tryAgain:

    numSpots = 0;
    spot = nullptr;

    while ((spot = G_Find(spot, FOFS(classname), spotName)) != nullptr) {
        if (SpotWouldTelefrag(spot)) {
            continue;
        }

        if ((Any(spot->flags & gentityFlags_t::FL_NO_BOTS) && isbot) || (Any(spot->flags & gentityFlags_t::FL_NO_HUMANS) && !isbot)) {
            // spot is not for this human/bot player
            continue;
        }

        VectorSubtract(spot->s.origin, avoidPoint, delta);
        dist = VectorLength(delta);
        for (i = 0; i < numSpots; i++) {
            if (dist > list_dist[i]) {
                if (numSpots >= MAX_SPAWN_POINTS)
                    numSpots = MAX_SPAWN_POINTS - 1;
                for (j = numSpots; j > i; j--) {
                    list_dist[j] = list_dist[j - 1];
                    list_spot[j] = list_spot[j - 1];
                }
                list_dist[i] = dist;
                list_spot[i] = spot;
                numSpots++;
                break;
            }
        }
        if (i >= numSpots && numSpots < MAX_SPAWN_POINTS) {
            list_dist[numSpots] = dist;
            list_spot[numSpots] = spot;
            numSpots++;
        }
    }
    if (!numSpots) {
        if (Q_stricmp(spotName, "info_player_deathmatch")) { // try the loop again with info_player_deathmatch as the target if we couldn't find a duel spot
            spotName = "info_player_deathmatch";
            goto tryAgain;
        }

        // If we got here we found no free duel or DM spots, just try the first DM spot
        spot = G_Find(nullptr, FOFS(classname), "info_player_deathmatch");
        if (!spot)
            Q_Error(errorParm_t::ERR_DROP, "Couldn't find a spawn point");
        VectorCopy(spot->s.origin, origin);
        origin[2] += 9;
        VectorCopy(spot->s.angles, angles);
        return spot;
    }

    // select a random spot from the spawn points furthest away
    rnd = Q_flrand(0.0f, 1.0f) * (numSpots / 2);

    VectorCopy(list_spot[rnd]->s.origin, origin);
    origin[2] += 9;
    VectorCopy(list_spot[rnd]->s.angles, angles);

    return list_spot[rnd];
}

/*
===========
SelectSpawnPoint

Chooses a player start, deathmatch start, etc
============
*/
gentity_t* SelectSpawnPoint(vec3_t avoidPoint, vec3_t origin, vec3_t angles, team_t team, bool isbot)
{
    return SelectRandomFurthestSpawnPoint(avoidPoint, origin, angles, team, isbot);

    /*
    gentity_t	*spot;
    gentity_t	*nearestSpot;

    nearestSpot = SelectNearestDeathmatchSpawnPoint( avoidPoint );

    spot = SelectRandomDeathmatchSpawnPoint ( );
    if ( spot == nearestSpot ) {
        // roll again if it would be real close to point of death
        spot = SelectRandomDeathmatchSpawnPoint ( );
        if ( spot == nearestSpot ) {
            // last try
            spot = SelectRandomDeathmatchSpawnPoint ( );
        }
    }

    // find a single player start spot
    if (!spot) {
        Q_Error(errorParm_t::ERR_DROP, "Couldn't find a spawn point");
    }

    VectorCopy (spot->s.origin, origin);
    origin[2] += 9;
    VectorCopy (spot->s.angles, angles);

    return spot;
    */
}

/*
===========
SelectInitialSpawnPoint

Try to find a spawn point marked 'initial', otherwise
use normal spawn selection.
============
*/
gentity_t* SelectInitialSpawnPoint(vec3_t origin, vec3_t angles, team_t team, bool isbot)
{
    gentity_t* spot;

    spot = nullptr;
    while ((spot = G_Find(spot, FOFS(classname), "info_player_deathmatch")) != nullptr) {
        if ((Any(spot->flags & gentityFlags_t::FL_NO_BOTS) && isbot) || (Any(spot->flags & gentityFlags_t::FL_NO_HUMANS) && !isbot)) {
            continue;
        }

        if (spot->spawnflags & 1) {
            break;
        }
    }

    if (!spot || SpotWouldTelefrag(spot)) {
        return SelectSpawnPoint(vec3_origin, origin, angles, team, isbot);
    }

    VectorCopy(spot->s.origin, origin);
    origin[2] += 9;
    VectorCopy(spot->s.angles, angles);

    return spot;
}

/*
===========
SelectSpectatorSpawnPoint

============
*/
gentity_t* SelectSpectatorSpawnPoint(vec3_t origin, vec3_t angles)
{
    FindIntermissionPoint();

    VectorCopy(level.intermission_origin, origin);
    VectorCopy(level.intermission_angle, angles);

    return nullptr;
}

/*
=======================================================================

BODYQUE

=======================================================================
*/

/*
=======================================================================

BODYQUE

=======================================================================
*/

constexpr int BODY_SINK_TIME = 30000; // 45000

/*
===============
InitBodyQue
===============
*/
void InitBodyQue(void)
{
    int i;
    gentity_t* ent;

    level.bodyQueIndex = 0;
    for (i = 0; i < BODY_QUEUE_SIZE; i++) {
        ent = G_Spawn();
        ent->classname = "bodyque";
        ent->neverFree = true;
        level.bodyQue[i] = ent;
    }
}

/*
=============
BodySink

After sitting around for five seconds, fall into the ground and disappear
=============
*/
void BodySink(gentity_t* ent)
{
    if (level.time - ent->timestamp > BODY_SINK_TIME + 2500) {
        // the body ques are never actually freed, they are just unlinked
        trap->UnlinkEntity((sharedEntity_t*)ent);
        ent->physicsObject = false;
        return;
    }
    //	ent->nextthink = level.time + 100;
    //	ent->s.pos.trBase[2] -= 1;

    G_AddEvent(ent, entity_event_t::EV_BODYFADE, 0);
    ent->nextthink = level.time + 18000;
    ent->takedamage = false;
}

/*
=============
CopyToBodyQue

A player is respawning, so make an entity that looks
just like the existing corpse to leave behind.
=============
*/
static bool CopyToBodyQue(gentity_t* ent)
{
    gentity_t* body;
    contentsFlags_t contents;
    int islight = 0;

    if (level.intermissiontime) {
        return false;
    }

    trap->UnlinkEntity((sharedEntity_t*)ent);

    // if client is in a nodrop area, don't leave the body
    contents = trap->PointContents(ent->s.origin, -1);
    if (Any(contents & contentsFlags_t::CONTENTS_NODROP)) {
        return false;
    }

    if (ent->client && Any(ent->client->ps.eFlags & entityFlags_t::EF_DISINTEGRATION)) { // for now, just don't spawn a body if you got disint'd
        return false;
    }

    // grab a body que and cycle to the next one
    body = level.bodyQue[level.bodyQueIndex];
    level.bodyQueIndex = (level.bodyQueIndex + 1) % BODY_QUEUE_SIZE;

    trap->UnlinkEntity((sharedEntity_t*)body);
    body->s = ent->s;

    // avoid oddly angled corpses floating around
    body->s.angles[PITCH] = body->s.angles[ROLL] = body->s.apos.trBase[PITCH] = body->s.apos.trBase[ROLL] = 0;

    body->s.g2radius = 100;

    body->s.eType = entityType_t::ET_BODY;
    body->s.eFlags = entityFlags_t::EF_DEAD; // clear EF_TALK, etc

    if (ent->client && Any(ent->client->ps.eFlags & entityFlags_t::EF_DISINTEGRATION)) {
        body->s.eFlags |= entityFlags_t::EF_DISINTEGRATION;
    }

    VectorCopy(ent->client->ps.lastHitLoc, body->s.origin2);

    body->s.powerups = 0;  // clear powerups
    body->s.loopSound = 0; // clear lava burning
    body->s.loopIsSoundset = false;
    body->s.number = body - g_entities;
    body->timestamp = level.time;
    body->physicsObject = true;
    body->physicsBounce = 0; // don't bounce
    if (body->s.groundEntityNum == ENTITYNUM_NONE) {
        body->s.pos.trType = trType_t::TR_GRAVITY;
        body->s.pos.trTime = level.time;
        VectorCopy(ent->client->ps.velocity, body->s.pos.trDelta);
    }
    else {
        body->s.pos.trType = trType_t::TR_STATIONARY;
    }
    body->s.event = 0;

    body->s.weapon = static_cast<weapon_t>(ent->s.bolt2);

    if (body->s.weapon == weapon_t::WP_SABER && ent->client->ps.saberInFlight) {
        body->s.weapon = weapon_t::WP_BLASTER; // lie to keep from putting a saber on the corpse, because it was thrown at death
    }

    // G_AddEvent(body, EV_BODY_QUEUE_COPY, ent->s.clientNum);
    // Now doing this through a modified version of the rcg reliable command.
    if (ent->client && ent->client->ps.fd.forceSide == FORCE_LIGHTSIDE) {
        islight = 1;
    }
    trap->SendServerCommand(-1, Q_Format("ircg {} {} {} {}", ent->s.number, body->s.number, body->s.weapon, islight).c_str());

    body->r.svFlags = ent->r.svFlags | svFlags_t::SVF_BROADCAST;
    VectorCopy(ent->r.mins, body->r.mins);
    VectorCopy(ent->r.maxs, body->r.maxs);
    VectorCopy(ent->r.absmin, body->r.absmin);
    VectorCopy(ent->r.absmax, body->r.absmax);

    ES_SetTorsoAnim(body->s, ent->client->ps.legsAnim);
    ES_SetLegsAnim(body->s, ent->client->ps.legsAnim);

    body->s.customRGBA[0] = ent->client->ps.customRGBA[0];
    body->s.customRGBA[1] = ent->client->ps.customRGBA[1];
    body->s.customRGBA[2] = ent->client->ps.customRGBA[2];
    body->s.customRGBA[3] = ent->client->ps.customRGBA[3];

    body->clipmask = contentsFlags_t::CONTENTS_SOLID | contentsFlags_t::CONTENTS_PLAYERCLIP;
    body->r.contents = contentsFlags_t::CONTENTS_CORPSE;
    body->r.ownerNum = ent->s.number;

    body->nextthink = level.time + BODY_SINK_TIME;
    body->think = BodySink;

    body->die = body_die;

    // don't take more damage if already gibbed
    if (ent->health <= GIB_HEALTH) {
        body->takedamage = false;
    }
    else {
        body->takedamage = true;
    }

    VectorCopy(body->s.pos.trBase, body->r.currentOrigin);
    trap->LinkEntity((sharedEntity_t*)body);

    return true;
}

//======================================================================

/*
==================
SetClientViewAngle

==================
*/
void SetClientViewAngle(gentity_t* ent, vec3_t angle)
{
    int i;

    // set the delta angle
    for (i = 0; i < 3; i++) {
        int cmdAngle;

        cmdAngle = ANGLE2SHORT(angle[i]);
        ent->client->ps.delta_angles[i] = cmdAngle - ent->client->pers.cmd.angles[i];
    }
    VectorCopy(angle, ent->s.angles);
    VectorCopy(ent->s.angles, ent->client->ps.viewangles);
}

void MaintainBodyQueue(gentity_t* ent)
{ // do whatever should be done taking ragdoll and dismemberment states into account.
    bool doRCG = false;

    assert(ent && ent->client);
    if (ent->client->tempSpectate >= level.time || Any(ent->client->ps.eFlags2 & entityFlags2_t::EF2_SHIP_DEATH)) {
        ent->client->noCorpse = true;
    }

    if (!ent->client->noCorpse && !ent->client->ps.fallingToDeath) {
        if (!CopyToBodyQue(ent)) {
            doRCG = true;
        }
    }
    else {
        ent->client->noCorpse = false; // clear it for next time
        ent->client->ps.fallingToDeath = false;
        doRCG = true;
    }

    if (doRCG) { // bodyque func didn't manage to call ircg so call this to assure our limbs and ragdoll states are proper on the client.
        trap->SendServerCommand(-1, Q_Format("rcg {}", ent->s.clientNum).c_str());
    }
}

/*
================
ClientRespawn
================
*/
void SiegeRespawn(gentity_t* ent);
void ClientRespawn(gentity_t* ent)
{
    MaintainBodyQueue(ent);

    if (gEscaping || level.gametype == gametype_t::GT_POWERDUEL) {
        ent->client->sess.sessionTeam = team_t::TEAM_SPECTATOR;
        ent->client->sess.spectatorState = spectatorState_t::SPECTATOR_FREE;
        ent->client->sess.spectatorClient = 0;

        ent->client->pers.teamState.state = playerTeamStateState_t::TEAM_BEGIN;
        AddTournamentQueue(ent->client);
        ClientSpawn(ent);
        ent->client->iAmALoser = true;
        return;
    }

    trap->UnlinkEntity((sharedEntity_t*)ent);

    if (level.gametype == gametype_t::GT_SIEGE) {
        if (g_siegeRespawn.integer) {
            if (ent->client->tempSpectate < level.time) {
                int minDel = g_siegeRespawn.integer * 2000;
                if (minDel < 20000) {
                    minDel = 20000;
                }
                ent->client->tempSpectate = level.time + minDel;
                ent->health = ent->client->ps.stats[statIndex_t::STAT_HEALTH] = 1;
                ent->waterlevel = 0;
                ent->watertype = contentsFlags_t::CONTENTS_NONE;
                ent->client->ps.weapon = weapon_t::WP_NONE;
                ent->client->ps.stats[statIndex_t::STAT_WEAPONS] = 0;
                ent->client->ps.stats[statIndex_t::STAT_HOLDABLE_ITEMS] = 0;
                ent->client->ps.stats[statIndex_t::STAT_HOLDABLE_ITEM] = 0;
                ent->takedamage = false;
                trap->LinkEntity((sharedEntity_t*)ent);

                // Respawn time.
                if (ent->s.number < MAX_CLIENTS) {
                    gentity_t* te = G_TempEntity(ent->client->ps.origin, entity_event_t::EV_SIEGESPEC);
                    te->s.time = g_siegeRespawnCheck;
                    te->s.owner = ent->s.number;
                }

                return;
            }
        }
        SiegeRespawn(ent);
    }
    else {
        ClientSpawn(ent);
    }
}

/*
================
TeamCount

Returns number of players on a team
================
*/
int TeamCount(int ignoreClientNum, team_t team)
{
    int i;
    int count = 0;

    for (i = 0; i < level.maxclients; i++) {
        if (i == ignoreClientNum) {
            continue;
        }
        if (level.clients[i].pers.connected == clientConnected_t::CON_DISCONNECTED) {
            continue;
        }
        if (level.clients[i].sess.sessionTeam == team) {
            count++;
        }
        else if (level.gametype == gametype_t::GT_SIEGE && level.clients[i].sess.siegeDesiredTeam == team) {
            count++;
        }
    }

    return count;
}

/*
================
TeamLeader

Returns the client number of the team leader
================
*/
int TeamLeader(team_t team)
{
    int i;

    for (i = 0; i < level.maxclients; i++) {
        if (level.clients[i].pers.connected == clientConnected_t::CON_DISCONNECTED) {
            continue;
        }
        if (level.clients[i].sess.sessionTeam == team) {
            if (level.clients[i].sess.teamLeader)
                return i;
        }
    }

    return -1;
}

/*
================
PickTeam

================
*/
team_t PickTeam(int ignoreClientNum)
{
    EnumArray<int, team_t, team_t::TEAM_NUM_TEAMS> counts;

    counts[team_t::TEAM_BLUE] = TeamCount(ignoreClientNum, team_t::TEAM_BLUE);
    counts[team_t::TEAM_RED] = TeamCount(ignoreClientNum, team_t::TEAM_RED);

    if (counts[team_t::TEAM_BLUE] > counts[team_t::TEAM_RED]) {
        return team_t::TEAM_RED;
    }
    if (counts[team_t::TEAM_RED] > counts[team_t::TEAM_BLUE]) {
        return team_t::TEAM_BLUE;
    }
    // equal team count, so join the team with the lowest score
    if (level.teamScores[team_t::TEAM_BLUE] > level.teamScores[team_t::TEAM_RED]) {
        return team_t::TEAM_RED;
    }
    return team_t::TEAM_BLUE;
}

/*
===========
ForceClientSkin

Forces a client's skin (for teamplay)
===========
*/
/*
static void ForceClientSkin( gclient_t *client, char *model, const char *skin ) {
    char *p;

    if ((p = Q_strrchr(model, '/')) != 0) {
        *p = 0;
    }

    Q_strcat(model, MAX_QPATH, "/");
    Q_strcat(model, MAX_QPATH, skin);
}
*/

/*
===========
ClientCheckName
============
*/
static void ClientCleanName(const char* in, char* out, int outSize)
{
    int outpos = 0, colorlessLen = 0, spaces = 0, ats = 0;

    // discard leading spaces
    for (; *in == ' '; in++)
        ;

    // discard leading asterisk's (fail raven for using * as a skipnotify)
    // apparently .* causes the issue too so... derp
    // for(; *in == '*'; in++);

    for (; *in && outpos < outSize - 1; in++) {
        out[outpos] = *in;

        if (*in == ' ') { // don't allow too many consecutive spaces
            if (spaces > 2)
                continue;

            spaces++;
        }
        else if (*in == '@') { // don't allow too many consecutive at signs
            if (++ats > 2) {
                outpos -= 2;
                ats = 0;
                continue;
            }
        }
        else if ((byte)*in < 0x20 || (byte)*in == 0x81 || (byte)*in == 0x8D || (byte)*in == 0x8F || (byte)*in == 0x90 || (byte)*in == 0x9D ||
                 (byte)*in == 0xA0 || (byte)*in == 0xAD) {
            continue;
        }
        else if (outpos > 0 && out[outpos - 1] == Q_COLOR_ESCAPE) {
            if (Q_IsColorStringExt(&out[outpos - 1])) {
                colorlessLen--;

#if 0
				if ( ColorIndex( *in ) == 0 )
				{// Disallow color black in names to prevent players from getting advantage playing in front of black backgrounds
					outpos--;
					continue;
				}
#endif
            }
            else {
                spaces = ats = 0;
                colorlessLen++;
            }
        }
        else {
            spaces = ats = 0;
            colorlessLen++;
        }

        outpos++;
    }

    out[outpos] = '\0';

    // don't allow empty names
    if (*out == '\0' || colorlessLen == 0)
        Q_strncpyz(out, "Padawan", outSize);
}

#ifdef _DEBUG
void G_DebugWrite(const char* path, const char* text)
{
    fileHandle_t f;

    trap->FS_Open(path, &f, fsMode_t::FS_APPEND);
    trap->FS_Write(text, strlen(text), f);
    trap->FS_Close(f);
}
#endif

bool G_SaberModelSetup(gentity_t* ent)
{
    int i = 0;
    bool fallbackForSaber = true;

    while (i < MAX_SABERS) {
        if (ent->client->saber[i].model[0]) {
            // first kill it off if we've already got it
            if (ent->client->weaponGhoul2[i]) {
                trap->G2API_CleanGhoul2Models(&(ent->client->weaponGhoul2[i]));
            }
            trap->G2API_InitGhoul2Model(&ent->client->weaponGhoul2[i], ent->client->saber[i].model, 0, 0, -20, 0, 0);

            if (ent->client->weaponGhoul2[i]) {
                int j = 0;
                const char* tagName;
                formatText_t tagNameText; // holds the text tagName points into
                int tagBolt;

                if (ent->client->saber[i].skin) {
                    trap->G2API_SetSkin(ent->client->weaponGhoul2[i], 0, ent->client->saber[i].skin, ent->client->saber[i].skin);
                }

                if (Any(ent->client->saber[i].saberFlags & saberFlags_t::SFL_BOLT_TO_WRIST)) {
                    trap->G2API_SetBoltInfo(ent->client->weaponGhoul2[i], 0, 3 + i);
                }
                else { // bolt to right hand for 0, or left hand for 1
                    trap->G2API_SetBoltInfo(ent->client->weaponGhoul2[i], 0, i);
                }

                // Add all the bolt points
                while (j < ent->client->saber[i].numBlades) {
                    tagName = (tagNameText = Q_Format("*blade{}", j + 1)).c_str();
                    tagBolt = trap->G2API_AddBolt(ent->client->weaponGhoul2[i], 0, tagName);

                    if (tagBolt == -1) {
                        if (j == 0) { // guess this is an 0ldsk3wl saber
                            tagBolt = trap->G2API_AddBolt(ent->client->weaponGhoul2[i], 0, "*flash");
                            fallbackForSaber = false;
                            break;
                        }

                        if (tagBolt == -1) {
                            assert(0);
                            break;
                        }
                    }
                    j++;

                    fallbackForSaber = false; // got at least one custom saber so don't need default
                }

                // Copy it into the main instance
                trap->G2API_CopySpecificGhoul2Model(ent->client->weaponGhoul2[i], 0, ent->ghoul2, i + 1);
            }
        }
        else {
            break;
        }

        i++;
    }

    return fallbackForSaber;
}

/*
===========
SetupGameGhoul2Model

There are two ghoul2 model instances per player (actually three).  One is on the clientinfo (the base for the client side
player, and copied for player spawns and for corpses).  One is attached to the centity itself, which is the model acutally
animated and rendered by the system.  The final is the game ghoul2 model.  This is animated by pmove on the server, and
is used for determining where the lightsaber should be, and for per-poly collision tests.
===========
*/
void* g2SaberInstance = nullptr;

bool BG_IsValidCharacterModel(const char* modelName, const char* skinName);
bool BG_ValidateSkinForTeam(const char* modelName, char* skinName, team_t team, float* colors);
void BG_GetVehicleModelName(char* modelName, const char* vehicleName, size_t len);

void SetupGameGhoul2Model(gentity_t* ent, const char* modelname, const char* skinName)
{
    int handle;
    char afilename[MAX_QPATH];
#if 0
	char		/**GLAName,*/ *slash;
#endif
    char GLAName[MAX_QPATH];
    vec3_t tempVec = {0, 0, 0};

    if (strlen(modelname) >= MAX_QPATH) {
        Q_Error(errorParm_t::ERR_FATAL, "SetupGameGhoul2Model({}): modelname exceeds MAX_QPATH.", modelname);
    }
    if (skinName && strlen(skinName) >= MAX_QPATH) {
        Q_Error(errorParm_t::ERR_FATAL, "SetupGameGhoul2Model({}): skinName exceeds MAX_QPATH.", skinName);
    }

    // First things first.  If this is a ghoul2 model, then let's make sure we demolish this first.
    if (ent->ghoul2 && trap->G2API_HaveWeGhoul2Models(ent->ghoul2)) {
        trap->G2API_CleanGhoul2Models(&(ent->ghoul2));
    }

    // rww - just load the "standard" model for the server"
    if (!precachedKyle) {
        int defSkin;

        Q_FormatTo(afilename, "models/players/" DEFAULT_MODEL "/model.glm");
        handle = trap->G2API_InitGhoul2Model(&precachedKyle, afilename, 0, 0, -20, 0, 0);

        if (handle < 0) {
            return;
        }

        defSkin = trap->R_RegisterSkin("models/players/" DEFAULT_MODEL "/model_default.skin");
        trap->G2API_SetSkin(precachedKyle, 0, defSkin, defSkin);
    }

    if (precachedKyle && trap->G2API_HaveWeGhoul2Models(precachedKyle)) {
        if (d_perPlayerGhoul2.integer || ent->s.number >= MAX_CLIENTS ||
            G_PlayerHasCustomSkeleton(ent)) { // rww - allow option for perplayer models on server for collision and bolt stuff.
            char modelFullPath[MAX_QPATH];
            char truncModelName[MAX_QPATH];
            char skin[MAX_QPATH];
            char vehicleName[MAX_QPATH];
            int skinHandle = 0;
            int i = 0;
            char* p;

            // If this is a vehicle, get it's model name.
            if (ent->client->NPC_class == class_t::CLASS_VEHICLE) {
                char realModelName[MAX_QPATH];

                Q_strncpyz(vehicleName, modelname, sizeof(vehicleName));
                BG_GetVehicleModelName(realModelName, modelname, sizeof(realModelName));
                strcpy(truncModelName, realModelName);
                skin[0] = 0;
                if (ent->m_pVehicle && ent->m_pVehicle->m_pVehicleInfo && ent->m_pVehicle->m_pVehicleInfo->skin && ent->m_pVehicle->m_pVehicleInfo->skin[0]) {
                    skinHandle =
                        trap->R_RegisterSkin(Q_Format("models/players/{}/model_{}.skin", realModelName, ent->m_pVehicle->m_pVehicleInfo->skin).c_str());
                }
                else {
                    skinHandle = trap->R_RegisterSkin(Q_Format("models/players/{}/model_default.skin", realModelName).c_str());
                }
            }
            else {
                if (skinName && skinName[0]) {
                    strcpy(skin, skinName);
                    strcpy(truncModelName, modelname);
                }
                else {
                    strcpy(skin, "default");

                    strcpy(truncModelName, modelname);
                    p = Q_strrchr(truncModelName, '/');

                    if (p) {
                        *p = 0;
                        p++;

                        while (p && *p) {
                            skin[i] = *p;
                            i++;
                            p++;
                        }
                        skin[i] = 0;
                        i = 0;
                    }

                    if (!BG_IsValidCharacterModel(truncModelName, skin)) {
                        strcpy(truncModelName, DEFAULT_MODEL);
                        strcpy(skin, "default");
                    }

                    if (level.gametype >= gametype_t::GT_TEAM && level.gametype != gametype_t::GT_SIEGE && !g_jediVmerc.integer) {
                        float colorOverride[3];

                        colorOverride[0] = colorOverride[1] = colorOverride[2] = 0.0f;

                        BG_ValidateSkinForTeam(truncModelName, skin, ent->client->sess.sessionTeam, colorOverride);
                        if (colorOverride[0] != 0.0f || colorOverride[1] != 0.0f || colorOverride[2] != 0.0f) {
                            ent->client->ps.customRGBA[0] = colorOverride[0] * 255.0f;
                            ent->client->ps.customRGBA[1] = colorOverride[1] * 255.0f;
                            ent->client->ps.customRGBA[2] = colorOverride[2] * 255.0f;
                        }

                        // BG_ValidateSkinForTeam( truncModelName, skin, ent->client->sess.sessionTeam, nullptr );
                    }
                    else if (level.gametype == gametype_t::GT_SIEGE) { // force skin for class if appropriate
                        if (ent->client->siegeClass != -1) {
                            siegeClass_t* scl = &bgSiegeClasses[ent->client->siegeClass];
                            if (scl->forcedSkin[0]) {
                                Q_strncpyz(skin, scl->forcedSkin, sizeof(skin));
                            }
                        }
                    }
                }
            }

            if (skin[0]) {
                const char* useSkinName;
                formatText_t useSkinNameText; // holds the text useSkinName points into

                if (strchr(skin, '|')) { // three part skin
                    useSkinName = (useSkinNameText = Q_Format("models/players/{}/|{}", truncModelName, skin)).c_str();
                }
                else {
                    useSkinName = (useSkinNameText = Q_Format("models/players/{}/model_{}.skin", truncModelName, skin)).c_str();
                }

                skinHandle = trap->R_RegisterSkin(useSkinName);
            }

            strcpy(modelFullPath, Q_Format("models/players/{}/model.glm", truncModelName).c_str());
            handle = trap->G2API_InitGhoul2Model(&ent->ghoul2, modelFullPath, 0, skinHandle, -20, 0, 0);

            if (handle < 0) { // Huh. Guess we don't have this model. Use the default.

                if (ent->ghoul2 && trap->G2API_HaveWeGhoul2Models(ent->ghoul2)) {
                    trap->G2API_CleanGhoul2Models(&(ent->ghoul2));
                }
                ent->ghoul2 = nullptr;
                trap->G2API_DuplicateGhoul2Instance(precachedKyle, &ent->ghoul2);
            }
            else {
                trap->G2API_SetSkin(ent->ghoul2, 0, skinHandle, skinHandle);

                GLAName[0] = 0;
                trap->G2API_GetGLAName(ent->ghoul2, 0, GLAName);

                if (!GLAName[0] || (!strstr(GLAName, "players/_humanoid/") && ent->s.number < MAX_CLIENTS && !G_PlayerHasCustomSkeleton(ent))) { // a bad model
                    trap->G2API_CleanGhoul2Models(&(ent->ghoul2));
                    ent->ghoul2 = nullptr;
                    trap->G2API_DuplicateGhoul2Instance(precachedKyle, &ent->ghoul2);
                }

                if (ent->s.number >= MAX_CLIENTS) {
                    ent->s.modelGhoul2 = 1; // so we know to free it on the client when we're removed.

                    if (skin[0]) { // append it after a *
                        strcat(modelFullPath, Q_Format("*{}", skin).c_str());
                    }

                    if (ent->client->NPC_class == class_t::CLASS_VEHICLE) { // vehicles are tricky and send over their vehicle names as the model (the model is
                                                                            // then retrieved based on the vehicle name)
                        ent->s.modelindex = G_ModelIndex(vehicleName);
                    }
                    else {
                        ent->s.modelindex = G_ModelIndex(modelFullPath);
                    }
                }
            }
        }
        else {
            trap->G2API_DuplicateGhoul2Instance(precachedKyle, &ent->ghoul2);
        }
    }
    else {
        return;
    }

    // The model is now loaded.

    GLAName[0] = 0;

    if (!BGPAFtextLoaded) {
        if (BG_ParseAnimationFile("models/players/_humanoid/animation.cfg", &bgHumanoidAnimations, true) == -1) {
            Q_Println("Failed to load humanoid animation file");
            return;
        }
    }

    if (ent->s.number >= MAX_CLIENTS || G_PlayerHasCustomSkeleton(ent)) {
        ent->localAnimIndex = -1;

        GLAName[0] = 0;
        trap->G2API_GetGLAName(ent->ghoul2, 0, GLAName);

        if (GLAName[0] &&
			!strstr(GLAName, "players/_humanoid/") /*&&
			!strstr(GLAName, "players/rockettrooper/")*/)
		{ //it doesn't use humanoid anims.
            char* slash = Q_strrchr(GLAName, '/');
            if (slash) {
                strcpy(slash, "/animation.cfg");

                ent->localAnimIndex = BG_ParseAnimationFile(GLAName, nullptr, false);
            }
        }
        else { // humanoid index.
            if (strstr(GLAName, "players/rockettrooper/")) {
                ent->localAnimIndex = 1;
            }
            else {
                ent->localAnimIndex = 0;
            }
        }

        if (ent->localAnimIndex == -1) {
            Q_Error(errorParm_t::ERR_DROP, "NPC had an invalid GLA");
        }
    }
    else {
        GLAName[0] = 0;
        trap->G2API_GetGLAName(ent->ghoul2, 0, GLAName);

        if (strstr(GLAName, "players/rockettrooper/")) {
            // assert(!"Should not have gotten in here with rockettrooper skel");
            ent->localAnimIndex = 1;
        }
        else {
            ent->localAnimIndex = 0;
        }
    }

    if (ent->s.NPC_class == class_t::CLASS_VEHICLE && ent->m_pVehicle) { // do special vehicle stuff
        char strTemp[128];
        int i;

        // Setup the default first bolt
        i = trap->G2API_AddBolt(ent->ghoul2, 0, "model_root");

        // Setup the droid unit.
        ent->m_pVehicle->m_iDroidUnitTag = trap->G2API_AddBolt(ent->ghoul2, 0, "*droidunit");

        // Setup the Exhausts.
        for (i = 0; i < MAX_VEHICLE_EXHAUSTS; i++) {
            Q_FormatTo(std::span(strTemp, 128), "*exhaust{}", i + 1);
            ent->m_pVehicle->m_iExhaustTag[i] = trap->G2API_AddBolt(ent->ghoul2, 0, strTemp);
        }

        // Setup the Muzzles.
        for (i = 0; i < MAX_VEHICLE_MUZZLES; i++) {
            Q_FormatTo(std::span(strTemp, 128), "*muzzle{}", i + 1);
            ent->m_pVehicle->m_iMuzzleTag[i] = trap->G2API_AddBolt(ent->ghoul2, 0, strTemp);
            if (ent->m_pVehicle->m_iMuzzleTag[i] == -1) { // ergh, try *flash?
                Q_FormatTo(std::span(strTemp, 128), "*flash{}", i + 1);
                ent->m_pVehicle->m_iMuzzleTag[i] = trap->G2API_AddBolt(ent->ghoul2, 0, strTemp);
            }
        }

        // Setup the Turrets.
        for (i = 0; i < MAX_VEHICLE_TURRET_MUZZLES; i++) {
            if (ent->m_pVehicle->m_pVehicleInfo->turret[i].gunnerViewTag) {
                ent->m_pVehicle->m_iGunnerViewTag[i] = trap->G2API_AddBolt(ent->ghoul2, 0, ent->m_pVehicle->m_pVehicleInfo->turret[i].gunnerViewTag);
            }
            else {
                ent->m_pVehicle->m_iGunnerViewTag[i] = -1;
            }
        }
    }

    if (ent->client->ps.weapon == weapon_t::WP_SABER || ent->s.number < MAX_CLIENTS) { // a player or NPC saber user
        trap->G2API_AddBolt(ent->ghoul2, 0, "*r_hand");
        trap->G2API_AddBolt(ent->ghoul2, 0, "*l_hand");

        // rhand must always be first bolt. lhand always second. Whichever you want the
        // jetpack bolted to must always be third.
        trap->G2API_AddBolt(ent->ghoul2, 0, "*chestg");

        // claw bolts
        trap->G2API_AddBolt(ent->ghoul2, 0, "*r_hand_cap_r_arm");
        trap->G2API_AddBolt(ent->ghoul2, 0, "*l_hand_cap_l_arm");

        trap->G2API_SetBoneAnim(ent->ghoul2, 0, "model_root", 0, 12, boneFlags_t::BONE_ANIM_OVERRIDE_LOOP, 1.0f, level.time, -1, -1);
        trap->G2API_SetBoneAngles(ent->ghoul2, 0, "upper_lumbar", tempVec, boneFlags_t::BONE_ANGLES_POSTMULT, orientations_t::POSITIVE_X,
                                  orientations_t::NEGATIVE_Y, orientations_t::NEGATIVE_Z, nullptr, 0, level.time);
        trap->G2API_SetBoneAngles(ent->ghoul2, 0, "cranium", tempVec, boneFlags_t::BONE_ANGLES_POSTMULT, orientations_t::POSITIVE_Z, orientations_t::NEGATIVE_Y,
                                  orientations_t::POSITIVE_X, nullptr, 0, level.time);

        if (!g2SaberInstance) {
            trap->G2API_InitGhoul2Model(&g2SaberInstance, DEFAULT_SABER_MODEL, 0, 0, -20, 0, 0);

            if (g2SaberInstance) {
                // indicate we will be bolted to model 0 (ie the player) on bolt 0 (always the right hand) when we get copied
                trap->G2API_SetBoltInfo(g2SaberInstance, 0, 0);
                // now set up the gun bolt on it
                trap->G2API_AddBolt(g2SaberInstance, 0, "*blade1");
            }
        }

        if (G_SaberModelSetup(ent)) {
            if (g2SaberInstance) {
                trap->G2API_CopySpecificGhoul2Model(g2SaberInstance, 0, ent->ghoul2, 1);
            }
        }
    }

    if (ent->s.number >= MAX_CLIENTS) {                                  // some extra NPC stuff
        if (trap->G2API_AddBolt(ent->ghoul2, 0, "lower_lumbar") == -1) { // check now to see if we have this bone for setting anims and such
            ent->noLumbar = true;
        }
    }
}

/*
===========
ClientUserInfoChanged

Called from ClientConnect when the player first connects and
directly by the server system when the player updates a userinfo variable.

The game can override any of the settings and call trap->SetUserinfo
if desired.
============
*/

bool G_SetSaber(gentity_t* ent, int saberNum, const char* saberName, bool siegeOverride);
void G_ValidateSiegeClassForTeam(gentity_t* ent, team_t team);

typedef struct userinfoValidate_s {
    const char *field, *fieldClean;
    unsigned int minCount, maxCount;
} userinfoValidate_t;

#define UIF(x, _min, _max) {STRING(\\) #x STRING(\\), STRING(x), _min, _max}
static userinfoValidate_t userinfoFields[] = {
    UIF(cl_guid, 0, 0),       // not allowed, q3fill protection
    UIF(cl_punkbuster, 0, 0), // not allowed, q3fill protection
    UIF(ip, 0, 1),            // engine adds this at the end
    UIF(name, 1, 1),
    UIF(model, 1, 1),
    UIF(forcepowers, 1, 1),
    UIF(color1, 1, 1),
    UIF(color2, 1, 1),
    UIF(handicap, 1, 1),
    UIF(sex, 0, 1),
    UIF(cg_predictItems, 1, 1),
    UIF(saber1, 1, 1),
    UIF(saber2, 1, 1),
    UIF(char_color_red, 1, 1),
    UIF(char_color_green, 1, 1),
    UIF(char_color_blue, 1, 1),
    UIF(teamtask, 0, 1),    // optional
    UIF(password, 0, 1),    // optional
    UIF(teamoverlay, 0, 1), // only registered in cgame, not sent when connecting
};
static const int numUserinfoFields = ARRAY_LEN(userinfoFields);

static const char* userinfoValidateExtra[std::to_underlying(userinfoValidationBits_t::USERINFO_VALIDATION_MAX)] = {
    "Size",               // USERINFO_VALIDATION_SIZE
    "# of slashes",       // USERINFO_VALIDATION_SLASH
    "Extended ascii",     // USERINFO_VALIDATION_EXTASCII
    "Control characters", // USERINFO_VALIDATION_CONTROLCHARS
};

void Svcmd_ToggleUserinfoValidation_f(void)
{
    if (trap->Argc() == 1) {
        int i = 0;
        for (i = 0; i < numUserinfoFields; i++) {
            if ((g_userinfoValidate.integer & (1 << i)))
                Q_Println("{:2} [X] {}", i, userinfoFields[i].fieldClean);
            else
                Q_Println("{:2} [ ] {}", i, userinfoFields[i].fieldClean);
        }
        for (; i < numUserinfoFields + std::to_underlying(userinfoValidationBits_t::USERINFO_VALIDATION_MAX); i++) {
            if ((g_userinfoValidate.integer & (1 << i)))
                Q_Println("{:2} [X] {}", i, userinfoValidateExtra[i - numUserinfoFields]);
            else
                Q_Println("{:2} [ ] {}", i, userinfoValidateExtra[i - numUserinfoFields]);
        }
        return;
    }
    else {
        char arg[8] = {0};
        int index;

        trap->Argv(1, arg, sizeof(arg));
        index = atoi(arg);

        if (index < 0 || index > numUserinfoFields + std::to_underlying(userinfoValidationBits_t::USERINFO_VALIDATION_MAX) - 1) {
            Q_Println("ToggleUserinfoValidation: Invalid range: {} [0, {}]", index,
                      numUserinfoFields + std::to_underlying(userinfoValidationBits_t::USERINFO_VALIDATION_MAX) - 1);
            return;
        }

        trap->Cvar_Set("g_userinfoValidate",
                       Q_Format("{}", (1 << index) ^ (g_userinfoValidate.integer &
                                                      ((1 << (numUserinfoFields + std::to_underlying(userinfoValidationBits_t::USERINFO_VALIDATION_MAX))) - 1)))
                           .c_str());
        trap->Cvar_Update(&g_userinfoValidate);

        if (index < numUserinfoFields)
            Q_Println("{} {}", userinfoFields[index].fieldClean, ((g_userinfoValidate.integer & (1 << index)) ? "Validated" : "Ignored"));
        else
            Q_Println("{} {}", userinfoValidateExtra[index - numUserinfoFields], ((g_userinfoValidate.integer & (1 << index)) ? "Validated" : "Ignored"));
    }
}

const char* G_ValidateUserinfo(const char* userinfo)
{
    static formatText_t text; // the text returned, valid until the next call
    unsigned int i = 0, count = 0;
    size_t length = strlen(userinfo);
    userinfoValidate_t* info = nullptr;
    char key[BIG_INFO_KEY], value[BIG_INFO_VALUE];
    const char* s;
    unsigned int fieldCount[ARRAY_LEN(userinfoFields)];

    memset(fieldCount, 0, sizeof(fieldCount));

    // size checks
    if (g_userinfoValidate.integer & (1 << (numUserinfoFields + std::to_underlying(userinfoValidationBits_t::USERINFO_VALIDATION_SIZE)))) {
        if (length < 1)
            return "Userinfo too short";
        else if (length >= MAX_INFO_STRING)
            return "Userinfo too long";
    }

    // slash checks
    if (g_userinfoValidate.integer & (1 << (numUserinfoFields + std::to_underlying(userinfoValidationBits_t::USERINFO_VALIDATION_SLASH)))) {
        // there must be a leading slash
        if (userinfo[0] != '\\')
            return "Missing leading slash";

        // no trailing slashes allowed, engine will append ip\\ip:port
        if (userinfo[length - 1] == '\\')
            return "Trailing slash";

        // format for userinfo field is: \\key\\value
        // so there must be an even amount of slashes
        for (i = 0, count = 0; i < length; i++) {
            if (userinfo[i] == '\\')
                count++;
        }
        if ((count & 1)) // odd
            return "Bad number of slashes";
    }

    // extended characters are impossible to type, may want to disable
    if (g_userinfoValidate.integer & (1 << (numUserinfoFields + std::to_underlying(userinfoValidationBits_t::USERINFO_VALIDATION_EXTASCII)))) {
        for (i = 0, count = 0; i < length; i++) {
            if (userinfo[i] < 0)
                count++;
        }
        if (count)
            return "Extended ASCII characters found";
    }

    // disallow \n \r ; and \"
    if (g_userinfoValidate.integer & (1 << (numUserinfoFields + std::to_underlying(userinfoValidationBits_t::USERINFO_VALIDATION_CONTROLCHARS)))) {
        if (Q_strchrs(userinfo, "\n\r;\""))
            return "Invalid characters found";
    }

    s = userinfo;
    while (s) {
        Info_NextPair(&s, key, value);

        if (!key[0])
            break;

        for (i = 0; i < numUserinfoFields; i++) {
            if (!Q_stricmp(key, userinfoFields[i].fieldClean))
                fieldCount[i]++;
        }
    }

    // count the number of fields
    for (i = 0, info = userinfoFields; i < numUserinfoFields; i++, info++) {
        if (g_userinfoValidate.integer & (1 << i)) {
            if (info->minCount && !fieldCount[i])
                return (text = Q_Format("{} field not found", info->fieldClean)).c_str();
            else if (fieldCount[i] > info->maxCount)
                return (text = Q_Format("Too many {} fields ({}/{})", info->fieldClean, static_cast<int>(fieldCount[i]), static_cast<int>(info->maxCount)))
                    .c_str();
        }
    }

    return nullptr;
}

bool ClientUserinfoChanged(int clientNum)
{
    gentity_t* ent = g_entities + clientNum;
    gclient_t* client = ent->client;
    int health = 100, maxHealth = 100, teamLeader;
    team_t team = team_t::TEAM_FREE;
    const char* s = nullptr;
    const char* value = nullptr;
    char userinfo[MAX_INFO_STRING], buf[MAX_INFO_STRING], oldClientinfo[MAX_INFO_STRING], model[MAX_QPATH], forcePowers[DEFAULT_FORCEPOWERS_LEN],
        oldname[MAX_NETNAME], className[MAX_QPATH], color1[16], color2[16];
    bool modelChanged = false;
    gender_t gender = gender_t::GENDER_MALE;

    trap->GetUserinfo(clientNum, userinfo, sizeof(userinfo));

    // check for malformed or illegal info strings
    s = G_ValidateUserinfo(userinfo);
    if (s && *s) {
        G_SecurityLogPrintln("Client {} ({}) failed userinfo validation: {} [IP: {}]", clientNum, ent->client->pers.netname, s, client->sess.IP);
        trap->DropClient(clientNum, Q_Format("Failed userinfo validation: {}", s).c_str());
        G_LogPrintln("Userinfo: {}", userinfo);
        return false;
    }

    // check for local client
    s = Info_ValueForKey(userinfo, "ip");
    if (!strcmp(s, "localhost") && !Any(ent->r.svFlags & svFlags_t::SVF_BOT))
        client->pers.localClient = true;

    // check the item prediction
    s = Info_ValueForKey(userinfo, "cg_predictItems");
    if (!atoi(s))
        client->pers.predictItemPickup = false;
    else
        client->pers.predictItemPickup = true;

    // set name
    Q_strncpyz(oldname, client->pers.netname, sizeof(oldname));
    s = Info_ValueForKey(userinfo, "name");
    ClientCleanName(s, client->pers.netname, sizeof(client->pers.netname));
    Q_strncpyz(client->pers.netname_nocolor, client->pers.netname, sizeof(client->pers.netname_nocolor));
    Q_StripColor(client->pers.netname_nocolor);

    if (client->sess.sessionTeam == team_t::TEAM_SPECTATOR && client->sess.spectatorState == spectatorState_t::SPECTATOR_SCOREBOARD) {
        Q_strncpyz(client->pers.netname, "scoreboard", sizeof(client->pers.netname));
        Q_strncpyz(client->pers.netname_nocolor, "scoreboard", sizeof(client->pers.netname_nocolor));
    }

    if (client->pers.connected == clientConnected_t::CON_CONNECTED && strcmp(oldname, client->pers.netname)) {
        if (client->pers.netnameTime > level.time) {
            trap->SendServerCommand(clientNum, Q_Format("print \"{}\n\"", G_GetStringEdString("MP_SVGAME", "NONAMECHANGE")).c_str());

            Info_SetValueForKey(userinfo, "name", oldname);
            trap->SetUserinfo(clientNum, userinfo);
            Q_strncpyz(client->pers.netname, oldname, sizeof(client->pers.netname));
            Q_strncpyz(client->pers.netname_nocolor, oldname, sizeof(client->pers.netname_nocolor));
            Q_StripColor(client->pers.netname_nocolor);
        }
        else {
            trap->SendServerCommand(
                -1, Q_Format("print \"{}" S_COLOR_WHITE " {} {}\n\"", oldname, G_GetStringEdString("MP_SVGAME", "PLRENAME"), client->pers.netname).c_str());
            G_LogPrintln("ClientRename: {} [{}] ({}) \"{}^7\" -> \"{}^7\"", clientNum, ent->client->sess.IP, ent->client->pers.guid, oldname,
                         ent->client->pers.netname);
            client->pers.netnameTime = level.time + 5000;
        }
    }

    // set model
    Q_strncpyz(model, Info_ValueForKey(userinfo, "model"), sizeof(model));

    if (d_perPlayerGhoul2.integer && Q_stricmp(model, client->modelname)) {
        Q_strncpyz(client->modelname, model, sizeof(client->modelname));
        modelChanged = true;
    }

    client->ps.customRGBA[0] = (value = Info_ValueForKey(userinfo, "char_color_red")) ? Com_Clampi(0, 255, atoi(value)) : 255;
    client->ps.customRGBA[1] = (value = Info_ValueForKey(userinfo, "char_color_green")) ? Com_Clampi(0, 255, atoi(value)) : 255;
    client->ps.customRGBA[2] = (value = Info_ValueForKey(userinfo, "char_color_blue")) ? Com_Clampi(0, 255, atoi(value)) : 255;

    // Prevent skins being too dark
    if (g_charRestrictRGB.integer && ((client->ps.customRGBA[0] + client->ps.customRGBA[1] + client->ps.customRGBA[2]) < 100))
        client->ps.customRGBA[0] = client->ps.customRGBA[1] = client->ps.customRGBA[2] = 255;

    client->ps.customRGBA[3] = 255;

    Q_strncpyz(forcePowers, Info_ValueForKey(userinfo, "forcepowers"), sizeof(forcePowers));

    // update our customRGBA for team colors.
    if (level.gametype >= gametype_t::GT_TEAM && level.gametype != gametype_t::GT_SIEGE && !g_jediVmerc.integer) {
        char skin[MAX_QPATH] = {0};
        vec3_t colorOverride = {0.0f};

        VectorClear(colorOverride);

        BG_ValidateSkinForTeam(model, skin, client->sess.sessionTeam, colorOverride);
        if (colorOverride[0] != 0.0f || colorOverride[1] != 0.0f || colorOverride[2] != 0.0f)
            VectorScaleM(colorOverride, 255.0f, client->ps.customRGBA);
    }

    // bots set their team a few frames later
    if (level.gametype >= gametype_t::GT_TEAM && Any(g_entities[clientNum].r.svFlags & svFlags_t::SVF_BOT)) {
        s = Info_ValueForKey(userinfo, "team");
        if (!Q_stricmp(s, "red") || !Q_stricmp(s, "r"))
            team = team_t::TEAM_RED;
        else if (!Q_stricmp(s, "blue") || !Q_stricmp(s, "b"))
            team = team_t::TEAM_BLUE;
        else
            team = PickTeam(clientNum); // pick the team with the least number of players
    }
    else
        team = client->sess.sessionTeam;

    // Testing to see if this fixes the problem with a bot's team getting set incorrectly.
    team = client->sess.sessionTeam;

    // Set the siege class
    if (level.gametype == gametype_t::GT_SIEGE) {
        Q_strncpyz(className, client->sess.siegeClass, sizeof(className));

        // Now that the team is legal for sure, we'll go ahead and get an index for it.
        client->siegeClass = BG_SiegeFindClassIndexByName(className);
        if (client->siegeClass == -1) {
            // ok, get the first valid class for the team you're on then, I guess.
            BG_SiegeCheckClassLegality(team, className);
            Q_strncpyz(client->sess.siegeClass, className, sizeof(client->sess.siegeClass));
            client->siegeClass = BG_SiegeFindClassIndexByName(className);
        }
        else {
            // otherwise, make sure the class we are using is legal.
            G_ValidateSiegeClassForTeam(ent, team);
            Q_strncpyz(className, client->sess.siegeClass, sizeof(className));
        }

        if (client->siegeClass != -1) {
            // Set the sabers if the class dictates
            siegeClass_t* scl = &bgSiegeClasses[client->siegeClass];

            G_SetSaber(ent, 0, scl->saber1[0] ? scl->saber1 : DEFAULT_SABER, true);
            G_SetSaber(ent, 1, scl->saber2[0] ? scl->saber2 : "none", true);

            // make sure the saber models are updated
            G_SaberModelSetup(ent);

            if (scl->forcedModel[0]) {
                // be sure to override the model we actually use
                Q_strncpyz(model, scl->forcedModel, sizeof(model));
                if (d_perPlayerGhoul2.integer && Q_stricmp(model, client->modelname)) {
                    Q_strncpyz(client->modelname, model, sizeof(client->modelname));
                    modelChanged = true;
                }
            }

            if (G_PlayerHasCustomSkeleton(ent)) { // force them to use their class model on the server, if the class dictates
                if (Q_stricmp(model, client->modelname) || ent->localAnimIndex == 0) {
                    Q_strncpyz(client->modelname, model, sizeof(client->modelname));
                    modelChanged = true;
                }
            }
        }
    }
    else
        Q_strncpyz(className, "none", sizeof(className));

    // only set the saber name on the first connect.
    //	it will be read from userinfo on ClientSpawn and stored in client->pers.saber1/2
    if (!VALIDSTRING(client->pers.saber1) || !VALIDSTRING(client->pers.saber2)) {
        G_SetSaber(ent, 0, Info_ValueForKey(userinfo, "saber1"), false);
        G_SetSaber(ent, 1, Info_ValueForKey(userinfo, "saber2"), false);
    }

    // set max health
    if (level.gametype == gametype_t::GT_SIEGE && client->siegeClass != -1) {
        siegeClass_t* scl = &bgSiegeClasses[client->siegeClass];

        if (scl->maxhealth)
            maxHealth = scl->maxhealth;

        health = maxHealth;
    }
    else
        health = Com_Clampi(1, 100, atoi(Info_ValueForKey(userinfo, "handicap")));

    client->pers.maxHealth = health;
    if (client->pers.maxHealth < 1 || client->pers.maxHealth > maxHealth)
        client->pers.maxHealth = 100;
    client->ps.stats[statIndex_t::STAT_MAX_HEALTH] = client->pers.maxHealth;

    if (level.gametype >= gametype_t::GT_TEAM)
        client->pers.teamInfo = true;
    else {
        s = Info_ValueForKey(userinfo, "teamoverlay");
        if (!*s || atoi(s) != 0)
            client->pers.teamInfo = true;
        else
            client->pers.teamInfo = false;
    }

    // team task (0 = none, 1 = offence, 2 = defence)
    //	teamTask = atoi(Info_ValueForKey(userinfo, "teamtask"));
    // team Leader (1 = leader, 0 is normal player)
    teamLeader = client->sess.teamLeader;

    // colors
    Q_strncpyz(color1, Info_ValueForKey(userinfo, "color1"), sizeof(color1));
    Q_strncpyz(color2, Info_ValueForKey(userinfo, "color2"), sizeof(color2));

    // gender hints
    s = Info_ValueForKey(userinfo, "sex");
    if (!Q_stricmp(s, "female"))
        gender = gender_t::GENDER_FEMALE;
    else
        gender = gender_t::GENDER_MALE;

    // send over a subset of the userinfo keys so other clients can
    // print scoreboards, display models, and play custom sounds
    buf[0] = '\0';
    Q_strcat(buf, sizeof(buf), Q_Format("n\\{}\\", client->pers.netname).c_str());
    Q_strcat(buf, sizeof(buf), Q_Format("t\\{}\\", client->sess.sessionTeam).c_str());
    Q_strcat(buf, sizeof(buf), Q_Format("model\\{}\\", model).c_str());
    if (gender == gender_t::GENDER_FEMALE)
        Q_strcat(buf, sizeof(buf), Q_Format("ds\\{}\\", 'f').c_str());
    else
        Q_strcat(buf, sizeof(buf), Q_Format("ds\\{}\\", 'm').c_str());
    Q_strcat(buf, sizeof(buf), Q_Format("st\\{}\\", client->pers.saber1).c_str());
    Q_strcat(buf, sizeof(buf), Q_Format("st2\\{}\\", client->pers.saber2).c_str());
    Q_strcat(buf, sizeof(buf), Q_Format("c1\\{}\\", color1).c_str());
    Q_strcat(buf, sizeof(buf), Q_Format("c2\\{}\\", color2).c_str());
    Q_strcat(buf, sizeof(buf), Q_Format("hc\\{}\\", client->pers.maxHealth).c_str());
    if (Any(ent->r.svFlags & svFlags_t::SVF_BOT))
        Q_strcat(buf, sizeof(buf), Q_Format("skill\\{}\\", Info_ValueForKey(userinfo, "skill")).c_str());
    if (level.gametype == gametype_t::GT_DUEL || level.gametype == gametype_t::GT_POWERDUEL) {
        Q_strcat(buf, sizeof(buf), Q_Format("w\\{}\\", client->sess.wins).c_str());
        Q_strcat(buf, sizeof(buf), Q_Format("l\\{}\\", client->sess.losses).c_str());
    }
    if (level.gametype == gametype_t::GT_POWERDUEL)
        Q_strcat(buf, sizeof(buf), Q_Format("dt\\{}\\", client->sess.duelTeam).c_str());
    if (level.gametype >= gametype_t::GT_TEAM) {
        //	Q_strcat( buf, sizeof( buf ), Q_Format("tt\\{}\\", teamTask).c_str() );
        Q_strcat(buf, sizeof(buf), Q_Format("tl\\{}\\", teamLeader).c_str());
    }
    if (level.gametype == gametype_t::GT_SIEGE) {
        Q_strcat(buf, sizeof(buf), Q_Format("siegeclass\\{}\\", className).c_str());
        Q_strcat(buf, sizeof(buf), Q_Format("sdt\\{}\\", client->sess.siegeDesiredTeam).c_str());
    }

    trap->GetConfigstring(CS_PLAYERS + clientNum, oldClientinfo, sizeof(oldClientinfo));
    trap->SetConfigstring(CS_PLAYERS + clientNum, buf);

    // only going to be true for allowable server-side custom skeleton cases
    if (modelChanged) {
        // update the server g2 instance if appropriate
        const char* modelname = Info_ValueForKey(userinfo, "model");
        SetupGameGhoul2Model(ent, modelname, nullptr);

        if (ent->ghoul2 && ent->client)
            ent->client->renderInfo.lastG2 = nullptr; // update the renderinfo bolts next update.

        client->torsoAnimExecute = client->legsAnimExecute = animNumber_t::ANIM_NONE;
        client->torsoLastFlip = client->legsLastFlip = false;
    }

    if (g_logClientInfo.integer) {
        if (strcmp(oldClientinfo, buf))
            G_LogPrintln("ClientUserinfoChanged: {} {}", clientNum, buf);
        else
            G_LogPrintln("ClientUserinfoChanged: {} <no change>", clientNum);
    }

    return true;
}

/*
===========
ClientConnect

Called when a player begins connecting to the server.
Called again for every map change or tournament restart.

The session information will be valid after exit.

Return nullptr if the client should be allowed, otherwise return
a string with the reason for denial.

Otherwise, the client will be sent the current gamestate
and will eventually get to ClientBegin.

firstTime will be true the very first time a client connects
to the server machine, but false on map changes and tournament
restarts.
============
*/

static bool CompareIPs(const char* ip1, const char* ip2)
{
    while (1) {
        if (*ip1 != *ip2)
            return false;
        if (!*ip1 || *ip1 == ':')
            break;
        ip1++;
        ip2++;
    }

    return true;
}

const char* ClientConnect(int clientNum, bool firstTime, bool isBot)
{
    const char* value = nullptr;
    gentity_t *ent = nullptr, *te = nullptr;
    gclient_t* client;
    char userinfo[MAX_INFO_STRING] = {0}, tmpIP[NET_ADDRSTRMAXLEN] = {0}, guid[33] = {0};

    ent = &g_entities[clientNum];

    ent->s.number = clientNum;
    ent->classname = "connecting";

    trap->GetUserinfo(clientNum, userinfo, sizeof(userinfo));

    value = Info_ValueForKey(userinfo, "ja_guid");
    if (value[0])
        Q_strncpyz(guid, value, sizeof(guid));
    else if (isBot)
        Q_strncpyz(guid, "BOT", sizeof(guid));
    else
        Q_strncpyz(guid, "NOGUID", sizeof(guid));

    // check to see if they are on the banned IP list
    value = Info_ValueForKey(userinfo, "ip");
    Q_strncpyz(tmpIP, isBot ? "Bot" : value, sizeof(tmpIP));
    if (G_FilterPacket(value)) {
        return "Banned.";
    }

    if (!isBot && g_needpass.integer) {
        // check for a password
        value = Info_ValueForKey(userinfo, "password");
        if (g_password.string[0] && Q_stricmp(g_password.string, "none") && strcmp(g_password.string, value) != 0) {
            static char sTemp[1024];
            Q_strncpyz(sTemp, G_GetStringEdString("MP_SVGAME", "INVALID_ESCAPE_TO_MAIN"), sizeof(sTemp));
            return sTemp; // return "Invalid password";
        }
    }

    if (!isBot && firstTime) {
        if (g_antiFakePlayer.integer) { // patched, check for > g_maxConnPerIP connections from same IP
            int count = 0, i = 0;
            for (i = 0; i < sv_maxclients.integer; i++) {
#if 0
					if ( level.clients[i].pers.connected != clientConnected_t::CON_DISCONNECTED && i != clientNum )
					{
						if ( CompareIPs( clientNum, i ) )
						{
							if ( !level.security.clientConnectionActive[i] )
							{//This IP has a dead connection pending, wait for it to time out
							//	client->pers.connected = clientConnected_t::CON_DISCONNECTED;
								return "Please wait, another connection from this IP is still pending...";
							}
						}
					}
#else
                if (CompareIPs(tmpIP, level.clients[i].sess.IP))
                    count++;
#endif
            }
            if (count > g_maxConnPerIP.integer) {
                //	client->pers.connected = clientConnected_t::CON_DISCONNECTED;
                return "Too many connections from the same IP";
            }
        }
    }

    if (ent->inuse) { // if a player reconnects quickly after a disconnect, the client disconnect may never be called, thus flag can get lost in the ether
        G_LogPrintln("Forcing disconnect on active client: {}", clientNum);
        // so lets just fix up anything that should happen on a disconnect
        ClientDisconnect(clientNum);
    }

    // they can connect
    client = &level.clients[clientNum];
    ent->client = client;

    // assign the pointer for bg entity access
    ent->playerState = &ent->client->ps;

    memset(client, 0, sizeof(*client));

    Q_strncpyz(client->pers.guid, guid, sizeof(client->pers.guid));

    client->pers.connected = clientConnected_t::CON_CONNECTING;
    client->pers.connectTime = level.time;

    // read or initialize the session data
    if (firstTime || level.newSession) {
        G_InitSessionData(client, userinfo, isBot);
    }
    G_ReadSessionData(client);

    if (level.gametype == gametype_t::GT_SIEGE &&
        (firstTime || level.newSession)) {                 // if this is the first time then auto-assign a desired siege team and show briefing for that team
        client->sess.siegeDesiredTeam = team_t::TEAM_FREE; // PickTeam(ent->s.number);
        /*
        trap->SendServerCommand(ent->s.number, Q_Format("sb {}", client->sess.siegeDesiredTeam).c_str());
        */
        // don't just show it - they'll see it if they switch to a team on purpose.
    }

    if (level.gametype == gametype_t::GT_SIEGE && client->sess.sessionTeam != team_t::TEAM_SPECTATOR) {
        if (firstTime || level.newSession) { // start as spec
            client->sess.siegeDesiredTeam = client->sess.sessionTeam;
            client->sess.sessionTeam = team_t::TEAM_SPECTATOR;
        }
    }
    else if (level.gametype == gametype_t::GT_POWERDUEL && client->sess.sessionTeam != team_t::TEAM_SPECTATOR) {
        client->sess.sessionTeam = team_t::TEAM_SPECTATOR;
    }

    if (isBot) {
        ent->r.svFlags |= svFlags_t::SVF_BOT;
        ent->inuse = true;
        if (!G_BotConnect(clientNum, !firstTime)) {
            return "BotConnectfailed";
        }
    }

    // get and distribute relevent paramters
    if (!ClientUserinfoChanged(clientNum))
        return "Failed userinfo validation";

    if (!isBot && firstTime) {
        if (!tmpIP[0]) { // No IP sent when connecting, probably an unban hack attempt
            client->pers.connected = clientConnected_t::CON_DISCONNECTED;
            G_SecurityLogPrintln("Client {} ({}) sent no IP when connecting.", clientNum, client->pers.netname);
            return "Invalid userinfo detected";
        }
    }

    if (firstTime)
        Q_strncpyz(client->sess.IP, tmpIP, sizeof(client->sess.IP));

    G_LogPrintln("ClientConnect: {} [{}] ({}) \"{}^7\"", clientNum, tmpIP, guid, client->pers.netname);

    // don't do the "xxx connected" messages if they were caried over from previous level
    if (firstTime) {
        trap->SendServerCommand(-1,
                                Q_Format("print \"{}" S_COLOR_WHITE " {}\n\"", client->pers.netname, G_GetStringEdString("MP_SVGAME", "PLCONNECT")).c_str());
    }

    if (level.gametype >= gametype_t::GT_TEAM && client->sess.sessionTeam != team_t::TEAM_SPECTATOR) {
        BroadcastTeamChange(client, std::nullopt);
    }

    // count current clients and rank for scoreboard
    CalculateRanks();

    te = G_TempEntity(vec3_origin, entity_event_t::EV_CLIENTJOIN);
    te->r.svFlags |= svFlags_t::SVF_BROADCAST;
    te->s.eventParm = clientNum;

    // for statistics
    //	client->areabits = areabits;
    //	if ( !client->areabits )
    //		client->areabits = G_Alloc( (trap->AAS_PointReachabilityAreaIndex( nullptr ) + 7) / 8 );

    return nullptr;
}

void G_WriteClientSessionData(gclient_t* client);

void WP_SetSaber(int entNum, saberInfo_t* sabers, int saberNum, const char* saberName);

/*
===========
ClientBegin

called when a client has finished connecting, and is ready
to be placed into the level.  This will happen every level load,
and on transition between teams, but doesn't happen on respawns
============
*/
extern bool gSiegeRoundBegun;
extern bool gSiegeRoundEnded;
extern bool g_dontPenalizeTeam; // g_cmds.cpp
void SetTeamQuick(gentity_t* ent, team_t team, bool doBegin);
void ClientBegin(int clientNum, bool allowTeamReset)
{
    gentity_t* ent;
    gclient_t* client;
    entityFlags_t flags;
    char userinfo[MAX_INFO_VALUE];
    const char* modelname;
    int spawnCount;

    ent = g_entities + clientNum;

    if (Any(ent->r.svFlags & svFlags_t::SVF_BOT) && level.gametype >= gametype_t::GT_TEAM) {
        if (allowTeamReset) {
            const char* team = "Red";
            team_t preSess;

            // SetTeam(ent, "");
            ent->client->sess.sessionTeam = PickTeam(-1);
            trap->GetUserinfo(clientNum, userinfo, MAX_INFO_STRING);

            if (ent->client->sess.sessionTeam == team_t::TEAM_SPECTATOR) {
                ent->client->sess.sessionTeam = team_t::TEAM_RED;
            }

            if (ent->client->sess.sessionTeam == team_t::TEAM_RED) {
                team = "Red";
            }
            else {
                team = "Blue";
            }

            Info_SetValueForKey(userinfo, "team", team);

            trap->SetUserinfo(clientNum, userinfo);

            PS_SetTeam(ent->client->ps, ent->client->sess.sessionTeam);

            preSess = ent->client->sess.sessionTeam;
            G_ReadSessionData(ent->client);
            ent->client->sess.sessionTeam = preSess;
            G_WriteClientSessionData(ent->client);
            if (!ClientUserinfoChanged(clientNum))
                return;
            ClientBegin(clientNum, false);
            return;
        }
    }

    client = level.clients + clientNum;

    if (ent->r.linked) {
        trap->UnlinkEntity((sharedEntity_t*)ent);
    }
    G_InitGentity(ent);
    ent->touch = nullptr;
    ent->pain = nullptr;
    ent->client = client;

    // assign the pointer for bg entity access
    ent->playerState = &ent->client->ps;

    client->pers.connected = clientConnected_t::CON_CONNECTED;
    client->pers.enterTime = level.time;
    client->pers.teamState.state = playerTeamStateState_t::TEAM_BEGIN;

    // save eflags around this, because changing teams will
    // cause this to happen with a valid entity, and we
    // want to make sure the teleport bit is set right
    // so the viewpoint doesn't interpolate through the
    // world to the new position
    flags = client->ps.eFlags;
    spawnCount = client->ps.persistant[persEnum_t::PERS_SPAWN_COUNT];

    forcePowers_t fp = forcePowers_t::FP_FIRST;

    while (fp < forcePowers_t::NUM_FORCE_POWERS) {
        if (ent->client->ps.fd.forcePowersActive & Bit(fp)) {
            WP_ForcePowerStop(ent, fp);
        }
        fp++;
    }

    for (trackchan_t ch = trackchan_t::TRACK_CHANNEL_1; ch < trackchan_t::NUM_TRACK_CHANNELS; ch++) {
        const int sound = ent->client->ps.fd.killSoundEntIndex[ch - trackchan_t::TRACK_CHANNEL_NONE];
        if (sound && sound < MAX_GENTITIES && sound > 0) {
            G_MuteSound(sound, sound::Slot::None);
        }
    }

    memset(&client->ps, 0, sizeof(client->ps));
    client->ps.eFlags = flags;
    client->ps.persistant[persEnum_t::PERS_SPAWN_COUNT] = spawnCount;

    client->ps.hasDetPackPlanted = false;

    // first-time force power initialization
    WP_InitForcePowers(ent);

    // init saber ent
    WP_SaberInitBladeData(ent);

    // First time model setup for that player.
    trap->GetUserinfo(clientNum, userinfo, sizeof(userinfo));
    modelname = Info_ValueForKey(userinfo, "model");
    SetupGameGhoul2Model(ent, modelname, nullptr);

    if (ent->ghoul2 && ent->client)
        ent->client->renderInfo.lastG2 = nullptr; // update the renderinfo bolts next update.

    if (level.gametype == gametype_t::GT_POWERDUEL && client->sess.sessionTeam != team_t::TEAM_SPECTATOR && client->sess.duelTeam == duelTeam_t::DUELTEAM_FREE)
        SetTeam(ent, "s");
    else {
        if (level.gametype == gametype_t::GT_SIEGE && (!gSiegeRoundBegun || gSiegeRoundEnded))
            SetTeamQuick(ent, team_t::TEAM_SPECTATOR, false);

        // locate ent at a spawn point
        ClientSpawn(ent);
    }

    if (client->sess.sessionTeam != team_t::TEAM_SPECTATOR) {
        if (level.gametype != gametype_t::GT_DUEL || level.gametype == gametype_t::GT_POWERDUEL) {
            trap->SendServerCommand(-1,
                                    Q_Format("print \"{}" S_COLOR_WHITE " {}\n\"", client->pers.netname, G_GetStringEdString("MP_SVGAME", "PLENTER")).c_str());
        }
    }
    G_LogPrintln("ClientBegin: {}", clientNum);

    // count current clients and rank for scoreboard
    CalculateRanks();

    G_ClearClientLog(clientNum);
}

static bool AllForceDisabled(int force)
{
    forcePowers_t i;

    if (force) {
        for (i = forcePowers_t::FP_FIRST; i < forcePowers_t::NUM_FORCE_POWERS; i++) {
            if (!(force & Bit(i))) {
                return false;
            }
        }

        return true;
    }

    return false;
}

// Convenient interface to set all my limb breakage stuff up -rww
void G_BreakArm(gentity_t* ent, brokenLimb_t arm)
{
    std::optional<animNumber_t> anim;

    assert(ent && ent->client);

    if (ent->s.NPC_class == class_t::CLASS_VEHICLE || ent->localAnimIndex > 1) { // no broken limbs for vehicles and non-humanoids
        return;
    }

    if (arm == brokenLimb_t::BROKENLIMB_NONE) { // repair him
        ent->client->ps.brokenLimbs = 0;
        return;
    }

    if (ent->client->ps.fd.saberAnimLevel == saber_styles_t::SS_STAFF) { // I'm too lazy to deal with this as well for now.
        return;
    }

    if (arm == brokenLimb_t::BROKENLIMB_LARM) {
        if (ent->client->saber[1].model[0] && ent->client->ps.weapon == weapon_t::WP_SABER && !ent->client->ps.saberHolstered &&
            ent->client->saber[1].soundOff) { // the left arm shuts off its saber upon being broken
            G_Sound(ent, sound::SoundClass::Saber, sound::Slot::None, ent->client->saber[1].soundOff);
        }
    }

    ent->client->ps.brokenLimbs = 0;         // make sure it's cleared out
    ent->client->ps.brokenLimbs |= Bit(arm); // this arm is now marked as broken

    // Do a pain anim based on the side. Since getting your arm broken does tend to hurt.
    if (arm == brokenLimb_t::BROKENLIMB_LARM) {
        anim = animNumber_t::BOTH_PAIN2;
    }
    else if (arm == brokenLimb_t::BROKENLIMB_RARM) {
        anim = animNumber_t::BOTH_PAIN3;
    }

    if (!anim) {
        return;
    }

    G_SetAnim(ent, &ent->client->pers.cmd, setAnimParts_t::SETANIM_BOTH, *anim, setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD, 0);

    // This could be combined into a single event. But I guess limbs don't break often enough to
    // worry about it.
    G_EntitySound(ent, sound::SoundClass::Voice, sound::Slot::Voice, G_SoundIndex("*pain25.wav"));
    // FIXME: A nice bone snapping sound instead if possible
    G_Sound(ent, sound::SoundClass::Body, sound::Slot::None, G_SoundIndex(Q_Format("sound/player/bodyfall_human{}.wav", Q_irand(1, 3)).c_str()));
}

// Update the ghoul2 instance anims based on the playerstate values
bool BG_SaberStanceAnim(animNumber_t anim);
bool PM_RunningAnim(animNumber_t anim);
void G_UpdateClientAnims(gentity_t* self, float animSpeedScale)
{
    static animNumber_t f;
    static animNumber_t torsoAnim;
    static animNumber_t legsAnim;
    static int firstFrame, lastFrame;
    static boneFlags_t aFlags;
    static float animSpeed, lAnimSpeedScale;
    bool setTorso = false;
    int torsoBlendTime = 0;

    torsoAnim = (self->client->ps.torsoAnim);
    legsAnim = (self->client->ps.legsAnim);

    if (self->client->ps.saberLockFrame) {
        trap->G2API_SetBoneAnim(self->ghoul2, 0, "model_root", self->client->ps.saberLockFrame, self->client->ps.saberLockFrame + 1,
                                boneFlags_t::BONE_ANIM_OVERRIDE_FREEZE | boneFlags_t::BONE_ANIM_BLEND, animSpeedScale, level.time, -1, SABER_LOCK_BLEND_TIME);
        trap->G2API_SetBoneAnim(self->ghoul2, 0, "lower_lumbar", self->client->ps.saberLockFrame, self->client->ps.saberLockFrame + 1,
                                boneFlags_t::BONE_ANIM_OVERRIDE_FREEZE | boneFlags_t::BONE_ANIM_BLEND, animSpeedScale, level.time, -1, SABER_LOCK_BLEND_TIME);
        trap->G2API_SetBoneAnim(self->ghoul2, 0, "Motion", self->client->ps.saberLockFrame, self->client->ps.saberLockFrame + 1,
                                boneFlags_t::BONE_ANIM_OVERRIDE_FREEZE | boneFlags_t::BONE_ANIM_BLEND, animSpeedScale, level.time, -1, SABER_LOCK_BLEND_TIME);
        return;
    }

    if (self->localAnimIndex > 1 && (*bgAllAnims[self->localAnimIndex].anims)[legsAnim].firstFrame == 0 &&
        (*bgAllAnims[self->localAnimIndex].anims)[legsAnim].numFrames == 0) { // We'll allow this for non-humanoids.
        goto tryTorso;
    }

    if (self->client->legsAnimExecute != legsAnim || self->client->legsLastFlip != self->client->ps.legsFlip) {
        animSpeed = 50.0f / (*bgAllAnims[self->localAnimIndex].anims)[legsAnim].frameLerp;
        lAnimSpeedScale = (animSpeed *= animSpeedScale);

        if ((*bgAllAnims[self->localAnimIndex].anims)[legsAnim].loopFrames != -1) {
            aFlags = boneFlags_t::BONE_ANIM_OVERRIDE_LOOP;
        }
        else {
            aFlags = boneFlags_t::BONE_ANIM_OVERRIDE_FREEZE;
        }

        if (animSpeed < 0) { // backwards: from its last frame down to its first, Ghoul2 stopping one frame above the end frame given
            lastFrame = (*bgAllAnims[self->localAnimIndex].anims)[legsAnim].firstFrame - 1;
            firstFrame = (*bgAllAnims[self->localAnimIndex].anims)[legsAnim].firstFrame + (*bgAllAnims[self->localAnimIndex].anims)[legsAnim].numFrames - 1;
        }
        else {
            firstFrame = (*bgAllAnims[self->localAnimIndex].anims)[legsAnim].firstFrame;
            lastFrame = (*bgAllAnims[self->localAnimIndex].anims)[legsAnim].firstFrame + (*bgAllAnims[self->localAnimIndex].anims)[legsAnim].numFrames;
        }

        // the blend the cgame gives the same change (BG_AnimBlendTime), so that the saber is traced on the model the players see
        const int blendTime = BG_AnimBlendTime(self->client->legsAnimExecute, legsAnim);
        if (blendTime) {
            aFlags |= boneFlags_t::BONE_ANIM_BLEND;
        }

        trap->G2API_SetBoneAnim(self->ghoul2, 0, "model_root", firstFrame, lastFrame, aFlags, lAnimSpeedScale, level.time, -1, blendTime);
        self->client->legsAnimExecute = legsAnim;
        self->client->legsLastFlip = self->client->ps.legsFlip;
    }

tryTorso:
    if (self->localAnimIndex > 1 && (*bgAllAnims[self->localAnimIndex].anims)[torsoAnim].firstFrame == 0 &&
        (*bgAllAnims[self->localAnimIndex].anims)[torsoAnim].numFrames == 0)

    { // If this fails as well just return.
        return;
    }
    else if (self->s.number >= MAX_CLIENTS && self->s.NPC_class == class_t::CLASS_VEHICLE) { // we only want to set the root bone for vehicles
        return;
    }

    if ((self->client->torsoAnimExecute != torsoAnim || self->client->torsoLastFlip != self->client->ps.torsoFlip) && !self->noLumbar) {
        aFlags = boneFlags_t::BONE_NONE;
        animSpeed = 0;

        f = torsoAnim;

        BG_SaberStartTransAnim(self->s.number, self->client->ps.fd.saberAnimLevel, self->client->ps.weapon, f, &animSpeedScale, self->client->ps.brokenLimbs);

        animSpeed = 50.0f / (*bgAllAnims[self->localAnimIndex].anims)[f].frameLerp;
        lAnimSpeedScale = (animSpeed *= animSpeedScale);

        if ((*bgAllAnims[self->localAnimIndex].anims)[f].loopFrames != -1) {
            aFlags = boneFlags_t::BONE_ANIM_OVERRIDE_LOOP;
        }
        else {
            aFlags = boneFlags_t::BONE_ANIM_OVERRIDE_FREEZE;
        }

        // the blend the cgame gives the same change (BG_AnimBlendTime), so that the saber is traced on the model the players see
        torsoBlendTime = BG_AnimBlendTime(self->client->torsoAnimExecute, torsoAnim);
        if (torsoBlendTime) {
            aFlags |= boneFlags_t::BONE_ANIM_BLEND;
        }

        if (animSpeed < 0) { // backwards: from its last frame down to its first, Ghoul2 stopping one frame above the end frame given
            lastFrame = (*bgAllAnims[self->localAnimIndex].anims)[f].firstFrame - 1;
            firstFrame = (*bgAllAnims[self->localAnimIndex].anims)[f].firstFrame + (*bgAllAnims[self->localAnimIndex].anims)[f].numFrames - 1;
        }
        else {
            firstFrame = (*bgAllAnims[self->localAnimIndex].anims)[f].firstFrame;
            lastFrame = (*bgAllAnims[self->localAnimIndex].anims)[f].firstFrame + (*bgAllAnims[self->localAnimIndex].anims)[f].numFrames;
        }

        trap->G2API_SetBoneAnim(self->ghoul2, 0, "lower_lumbar", firstFrame, lastFrame, aFlags, lAnimSpeedScale, level.time,
                                /*firstFrame why was it this before?*/ -1, torsoBlendTime);

        self->client->torsoAnimExecute = torsoAnim;
        self->client->torsoLastFlip = self->client->ps.torsoFlip;

        setTorso = true;
    }

    if (setTorso && self->localAnimIndex <= 1) { // only set the motion bone for humanoids.
        trap->G2API_SetBoneAnim(self->ghoul2, 0, "Motion", firstFrame, lastFrame, aFlags, lAnimSpeedScale, level.time, -1, torsoBlendTime);
    }

#if 0 // disabled for now
	if (self->client->ps.brokenLimbs != self->client->brokenLimbs ||
		setTorso)
	{
		if (self->localAnimIndex <= 1 && self->client->ps.brokenLimbs &&
			(self->client->ps.brokenLimbs & Bit( brokenLimb_t::BROKENLIMB_LARM )))
		{ //broken left arm
			const char *brokenBone = "lhumerus";
			animation_t *armAnim;
			int armFirstFrame;
			int armLastFrame;
			int armFlags = 0;
			float armAnimSpeed;

			armAnim = &(*bgAllAnims[self->localAnimIndex].anims)[ animNumber_t::BOTH_DEAD21 ];
			self->client->brokenLimbs = self->client->ps.brokenLimbs;

			armFirstFrame = armAnim->firstFrame;
			armLastFrame = armAnim->firstFrame+armAnim->numFrames;
			armAnimSpeed = 50.0f / armAnim->frameLerp;
			armFlags = (boneFlags_t::BONE_ANIM_OVERRIDE_LOOP|boneFlags_t::BONE_ANIM_BLEND);

			trap->G2API_SetBoneAnim(self->ghoul2, 0, brokenBone, armFirstFrame, armLastFrame, armFlags, armAnimSpeed, level.time, -1, 150);
		}
		else if (self->localAnimIndex <= 1 && self->client->ps.brokenLimbs &&
			(self->client->ps.brokenLimbs & Bit( brokenLimb_t::BROKENLIMB_RARM )))
		{ //broken right arm
			const char *brokenBone = "rhumerus";
			const char *supportBone = "lhumerus";

			self->client->brokenLimbs = self->client->ps.brokenLimbs;

			//Only put the arm in a broken pose if the anim is such that we
			//want to allow it.
			if ((//self->client->ps.weapon == weapon_t::WP_MELEE ||
				self->client->ps.weapon != weapon_t::WP_SABER ||
				BG_SaberStanceAnim(self->client->ps.torsoAnim) ||
				PM_RunningAnim(self->client->ps.torsoAnim)) &&
				(!self->client->saber[1].model[0] || self->client->ps.weapon != weapon_t::WP_SABER))
			{
				int armFirstFrame;
				int armLastFrame;
				int armFlags = 0;
				float armAnimSpeed;
				animation_t *armAnim;

				if (self->client->ps.weapon == weapon_t::WP_MELEE ||
					self->client->ps.weapon == weapon_t::WP_SABER ||
					self->client->ps.weapon == weapon_t::WP_BRYAR_PISTOL)
				{ //don't affect this arm if holding a gun, just make the other arm support it
					armAnim = &(*bgAllAnims[self->localAnimIndex].anims)[ animNumber_t::BOTH_ATTACK2 ];

					//armFirstFrame = armAnim->firstFrame;
					armFirstFrame = armAnim->firstFrame+armAnim->numFrames;
					armLastFrame = armAnim->firstFrame+armAnim->numFrames;
					armAnimSpeed = 50.0f / armAnim->frameLerp;
					armFlags = (boneFlags_t::BONE_ANIM_OVERRIDE_LOOP|boneFlags_t::BONE_ANIM_BLEND);

					trap->G2API_SetBoneAnim(self->ghoul2, 0, brokenBone, armFirstFrame, armLastFrame, armFlags, armAnimSpeed, level.time, -1, 150);
				}
				else
				{ //we want to keep the broken bone updated for some cases
					trap->G2API_SetBoneAnim(self->ghoul2, 0, brokenBone, firstFrame, lastFrame, aFlags, lAnimSpeedScale, level.time, -1, 150);
				}

				if (self->client->ps.torsoAnim != animNumber_t::BOTH_MELEE1 &&
					self->client->ps.torsoAnim != animNumber_t::BOTH_MELEE2 &&
					(self->client->ps.torsoAnim == animNumber_t::TORSO_WEAPONREADY2 || self->client->ps.torsoAnim == animNumber_t::BOTH_ATTACK2 || self->client->ps.weapon < weapon_t::WP_BRYAR_PISTOL))
				{
					//Now set the left arm to "support" the right one
					armAnim = &(*bgAllAnims[self->localAnimIndex].anims)[ animNumber_t::BOTH_STAND2 ];
					armFirstFrame = armAnim->firstFrame;
					armLastFrame = armAnim->firstFrame+armAnim->numFrames;
					armAnimSpeed = 50.0f / armAnim->frameLerp;
					armFlags = (boneFlags_t::BONE_ANIM_OVERRIDE_LOOP|boneFlags_t::BONE_ANIM_BLEND);

					trap->G2API_SetBoneAnim(self->ghoul2, 0, supportBone, armFirstFrame, armLastFrame, armFlags, armAnimSpeed, level.time, -1, 150);
				}
				else
				{ //we want to keep the support bone updated for some cases
					trap->G2API_SetBoneAnim(self->ghoul2, 0, supportBone, firstFrame, lastFrame, aFlags, lAnimSpeedScale, level.time, -1, 150);
				}
			}
			else
			{ //otherwise, keep it set to the same as the torso
				trap->G2API_SetBoneAnim(self->ghoul2, 0, brokenBone, firstFrame, lastFrame, aFlags, lAnimSpeedScale, level.time, -1, 150);
				trap->G2API_SetBoneAnim(self->ghoul2, 0, supportBone, firstFrame, lastFrame, aFlags, lAnimSpeedScale, level.time, -1, 150);
			}
		}
		else if (self->client->brokenLimbs)
		{ //remove the bone now so it can be set again
			char *brokenBone = nullptr;
			int broken = 0;

			//Warning: Don't remove bones that you've added as bolts unless you want to invalidate your bolt index
			//(well, in theory, I haven't actually run into the problem)
			if (self->client->brokenLimbs & Bit( brokenLimb_t::BROKENLIMB_LARM ))
			{
				brokenBone = "lhumerus";
				broken |= Bit( brokenLimb_t::BROKENLIMB_LARM );
			}
			else if (self->client->brokenLimbs & Bit( brokenLimb_t::BROKENLIMB_RARM ))
			{ //can only have one arm broken at once.
				brokenBone = "rhumerus";
				broken |= Bit( brokenLimb_t::BROKENLIMB_RARM );

				//want to remove the support bone too then
				trap->G2API_SetBoneAnim(self->ghoul2, 0, "lhumerus", 0, 1, 0, 0, level.time, -1, 0);
				trap->G2API_RemoveBone(self->ghoul2, "lhumerus", 0);
			}

			assert(brokenBone);

			//Set the flags and stuff to 0, so that the remove will succeed
			trap->G2API_SetBoneAnim(self->ghoul2, 0, brokenBone, 0, 1, 0, 0, level.time, -1, 0);

			//Now remove it
			trap->G2API_RemoveBone(self->ghoul2, brokenBone, 0);
			self->client->brokenLimbs &= ~broken;
		}
	}
#endif
}

/*
===========
ClientSpawn

Called every time a client is placed fresh in the world:
after the first ClientBegin, and after each respawn
Initializes all non-persistant parts of playerState
============
*/
extern bool WP_HasForcePowers(const playerState_t* ps);
void ClientSpawn(gentity_t* ent)
{
    int i = 0, index = 0, saveSaberNum = ENTITYNUM_NONE, wDisable = 0, savedSiegeIndex = 0, maxHealth = 100;
    vec3_t spawn_origin, spawn_angles;
    gentity_t *spawnPoint = nullptr, *tent = nullptr;
    gclient_t* client = nullptr;
    clientPersistant_t saved;
    clientSession_t savedSess;
    forcedata_t savedForce;
    saberInfo_t saberSaved[MAX_SABERS];
    EnumArray<int, persEnum_t, MAX_PERSISTANT> persistant{};
    entityFlags_t flags;
    voteFlags_t gameFlags;
    int savedPing, accuracy_hits, accuracy_shots, eventSequence;
    void* g2WeaponPtrs[MAX_SABERS];
    char userinfo[MAX_INFO_STRING] = {0}, *saber = nullptr;
    char key[16];
    const char* value = nullptr;
    bool changedSaber = false, inSiegeWithClass = false;

    index = ent - g_entities;
    client = ent->client;

    // first we want the userinfo so we can see if we should update this client's saber -rww
    trap->GetUserinfo(index, userinfo, sizeof(userinfo));

    for (i = 0; i < MAX_SABERS; i++) {
        saber = (i & 1) ? ent->client->pers.saber2 : ent->client->pers.saber1;
        value = Info_ValueForKey(userinfo, Q_Format("saber{}", i + 1).c_str());
        if (saber && value &&
            (Q_stricmp(value, saber) || !saber[0] || !ent->client->saber[0].model[0])) { // doesn't match up (or our saber is BS), we want to try setting it
            if (G_SetSaber(ent, i, value, false))
                changedSaber = true;

            // Well, we still want to say they changed then (it means this is siege and we have some overrides)
            else if (!saber[0] || !ent->client->saber[0].model[0])
                changedSaber = true;
        }
    }

    if (changedSaber) { // make sure our new info is sent out to all the other clients, and give us a valid stance
        if (!ClientUserinfoChanged(ent->s.number))
            return;

        // make sure the saber models are updated
        G_SaberModelSetup(ent);

        for (i = 0; i < MAX_SABERS; i++) {
            saber = (i & 1) ? ent->client->pers.saber2 : ent->client->pers.saber1;
            Q_FormatTo(key, "saber{}", i + 1);
            value = Info_ValueForKey(userinfo, key);
            if (Q_stricmp(value, saber)) { // they don't match up, force the user info
                Info_SetValueForKey(userinfo, key, saber);
                trap->SetUserinfo(ent->s.number, userinfo);
            }
        }

        if (ent->client->saber[0].model[0] && ent->client->saber[1].model[0]) { // dual
            ent->client->ps.fd.saberAnimLevelBase = ent->client->ps.fd.saberAnimLevel = ent->client->ps.fd.saberDrawAnimLevel = saber_styles_t::SS_DUAL;
        }
        else if (Any(ent->client->saber[0].saberFlags & saberFlags_t::SFL_TWO_HANDED)) { // staff
            ent->client->ps.fd.saberAnimLevel = ent->client->ps.fd.saberDrawAnimLevel = saber_styles_t::SS_STAFF;
        }
        else {
            ent->client->sess.saberLevel = std::clamp(ent->client->sess.saberLevel, saber_styles_t::SS_FAST, saber_styles_t::SS_STRONG);
            ent->client->ps.fd.saberAnimLevelBase = ent->client->ps.fd.saberAnimLevel = ent->client->ps.fd.saberDrawAnimLevel = ent->client->sess.saberLevel;

            // limit our saber style to our force points allocated to saber offense
            if (level.gametype != gametype_t::GT_SIEGE &&
                ent->client->ps.fd.saberAnimLevel > BG_MaxSaberStyle(ent->client->ps.fd.forcePowerLevel[forcePowers_t::FP_SABER_OFFENSE]))
                ent->client->ps.fd.saberAnimLevelBase = ent->client->ps.fd.saberAnimLevel = ent->client->ps.fd.saberDrawAnimLevel =
                    ent->client->sess.saberLevel = BG_MaxSaberStyle(ent->client->ps.fd.forcePowerLevel[forcePowers_t::FP_SABER_OFFENSE]);
        }
        if (level.gametype != gametype_t::GT_SIEGE) { // let's just make sure the styles we chose are cool
            if (!WP_SaberStyleValidForSaber(&ent->client->saber[0], &ent->client->saber[1], ent->client->ps.saberHolstered,
                                            ent->client->ps.fd.saberAnimLevel)) {
                WP_UseFirstValidSaberStyle(&ent->client->saber[0], &ent->client->saber[1], ent->client->ps.saberHolstered, &ent->client->ps.fd.saberAnimLevel);
                ent->client->ps.fd.saberAnimLevelBase = ent->client->saberCycleQueue = ent->client->ps.fd.saberAnimLevel;
            }
        }
    }

    if (client->ps.fd.forceDoInit) { // force a reread of force powers
        WP_InitForcePowers(ent);
        client->ps.fd.forceDoInit = 0;
    }

    if (ent->client->ps.fd.saberAnimLevel != saber_styles_t::SS_STAFF && ent->client->ps.fd.saberAnimLevel != saber_styles_t::SS_DUAL &&
        ent->client->ps.fd.saberAnimLevel == ent->client->ps.fd.saberDrawAnimLevel && ent->client->ps.fd.saberAnimLevel == ent->client->sess.saberLevel) {
        ent->client->sess.saberLevel = std::clamp(ent->client->sess.saberLevel, saber_styles_t::SS_FAST, saber_styles_t::SS_STRONG);
        ent->client->ps.fd.saberAnimLevel = ent->client->ps.fd.saberDrawAnimLevel = ent->client->sess.saberLevel;

        // limit our saber style to our force points allocated to saber offense
        if (level.gametype != gametype_t::GT_SIEGE &&
            ent->client->ps.fd.saberAnimLevel > BG_MaxSaberStyle(ent->client->ps.fd.forcePowerLevel[forcePowers_t::FP_SABER_OFFENSE]))
            ent->client->ps.fd.saberAnimLevel = ent->client->ps.fd.saberDrawAnimLevel = ent->client->sess.saberLevel =
                BG_MaxSaberStyle(ent->client->ps.fd.forcePowerLevel[forcePowers_t::FP_SABER_OFFENSE]);
    }

    // find a spawn point
    // do it before setting health back up, so farthest
    // ranging doesn't count this client
    if (client->sess.sessionTeam == team_t::TEAM_SPECTATOR) {
        spawnPoint = SelectSpectatorSpawnPoint(spawn_origin, spawn_angles);
    }
    else if (level.gametype == gametype_t::GT_CTF || level.gametype == gametype_t::GT_CTY) {
        // all base oriented team games use the CTF spawn points
        spawnPoint =
            SelectCTFSpawnPoint(client->sess.sessionTeam, client->pers.teamState.state, spawn_origin, spawn_angles, Any(ent->r.svFlags & svFlags_t::SVF_BOT));
    }
    else if (level.gametype == gametype_t::GT_SIEGE) {
        spawnPoint = SelectSiegeSpawnPoint(client->siegeClass, client->sess.sessionTeam, client->pers.teamState.state, spawn_origin, spawn_angles,
                                           Any(ent->r.svFlags & svFlags_t::SVF_BOT));
    }
    else {
        if (level.gametype == gametype_t::GT_POWERDUEL) {
            spawnPoint = SelectDuelSpawnPoint(client->sess.duelTeam, client->ps.origin, spawn_origin, spawn_angles, Any(ent->r.svFlags & svFlags_t::SVF_BOT));
        }
        else if (level.gametype == gametype_t::GT_DUEL) { // duel
            spawnPoint =
                SelectDuelSpawnPoint(duelTeam_t::DUELTEAM_SINGLE, client->ps.origin, spawn_origin, spawn_angles, Any(ent->r.svFlags & svFlags_t::SVF_BOT));
        }
        else {
            // the first spawn should be at a good looking spot
            if (!client->pers.initialSpawn && client->pers.localClient) {
                client->pers.initialSpawn = true;
                spawnPoint = SelectInitialSpawnPoint(spawn_origin, spawn_angles, client->sess.sessionTeam, Any(ent->r.svFlags & svFlags_t::SVF_BOT));
            }
            else {
                // don't spawn near existing origin if possible
                spawnPoint =
                    SelectSpawnPoint(client->ps.origin, spawn_origin, spawn_angles, client->sess.sessionTeam, Any(ent->r.svFlags & svFlags_t::SVF_BOT));
            }
        }
    }
    client->pers.teamState.state = playerTeamStateState_t::TEAM_ACTIVE;

    // toggle the teleport bit so the client knows to not lerp
    // and never clear the voted flag
    flags = ent->client->ps.eFlags & (entityFlags_t::EF_TELEPORT_BIT);
    flags ^= entityFlags_t::EF_TELEPORT_BIT;
    gameFlags = ent->client->mGameFlags & (voteFlags_t::PSG_VOTED | voteFlags_t::PSG_TEAMVOTED);

    // clear everything but the persistant data

    saved = client->pers;
    savedSess = client->sess;
    savedPing = client->ps.ping;
    //	savedAreaBits = client->areabits;
    accuracy_hits = client->accuracy_hits;
    accuracy_shots = client->accuracy_shots;
    persistant = client->ps.persistant;

    eventSequence = client->ps.eventSequence;

    savedForce = client->ps.fd;

    saveSaberNum = client->ps.saberEntityNum;

    savedSiegeIndex = client->siegeClass;

    for (i = 0; i < MAX_SABERS; i++) {
        saberSaved[i] = client->saber[i];
        g2WeaponPtrs[i] = client->weaponGhoul2[i];
    }

    for (i = 0; i < std::to_underlying(hitLocation_t::HL_MAX); i++)
        ent->locationDamage[i] = 0;

    memset(client, 0, sizeof(*client)); // bk FIXME: Com_Memset?
    client->bodyGrabIndex = ENTITYNUM_NONE;

    // Get the skin RGB based on his userinfo
    client->ps.customRGBA[0] = (value = Info_ValueForKey(userinfo, "char_color_red")) ? Com_Clampi(0, 255, atoi(value)) : 255;
    client->ps.customRGBA[1] = (value = Info_ValueForKey(userinfo, "char_color_green")) ? Com_Clampi(0, 255, atoi(value)) : 255;
    client->ps.customRGBA[2] = (value = Info_ValueForKey(userinfo, "char_color_blue")) ? Com_Clampi(0, 255, atoi(value)) : 255;

    // Prevent skins being too dark
    if (g_charRestrictRGB.integer && ((client->ps.customRGBA[0] + client->ps.customRGBA[1] + client->ps.customRGBA[2]) < 100))
        client->ps.customRGBA[0] = client->ps.customRGBA[1] = client->ps.customRGBA[2] = 255;

    client->ps.customRGBA[3] = 255;

    if (level.gametype >= gametype_t::GT_TEAM && level.gametype != gametype_t::GT_SIEGE && !g_jediVmerc.integer) {
        char skin[MAX_QPATH] = {0}, model[MAX_QPATH] = {0};
        vec3_t colorOverride = {0.0f};

        VectorClear(colorOverride);
        Q_strncpyz(model, Info_ValueForKey(userinfo, "model"), sizeof(model));

        BG_ValidateSkinForTeam(model, skin, savedSess.sessionTeam, colorOverride);
        if (colorOverride[0] != 0.0f || colorOverride[1] != 0.0f || colorOverride[2] != 0.0f)
            VectorScaleM(colorOverride, 255.0f, client->ps.customRGBA);
    }

    client->siegeClass = savedSiegeIndex;

    for (i = 0; i < MAX_SABERS; i++) {
        client->saber[i] = saberSaved[i];
        client->weaponGhoul2[i] = g2WeaponPtrs[i];
    }

    // or the saber ent num
    client->ps.saberEntityNum = saveSaberNum;
    client->saberStoredIndex = saveSaberNum;

    client->ps.fd = savedForce;

    client->ps.duelIndex = ENTITYNUM_NONE;

    // spawn with 100
    client->ps.jetpackFuel = 100;
    client->ps.cloakFuel = 100;

    client->pers = saved;
    client->sess = savedSess;
    client->ps.ping = savedPing;
    //	client->areabits = savedAreaBits;
    client->accuracy_hits = accuracy_hits;
    client->accuracy_shots = accuracy_shots;
    client->lastkilled_client = -1;

    client->ps.persistant = persistant;

    client->ps.eventSequence = eventSequence;
    // increment the spawncount so the client will detect the respawn
    client->ps.persistant[persEnum_t::PERS_SPAWN_COUNT]++;
    PS_SetTeam(client->ps, client->sess.sessionTeam);

    client->airOutTime = level.time + 12000;

    // set max health
    if (level.gametype == gametype_t::GT_SIEGE && client->siegeClass != -1) {
        siegeClass_t* scl = &bgSiegeClasses[client->siegeClass];
        maxHealth = 100;

        if (scl->maxhealth) {
            maxHealth = scl->maxhealth;
        }
    }
    else {
        maxHealth = Com_Clampi(1, 100, atoi(Info_ValueForKey(userinfo, "handicap")));
    }
    client->pers.maxHealth = maxHealth; // atoi( Info_ValueForKey( userinfo, "handicap" ) );
    if (client->pers.maxHealth < 1 || client->pers.maxHealth > maxHealth) {
        client->pers.maxHealth = 100;
    }
    // clear entity values
    client->ps.stats[statIndex_t::STAT_MAX_HEALTH] = client->pers.maxHealth;
    client->ps.eFlags = flags;
    client->mGameFlags = gameFlags;

    client->ps.groundEntityNum = ent->s.groundEntityNum = ENTITYNUM_NONE;
    ent->client = &level.clients[index];
    ent->playerState = &ent->client->ps;
    ent->takedamage = true;
    ent->inuse = true;
    ent->classname = "player";
    ent->r.contents = contentsFlags_t::CONTENTS_BODY;
    ent->clipmask = MASK_PLAYERSOLID;
    ent->die = player_die;
    ent->waterlevel = 0;
    ent->watertype = contentsFlags_t::CONTENTS_NONE;
    ent->flags = gentityFlags_t::FL_NONE;

    VectorCopy(playerMins, ent->r.mins);
    VectorCopy(playerMaxs, ent->r.maxs);
    client->ps.crouchheight = CROUCH_MAXS_2;
    client->ps.standheight = DEFAULT_MAXS_2;

    client->ps.clientNum = index;
    // give default weapons
    client->ps.stats[statIndex_t::STAT_WEAPONS] = Bit(weapon_t::WP_NONE);

    if (level.gametype == gametype_t::GT_DUEL || level.gametype == gametype_t::GT_POWERDUEL) {
        wDisable = g_duelWeaponDisable.integer;
    }
    else {
        wDisable = g_weaponDisable.integer;
    }

    if (level.gametype != gametype_t::GT_HOLOCRON && level.gametype != gametype_t::GT_JEDIMASTER && !HasSetSaberOnly() &&
        !AllForceDisabled(g_forcePowerDisable.integer) && g_jediVmerc.integer) {
        if (level.gametype >= gametype_t::GT_TEAM &&
            (client->sess.sessionTeam == team_t::TEAM_BLUE ||
             client->sess.sessionTeam == team_t::TEAM_RED)) { // In Team games, force one side to be merc and other to be jedi
            if (level.numPlayingClients > 0) {                // already someone in the game
                team_t forceTeam = team_t::TEAM_SPECTATOR;
                for (i = 0; i < level.maxclients; i++) {
                    if (level.clients[i].pers.connected == clientConnected_t::CON_DISCONNECTED) {
                        continue;
                    }
                    if (level.clients[i].sess.sessionTeam == team_t::TEAM_BLUE || level.clients[i].sess.sessionTeam == team_t::TEAM_RED) { // in-game
                        if (WP_HasForcePowers(&level.clients[i].ps)) { // this side is using force
                            forceTeam = level.clients[i].sess.sessionTeam;
                        }
                        else { // other team is using force
                            if (level.clients[i].sess.sessionTeam == team_t::TEAM_BLUE) {
                                forceTeam = team_t::TEAM_RED;
                            }
                            else {
                                forceTeam = team_t::TEAM_BLUE;
                            }
                        }
                        break;
                    }
                }
                if (WP_HasForcePowers(&client->ps) && client->sess.sessionTeam != forceTeam) { // using force but not on right team, switch him over
                    const char* teamName = TeamName(forceTeam);
                    // client->sess.sessionTeam = forceTeam;
                    SetTeam(ent, (char*)teamName);
                    return;
                }
            }
        }

        if (WP_HasForcePowers(&client->ps)) {
            client->ps.trueNonJedi = false;
            client->ps.trueJedi = true;
            // make sure they only use the saber
            client->ps.weapon = weapon_t::WP_SABER;
            client->ps.stats[statIndex_t::STAT_WEAPONS] = Bit(weapon_t::WP_SABER);
        }
        else { // no force powers set
            client->ps.trueNonJedi = true;
            client->ps.trueJedi = false;
            if (!wDisable || !(wDisable & Bit(weapon_t::WP_BRYAR_PISTOL))) {
                client->ps.stats[statIndex_t::STAT_WEAPONS] |= Bit(weapon_t::WP_BRYAR_PISTOL);
            }
            if (!wDisable || !(wDisable & Bit(weapon_t::WP_BLASTER))) {
                client->ps.stats[statIndex_t::STAT_WEAPONS] |= Bit(weapon_t::WP_BLASTER);
            }
            if (!wDisable || !(wDisable & Bit(weapon_t::WP_BOWCASTER))) {
                client->ps.stats[statIndex_t::STAT_WEAPONS] |= Bit(weapon_t::WP_BOWCASTER);
            }
            client->ps.stats[statIndex_t::STAT_WEAPONS] &= ~Bit(weapon_t::WP_SABER);
            client->ps.stats[statIndex_t::STAT_WEAPONS] |= Bit(weapon_t::WP_MELEE);
            client->ps.ammo[ammo_t::AMMO_POWERCELL] = ammoData[ammo_t::AMMO_POWERCELL].max;
            client->ps.weapon = weapon_t::WP_BRYAR_PISTOL;
        }
    }
    else { // jediVmerc is incompatible with this gametype, turn it off!
        trap->Cvar_Set("g_jediVmerc", "0");
        trap->Cvar_Update(&g_jediVmerc);
        if (level.gametype == gametype_t::GT_HOLOCRON) {
            // always get free saber level 1 in holocron
            client->ps.stats[statIndex_t::STAT_WEAPONS] |= Bit(weapon_t::WP_SABER); // these are precached in g_items, ClearRegisteredItems()
        }
        else {
            if (client->ps.fd.forcePowerLevel[forcePowers_t::FP_SABER_OFFENSE] != forcePowerLevels_t::FORCE_LEVEL_0) {
                client->ps.stats[statIndex_t::STAT_WEAPONS] |= Bit(weapon_t::WP_SABER); // these are precached in g_items, ClearRegisteredItems()
            }
            else { // if you don't have saber attack rank then you don't get a saber
                client->ps.stats[statIndex_t::STAT_WEAPONS] |= Bit(weapon_t::WP_MELEE);
            }
        }

        if (level.gametype != gametype_t::GT_SIEGE) {
            if (!wDisable || !(wDisable & Bit(weapon_t::WP_BRYAR_PISTOL))) {
                client->ps.stats[statIndex_t::STAT_WEAPONS] |= Bit(weapon_t::WP_BRYAR_PISTOL);
            }
            else if (level.gametype == gametype_t::GT_JEDIMASTER) {
                client->ps.stats[statIndex_t::STAT_WEAPONS] |= Bit(weapon_t::WP_BRYAR_PISTOL);
            }
        }

        if (level.gametype == gametype_t::GT_JEDIMASTER) {
            client->ps.stats[statIndex_t::STAT_WEAPONS] &= ~Bit(weapon_t::WP_SABER);
            client->ps.stats[statIndex_t::STAT_WEAPONS] |= Bit(weapon_t::WP_MELEE);
        }

        if (client->ps.stats[statIndex_t::STAT_WEAPONS] & Bit(weapon_t::WP_SABER)) {
            client->ps.weapon = weapon_t::WP_SABER;
        }
        else if (client->ps.stats[statIndex_t::STAT_WEAPONS] & Bit(weapon_t::WP_BRYAR_PISTOL)) {
            client->ps.weapon = weapon_t::WP_BRYAR_PISTOL;
        }
        else {
            client->ps.weapon = weapon_t::WP_MELEE;
        }
    }

    /*
    client->ps.stats[statIndex_t::STAT_HOLDABLE_ITEMS] |= Bit( holdable_t::HI_BINOCULARS );
    client->ps.stats[statIndex_t::STAT_HOLDABLE_ITEM] = BG_GetItemIndexByTag( holdable_t::HI_BINOCULARS );
    */

    if (level.gametype == gametype_t::GT_SIEGE && client->siegeClass != -1 &&
        client->sess.sessionTeam != team_t::TEAM_SPECTATOR) { // well then, we will use a custom weaponset for our class
        weapon_t m = weapon_t::WP_NONE;

        client->ps.stats[statIndex_t::STAT_WEAPONS] = bgSiegeClasses[client->siegeClass].weapons;

        if (client->ps.stats[statIndex_t::STAT_WEAPONS] & Bit(weapon_t::WP_SABER)) {
            client->ps.weapon = weapon_t::WP_SABER;
        }
        else if (client->ps.stats[statIndex_t::STAT_WEAPONS] & Bit(weapon_t::WP_BRYAR_PISTOL)) {
            client->ps.weapon = weapon_t::WP_BRYAR_PISTOL;
        }
        else {
            client->ps.weapon = weapon_t::WP_MELEE;
        }
        inSiegeWithClass = true;

        while (m < weapon_t::WP_NUM_WEAPONS) {
            if (client->ps.stats[statIndex_t::STAT_WEAPONS] & Bit(m)) {
                if (client->ps.weapon != weapon_t::WP_SABER) { // try to find the highest ranking weapon we have
                    if (m > client->ps.weapon) {
                        client->ps.weapon = m;
                    }
                }

                if (m >= weapon_t::WP_BRYAR_PISTOL) {                                                  // Max his ammo out for all the weapons he has.
                    if (level.gametype == gametype_t::GT_SIEGE && m == weapon_t::WP_ROCKET_LAUNCHER) { // don't give full ammo!
                        // FIXME: extern this and check it when getting ammo from supplier, pickups or ammo stations!
                        if (client->siegeClass != -1 && (bgSiegeClasses[client->siegeClass].classflags & Bit(siegeClassFlags_t::CFL_SINGLE_ROCKET))) {
                            client->ps.ammo[weaponData[m].ammoIndex] = 1;
                        }
                        else {
                            client->ps.ammo[weaponData[m].ammoIndex] = 10;
                        }
                    }
                    else {
                        if (level.gametype == gametype_t::GT_SIEGE && client->siegeClass != -1 &&
                            (bgSiegeClasses[client->siegeClass].classflags & Bit(siegeClassFlags_t::CFL_EXTRA_AMMO))) { // double ammo
                            client->ps.ammo[weaponData[m].ammoIndex] = ammoData[weaponData[m].ammoIndex].max * 2;
                            client->ps.eFlags |= entityFlags_t::EF_DOUBLE_AMMO;
                        }
                        else {
                            client->ps.ammo[weaponData[m].ammoIndex] = ammoData[weaponData[m].ammoIndex].max;
                        }
                    }
                }
            }
            m++;
        }
    }

    if (level.gametype == gametype_t::GT_SIEGE && client->siegeClass != -1 &&
        client->sess.sessionTeam != team_t::TEAM_SPECTATOR) { // use class-specified inventory
        client->ps.stats[statIndex_t::STAT_HOLDABLE_ITEMS] = bgSiegeClasses[client->siegeClass].invenItems;
        client->ps.stats[statIndex_t::STAT_HOLDABLE_ITEM] = 0;
    }
    else {
        client->ps.stats[statIndex_t::STAT_HOLDABLE_ITEMS] = 0;
        client->ps.stats[statIndex_t::STAT_HOLDABLE_ITEM] = 0;
    }

    if (level.gametype == gametype_t::GT_SIEGE && client->siegeClass != -1 && bgSiegeClasses[client->siegeClass].powerups &&
        client->sess.sessionTeam != team_t::TEAM_SPECTATOR) { // this class has some start powerups
        for (powerup_t p = powerup_t::PW_NONE; p < powerup_t::PW_NUM_POWERUPS; p++) {
            if (bgSiegeClasses[client->siegeClass].powerups & Bit(p)) {
                client->ps.powerups[p] = Q3_INFINITE;
            }
        }
    }

    if (client->sess.sessionTeam == team_t::TEAM_SPECTATOR) {
        client->ps.stats[statIndex_t::STAT_WEAPONS] = 0;
        client->ps.stats[statIndex_t::STAT_HOLDABLE_ITEMS] = 0;
        client->ps.stats[statIndex_t::STAT_HOLDABLE_ITEM] = 0;
    }

    // nmckenzie: DESERT_SIEGE... or well, siege generally.  This was over-writing the max value, which was NOT good for siege.
    if (inSiegeWithClass == false) {
        client->ps.ammo[ammo_t::AMMO_BLASTER] = 100; // ammoData[ammo_t::AMMO_BLASTER].max; //100 seems fair.
    }
    //	client->ps.ammo[ammo_t::AMMO_POWERCELL] = ammoData[ammo_t::AMMO_POWERCELL].max;
    //	client->ps.ammo[ammo_t::AMMO_FORCE] = ammoData[ammo_t::AMMO_FORCE].max;
    //	client->ps.ammo[ammo_t::AMMO_METAL_BOLTS] = ammoData[ammo_t::AMMO_METAL_BOLTS].max;
    //	client->ps.ammo[ammo_t::AMMO_ROCKETS] = ammoData[ammo_t::AMMO_ROCKETS].max;
    /*
        client->ps.stats[statIndex_t::STAT_WEAPONS] = Bit( weapon_t::WP_BRYAR_PISTOL );
        if ( level.gametype == gametype_t::GT_TEAM ) {
            client->ps.ammo[weapon_t::WP_BRYAR_PISTOL] = 50;
        } else {
            client->ps.ammo[weapon_t::WP_BRYAR_PISTOL] = 100;
        }
    */
    client->ps.rocketLockIndex = ENTITYNUM_NONE;
    client->ps.rocketLockTime = 0;

    // rww - Set here to initialize the circling seeker drone to off.
    // A quick note about this so I don't forget how it works again:
    // ps.genericEnemyIndex is kept in sync between the server and client.
    // When it gets set then an entitystate value of the same name gets
    // set along with an entitystate flag in the shared bg code. Which
    // is why a value needs to be both on the player state and entity state.
    //(it doesn't seem to just carry over the entitystate value automatically
    // because entity state value is derived from player state data or some
    // such)
    client->ps.genericEnemyIndex = -1;

    client->ps.isJediMaster = false;

    if (client->ps.fallingToDeath) {
        client->ps.fallingToDeath = 0;
        client->noCorpse = true;
    }

    // Do per-spawn force power initialization
    WP_SpawnInitForcePowers(ent);

    // health will count down towards max_health
    if (level.gametype == gametype_t::GT_SIEGE && client->siegeClass != -1 &&
        bgSiegeClasses[client->siegeClass].starthealth) { // class specifies a start health, so use it
        ent->health = client->ps.stats[statIndex_t::STAT_HEALTH] = bgSiegeClasses[client->siegeClass].starthealth;
    }
    else if (level.gametype == gametype_t::GT_DUEL || level.gametype == gametype_t::GT_POWERDUEL) { // only start with 100 health in Duel
        if (level.gametype == gametype_t::GT_POWERDUEL && client->sess.duelTeam == duelTeam_t::DUELTEAM_LONE) {
            if (duel_fraglimit.integer) {

                ent->health = client->ps.stats[statIndex_t::STAT_HEALTH] = client->ps.stats[statIndex_t::STAT_MAX_HEALTH] =
                    g_powerDuelStartHealth.integer -
                    ((g_powerDuelStartHealth.integer - g_powerDuelEndHealth.integer) * (float)client->sess.wins / (float)duel_fraglimit.integer);
            }
            else {
                ent->health = client->ps.stats[statIndex_t::STAT_HEALTH] = client->ps.stats[statIndex_t::STAT_MAX_HEALTH] = 150;
            }
        }
        else {
            ent->health = client->ps.stats[statIndex_t::STAT_HEALTH] = client->ps.stats[statIndex_t::STAT_MAX_HEALTH] = 100;
        }
    }
    else if (client->ps.stats[statIndex_t::STAT_MAX_HEALTH] <= 100) {
        ent->health = client->ps.stats[statIndex_t::STAT_HEALTH] = client->ps.stats[statIndex_t::STAT_MAX_HEALTH] * 1.25;
    }
    else if (client->ps.stats[statIndex_t::STAT_MAX_HEALTH] < 125) {
        ent->health = client->ps.stats[statIndex_t::STAT_HEALTH] = 125;
    }
    else {
        ent->health = client->ps.stats[statIndex_t::STAT_HEALTH] = client->ps.stats[statIndex_t::STAT_MAX_HEALTH];
    }

    // Start with a small amount of armor as well.
    if (level.gametype == gametype_t::GT_SIEGE &&
		client->siegeClass != -1 /*&&
		bgSiegeClasses[client->siegeClass].startarmor*/)
	{ //class specifies a start armor amount, so use it
        client->ps.stats[statIndex_t::STAT_ARMOR] = bgSiegeClasses[client->siegeClass].startarmor;
    }
    else if (level.gametype == gametype_t::GT_DUEL || level.gametype == gametype_t::GT_POWERDUEL) { // no armor in duel
        client->ps.stats[statIndex_t::STAT_ARMOR] = 0;
    }
    else {
        client->ps.stats[statIndex_t::STAT_ARMOR] = client->ps.stats[statIndex_t::STAT_MAX_HEALTH] * 0.25;
    }

    G_SetOrigin(ent, spawn_origin);
    VectorCopy(spawn_origin, client->ps.origin);

    // the respawned flag will be cleared after the attack and jump keys come up
    client->ps.pm_flags |= pmoveFlags_t::PMF_RESPAWNED;

    trap->GetUsercmd(client - level.clients, &ent->client->pers.cmd);
    SetClientViewAngle(ent, spawn_angles);
    // don't allow full run speed for a bit
    client->ps.pm_flags |= pmoveFlags_t::PMF_TIME_KNOCKBACK;
    client->ps.pm_time = 100;

    client->respawnTime = level.time;
    client->inactivityTime = level.time + g_inactivity.integer * 1000;
    client->latched_buttons = buttonFlags_t::BUTTON_NONE;

    if (!level.intermissiontime) {
        if (ent->client->sess.sessionTeam != team_t::TEAM_SPECTATOR) {
            G_KillBox(ent);
            // force the base weapon up
            // client->ps.weapon = weapon_t::WP_BRYAR_PISTOL;
            // client->ps.weaponstate = FIRST_WEAPON;
            if (client->ps.weapon <= weapon_t::WP_NONE) {
                client->ps.weapon = weapon_t::WP_BRYAR_PISTOL;
            }

            client->ps.torsoTimer = client->ps.legsTimer = 0;

            if (client->ps.weapon == weapon_t::WP_SABER) {
                G_SetAnim(ent, nullptr, setAnimParts_t::SETANIM_BOTH, animNumber_t::BOTH_STAND1TO2,
                          setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD | setAnimFlags_t::SETANIM_FLAG_HOLDLESS, 0);
            }
            else {
                G_SetAnim(ent, nullptr, setAnimParts_t::SETANIM_TORSO, animNumber_t::TORSO_RAISEWEAP1,
                          setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD | setAnimFlags_t::SETANIM_FLAG_HOLDLESS, 0);
                client->ps.legsAnim = WeaponReadyAnim[client->ps.weapon];
            }
            client->ps.weaponstate = weaponstate_t::WEAPON_RAISING;
            client->ps.weaponTime = client->ps.torsoTimer;

            if (g_spawnInvulnerability.integer) {
                ent->client->ps.eFlags |= entityFlags_t::EF_INVULNERABLE;
                ent->client->invulnerableTimer = level.time + g_spawnInvulnerability.integer;
            }

            // fire the targets of the spawn point
            G_UseTargets(spawnPoint, ent);

            // positively link the client, even if the command times are weird
            VectorCopy(ent->client->ps.origin, ent->r.currentOrigin);

            tent = G_TempEntity(ent->client->ps.origin, entity_event_t::EV_PLAYER_TELEPORT_IN);
            tent->s.clientNum = ent->s.clientNum;

            trap->LinkEntity((sharedEntity_t*)ent);
        }
    }
    else {
        // move players to intermission
        MoveClientToIntermission(ent);
    }

    // set teams for NPCs to recognize
    if (level.gametype == gametype_t::GT_SIEGE) { // Imperial (team1) team is allied with "enemy" NPCs in this mode
        if (client->sess.sessionTeam == SIEGETEAM_TEAM1) {
            ES_SetNPCTeam(ent->s, client->playerTeam = npcteam_t::NPCTEAM_ENEMY);
            client->enemyTeam = npcteam_t::NPCTEAM_PLAYER;
        }
        else {
            ES_SetNPCTeam(ent->s, client->playerTeam = npcteam_t::NPCTEAM_PLAYER);
            client->enemyTeam = npcteam_t::NPCTEAM_ENEMY;
        }
    }
    else {
        ES_SetNPCTeam(ent->s, client->playerTeam = npcteam_t::NPCTEAM_PLAYER);
        client->enemyTeam = npcteam_t::NPCTEAM_ENEMY;
    }

    /*
    //scaling for the power duel opponent
    if (level.gametype == gametype_t::GT_POWERDUEL &&
        client->sess.duelTeam == duelTeam_t::DUELTEAM_LONE)
    {
        client->ps.iModelScale = 125;
        VectorSet(ent->modelScale, 1.25f, 1.25f, 1.25f);
    }
    */
    // Disabled. At least for now. Not sure if I'll want to do it or not eventually.

    // run a client frame to drop exactly to the floor,
    // initialize animations and other things
    client->ps.commandTime = level.time - 100;
    ent->client->pers.cmd.serverTime = level.time;
    ClientThink(ent - g_entities, nullptr);

    // run the presend to set anything else, follow spectators wait
    // until all clients have been reconnected after map_restart
    if (ent->client->sess.spectatorState != spectatorState_t::SPECTATOR_FOLLOW)
        ClientEndFrame(ent);

    // clear entity state values
    BG_PlayerStateToEntityState(&client->ps, &ent->s, true);

    // rww - make sure client has a valid icarus instance
    trap->ICARUS_FreeEnt((sharedEntity_t*)ent);
    trap->ICARUS_InitEnt((sharedEntity_t*)ent);
}

/*
===========
ClientDisconnect

Called when a player drops from the server.
Will not be called between levels.

This should NOT be called directly by any game logic,
call trap->DropClient(), which will call this and do
server system housekeeping.
============
*/
extern void G_LeaveVehicle(gentity_t* ent, bool ConCheck);

void G_ClearVote(gentity_t* ent)
{
    if (level.voteTime) {
        if (Any(ent->client->mGameFlags & voteFlags_t::PSG_VOTED)) {
            if (ent->client->pers.vote == 1) {
                level.voteYes--;
                trap->SetConfigstring(CS_VOTE_YES, Q_Format("{}", level.voteYes).c_str());
            }
            else if (ent->client->pers.vote == 2) {
                level.voteNo--;
                trap->SetConfigstring(CS_VOTE_NO, Q_Format("{}", level.voteNo).c_str());
            }
        }
        ent->client->mGameFlags &= ~(voteFlags_t::PSG_VOTED);
        ent->client->pers.vote = 0;
    }
}
void G_ClearTeamVote(gentity_t* ent, team_t team)
{
    int voteteam;

    if (team == team_t::TEAM_RED)
        voteteam = 0;
    else if (team == team_t::TEAM_BLUE)
        voteteam = 1;
    else
        return;

    if (level.teamVoteTime[voteteam]) {
        if (Any(ent->client->mGameFlags & voteFlags_t::PSG_TEAMVOTED)) {
            if (ent->client->pers.teamvote == 1) {
                level.teamVoteYes[voteteam]--;
                trap->SetConfigstring(CS_TEAMVOTE_YES, Q_Format("{}", level.teamVoteYes[voteteam]).c_str());
            }
            else if (ent->client->pers.teamvote == 2) {
                level.teamVoteNo[voteteam]--;
                trap->SetConfigstring(CS_TEAMVOTE_NO, Q_Format("{}", level.teamVoteNo[voteteam]).c_str());
            }
        }
        ent->client->mGameFlags &= ~(voteFlags_t::PSG_TEAMVOTED);
        ent->client->pers.teamvote = 0;
    }
}

void ClientDisconnect(int clientNum)
{
    gentity_t* ent;
    gentity_t* tent;
    int i;

    // cleanup if we are kicking a bot that
    // hasn't spawned yet
    G_RemoveQueuedBotBegin(clientNum);

    ent = g_entities + clientNum;
    if (!ent->client || ent->client->pers.connected == clientConnected_t::CON_DISCONNECTED) {
        return;
    }

    forcePowers_t fp = forcePowers_t::FP_FIRST;

    while (fp < forcePowers_t::NUM_FORCE_POWERS) {
        if (ent->client->ps.fd.forcePowersActive & Bit(fp)) {
            WP_ForcePowerStop(ent, fp);
        }
        fp++;
    }

    for (trackchan_t ch = trackchan_t::TRACK_CHANNEL_1; ch < trackchan_t::NUM_TRACK_CHANNELS; ch++) {
        const int sound = ent->client->ps.fd.killSoundEntIndex[ch - trackchan_t::TRACK_CHANNEL_NONE];
        if (sound && sound < MAX_GENTITIES && sound > 0) {
            G_MuteSound(sound, sound::Slot::None);
        }
    }
    i = 0;

    G_LeaveVehicle(ent, true);

    if (ent->client->ewebIndex) {
        gentity_t* eweb = &g_entities[ent->client->ewebIndex];

        ent->client->ps.emplacedIndex = 0;
        ent->client->ewebIndex = 0;
        ent->client->ewebHealth = 0;
        G_FreeEntity(eweb);
    }

    // stop any following clients
    for (i = 0; i < level.maxclients; i++) {
        if (level.clients[i].sess.sessionTeam == team_t::TEAM_SPECTATOR && level.clients[i].sess.spectatorState == spectatorState_t::SPECTATOR_FOLLOW &&
            level.clients[i].sess.spectatorClient == clientNum) {
            StopFollowing(&g_entities[i]);
        }
    }

    // send effect if they were completely connected
    if (ent->client->pers.connected == clientConnected_t::CON_CONNECTED && ent->client->sess.sessionTeam != team_t::TEAM_SPECTATOR) {
        tent = G_TempEntity(ent->client->ps.origin, entity_event_t::EV_PLAYER_TELEPORT_OUT);
        tent->s.clientNum = ent->s.clientNum;

        // They don't get to take powerups with them!
        // Especially important for stuff like CTF flags
        TossClientItems(ent);
    }

    G_LogPrintln("ClientDisconnect: {} [{}] ({}) \"{}^7\"", clientNum, ent->client->sess.IP, ent->client->pers.guid, ent->client->pers.netname);

    // if we are playing in tourney mode, give a win to the other player and clear his frags for this round
    if (level.gametype == gametype_t::GT_DUEL && !level.intermissiontime && !level.warmupTime) {
        if (level.sortedClients[1] == clientNum) {
            level.clients[level.sortedClients[0]].ps.persistant[persEnum_t::PERS_SCORE] = 0;
            level.clients[level.sortedClients[0]].sess.wins++;
            ClientUserinfoChanged(level.sortedClients[0]);
        }
        else if (level.sortedClients[0] == clientNum) {
            level.clients[level.sortedClients[1]].ps.persistant[persEnum_t::PERS_SCORE] = 0;
            level.clients[level.sortedClients[1]].sess.wins++;
            ClientUserinfoChanged(level.sortedClients[1]);
        }
    }

    if (level.gametype == gametype_t::GT_DUEL && ent->client->sess.sessionTeam == team_t::TEAM_FREE && level.intermissiontime) {
        trap->SendConsoleCommand(cbufExec_t::EXEC_APPEND, "map_restart 0\n");
        level.restarted = true;
        level.changemap = nullptr;
        level.intermissiontime = 0;
    }

    if (ent->ghoul2 && trap->G2API_HaveWeGhoul2Models(ent->ghoul2)) {
        trap->G2API_CleanGhoul2Models(&ent->ghoul2);
    }
    i = 0;
    while (i < MAX_SABERS) {
        if (ent->client->weaponGhoul2[i] && trap->G2API_HaveWeGhoul2Models(ent->client->weaponGhoul2[i])) {
            trap->G2API_CleanGhoul2Models(&ent->client->weaponGhoul2[i]);
        }
        i++;
    }

    G_ClearVote(ent);
    G_ClearTeamVote(ent, ent->client->sess.sessionTeam);

    trap->UnlinkEntity((sharedEntity_t*)ent);
    ent->s.modelindex = 0;
    ent->inuse = false;
    ent->classname = "disconnected";
    ent->client->pers.connected = clientConnected_t::CON_DISCONNECTED;
    PS_SetTeam(ent->client->ps, team_t::TEAM_FREE);
    ent->client->sess.sessionTeam = team_t::TEAM_FREE;
    ent->r.contents = contentsFlags_t::CONTENTS_NONE;

    if (ent->client->holdingObjectiveItem >
        0) { // carrying a siege objective item - make sure it updates and removes itself from us now in case this is an instant death-respawn situation
        gentity_t* objectiveItem = &g_entities[ent->client->holdingObjectiveItem];

        if (objectiveItem->inuse && objectiveItem->think) {
            objectiveItem->think(objectiveItem);
        }
    }

    trap->SetConfigstring(CS_PLAYERS + clientNum, "");

    CalculateRanks();

    if (Any(ent->r.svFlags & svFlags_t::SVF_BOT)) {
        BotAIShutdownClient(clientNum, false);
    }

    G_ClearClientLog(clientNum);
}
