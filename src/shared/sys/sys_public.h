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

#include <qcommon/q_shared.h>

inline constexpr int MAXPRINTMSG = 4096;

enum class netadrtype_t {
    NA_BAD = 0, // an address lookup failed
    NA_BOT,
    NA_LOOPBACK,
    NA_BROADCAST,
    NA_IP
};

typedef struct netadr_s {
    netadrtype_t type;
    union {
        byte ip[4];
        int32_t ipi;
    };
    uint16_t port;
} netadr_t;

/*
==============================================================

NON-PORTABLE SYSTEM SERVICES

==============================================================
*/

enum class joystickAxis_t { AXIS_SIDE, AXIS_FORWARD, AXIS_UP, AXIS_ROLL, AXIS_YAW, AXIS_PITCH, MAX_JOYSTICK_AXIS };
template <> inline constexpr bool enableEnumArithmetic<joystickAxis_t> = true;

enum class sysEventType_t {
    // bk001129 - make sure SE_NONE is zero
    SE_NONE = 0, // evTime is still valid
    SE_CONSOLE,  // evPtr is a char*
    SE_MAX
};

typedef struct sysEvent_s {
    int evTime;
    sysEventType_t evType;
    int evValue, evValue2;
    int evPtrLength; // bytes of data pointed to by evPtr
    void* evPtr;     // this must be manually freed if not nullptr
} sysEvent_t;

extern cvar_t* com_minimized;
extern cvar_t* com_unfocused;
extern cvar_t* com_maxfps;
extern cvar_t* com_maxfpsMinimized;
extern cvar_t* com_maxfpsUnfocused;

sysEvent_t Sys_GetEvent(void);

void Sys_Init(void);

// general development dll loading for virtual machine testing
typedef void* GetGameAPIProc(void*);
typedef void* QDECL GetModuleAPIProc(int, ...);

void* Sys_LoadSPGameDll(const char* name, GetGameAPIProc** GetGameAPI);
void* QDECL Sys_LoadDll(const char* name, bool useSystemLib);
void* QDECL Sys_LoadGameDll(const char* name, GetModuleAPIProc** moduleAPI);
void Sys_UnloadDll(void* dllHandle);

const char* Sys_GetCurrentUser(void);

NORETURN void Sys_VError(fmt::string_view error, fmt::format_args args);
template <typename... T> NORETURN void Sys_Error(fmt::format_string<T...> error, T&&... args)
{
    Sys_VError(error.get(), Q_FormatArgs(args...));
}
void NORETURN Sys_Quit(void);
char* Sys_GetClipboardData(void);

void Sys_Print(const char* msg);

// Sys_Milliseconds should only be used for profiling purposes,
// any game related timing information should come from event timestamps
int Sys_Milliseconds(void);
int Sys_Milliseconds2(void);
void Sys_Sleep(int msec);

// The program's clock in nanoseconds, the one Sys_Milliseconds counts in whole milliseconds; and the main loop's wait
// until a time on it, the system's sleep for most of the wait and a spin only for what the sleep cannot hit, never
// returning before it; Sys_SleepUntil the wait without the spin, as late as the system's sleep wakes, where no rate is
// asked
int64_t Sys_Nanoseconds(void);
void Sys_WaitUntil(int64_t deadline);
void Sys_SleepUntil(int64_t deadline);

extern "C" void Sys_SnapVector(float* v);

bool Sys_RandomBytes(byte* string, int len);
void Sys_InitRand(void);
void Sys_InitRandForLevel(void);
void Com_RandomBytes(byte* string, int len);

void Sys_SetErrorText(const char* text);

void Sys_SendPacket(int length, const void* data, const netadr_t* to);

bool Sys_StringToAdr(const char* s, netadr_t* a);
// Does NOT parse port numbers, only base addresses.

bool Sys_IsLANAddress(const netadr_t* adr);
void Sys_ShowIP(void);

bool Sys_Mkdir(const char* path);
char* Sys_Cwd(void);
void Sys_SetDefaultInstallPath(const char* path);
char* Sys_DefaultInstallPath(void);

#ifdef MACOS_X
char* Sys_DefaultAppPath(void);
#endif

char* Sys_DefaultHomePath(void);
const char* Sys_Dirname(const char* path);
const char* Sys_Basename(const char* path);

bool Sys_PathCmp(const char* path1, const char* path2);

char** Sys_ListFiles(const char* directory, const char* extension, const char* filter, int* numfiles, bool wantsubs);
void Sys_FreeFileList(char** fileList);
// rwwRMG - changed to fileList to not conflict with list type

time_t Sys_FileTime(const char* path);

bool Sys_LowPhysicalMemory();

void Sys_SetProcessorAffinity(void);

uint8_t ConvertUTF32ToExpectedCharset(uint32_t utf32);
