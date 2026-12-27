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

// sv_client.c -- server code for dealing with clients

#include "server.h"
#include <qcommon/stringed_ingame.h>

#include "sv_gameapi.h"
#include <netcodec/engine.h>

namespace eng = netcodec::engine;

static void SV_CloseDownload(client_t* cl);

/*
=================
SV_GetChallenge

A "getchallenge" OOB command has been received
Returns a challenge number that can be used
in a subsequent connectResponse command.
We do this to prevent denial of service attacks that
flood the server with invalid connection IPs.  With a
challenge, they must give a valid IP address.

If we are authorizing, a challenge request will cause a packet
to be sent to the authorize server.

When an authorizeip is returned, a challenge response will be
sent to that ip.

ioquake3/openjk: we added a possibility for clients to add a challenge
to their packets, to make it more difficult for malicious servers
to hi-jack client connections.
=================
*/
void SV_GetChallenge(const netadr_t* from)
{
    int challenge;
    int clientChallenge;

    // ignore if we are in single player
    /*
    if ( Cvar_VariableValue( "g_gametype" ) == gametype_t::GT_SINGLE_PLAYER || Cvar_VariableValue("ui_singlePlayerActive")) {
        return;
    }
    */
    if (Cvar_VariableValue("ui_singlePlayerActive")) {
        return;
    }

    // Create a unique challenge for this client without storing state on the server
    challenge = SV_CreateChallenge(from);

    // Grab the client's challenge to echo back (if given)
    clientChallenge = atoi(Cmd_Argv(1));

    NET_OutOfBandPrint(netsrc_t::NS_SERVER, from, "challengeResponse {} {}", challenge, clientChallenge);
}

/*
==================
SV_IsBanned

Check whether a certain address is banned
==================
*/

static bool SV_IsBanned(const netadr_t* from, bool isexception)
{
    int index;
    serverBan_t* curban;

    if (!serverBansCount) {
        return false;
    }

    if (!isexception) {
        // If this is a query for a ban, first check whether the client is excepted
        if (SV_IsBanned(from, true))
            return false;
    }

    for (index = 0; index < serverBansCount; index++) {
        curban = &serverBans[index];

        if (curban->isexception == isexception) {
            if (NET_CompareBaseAdrMask(&curban->ip, from, curban->subnet))
                return true;
        }
    }

    return false;
}

/*
==================
SV_DirectConnect

A "connect" OOB command has been received
==================
*/
void SV_DirectConnect(const netadr_t* from)
{
    char userinfo[MAX_INFO_STRING];
    int i;
    client_t *cl, *newcl;
    static client_t temp; // not on the stack: 896 KB with its window of 128 snapshots, over Windows' 1 MB
    sharedEntity_t* ent;
    int clientNum;
    int version;
    int qport;
    int challenge;
    const char* password;
    int startIndex;
    const char* denied;
    int count;
    const char* ip;

    Q_DPrintln("SVC_DirectConnect ()");

    // Check whether this client is banned.
    if (SV_IsBanned(from, false)) {
        NET_OutOfBandPrint(netsrc_t::NS_SERVER, from, "print\nYou are banned from this server.\n");
        Q_DPrintln("    rejected connect from {} (banned)", NET_AdrToString(from));
        return;
    }

    Q_strncpyz(userinfo, Cmd_Argv(1), sizeof(userinfo));

    version = atoi(Info_ValueForKey(userinfo, "protocol"));
    if (version != PROTOCOL_VERSION) {
        NET_OutOfBandPrint(netsrc_t::NS_SERVER, from, "print\nServer uses protocol version {} (yours is {}).\n", PROTOCOL_VERSION, version);
        Q_DPrintln("    rejected connect from version {}", version);
        return;
    }

    challenge = atoi(Info_ValueForKey(userinfo, "challenge"));
    qport = atoi(Info_ValueForKey(userinfo, "qport"));

    // quick reject
    for (i = 0, cl = svs.clients; i < sv_maxclients->integer; i++, cl++) {

        /* This was preventing sv_reconnectlimit from working.  It seems like commenting this
           out has solved the problem.  HOwever, if there is a future problem then it could
           be this.

                if ( cl->state == clientState_t::CS_FREE ) {
                    continue;
                }
        */

        if (NET_CompareBaseAdr(from, &cl->netchan.remoteAddress) && (cl->netchan.qport == qport || from->port == cl->netchan.remoteAddress.port)) {
            if ((svs.time - cl->lastConnectTime) < (sv_reconnectlimit->integer * 1000)) {
                NET_OutOfBandPrint(netsrc_t::NS_SERVER, from, "print\nReconnect rejected : too soon\n");
                Q_DPrintln("{}:reconnect rejected : too soon", NET_AdrToString(from));
                return;
            }
            break;
        }
    }

    // don't let "ip" overflow userinfo string
    if (NET_IsLocalAddress(from))
        ip = "localhost";
    else
        ip = NET_AdrToString(from);
    if ((strlen(ip) + strlen(userinfo) + 4) >= MAX_INFO_STRING) {
        NET_OutOfBandPrint(netsrc_t::NS_SERVER, from, "print\nUserinfo string length exceeded.  Try removing setu cvars from your config.\n");
        return;
    }
    Info_SetValueForKey(userinfo, "ip", ip);

    // see if the challenge is valid (localhost clients don't need to challenge)
    if (!NET_IsLocalAddress(from)) {
        // Verify the received challenge against the expected challenge
        if (!SV_VerifyChallenge(challenge, from)) {
            NET_OutOfBandPrint(netsrc_t::NS_SERVER, from, "print\nIncorrect challenge for your address.\n");
            return;
        }
    }

    newcl = &temp;
    Com_Memset(newcl, 0, sizeof(client_t));

    // if there is already a slot for this ip, reuse it
    for (i = 0, cl = svs.clients; i < sv_maxclients->integer; i++, cl++) {
        if (cl->state == clientState_t::CS_FREE) {
            continue;
        }
        if (NET_CompareBaseAdr(from, &cl->netchan.remoteAddress) && (cl->netchan.qport == qport || from->port == cl->netchan.remoteAddress.port)) {
            Q_Println("{}:reconnect", NET_AdrToString(from));
            newcl = cl;
            // VVFIXME - both SOF2 and Wolf remove this call, claiming it blows away the user's info
            // disconnect the client from the game first so any flags the
            // player might have are dropped
            GVM_ClientDisconnect(newcl - svs.clients);
            //
            goto gotnewcl;
        }
    }

    // find a client slot
    // if "sv_privateClients" is set > 0, then that number
    // of client slots will be reserved for connections that
    // have "password" set to the value of "sv_privatePassword"
    // Info requests will report the maxclients as if the private
    // slots didn't exist, to prevent people from trying to connect
    // to a full server.
    // This is to allow us to reserve a couple slots here on our
    // servers so we can play without having to kick people.

    // check for privateClient password
    password = Info_ValueForKey(userinfo, "password");
    if (!strcmp(password, sv_privatePassword->string)) {
        startIndex = 0;
    }
    else {
        // skip past the reserved slots
        startIndex = sv_privateClients->integer;
    }

    newcl = nullptr;
    for (i = startIndex; i < sv_maxclients->integer; i++) {
        cl = &svs.clients[i];
        if (cl->state == clientState_t::CS_FREE) {
            newcl = cl;
            break;
        }
    }

    if (!newcl) {
        if (NET_IsLocalAddress(from)) {
            count = 0;
            for (i = startIndex; i < sv_maxclients->integer; i++) {
                cl = &svs.clients[i];
                if (cl->netchan.remoteAddress.type == netadrtype_t::NA_BOT) {
                    count++;
                }
            }
            // if they're all bots
            if (count >= sv_maxclients->integer - startIndex) {
                SV_DropClient(&svs.clients[sv_maxclients->integer - 1], "only bots on server");
                newcl = &svs.clients[sv_maxclients->integer - 1];
            }
            else {
                Q_Error(errorParm_t::ERR_FATAL, "server is full on local connect");
                return;
            }
        }
        else {
            const char* SV_GetStringEdString(const char* refSection, const char* refName);
            NET_OutOfBandPrint(netsrc_t::NS_SERVER, from, "print\n{}\n", SV_GetStringEdString("MP_SVGAME", "SERVER_IS_FULL"));
            Q_DPrintln("Rejected a connection.");
            return;
        }
    }

    // we got a newcl, so reset the reliableSequence and reliableAcknowledge
    cl->reliableAcknowledge = 0;
    cl->reliableSequence = 0;

gotnewcl:

    // build a new connection
    // accept the new client
    // this is the only place a client_t is ever initialized
    *newcl = temp;
    clientNum = newcl - svs.clients;
    ent = SV_GentityNum(clientNum);
    newcl->gentity = ent;

    // save the challenge
    newcl->challenge = challenge;

    // save the address
    Netchan_Setup(netsrc_t::NS_SERVER, &newcl->netchan, from, qport);
    SV_NetcodecNewClient(newcl); // the message codec holds no message of this client yet

    // save the userinfo
    Q_strncpyz(newcl->userinfo, userinfo, sizeof(newcl->userinfo));

    // get the game a chance to reject this connection or modify the userinfo
    denied = GVM_ClientConnect(clientNum, true, false); // firstTime = true
    if (denied) {
        NET_OutOfBandPrint(netsrc_t::NS_SERVER, from, "print\n{}\n", denied);
        Q_DPrintln("Game rejected a connection: {}.", denied);
        return;
    }

    SV_UserinfoChanged(newcl);

    // send the connect packet to the client
    NET_OutOfBandPrint(netsrc_t::NS_SERVER, from, "connectResponse");

    Q_DPrintln("Going from CS_FREE to CS_CONNECTED for {}", newcl->name);

    newcl->state = clientState_t::CS_CONNECTED;
    newcl->nextSnapshotTime = svs.time;
    newcl->lastPacketTime = svs.time;
    newcl->lastConnectTime = svs.time;

    // when we receive the first packet from the client, we will
    // notice that it is from a different serverid and that the
    // gamestate message was not just sent, forcing a retransmit
    newcl->gamestateMessageNum = -1;

    newcl->lastUserInfoChange = 0; // reset the delay
    newcl->lastUserInfoCount = 0;  // reset the count

    // if this was the first client on the server, or the last client
    // the server can hold, send a heartbeat to the master.
    count = 0;
    for (i = 0, cl = svs.clients; i < sv_maxclients->integer; i++, cl++) {
        if (svs.clients[i].state >= clientState_t::CS_CONNECTED) {
            count++;
        }
    }
    if (count == 1 || count == sv_maxclients->integer) {
        SV_Heartbeat_f();
    }
}

/*
=====================
SV_DropClient

Called when the player is totally leaving the server, either willingly
or unwillingly.  This is NOT called if the entire server is quiting
or crashing -- SV_FinalMessage() will handle that
=====================
*/
void SV_DropClient(client_t* drop, const char* reason)
{
    int i;
    const bool isBot = drop->netchan.remoteAddress.type == netadrtype_t::NA_BOT;

    if (drop->state == clientState_t::CS_ZOMBIE) {
        return; // already dropped
    }

    // Kill any download
    SV_CloseDownload(drop);

    // tell everyone why they got dropped
    SV_SendServerCommand(nullptr, "print \"{}" S_COLOR_WHITE " {}\n\"", drop->name, reason);

    // call the prog function for removing a client
    // this will remove the body, among other things
    GVM_ClientDisconnect(drop - svs.clients);

    // add the disconnect command
    SV_SendServerCommand(drop, "disconnect \"{}\"", reason);

    if (isBot) {
        SV_BotFreeClient(drop - svs.clients);
    }

    // nuke user info
    SV_SetUserinfo(drop - svs.clients, "");

    if (isBot) {
        // bots shouldn't go zombie, as there's no real net connection.
        drop->state = clientState_t::CS_FREE;
    }
    else {
        Q_DPrintln("Going to CS_ZOMBIE for {}", drop->name);
        drop->state = clientState_t::CS_ZOMBIE; // become free in a few seconds
    }

    if (drop->demo.demorecording) {
        SV_StopRecordDemo(drop);
    }

    // if this was the last client on the server, send a heartbeat
    // to the master so it is known the server is empty
    // send a heartbeat now so the master will get up to date info
    // if there is already a slot for this ip, reuse it
    for (i = 0; i < sv_maxclients->integer; i++) {
        if (svs.clients[i].state >= clientState_t::CS_CONNECTED) {
            break;
        }
    }
    if (i == sv_maxclients->integer) {
        SV_Heartbeat_f();
    }
}

void SV_CreateClientGameStateMessage(client_t* client, msg_t* msg)
{
    int start;
    entityState_t *base, nullstate;

    // NOTE, MRE: all server->client messages now acknowledge
    // let the client know which reliable clientCommands we have received
    MSG_WriteLong(msg, client->lastClientCommand);

    // send any server commands waiting to be sent first.
    // we have to do this cause we send the client->reliableSequence
    // with a gamestate and it sets the clc.serverCommandSequence at
    // the client side
    SV_UpdateServerCommandsToClient(client, msg);

    // send the gamestate
    MSG_WriteByte(msg, std::to_underlying(svc_ops_e::svc_gamestate));
    MSG_WriteLong(msg, client->reliableSequence);

    // write the configstrings
    for (start = 0; start < MAX_CONFIGSTRINGS; start++) {
        if (sv.configstrings[start][0]) {
            MSG_WriteByte(msg, std::to_underlying(svc_ops_e::svc_configstring));
            MSG_WriteShort(msg, start);
            MSG_WriteBigString(msg, sv.configstrings[start]);
        }
    }

    // write the baselines
    Com_Memset(&nullstate, 0, sizeof(nullstate));
    for (start = 0; start < MAX_GENTITIES; start++) {
        base = &sv.svEntities[start].baseline;
        if (!base->number) {
            continue;
        }
        MSG_WriteByte(msg, std::to_underlying(svc_ops_e::svc_baseline));
        MSG_WriteDeltaEntity(msg, &nullstate, base, true);
    }

    MSG_WriteByte(msg, std::to_underlying(svc_ops_e::svc_EOF));

    MSG_WriteLong(msg, client - svs.clients);

    // write the checksum feed
    MSG_WriteLong(msg, sv.checksumFeed);

    // For old RMG system.
    MSG_WriteShort(msg, 0);
}

/*
================
SV_SendClientGameState

Sends the first message from the server to a connected client.
This will be sent on the initial connection and upon each new map load.

It will be resent if the client acknowledges a later message but has
the wrong gamestate.
================
*/
void SV_SendClientGameState(client_t* client)
{
    // MW - my attempt to fix illegible server message errors caused by
    // packet fragmentation of initial snapshot.
    while (client->state != clientState_t::CS_FREE && client->netchan.unsentFragments) {
        // send additional message fragments if the last message
        // was too large to send at once

        Q_Println("[ISM]SV_SendClientGameState() [2] for {}, writing out old fragments", client->name);
        SV_Netchan_TransmitNextFragment(&client->netchan);
    }

    Q_DPrintln("SV_SendClientGameState() for {}", client->name);
    Q_DPrintln("Going from CS_CONNECTED to CS_PRIMED for {}", client->name);
    if (client->state == clientState_t::CS_CONNECTED)
        client->state = clientState_t::CS_PRIMED;
    client->pureAuthentic = 0;
    client->gotCP = false;

    // when we receive the first packet from the client, we will
    // notice that it is from a different serverid and that the
    // gamestate message was not just sent, forcing a retransmit
    client->gamestateMessageNum = client->netchan.outgoingSequence;

    // the commands and the gamestate, coded and sent
    SV_NetcodecSendGameState(client);
}

void SV_SendClientMapChange(client_t* client)
{
    // the waiting server commands and the map change, coded and sent
    SV_NetcodecSendMapChange(client);
}

/*
==================
SV_ClientEnterWorld
==================
*/
void SV_ClientEnterWorld(client_t* client, usercmd_t* cmd)
{
    int clientNum;
    sharedEntity_t* ent;

    Q_DPrintln("Going from CS_PRIMED to CS_ACTIVE for {}", client->name);
    client->state = clientState_t::CS_ACTIVE;

    if (sv_autoWhitelist->integer) {
        SVC_WhitelistAdr(&client->netchan.remoteAddress);
    }

    // resend all configstrings using the cs commands since these are
    // no longer sent when the client is CS_PRIMED
    SV_UpdateConfigstrings(client);

    // set up the entity for the client
    clientNum = client - svs.clients;
    ent = SV_GentityNum(clientNum);
    ent->s.number = clientNum;
    client->gentity = ent;

    client->lastUserInfoChange = 0; // reset the delay
    client->lastUserInfoCount = 0;  // reset the count

    client->deltaMessage = -1;
    client->nextSnapshotTime = svs.time; // generate a snapshot immediately

    client->inputFirst = client->inputLast = 0; // commands of before (a map_restart) are not run
    client->inputNewest = sv.time;              // the commands made before the client was in this world (its time does not run until
                                                // its first snapshot) are neither run nor measured
    client->inputStarted = false;
    client->inputRepeats = 0;
    client->inputMargin = 0;
    client->inputMarginNew = false;
    client->lateButtons = buttonFlags_t::BUTTON_NONE;
    client->lateUpmove = client->lateGeneric = 0;
    if (cmd)
        memcpy(&client->lastUsercmd, cmd, sizeof(client->lastUsercmd));
    else
        memset(&client->lastUsercmd, '\0', sizeof(client->lastUsercmd));

    // call the game begin function
    GVM_ClientBegin(client - svs.clients);

    SV_BeginAutoRecordDemos();
}

/*
============================================================

CLIENT COMMAND EXECUTION

============================================================
*/

/*
==================
SV_CloseDownload

clear/free any download vars
==================
*/
static void SV_CloseDownload(client_t* cl)
{
    int i;

    // EOF
    if (cl->download) {
        FS_FCloseFile(cl->download);
    }
    cl->download = 0;
    *cl->downloadName = 0;

    // Free the temporary buffer space
    for (i = 0; i < MAX_DOWNLOAD_WINDOW; i++) {
        if (cl->downloadBlocks[i]) {
            Mem_Free(cl->downloadBlocks[i]);
            cl->downloadBlocks[i] = nullptr;
        }
    }
}

/*
==================
SV_StopDownload_f

Abort a download if in progress
==================
*/
static void SV_StopDownload_f(client_t* cl)
{
    if (cl->state == clientState_t::CS_ACTIVE)
        return;

    if (*cl->downloadName)
        Q_DPrintln("clientDownload: {} : file \"{}\" aborted", cl - svs.clients, cl->downloadName);

    SV_CloseDownload(cl);
}

/*
==================
SV_DoneDownload_f

Downloads are finished
==================
*/
static void SV_DoneDownload_f(client_t* cl)
{
    if (cl->state == clientState_t::CS_ACTIVE)
        return;

    Q_DPrintln("clientDownload: {} Done", cl->name);
    // resend the game state to update any clients that entered during the download
    SV_SendClientGameState(cl);
}

/*
==================
SV_NextDownload_f

The argument will be the last acknowledged block from the client, it should be
the same as cl->downloadClientBlock
==================
*/
static void SV_NextDownload_f(client_t* cl)
{
    int block = atoi(Cmd_Argv(1));

    if (cl->state == clientState_t::CS_ACTIVE)
        return;

    if (block == cl->downloadClientBlock) {
        Q_DPrintln("clientDownload: {} : client acknowledge of block {}", cl - svs.clients, block);

        // Find out if we are done.  A zero-length block indicates EOF
        if (cl->downloadBlockSize[cl->downloadClientBlock % MAX_DOWNLOAD_WINDOW] == 0) {
            Q_Println("clientDownload: {} : file \"{}\" completed", cl - svs.clients, cl->downloadName);
            SV_CloseDownload(cl);
            return;
        }

        cl->downloadSendTime = svs.time;
        cl->downloadClientBlock++;
        return;
    }
    // We aren't getting an acknowledge for the correct block, drop the client
    // FIXME: this is bad... the client will never parse the disconnect message
    //			because the cgame isn't loaded yet
    SV_DropClient(cl, "broken download");
}

/*
==================
SV_BeginDownload_f
==================
*/
static void SV_BeginDownload_f(client_t* cl)
{
    if (cl->state == clientState_t::CS_ACTIVE)
        return;

    // Kill any existing download
    SV_CloseDownload(cl);

    // cl->downloadName is non-zero now, SV_NextDownloadBlock will see this and open
    // the file itself
    Q_strncpyz(cl->downloadName, Cmd_Argv(1), sizeof(cl->downloadName));
}

/*
==================
SV_NextDownloadBlock

Check to see if the client wants a file, open it if needed and start pumping the client
The block for the next message, if any: one per message (the message codec sends one download block per message)
==================
*/
void SV_NextDownloadBlock(client_t* cl, svDownloadBlock_t* out)
{
    int curindex;
    static char errorMessage[1024]; // sent as the block's data, after this function returns

    out->present = false;

    if (!*cl->downloadName)
        return; // Nothing being downloaded

    if (!cl->download) {
        bool allowDownload = FS_MV_VerifyDownloadPath(cl->downloadName) ? true : false;

        cl->download = 0;

        // We open the file here
        if (!sv_allowDownload->integer || !allowDownload || (cl->downloadSize = FS_SV_FOpenFileRead(cl->downloadName, &cl->download)) < 0) {
            // cannot auto-download file
            if (!allowDownload) {
                Q_PrintlnWarning("clientDownload: {} : \"{}\" is not referenced and cannot be downloaded.", (int)(cl - svs.clients), cl->downloadName);
                Q_FormatTo(errorMessage, "File \"{}\" is not referenced and cannot be downloaded.", cl->downloadName);
            }
            else if (!sv_allowDownload->integer) {
                Q_Println("clientDownload: {} : \"{}\" download disabled", (int)(cl - svs.clients), cl->downloadName);
                if (sv_pure->integer) {
                    Q_FormatTo(errorMessage,
                               "Could not download \"{}\" because autodownloading is disabled on the server.\n\nYou will need to get this file elsewhere "
                               "before you can connect to this pure server.\n",
                               cl->downloadName);
                }
                else {
                    Q_FormatTo(errorMessage,
                               "Could not download \"{}\" because autodownloading is disabled on the server.\n\nThe server you are connecting to is not a pure "
                               "server, set autodownload to No in your settings and you might be able to join the game anyway.\n",
                               cl->downloadName);
                }
            }
            else {
                // NOTE TTimo this is NOT supposed to happen unless bug in our filesystem scheme?
                //   if the pk3 is referenced, it must have been found somewhere in the filesystem
                Q_PrintlnWarning("clientDownload: {} : \"{}\" file not found on server", (int)(cl - svs.clients), cl->downloadName);
                Q_FormatTo(errorMessage, "File \"{}\" not found on server for autodownloading.\n", cl->downloadName);
            }
            out->present = true;
            out->block = 0;     // client is expecting block zero
            out->fileSize = -1; // illegal file size
            out->data = (const byte*)errorMessage;
            out->size = (int)strlen(errorMessage);

            *cl->downloadName = 0;

            if (cl->download)
                FS_FCloseFile(cl->download);

            return;
        }

        Q_Println("clientDownload: {} : beginning \"{}\"", (int)(cl - svs.clients), cl->downloadName);

        // Init
        cl->downloadCurrentBlock = cl->downloadClientBlock = cl->downloadXmitBlock = 0;
        cl->downloadCount = 0;
        cl->downloadEOF = false;
    }

    // Perform any reads that we need to
    while (cl->downloadCurrentBlock - cl->downloadClientBlock < MAX_DOWNLOAD_WINDOW && cl->downloadSize != cl->downloadCount) {

        curindex = (cl->downloadCurrentBlock % MAX_DOWNLOAD_WINDOW);

        if (!cl->downloadBlocks[curindex])
            cl->downloadBlocks[curindex] = (unsigned char*)Mem_Allocate(MAX_DOWNLOAD_BLKSIZE, memory::Tag::DOWNLOAD, memory::Fill::ZERO);

        cl->downloadBlockSize[curindex] = FS_Read(cl->downloadBlocks[curindex], MAX_DOWNLOAD_BLKSIZE, cl->download);

        if (cl->downloadBlockSize[curindex] < 0) {
            // EOF right now
            cl->downloadCount = cl->downloadSize;
            break;
        }

        cl->downloadCount += cl->downloadBlockSize[curindex];

        // Load in next block
        cl->downloadCurrentBlock++;
    }

    // Check to see if we have eof condition and add the EOF block
    if (cl->downloadCount == cl->downloadSize && !cl->downloadEOF && cl->downloadCurrentBlock - cl->downloadClientBlock < MAX_DOWNLOAD_WINDOW) {

        cl->downloadBlockSize[cl->downloadCurrentBlock % MAX_DOWNLOAD_WINDOW] = 0;
        cl->downloadCurrentBlock++;

        cl->downloadEOF = true; // We have added the EOF block
    }

    // Write out the next section of the file, if we have already reached our window,
    // automatically start retransmitting

    if (cl->downloadClientBlock == cl->downloadCurrentBlock)
        return; // Nothing to transmit

    if (cl->downloadXmitBlock == cl->downloadCurrentBlock) {
        // We have transmitted the complete window, should we start resending?

        // FIXME:  This uses a hardcoded one second timeout for lost blocks
        // the timeout should be based on client rate somehow
        if (svs.time - cl->downloadSendTime > 1000)
            cl->downloadXmitBlock = cl->downloadClientBlock;
        else
            return;
    }

    // Send current block
    curindex = (cl->downloadXmitBlock % MAX_DOWNLOAD_WINDOW);

    out->present = true;
    out->block = cl->downloadXmitBlock;
    out->fileSize = cl->downloadSize; // block zero is special, contains file size
    out->data = cl->downloadBlocks[curindex];
    out->size = cl->downloadBlockSize[curindex];

    Q_DPrintln("clientDownload: {} : writing block {}", (int)(cl - svs.clients), cl->downloadXmitBlock);

    // Move on to the next block
    // It will get sent with next snap shot.  The rate will keep us in line.
    cl->downloadXmitBlock++;

    cl->downloadSendTime = svs.time;
}

/*
=================
SV_Disconnect_f

The client is going to disconnect, so remove the connection immediately  FIXME: move to game?
=================
*/
const char* SV_GetStringEdString(const char* refSection, const char* refName);
static void SV_Disconnect_f(client_t* cl)
{
    //	SV_DropClient( cl, "disconnected" );
    SV_DropClient(cl, SV_GetStringEdString("MP_SVGAME", "DISCONNECTED"));
}

/*
=================
SV_VerifyPaks_f

If we are pure, disconnect the client if they do no meet the following conditions:

1. the first two checksums match our view of cgame and ui
2. there are no any additional checksums that we do not have

This routine would be a bit simpler with a goto but i abstained

=================
*/
static void SV_VerifyPaks_f(client_t* cl)
{
    int nChkSum1, nChkSum2, nClientPaks, nServerPaks, i, j, nCurArg;
    int nClientChkSum[1024];
    int nServerChkSum[1024];
    const char *pPaks, *pArg;
    bool bGood = true;

    // if we are pure, we "expect" the client to load certain things from
    // certain pk3 files, namely we want the client to have loaded the
    // ui and cgame that we think should be loaded based on the pure setting
    //
    if (sv_pure->integer != 0) {

        bGood = true;
        nChkSum1 = nChkSum2 = 0;
        // we run the game, so determine which cgame and ui the client "should" be running
        // dlls are valid too now -rww
        bGood = (FS_FileIsInPAK("cgamex86.dll", &nChkSum1) == 1);

        if (bGood)
            bGood = (FS_FileIsInPAK("uix86.dll", &nChkSum2) == 1);

        nClientPaks = Cmd_Argc();

        // start at arg 1 ( skip cl_paks )
        nCurArg = 1;

        // we basically use this while loop to avoid using 'goto' :)
        while (bGood) {

            // must be at least 6: "cl_paks cgame ui @ firstref ... numChecksums"
            // numChecksums is encoded
            if (nClientPaks < 6) {
                bGood = false;
                break;
            }
            // verify first to be the cgame checksum
            pArg = Cmd_Argv(nCurArg++);
            if (!pArg || *pArg == '@' || atoi(pArg) != nChkSum1) {
                bGood = false;
                break;
            }
            // verify the second to be the ui checksum
            pArg = Cmd_Argv(nCurArg++);
            if (!pArg || *pArg == '@' || atoi(pArg) != nChkSum2) {
                bGood = false;
                break;
            }
            // should be sitting at the delimeter now
            pArg = Cmd_Argv(nCurArg++);
            if (*pArg != '@') {
                bGood = false;
                break;
            }
            // store checksums since tokenization is not re-entrant
            for (i = 0; nCurArg < nClientPaks; i++) {
                nClientChkSum[i] = atoi(Cmd_Argv(nCurArg++));
            }

            // store number to compare against (minus one cause the last is the number of checksums)
            nClientPaks = i - 1;

            // make sure none of the client check sums are the same
            // so the client can't send 5 the same checksums
            for (i = 0; i < nClientPaks; i++) {
                for (j = 0; j < nClientPaks; j++) {
                    if (i == j)
                        continue;
                    if (nClientChkSum[i] == nClientChkSum[j]) {
                        bGood = false;
                        break;
                    }
                }
                if (bGood == false)
                    break;
            }
            if (bGood == false)
                break;

            // get the pure checksums of the pk3 files loaded by the server
            pPaks = FS_LoadedPakPureChecksums();
            Cmd_TokenizeString(pPaks);
            nServerPaks = Cmd_Argc();
            if (nServerPaks > 1024)
                nServerPaks = 1024;

            for (i = 0; i < nServerPaks; i++) {
                nServerChkSum[i] = atoi(Cmd_Argv(i));
            }

            // check if the client has provided any pure checksums of pk3 files not loaded by the server
            for (i = 0; i < nClientPaks; i++) {
                for (j = 0; j < nServerPaks; j++) {
                    if (nClientChkSum[i] == nServerChkSum[j]) {
                        break;
                    }
                }
                if (j >= nServerPaks) {
                    bGood = false;
                    break;
                }
            }
            if (bGood == false) {
                break;
            }

            // check if the number of checksums was correct
            nChkSum1 = sv.checksumFeed;
            for (i = 0; i < nClientPaks; i++) {
                nChkSum1 ^= nClientChkSum[i];
            }
            nChkSum1 ^= nClientPaks;
            if (nChkSum1 != nClientChkSum[nClientPaks]) {
                bGood = false;
                break;
            }

            // break out
            break;
        }

        cl->gotCP = true;

        if (bGood) {
            cl->pureAuthentic = 1;
        }
        else {
            cl->pureAuthentic = 0;
            cl->nextSnapshotTime = -1;
            cl->state = clientState_t::CS_ACTIVE;
            SV_SendClientSnapshot(cl);
            SV_DropClient(cl, "Unpure client detected. Invalid .PK3 files referenced!");
        }
    }
}

/*
=================
SV_ResetPureClient_f
=================
*/
static void SV_ResetPureClient_f(client_t* cl)
{
    cl->pureAuthentic = 0;
    cl->gotCP = false;
}

/*
=================
SV_UserinfoChanged

Pull specific info from a newly changed userinfo string
into a more C friendly form.
=================
*/
void SV_UserinfoChanged(client_t* cl)
{
    const char *val = nullptr, *ip = nullptr;
    int len = 0;

    // name for C code
    Q_strncpyz(cl->name, Info_ValueForKey(cl->userinfo, "name"), sizeof(cl->name));

    // TTimo
    // maintain the IP information
    // the banning code relies on this being consistently present
    if (NET_IsLocalAddress(&cl->netchan.remoteAddress))
        ip = "localhost";
    else
        ip = NET_AdrToString(&cl->netchan.remoteAddress);

    val = Info_ValueForKey(cl->userinfo, "ip");
    if (val[0])
        len = strlen(ip) - strlen(val) + strlen(cl->userinfo);
    else
        len = strlen(ip) + 4 + strlen(cl->userinfo);

    if (len >= MAX_INFO_STRING)
        SV_DropClient(cl, "userinfo string length exceeded");
    else
        Info_SetValueForKey(cl->userinfo, "ip", ip);
}

constexpr int INFO_CHANGE_MIN_INTERVAL = 6000;            // 6 seconds is reasonable I suppose
[[maybe_unused]] constexpr int INFO_CHANGE_MAX_COUNT = 3; // only allow 3 changes within the 6 seconds

/*
==================
SV_UpdateUserinfo_f
==================
*/
static void SV_UpdateUserinfo_f(client_t* cl)
{
    const char* arg = Cmd_Argv(1);

    // Stop random empty /userinfo calls without hurting anything
    if (!arg || !*arg)
        return;

    Q_strncpyz(cl->userinfo, arg, sizeof(cl->userinfo));

#ifdef FINAL_BUILD
    if (cl->lastUserInfoChange > svs.time) {
        cl->lastUserInfoCount++;

        if (cl->lastUserInfoCount >= INFO_CHANGE_MAX_COUNT) {
            //	SV_SendServerCommand(cl, "print \"Warning: Too many info changes, last info ignored\n\"\n");
            SV_SendServerCommand(cl, "print \"@@@TOO_MANY_INFO\n\"\n");
            return;
        }
    }
    else
#endif
    {
        cl->lastUserInfoCount = 0;
        cl->lastUserInfoChange = svs.time + INFO_CHANGE_MIN_INTERVAL;
    }

    SV_UserinfoChanged(cl);
    // call prog code to allow overrides
    GVM_ClientUserinfoChanged(cl - svs.clients);
}

typedef struct ucmd_s {
    const char* name;
    void (*func)(client_t* cl);
} ucmd_t;

static ucmd_t ucmds[] = {{"userinfo", SV_UpdateUserinfo_f},
                         {"disconnect", SV_Disconnect_f},
                         {"cp", SV_VerifyPaks_f},
                         {"vdr", SV_ResetPureClient_f},
                         {"download", SV_BeginDownload_f},
                         {"nextdl", SV_NextDownload_f},
                         {"stopdl", SV_StopDownload_f},
                         {"donedl", SV_DoneDownload_f},

                         {nullptr, nullptr}};

/*
==================
SV_ExecuteClientCommand

Also called by bot code
==================
*/
void SV_ExecuteClientCommand(client_t* cl, const char* s, bool clientOK)
{
    ucmd_t* u;
    bool bProcessed = false;

    Cmd_TokenizeString(s);

    // see if it is a server level command
    for (u = ucmds; u->name; u++) {
        if (!strcmp(Cmd_Argv(0), u->name)) {
            u->func(cl);
            bProcessed = true;
            break;
        }
    }

    if (clientOK) {
        // pass unknown strings to the game
        if (!u->name && sv.state == serverState_t::SS_GAME && (cl->state == clientState_t::CS_ACTIVE || cl->state == clientState_t::CS_PRIMED)) {
            // strip \r \n and ;
            if (sv_filterCommands->integer) {
                Cmd_Args_Sanitize(MAX_CVAR_VALUE_STRING, "\n\r", "  ");
                if (sv_filterCommands->integer == 2) {
                    // also strip ';' for callvote
                    Cmd_Args_Sanitize(MAX_CVAR_VALUE_STRING, ";", " ");
                }
            }
            GVM_ClientCommand(cl - svs.clients);
        }
    }
    else if (!bProcessed)
        Q_DPrintln("client text ignored for {}: {}", cl->name, Cmd_Argv(0));
}

/*
===============
SV_ClientCommand
===============
*/
static bool SV_ClientCommand(client_t* cl, const eng::Command& command)
{
    const int seq = command.seq;
    char s[MAX_STRING_CHARS];
    bool clientOk = true;

    // see if we have already executed it
    if (cl->lastClientCommand >= seq) {
        return true;
    }

    // the decoded text, at most MAX_STRING_CHARS - 1 characters, format specifiers made harmless as the legacy string
    // reader did ('%' became '.')
    const uint32_t n = command.length < sizeof(s) - 1 ? command.length : (uint32_t)sizeof(s) - 1;
    for (uint32_t i = 0; i < n; i++) {
        s[i] = command.text[i] == '%' ? '.' : command.text[i];
    }
    s[n] = 0;

    Q_DPrintln("clientCommand: {} : {} : {}", cl->name, seq, s);

    // drop the connection if we have somehow lost commands
    if (seq > cl->lastClientCommand + 1) {
        Q_Println("Client {} lost {} clientCommands", cl->name, seq - cl->lastClientCommand + 1);
        SV_DropClient(cl, "Lost reliable commands");
        return false;
    }

    // malicious users may try using too many string commands
    // to lag other players.  If we decide that we want to stall
    // the command, we will stop processing the rest of the packet,
    // including the usercmd.  This causes flooders to lag themselves
    // but not other people
    // We don't do this when the client hasn't been active yet since its
    // normal to spam a lot of commands when downloading
    if (!com_cl_running->integer && cl->state >= clientState_t::CS_ACTIVE && sv_floodProtect->integer) {
        const int floodTime = (sv_floodProtect->integer == 1) ? 1000 : sv_floodProtect->integer;
        if (svs.time < (cl->lastReliableTime + floodTime)) {
            // ignore any other text messages from this client but let them keep playing
            // TTimo - moved the ignored verbose to the actual processing in SV_ExecuteClientCommand, only printing if the core doesn't intercept
            clientOk = false;
        }
        else {
            cl->lastReliableTime = svs.time;
        }
        if (sv_floodProtectSlow->integer) {
            cl->lastReliableTime = svs.time;
        }
    }

    SV_ExecuteClientCommand(cl, s, clientOk);

    cl->lastClientCommand = seq;
    Q_FormatTo(cl->lastClientCommandString, "{}", s);

    return true; // continue procesing
}

//==================================================================================

/*
==================
SV_ClientThink

Also called by bot code
==================
*/
void SV_ClientThink(client_t* cl, usercmd_t* cmd)
{
    cl->lastUsercmd = *cmd;

    if (cl->state != clientState_t::CS_ACTIVE) {
        return; // may have been kicked during the last usercmd
    }

    GVM_ClientThink(cl - svs.clients, nullptr);
}

/*
==================
SV_RunClientCommands

Runs, for every player in the game, one command at the coming tick, whose time is `time`: every
player's state at a tick is the result of its command of that tick, after the bots' commands and before the game frame.

- The command of the tick is the one whose time is in the tick (above time - frameMsec, up to time). How early it
  arrived is the player's input margin, sent in the next snapshot: the client keeps its command clock just far enough
  ahead for its commands to arrive before their tick.
- A command that comes after its tick gets no movement time, and what it newly pressed (buttons, a jump, the generic
  command) goes into the next command run: a short press acts a tick late instead of being lost (as Counter-Strike 2,
  which runs a late command with no movement time and keeps its button presses). Its margin is negative.
- A tick without a command runs the last one again, for SV_INPUT_REPEAT_MSEC, then an empty one (no movement, no
  button): a lost packet does not stop the player, a lost connection does.

The clients run in rising order of their numbers at one tick and in falling order at the next: within a tick the first
to move takes a contested place and the first to shoot kills first, and of any two clients each is first every other tick.
==================
*/
static void SV_FoldLateCommand(client_t* cl, const usercmd_t* late)
{
    cl->lateButtons |= late->buttons & ~cl->lastUsercmd.buttons;
    if (late->upmove > 0 && cl->lastUsercmd.upmove <= 0) {
        cl->lateUpmove = late->upmove;
    }
    if (late->generic_cmd) {
        cl->lateGeneric = late->generic_cmd;
    }
}

// an input margin in nanoseconds to whole milliseconds for the wire, rounded down: a client is never told more margin
// than its command had
static int SV_MarginMsec(int64_t margin)
{
    return static_cast<int>(margin >= 0 ? margin / 1'000'000 : -((-margin + 999999) / 1'000'000));
}

void SV_RunClientCommands(int time, int frameMsec)
{
    const int64_t now = Sys_Nanoseconds(); // the commands' arrivals are on this clock (NET_PacketNanoseconds)
    const int falling = (time / TICK_MSEC) & 1;

    for (int n = 0; n < sv_maxclients->integer; n++) {
        client_t* cl = &svs.clients[falling ? sv_maxclients->integer - 1 - n : n];
        if (cl->state != clientState_t::CS_ACTIVE || cl->netchan.remoteAddress.type == netadrtype_t::NA_BOT) {
            continue; // a bot's commands come from the game (SV_BotFrame)
        }

        netcodecStats_t& st = cl->netcodecStats;
        usercmd_t cmd{};
        bool own = false, measured = false;
        int64_t margin = 0; // in ns

        while (cl->inputFirst != cl->inputLast) {
            const int slot = cl->inputFirst & (SV_INPUT_BUFFER - 1);
            const usercmd_t& c = cl->inputCmds[slot];
            if (c.serverTime > time) {
                break; // waits for its tick
            }
            cl->inputFirst++;
            int64_t m;
            if (c.serverTime > time - frameMsec) {
                if (own) {
                    SV_FoldLateCommand(cl, &cmd); // two commands in one tick (times off the ticks): the last one runs
                }
                cmd = c;
                own = true;
                m = now - cl->inputArrival[slot];
            }
            else {
                // its tick ran a whole number of ticks before this one
                SV_FoldLateCommand(cl, &c);
                st.cmdsLate++;
                const int64_t ticksAgo = static_cast<int64_t>((time - c.serverTime) / frameMsec * frameMsec) * 1'000'000;
                m = Q_min(now - ticksAgo - cl->inputArrival[slot], int64_t{-1'000'000});
            }
            margin = measured ? Q_min(margin, m) : m;
            measured = true;
        }
        if (measured) {
            cl->inputMargin = SV_MarginMsec(margin);
            cl->inputMarginNew = true;
            st.marginMin = st.margins ? Q_min(st.marginMin, cl->inputMargin) : cl->inputMargin;
            st.margins++;
            st.marginSum += static_cast<double>(margin) / 1e6;
        }

        if (own) {
            cl->inputStarted = true;
            cl->inputRepeats = 0;
            st.cmdsOnTime++;
        }
        else {
            if (!cl->inputStarted) {
                continue; // no command of the player ran yet in this world: nothing to run again
            }
            cmd = cl->lastUsercmd;
            cmd.generic_cmd = 0; // a one-off command is not run twice
            if (++cl->inputRepeats > SV_INPUT_REPEAT_MSEC / TICK_MSEC) {
                cmd.forwardmove = cmd.rightmove = cmd.upmove = 0;
                cmd.buttons = buttonFlags_t::BUTTON_NONE;
            }
            st.cmdsMissing++;
        }

        // what the next tick without a command runs again: the command as the player sent it, not what a late one adds
        usercmd_t held = cmd;
        held.serverTime = time;

        cmd.serverTime = time;
        cmd.buttons |= cl->lateButtons;
        if (cmd.upmove <= 0 && cl->lateUpmove > 0) {
            cmd.upmove = (signed char)cl->lateUpmove;
        }
        if (!cmd.generic_cmd) {
            cmd.generic_cmd = (byte)cl->lateGeneric;
        }
        cl->lateButtons = buttonFlags_t::BUTTON_NONE;
        cl->lateUpmove = cl->lateGeneric = 0;

        SV_ClientThink(cl, &cmd);
        cl->lastUsercmd = held;
    }
}

/*
==================
SV_UserMove

The message usually contains all the movement commands
that were in the last three packets, so that the information
in dropped packets can be recovered.

On very fast clients, there may be multiple usercmd packed into
each of the backup packets.
==================
*/
static void SV_UserMove(client_t* cl, const eng::ClientPacket& packet, bool delta)
{
    int i;
    int cmdCount;
    usercmd_t cmds[MAX_PACKET_USERCMDS];

    if (delta) {
        cl->deltaMessage = cl->messageAcknowledge;
    }
    else {
        cl->deltaMessage = -1;
    }

    cmdCount = (int)packet.numUserCmds;

    if (cmdCount < 1) {
        Q_Println("cmdCount < 1");
        return;
    }

    if (cmdCount > MAX_PACKET_USERCMDS) {
        Q_Println("cmdCount > MAX_PACKET_USERCMDS");
        return;
    }

    Com_Memcpy(cmds, packet.userCmds, cmdCount * sizeof(usercmd_t));
    for (i = 0; i < cmdCount; i++) {
        // a client makes its moves -127 to 127 (ClampChar), but the server does not trust what it receives: a modified
        // client's -128 would move 128 / 127 as fast (OpenJK's packet reader did the same)
        if (cmds[i].forwardmove == -128) {
            cmds[i].forwardmove = -127;
        }
        if (cmds[i].rightmove == -128) {
            cmds[i].rightmove = -127;
        }
        if (cmds[i].upmove == -128) {
            cmds[i].upmove = -127;
        }
    }
    if (sv_legacyFixes->integer) {
        for (i = 0; i < cmdCount; i++) {
            // block "charge jump" and other nonsense
            const forcePowers_t forcesel = static_cast<forcePowers_t>(cmds[i].forcesel);
            if (forcesel == forcePowers_t::FP_LEVITATION || forcesel >= forcePowers_t::NUM_FORCE_POWERS) {
                cmds[i].forcesel = 0xFFu;
            }

            // affects speed calculation
            cmds[i].angles[ROLL] = 0;
        }
    }

    // save the real time of the first acknowledge of the message for the ping calculation, while its slot still holds
    // it (a message being sent in fragments already took the slot SV_PING_WINDOW messages back)
    if (cl->netchan.outgoingSequence - cl->messageAcknowledge < SV_PING_WINDOW) {
        auto& ping = cl->pingTimes[cl->messageAcknowledge & (SV_PING_WINDOW - 1)];
        if (!ping.isAcked) {
            ping.isAcked = true;
            ping.acked = NET_PacketMilliseconds();
        }
    }

    // TTimo
    // catch the no-cp-yet situation before SV_ClientEnterWorld
    // if CS_ACTIVE, then it's time to trigger a new gamestate emission
    // if not, then we are getting remaining parasite usermove commands, which we should ignore
    if (sv_pure->integer != 0 && cl->pureAuthentic == 0 && !cl->gotCP) {
        if (cl->state == clientState_t::CS_ACTIVE) {
            // we didn't get a cp yet, don't assume anything and just send the gamestate all over again
            Q_DPrintln("{}: didn't get cp command, resending gamestate", cl->name);
            SV_SendClientGameState(cl);
        }
        return;
    }

    // if this is the first usercmd we have received
    // this gamestate, put the client into the world
    if (cl->state == clientState_t::CS_PRIMED) {
        SV_ClientEnterWorld(cl, &cmds[0]);
        // the moves can be processed normaly
    }

    // a bad cp command was sent, drop the client
    if (sv_pure->integer != 0 && cl->pureAuthentic == 0) {
        SV_DropClient(cl, "Cannot validate pure client!");
        return;
    }

    if (cl->state != clientState_t::CS_ACTIVE) {
        cl->deltaMessage = -1;
        return;
    }

    const int64_t arrival = NET_PacketNanoseconds();

    // usually, the first couple commands will be duplicates
    // of ones we have previously received, but the servertimes
    // in the commands will cause them to be immediately discarded
    for (i = 0; i < cmdCount; i++) {
        // if this is a cmd from before a map_restart ignore it
        if (cmds[i].serverTime > cmds[cmdCount - 1].serverTime) {
            continue;
        }
        // extremely lagged or cmd from before a map_restart
        // if ( cmds[i].serverTime > svs.time + 3000 ) {
        //	continue;
        //}
        // don't keep a cmd already received: these old cmds are included by CL_PACKET_DUP
        if (cmds[i].serverTime <= cl->inputNewest) {
            continue;
        }
        // a client's clock that lost its way: the margin tells it how far ahead it is
        if (cmds[i].serverTime > sv.time + SV_INPUT_AHEAD_MSEC) {
            cl->inputMargin = cmds[i].serverTime - sv.time;
            cl->inputMarginNew = true;
            continue;
        }
        if (cl->inputLast - cl->inputFirst == SV_INPUT_BUFFER) {
            break; // a client SV_INPUT_BUFFER commands ahead of the ticks: the rest waits for its next packets
        }
        cl->inputCmds[cl->inputLast & (SV_INPUT_BUFFER - 1)] = cmds[i];
        cl->inputArrival[cl->inputLast & (SV_INPUT_BUFFER - 1)] = arrival;
        cl->inputNewest = cmds[i].serverTime;
        cl->inputLast++;
    }
}

/*
===========================================================================

USER CMD EXECUTION

===========================================================================
*/

/*
===================
SV_ExecuteClientMessage

Parse a client packet, decoded by netcodec (sv_netcodec.cpp)
===================
*/
void SV_ExecuteClientMessage(client_t* cl, msg_t* msg)
{
    int serverId;

    const eng::ClientPacket* packet = SV_NetcodecDecodeClientPacket(cl, msg);
    if (!packet) {
        return; // malformed, or coded against a message the server no longer holds
    }

    serverId = packet->serverId;
    cl->messageAcknowledge = packet->ack;

    if (cl->messageAcknowledge < 0) {
        // usually only hackers create messages like this
        // it is more annoying for them to let them hanging
        // SV_DropClient( cl, "illegible client message" );
        return;
    }

    cl->reliableAcknowledge = packet->reliableAck;

    // NOTE: when the client message is fux0red the acknowledgement numbers
    // can be out of range, this could cause the server to send thousands of server
    // commands which the server thinks are not yet acknowledged in SV_UpdateServerCommandsToClient
    if (cl->reliableAcknowledge < cl->reliableSequence - MAX_RELIABLE_COMMANDS) {
        // usually only hackers create messages like this
        // it is more annoying for them to let them hanging
        // SV_DropClient( cl, "illegible client message" );
        cl->reliableAcknowledge = cl->reliableSequence;
        return;
    }
    // if this is a usercmd from a previous gamestate,
    // ignore it or retransmit the current gamestate
    //
    // if the client was downloading, let it stay at whatever serverId and
    // gamestate it was at.  This allows it to keep downloading even when
    // the gamestate changes.  After the download is finished, we'll
    // notice and send it a new game state
    //
    // https://zerowing.idsoftware.com/bugzilla/show_bug.cgi?id=536
    // don't drop as long as previous command was a nextdl, after a dl is done, downloadName is set back to ""
    // but we still need to read the next message to move to next download or send gamestate
    // I don't like this hack though, it must have been working fine at some point, suspecting the fix is somewhere else
    if (serverId != sv.serverId && !*cl->downloadName && !strstr(cl->lastClientCommandString, "nextdl")) {
        if (serverId >= sv.restartedServerId && serverId < sv.serverId) { // TTimo - use a comparison here to catch multiple map_restart
            // they just haven't caught the map_restart yet
            Q_DPrintln("{} : ignoring pre map_restart / outdated client message", cl->name);
            return;
        }
        // if we can tell that the client has dropped the last
        // gamestate we sent them, resend it
        // Fix for https://bugzilla.icculus.org/show_bug.cgi?id=6324
        if (cl->state != clientState_t::CS_ACTIVE && cl->messageAcknowledge > cl->gamestateMessageNum) {
            Q_DPrintln("{} : dropped gamestate, resending", cl->name);
            SV_SendClientGameState(cl);
        }
        return;
    }

    // this client has acknowledged the new gamestate so it's
    // safe to start sending it the real time again
    if (cl->oldServerTime && serverId == sv.serverId) {
        Q_DPrintln("{} acknowledged gamestate", cl->name);
        cl->oldServerTime = 0;
    }

    // the client commands not yet acknowledged
    for (uint32_t i = 0; i < packet->numCommands; i++) {
        if (!SV_ClientCommand(cl, packet->commands[i])) {
            return; // we couldn't execute it because of the flood protection
        }
        if (cl->state == clientState_t::CS_ZOMBIE) {
            return; // disconnect command
        }
    }

    // the usercmd_t
    if (packet->move != eng::Move::kNone) {
        SV_UserMove(cl, *packet, packet->move == eng::Move::kDelta ? true : false);
    }
}
