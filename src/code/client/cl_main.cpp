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

// cl_main.c  -- client main loop

#include <server/exe_headers.h>

#include "client.h"
#include "client_ui.h"
#include <limits.h>
#include <ghoul2/G2.h>
#include <qcommon/stringed_ingame.h>
#include <shared/sys/sys_loadlib.h>
#include <shared/platform/engine/engine.h>
#include <qcommon/ojk_saved_game.h>

constexpr int RETRANSMIT_TIMEOUT = 3000; // time between connection packet retransmits

cvar_t* cl_renderer;

cvar_t* cl_nodelta;
cvar_t* cl_debugMove;

cvar_t* cl_noprint;

cvar_t* cl_timeout;
cvar_t* cl_packetdup;
cvar_t* cl_timeNudge;
cvar_t* cl_showTimeDelta;
cvar_t* cl_newClock = nullptr;

cvar_t* cl_shownet;

cvar_t* cl_pano;
cvar_t* cl_panoNumShots;
cvar_t* cl_skippingcin;
cvar_t* cl_endcredits;

cvar_t* cl_freelook;
cvar_t* cl_sensitivity;

cvar_t* cl_mouseAccel;
cvar_t* cl_mouseAccelOffset;
cvar_t* cl_mouseAccelStyle;
cvar_t* cl_showMouseRate;
cvar_t* cl_framerate;

cvar_t* m_pitch;
cvar_t* m_yaw;
cvar_t* m_forward;
cvar_t* m_side;
cvar_t* m_filter;

cvar_t* cl_activeAction;

cvar_t* cl_allowAltEnter;

cvar_t* cl_inGameVideo;

clientActive_t cl;
clientConnection_t clc;
clientStatic_t cls;

// Structure containing functions exported from refresh DLL
refexport_t re;
static void* rendererLib = nullptr;

// RAZFIXME: BAD BAD, maybe? had to move it out of ghoul2_shared.h -> CGhoul2Info_v at the least..
IGhoul2InfoArray& _TheGhoul2InfoArray(void)
{
    return re.TheGhoul2InfoArray();
}

static void CL_ShutdownRef(bool restarting);
void CL_InitRef(void);
void CL_CheckForResend(void);

/*
=======================================================================

CLIENT RELIABLE COMMAND COMMUNICATION

=======================================================================
*/

/*
======================
CL_AddReliableCommand

The given command will be transmitted to the server, and is gauranteed to
not have future usercmd_t executed before it is executed
======================
*/
void CL_AddReliableCommand(const char* cmd)
{
    int index;

    // if we would be losing an old command that hasn't been acknowledged,
    // we must drop the connection
    if (clc.reliableSequence - clc.reliableAcknowledge > MAX_RELIABLE_COMMANDS) {
        Q_Error(errorParm_t::ERR_DROP, "Client command overflow");
    }
    clc.reliableSequence++;
    index = clc.reliableSequence & (MAX_RELIABLE_COMMANDS - 1);
    if (clc.reliableCommands[index]) {
        Mem_Free(clc.reliableCommands[index]);
    }
    clc.reliableCommands[index] = Mem_CopyString(cmd);
}

//======================================================================

/*
=================
CL_FlushMemory

Called by CL_MapLoading, CL_Connect_f, and CL_ParseGamestate the only
ways a client gets into a game
Also called by Q_Error
=================
*/
void CL_FlushMemory(void)
{

    // clear sounds (moved higher up within this func to avoid the odd sound stutter)
    SND_StopAll();

    // unload the old VM
    CL_ShutdownCGame();

    CL_ShutdownUI();

    if (re.Shutdown) {
        re.Shutdown(false, false); // don't destroy window or context
    }

    // rwwFIXMEFIXME: The game server appears to continue running, so clearing common bsp data causes crashing and other bad things
    /*
    CM_ClearMap();
    */

    cls.soundRegistered = false;
    cls.rendererStarted = false;
}

/*
=====================
CL_MapLoading

A local server is starting to load a map, so update the
screen to let the user know about it, then stop the cgame,
the ui and the renderer, whose memory the server empties
=====================
*/
void CL_MapLoading(void)
{
    if (!com_cl_running->integer) {
        return;
    }

    Con_Close();
    Key_SetCatcher(keyCatchFlags_t::KEYCATCH_NONE);

    // if we are already connected to the local host, stay connected
    if (cls.state >= connstate_t::CA_CONNECTED && !Q_stricmp(cls.servername, "localhost")) {
        cls.state = connstate_t::CA_CONNECTED; // so the connect screen is drawn
        memset(cls.updateInfoString, 0, sizeof(cls.updateInfoString));
        //		memset( clc.serverMessage, 0, sizeof( clc.serverMessage ) );
        memset(&cl.gameState, 0, sizeof(cl.gameState));
        clc.lastPacketSentTime = -9999;
        SCR_UpdateScreen();
    }
    else {
        // clear nextmap so the cinematic shutdown doesn't execute it
        Cvar_Set("nextmap", "");
        CL_Disconnect();
        Q_strncpyz(cls.servername, "localhost", sizeof(cls.servername));
        cls.state = connstate_t::CA_CHALLENGING; // so the connect screen is drawn
        Key_SetCatcher(keyCatchFlags_t::KEYCATCH_NONE);
        SCR_UpdateScreen();
        clc.connectTime = -RETRANSMIT_TIMEOUT;
        NET_StringToAdr(cls.servername, &clc.serverAddress);
        // we don't need a challenge on the localhost

        CL_CheckForResend();
    }

    CL_FlushMemory();
}

/*
=====================
CL_ClearState

Called before parsing a gamestate
=====================
*/
void CL_ClearState(void)
{
    CL_ShutdownCGame();

    SND_StopAll();

    memset(&cl, 0, sizeof(cl));
}

/*
=====================
CL_FreeReliableCommands

Wipes all reliableCommands strings from clc
=====================
*/
void CL_FreeReliableCommands(void)
{
    // wipe the client connection
    for (int i = 0; i < MAX_RELIABLE_COMMANDS; i++) {
        if (clc.reliableCommands[i]) {
            Mem_Free(clc.reliableCommands[i]);
            clc.reliableCommands[i] = nullptr;
        }
    }
}

/*
=====================
CL_Disconnect

Called when a connection, or cinematic is being terminated.
Goes from a connected state to either a menu state or a console state
Sends a disconnect message to the server
This is also called on Q_Error and Com_Quit, so it shouldn't cause any errors
=====================
*/
void CL_Disconnect(void)
{
    if (!com_cl_running || !com_cl_running->integer) {
        return;
    }

    if (cls.uiStarted)
        UI_SetActiveMenu(nullptr, nullptr);

    SCR_StopCinematic();

    // the level's reverb zones left, so that no reverb is computed in the menus (its sounds stop with the client's state)
    SND_LoadZones("");

    // send a disconnect message to the server
    // send it a few times in case one is dropped
    if (cls.state >= connstate_t::CA_CONNECTED) {
        CL_AddReliableCommand("disconnect");
        CL_WritePacket();
        CL_WritePacket();
        CL_WritePacket();
    }

    CL_ClearState();

    CL_FreeReliableCommands();

    extern void CL_FreeServerCommands(void);
    CL_FreeServerCommands();

    memset(&clc, 0, sizeof(clc));

    cls.state = connstate_t::CA_DISCONNECTED;

    // allow cheats locally
    Cvar_Set("timescale", "1");         // jic we were skipping
    Cvar_Set("skippingCinematic", "0"); // jic we were skipping
}

/*
===================
CL_ForwardCommandToServer

adds the current command line as a clientCommand
things like godmode, noclip, etc, are commands directed to the server,
so when they are typed in at the console, they will need to be forwarded.
===================
*/
void CL_ForwardCommandToServer(void)
{
    const char* cmd;
    char string[MAX_STRING_CHARS];

    cmd = Cmd_Argv(0);

    // ignore key up commands
    if (cmd[0] == '-') {
        return;
    }

    if (cls.state != connstate_t::CA_ACTIVE || cmd[0] == '+') {
        Q_Println("Unknown command \"{}\"", cmd);
        return;
    }

    if (Cmd_Argc() > 1) {
        Q_FormatTo(string, "{} {}", cmd, Cmd_Args());
    }
    else {
        Q_strncpyz(string, cmd, sizeof(string));
    }

    CL_AddReliableCommand(string);
}

/*
======================================================================

CONSOLE COMMANDS

======================================================================
*/

/*
==================
CL_ForwardToServer_f
==================
*/
void CL_ForwardToServer_f(void)
{
    if (cls.state != connstate_t::CA_ACTIVE) {
        Q_Println("Not connected to a server.");
        return;
    }

    // don't forward the first argument
    if (Cmd_Argc() > 1) {
        CL_AddReliableCommand(Cmd_Args());
    }
}

/*
==================
CL_Disconnect_f
==================
*/
void CL_Disconnect_f(void)
{
    SCR_StopCinematic();

    // FIXME:
    //  TA codebase added additional CA_CINEMATIC check below, presumably so they could play cinematics
    //	in the menus when disconnected, although having the SCR_StopCinematic() call above is weird.
    //  Either there's a bug, or the new version of that function conditionally-doesn't stop cinematics...
    //
    if (cls.state != connstate_t::CA_DISCONNECTED && cls.state != connstate_t::CA_CINEMATIC) {
        Q_Error(errorParm_t::ERR_DISCONNECT, "Disconnected from server");
    }
}

/*
=================
CL_Vid_Restart_f

Restart the video subsystem
=================
*/
void CL_Vid_Restart_f(void)
{
    SND_StopAll(); // don't let them loop during the restart
    SND_BeginRegistration();
    CL_ShutdownRef(true);
    CL_ShutdownUI();
    CL_ShutdownCGame();

    // the renderer's memory emptied, with what the server registered in it: the new renderer registers it all again
    Mem_Reset(memory::Arena::LEVEL);
    Mem_Reset(memory::Arena::RENDERING);

    // rww - sof2mp does this here, but it seems to cause problems in this codebase.
    //	CM_ClearMap();

    cls.rendererStarted = false;
    cls.uiStarted = false;
    cls.cgameStarted = false;
    cls.soundRegistered = false;

    CL_InitRef();

    CL_StartHunkUsers();

    // unpause so the cgame definately gets a snapshot and renders a frame
    Cvar_Set("cl_paused", "0");
}

/*
=================
CL_Snd_Restart_f

Restart the sound subsystem: the sounds registered keep their handles, the ambient sets and the music come back
=================
*/
void CL_Snd_Restart_f(void)
{
    SND_Restart();
}

/*
=================
CL_UpdateMusicState

The dynamic music's state the game asks for, at every frame (a music started again goes back to explore until it is given
the state again)
=================
*/
static void CL_UpdateMusicState(void)
{
    const int offset = cl.gameState.stringOffsets[CS_DYNAMIC_MUSIC_STATE];

    if (!offset) {
        return;
    }

    const char* request = cl.gameState.stringData + offset;
    sound::MusicState state = sound::MusicState::Explore;

    if (!Q_stricmpn(request, "silence", 7)) {
        state = sound::MusicState::Silence;
    }
    else if (!Q_stricmpn(request, "action", 6)) {
        state = sound::MusicState::Action;
    }
    else if (!Q_stricmpn(request, "boss", 4)) {
        state = sound::MusicState::Boss;
    }
    else if (!Q_stricmpn(request, "death", 5)) {
        state = sound::MusicState::Death;
    }

    SND_SetMusicState(state);
}
/*
==================
CL_Configstrings_f
==================
*/
void CL_Configstrings_f(void)
{
    int i;
    int ofs;

    if (cls.state != connstate_t::CA_ACTIVE) {
        Q_Println("Not connected to a server.");
        return;
    }

    for (i = 0; i < MAX_CONFIGSTRINGS; i++) {
        ofs = cl.gameState.stringOffsets[i];
        if (!ofs) {
            continue;
        }
        Q_Println("{:4}: {}", i, cl.gameState.stringData + ofs);
    }
}

/*
==============
CL_Clientinfo_f
==============
*/
void CL_Clientinfo_f(void)
{
    Q_Println("--------- Client Information ---------");
    Q_Println("state: {}", cls.state);
    Q_Println("Server: {}", cls.servername);
    Q_Println("User info settings:");
    Info_Print(Cvar_InfoString(cvarFlags_t::CVAR_USERINFO));
    Q_Println("--------------------------------------");
}

//====================================================================

void UI_UpdateConnectionString(const char* string);

/*
=================
CL_CheckForResend

Resend a connect message if the last one has timed out
=================
*/
void CL_CheckForResend(void)
{
    int port;
    char info[MAX_INFO_STRING];

    //	if ( cls.state == connstate_t::CA_CINEMATIC )
    if (cls.state == connstate_t::CA_CINEMATIC || CL_IsRunningInGameCinematic()) {
        return;
    }

    // resend if we haven't gotten a reply yet
    if (cls.state < connstate_t::CA_CONNECTING || cls.state > connstate_t::CA_CHALLENGING) {
        return;
    }

    if (cls.realtime - clc.connectTime < RETRANSMIT_TIMEOUT) {
        return;
    }

    clc.connectTime = cls.realtime; // for retransmit requests
    clc.connectPacketCount++;

    // requesting a challenge
    switch (cls.state) {
    case connstate_t::CA_CONNECTING:
        UI_UpdateConnectionString(Q_Format("({})", clc.connectPacketCount).c_str());

        NET_OutOfBandPrint(netsrc_t::NS_CLIENT, clc.serverAddress, "getchallenge");
        break;

    case connstate_t::CA_CHALLENGING:
        // sending back the challenge
        port = Cvar_VariableIntegerValue("net_qport");

        UI_UpdateConnectionString(Q_Format("({})", clc.connectPacketCount).c_str());

        Q_strncpyz(info, Cvar_InfoString(cvarFlags_t::CVAR_USERINFO), sizeof(info));
        Info_SetValueForKey(info, "protocol", Q_Format("{}", PROTOCOL_VERSION).c_str());
        Info_SetValueForKey(info, "qport", Q_Format("{}", port).c_str());
        Info_SetValueForKey(info, "challenge", Q_Format("{}", clc.challenge).c_str());
        NET_OutOfBandPrint(netsrc_t::NS_CLIENT, clc.serverAddress, "connect \"{}\"", info);
        // the most current userinfo has been sent, so watch for any
        // newer changes to userinfo variables
        cvar_modifiedFlags &= ~cvarFlags_t::CVAR_USERINFO;
        break;

    default:
        Q_Error(errorParm_t::ERR_FATAL, "CL_CheckForResend: bad cls.state");
    }
}

/*
===================
CL_DisconnectPacket

Sometimes the server can drop the client and the netchan based
disconnect can be lost.  If the client continues to send packets
to the server, the server will send out of band disconnect packets
to the client so it doesn't have to wait for the full timeout period.
===================
*/
void CL_DisconnectPacket(netadr_t from)
{
    if (cls.state != connstate_t::CA_ACTIVE) {
        return;
    }

    // if not from our server, ignore it
    if (!NET_CompareAdr(from, clc.netchan.remoteAddress)) {
        return;
    }

    // if we have received packets within three seconds, ignore it
    // (it might be a malicious spoof)
    if (cls.realtime - clc.lastPacketTime < 3000) {
        return;
    }

    // drop the connection (FIXME: connection dropped dialog)
    Q_Println("Server disconnected for unknown reason");
    CL_Disconnect();
}

/*
=================
CL_ConnectionlessPacket

Responses to broadcasts, etc
=================
*/
void CL_ConnectionlessPacket(netadr_t from, msg_t* msg)
{
    char* s;
    const char* c;

    MSG_BeginReading(msg);
    MSG_ReadLong(msg); // skip the -1

    s = MSG_ReadStringLine(msg);

    Cmd_TokenizeString(s);

    c = Cmd_Argv(0);

    Q_DPrintln("CL packet {}: {}", NET_AdrToString(from), c);

    // challenge from the server we are connecting to
    if (!strcmp(c, "challengeResponse")) {
        if (cls.state != connstate_t::CA_CONNECTING) {
            Q_Println("Unwanted challenge response received.  Ignored.");
        }
        else {
            // start sending challenge repsonse instead of challenge request packets
            clc.challenge = atoi(Cmd_Argv(1));
            cls.state = connstate_t::CA_CHALLENGING;
            clc.connectPacketCount = 0;
            clc.connectTime = -99999;

            // take this address as the new server address.  This allows
            // a server proxy to hand off connections to multiple servers
            clc.serverAddress = from;
        }
        return;
    }

    // server connection
    if (!strcmp(c, "connectResponse")) {
        if (cls.state >= connstate_t::CA_CONNECTED) {
            Q_Println("Dup connect received.  Ignored.");
            return;
        }
        if (cls.state != connstate_t::CA_CHALLENGING) {
            Q_Println("connectResponse packet while not connecting.  Ignored.");
            return;
        }
        if (!NET_CompareBaseAdr(from, clc.serverAddress)) {
            Q_Println("connectResponse from a different address.  Ignored.");
            Q_Println("{} should have been {}", NET_AdrToString(from), NET_AdrToString(clc.serverAddress));
            return;
        }
        Netchan_Setup(netsrc_t::NS_CLIENT, &clc.netchan, from, Cvar_VariableIntegerValue("net_qport"));
        cls.state = connstate_t::CA_CONNECTED;
        clc.lastPacketSentTime = -9999; // send first packet immediately
        return;
    }

    // a disconnect message from the server, which will happen if the server
    // dropped the connection but it is still getting packets from us
    if (!strcmp(c, "disconnect")) {
        CL_DisconnectPacket(from);
        return;
    }

    // echo request from server
    if (!strcmp(c, "echo")) {
        NET_OutOfBandPrint(netsrc_t::NS_CLIENT, from, "{}", Cmd_Argv(1));
        return;
    }

    // print request from server
    if (!strcmp(c, "print")) {
        s = MSG_ReadString(msg);
        UI_UpdateConnectionMessageString(s);
        Q_Print("{}", s);
        return;
    }

    Q_DPrintln("Unknown connectionless packet command.");
}

/*
=================
CL_PacketEvent

A packet has arrived from the main event loop
=================
*/
void CL_PacketEvent(netadr_t from, msg_t* msg)
{
    clc.lastPacketTime = cls.realtime;

    if (msg->cursize >= 4 && *(int*)msg->data == -1) {
        CL_ConnectionlessPacket(from, msg);
        return;
    }

    if (cls.state < connstate_t::CA_CONNECTED) {
        return; // can't be a valid sequenced packet
    }

    if (msg->cursize < 8) {
        Q_Println("{}: Runt packet", NET_AdrToString(from));
        return;
    }

    //
    // packet from server
    //
    if (!NET_CompareAdr(from, clc.netchan.remoteAddress)) {
        Q_DPrintln("{}:sequenced packet without connection", NET_AdrToString(from));
        // FIXME: send a client disconnect?
        return;
    }

    if (!Netchan_Process(&clc.netchan, msg)) {
        return; // out of order, duplicated, etc
    }

    clc.lastPacketTime = cls.realtime;
    CL_ParseServerMessage(msg);
}

/*
==================
CL_CheckTimeout

==================
*/
void CL_CheckTimeout(void)
{
    //
    // check timeout
    //
    if ((!CL_CheckPaused() || !sv_paused->integer)
        //		&& cls.state >= connstate_t::CA_CONNECTED && cls.state != connstate_t::CA_CINEMATIC
        && cls.state >= connstate_t::CA_CONNECTED && (cls.state != connstate_t::CA_CINEMATIC && !CL_IsRunningInGameCinematic()) &&
        cls.realtime - clc.lastPacketTime > cl_timeout->value * 1000) {
        if (++cl.timeoutcount > 5) { // timeoutcount saves debugger
            Q_Println("\nServer connection timed out.");
            CL_Disconnect();
            return;
        }
    }
    else {
        cl.timeoutcount = 0;
    }
}

/*
==================
CL_CheckPaused
Check whether client has been paused.
==================
*/
bool CL_CheckPaused(void)
{
    // if cl_paused->modified is set, the cvar has only been changed in
    // this frame. Keep paused in this frame to ensure the server doesn't
    // lag behind.
    if (cl_paused->integer || cl_paused->modified)
        return true;

    return false;
}

//============================================================================

/*
==================
CL_CheckUserinfo

==================
*/
void CL_CheckUserinfo(void)
{
    if (cls.state < connstate_t::CA_CHALLENGING) {
        return;
    }
    // don't overflow the reliable command buffer when paused
    if (CL_CheckPaused()) {
        return;
    }
    // send a reliable userinfo update if needed
    if (Any(cvar_modifiedFlags & cvarFlags_t::CVAR_USERINFO)) {
        cvar_modifiedFlags &= ~cvarFlags_t::CVAR_USERINFO;
        CL_AddReliableCommand(Q_Format("userinfo \"{}\"", Cvar_InfoString(cvarFlags_t::CVAR_USERINFO)).c_str());
    }
}

// the client's sound frame, run before the screen's swap (SCR_UpdateScreen): the dynamic music's state the game asks
// for in its configstring, then the sound's frame
static void CL_UpdateSound(void)
{
    CL_UpdateMusicState();
    SND_Frame(cls.realtime);
}

/*
==================
CL_Frame

==================
*/
extern cvar_t* cl_newClock;
static unsigned int frameCount;
float avgFrametime = 0.0;
void CL_Frame(int msec, float fractionMsec)
{

    if (!com_cl_running->integer) {
        return;
    }

    // load the ref / cgame if needed
    CL_StartHunkUsers();

    if (cls.state == connstate_t::CA_DISCONNECTED && !Any(Key_GetCatcher() & keyCatchFlags_t::KEYCATCH_UI) && !com_sv_running->integer) {
        // if disconnected, bring up the menu
        if (!CL_CheckPendingCinematic()) // this avoid having the menu flash for one frame before pending cinematics
        {
            UI_SetActiveMenu("mainMenu", nullptr);
        }
    }

    // save the msec before checking pause
    cls.realFrametime = msec;

    // decide the simulation time
    cls.frametime = msec;
    if (cl_framerate->integer) {
        avgFrametime += msec;
        char mess[256];
        if (!(frameCount & 0x1f)) {
            Q_FormatTo(mess, "Frame rate={:f}\n\n", 1000.0f * (1.0 / (avgFrametime / 32.0f)));
            //		OutputDebugString(mess);
            Q_Print("{}", mess);
            avgFrametime = 0.0f;
        }
        frameCount++;
    }
    cls.frametimeFraction = fractionMsec;
    cls.realtime += msec;
    cls.realtimeFraction += fractionMsec;
    if (cls.realtimeFraction >= 1.0f) {
        if (cl_newClock && cl_newClock->integer) {
            cls.realtime++;
        }
        cls.realtimeFraction -= 1.0f;
    }
    if (cl_timegraph->integer) {
        SCR_DebugGraph(cls.realFrametime * 0.25, 0);
    }

    // see if we need to update any userinfo
    CL_CheckUserinfo();

    // if we haven't gotten a packet in a long time,
    // drop the connection
    CL_CheckTimeout();

    // decide on the serverTime to render, then send intentions made at that time, which the server runs at once: the
    // frame draws the player as the server moved it with the frame's own command (CG_PredictPlayerState)
    CL_SetCGameTime();
    CL_SendCmd();
    Com_RunServerPackets();

    // resend a connection request if necessary
    CL_CheckForResend();

    if (cl_pano->integer && cls.state == connstate_t::CA_ACTIVE) { // grab some panoramic shots
        int i = 1;
        int pref = cl_pano->integer;
        int oldnoprint = cl_noprint->integer;
        Con_Close();
        cl_noprint->integer = 1; // hide the screen shot msgs
        for (; i <= cl_panoNumShots->integer; i++) {
            Cvar_SetValue("pano", i);
            SCR_UpdateScreen();                                                                            // update the screen
            Cbuf_ExecuteText(cbufExec_t::EXEC_NOW, Q_Format("screenshot {}pano{:02}\n", pref, i).c_str()); // grab this screen
        }
        Cvar_SetValue("pano", 0); // done
        cl_noprint->integer = oldnoprint;
    }

    if (cl_skippingcin->integer && !cl_endcredits->integer && !com_developer->integer) {
        if (cl_skippingcin->modified) {
            SND_StopSounds(); // kill em all but music
            cl_skippingcin->modified = false;
            Q_Print(S_COLOR_YELLOW "{}", SE_GetString("CON_TEXT_SKIPPING"));
            SCR_UpdateScreen();
        }

        // update audio
        CL_UpdateSound();
    }
    else {
        // update the screen, and the audio before the screen's swap
        SCR_UpdateScreen(CL_UpdateSound);
    }

    // advance local effects for next frame
    SCR_RunCinematic();

    Con_RunConsole();

    cls.framecount++;
}

//============================================================================

/*
============
CL_ShutdownRef
============
*/
static void CL_ShutdownRef(bool restarting)
{
    if (re.Shutdown) {
        re.Shutdown(true, restarting);
    }

    memset(&re, 0, sizeof(re));

    if (rendererLib != nullptr) {
        Sys_UnloadDll(rendererLib);
        rendererLib = nullptr;
    }
}

/*
============================
CL_StartSound

Convenience function for the sound system to be started
REALLY early on Xbox, helps with memory fragmentation.
============================
*/
void CL_StartSound(void)
{
    if (!cls.soundStarted) {
        cls.soundStarted = true;
        SND_Init();
    }

    if (!cls.soundRegistered) {
        cls.soundRegistered = true;
        SND_BeginRegistration();
    }
}

/*
============
CL_SetPointerImage

The menus' pointer is the system's own, with the game's image at the size the menus drew it: 48 of their 640 by 480,
whatever the window's size
============
*/
static void CL_SetPointerImage(void)
{
    constexpr int POINTER_SIZE = 48;
    byte* pic = nullptr;
    int width = 0;
    int height = 0;

    // the image of the shader "cursor", which the menus of both games name as their pointer
    re.R_LoadImage("gfx/menus/cursor1", &pic, &width, &height);
    if (!pic) {
        Q_PrintlnWarning("the menus' pointer image gfx/menus/cursor1 was not found");
        return;
    }

    const platform::Image image{.rgba = {pic, static_cast<size_t>(width) * height * 4}, .size = {.width = width, .height = height}};
    const platform::PixelSize shown{.width = POINTER_SIZE * cls.glconfig.vidWidth / SCREEN_WIDTH,
                                    .height = POINTER_SIZE * cls.glconfig.vidHeight / SCREEN_HEIGHT};
    if (!Platform_SetPointerImage(image, shown)) {
        Q_PrintlnWarning("the menus' pointer image could not be given to the system");
    }
    Mem_Free(pic);
}

/*
============
CL_DisplayChanged
============
*/
void CL_DisplayChanged(void)
{
    if (!cls.rendererStarted) {
        return;
    }

    const int width = cls.glconfig.vidWidth;
    const int height = cls.glconfig.vidHeight;
    re.DisplayChanged(&cls.glconfig);

    // the pointer's image is shown at a size in the window's pixels
    if (cls.glconfig.vidWidth != width || cls.glconfig.vidHeight != height) {
        CL_SetPointerImage();
    }

    // also at the same size in another state (a window as large as its screen made borderless fullscreen): the video
    // menu's display rows show the state
    if (cls.uiStarted) {
        UI_DisplayChanged();
    }

    if (cls.cgameStarted) {
        CL_CGameDisplayChanged();
    }
}

/*
============
CL_InitRenderer
============
*/
void CL_InitRenderer(void)
{
    // this sets up the renderer and calls R_Init
    re.BeginRegistration(&cls.glconfig);

    // load character sets
    cls.charSetShader = re.RegisterShaderNoMip("gfx/2d/charsgrid_med");
    cls.consoleFont = re.RegisterFont("ocr_a");
    cls.whiteShader = re.RegisterShader("white");
    cls.consoleShader = re.RegisterShader("console");
    g_console_field_width = cls.glconfig.vidWidth / SMALLCHAR_WIDTH - 2;
    g_consoleField.widthInChars = g_console_field_width;
    CL_SetPointerImage();
}

/*
============================
CL_StartHunkUsers

After the server has emptied the level's memory, these will need to be restarted
This is the only place that any of these functions are called from
============================
*/
void CL_StartHunkUsers(void)
{
    if (!com_cl_running->integer) {
        return;
    }

    if (!cls.rendererStarted) {
        cls.rendererStarted = true;
        CL_InitRenderer();
    }

    if (!cls.soundStarted) {
        cls.soundStarted = true;
        SND_Init();
    }

    if (!cls.soundRegistered) {
        cls.soundRegistered = true;
        SND_BeginRegistration();
    }

    // we require the ui to be loaded here or else it crashes trying to access the ui on command line map loads
    if (!cls.uiStarted) {
        cls.uiStarted = true;
        CL_InitUI();
    }

    //	if ( !cls.cgameStarted && cls.state > connstate_t::CA_CONNECTED && cls.state != connstate_t::CA_CINEMATIC ) {
    if (!cls.cgameStarted && cls.state > connstate_t::CA_CONNECTED && (cls.state != connstate_t::CA_CINEMATIC && !CL_IsRunningInGameCinematic())) {
        cls.cgameStarted = true;
        CL_InitCGame();
    }
}

/*
============
String_GetStringValue

DLL glue, but highly reusuable DLL glue at that
============
*/

const char* String_GetStringValue(const char* reference)
{
#ifndef JK2_MODE
    return SE_GetString(reference);
#else
    return JK2SP_GetStringTextString(reference);
#endif
}

extern bool gbAlreadyDoingLoad;
extern void* gpvCachedMapDiskImage;
extern bool gbUsingCachedMapDataRightNow;

void* get_gpvCachedMapDiskImage(void)
{
    return gpvCachedMapDiskImage;
}

bool* get_gbUsingCachedMapDataRightNow(void)
{
    return &gbUsingCachedMapDataRightNow;
}

bool* get_gbAlreadyDoingLoad(void)
{
    return &gbAlreadyDoingLoad;
}

int get_com_frameTime(void)
{
    return com_frameTime;
}

/*
============
CL_InitRef
============
*/
// whether a file can be read, from a pak or a folder (the file system's FS_FileExists looks only in the folder written to)
bool CL_FileExists(const char* psFilename)
{
    fileHandle_t fhTemp;

    FS_FOpenFileRead(psFilename, &fhTemp, true); // true so I can fclose the handle without closing a PAK
    if (!fhTemp)
        return false;

    FS_FCloseFile(fhTemp);
    return true;
}

extern cvar_t* Cvar_Set2(const char* var_name, const char* value, bool force);
extern CMiniHeap* G2VertSpaceServer;
static CMiniHeap* GetG2VertSpaceServer(void)
{
    return G2VertSpaceServer;
}

// NOTENOTE: If you change the output name of rd-vanilla, change this define too!
#ifdef JK2_MODE
#define DEFAULT_RENDER_LIBRARY "rdjosp-vanilla"
#else
#define DEFAULT_RENDER_LIBRARY "rdsp-vanilla"
#endif

// the renderer asks without the checksum the file system can give with its answer
static int CL_FileIsInPAK(const char* filename)
{
    return FS_FileIsInPAK(filename, nullptr);
}

void CL_InitRef(void)
{
    refexport_t* ret;
    static refimport_t rit;
    char dllName[MAX_OSPATH];
    GetRefAPI_t GetRefAPI;

    // the client's window, opened once and kept: the renderer draws in it and a restart of the renderer leaves it
    Platform_OpenWindow();

    Q_Println("----- Initializing Renderer ----");
    cl_renderer = Cvar_Get("cl_renderer", DEFAULT_RENDER_LIBRARY, cvarFlags_t::CVAR_ARCHIVE | cvarFlags_t::CVAR_LATCH);

    Q_FormatTo(dllName, "{}_" ARCH_STRING DLL_EXT, cl_renderer->string);

    if (!(rendererLib = Sys_LoadDll(dllName, false)) && strcmp(cl_renderer->string, cl_renderer->resetString)) {
        Q_PrintlnWarning("the renderer {} failed to load, trying the default one", dllName);
        Cvar_ForceReset("cl_renderer");

        Q_FormatTo(dllName, DEFAULT_RENDER_LIBRARY "_" ARCH_STRING DLL_EXT);
        rendererLib = Sys_LoadDll(dllName, false);
    }

    if (!rendererLib) {
        Q_Error(errorParm_t::ERR_FATAL, "Failed to load renderer");
    }

    memset(&rit, 0, sizeof(rit));

    GetRefAPI = (GetRefAPI_t)Sys_LoadFunction(rendererLib, "GetRefAPI");
    if (!GetRefAPI)
        Q_Error(errorParm_t::ERR_FATAL, "Can't load symbol GetRefAPI: '{}'", Sys_LibraryError());

#define RIT(y) rit.y = y
    RIT(CIN_PlayCinematic);
    RIT(CIN_RunCinematic);
    RIT(CIN_UploadCinematic);
    RIT(CL_IsRunningInGameCinematic);
    RIT(Cmd_AddCommand);
    RIT(Cmd_Argc);
    RIT(Cmd_ArgsBuffer);
    RIT(Cmd_Argv);
    RIT(Cmd_ExecuteString);
    RIT(Cmd_RemoveCommand);
    RIT(CM_ClusterPVS);
    RIT(CM_DeleteCachedMap);
    RIT(CM_DrawDebugSurface);
    RIT(CM_FreeDebugSurface);
    RIT(CM_PointContents);
    RIT(Cvar_Get);
    RIT(Cvar_Set);
    RIT(Cvar_SetValue);
    RIT(Cvar_CheckRange);
    RIT(Cvar_VariableIntegerValue);
    RIT(Cvar_VariableString);
    RIT(Cvar_VariableStringBuffer);
    RIT(Cvar_VariableValue);
    RIT(FS_FCloseFile);
    rit.FS_FileIsInPAK = CL_FileIsInPAK;
    RIT(FS_FOpenFileByMode);
    RIT(FS_FOpenFileRead);
    RIT(FS_FOpenFileWrite);
    RIT(FS_FreeFile);
    RIT(FS_FreeFileList);
    RIT(FS_ListFiles);
    RIT(FS_Read);
    RIT(FS_ReadFile);
    rit.FS_ReadFileWithTag = FS_ReadFile;
    RIT(FS_Write);
    RIT(FS_WriteFile);
    // RIT(SV_PointContents);
    RIT(SV_Trace);
    RIT(Mem_Allocate);
    rit.Mem_AllocateInArena = Mem_Allocate;
    RIT(Mem_Free);
    RIT(Mem_TagBytes);

    rit.Platform_Display = Platform_Display;
    rit.Platform_Present = Platform_Present;
    rit.GraphicsTime = FrameGraph_GraphicsTime;
    rit.FramePart = FrameGraph_Part;
    rit.GL_GetProcAddress = Platform_GlProcAddress;
    rit.GL_ExtensionSupported = Platform_GlExtensionSupported;

    rit.PD_Load = PD_Load;
    rit.PD_Store = PD_Store;

    rit.Error = Q_VError;
    rit.FS_FileExists = CL_FileExists;
    rit.GetG2VertSpaceServer = GetG2VertSpaceServer;
    rit.LowPhysicalMemory = Sys_LowPhysicalMemory;
    rit.Milliseconds = Sys_Milliseconds2;
    rit.Print = Q_VPrint;
    rit.SE_GetString = String_GetStringValue;

    rit.SV_Trace = SV_Trace;

    rit.gpvCachedMapDiskImage = get_gpvCachedMapDiskImage;
    rit.gbUsingCachedMapDataRightNow = get_gbUsingCachedMapDataRightNow;
    rit.gbAlreadyDoingLoad = get_gbAlreadyDoingLoad;
    rit.com_frameTime = get_com_frameTime;

    rit.SV_PointContents = SV_PointContents;

    rit.saved_game = &ojk::SavedGame::get_instance();

    ret = GetRefAPI(REF_API_VERSION, &rit);

    if (!ret) {
        Q_Error(errorParm_t::ERR_FATAL, "Couldn't initialize refresh");
    }

    re = *ret;

    Q_Println("-------------------------------");

    // unpause so the cgame definately gets a snapshot and renders a frame
    Cvar_Set("cl_paused", "0");
}

//===========================================================================================

void CL_CompleteCinematic(char* args, int argNum);

/*
====================
CL_Init
====================
*/
void CL_Init(void)
{
    Q_Println("----- Client Initialization -----");

#ifdef JK2_MODE
    JK2SP_Register("con_text", spRegistrationFlags_t::SP_REGISTER_REQUIRED); // reference is CON_TEXT
    JK2SP_Register("keynames", spRegistrationFlags_t::SP_REGISTER_REQUIRED); // reference is KEYNAMES
#endif

    Con_Init();

    CL_ClearState();

    cls.state = connstate_t::CA_DISCONNECTED; // no longer CA_UNINITIALIZED
    // cls.keyCatchers = keyCatchFlags_t::KEYCATCH_CONSOLE;
    cls.realtime = 0;
    cls.realtimeFraction = 0.0f; // fraction of a msec accumulated

    CL_InitInput();

    //
    // register our variables
    //
    cl_noprint = Cvar_Get("cl_noprint", "0", cvarFlags_t::CVAR_NONE);

    cl_timeout = Cvar_Get("cl_timeout", "125", cvarFlags_t::CVAR_NONE);

    cl_timeNudge = Cvar_Get("cl_timeNudge", "0", cvarFlags_t::CVAR_TEMP);
    cl_shownet = Cvar_Get("cl_shownet", "0", cvarFlags_t::CVAR_TEMP);
    cl_showTimeDelta = Cvar_Get("cl_showTimeDelta", "0", cvarFlags_t::CVAR_TEMP);
    cl_newClock = Cvar_Get("cl_newClock", "1", cvarFlags_t::CVAR_NONE);
    cl_activeAction = Cvar_Get("activeAction", "", cvarFlags_t::CVAR_TEMP);

    cl_pano = Cvar_Get("pano", "0", cvarFlags_t::CVAR_NONE);
    cl_panoNumShots = Cvar_Get("panoNumShots", "10", cvarFlags_t::CVAR_ARCHIVE_ND);
    cl_skippingcin = Cvar_Get("skippingCinematic", "0", cvarFlags_t::CVAR_ROM);
    cl_endcredits = Cvar_Get("cg_endcredits", "0", cvarFlags_t::CVAR_NONE);

    cl_yawspeed = Cvar_Get("cl_yawspeed", "140", cvarFlags_t::CVAR_ARCHIVE_ND);
    cl_pitchspeed = Cvar_Get("cl_pitchspeed", "140", cvarFlags_t::CVAR_ARCHIVE_ND);
    cl_anglespeedkey = Cvar_Get("cl_anglespeedkey", "1.5", cvarFlags_t::CVAR_ARCHIVE_ND);

    cl_packetdup = Cvar_Get("cl_packetdup", "1", cvarFlags_t::CVAR_ARCHIVE_ND);

    cl_run = Cvar_Get("cl_run", "1", cvarFlags_t::CVAR_ARCHIVE_ND);
    cl_sensitivity = Cvar_Get("sensitivity", "5", cvarFlags_t::CVAR_ARCHIVE);
    cl_mouseAccel = Cvar_Get("cl_mouseAccel", "0", cvarFlags_t::CVAR_ARCHIVE_ND);
    cl_freelook = Cvar_Get("cl_freelook", "1", cvarFlags_t::CVAR_ARCHIVE_ND);

    // 0: legacy mouse acceleration
    // 1: new implementation
    cl_mouseAccelStyle = Cvar_Get("cl_mouseAccelStyle", "0", cvarFlags_t::CVAR_ARCHIVE_ND);
    // offset for the power function (for style 1, ignored otherwise)
    // this should be set to the max rate value
    cl_mouseAccelOffset = Cvar_Get("cl_mouseAccelOffset", "5", cvarFlags_t::CVAR_ARCHIVE_ND);

    cl_showMouseRate = Cvar_Get("cl_showmouserate", "0", cvarFlags_t::CVAR_NONE);

    cl_allowAltEnter = Cvar_Get("cl_allowAltEnter", "1", cvarFlags_t::CVAR_ARCHIVE_ND);
    cl_inGameVideo = Cvar_Get("cl_inGameVideo", "1", cvarFlags_t::CVAR_ARCHIVE_ND);
    cl_framerate = Cvar_Get("cl_framerate", "0", cvarFlags_t::CVAR_TEMP);

    // init autoswitch so the ui will have it correctly even
    // if the cgame hasn't been started
    Cvar_Get("cg_autoswitch", "1", cvarFlags_t::CVAR_ARCHIVE);

    m_pitch = Cvar_Get("m_pitch", "0.022", cvarFlags_t::CVAR_ARCHIVE_ND);
    m_yaw = Cvar_Get("m_yaw", "0.022", cvarFlags_t::CVAR_ARCHIVE_ND);
    m_forward = Cvar_Get("m_forward", "0.25", cvarFlags_t::CVAR_ARCHIVE_ND);
    m_side = Cvar_Get("m_side", "0.25", cvarFlags_t::CVAR_ARCHIVE_ND);
    m_filter = Cvar_Get("m_filter", "0", cvarFlags_t::CVAR_ARCHIVE_ND);

    // userinfo
#ifdef JK2_MODE
    Cvar_Get("name", "Kyle", cvarFlags_t::CVAR_USERINFO | cvarFlags_t::CVAR_ARCHIVE_ND);
#else
    Cvar_Get("name", "Jaden", cvarFlags_t::CVAR_USERINFO | cvarFlags_t::CVAR_ARCHIVE_ND);
#endif

#ifdef JK2_MODE
    // this is required for savegame compatibility - not ever actually used
    Cvar_Get("snaps", "20", cvarFlags_t::CVAR_USERINFO);
    Cvar_Get("sex", "male", cvarFlags_t::CVAR_USERINFO | cvarFlags_t::CVAR_ARCHIVE);
    Cvar_Get("handicap", "100", cvarFlags_t::CVAR_USERINFO | cvarFlags_t::CVAR_SAVEGAME);
#else
    Cvar_Get("sex", "f", cvarFlags_t::CVAR_USERINFO | cvarFlags_t::CVAR_ARCHIVE | cvarFlags_t::CVAR_SAVEGAME | cvarFlags_t::CVAR_NORESTART);
    Cvar_Get("snd", "jaden_fmle",
             cvarFlags_t::CVAR_USERINFO | cvarFlags_t::CVAR_ARCHIVE | cvarFlags_t::CVAR_SAVEGAME |
                 cvarFlags_t::CVAR_NORESTART); // UI_SetSexandSoundForModel changes to match sounds.cfg for model
    Cvar_Get("handicap", "100", cvarFlags_t::CVAR_USERINFO | cvarFlags_t::CVAR_SAVEGAME | cvarFlags_t::CVAR_NORESTART);
#endif

    //
    // register our commands
    //
    Cmd_AddCommand("cmd", CL_ForwardToServer_f);
    Cmd_AddCommand("configstrings", CL_Configstrings_f);
    Cmd_AddCommand("clientinfo", CL_Clientinfo_f);
    Cmd_AddCommand("snd_restart", CL_Snd_Restart_f);
    Cmd_AddCommand("vid_restart", CL_Vid_Restart_f);
    Cmd_AddCommand("disconnect", CL_Disconnect_f);
    Cmd_AddCommand("cinematic", CL_PlayCinematic_f);
    Cmd_SetCommandCompletionFunc("cinematic", CL_CompleteCinematic);
    Cmd_AddCommand("ingamecinematic", CL_PlayInGameCinematic_f);
    Cmd_AddCommand("uimenu", CL_GenericMenu_f);
    Cmd_AddCommand("datapad", CL_DataPad_f);
    Cmd_AddCommand("endscreendissolve", CL_EndScreenDissolve_f);

    CL_InitRef();

    CL_StartHunkUsers();

    SCR_Init();

    Cbuf_Execute();

    Cvar_Set("cl_running", "1");

    Q_Println("----- Client Initialization Complete -----");
}

/*
===============
CL_Shutdown

===============
*/
void CL_Shutdown(void)
{
    static bool recursive = false;

    if (!com_cl_running || !com_cl_running->integer) {
        return;
    }

    Q_Println("----- CL_Shutdown -----");

    if (recursive) {
        Q_PrintlnWarning("Recursive CL_Shutdown called!");
        return;
    }
    recursive = true;

    CL_ShutdownUI();
    CL_Disconnect();

    SND_Shutdown();
    CL_ShutdownRef(false);

    Cmd_RemoveCommand("cmd");
    Cmd_RemoveCommand("configstrings");
    Cmd_RemoveCommand("clientinfo");
    Cmd_RemoveCommand("snd_restart");
    Cmd_RemoveCommand("vid_restart");
    Cmd_RemoveCommand("disconnect");
    Cmd_RemoveCommand("cinematic");
    Cmd_RemoveCommand("ingamecinematic");
    Cmd_RemoveCommand("uimenu");
    Cmd_RemoveCommand("datapad");
    Cmd_RemoveCommand("endscreendissolve");

    Cvar_Set("cl_running", "0");

    recursive = false;

    memset(&cls, 0, sizeof(cls));

    Q_Println("-----------------------");
}
