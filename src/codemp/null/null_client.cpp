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

#include <qcommon/qcommon.h>
#include <shared/client/engine/frame_graph.h>

cvar_t* cl_shownet;

void CL_Shutdown(void) {}

void CL_Init(void)
{
    cl_shownet = Cvar_Get("cl_shownet", "0", cvarFlags_t::CVAR_TEMP);
}

void CL_MouseEvent(float dx, float dy) {}

void Key_WriteBindings(fileHandle_t f) {}

void CL_Frame(int msec) {}

int CL_NextCommandMsec(int time)
{
    return -1;
}

bool CL_InputTick(int ahead)
{
    return false;
}

void FrameGraph_BeginFrame(void) {}
void FrameGraph_EndFrame(void) {}
framePart_t FrameGraph_Part(framePart_t part)
{
    return part;
}

void CL_PacketEvent(const netadr_t* from, msg_t* msg) {}

void CL_CharEvent(int key) {}

void CL_Disconnect(bool showMainMenu) {}

void CL_MapLoading(void) {}

bool CL_GameCommand(void)
{
    return false;
}

void CL_KeyEvent(fakeAscii_t key, bool down, int64_t time) {}

bool UI_GameCommand(void)
{
    return false;
}

void CL_ForwardCommandToServer(const char* string) {}

void CL_ConsolePrint(const char* txt) {}

void CL_RecordCGameTraces(bool record) {}

void CL_GamepadSticks(float leftX, float leftY, float rightX, float rightY) {}

void CL_InitKeyCommands(void) {}

void CL_FlushMemory(void) {}

void CL_StartHunkUsers(void) {}

bool CL_ConnectedToRemoteServer(void)
{
    return false;
}
