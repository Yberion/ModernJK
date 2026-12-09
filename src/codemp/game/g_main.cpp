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

#include <iterator>

#include "g_local.h"
#include "g_ICARUScb.h"
#include "g_nav.h"
#include "bg_saga.h"
#include "b_local.h"
#include "bg_public.h"
#include <qcommon/game_version.h>

level_locals_t level;
gameStats_t g_stats;

int eventClearTime = 0;
static int navCalcPathTime = 0;
extern int fatalErrors;

int killPlayerTimer = 0;

gentity_t g_entities[MAX_GENTITIES];
gclient_t g_clients[MAX_CLIENTS];

bool gDuelExit = false;

void G_InitGame(int levelTime, int randomSeed, int restart);
void G_RunFrame(int levelTime);
void G_ShutdownGame(int restart);
void CheckExitRules(void);
void G_ROFF_NotetrackCallback(gentity_t* cent, const char* notetrack);

extern stringID_table_t setTable[];

bool G_ParseSpawnVars(bool inSubBSP);
void G_SpawnGEntityFromSpawnVars(bool inSubBSP);

bool NAV_ClearPathToPoint(gentity_t* self, vec3_t pmins, vec3_t pmaxs, vec3_t point, contentsFlags_t clipmask, int okToHitEntNum);
bool NPC_ClearLOS2(gentity_t* ent, const vec3_t end);
int NAVNEW_ClearPathBetweenPoints(vec3_t start, vec3_t end, vec3_t mins, vec3_t maxs, int ignore, contentsFlags_t clipmask);
bool NAV_CheckNodeFailedForEnt(gentity_t* ent, int nodeNum);
bool G_EntIsUnlockedDoor(int entityNum);
bool G_EntIsDoor(int entityNum);
bool G_EntIsBreakable(int entityNum);
bool G_EntIsRemovableUsable(int entNum);
void CP_FindCombatPointWaypoints(void);

/*
================
G_FindTeams

Chain together all entities with a matching team field.
Entity teams are used for item groups and multi-entity mover groups.

All but the first will have the FL_TEAMSLAVE flag set and teammaster field set
All but the last will have the teamchain field set to the next one
================
*/
void G_FindTeams(void)
{
    gentity_t *e, *e2;
    int i, j;

    for (i = MAX_CLIENTS, e = g_entities + i; i < level.num_entities; i++, e++) {
        if (!e->inuse)
            continue;
        if (!e->team)
            continue;
        if (Any(e->flags & gentityFlags_t::FL_TEAMSLAVE))
            continue;
        if (e->r.contents == contentsFlags_t::CONTENTS_TRIGGER)
            continue; // triggers NEVER link up in teams!
        e->teammaster = e;
        for (j = i + 1, e2 = e + 1; j < level.num_entities; j++, e2++) {
            if (!e2->inuse)
                continue;
            if (!e2->team)
                continue;
            if (Any(e2->flags & gentityFlags_t::FL_TEAMSLAVE))
                continue;
            if (!strcmp(e->team, e2->team)) {
                e2->teamchain = e->teamchain;
                e->teamchain = e2;
                e2->teammaster = e;
                e2->flags |= gentityFlags_t::FL_TEAMSLAVE;

                // make sure that targets only point at the master
                if (e2->targetname) {
                    e->targetname = e2->targetname;
                    e2->targetname = nullptr;
                }
            }
        }
    }
}

sharedBuffer_t gSharedBuffer;

void WP_SaberLoadParms(void);
void BG_VehicleLoadParms(void);

void G_CacheGametype(void)
{
    // check some things
    if (g_gametype.string[0] && isalpha(g_gametype.string[0])) {
        gametype_t gt = BG_GetGametypeForString(g_gametype.string);
        if (gt == gametype_t::GT_UNKNOWN) {
            Q_Println("Gametype '{}' unrecognised, defaulting to FFA/Deathmatch", g_gametype.string);
            level.gametype = gametype_t::GT_FFA;
        }
        else
            level.gametype = gt;
    }
    else if (g_gametype.integer < 0 || g_gametype.integer >= std::to_underlying(gametype_t::GT_MAX_GAME_TYPE)) {
        Q_Println("g_gametype {} is out of range, defaulting to 0 (FFA/Deathmatch)", g_gametype.integer);
        level.gametype = gametype_t::GT_FFA;
    }
    else
        level.gametype = (gametype_t)atoi(g_gametype.string);

    trap->Cvar_Set("g_gametype", Q_Format("{}", level.gametype).c_str());
    trap->Cvar_Update(&g_gametype);
}

void G_CacheMapname(const vmCvar_t* mapname)
{
    Q_FormatTo(level.mapname, "maps/{}.bsp", mapname->string);
    Q_FormatTo(level.rawmapname, "maps/{}", mapname->string);
}

/*
============
G_InitGame

============
*/
extern void RemoveAllWP(void);
extern void BG_ClearVehicleParseParms(void);
gentity_t* SelectRandomDeathmatchSpawnPoint(bool isbot);
void SP_info_jedimaster_start(gentity_t* ent);
void G_InitGame(int levelTime, int randomSeed, int restart)
{
    int i;
    vmCvar_t mapname;
    vmCvar_t ckSum;
    char serverinfo[MAX_INFO_STRING] = {0};

    // the engine's com_debugSeed when it is set, so that a run replays the same game when fixedtime is also set before the
    // map loads (the bench scripts' SEED), else the clock's
    Rand_Init(randomSeed);

    // Init RMG to 0, it will be autoset to 1 if there is terrain on the level.
    trap->Cvar_Set("RMG", "0");
    RMG.integer = 0;

    BG_InitAnimsets(); // clear it out

    B_InitAlloc(); // make sure everything is clean

    trap->SV_RegisterSharedMemory(gSharedBuffer.raw);

    // Load external vehicle data
    BG_VehicleLoadParms();

    Q_Println("------- Game Initialization -------");
    Q_Println("gamename: {}", JK_VERSION);
    Q_Println("gamedate: {}", SOURCE_DATE);

    // init as zero, to be updated by the following cvar registration
    // relevant cvars call their update func to modify CS_LEGACY_FIXES when necessary
    trap->SetConfigstring(CS_LEGACY_FIXES, "0");

    G_RegisterCvars();

    G_ProcessIPBans();

    G_InitMemory();

    // set some level globals
    memset(&level, 0, sizeof(level));
    level.tickTime = levelTime;
    level.time = levelTime / 50 * 50; // the logic clock (g_local.h)
    level.startTime = level.time;

    level.follow1 = level.follow2 = -1;

    level.snd_fry = G_SoundIndex("sound/player/fry.wav"); // FIXME standing in lava / slime

    level.snd_hack = G_SoundIndex("sound/player/hacking.wav");
    level.snd_medHealed = G_SoundIndex("sound/player/supp_healed.wav");
    level.snd_medSupplied = G_SoundIndex("sound/player/supp_supplied.wav");

    // trap->SP_RegisterServer("mp_svgame");

    if (g_log.string[0]) {
        trap->FS_Open(g_log.string, &level.logFile, g_logSync.integer ? fsMode_t::FS_APPEND_SYNC : fsMode_t::FS_APPEND);
        if (level.logFile)
            Q_Println("Logging to {}", g_log.string);
        else
            Q_PrintlnWarning("Couldn't open logfile: {}", g_log.string);
    }
    else
        Q_Println("Not logging game events to disk.");

    trap->GetServerinfo(serverinfo, sizeof(serverinfo));
    G_LogPrintln("------------------------------------------------------------");
    G_LogPrintln("InitGame: {}", serverinfo);

    if (g_securityLog.integer) {
        if (g_securityLog.integer == 1)
            trap->FS_Open(SECURITY_LOG, &level.security.log, fsMode_t::FS_APPEND);
        else if (g_securityLog.integer == 2)
            trap->FS_Open(SECURITY_LOG, &level.security.log, fsMode_t::FS_APPEND_SYNC);

        if (level.security.log)
            Q_Println("Logging to " SECURITY_LOG);
        else
            Q_PrintlnWarning("Couldn't open logfile: " SECURITY_LOG);
    }
    else
        Q_Println("Not logging security events to disk.");

    G_LogWeaponInit();

    G_CacheGametype();

    G_InitWorldSession();

    // initialize all entities for this game
    memset(g_entities, 0, MAX_GENTITIES * sizeof(g_entities[0]));
    level.gentities = g_entities;

    // initialize all clients for this game
    level.maxclients = sv_maxclients.integer;
    memset(g_clients, 0, MAX_CLIENTS * sizeof(g_clients[0]));
    level.clients = g_clients;

    // set client fields on player ents
    for (i = 0; i < level.maxclients; i++) {
        g_entities[i].client = level.clients + i;
    }

    // always leave room for the max number of clients,
    // even if they aren't all used, so numbers inside that
    // range are NEVER anything but clients
    level.num_entities = MAX_CLIENTS;

    for (i = 0; i < MAX_CLIENTS; i++) {
        g_entities[i].classname = "clientslot";
    }

    // let the server system know where the entites are
    trap->LocateGameData((sharedEntity_t*)level.gentities, level.num_entities, sizeof(gentity_t), &level.clients[0].ps, sizeof(level.clients[0]));

    // Load sabers.cfg data
    WP_SaberLoadParms();

    NPC_InitGame();

    TIMER_Clear();
    //
    // ICARUS INIT START

    //	Q_Println("------ ICARUS Initialization ------");

    trap->ICARUS_Init();

    //	Q_Println("-----------------------------------");

    // ICARUS INIT END
    //

    // reserve some spots for dead player bodies
    InitBodyQue();

    ClearRegisteredItems();

    // make sure saber data is loaded before this! (so we can precache the appropriate hilts)
    InitSiegeMode();

    trap->Cvar_Register(&mapname, "mapname", "", cvarFlags_t::CVAR_SERVERINFO | cvarFlags_t::CVAR_ROM);
    G_CacheMapname(&mapname);
    trap->Cvar_Register(&ckSum, "sv_mapChecksum", "", cvarFlags_t::CVAR_ROM);

    navCalculatePaths = (trap->Nav_Load(mapname.string, ckSum.integer) == false);

    // parse the key/value pairs and spawn gentities
    G_SpawnEntitiesFromString(false);

    // general initialization
    G_FindTeams();

    // make sure we have flags for CTF, etc
    if (level.gametype >= gametype_t::GT_TEAM) {
        G_CheckTeamItems();
    }
    else if (level.gametype == gametype_t::GT_JEDIMASTER) {
        trap->SetConfigstring(CS_CLIENT_JEDIMASTER, "-1");
    }

    if (level.gametype == gametype_t::GT_POWERDUEL) {
        trap->SetConfigstring(CS_CLIENT_DUELISTS, Q_Format("-1|-1|-1").c_str());
    }
    else {
        trap->SetConfigstring(CS_CLIENT_DUELISTS, Q_Format("-1|-1").c_str());
    }
    // nmckenzie: DUEL_HEALTH: Default.
    trap->SetConfigstring(CS_CLIENT_DUELHEALTHS, Q_Format("-1|-1|!").c_str());
    trap->SetConfigstring(CS_CLIENT_DUELWINNER, Q_Format("-1").c_str());

    SaveRegisteredItems();

    // Q_Println("-----------------------------------");

    if (level.gametype == gametype_t::GT_SINGLE_PLAYER || trap->Cvar_VariableIntegerValue("com_buildScript")) {
        G_ModelIndex(SP_PODIUM_MODEL);
        G_SoundIndex("sound/player/gurp1.wav");
        G_SoundIndex("sound/player/gurp2.wav");
    }

    if (trap->Cvar_VariableIntegerValue("bot_enable")) {
        BotAISetup(restart);
        BotAILoadMap(restart);
        G_InitBots();
    }
    else {
        G_LoadArenas();
    }

    if (level.gametype == gametype_t::GT_DUEL || level.gametype == gametype_t::GT_POWERDUEL) {
        G_LogPrintln("Duel Tournament Begun: kill limit {}, win limit: {}", fraglimit.integer, duel_fraglimit.integer);
    }

    if (navCalculatePaths) {                                // not loaded - need to calc paths
        navCalcPathTime = level.time + START_TIME_NAV_CALC; // make sure all ents are in and linked
    }
    else { // loaded
        // FIXME: if this is from a loadgame, it needs to be sure to write this
        // out whenever you do a savegame since the edges and routes are dynamic...
        // OR: always do a navigator.CheckBlockedEdges() on map startup after nav-load/calc-paths
        // navigator.pathsCalculated = true;//just to be safe?  Does this get saved out?  No... assumed
        trap->Nav_SetPathsCalculated(true);
        // need to do this, because combatpoint waypoints aren't saved out...?
        CP_FindCombatPointWaypoints();
        navCalcPathTime = 0;

        /*
        if ( g_eSavedGameJustLoaded == eNO )
        {//clear all the failed edges unless we just loaded the game (which would include failed edges)
            trap->Nav_ClearAllFailedEdges();
        }
        */
        // No loading games in MP.
    }

    if (level.gametype == gametype_t::GT_SIEGE) { // just get these configstrings registered now...
        while (i < MAX_CUSTOM_SIEGE_SOUNDS) {
            if (!bg_customSiegeSoundNames[i]) {
                break;
            }
            G_SoundIndex((char*)bg_customSiegeSoundNames[i]);
            i++;
        }
    }

    if (level.gametype == gametype_t::GT_JEDIMASTER) {
        gentity_t* ent = nullptr;
        int i = 0;
        for (i = 0, ent = g_entities; i < level.num_entities; i++, ent++) {
            if (ent->isSaberEntity)
                break;
        }

        if (i == level.num_entities) {
            // no JM saber found. drop one at one of the player spawnpoints
            gentity_t* spawnpoint = SelectRandomDeathmatchSpawnPoint(false);

            if (!spawnpoint) {
                Q_Error(errorParm_t::ERR_DROP, "Couldn't find an FFA spawnpoint to drop the jedimaster saber at!");
                return;
            }

            ent = G_Spawn();
            G_SetOrigin(ent, spawnpoint->s.origin);
            SP_info_jedimaster_start(ent);
        }
    }
}

/*
=================
G_ShutdownGame
=================
*/
void G_ShutdownGame(int restart)
{
    int i = 0;
    gentity_t* ent;

    //	Q_Println("==== ShutdownGame ====");

    G_CleanAllFakeClients(); // get rid of dynamically allocated fake client structs.

    BG_ClearAnimsets(); // free all dynamic allocations made through the engine

    //	Q_Println("... Gameside GHOUL2 Cleanup");
    // the copies of the bodies' poses the saber's traces keep
    WP_FreeBodyPoses();
    while (i < MAX_GENTITIES) { // clean up all the ghoul2 instances
        ent = &g_entities[i];

        if (ent->ghoul2 && trap->G2API_HaveWeGhoul2Models(ent->ghoul2)) {
            trap->G2API_CleanGhoul2Models(&ent->ghoul2);
            ent->ghoul2 = nullptr;
        }
        if (ent->client) {
            int j = 0;

            while (j < MAX_SABERS) {
                if (ent->client->weaponGhoul2[j] && trap->G2API_HaveWeGhoul2Models(ent->client->weaponGhoul2[j])) {
                    trap->G2API_CleanGhoul2Models(&ent->client->weaponGhoul2[j]);
                }
                j++;
            }
        }
        i++;
    }
    if (g2SaberInstance && trap->G2API_HaveWeGhoul2Models(g2SaberInstance)) {
        trap->G2API_CleanGhoul2Models(&g2SaberInstance);
        g2SaberInstance = nullptr;
    }
    if (precachedKyle && trap->G2API_HaveWeGhoul2Models(precachedKyle)) {
        trap->G2API_CleanGhoul2Models(&precachedKyle);
        precachedKyle = nullptr;
    }

    //	Q_Println("... ICARUS_Shutdown");
    trap->ICARUS_Shutdown(); // Shut ICARUS down

    //	Q_Println("... Reference Tags Cleared");
    TAG_Init(); // Clear the reference tags

    G_LogWeaponOutput();

    if (level.logFile) {
        G_LogPrintln("ShutdownGame:\n------------------------------------------------------------");
        trap->FS_Close(level.logFile);
        level.logFile = 0;
    }

    if (level.security.log) {
        G_SecurityLogPrintln("ShutdownGame\n");
        trap->FS_Close(level.security.log);
        level.security.log = 0;
    }

    // write all the client session data so we can get it back
    G_WriteSessionData();

    trap->ROFF_Clean();

    if (trap->Cvar_VariableIntegerValue("bot_enable")) {
        BotAIShutdown(restart);
    }

    B_CleanupAlloc(); // clean up all allocations made with B_Alloc
}

/*
========================================================================

PLAYER COUNTING / SCORE SORTING

========================================================================
*/

/*
=============
AddTournamentPlayer

If there are less than two tournament players, put a
spectator in the game and restart
=============
*/
void AddTournamentPlayer(void)
{
    int i;
    gclient_t* client;
    gclient_t* nextInLine;

    if (level.numPlayingClients >= 2) {
        return;
    }

    // never change during intermission
    //	if ( level.intermissiontime ) {
    //		return;
    //	}

    nextInLine = nullptr;

    for (i = 0; i < level.maxclients; i++) {
        client = &level.clients[i];
        if (client->pers.connected != clientConnected_t::CON_CONNECTED) {
            continue;
        }
        if (!g_allowHighPingDuelist.integer && client->ps.ping >= 999) { // don't add people who are lagging out if cvar is not set to allow it.
            continue;
        }
        if (client->sess.sessionTeam != team_t::TEAM_SPECTATOR) {
            continue;
        }
        // never select the dedicated follow or scoreboard clients
        if (client->sess.spectatorState == spectatorState_t::SPECTATOR_SCOREBOARD || client->sess.spectatorClient < 0) {
            continue;
        }

        if (!nextInLine || client->sess.spectatorNum > nextInLine->sess.spectatorNum)
            nextInLine = client;
    }

    if (!nextInLine) {
        return;
    }

    level.warmupTime = -1;

    // set them to free-for-all team
    SetTeam(&g_entities[nextInLine - level.clients], "f");
}

/*
=======================
AddTournamentQueue

Add client to end of tournament queue
=======================
*/

void AddTournamentQueue(gclient_t* client)
{
    int index;
    gclient_t* curclient;

    for (index = 0; index < level.maxclients; index++) {
        curclient = &level.clients[index];

        if (curclient->pers.connected != clientConnected_t::CON_DISCONNECTED) {
            if (curclient == client)
                curclient->sess.spectatorNum = 0;
            else if (curclient->sess.sessionTeam == team_t::TEAM_SPECTATOR)
                curclient->sess.spectatorNum++;
        }
    }
}

/*
=======================
RemoveTournamentLoser

Make the loser a spectator at the back of the line
=======================
*/
void RemoveTournamentLoser(void)
{
    int clientNum;

    if (level.numPlayingClients != 2) {
        return;
    }

    clientNum = level.sortedClients[1];

    if (level.clients[clientNum].pers.connected != clientConnected_t::CON_CONNECTED) {
        return;
    }

    // make them a spectator
    SetTeam(&g_entities[clientNum], "s");
}

void G_PowerDuelCount(int* loners, int* doubles, bool countSpec)
{
    int i = 0;
    gclient_t* cl;

    while (i < MAX_CLIENTS) {
        cl = g_entities[i].client;

        if (g_entities[i].inuse && cl && (countSpec || cl->sess.sessionTeam != team_t::TEAM_SPECTATOR)) {
            if (cl->sess.duelTeam == duelTeam_t::DUELTEAM_LONE) {
                (*loners)++;
            }
            else if (cl->sess.duelTeam == duelTeam_t::DUELTEAM_DOUBLE) {
                (*doubles)++;
            }
        }
        i++;
    }
}

bool g_duelAssigning = false;
void AddPowerDuelPlayers(void)
{
    int i;
    int loners = 0;
    int doubles = 0;
    int nonspecLoners = 0;
    int nonspecDoubles = 0;
    gclient_t* client;
    gclient_t* nextInLine;

    if (level.numPlayingClients >= 3) {
        return;
    }

    nextInLine = nullptr;

    G_PowerDuelCount(&nonspecLoners, &nonspecDoubles, false);
    if (nonspecLoners >= 1 && nonspecDoubles >= 2) { // we have enough people, stop
        return;
    }

    // Could be written faster, but it's not enough to care I suppose.
    G_PowerDuelCount(&loners, &doubles, true);

    if (loners < 1 || doubles < 2) { // don't bother trying to spawn anyone yet if the balance is not even set up between spectators
        return;
    }

    // Count again, with only in-game clients in mind.
    loners = nonspecLoners;
    doubles = nonspecDoubles;
    //	G_PowerDuelCount(&loners, &doubles, false);

    for (i = 0; i < level.maxclients; i++) {
        client = &level.clients[i];
        if (client->pers.connected != clientConnected_t::CON_CONNECTED) {
            continue;
        }
        if (client->sess.sessionTeam != team_t::TEAM_SPECTATOR) {
            continue;
        }
        if (client->sess.duelTeam == duelTeam_t::DUELTEAM_FREE) {
            continue;
        }
        if (client->sess.duelTeam == duelTeam_t::DUELTEAM_LONE && loners >= 1) {
            continue;
        }
        if (client->sess.duelTeam == duelTeam_t::DUELTEAM_DOUBLE && doubles >= 2) {
            continue;
        }

        // never select the dedicated follow or scoreboard clients
        if (client->sess.spectatorState == spectatorState_t::SPECTATOR_SCOREBOARD || client->sess.spectatorClient < 0) {
            continue;
        }

        if (!nextInLine || client->sess.spectatorNum > nextInLine->sess.spectatorNum)
            nextInLine = client;
    }

    if (!nextInLine) {
        return;
    }

    level.warmupTime = -1;

    // set them to free-for-all team
    SetTeam(&g_entities[nextInLine - level.clients], "f");

    // Call recursively until everyone is in
    AddPowerDuelPlayers();
}

bool g_dontFrickinCheck = false;

void RemovePowerDuelLosers(void)
{
    int remClients[3];
    int remNum = 0;
    int i = 0;
    gclient_t* cl;

    while (i < MAX_CLIENTS && remNum < 3) {
        // cl = &level.clients[level.sortedClients[i]];
        cl = &level.clients[i];

        if (cl->pers.connected == clientConnected_t::CON_CONNECTED) {
            if ((cl->ps.stats[statIndex_t::STAT_HEALTH] <= 0 || cl->iAmALoser) &&
                (cl->sess.sessionTeam != team_t::TEAM_SPECTATOR || cl->iAmALoser)) { // he was dead or he was spectating as a loser
                remClients[remNum] = i;
                remNum++;
            }
        }

        i++;
    }

    if (!remNum) { // Time ran out or something? Oh well, just remove the main guy.
        remClients[remNum] = level.sortedClients[0];
        remNum++;
    }

    i = 0;
    while (i < remNum) { // set them all to spectator
        SetTeam(&g_entities[remClients[i]], "s");
        i++;
    }

    g_dontFrickinCheck = false;

    // recalculate stuff now that we have reset teams.
    CalculateRanks();
}

void RemoveDuelDrawLoser(void)
{
    int clFirst = 0;
    int clSec = 0;
    int clFailure = 0;

    if (level.clients[level.sortedClients[0]].pers.connected != clientConnected_t::CON_CONNECTED) {
        return;
    }
    if (level.clients[level.sortedClients[1]].pers.connected != clientConnected_t::CON_CONNECTED) {
        return;
    }

    clFirst =
        level.clients[level.sortedClients[0]].ps.stats[statIndex_t::STAT_HEALTH] + level.clients[level.sortedClients[0]].ps.stats[statIndex_t::STAT_ARMOR];
    clSec = level.clients[level.sortedClients[1]].ps.stats[statIndex_t::STAT_HEALTH] + level.clients[level.sortedClients[1]].ps.stats[statIndex_t::STAT_ARMOR];

    if (clFirst > clSec) {
        clFailure = 1;
    }
    else if (clSec > clFirst) {
        clFailure = 0;
    }
    else {
        clFailure = 2;
    }

    if (clFailure != 2) {
        SetTeam(&g_entities[level.sortedClients[clFailure]], "s");
    }
    else { // we could be more elegant about this, but oh well.
        SetTeam(&g_entities[level.sortedClients[1]], "s");
    }
}

/*
=======================
RemoveTournamentWinner
=======================
*/
void RemoveTournamentWinner(void)
{
    int clientNum;

    if (level.numPlayingClients != 2) {
        return;
    }

    clientNum = level.sortedClients[0];

    if (level.clients[clientNum].pers.connected != clientConnected_t::CON_CONNECTED) {
        return;
    }

    // make them a spectator
    SetTeam(&g_entities[clientNum], "s");
}

/*
=======================
AdjustTournamentScores
=======================
*/
void AdjustTournamentScores(void)
{
    int clientNum;

    if (level.clients[level.sortedClients[0]].ps.persistant[persEnum_t::PERS_SCORE] ==
            level.clients[level.sortedClients[1]].ps.persistant[persEnum_t::PERS_SCORE] &&
        level.clients[level.sortedClients[0]].pers.connected == clientConnected_t::CON_CONNECTED &&
        level.clients[level.sortedClients[1]].pers.connected == clientConnected_t::CON_CONNECTED) {
        int clFirst =
            level.clients[level.sortedClients[0]].ps.stats[statIndex_t::STAT_HEALTH] + level.clients[level.sortedClients[0]].ps.stats[statIndex_t::STAT_ARMOR];
        int clSec =
            level.clients[level.sortedClients[1]].ps.stats[statIndex_t::STAT_HEALTH] + level.clients[level.sortedClients[1]].ps.stats[statIndex_t::STAT_ARMOR];
        int clFailure = 0;
        int clSuccess = 0;

        if (clFirst > clSec) {
            clFailure = 1;
            clSuccess = 0;
        }
        else if (clSec > clFirst) {
            clFailure = 0;
            clSuccess = 1;
        }
        else {
            clFailure = 2;
            clSuccess = 2;
        }

        if (clFailure != 2) {
            clientNum = level.sortedClients[clSuccess];

            level.clients[clientNum].sess.wins++;
            ClientUserinfoChanged(clientNum);
            trap->SetConfigstring(CS_CLIENT_DUELWINNER, Q_Format("{}", clientNum).c_str());

            clientNum = level.sortedClients[clFailure];

            level.clients[clientNum].sess.losses++;
            ClientUserinfoChanged(clientNum);
        }
        else {
            clSuccess = 0;
            clFailure = 1;

            clientNum = level.sortedClients[clSuccess];

            level.clients[clientNum].sess.wins++;
            ClientUserinfoChanged(clientNum);
            trap->SetConfigstring(CS_CLIENT_DUELWINNER, Q_Format("{}", clientNum).c_str());

            clientNum = level.sortedClients[clFailure];

            level.clients[clientNum].sess.losses++;
            ClientUserinfoChanged(clientNum);
        }
    }
    else {
        clientNum = level.sortedClients[0];
        if (level.clients[clientNum].pers.connected == clientConnected_t::CON_CONNECTED) {
            level.clients[clientNum].sess.wins++;
            ClientUserinfoChanged(clientNum);

            trap->SetConfigstring(CS_CLIENT_DUELWINNER, Q_Format("{}", clientNum).c_str());
        }

        clientNum = level.sortedClients[1];
        if (level.clients[clientNum].pers.connected == clientConnected_t::CON_CONNECTED) {
            level.clients[clientNum].sess.losses++;
            ClientUserinfoChanged(clientNum);
        }
    }
}

/*
=============
SortRanks

=============
*/
int QDECL SortRanks(const void* a, const void* b)
{
    gclient_t *ca, *cb;

    ca = &level.clients[*(int*)a];
    cb = &level.clients[*(int*)b];

    if (level.gametype == gametype_t::GT_POWERDUEL) {
        // sort single duelists first
        if (ca->sess.duelTeam == duelTeam_t::DUELTEAM_LONE && ca->sess.sessionTeam != team_t::TEAM_SPECTATOR) {
            return -1;
        }
        if (cb->sess.duelTeam == duelTeam_t::DUELTEAM_LONE && cb->sess.sessionTeam != team_t::TEAM_SPECTATOR) {
            return 1;
        }

        // others will be auto-sorted below but above spectators.
    }

    // sort special clients last
    if (ca->sess.spectatorState == spectatorState_t::SPECTATOR_SCOREBOARD || ca->sess.spectatorClient < 0) {
        return 1;
    }
    if (cb->sess.spectatorState == spectatorState_t::SPECTATOR_SCOREBOARD || cb->sess.spectatorClient < 0) {
        return -1;
    }

    // then connecting clients
    if (ca->pers.connected == clientConnected_t::CON_CONNECTING) {
        return 1;
    }
    if (cb->pers.connected == clientConnected_t::CON_CONNECTING) {
        return -1;
    }

    // then spectators
    if (ca->sess.sessionTeam == team_t::TEAM_SPECTATOR && cb->sess.sessionTeam == team_t::TEAM_SPECTATOR) {
        if (ca->sess.spectatorNum > cb->sess.spectatorNum) {
            return -1;
        }
        if (ca->sess.spectatorNum < cb->sess.spectatorNum) {
            return 1;
        }
        return 0;
    }
    if (ca->sess.sessionTeam == team_t::TEAM_SPECTATOR) {
        return 1;
    }
    if (cb->sess.sessionTeam == team_t::TEAM_SPECTATOR) {
        return -1;
    }

    // then sort by score
    if (ca->ps.persistant[persEnum_t::PERS_SCORE] > cb->ps.persistant[persEnum_t::PERS_SCORE]) {
        return -1;
    }
    if (ca->ps.persistant[persEnum_t::PERS_SCORE] < cb->ps.persistant[persEnum_t::PERS_SCORE]) {
        return 1;
    }
    return 0;
}

bool gQueueScoreMessage = false;
int gQueueScoreMessageTime = 0;

// A new duel started so respawn everyone and make sure their stats are reset
bool G_CanResetDuelists(void)
{
    int i;
    gentity_t* ent;

    i = 0;
    while (i < 3) { // precheck to make sure they are all respawnable
        ent = &g_entities[level.sortedClients[i]];

        if (!ent->inuse || !ent->client || ent->health <= 0 || ent->client->sess.sessionTeam == team_t::TEAM_SPECTATOR ||
            ent->client->sess.duelTeam <= duelTeam_t::DUELTEAM_FREE) {
            return false;
        }
        i++;
    }

    return true;
}

bool g_noPDuelCheck = false;
void G_ResetDuelists(void)
{
    int i;
    gentity_t* ent = nullptr;

    i = 0;
    while (i < 3) {
        ent = &g_entities[level.sortedClients[i]];

        g_noPDuelCheck = true;
        player_die(ent, ent, ent, 999, meansOfDeath_t::MOD_SUICIDE);
        g_noPDuelCheck = false;
        trap->UnlinkEntity((sharedEntity_t*)ent);
        ClientSpawn(ent);
        i++;
    }
}

/*
============
CalculateRanks

Recalculates the score ranks of all players
This will be called on every client connect, begin, disconnect, death,
and team change.
============
*/
void CalculateRanks(void)
{
    int i;
    int rank;
    int score;
    int newScore;
    //	int		preNumSpec = 0;
    // int		nonSpecIndex = -1;
    gclient_t* cl;

    //	preNumSpec = level.numNonSpectatorClients;

    level.follow1 = -1;
    level.follow2 = -1;
    level.numConnectedClients = 0;
    level.numNonSpectatorClients = 0;
    level.numPlayingClients = 0;
    level.numVotingClients = 0; // don't count bots

    for (i = 0; i < std::ssize(level.numteamVotingClients); i++) {
        level.numteamVotingClients[i] = 0;
    }
    for (i = 0; i < level.maxclients; i++) {
        if (level.clients[i].pers.connected != clientConnected_t::CON_DISCONNECTED) {
            level.sortedClients[level.numConnectedClients] = i;
            level.numConnectedClients++;

            if (level.clients[i].sess.sessionTeam != team_t::TEAM_SPECTATOR || level.gametype == gametype_t::GT_DUEL ||
                level.gametype == gametype_t::GT_POWERDUEL) {
                if (level.clients[i].sess.sessionTeam != team_t::TEAM_SPECTATOR) {
                    level.numNonSpectatorClients++;
                    // nonSpecIndex = i;
                }

                // decide if this should be auto-followed
                if (level.clients[i].pers.connected == clientConnected_t::CON_CONNECTED) {
                    if (level.clients[i].sess.sessionTeam != team_t::TEAM_SPECTATOR || level.clients[i].iAmALoser) {
                        level.numPlayingClients++;
                    }
                    if (!Any(g_entities[i].r.svFlags & svFlags_t::SVF_BOT)) {
                        level.numVotingClients++;
                        if (level.clients[i].sess.sessionTeam == team_t::TEAM_RED)
                            level.numteamVotingClients[0]++;
                        else if (level.clients[i].sess.sessionTeam == team_t::TEAM_BLUE)
                            level.numteamVotingClients[1]++;
                    }
                    if (level.follow1 == -1) {
                        level.follow1 = i;
                    }
                    else if (level.follow2 == -1) {
                        level.follow2 = i;
                    }
                }
            }
        }
    }

    if (!g_warmup.integer || level.gametype == gametype_t::GT_SIEGE)
        level.warmupTime = 0;

    qsort(level.sortedClients, level.numConnectedClients, sizeof(level.sortedClients[0]), SortRanks);

    // set the rank value for all clients that are connected and not spectators
    if (level.gametype >= gametype_t::GT_TEAM) {
        // in team games, rank is just the order of the teams, 0=red, 1=blue, 2=tied
        for (i = 0; i < level.numConnectedClients; i++) {
            cl = &level.clients[level.sortedClients[i]];
            if (level.teamScores[team_t::TEAM_RED] == level.teamScores[team_t::TEAM_BLUE]) {
                cl->ps.persistant[persEnum_t::PERS_RANK] = 2;
            }
            else if (level.teamScores[team_t::TEAM_RED] > level.teamScores[team_t::TEAM_BLUE]) {
                cl->ps.persistant[persEnum_t::PERS_RANK] = 0;
            }
            else {
                cl->ps.persistant[persEnum_t::PERS_RANK] = 1;
            }
        }
    }
    else {
        rank = -1;
        score = 0;
        for (i = 0; i < level.numPlayingClients; i++) {
            cl = &level.clients[level.sortedClients[i]];
            newScore = cl->ps.persistant[persEnum_t::PERS_SCORE];
            if (i == 0 || newScore != score) {
                rank = i;
                // assume we aren't tied until the next client is checked
                level.clients[level.sortedClients[i]].ps.persistant[persEnum_t::PERS_RANK] = rank;
            }
            else if (i != 0) {
                // we are tied with the previous client
                level.clients[level.sortedClients[i - 1]].ps.persistant[persEnum_t::PERS_RANK] = rank | RANK_TIED_FLAG;
                level.clients[level.sortedClients[i]].ps.persistant[persEnum_t::PERS_RANK] = rank | RANK_TIED_FLAG;
            }
            score = newScore;
            if (level.gametype == gametype_t::GT_SINGLE_PLAYER && level.numPlayingClients == 1) {
                level.clients[level.sortedClients[i]].ps.persistant[persEnum_t::PERS_RANK] = rank | RANK_TIED_FLAG;
            }
        }
    }

    // set the CS_SCORES1/2 configstrings, which will be visible to everyone
    if (level.gametype >= gametype_t::GT_TEAM) {
        trap->SetConfigstring(CS_SCORES1, Q_Format("{}", level.teamScores[team_t::TEAM_RED]).c_str());
        trap->SetConfigstring(CS_SCORES2, Q_Format("{}", level.teamScores[team_t::TEAM_BLUE]).c_str());
    }
    else {
        if (level.numConnectedClients == 0) {
            trap->SetConfigstring(CS_SCORES1, Q_Format("{}", SCORE_NOT_PRESENT).c_str());
            trap->SetConfigstring(CS_SCORES2, Q_Format("{}", SCORE_NOT_PRESENT).c_str());
        }
        else if (level.numConnectedClients == 1) {
            trap->SetConfigstring(CS_SCORES1, Q_Format("{}", level.clients[level.sortedClients[0]].ps.persistant[persEnum_t::PERS_SCORE]).c_str());
            trap->SetConfigstring(CS_SCORES2, Q_Format("{}", SCORE_NOT_PRESENT).c_str());
        }
        else {
            trap->SetConfigstring(CS_SCORES1, Q_Format("{}", level.clients[level.sortedClients[0]].ps.persistant[persEnum_t::PERS_SCORE]).c_str());
            trap->SetConfigstring(CS_SCORES2, Q_Format("{}", level.clients[level.sortedClients[1]].ps.persistant[persEnum_t::PERS_SCORE]).c_str());
        }

        if (level.gametype != gametype_t::GT_DUEL &&
            level.gametype != gametype_t::GT_POWERDUEL) { // when not in duel, use this configstring to pass the index of the player currently in first place
            if (level.numConnectedClients >= 1) {
                trap->SetConfigstring(CS_CLIENT_DUELWINNER, Q_Format("{}", level.sortedClients[0]).c_str());
            }
            else {
                trap->SetConfigstring(CS_CLIENT_DUELWINNER, "-1");
            }
        }
    }

    // see if it is time to end the level
    CheckExitRules();

    // if we are at the intermission or in multi-frag Duel game mode, send the new info to everyone
    if (level.intermissiontime || level.gametype == gametype_t::GT_DUEL || level.gametype == gametype_t::GT_POWERDUEL) {
        gQueueScoreMessage = true;
        gQueueScoreMessageTime = level.time + 500;
        // SendScoreboardMessageToAllClients();
        // rww - Made this operate on a "queue" system because it was causing large overflows
    }
}

/*
========================================================================

MAP CHANGING

========================================================================
*/

/*
========================
SendScoreboardMessageToAllClients

Do this at BeginIntermission time and whenever ranks are recalculated
due to enters/exits/forced team changes
========================
*/
void SendScoreboardMessageToAllClients(void)
{
    int i;

    for (i = 0; i < level.maxclients; i++) {
        if (level.clients[i].pers.connected == clientConnected_t::CON_CONNECTED) {
            DeathmatchScoreboardMessage(g_entities + i);
        }
    }
}

/*
========================
MoveClientToIntermission

When the intermission starts, this will be called for all players.
If a new client connects, this will be called after the spawn function.
========================
*/
extern void G_LeaveVehicle(gentity_t* ent, bool ConCheck);
void MoveClientToIntermission(gentity_t* ent)
{
    // take out of follow mode if needed
    if (ent->client->sess.spectatorState == spectatorState_t::SPECTATOR_FOLLOW) {
        StopFollowing(ent);
    }

    FindIntermissionPoint();
    // move to the spot
    VectorCopy(level.intermission_origin, ent->s.origin);
    VectorCopy(level.intermission_origin, ent->client->ps.origin);
    VectorCopy(level.intermission_angle, ent->client->ps.viewangles);
    ent->client->ps.pm_type = pmtype_t::PM_INTERMISSION;

    // clean up powerup info
    ent->client->ps.powerups = {};

    G_LeaveVehicle(ent, false);

    ent->client->ps.rocketLockIndex = ENTITYNUM_NONE;
    ent->client->ps.rocketLockTime = 0;

    ent->client->ps.eFlags = entityFlags_t::EF_NONE;
    ent->s.eFlags = entityFlags_t::EF_NONE;
    ent->client->ps.eFlags2 = entityFlags2_t::EF2_NONE;
    ent->s.eFlags2 = entityFlags2_t::EF2_NONE;
    ent->s.eType = entityType_t::ET_GENERAL;
    ent->s.modelindex = 0;
    ent->s.loopSound = 0;
    ent->s.loopIsSoundset = false;
    ent->s.event = 0;
    ent->r.contents = contentsFlags_t::CONTENTS_NONE;
}

/*
==================
FindIntermissionPoint

This is also used for spectator spawns
==================
*/
extern bool gSiegeRoundBegun;
extern bool gSiegeRoundEnded;
extern team_t gSiegeRoundWinningTeam;
void FindIntermissionPoint(void)
{
    gentity_t* ent = nullptr;
    gentity_t* target;
    vec3_t dir;

    // find the intermission spot
    if (level.gametype == gametype_t::GT_SIEGE && level.intermissiontime && level.intermissiontime <= level.time && gSiegeRoundEnded) {
        if (gSiegeRoundWinningTeam == SIEGETEAM_TEAM1) {
            ent = G_Find(nullptr, FOFS(classname), "info_player_intermission_red");
            if (ent && ent->target2) {
                G_UseTargets2(ent, ent, ent->target2);
            }
        }
        else if (gSiegeRoundWinningTeam == SIEGETEAM_TEAM2) {
            ent = G_Find(nullptr, FOFS(classname), "info_player_intermission_blue");
            if (ent && ent->target2) {
                G_UseTargets2(ent, ent, ent->target2);
            }
        }
    }
    if (!ent) {
        ent = G_Find(nullptr, FOFS(classname), "info_player_intermission");
    }
    if (!ent) { // the map creator forgot to put in an intermission point...
        SelectSpawnPoint(vec3_origin, level.intermission_origin, level.intermission_angle, team_t::TEAM_SPECTATOR, false);
    }
    else {
        VectorCopy(ent->s.origin, level.intermission_origin);
        VectorCopy(ent->s.angles, level.intermission_angle);
        // if it has a target, look towards it
        if (ent->target) {
            target = G_PickTarget(ent->target);
            if (target) {
                VectorSubtract(target->s.origin, level.intermission_origin, dir);
                vectoangles(dir, level.intermission_angle);
            }
        }
    }
}

bool DuelLimitHit(void);

/*
==================
BeginIntermission
==================
*/
void BeginIntermission(void)
{
    int i;
    gentity_t* client;

    if (level.intermissiontime) {
        return; // already active
    }

    // if in tournament mode, change the wins / losses
    if (level.gametype == gametype_t::GT_DUEL || level.gametype == gametype_t::GT_POWERDUEL) {
        trap->SetConfigstring(CS_CLIENT_DUELWINNER, "-1");

        if (level.gametype != gametype_t::GT_POWERDUEL) {
            AdjustTournamentScores();
        }
        if (DuelLimitHit()) {
            gDuelExit = true;
        }
        else {
            gDuelExit = false;
        }
    }

    level.intermissiontime = level.time;

    // move all clients to the intermission point
    for (i = 0; i < level.maxclients; i++) {
        client = g_entities + i;
        if (!client->inuse)
            continue;
        // respawn if dead
        if (client->health <= 0) {
            if (level.gametype != gametype_t::GT_POWERDUEL || !client->client ||
                client->client->sess.sessionTeam != team_t::TEAM_SPECTATOR) { // don't respawn spectators in powerduel or it will mess the line order all up
                ClientRespawn(client);
            }
        }
        MoveClientToIntermission(client);
    }

    // send the current scoring to all clients
    SendScoreboardMessageToAllClients();
}

bool DuelLimitHit(void)
{
    int i;
    gclient_t* cl;

    for (i = 0; i < sv_maxclients.integer; i++) {
        cl = level.clients + i;
        if (cl->pers.connected != clientConnected_t::CON_CONNECTED) {
            continue;
        }

        if (duel_fraglimit.integer && cl->sess.wins >= duel_fraglimit.integer) {
            return true;
        }
    }

    return false;
}

void DuelResetWinsLosses(void)
{
    int i;
    gclient_t* cl;

    for (i = 0; i < sv_maxclients.integer; i++) {
        cl = level.clients + i;
        if (cl->pers.connected != clientConnected_t::CON_CONNECTED) {
            continue;
        }

        cl->sess.wins = 0;
        cl->sess.losses = 0;
    }
}

/*
=============
ExitLevel

When the intermission has been exited, the server is either killed
or moved to a new level based on the "nextmap" cvar

=============
*/
extern void SiegeDoTeamAssign(void);  // g_saga.cpp
extern siegePers_t g_siegePersistant; // g_saga.cpp
void ExitLevel(void)
{
    int i;
    gclient_t* cl;

    // if we are running a tournament map, kick the loser to spectator status,
    // which will automatically grab the next spectator and restart
    if (level.gametype == gametype_t::GT_DUEL || level.gametype == gametype_t::GT_POWERDUEL) {
        if (!DuelLimitHit()) {
            if (!level.restarted) {
                trap->SendConsoleCommand(cbufExec_t::EXEC_APPEND, "map_restart 0\n");
                level.restarted = true;
                level.changemap = nullptr;
                level.intermissiontime = 0;
            }
            return;
        }

        DuelResetWinsLosses();
    }

    if (level.gametype == gametype_t::GT_SIEGE && g_siegeTeamSwitch.integer && g_siegePersistant.beatingTime) { // restart same map...
        trap->SendConsoleCommand(cbufExec_t::EXEC_APPEND, "map_restart 0\n");
    }
    else {
        trap->SendConsoleCommand(cbufExec_t::EXEC_APPEND, "vstr nextmap\n");
    }
    level.changemap = nullptr;
    level.intermissiontime = 0;

    if (level.gametype == gametype_t::GT_SIEGE && g_siegeTeamSwitch.integer) { // switch out now
        SiegeDoTeamAssign();
    }

    // reset all the scores so we don't enter the intermission again
    level.teamScores[team_t::TEAM_RED] = 0;
    level.teamScores[team_t::TEAM_BLUE] = 0;
    for (i = 0; i < sv_maxclients.integer; i++) {
        cl = level.clients + i;
        if (cl->pers.connected != clientConnected_t::CON_CONNECTED) {
            continue;
        }
        cl->ps.persistant[persEnum_t::PERS_SCORE] = 0;
    }

    // we need to do this here before chaning to CON_CONNECTING
    G_WriteSessionData();

    // change all client states to connecting, so the early players into the
    // next level will know the others aren't done reconnecting
    for (i = 0; i < sv_maxclients.integer; i++) {
        if (level.clients[i].pers.connected == clientConnected_t::CON_CONNECTED) {
            level.clients[i].pers.connected = clientConnected_t::CON_CONNECTING;
        }
    }
}

/*
=================
G_LogPrintf

Print to the logfile with a time stamp if it is open
=================
*/
void G_VLogPrintln(fmt::string_view fmt, fmt::format_args args)
{
    char string[1024] = {0};
    int mins, seconds, msec, l;

    msec = level.time - level.startTime;

    seconds = msec / 1000;
    mins = seconds / 60;
    seconds %= 60;
    //	msec %= 1000;

    Q_FormatTo(string, "{}:{:02} ", mins, seconds);

    l = strlen(string);

    Q_VFormatToCut(std::span(string + l, sizeof(string) - l), fmt, args);
    Q_strcat(string, sizeof(string), "\n");

    if (dedicated.integer)
        Q_Print("{}", string + l);

    if (!level.logFile)
        return;

    trap->FS_Write(string, strlen(string), level.logFile);
}
/*
=================
G_SecurityLogPrintf

Print to the security logfile with a time stamp if it is open
=================
*/
void G_VSecurityLogPrintln(fmt::string_view fmt, fmt::format_args args)
{
    char string[1024] = {0};
    time_t rawtime;
    int timeLen = 0;

    time(&rawtime);
    localtime(&rawtime);
    strftime(string, sizeof(string), "[%Y-%m-%d] [%H:%M:%S] ", gmtime(&rawtime));
    timeLen = strlen(string);

    Q_VFormatToCut(std::span(string + timeLen, sizeof(string) - timeLen), fmt, args);
    Q_strcat(string, sizeof(string), "\n");

    if (dedicated.integer)
        Q_Print("{}", string + timeLen);

    if (!level.security.log)
        return;

    trap->FS_Write(string, strlen(string), level.security.log);
}

/*
================
LogExit

Append information about this game to the log file
================
*/
void LogExit(const char* string)
{
    int i, numSorted;
    gclient_t* cl;
    //	bool		won = true;
    G_LogPrintln("Exit: {}", string);

    level.intermissionQueued = level.time;

    // this will keep the clients from playing any voice sounds
    // that will get cut off when the queued intermission starts
    trap->SetConfigstring(CS_INTERMISSION, "1");

    // don't send more than 32 scores (FIXME?)
    numSorted = level.numConnectedClients;
    if (numSorted > 32) {
        numSorted = 32;
    }

    if (level.gametype >= gametype_t::GT_TEAM) {
        G_LogPrintln("red:{}  blue:{}", level.teamScores[team_t::TEAM_RED], level.teamScores[team_t::TEAM_BLUE]);
    }

    for (i = 0; i < numSorted; i++) {
        int ping;

        cl = &level.clients[level.sortedClients[i]];

        if (cl->sess.sessionTeam == team_t::TEAM_SPECTATOR) {
            continue;
        }
        if (cl->pers.connected == clientConnected_t::CON_CONNECTING) {
            continue;
        }

        ping = cl->ps.ping < 999 ? cl->ps.ping : 999;

        if (level.gametype >= gametype_t::GT_TEAM) {
            G_LogPrintln("({}) score: {}  ping: {}  client: [{}] {} \"{}^7\"", TeamName(PS_Team(cl->ps)), cl->ps.persistant[persEnum_t::PERS_SCORE], ping,
                         cl->pers.guid, level.sortedClients[i], cl->pers.netname);
        }
        else {
            G_LogPrintln("score: {}  ping: {}  client: [{}] {} \"{}^7\"", cl->ps.persistant[persEnum_t::PERS_SCORE], ping, cl->pers.guid,
                         level.sortedClients[i], cl->pers.netname);
        }
        //		if (g_singlePlayer.integer && (level.gametype == gametype_t::GT_DUEL || level.gametype == gametype_t::GT_POWERDUEL)) {
        //			if (Any( g_entities[cl - level.clients].r.svFlags & svFlags_t::SVF_BOT ) && cl->ps.persistant[persEnum_t::PERS_RANK] == 0) {
        //				won = false;
        //			}
        //		}
    }

    // yeah.. how about not.
    /*
    if (g_singlePlayer.integer) {
        if (level.gametype >= gametype_t::GT_CTF) {
            won = level.teamScores[team_t::TEAM_RED] > level.teamScores[team_t::TEAM_BLUE];
        }
        trap->SendConsoleCommand( cbufExec_t::EXEC_APPEND, (won) ? "spWin\n" : "spLose\n" );
    }
    */
}

bool gDidDuelStuff = false; // gets reset on game reinit

/*
=================
CheckIntermissionExit

The level will stay at the intermission for a minimum of 5 seconds
If all players wish to continue, the level will then exit.
If one or more players have not acknowledged the continue, the game will
wait 10 seconds before going on.
=================
*/
void CheckIntermissionExit(void)
{
    int ready, notReady;
    int i;
    gclient_t* cl;
    int readyMask;

    // see which players are ready
    ready = 0;
    notReady = 0;
    readyMask = 0;
    for (i = 0; i < sv_maxclients.integer; i++) {
        cl = level.clients + i;
        if (cl->pers.connected != clientConnected_t::CON_CONNECTED) {
            continue;
        }
        if (Any(g_entities[i].r.svFlags & svFlags_t::SVF_BOT)) {
            continue;
        }

        if (cl->readyToExit) {
            ready++;
            if (i < 16) {
                readyMask |= 1 << i;
            }
        }
        else {
            notReady++;
        }
    }

    if ((level.gametype == gametype_t::GT_DUEL || level.gametype == gametype_t::GT_POWERDUEL) && !gDidDuelStuff &&
        (level.time > level.intermissiontime + 2000)) {
        gDidDuelStuff = true;

        if (g_austrian.integer && level.gametype != gametype_t::GT_POWERDUEL) {
            G_LogPrintln("Duel Results:");
            // G_LogPrintln("Duel Time: {}", level.time);
            G_LogPrintln("winner: {}, score: {}, wins/losses: {}/{}", level.clients[level.sortedClients[0]].pers.netname,
                         level.clients[level.sortedClients[0]].ps.persistant[persEnum_t::PERS_SCORE], level.clients[level.sortedClients[0]].sess.wins,
                         level.clients[level.sortedClients[0]].sess.losses);
            G_LogPrintln("loser: {}, score: {}, wins/losses: {}/{}", level.clients[level.sortedClients[1]].pers.netname,
                         level.clients[level.sortedClients[1]].ps.persistant[persEnum_t::PERS_SCORE], level.clients[level.sortedClients[1]].sess.wins,
                         level.clients[level.sortedClients[1]].sess.losses);
        }
        // if we are running a tournament map, kick the loser to spectator status,
        // which will automatically grab the next spectator and restart
        if (!DuelLimitHit()) {
            if (level.gametype == gametype_t::GT_POWERDUEL) {
                RemovePowerDuelLosers();
                AddPowerDuelPlayers();
            }
            else {
                if (level.clients[level.sortedClients[0]].ps.persistant[persEnum_t::PERS_SCORE] ==
                        level.clients[level.sortedClients[1]].ps.persistant[persEnum_t::PERS_SCORE] &&
                    level.clients[level.sortedClients[0]].pers.connected == clientConnected_t::CON_CONNECTED &&
                    level.clients[level.sortedClients[1]].pers.connected == clientConnected_t::CON_CONNECTED) {
                    RemoveDuelDrawLoser();
                }
                else {
                    RemoveTournamentLoser();
                }
                AddTournamentPlayer();
            }

            if (g_austrian.integer) {
                if (level.gametype == gametype_t::GT_POWERDUEL) {
                    G_LogPrintln("Power Duel Initiated: {} {}/{} vs {} {}/{} and {} {}/{}, kill limit: {}", level.clients[level.sortedClients[0]].pers.netname,
                                 level.clients[level.sortedClients[0]].sess.wins, level.clients[level.sortedClients[0]].sess.losses,
                                 level.clients[level.sortedClients[1]].pers.netname, level.clients[level.sortedClients[1]].sess.wins,
                                 level.clients[level.sortedClients[1]].sess.losses, level.clients[level.sortedClients[2]].pers.netname,
                                 level.clients[level.sortedClients[2]].sess.wins, level.clients[level.sortedClients[2]].sess.losses, fraglimit.integer);
                }
                else {
                    G_LogPrintln("Duel Initiated: {} {}/{} vs {} {}/{}, kill limit: {}", level.clients[level.sortedClients[0]].pers.netname,
                                 level.clients[level.sortedClients[0]].sess.wins, level.clients[level.sortedClients[0]].sess.losses,
                                 level.clients[level.sortedClients[1]].pers.netname, level.clients[level.sortedClients[1]].sess.wins,
                                 level.clients[level.sortedClients[1]].sess.losses, fraglimit.integer);
                }
            }

            if (level.gametype == gametype_t::GT_POWERDUEL) {
                if (level.numPlayingClients >= 3 && level.numNonSpectatorClients >= 3) {
                    trap->SetConfigstring(CS_CLIENT_DUELISTS,
                                          Q_Format("{}|{}|{}", level.sortedClients[0], level.sortedClients[1], level.sortedClients[2]).c_str());
                    trap->SetConfigstring(CS_CLIENT_DUELWINNER, "-1");
                }
            }
            else {
                if (level.numPlayingClients >= 2) {
                    trap->SetConfigstring(CS_CLIENT_DUELISTS, Q_Format("{}|{}", level.sortedClients[0], level.sortedClients[1]).c_str());
                    trap->SetConfigstring(CS_CLIENT_DUELWINNER, "-1");
                }
            }

            return;
        }

        if (g_austrian.integer && level.gametype != gametype_t::GT_POWERDUEL) {
            G_LogPrintln("Duel Tournament Winner: {} wins/losses: {}/{}", level.clients[level.sortedClients[0]].pers.netname,
                         level.clients[level.sortedClients[0]].sess.wins, level.clients[level.sortedClients[0]].sess.losses);
        }

        if (level.gametype == gametype_t::GT_POWERDUEL) {
            RemovePowerDuelLosers();
            AddPowerDuelPlayers();

            if (level.numPlayingClients >= 3 && level.numNonSpectatorClients >= 3) {
                trap->SetConfigstring(CS_CLIENT_DUELISTS, Q_Format("{}|{}|{}", level.sortedClients[0], level.sortedClients[1], level.sortedClients[2]).c_str());
                trap->SetConfigstring(CS_CLIENT_DUELWINNER, "-1");
            }
        }
        else {
            // this means we hit the duel limit so reset the wins/losses
            // but still push the loser to the back of the line, and retain the order for
            // the map change
            if (level.clients[level.sortedClients[0]].ps.persistant[persEnum_t::PERS_SCORE] ==
                    level.clients[level.sortedClients[1]].ps.persistant[persEnum_t::PERS_SCORE] &&
                level.clients[level.sortedClients[0]].pers.connected == clientConnected_t::CON_CONNECTED &&
                level.clients[level.sortedClients[1]].pers.connected == clientConnected_t::CON_CONNECTED) {
                RemoveDuelDrawLoser();
            }
            else {
                RemoveTournamentLoser();
            }

            AddTournamentPlayer();

            if (level.numPlayingClients >= 2) {
                trap->SetConfigstring(CS_CLIENT_DUELISTS, Q_Format("{}|{}", level.sortedClients[0], level.sortedClients[1]).c_str());
                trap->SetConfigstring(CS_CLIENT_DUELWINNER, "-1");
            }
        }
    }

    if ((level.gametype == gametype_t::GT_DUEL || level.gametype == gametype_t::GT_POWERDUEL) &&
        !gDuelExit) {                                     // in duel, we have different behaviour for between-round intermissions
        if (level.time > level.intermissiontime + 4000) { // automatically go to next after 4 seconds
            ExitLevel();
            return;
        }

        for (i = 0; i < sv_maxclients.integer; i++) { // being in a "ready" state is not necessary here, so clear it for everyone
                                                      // yes, I also thinking holding this in a ps value uniquely for each player
                                                      // is bad and wrong, but it wasn't my idea.
            cl = level.clients + i;
            if (cl->pers.connected != clientConnected_t::CON_CONNECTED) {
                continue;
            }
            cl->ps.stats[statIndex_t::STAT_CLIENTS_READY] = 0;
        }
        return;
    }

    // copy the readyMask to each player's stats so
    // it can be displayed on the scoreboard
    for (i = 0; i < sv_maxclients.integer; i++) {
        cl = level.clients + i;
        if (cl->pers.connected != clientConnected_t::CON_CONNECTED) {
            continue;
        }
        cl->ps.stats[statIndex_t::STAT_CLIENTS_READY] = readyMask;
    }

    // never exit in less than five seconds
    if (level.time < level.intermissiontime + 5000) {
        return;
    }

    if (d_noIntermissionWait.integer) { // don't care who wants to go, just go.
        ExitLevel();
        return;
    }

    // if nobody wants to go, clear timer
    if (!ready) {
        level.readyToExit = false;
        return;
    }

    // if everyone wants to go, go now
    if (!notReady) {
        ExitLevel();
        return;
    }

    // the first person to ready starts the ten second timeout
    if (!level.readyToExit) {
        level.readyToExit = true;
        level.exitTime = level.time;
    }

    // if we have waited ten seconds since at least one player
    // wanted to exit, go ahead
    if (level.time < level.exitTime + 10000) {
        return;
    }

    ExitLevel();
}

/*
=============
ScoreIsTied
=============
*/
bool ScoreIsTied(void)
{
    int a, b;

    if (level.numPlayingClients < 2) {
        return false;
    }

    if (level.gametype >= gametype_t::GT_TEAM) {
        return level.teamScores[team_t::TEAM_RED] == level.teamScores[team_t::TEAM_BLUE];
    }

    a = level.clients[level.sortedClients[0]].ps.persistant[persEnum_t::PERS_SCORE];
    b = level.clients[level.sortedClients[1]].ps.persistant[persEnum_t::PERS_SCORE];

    return a == b;
}

/*
=================
CheckExitRules

There will be a delay between the time the exit is qualified for
and the time everyone is moved to the intermission spot, so you
can see the last frag.
=================
*/
bool g_endPDuel = false;
void CheckExitRules(void)
{
    int i;
    gclient_t* cl;
    const char* sKillLimit;
    bool printLimit = true;
    // if at the intermission, wait for all non-bots to
    // signal ready, then go to next level
    if (level.intermissiontime) {
        CheckIntermissionExit();
        return;
    }

    if (gDoSlowMoDuel) { // don't go to intermission while in slow motion
        return;
    }

    if (gEscaping) {
        int numLiveClients = 0;

        for (i = 0; i < MAX_CLIENTS; i++) {
            if (g_entities[i].inuse && g_entities[i].client && g_entities[i].health > 0) {
                if (g_entities[i].client->sess.sessionTeam != team_t::TEAM_SPECTATOR && !Any(g_entities[i].client->ps.pm_flags & pmoveFlags_t::PMF_FOLLOW)) {
                    numLiveClients++;
                }
            }
        }
        if (gEscapeTime < level.time) {
            gEscaping = false;
            LogExit("Escape time ended.");
            return;
        }
        if (!numLiveClients) {
            gEscaping = false;
            LogExit("Everyone failed to escape.");
            return;
        }
    }

    if (level.intermissionQueued) {
        // int time = (g_singlePlayer.integer) ? SP_INTERMISSION_DELAY_TIME : INTERMISSION_DELAY_TIME;
        int time = INTERMISSION_DELAY_TIME;
        if (level.time - level.intermissionQueued >= time) {
            level.intermissionQueued = 0;
            BeginIntermission();
        }
        return;
    }

    /*
    if (level.gametype == gametype_t::GT_POWERDUEL)
    {
        if (level.numPlayingClients < 3)
        {
            if (!level.intermissiontime)
            {
                if (d_powerDuelPrint.integer)
                {
                    Q_Println("POWERDUEL WIN CONDITION: Duel forfeit (1)");
                }
                LogExit("Duel forfeit.");
                return;
            }
        }
    }
    */

    // check for sudden death
    if (level.gametype != gametype_t::GT_SIEGE) {
        if (ScoreIsTied()) {
            // always wait for sudden death
            if ((level.gametype != gametype_t::GT_DUEL) || !timelimit.value) {
                if (level.gametype != gametype_t::GT_POWERDUEL) {
                    return;
                }
            }
        }
    }

    if (level.gametype != gametype_t::GT_SIEGE) {
        if (timelimit.value > 0.0f && !level.warmupTime) {
            if (level.time - level.startTime >= timelimit.value * 60000) {
                //				trap->SendServerCommand(-1, "print \"Timelimit hit.\n\"");
                trap->SendServerCommand(-1, Q_Format("print \"{}.\n\"", G_GetStringEdString("MP_SVGAME", "TIMELIMIT_HIT")).c_str());
                if (d_powerDuelPrint.integer) {
                    Q_Println("POWERDUEL WIN CONDITION: Timelimit hit (1)");
                }
                LogExit("Timelimit hit.");
                return;
            }
        }
    }

    if (level.gametype == gametype_t::GT_POWERDUEL && level.numPlayingClients >= 3) {
        if (g_endPDuel) {
            g_endPDuel = false;
            LogExit("Powerduel ended.");
        }

        // yeah, this stuff was completely insane.
        /*
        int duelists[3];
        duelists[0] = level.sortedClients[0];
        duelists[1] = level.sortedClients[1];
        duelists[2] = level.sortedClients[2];

        if (duelists[0] != -1 &&
            duelists[1] != -1 &&
            duelists[2] != -1)
        {
            if (!g_entities[duelists[0]].inuse ||
                !g_entities[duelists[0]].client ||
                g_entities[duelists[0]].client->ps.stats[statIndex_t::STAT_HEALTH] <= 0 ||
                g_entities[duelists[0]].client->sess.sessionTeam != team_t::TEAM_FREE)
            { //The lone duelist lost, give the other two wins (if applicable) and him a loss
                if (g_entities[duelists[0]].inuse &&
                    g_entities[duelists[0]].client)
                {
                    g_entities[duelists[0]].client->sess.losses++;
                    ClientUserinfoChanged(duelists[0]);
                }
                if (g_entities[duelists[1]].inuse &&
                    g_entities[duelists[1]].client)
                {
                    if (g_entities[duelists[1]].client->ps.stats[statIndex_t::STAT_HEALTH] > 0 &&
                        g_entities[duelists[1]].client->sess.sessionTeam == team_t::TEAM_FREE)
                    {
                        g_entities[duelists[1]].client->sess.wins++;
                    }
                    else
                    {
                        g_entities[duelists[1]].client->sess.losses++;
                    }
                    ClientUserinfoChanged(duelists[1]);
                }
                if (g_entities[duelists[2]].inuse &&
                    g_entities[duelists[2]].client)
                {
                    if (g_entities[duelists[2]].client->ps.stats[statIndex_t::STAT_HEALTH] > 0 &&
                        g_entities[duelists[2]].client->sess.sessionTeam == team_t::TEAM_FREE)
                    {
                        g_entities[duelists[2]].client->sess.wins++;
                    }
                    else
                    {
                        g_entities[duelists[2]].client->sess.losses++;
                    }
                    ClientUserinfoChanged(duelists[2]);
                }

                //Will want to parse indecies for two out at some point probably
                trap->SetConfigstring ( CS_CLIENT_DUELWINNER, Q_Format("{}", duelists[1]).c_str() );

                if (d_powerDuelPrint.integer)
                {
                    Q_Println("POWERDUEL WIN CONDITION: Coupled duelists won (1)");
                }
                LogExit( "Coupled duelists won." );
                gDuelExit = false;
            }
            else if ((!g_entities[duelists[1]].inuse ||
                !g_entities[duelists[1]].client ||
                g_entities[duelists[1]].client->sess.sessionTeam != team_t::TEAM_FREE ||
                g_entities[duelists[1]].client->ps.stats[statIndex_t::STAT_HEALTH] <= 0) &&
                (!g_entities[duelists[2]].inuse ||
                !g_entities[duelists[2]].client ||
                g_entities[duelists[2]].client->sess.sessionTeam != team_t::TEAM_FREE ||
                g_entities[duelists[2]].client->ps.stats[statIndex_t::STAT_HEALTH] <= 0))
            { //the coupled duelists lost, give the lone duelist a win (if applicable) and the couple both losses
                if (g_entities[duelists[1]].inuse &&
                    g_entities[duelists[1]].client)
                {
                    g_entities[duelists[1]].client->sess.losses++;
                    ClientUserinfoChanged(duelists[1]);
                }
                if (g_entities[duelists[2]].inuse &&
                    g_entities[duelists[2]].client)
                {
                    g_entities[duelists[2]].client->sess.losses++;
                    ClientUserinfoChanged(duelists[2]);
                }

                if (g_entities[duelists[0]].inuse &&
                    g_entities[duelists[0]].client &&
                    g_entities[duelists[0]].client->ps.stats[statIndex_t::STAT_HEALTH] > 0 &&
                    g_entities[duelists[0]].client->sess.sessionTeam == team_t::TEAM_FREE)
                {
                    g_entities[duelists[0]].client->sess.wins++;
                    ClientUserinfoChanged(duelists[0]);
                }

                trap->SetConfigstring ( CS_CLIENT_DUELWINNER, Q_Format("{}", duelists[0]).c_str() );

                if (d_powerDuelPrint.integer)
                {
                    Q_Println("POWERDUEL WIN CONDITION: Lone duelist won (1)");
                }
                LogExit( "Lone duelist won." );
                gDuelExit = false;
            }
        }
        */
        return;
    }

    if (level.numPlayingClients < 2) {
        return;
    }

    if (level.gametype == gametype_t::GT_DUEL || level.gametype == gametype_t::GT_POWERDUEL) {
        if (fraglimit.integer > 1) {
            sKillLimit = "Kill limit hit.";
        }
        else {
            sKillLimit = "";
            printLimit = false;
        }
    }
    else {
        sKillLimit = "Kill limit hit.";
    }
    if (level.gametype < gametype_t::GT_SIEGE && fraglimit.integer) {
        if (level.teamScores[team_t::TEAM_RED] >= fraglimit.integer) {
            trap->SendServerCommand(-1, Q_Format("print \"Red {}\n\"", G_GetStringEdString("MP_SVGAME", "HIT_THE_KILL_LIMIT")).c_str());
            if (d_powerDuelPrint.integer) {
                Q_Println("POWERDUEL WIN CONDITION: Kill limit (1)");
            }
            LogExit(sKillLimit);
            return;
        }

        if (level.teamScores[team_t::TEAM_BLUE] >= fraglimit.integer) {
            trap->SendServerCommand(-1, Q_Format("print \"Blue {}\n\"", G_GetStringEdString("MP_SVGAME", "HIT_THE_KILL_LIMIT")).c_str());
            if (d_powerDuelPrint.integer) {
                Q_Println("POWERDUEL WIN CONDITION: Kill limit (2)");
            }
            LogExit(sKillLimit);
            return;
        }

        for (i = 0; i < sv_maxclients.integer; i++) {
            cl = level.clients + i;
            if (cl->pers.connected != clientConnected_t::CON_CONNECTED) {
                continue;
            }
            if (cl->sess.sessionTeam != team_t::TEAM_FREE) {
                continue;
            }

            if ((level.gametype == gametype_t::GT_DUEL || level.gametype == gametype_t::GT_POWERDUEL) && duel_fraglimit.integer &&
                cl->sess.wins >= duel_fraglimit.integer) {
                if (d_powerDuelPrint.integer) {
                    Q_Println("POWERDUEL WIN CONDITION: Duel limit hit (1)");
                }
                LogExit("Duel limit hit.");
                gDuelExit = true;
                trap->SendServerCommand(-1, Q_Format("print \"{}" S_COLOR_WHITE " hit the win limit.\n\"", cl->pers.netname).c_str());
                return;
            }

            if (cl->ps.persistant[persEnum_t::PERS_SCORE] >= fraglimit.integer) {
                if (d_powerDuelPrint.integer) {
                    Q_Println("POWERDUEL WIN CONDITION: Kill limit (3)");
                }
                LogExit(sKillLimit);
                gDuelExit = false;
                if (printLimit) {
                    trap->SendServerCommand(
                        -1, Q_Format("print \"{}" S_COLOR_WHITE " {}.\n\"", cl->pers.netname, G_GetStringEdString("MP_SVGAME", "HIT_THE_KILL_LIMIT")).c_str());
                }
                return;
            }
        }
    }

    if (level.gametype >= gametype_t::GT_CTF && capturelimit.integer) {

        if (level.teamScores[team_t::TEAM_RED] >= capturelimit.integer) {
            trap->SendServerCommand(-1, Q_Format("print \"{} \"", G_GetStringEdString("MP_SVGAME", "PRINTREDTEAM")).c_str());
            trap->SendServerCommand(-1, Q_Format("print \"{}.\n\"", G_GetStringEdString("MP_SVGAME", "HIT_CAPTURE_LIMIT")).c_str());
            LogExit("Capturelimit hit.");
            return;
        }

        if (level.teamScores[team_t::TEAM_BLUE] >= capturelimit.integer) {
            trap->SendServerCommand(-1, Q_Format("print \"{} \"", G_GetStringEdString("MP_SVGAME", "PRINTBLUETEAM")).c_str());
            trap->SendServerCommand(-1, Q_Format("print \"{}.\n\"", G_GetStringEdString("MP_SVGAME", "HIT_CAPTURE_LIMIT")).c_str());
            LogExit("Capturelimit hit.");
            return;
        }
    }
}

/*
========================================================================

FUNCTIONS CALLED EVERY FRAME

========================================================================
*/

void G_RemoveDuelist(duelTeam_t team)
{
    int i = 0;
    gentity_t* ent;
    while (i < MAX_CLIENTS) {
        ent = &g_entities[i];

        if (ent->inuse && ent->client && ent->client->sess.sessionTeam != team_t::TEAM_SPECTATOR && ent->client->sess.duelTeam == team) {
            SetTeam(ent, "s");
        }
        i++;
    }
}

/*
=============
CheckTournament

Once a frame, check for changes in tournament player state
=============
*/
int g_duelPrintTimer = 0;
void CheckTournament(void)
{
    // check because we run 3 game frames before calling Connect and/or ClientBegin
    // for clients on a map_restart
    //	if ( level.numPlayingClients == 0 && (level.gametype != gametype_t::GT_POWERDUEL) ) {
    //		return;
    //	}

    if (level.gametype == gametype_t::GT_POWERDUEL) {
        if (level.numPlayingClients >= 3 && level.numNonSpectatorClients >= 3) {
            trap->SetConfigstring(CS_CLIENT_DUELISTS, Q_Format("{}|{}|{}", level.sortedClients[0], level.sortedClients[1], level.sortedClients[2]).c_str());
        }
    }
    else {
        if (level.numPlayingClients >= 2) {
            trap->SetConfigstring(CS_CLIENT_DUELISTS, Q_Format("{}|{}", level.sortedClients[0], level.sortedClients[1]).c_str());
        }
    }

    if (level.gametype == gametype_t::GT_DUEL) {
        // pull in a spectator if needed
        if (level.numPlayingClients < 2 && !level.intermissiontime && !level.intermissionQueued) {
            AddTournamentPlayer();

            if (level.numPlayingClients >= 2) {
                trap->SetConfigstring(CS_CLIENT_DUELISTS, Q_Format("{}|{}", level.sortedClients[0], level.sortedClients[1]).c_str());
            }
        }

        if (level.numPlayingClients >= 2) {
            // nmckenzie: DUEL_HEALTH
            if (g_showDuelHealths.integer >= 1) {
                playerState_t *ps1, *ps2;
                ps1 = &level.clients[level.sortedClients[0]].ps;
                ps2 = &level.clients[level.sortedClients[1]].ps;
                trap->SetConfigstring(CS_CLIENT_DUELHEALTHS,
                                      Q_Format("{}|{}|!", ps1->stats[statIndex_t::STAT_HEALTH], ps2->stats[statIndex_t::STAT_HEALTH]).c_str());
            }
        }

        // rww - It seems we have decided there will be no warmup in duel.
        // if (!g_warmup.integer)
        { // don't care about any of this stuff then, just add people and leave me alone
            level.warmupTime = 0;
            return;
        }
#if 0
		// if we don't have two players, go back to "waiting for players"
		if ( level.numPlayingClients != 2 ) {
			if ( level.warmupTime != -1 ) {
				level.warmupTime = -1;
				trap->SetConfigstring( CS_WARMUP, Q_Format("{}", level.warmupTime).c_str() );
				G_LogPrintln("Warmup:");
			}
			return;
		}

		if ( level.warmupTime == 0 ) {
			return;
		}

		// if the warmup is changed at the console, restart it
		if ( g_warmup.modificationCount != level.warmupModificationCount ) {
			level.warmupModificationCount = g_warmup.modificationCount;
			level.warmupTime = -1;
		}

		// if all players have arrived, start the countdown
		if ( level.warmupTime < 0 ) {
			if ( level.numPlayingClients == 2 ) {
				// fudge by -1 to account for extra delays
				level.warmupTime = level.time + ( g_warmup.integer - 1 ) * 1000;

				if (level.warmupTime < (level.time + 3000))
				{ //rww - this is an unpleasent hack to keep the level from resetting completely on the client (this happens when two map_restarts are issued rapidly)
					level.warmupTime = level.time + 3000;
				}
				trap->SetConfigstring( CS_WARMUP, Q_Format("{}", level.warmupTime).c_str() );
			}
			return;
		}

		// if the warmup time has counted down, restart
		if ( level.time > level.warmupTime ) {
			level.warmupTime += 10000;
			trap->Cvar_Set( "g_restarted", "1" );
			trap->SendConsoleCommand( cbufExec_t::EXEC_APPEND, "map_restart 0\n" );
			level.restarted = true;
			return;
		}
#endif
    }
    else if (level.gametype == gametype_t::GT_POWERDUEL) {
        if (level.numPlayingClients < 2) { // hmm, ok, pull more in.
            g_dontFrickinCheck = false;
        }

        if (level.numPlayingClients > 3) { // umm..yes..lets take care of that then.
            int lone = 0, dbl = 0;

            G_PowerDuelCount(&lone, &dbl, false);
            if (lone > 1) {
                G_RemoveDuelist(duelTeam_t::DUELTEAM_LONE);
            }
            else if (dbl > 2) {
                G_RemoveDuelist(duelTeam_t::DUELTEAM_DOUBLE);
            }
        }
        else if (level.numPlayingClients < 3) { // hmm, someone disconnected or something and we need em
            int lone = 0, dbl = 0;

            G_PowerDuelCount(&lone, &dbl, false);
            if (lone < 1) {
                g_dontFrickinCheck = false;
            }
            else if (dbl < 1) {
                g_dontFrickinCheck = false;
            }
        }

        // pull in a spectator if needed
        if (level.numPlayingClients < 3 && !g_dontFrickinCheck) {
            AddPowerDuelPlayers();

            if (level.numPlayingClients >= 3 && G_CanResetDuelists()) {
                gentity_t* te = G_TempEntity(vec3_origin, entity_event_t::EV_GLOBAL_DUEL);
                te->r.svFlags |= svFlags_t::SVF_BROADCAST;
                // this is really pretty nasty, but..
                te->s.otherEntityNum = level.sortedClients[0];
                te->s.otherEntityNum2 = level.sortedClients[1];
                te->s.groundEntityNum = level.sortedClients[2];

                trap->SetConfigstring(CS_CLIENT_DUELISTS, Q_Format("{}|{}|{}", level.sortedClients[0], level.sortedClients[1], level.sortedClients[2]).c_str());
                G_ResetDuelists();

                g_dontFrickinCheck = true;
            }
            else if (level.numPlayingClients > 0 || level.numConnectedClients > 0) {
                if (g_duelPrintTimer < level.time) { // print once every 10 seconds
                    int lone = 0, dbl = 0;

                    G_PowerDuelCount(&lone, &dbl, true);
                    if (lone < 1) {
                        trap->SendServerCommand(-1, Q_Format("cp \"{}\n\"", G_GetStringEdString("MP_SVGAME", "DUELMORESINGLE")).c_str());
                    }
                    else {
                        trap->SendServerCommand(-1, Q_Format("cp \"{}\n\"", G_GetStringEdString("MP_SVGAME", "DUELMOREPAIRED")).c_str());
                    }
                    g_duelPrintTimer = level.time + 10000;
                }
            }

            if (level.numPlayingClients >= 3 && level.numNonSpectatorClients >= 3) { // pulled in a needed person
                if (G_CanResetDuelists()) {
                    gentity_t* te = G_TempEntity(vec3_origin, entity_event_t::EV_GLOBAL_DUEL);
                    te->r.svFlags |= svFlags_t::SVF_BROADCAST;
                    // this is really pretty nasty, but..
                    te->s.otherEntityNum = level.sortedClients[0];
                    te->s.otherEntityNum2 = level.sortedClients[1];
                    te->s.groundEntityNum = level.sortedClients[2];

                    trap->SetConfigstring(CS_CLIENT_DUELISTS,
                                          Q_Format("{}|{}|{}", level.sortedClients[0], level.sortedClients[1], level.sortedClients[2]).c_str());

                    if (g_austrian.integer) {
                        G_LogPrintln("Duel Initiated: {} {}/{} vs {} {}/{} and {} {}/{}, kill limit: {}", level.clients[level.sortedClients[0]].pers.netname,
                                     level.clients[level.sortedClients[0]].sess.wins, level.clients[level.sortedClients[0]].sess.losses,
                                     level.clients[level.sortedClients[1]].pers.netname, level.clients[level.sortedClients[1]].sess.wins,
                                     level.clients[level.sortedClients[1]].sess.losses, level.clients[level.sortedClients[2]].pers.netname,
                                     level.clients[level.sortedClients[2]].sess.wins, level.clients[level.sortedClients[2]].sess.losses, fraglimit.integer);
                    }
                    // trap->SendConsoleCommand( cbufExec_t::EXEC_APPEND, "map_restart 0\n" );
                    // FIXME: This seems to cause problems. But we'd like to reset things whenever a new opponent is set.
                }
            }
        }
        else { // if you have proper num of players then don't try to add again
            g_dontFrickinCheck = true;
        }

        level.warmupTime = 0;
        return;
    }
    else if (level.warmupTime != 0) {
        EnumArray<int, team_t, team_t::TEAM_NUM_TEAMS> counts;
        bool notEnough = false;

        if (level.gametype > gametype_t::GT_TEAM) {
            counts[team_t::TEAM_BLUE] = TeamCount(-1, team_t::TEAM_BLUE);
            counts[team_t::TEAM_RED] = TeamCount(-1, team_t::TEAM_RED);

            if (counts[team_t::TEAM_RED] < 1 || counts[team_t::TEAM_BLUE] < 1) {
                notEnough = true;
            }
        }
        else if (level.numPlayingClients < 2) {
            notEnough = true;
        }

        if (notEnough) {
            if (level.warmupTime != -1) {
                level.warmupTime = -1;
                trap->SetConfigstring(CS_WARMUP, Q_Format("{}", level.warmupTime).c_str());
                G_LogPrintln("Warmup:");
            }
            return; // still waiting for team members
        }

        if (level.warmupTime == 0) {
            return;
        }

        // if the warmup is changed at the console, restart it
        /*
        if ( g_warmup.modificationCount != level.warmupModificationCount ) {
            level.warmupModificationCount = g_warmup.modificationCount;
            level.warmupTime = -1;
        }
        */

        // if all players have arrived, start the countdown
        if (level.warmupTime < 0) {
            // fudge by -1 to account for extra delays
            if (g_warmup.integer > 1) {
                level.warmupTime = level.time + (g_warmup.integer - 1) * 1000;
            }
            else {
                level.warmupTime = 0;
            }
            trap->SetConfigstring(CS_WARMUP, Q_Format("{}", level.warmupTime).c_str());
            return;
        }

        // if the warmup time has counted down, restart
        if (level.time > level.warmupTime) {
            level.warmupTime += 10000;
            trap->Cvar_Set("g_restarted", "1");
            trap->Cvar_Update(&g_restarted);
            trap->SendConsoleCommand(cbufExec_t::EXEC_APPEND, "map_restart 0\n");
            level.restarted = true;
            return;
        }
    }
}

void G_KickAllBots(void)
{
    int i;
    gclient_t* cl;

    for (i = 0; i < sv_maxclients.integer; i++) {
        cl = level.clients + i;
        if (cl->pers.connected != clientConnected_t::CON_CONNECTED) {
            continue;
        }
        if (!Any(g_entities[i].r.svFlags & svFlags_t::SVF_BOT)) {
            continue;
        }
        trap->SendConsoleCommand(cbufExec_t::EXEC_INSERT, Q_Format("clientkick {}\n", i).c_str());
    }
}

/*
==================
CheckVote
==================
*/
void CheckVote(void)
{
    if (level.voteExecuteTime && level.voteExecuteTime < level.time) {
        level.voteExecuteTime = 0;
        trap->SendConsoleCommand(cbufExec_t::EXEC_APPEND, Q_Format("{}\n", level.voteString).c_str());

        if (level.votingGametype) {
            if (level.gametype != level.votingGametypeTo) { // If we're voting to a different game type, be sure to refresh all the map stuff
                const char* nextMap = G_RefreshNextMap(level.votingGametypeTo, true);

                if (level.votingGametypeTo == gametype_t::GT_SIEGE) { // ok, kick all the bots, cause the aren't supported!
                    G_KickAllBots();
                    // just in case, set this to 0 too... I guess...maybe?
                    // trap->Cvar_Set("bot_minplayers", "0");
                }

                if (nextMap && nextMap[0]) {
                    trap->SendConsoleCommand(cbufExec_t::EXEC_APPEND, Q_Format("map {}\n", nextMap).c_str());
                }
            }
            else { // otherwise, just leave the map until a restart
                G_RefreshNextMap(level.votingGametypeTo, false);
            }

            if (g_fraglimitVoteCorrection.integer) { // This means to auto-correct fraglimit when voting to and from duel.
                const gametype_t currentGT = level.gametype;
                const int currentFL = fraglimit.integer;
                const int currentTL = timelimit.integer;

                if ((level.votingGametypeTo == gametype_t::GT_DUEL || level.votingGametypeTo == gametype_t::GT_POWERDUEL) && currentGT != gametype_t::GT_DUEL &&
                    currentGT != gametype_t::GT_POWERDUEL) {
                    if (currentFL > 3 || !currentFL) { // if voting to duel, and fraglimit is more than 3 (or unlimited), then set it down to 3
                        trap->SendConsoleCommand(cbufExec_t::EXEC_APPEND, "fraglimit 3\n");
                    }
                    if (currentTL) { // if voting to duel, and timelimit is set, make it unlimited
                        trap->SendConsoleCommand(cbufExec_t::EXEC_APPEND, "timelimit 0\n");
                    }
                }
                else if ((level.votingGametypeTo != gametype_t::GT_DUEL && level.votingGametypeTo != gametype_t::GT_POWERDUEL) &&
                         (currentGT == gametype_t::GT_DUEL || currentGT == gametype_t::GT_POWERDUEL)) {
                    if (currentFL && currentFL < 20) { // if voting from duel, an fraglimit is less than 20, then set it up to 20
                        trap->SendConsoleCommand(cbufExec_t::EXEC_APPEND, "fraglimit 20\n");
                    }
                }
            }

            level.votingGametype = false;
            level.votingGametypeTo = gametype_t::GT_FFA;
        }
    }
    if (!level.voteTime) {
        return;
    }
    if (level.time - level.voteTime >= VOTE_TIME || level.voteYes + level.voteNo == 0) {
        trap->SendServerCommand(-1, Q_Format("print \"{} ({})\n\"", G_GetStringEdString("MP_SVGAME", "VOTEFAILED"), level.voteStringClean).c_str());
    }
    else {
        if (level.voteYes > level.numVotingClients / 2) {
            // execute the command, then remove the vote
            trap->SendServerCommand(-1, Q_Format("print \"{} ({})\n\"", G_GetStringEdString("MP_SVGAME", "VOTEPASSED"), level.voteStringClean).c_str());
            level.voteExecuteTime = level.time + level.voteExecuteDelay;
        }

        // same behavior as a timeout
        else if (level.voteNo >= (level.numVotingClients + 1) / 2)
            trap->SendServerCommand(-1, Q_Format("print \"{} ({})\n\"", G_GetStringEdString("MP_SVGAME", "VOTEFAILED"), level.voteStringClean).c_str());

        else // still waiting for a majority
            return;
    }
    level.voteTime = 0;
    trap->SetConfigstring(CS_VOTE_TIME, "");
}

/*
==================
PrintTeam
==================
*/
void PrintTeam(team_t team, const char* message)
{
    int i;

    for (i = 0; i < level.maxclients; i++) {
        if (level.clients[i].sess.sessionTeam != team)
            continue;
        trap->SendServerCommand(i, message);
    }
}

/*
==================
SetLeader
==================
*/
void SetLeader(team_t team, int client)
{
    int i;

    if (level.clients[client].pers.connected == clientConnected_t::CON_DISCONNECTED) {
        PrintTeam(team, Q_Format("print \"{} is not connected\n\"", level.clients[client].pers.netname).c_str());
        return;
    }
    if (level.clients[client].sess.sessionTeam != team) {
        PrintTeam(team, Q_Format("print \"{} is not on the team anymore\n\"", level.clients[client].pers.netname).c_str());
        return;
    }
    for (i = 0; i < level.maxclients; i++) {
        if (level.clients[i].sess.sessionTeam != team)
            continue;
        if (level.clients[i].sess.teamLeader) {
            level.clients[i].sess.teamLeader = false;
            ClientUserinfoChanged(i);
        }
    }
    level.clients[client].sess.teamLeader = true;
    ClientUserinfoChanged(client);
    PrintTeam(team, Q_Format("print \"{} {}\n\"", level.clients[client].pers.netname, G_GetStringEdString("MP_SVGAME", "NEWTEAMLEADER")).c_str());
}

/*
==================
CheckTeamLeader
==================
*/
void CheckTeamLeader(team_t team)
{
    int i;

    for (i = 0; i < level.maxclients; i++) {
        if (level.clients[i].sess.sessionTeam != team)
            continue;
        if (level.clients[i].sess.teamLeader)
            break;
    }
    if (i >= level.maxclients) {
        for (i = 0; i < level.maxclients; i++) {
            if (level.clients[i].sess.sessionTeam != team)
                continue;
            if (!Any(g_entities[i].r.svFlags & svFlags_t::SVF_BOT)) {
                level.clients[i].sess.teamLeader = true;
                break;
            }
        }
        if (i >= level.maxclients) {
            for (i = 0; i < level.maxclients; i++) {
                if (level.clients[i].sess.sessionTeam != team)
                    continue;
                level.clients[i].sess.teamLeader = true;
                break;
            }
        }
    }
}

/*
==================
CheckTeamVote
==================
*/
void CheckTeamVote(team_t team)
{
    int cs_offset;

    if (team == team_t::TEAM_RED)
        cs_offset = 0;
    else if (team == team_t::TEAM_BLUE)
        cs_offset = 1;
    else
        return;

    if (level.teamVoteExecuteTime[cs_offset] && level.teamVoteExecuteTime[cs_offset] < level.time) {
        level.teamVoteExecuteTime[cs_offset] = 0;
        if (!Q_strncmp("leader", level.teamVoteString[cs_offset], 6)) {
            // set the team leader
            SetLeader(team, atoi(level.teamVoteString[cs_offset] + 7));
        }
        else {
            trap->SendConsoleCommand(cbufExec_t::EXEC_APPEND, Q_Format("{}\n", level.teamVoteString[cs_offset]).c_str());
        }
    }

    if (!level.teamVoteTime[cs_offset]) {
        return;
    }

    if (level.time - level.teamVoteTime[cs_offset] >= VOTE_TIME || level.teamVoteYes[cs_offset] + level.teamVoteNo[cs_offset] == 0) {
        trap->SendServerCommand(
            -1, Q_Format("print \"{} ({})\n\"", G_GetStringEdString("MP_SVGAME", "TEAMVOTEFAILED"), level.teamVoteStringClean[cs_offset]).c_str());
    }
    else {
        if (level.teamVoteYes[cs_offset] > level.numteamVotingClients[cs_offset] / 2) {
            // execute the command, then remove the vote
            trap->SendServerCommand(
                -1, Q_Format("print \"{} ({})\n\"", G_GetStringEdString("MP_SVGAME", "TEAMVOTEPASSED"), level.teamVoteStringClean[cs_offset]).c_str());
            level.voteExecuteTime = level.time + 3000;
        }

        // same behavior as a timeout
        else if (level.teamVoteNo[cs_offset] >= (level.numteamVotingClients[cs_offset] + 1) / 2)
            trap->SendServerCommand(
                -1, Q_Format("print \"{} ({})\n\"", G_GetStringEdString("MP_SVGAME", "TEAMVOTEFAILED"), level.teamVoteStringClean[cs_offset]).c_str());

        else // still waiting for a majority
            return;
    }
    level.teamVoteTime[cs_offset] = 0;
    trap->SetConfigstring(CS_TEAMVOTE_TIME + cs_offset, "");
}

/*
==================
CheckCvars
==================
*/
void CheckCvars(void)
{
    static int lastMod = -1;

    if (g_password.modificationCount != lastMod) {
        char password[MAX_INFO_STRING];
        char* c = password;
        lastMod = g_password.modificationCount;

        strcpy(password, g_password.string);
        while (*c) {
            if (*c == '%') {
                *c = '.';
            }
            c++;
        }
        trap->Cvar_Set("g_password", password);

        if (*g_password.string && Q_stricmp(g_password.string, "none")) {
            trap->Cvar_Set("g_needpass", "1");
        }
        else {
            trap->Cvar_Set("g_needpass", "0");
        }
    }
}

/*
=============
G_RunThink

Runs thinking code for this frame if necessary
=============
*/
void G_RunThink(gentity_t* ent)
{
    float thinktime;

    thinktime = ent->nextthink;
    if (thinktime <= 0) {
        goto runicarus;
    }
    if (!G_GRID20_STEP) {
        goto runicarus; // thinks run on the 20 Hz instants of the tick, with the level.time of sv_fps 20
    }
    if (thinktime > level.time) {
        goto runicarus;
    }

    ent->nextthink = 0;
    if (!ent->think) {
        // Q_Error(errorParm_t::ERR_DROP, "NULL ent->think");
        goto runicarus;
    }
    ent->think(ent);

runicarus:
    if (ent->inuse) {
        SaveNPCGlobals();
        if (NPCS.NPCInfo == nullptr && ent->NPC != nullptr) {
            SetNPCGlobals(ent);
        }
        trap->ICARUS_MaintainTaskManager(ent->s.number);
        RestoreNPCGlobals();
    }
}

bool gDoSlowMoDuel = false;
int gSlowMoDuelTime = 0;

// #define _G_FRAME_PERFANAL

void NAV_CheckCalcPaths(void)
{
    if (navCalcPathTime && navCalcPathTime < level.time) { // first time we've ever loaded this map...
        vmCvar_t mapname;
        vmCvar_t ckSum;

        trap->Cvar_Register(&mapname, "mapname", "", cvarFlags_t::CVAR_SERVERINFO | cvarFlags_t::CVAR_ROM);
        trap->Cvar_Register(&ckSum, "sv_mapChecksum", "", cvarFlags_t::CVAR_ROM);

        // clear all the failed edges
        trap->Nav_ClearAllFailedEdges();

        // Calculate all paths
        NAV_CalculatePaths(mapname.string, ckSum.integer);

        trap->Nav_CalculatePaths(false);

#ifndef FINAL_BUILD
        if (fatalErrors) {
            Q_Println(S_COLOR_RED "Not saving .nav file due to fatal nav errors");
        }
        else
#endif
            if (trap->Nav_Save(mapname.string, ckSum.integer) == false) {
            Q_Println("Unable to save navigations data for map \"{}\" (checksum:{})", mapname.string, ckSum.integer);
        }
        navCalcPathTime = 0;
    }
}

// so shared code can get the local time depending on the side it's executed on
int BG_GetTime(void)
{
    return level.time;
}

/*
================
G_RunFrame

Advances the non-player objects in the world
================
*/
void ClearNPCGlobals(void);
void AI_UpdateGroups(void);
void ClearPlayerAlertEvents(void);
void SiegeCheckTimers(void);
void WP_SaberStartMissileBlockCheck(gentity_t* self, usercmd_t* ucmd);
extern void Jedi_Decloak(gentity_t* self);
bool G_PointInBounds(vec3_t point, vec3_t mins, vec3_t maxs);

int g_siegeRespawnCheck = 0;
void SetMoverState(gentity_t* ent, moverState_t moverState, int time);

// The entities G_RunFrame's loop gives to WP_SaberPositionUpdate: the players in the game and the NPCs.
static bool G_SaberPosesEntity(const gentity_t* ent)
{
    if (!ent->inuse || ent->freeAfterEvent || (!ent->r.linked && ent->neverFree) || !ent->client || ent->s.eType == entityType_t::ET_MISSILE ||
        ent->s.eType == entityType_t::ET_ITEM || ent->physicsObject || ent->s.eType == entityType_t::ET_MOVER) {
        return false;
    }
    if (ent->s.number < MAX_CLIENTS) {
        return !level.intermissiontime && !Any(ent->client->ps.pm_flags & pmoveFlags_t::PMF_FOLLOW) && ent->client->sess.sessionTeam != team_t::TEAM_SPECTATOR;
    }
    return ent->s.eType == entityType_t::ET_NPC;
}

// enttruth (server command): writes enttruth.txt, in the game folder of the home path, with every entity sent to the
// clients that is neither a player nor an NPC (posetruth writes those) and that moves or carries an event, as the server
// has it at the end of each tick, when the snapshot is built: its place and angles for the hits (r.currentOrigin,
// r.currentAngles), its owner, its weapon, its trajectory's type, its event and its trajectory's start time; the cgame's command entdrawn writes what a client
// draws, and docs/modernization/tools/predict/ent_cmp.py compares the two. A second call closes the file.
static fileHandle_t g_entTruth;

void Svcmd_EntTruth_f(void)
{
    if (g_entTruth) {
        trap->FS_Close(g_entTruth);
        g_entTruth = 0;
        Q_Println("enttruth: enttruth.txt closed");
        return;
    }
    trap->FS_Open("enttruth.txt", &g_entTruth, fsMode_t::FS_WRITE);
    Q_Println("{}", g_entTruth ? "enttruth: writing enttruth.txt" : "enttruth: could not write enttruth.txt");
}

static void G_EntTruth()
{
    if (!g_entTruth) {
        return;
    }
    for (int i = MAX_CLIENTS; i < level.num_entities; i++) {
        const gentity_t* const ent = &g_entities[i];
        if (!ent->inuse || !ent->r.linked || Any(ent->r.svFlags & svFlags_t::SVF_NOCLIENT) || ent->s.eType == entityType_t::ET_NPC) {
            continue;
        }
        const bool eventEntity = ent->s.eType >= entityType_t::ET_EVENTS;
        const entity_event_t event = BG_UnpackEvent(eventEntity ? BG_EventEntityEvent(ent->s.eType) : ent->s.event);
        if (ent->s.pos.trType == trType_t::TR_STATIONARY && ent->s.apos.trType == trType_t::TR_STATIONARY && event == entity_event_t::EV_NONE) {
            continue;
        }
        const formatText_t line =
            Q_Format("t {} {} {} {} {} {:.3f} {:.3f} {:.3f} {:.3f} {:.3f} {:.3f} {} {} {}\n", level.tickTime, i,
                     std::to_underlying(eventEntity ? entityType_t::ET_EVENTS : ent->s.eType), ent->r.ownerNum, std::to_underlying(ent->s.weapon),
                     ent->r.currentOrigin[0], ent->r.currentOrigin[1], ent->r.currentOrigin[2], ent->r.currentAngles[0], ent->r.currentAngles[1],
                     ent->r.currentAngles[2], std::to_underlying(ent->s.pos.trType), std::to_underlying(event), ent->s.pos.trTime);
        trap->FS_Write(line.c_str(), static_cast<int>(line.size()), g_entTruth);
    }
}

void G_RunFrame(int levelTime)
{
    int i;
    gentity_t* ent;
#ifdef _G_FRAME_PERFANAL
    int iTimer_ItemRun = 0;
    int iTimer_ROFF = 0;
    int iTimer_ClientEndframe = 0;
    int iTimer_GameChecks = 0;
    int iTimer_Queues = 0;
    void* timer_ItemRun;
    void* timer_ROFF;
    void* timer_ClientEndframe;
    void* timer_GameChecks;
    void* timer_Queues;
#endif

    if (level.gametype == gametype_t::GT_SIEGE && G_GRID20_STEP && g_siegeRespawn.integer && g_siegeRespawnCheck < level.time) { // check for a respawn wave
        gentity_t* clEnt;
        for (i = 0; i < MAX_CLIENTS; i++) {
            clEnt = &g_entities[i];

            if (clEnt->inuse && clEnt->client && clEnt->client->tempSpectate >= level.time && clEnt->client->sess.sessionTeam != team_t::TEAM_SPECTATOR) {
                ClientRespawn(clEnt);
                clEnt->client->tempSpectate = 0;
            }
        }

        g_siegeRespawnCheck = level.time + g_siegeRespawn.integer * 1000;
    }

    if (gDoSlowMoDuel) {
        if (level.restarted) {
            char buf[128];
            float tFVal = 0;

            trap->Cvar_VariableStringBuffer("timescale", buf, sizeof(buf));

            tFVal = Q_atof(buf);

            trap->Cvar_Set("timescale", "1");
            if (tFVal == 1.0f) {
                gDoSlowMoDuel = false;
            }
        }
        else {
            float timeDif = (level.time - gSlowMoDuelTime); // difference in time between when the slow motion was initiated and now
            float useDif = 0;                               // the difference to use when actually setting the timescale

            if (timeDif < 150) {
                trap->Cvar_Set("timescale", "0.1f");
            }
            else if (timeDif < 1150) {
                useDif = (timeDif / 1000); // scale from 0.1 up to 1
                if (useDif < 0.1f) {
                    useDif = 0.1f;
                }
                if (useDif > 1.0f) {
                    useDif = 1.0f;
                }
                trap->Cvar_Set("timescale", Q_Format("{:f}", useDif).c_str());
            }
            else {
                char buf[128];
                float tFVal = 0;

                trap->Cvar_VariableStringBuffer("timescale", buf, sizeof(buf));

                tFVal = Q_atof(buf);

                trap->Cvar_Set("timescale", "1");
                if (timeDif > 1500 && tFVal == 1.0f) {
                    gDoSlowMoDuel = false;
                }
            }
        }
    }

    // if we are waiting for the level to restart, do nothing
    if (level.restarted) {
        return;
    }

    level.framenum++;
    level.previousTickTime = level.tickTime;
    level.tickTime = levelTime;
    level.previousTime = level.time;
    level.time = levelTime / 50 * 50; // the logic clock: the last 20 Hz instant (g_local.h)
    level.logicFrame = (level.time != level.previousTime || level.framenum == 1) ? true : false;

    G_ScenarioFrame();

    if (!g_stats.frames++) {
        g_stats.startTime = level.time;
    }

    if (g_allowNPC.integer) {
        NAV_CheckCalcPaths();
    }

    AI_UpdateGroups();

    if (g_allowNPC.integer) {
        if (d_altRoutes.integer) {
            trap->Nav_CheckAllFailedEdges();
        }
        trap->Nav_ClearCheckedNodes();

        // remember last waypoint, clear current one
        for (i = 0; i < level.num_entities; i++) {
            ent = &g_entities[i];

            if (!ent->inuse)
                continue;

            if (ent->waypoint != WAYPOINT_NONE && ent->noWaypointTime < level.time) {
                ent->lastWaypoint = ent->waypoint;
                ent->waypoint = WAYPOINT_NONE;
            }
            if (d_altRoutes.integer) {
                trap->Nav_CheckFailedNodes((sharedEntity_t*)ent);
            }
        }

        // Look to clear out old events
        ClearPlayerAlertEvents();
    }

    // get any cvar changes
    G_UpdateCvars();

#ifdef _G_FRAME_PERFANAL
    trap->PrecisionTimer_Start(&timer_ItemRun);
#endif
    //
    // go through all allocated objects
    //
    // the NPCs think and move before the poses, as the players' commands run before this frame (SV_RunClientCommands), so
    // that each is posed, its blade sampled and its body tested where it is at this tick, as the snapshot sends it; the
    // loop below runs their force powers and their saber's traces after the poses, as the players'
    bool thoughtBeforePoses[MAX_GENTITIES] = {};
    for (i = 0; i < level.num_entities; i++) {
        gentity_t* const npc = &g_entities[i];
        if (!npc->inuse || npc->freeAfterEvent || (!npc->r.linked && npc->neverFree) || npc->s.eType != entityType_t::ET_NPC || npc->physicsObject) {
            continue;
        }
        G_RunThink(npc);
        if (g_allowNPC.integer) {
            ClearNPCGlobals();
        }
        thoughtBeforePoses[i] = true;
    }
    // the movers move before the poses too, after the NPCs as after the players' commands: a player or an NPC a mover
    // pushes is posed, its blade sampled and its body tested where the snapshot sends it, not a tick's push away, and
    // every trace of this tick meets the mover at its place of this tick, whatever the entities' numbers
    bool movedBeforePoses[MAX_GENTITIES] = {};
    for (i = 0; i < level.num_entities; i++) {
        gentity_t* const mover = &g_entities[i];
        if (!mover->inuse || mover->freeAfterEvent || (!mover->r.linked && mover->neverFree) || mover->s.eType != entityType_t::ET_MOVER) {
            continue;
        }
        G_RunMover(mover);
        movedBeforePoses[i] = true;
    }

    // the players' and the NPCs' models posed at every tick, their blades sampled there (WP_SaberPose); at an instant every
    // blade and saber box placed before any player's traces (WP_SaberPositionUpdate, below), so that each trace meets the
    // others as they stand at the instant, whatever the players' numbers
    int posed[MAX_GENTITIES];
    int numPosed = 0;
    for (i = 0; i < level.num_entities; i++) {
        if (G_SaberPosesEntity(&g_entities[i])) {
            posed[numPosed++] = i;
        }
    }
    for (int k = 0; k < numPosed; k++) {
        WP_SaberPose(&g_entities[posed[k]]);
    }
    if (G_GRID20_STEP) {
        for (int k = 0; k < numPosed; k++) {
            WP_SaberBladesInstant(&g_entities[posed[k]]);
        }
    }
    for (int k = 0; k < numPosed; k++) {
        WP_PoseTruth(&g_entities[posed[k]]); // the command posetruth
    }

    ent = &g_entities[0];
    for (i = 0; i < level.num_entities; i++, ent++) {
        if (!ent->inuse) {
            continue;
        }

        // clear events that are too old
        if (level.time - ent->eventTime > EVENT_VALID_MSEC) {
            if (ent->s.event) {
                ent->s.event = 0; // &= EV_EVENT_BITS;
                if (ent->client) {
                    ent->client->ps.externalEvent = 0;
                    // predicted events should never be set to zero
                    // ent->client->ps.events[0] = entity_event_t::EV_NONE;
                    // ent->client->ps.events[1] = entity_event_t::EV_NONE;
                }
            }
            if (ent->freeAfterEvent) {
                // tempEntities or dropped items completely go away after their event
                if (Any(ent->s.eFlags & entityFlags_t::EF_SOUNDTRACKER)) { // don't trigger the event again..
                    ent->s.event = 0;
                    ent->s.eventParm = 0;
                    ent->s.eType = entityType_t::ET_GENERAL;
                    ent->eventTime = 0;
                }
                else {
                    G_FreeEntity(ent);
                    continue;
                }
            }
            else if (ent->unlinkAfterEvent) {
                // items that will respawn will hide themselves after their pickup event
                ent->unlinkAfterEvent = false;
                trap->UnlinkEntity((sharedEntity_t*)ent);
            }
        }

        // temporary entities don't think
        if (ent->freeAfterEvent) {
            continue;
        }

        if (!ent->r.linked && ent->neverFree) {
            continue;
        }

        if (ent->s.eType == entityType_t::ET_MISSILE) {
            G_RunMissile(ent);
            continue;
        }

        if (ent->s.eType == entityType_t::ET_ITEM || ent->physicsObject) {
#if 0 // use if body dragging enabled?
			if (ent->s.eType == entityType_t::ET_BODY)
			{ //special case for bodies
				float grav = 3.0f;
				float mass = 0.14f;
				float bounce = 1.15f;

				G_RunExPhys(ent, grav, mass, bounce, false, nullptr, 0);
			}
			else
			{
				G_RunItem( ent );
			}
#else
            G_RunItem(ent);
#endif
            continue;
        }

        if (ent->s.eType == entityType_t::ET_MOVER) {
            if (!movedBeforePoses[i]) { // a mover that came during this frame
                G_RunMover(ent);
            }
            continue;
        }

        // fix for self-deactivating areaportals in Siege
        if (ent->s.eType == entityType_t::ET_MOVER && level.gametype == gametype_t::GT_SIEGE && level.intermissiontime) {
            if (!Q_stricmp("func_door", ent->classname) && ent->moverState != moverState_t::MOVER_POS1) {
                SetMoverState(ent, moverState_t::MOVER_POS1, level.time);
                if (ent->teammaster == ent || !ent->teammaster) {
                    trap->AdjustAreaPortalState((sharedEntity_t*)ent, false);
                }

                // stop the looping sound
                ent->s.loopSound = 0;
                ent->s.loopIsSoundset = false;
            }
            continue;
        }

        if (i < MAX_CLIENTS) {
            G_CheckClientTimeouts(ent);

            if (G_GRID20_STEP) { // the game logic tuned on 50 ms frames runs on the 20 Hz instants of the tick, as at sv_fps 20
                if (ent->client->inSpaceIndex && ent->client->inSpaceIndex != ENTITYNUM_NONE) { // we're in space, check for suffocating and for exiting
                    gentity_t* spacetrigger = &g_entities[ent->client->inSpaceIndex];

                    if (!spacetrigger->inuse ||
                        !G_PointInBounds(ent->client->ps.origin, spacetrigger->r.absmin, spacetrigger->r.absmax)) { // no longer in space then I suppose
                        ent->client->inSpaceIndex = 0;
                    }
                    else {                                                  // check for suffocation
                        if (ent->client->inSpaceSuffocation < level.time) { // suffocate!
                            if (ent->health > 0 && ent->takedamage) {       // if they're still alive..
                                G_Damage(ent, spacetrigger, spacetrigger, nullptr, ent->client->ps.origin, Q_irand(50, 70), damageFlags_t::DAMAGE_NO_ARMOR,
                                         meansOfDeath_t::MOD_SUICIDE);

                                if (ent->health > 0) { // did that last one kill them?
                                    // play the choking sound
                                    G_EntitySound(ent, sound::SoundClass::Voice, sound::Slot::Voice,
                                                  G_SoundIndex(Q_Format("*choke{}.wav", Q_irand(1, 3)).c_str()));

                                    // make them grasp their throat
                                    ent->client->ps.forceHandExtend = forceHandAnims_t::HANDEXTEND_CHOKE;
                                    ent->client->ps.forceHandExtendTime = level.time + 2000;
                                }
                            }

                            ent->client->inSpaceSuffocation = level.time + Q_irand(100, 200);
                        }
                    }
                }

                if (ent->client->isHacking) { // hacking checks
                    gentity_t* hacked = &g_entities[ent->client->isHacking];
                    vec3_t angDif;

                    VectorSubtract(ent->client->ps.viewangles, ent->client->hackingAngles, angDif);

                    // keep him in the "use" anim
                    if (ent->client->ps.torsoAnim != animNumber_t::BOTH_CONSOLE1) {
                        G_SetAnim(ent, nullptr, setAnimParts_t::SETANIM_TORSO, animNumber_t::BOTH_CONSOLE1,
                                  setAnimFlags_t::SETANIM_FLAG_OVERRIDE | setAnimFlags_t::SETANIM_FLAG_HOLD, 0);
                    }
                    else {
                        ent->client->ps.torsoTimer = 500;
                    }
                    ent->client->ps.weaponTime = ent->client->ps.torsoTimer;

                    if (!Any(ent->client->pers.cmd.buttons & buttonFlags_t::BUTTON_USE)) { // have to keep holding use
                        ent->client->isHacking = 0;
                        ent->client->ps.hackingTime = 0;
                    }
                    else if (!hacked || !hacked->inuse) { // shouldn't happen, but safety first
                        ent->client->isHacking = 0;
                        ent->client->ps.hackingTime = 0;
                    }
                    else if (!G_PointInBounds(ent->client->ps.origin, hacked->r.absmin,
                                              hacked->r.absmax)) { // they stepped outside the thing they're hacking, so reset hacking time
                        ent->client->isHacking = 0;
                        ent->client->ps.hackingTime = 0;
                    }
                    else if (VectorLength(angDif) > 10.0f) { // must remain facing generally the same angle as when we start
                        ent->client->isHacking = 0;
                        ent->client->ps.hackingTime = 0;
                    }
                }

                constexpr int JETPACK_DEFUEL_RATE = 200; // approx. 20 seconds of idle use from a fully charged fuel amt
                constexpr int JETPACK_REFUEL_RATE = 150; // seems fair
                if (ent->client->jetPackOn) {            // using jetpack, drain fuel
                    if (ent->client->jetPackDebReduce < level.time) {
                        if (ent->client->pers.cmd.upmove > 0) { // take more if they're thrusting
                            ent->client->ps.jetpackFuel -= 2;
                        }
                        else {
                            ent->client->ps.jetpackFuel--;
                        }

                        if (ent->client->ps.jetpackFuel <= 0) { // turn it off
                            ent->client->ps.jetpackFuel = 0;
                            Jetpack_Off(ent);
                        }
                        ent->client->jetPackDebReduce = level.time + JETPACK_DEFUEL_RATE;
                    }
                }
                else if (ent->client->ps.jetpackFuel < 100) { // recharge jetpack
                    if (ent->client->jetPackDebRecharge < level.time) {
                        ent->client->ps.jetpackFuel++;
                        ent->client->jetPackDebRecharge = level.time + JETPACK_REFUEL_RATE;
                    }
                }

                constexpr int CLOAK_DEFUEL_RATE = 200;                 // approx. 20 seconds of idle use from a fully charged fuel amt
                constexpr int CLOAK_REFUEL_RATE = 150;                 // seems fair
                if (ent->client->ps.powerups[powerup_t::PW_CLOAKED]) { // using cloak, drain battery
                    if (ent->client->cloakDebReduce < level.time) {
                        ent->client->ps.cloakFuel--;

                        if (ent->client->ps.cloakFuel <= 0) { // turn it off
                            ent->client->ps.cloakFuel = 0;
                            Jedi_Decloak(ent);
                        }
                        ent->client->cloakDebReduce = level.time + CLOAK_DEFUEL_RATE;
                    }
                }
                else if (ent->client->ps.cloakFuel < 100) { // recharge cloak
                    if (ent->client->cloakDebRecharge < level.time) {
                        ent->client->ps.cloakFuel++;
                        ent->client->cloakDebRecharge = level.time + CLOAK_REFUEL_RATE;
                    }
                }

                if (level.gametype == gametype_t::GT_SIEGE && ent->client->siegeClass != -1 &&
                    (bgSiegeClasses[ent->client->siegeClass].classflags &
                     Bit(siegeClassFlags_t::CFL_STATVIEWER))) { // see if it's time to send this guy an update of extended info
                    if (ent->client->siegeEDataSend < level.time) {
                        G_SiegeClientExData(ent);
                        ent->client->siegeEDataSend = level.time + 1000; // once every sec seems ok
                    }
                }

                if ((!level.intermissiontime) && !Any(ent->client->ps.pm_flags & pmoveFlags_t::PMF_FOLLOW) &&
                    ent->client->sess.sessionTeam != team_t::TEAM_SPECTATOR) {
                    WP_ForcePowersUpdate(ent, &ent->client->pers.cmd);
                    WP_SaberPositionUpdate(ent, &ent->client->pers.cmd);
                    WP_SaberStartMissileBlockCheck(ent, &ent->client->pers.cmd);
                }
            }

            if (g_allowNPC.integer && G_GRID20_STEP) { // on the 20 Hz instants, as at sv_fps 20: the waypoint serves the NPCs, which think there
                // This was originally intended to only be done for client 0.
                // Make sure it doesn't slow things down too much with lots of clients in game.
                NAV_FindPlayerWaypoint(i);
            }

            trap->ICARUS_MaintainTaskManager(ent->s.number);

            continue;
        }
        else if (ent->s.eType == entityType_t::ET_NPC) {
            if (G_GRID20_STEP) { // as for the clients above
                // turn off any expired powerups
                for (int& until : ent->client->ps.powerups) {
                    if (until < level.time) {
                        until = 0;
                    }
                }

                WP_ForcePowersUpdate(ent, &ent->client->pers.cmd);
                WP_SaberPositionUpdate(ent, &ent->client->pers.cmd);
                WP_SaberStartMissileBlockCheck(ent, &ent->client->pers.cmd);
            }
        }

        if (thoughtBeforePoses[i]) {
            continue;
        }
        G_RunThink(ent);

        if (g_allowNPC.integer) {
            ClearNPCGlobals();
        }
    }
    if (G_GRID20_STEP) { // the sabers' clashes and damage of the instant, once every player has traced
        WP_SaberResolveInstant();
    }
#ifdef _G_FRAME_PERFANAL
    iTimer_ItemRun = trap->PrecisionTimer_End(timer_ItemRun);
#endif

    if (G_GRID20_STEP) {
        SiegeCheckTimers();
        G_ScenarioTrace();
    }

#ifdef _G_FRAME_PERFANAL
    trap->PrecisionTimer_Start(&timer_ROFF);
#endif
    trap->ROFF_UpdateEntities();
#ifdef _G_FRAME_PERFANAL
    iTimer_ROFF = trap->PrecisionTimer_End(timer_ROFF);
#endif

#ifdef _G_FRAME_PERFANAL
    trap->PrecisionTimer_Start(&timer_ClientEndframe);
#endif
    // perform final fixups on the players
    ent = &g_entities[0];
    for (i = 0; i < level.maxclients; i++, ent++) {
        if (ent->inuse) {
            ClientEndFrame(ent);
        }
    }
#ifdef _G_FRAME_PERFANAL
    iTimer_ClientEndframe = trap->PrecisionTimer_End(timer_ClientEndframe);
#endif

#ifdef _G_FRAME_PERFANAL
    trap->PrecisionTimer_Start(&timer_GameChecks);
#endif
    if (G_GRID20_STEP) { // the level's rules on the 20 Hz instants, as at sv_fps 20
        // see if it is time to do a tournament restart
        CheckTournament();

        // see if it is time to end the level
        CheckExitRules();

        // update to team status?
        CheckTeamStatus();

        // cancel vote if timed out
        CheckVote();

        // check team votes
        CheckTeamVote(team_t::TEAM_RED);
        CheckTeamVote(team_t::TEAM_BLUE);
    }

    // for tracking changes
    CheckCvars();

#ifdef _G_FRAME_PERFANAL
    iTimer_GameChecks = trap->PrecisionTimer_End(timer_GameChecks);
#endif

#ifdef _G_FRAME_PERFANAL
    trap->PrecisionTimer_Start(&timer_Queues);
#endif
    // At the end of the frame, send out the ghoul2 kill queue, if there is one
    G_SendG2KillQueue();

    if (gQueueScoreMessage && G_GRID20_STEP) {
        if (gQueueScoreMessageTime < level.time) {
            SendScoreboardMessageToAllClients();

            gQueueScoreMessageTime = 0;
            gQueueScoreMessage = 0;
        }
    }
#ifdef _G_FRAME_PERFANAL
    iTimer_Queues = trap->PrecisionTimer_End(timer_Queues);
#endif

    G_EntTruth(); // the command enttruth

#ifdef _G_FRAME_PERFANAL
    Q_Println("---------------\nItemRun: {}\nROFF: {}\nClientEndframe: {}\nGameChecks: {}\nQueues: {}\n---------------", iTimer_ItemRun, iTimer_ROFF,
              iTimer_ClientEndframe, iTimer_GameChecks, iTimer_Queues);
#endif
}

const char* G_GetStringEdString(const char* refSection, const char* refName)
{
    /*
    static char text[1024]={0};
    trap->SP_GetStringTextString(Q_Format("{}_{}", refSection, refName).c_str(), text, sizeof(text));
    return text;
    */

    // Well, it would've been lovely doing it the above way, but it would mean mixing
    // languages for the client depending on what the server is. So we'll mark this as
    // a stringed reference with @@@ and send the refname to the client, and when it goes
    // to print it will get scanned for the stringed reference indication and dealt with
    // properly.
    static char text[1024] = {0};
    Q_FormatTo(text, "@@@{}", refName);
    return text;
}

static void G_SpawnRMGEntity(void)
{
    if (G_ParseSpawnVars(false))
        G_SpawnGEntityFromSpawnVars(false);
}

static void _G_ROFF_NotetrackCallback(int entID, const char* notetrack)
{
    G_ROFF_NotetrackCallback(&g_entities[entID], notetrack);
}

static int G_ICARUS_PlaySound(void)
{
    T_G_ICARUS_PLAYSOUND* sharedMem = &gSharedBuffer.playSound;
    return Q3_PlaySound(sharedMem->taskID, sharedMem->entID, sharedMem->name, sharedMem->channel);
}
static bool G_ICARUS_Set(void)
{
    T_G_ICARUS_SET* sharedMem = &gSharedBuffer.set;
    return Q3_Set(sharedMem->taskID, sharedMem->entID, sharedMem->type_name, sharedMem->data);
}
static void G_ICARUS_Lerp2Pos(void)
{
    T_G_ICARUS_LERP2POS* sharedMem = &gSharedBuffer.lerp2Pos;
    Q3_Lerp2Pos(sharedMem->taskID, sharedMem->entID, sharedMem->origin, sharedMem->nullAngles ? nullptr : sharedMem->angles, sharedMem->duration);
}
static void G_ICARUS_Lerp2Origin(void)
{
    T_G_ICARUS_LERP2ORIGIN* sharedMem = &gSharedBuffer.lerp2Origin;
    Q3_Lerp2Origin(sharedMem->taskID, sharedMem->entID, sharedMem->origin, sharedMem->duration);
}
static void G_ICARUS_Lerp2Angles(void)
{
    T_G_ICARUS_LERP2ANGLES* sharedMem = &gSharedBuffer.lerp2Angles;
    Q3_Lerp2Angles(sharedMem->taskID, sharedMem->entID, sharedMem->angles, sharedMem->duration);
}
static int G_ICARUS_GetTag(void)
{
    T_G_ICARUS_GETTAG* sharedMem = &gSharedBuffer.getTag;
    return Q3_GetTag(sharedMem->entID, sharedMem->name, static_cast<icarusToken_t>(sharedMem->lookup), sharedMem->info);
}
static void G_ICARUS_Lerp2Start(void)
{
    T_G_ICARUS_LERP2START* sharedMem = &gSharedBuffer.lerp2Start;
    Q3_Lerp2Start(sharedMem->entID, sharedMem->taskID, sharedMem->duration);
}
static void G_ICARUS_Lerp2End(void)
{
    T_G_ICARUS_LERP2END* sharedMem = &gSharedBuffer.lerp2End;
    Q3_Lerp2End(sharedMem->entID, sharedMem->taskID, sharedMem->duration);
}
static void G_ICARUS_Use(void)
{
    T_G_ICARUS_USE* sharedMem = &gSharedBuffer.use;
    Q3_Use(sharedMem->entID, sharedMem->target);
}
static void G_ICARUS_Kill(void)
{
    T_G_ICARUS_KILL* sharedMem = &gSharedBuffer.kill;
    Q3_Kill(sharedMem->entID, sharedMem->name);
}
static void G_ICARUS_Remove(void)
{
    T_G_ICARUS_REMOVE* sharedMem = &gSharedBuffer.remove;
    Q3_Remove(sharedMem->entID, sharedMem->name);
}
static void G_ICARUS_Play(void)
{
    T_G_ICARUS_PLAY* sharedMem = &gSharedBuffer.play;
    Q3_Play(sharedMem->taskID, sharedMem->entID, sharedMem->type, sharedMem->name);
}
static int G_ICARUS_GetFloat(void)
{
    T_G_ICARUS_GETFLOAT* sharedMem = &gSharedBuffer.getFloat;
    return Q3_GetFloat(sharedMem->entID, static_cast<icarusToken_t>(sharedMem->type), sharedMem->name, &sharedMem->value);
}
static int G_ICARUS_GetVector(void)
{
    T_G_ICARUS_GETVECTOR* sharedMem = &gSharedBuffer.getVector;
    return Q3_GetVector(sharedMem->entID, static_cast<icarusToken_t>(sharedMem->type), sharedMem->name, sharedMem->value);
}
static int G_ICARUS_GetString(void)
{
    T_G_ICARUS_GETSTRING* sharedMem = &gSharedBuffer.getString;
    const char* crap = nullptr;    // I am sorry for this -rww
    const char** morecrap = &crap; // and this
    int r = Q3_GetString(sharedMem->entID, static_cast<icarusToken_t>(sharedMem->type), sharedMem->name, morecrap);

    if (crap)
        strcpy(sharedMem->value, crap);

    return r;
}
static void G_ICARUS_SoundIndex(void)
{
    T_G_ICARUS_SOUNDINDEX* sharedMem = &gSharedBuffer.soundIndex;
    G_SoundIndex(sharedMem->filename);
}
static int G_ICARUS_GetSetIDForString(void)
{
    T_G_ICARUS_GETSETIDFORSTRING* sharedMem = &gSharedBuffer.getSetIDForString;
    return GetIDForString(setTable, sharedMem->string);
}
static bool G_NAV_ClearPathToPoint(int entID, vec3_t pmins, vec3_t pmaxs, vec3_t point, contentsFlags_t clipmask, int okToHitEnt)
{
    return NAV_ClearPathToPoint(&g_entities[entID], pmins, pmaxs, point, clipmask, okToHitEnt);
}
static bool G_NPC_ClearLOS2(int entID, const vec3_t end)
{
    return NPC_ClearLOS2(&g_entities[entID], end);
}
static bool G_NAV_CheckNodeFailedForEnt(int entID, int nodeNum)
{
    return NAV_CheckNodeFailedForEnt(&g_entities[entID], nodeNum);
}

/*
============
GetModuleAPI
============
*/

gameImport_t* trap = nullptr;

// the module's messages and errors, formatted by the engine (q_fmt.h)
void Q_VPrint(printLevel_t level, lineEnd_t end, fmt::string_view fmt, fmt::format_args args)
{
    trap->Print(level, end, fmt, args);
}

void Q_VError(errorParm_t code, fmt::string_view fmt, fmt::format_args args)
{
    trap->Error(code, fmt, args);
}

extern "C" Q_EXPORT gameExport_t* QDECL GetModuleAPI(int apiVersion, gameImport_t* import)
{
    static gameExport_t ge = {nullptr};

    assert(import);
    trap = import;

    memset(&ge, 0, sizeof(ge));

    if (apiVersion != GAME_API_VERSION) {
        Q_Println("Mismatched GAME_API_VERSION: expected {}, got {}", GAME_API_VERSION, apiVersion);
        return nullptr;
    }

    ge.InitGame = G_InitGame;
    ge.ShutdownGame = G_ShutdownGame;
    ge.ClientConnect = ClientConnect;
    ge.ClientBegin = ClientBegin;
    ge.ClientUserinfoChanged = ClientUserinfoChanged;
    ge.ClientDisconnect = ClientDisconnect;
    ge.ClientCommand = ClientCommand;
    ge.ClientThink = ClientThink;
    ge.RunFrame = G_RunFrame;
    ge.ConsoleCommand = ConsoleCommand;
    ge.BotAIStartFrame = BotAIStartFrame;
    ge.ROFF_NotetrackCallback = _G_ROFF_NotetrackCallback;
    ge.SpawnRMGEntity = G_SpawnRMGEntity;
    ge.ICARUS_PlaySound = G_ICARUS_PlaySound;
    ge.ICARUS_Set = G_ICARUS_Set;
    ge.ICARUS_Lerp2Pos = G_ICARUS_Lerp2Pos;
    ge.ICARUS_Lerp2Origin = G_ICARUS_Lerp2Origin;
    ge.ICARUS_Lerp2Angles = G_ICARUS_Lerp2Angles;
    ge.ICARUS_GetTag = G_ICARUS_GetTag;
    ge.ICARUS_Lerp2Start = G_ICARUS_Lerp2Start;
    ge.ICARUS_Lerp2End = G_ICARUS_Lerp2End;
    ge.ICARUS_Use = G_ICARUS_Use;
    ge.ICARUS_Kill = G_ICARUS_Kill;
    ge.ICARUS_Remove = G_ICARUS_Remove;
    ge.ICARUS_Play = G_ICARUS_Play;
    ge.ICARUS_GetFloat = G_ICARUS_GetFloat;
    ge.ICARUS_GetVector = G_ICARUS_GetVector;
    ge.ICARUS_GetString = G_ICARUS_GetString;
    ge.ICARUS_SoundIndex = G_ICARUS_SoundIndex;
    ge.ICARUS_GetSetIDForString = G_ICARUS_GetSetIDForString;
    ge.NAV_ClearPathToPoint = G_NAV_ClearPathToPoint;
    ge.NPC_ClearLOS2 = G_NPC_ClearLOS2;
    ge.NAVNEW_ClearPathBetweenPoints = NAVNEW_ClearPathBetweenPoints;
    ge.NAV_CheckNodeFailedForEnt = G_NAV_CheckNodeFailedForEnt;
    ge.NAV_EntIsUnlockedDoor = G_EntIsUnlockedDoor;
    ge.NAV_EntIsDoor = G_EntIsDoor;
    ge.NAV_EntIsBreakable = G_EntIsBreakable;
    ge.NAV_EntIsRemovableUsable = G_EntIsRemovableUsable;
    ge.NAV_FindCombatPointWaypoints = CP_FindCombatPointWaypoints;
    ge.BG_GetItemIndexByTag = BG_GetItemIndexByTag;

    return &ge;
}
