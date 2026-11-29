/*
===========================================================================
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

#pragma once

#include <qcommon/qcommon.h>

void Sys_PlatformInit(int argc, char* argv[]);
void Sys_PlatformExit(void);
bool Sys_GetPacket(netadr_t* net_from, msg_t* net_message);
char* Sys_ConsoleInput(void);
void Sys_QueEvent(int time, sysEventType_t type, int value, int value2, int ptrLength, void* ptr);
void Sys_SigHandler(int signal);
// the system's sleep for a duration in nanoseconds, Sys_WaitUntil's and Sys_SleepUntil's (sys_main.cpp): the platform layer's in the client,
// sys_win32.cpp's or sys_unix.cpp's in the dedicated server; it may wake late
void Sys_SleepNanoseconds(int64_t duration);
#ifndef _WIN32
void Sys_AnsiColorPrint(const char* msg);
#endif

struct UnpackDLLResult {
    bool succeeded;
    char* tempDLLPath;
};

UnpackDLLResult Sys_UnpackDLL(const char* name);
bool Sys_DLLNeedsUnpacking();
