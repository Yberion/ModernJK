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

#include <qcommon/game_version.h>
#include "sys_local.h"
#include <direct.h>
#include <io.h>
#include <shlobj.h>
#include <windows.h>
#ifndef DEDICATED
#include <shared/platform/engine/engine.h>
#endif

constexpr int MEM_THRESHOLD = 128 * 1024 * 1024;

#if !defined(BUILD_PORTABLE)
// Used to determine where to store user-specific files
static char homePath[MAX_OSPATH] = {0};
#endif

static UINT timerResolution = 0;

/*
==============
Sys_Basename
==============
*/
const char* Sys_Basename(const char* path)
{
    static char base[MAX_OSPATH] = {0};
    int length;

    length = strlen(path) - 1;

    // Skip trailing slashes
    while (length > 0 && path[length] == '\\')
        length--;

    while (length > 0 && path[length - 1] != '\\')
        length--;

    Q_strncpyz(base, &path[length], sizeof(base));

    length = strlen(base) - 1;

    // Strip trailing slashes
    while (length > 0 && base[length] == '\\')
        base[length--] = '\0';

    return base;
}

/*
==============
Sys_Dirname
==============
*/
const char* Sys_Dirname(const char* path)
{
    static char dir[MAX_OSPATH] = {0};
    int length;

    Q_strncpyz(dir, path, sizeof(dir));
    length = strlen(dir) - 1;

    while (length > 0 && dir[length] != '\\' && dir[length] != '/')
        length--;

    dir[length] = '\0';

    return dir;
}

/*
================
Sys_Milliseconds
================
*/
int Sys_Milliseconds(void)
{
#ifndef DEDICATED
    // the client's one clock, the one its input is dated on
    return Platform_Milliseconds();
#else
    return static_cast<int>(Sys_Nanoseconds() / 1'000'000);
#endif
}

#ifdef DEDICATED
/*
================
Sys_Nanoseconds

The dedicated server's clock: the performance counter since the first call, in nanoseconds
================
*/
int64_t Sys_Nanoseconds(void)
{
    static const int64_t frequency = [] {
        LARGE_INTEGER value;
        QueryPerformanceFrequency(&value);
        return static_cast<int64_t>(value.QuadPart);
    }();
    static const int64_t base = [] {
        LARGE_INTEGER value;
        QueryPerformanceCounter(&value);
        return static_cast<int64_t>(value.QuadPart);
    }();
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);

    // in two parts, so that the product does not overflow after days
    const int64_t ticks = now.QuadPart - base;
    return ticks / frequency * 1'000'000'000 + ticks % frequency * 1'000'000'000 / frequency;
}

/*
================
Sys_SleepNanoseconds

A high-resolution waitable timer (Windows 10 1803 and later), as SDL's own sleep: Sleep waits whole periods of the
system's timer
================
*/
#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif
void Sys_SleepNanoseconds(int64_t duration)
{
    static const HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    LARGE_INTEGER due;
    due.QuadPart = -(duration / 100); // relative, in units of 100 ns

    if (timer != nullptr && SetWaitableTimerEx(timer, &due, 0, nullptr, nullptr, nullptr, 0)) {
        WaitForSingleObject(timer, INFINITE);
        return;
    }
    Sleep(static_cast<DWORD>(duration / 1'000'000));
}
#endif

int Sys_Milliseconds2(void)
{
    return Sys_Milliseconds();
}

/*
================
Sys_RandomBytes
================
*/
bool Sys_RandomBytes(byte* string, int len)
{
    HCRYPTPROV prov;

    if (!CryptAcquireContext(&prov, nullptr, nullptr, PROV_RSA_FULL, CRYPT_VERIFYCONTEXT)) {

        return false;
    }

    if (!CryptGenRandom(prov, len, (BYTE*)string)) {
        CryptReleaseContext(prov, 0);
        return false;
    }
    CryptReleaseContext(prov, 0);
    return true;
}

/*
==================
Sys_GetCurrentUser
==================
*/
const char* Sys_GetCurrentUser(void)
{
    static char s_userName[1024];
    DWORD size = sizeof(s_userName);

    if (!GetUserName(s_userName, &size))
        strcpy(s_userName, "player");

    if (!s_userName[0]) {
        strcpy(s_userName, "player");
    }

    return s_userName;
}

/*
 * Builds the path for the user's game directory
 */
char* Sys_DefaultHomePath(void)
{
#if defined(BUILD_PORTABLE)
    Q_Println("Portable install requested, skipping homepath support");
    return nullptr;
#else
    if (!homePath[0]) {
        TCHAR homeDirectory[MAX_PATH];

        if (!SUCCEEDED(SHGetFolderPath(nullptr, CSIDL_PERSONAL, nullptr, 0, homeDirectory))) {
            Q_PrintlnError("Unable to determine your home directory.");
            return nullptr;
        }

        Q_FormatTo(homePath, "{}{:c}My Games{:c}", homeDirectory, PATH_SEP, PATH_SEP);
        if (com_homepath && com_homepath->string[0])
            Q_strcat(homePath, sizeof(homePath), com_homepath->string);
        else
            Q_strcat(homePath, sizeof(homePath), HOMEPATH_NAME_WIN);
    }

    return homePath;
#endif
}

static const char* GetErrorString(DWORD error)
{
    static char buf[MAX_STRING_CHARS];
    buf[0] = '\0';

    if (error) {
        LPVOID lpMsgBuf;
        DWORD bufLen = FormatMessage(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, error,
                                     MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), (LPTSTR)&lpMsgBuf, 0, nullptr);
        if (bufLen) {
            LPCSTR lpMsgStr = (LPCSTR)lpMsgBuf;
            Q_strncpyz(buf, lpMsgStr, Q_min((size_t)(lpMsgStr + bufLen), sizeof(buf)));
            LocalFree(lpMsgBuf);
        }
    }
    return buf;
}

void Sys_SetProcessorAffinity(void)
{
    DWORD_PTR processMask, processAffinityMask, systemAffinityMask;
    HANDLE handle = GetCurrentProcess();

    if (!GetProcessAffinityMask(handle, &processAffinityMask, &systemAffinityMask))
        return;

    if (sscanf(com_affinity->string, "%llX", &processMask) != 1)
        processMask = 1; // set to first core only

    if (!processMask)
        processMask = systemAffinityMask; // use all the cores available to the system

    if (processMask == processAffinityMask)
        return; // no change

    if (!SetProcessAffinityMask(handle, processMask))
        Q_DPrintln("Setting affinity mask failed ({})", GetErrorString(GetLastError()));
}

/*
==================
Sys_LowPhysicalMemory()
==================
*/

bool Sys_LowPhysicalMemory(void)
{
    static MEMORYSTATUSEX stat;
    static bool bAsked = false;
    static cvar_t* sys_lowmem = Cvar_Get("sys_lowmem", "0", cvarFlags_t::CVAR_NONE);

    if (!bAsked) // just in case it takes a little time for GlobalMemoryStatusEx() to gather stats on
    {            //	stuff we don't care about such as virtual mem etc.
        bAsked = true;

        stat.dwLength = sizeof(stat);
        GlobalMemoryStatusEx(&stat);
    }
    if (sys_lowmem->integer) {
        return true;
    }
    return (stat.ullTotalPhys <= MEM_THRESHOLD) ? true : false;
}

/*
==============
Sys_Mkdir
==============
*/
bool Sys_Mkdir(const char* path)
{
    if (!CreateDirectory(path, nullptr)) {
        if (GetLastError() != ERROR_ALREADY_EXISTS)
            return false;
    }
    return true;
}

/*
==============
Sys_Cwd
==============
*/
char* Sys_Cwd(void)
{
    static char cwd[MAX_OSPATH];

    _getcwd(cwd, sizeof(cwd) - 1);
    cwd[MAX_OSPATH - 1] = 0;

    return cwd;
}

/* Resolves path names and determines if they are the same */
/* For use with full OS paths not quake paths */
/* Returns true if resulting paths are valid and the same, otherwise false */
bool Sys_PathCmp(const char* path1, const char* path2)
{
    char *r1, *r2;

    r1 = _fullpath(nullptr, path1, MAX_OSPATH);
    r2 = _fullpath(nullptr, path2, MAX_OSPATH);

    if (r1 && r2 && !Q_stricmp(r1, r2)) {
        free(r1);
        free(r2);
        return true;
    }

    free(r1);
    free(r2);
    return false;
}

/*
==============================================================

DIRECTORY SCANNING

==============================================================
*/

constexpr int MAX_FOUND_FILES = 0x1000;

void Sys_ListFilteredFiles(const char* basedir, const char* subdirs, const char* filter, char** psList, int* numfiles)
{
    char search[MAX_OSPATH], newsubdirs[MAX_OSPATH];
    char filename[MAX_OSPATH];
    intptr_t findhandle;
    struct _finddata_t findinfo;

    if (*numfiles >= MAX_FOUND_FILES - 1) {
        return;
    }

    if (strlen(subdirs)) {
        Q_FormatTo(search, "{}\\{}\\*", basedir, subdirs);
    }
    else {
        Q_FormatTo(search, "{}\\*", basedir);
    }

    findhandle = _findfirst(search, &findinfo);
    if (findhandle == -1) {
        return;
    }

    do {
        if (findinfo.attrib & _A_SUBDIR) {
            if (Q_stricmp(findinfo.name, ".") && Q_stricmp(findinfo.name, "..")) {
                if (strlen(subdirs)) {
                    Q_FormatTo(newsubdirs, "{}\\{}", subdirs, findinfo.name);
                }
                else {
                    Q_FormatTo(newsubdirs, "{}", findinfo.name);
                }
                Sys_ListFilteredFiles(basedir, newsubdirs, filter, psList, numfiles);
            }
        }
        if (*numfiles >= MAX_FOUND_FILES - 1) {
            break;
        }
        Q_FormatTo(filename, "{}\\{}", subdirs, findinfo.name);
        if (!Com_FilterPath(filter, filename, false))
            continue;
        psList[*numfiles] = Mem_CopyString(filename);
        (*numfiles)++;
    } while (_findnext(findhandle, &findinfo) != -1);

    _findclose(findhandle);
}

static bool strgtr(const char* s0, const char* s1)
{
    int l0, l1, i;

    l0 = strlen(s0);
    l1 = strlen(s1);

    if (l1 < l0) {
        l0 = l1;
    }

    for (i = 0; i < l0; i++) {
        if (s1[i] > s0[i]) {
            return true;
        }
        if (s1[i] < s0[i]) {
            return false;
        }
    }
    return false;
}

char** Sys_ListFiles(const char* directory, const char* extension, const char* filter, int* numfiles, bool wantsubs)
{
    char search[MAX_OSPATH];
    int nfiles;
    char** listCopy;
    char* list[MAX_FOUND_FILES];
    struct _finddata_t findinfo;
    intptr_t findhandle;
    int flag;
    int i;
    size_t extLen;

    if (filter) {

        nfiles = 0;
        Sys_ListFilteredFiles(directory, "", filter, list, &nfiles);

        list[nfiles] = nullptr;
        *numfiles = nfiles;

        if (!nfiles)
            return nullptr;

        listCopy = (char**)Mem_Allocate((nfiles + 1) * sizeof(*listCopy), memory::Tag::LISTFILES);
        for (i = 0; i < nfiles; i++) {
            listCopy[i] = list[i];
        }
        listCopy[i] = nullptr;

        return listCopy;
    }

    if (!extension) {
        extension = "";
    }

    // passing a slash as extension will find directories
    if (extension[0] == '/' && extension[1] == 0) {
        extension = "";
        flag = 0;
    }
    else {
        flag = _A_SUBDIR;
    }

    extLen = strlen(extension);

    Q_FormatTo(search, "{}\\*{}", directory, extension);

    // search
    nfiles = 0;

    findhandle = _findfirst(search, &findinfo);
    if (findhandle == -1) {
        *numfiles = 0;
        return nullptr;
    }

    do {
        if ((!wantsubs && flag ^ (findinfo.attrib & _A_SUBDIR)) || (wantsubs && findinfo.attrib & _A_SUBDIR)) {
            if (*extension) {
                if (strlen(findinfo.name) < extLen || Q_stricmp(findinfo.name + strlen(findinfo.name) - extLen, extension)) {
                    continue; // didn't match
                }
            }
            if (nfiles == MAX_FOUND_FILES - 1) {
                break;
            }
            list[nfiles] = Mem_CopyString(findinfo.name);
            nfiles++;
        }
    } while (_findnext(findhandle, &findinfo) != -1);

    list[nfiles] = nullptr;

    _findclose(findhandle);

    // return a copy of the list
    *numfiles = nfiles;

    if (!nfiles) {
        return nullptr;
    }

    listCopy = (char**)Mem_Allocate((nfiles + 1) * sizeof(*listCopy), memory::Tag::LISTFILES);
    for (i = 0; i < nfiles; i++) {
        listCopy[i] = list[i];
    }
    listCopy[i] = nullptr;

    do {
        flag = 0;
        for (i = 1; i < nfiles; i++) {
            if (strgtr(listCopy[i - 1], listCopy[i])) {
                char* temp = listCopy[i];
                listCopy[i] = listCopy[i - 1];
                listCopy[i - 1] = temp;
                flag = 1;
            }
        }
    } while (flag);

    return listCopy;
}

void Sys_FreeFileList(char** psList)
{
    int i;

    if (!psList) {
        return;
    }

    for (i = 0; psList[i]; i++) {
        Mem_Free(psList[i]);
    }

    Mem_Free(psList);
}

/*
========================================================================

LOAD/UNLOAD DLL

========================================================================
*/
// make sure the dll can be opened by the file system, then write the
// file back out again so it can be loaded is a library. If the read
// fails then the dll is probably not in the pk3 and we are running
// a pure server -rww
UnpackDLLResult Sys_UnpackDLL(const char* name)
{
    UnpackDLLResult result = {};
    void* data;
    long len = FS_ReadFile(name, &data);

    if (len >= 1) {
        if (FS_FileIsInPAK(name, nullptr) == 1) {
            char* tempFileName;
            if (FS_WriteToTemporaryFile(data, len, &tempFileName)) {
                result.tempDLLPath = tempFileName;
                result.succeeded = true;
            }
        }
    }

    if (data) {
        FS_FreeFile(data);
    }

    return result;
}

bool Sys_DLLNeedsUnpacking()
{
#if defined(_JK2EXE)
    return false;
#else
    return Cvar_VariableIntegerValue("sv_pure") != 0;
#endif
}

/*
================
Sys_PlatformInit

Platform-specific initialization
================
*/

// Max open file descriptors. Mostly used by pk3 files with
// MAX_SEARCH_PATHS limit.
constexpr int MAX_OPEN_FILES = 4096;

void Sys_PlatformInit(int argc, char* argv[])
{
    TIMECAPS ptc;
    if (timeGetDevCaps(&ptc, sizeof(ptc)) == MMSYSERR_NOERROR) {
        timerResolution = ptc.wPeriodMin;

        if (timerResolution > 1) {
            Q_PrintlnWarning("Minimum supported timer resolution is {}ms on this system, recommended resolution 1ms", timerResolution);
        }

        timeBeginPeriod(timerResolution);
    }
    else
        timerResolution = 0;

    // raise open file limit to allow more pk3 files
    int maxfds = MAX_OPEN_FILES;

    for (int i = 1; i + 1 < argc; i++) {
        if (!Q_stricmp(argv[i], "-maxfds")) {
            maxfds = atoi(argv[i + 1]);
        }
    }

    maxfds = _setmaxstdio(maxfds);

    if (maxfds == -1) {
        Q_PrintlnWarning("Failed to increase open file limit. {}", strerror(errno));
    }
}

/*
================
Sys_PlatformExit

Platform-specific exit code
================
*/
void Sys_PlatformExit(void)
{
    if (timerResolution)
        timeEndPeriod(timerResolution);
}

void Sys_Sleep(int msec)
{
    if (msec == 0)
        return;

#ifdef DEDICATED
    if (msec < 0)
        WaitForSingleObject(GetStdHandle(STD_INPUT_HANDLE), INFINITE);
    else
        WaitForSingleObject(GetStdHandle(STD_INPUT_HANDLE), msec);
#else
    // Client Sys_Sleep doesn't support waiting on stdin
    if (msec < 0)
        return;

    Sleep(msec);
#endif
}
