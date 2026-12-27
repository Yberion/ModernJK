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

#include <cstdlib>
#include <cstdio>
#include <ctime>
#include <sys/stat.h>
#define __STDC_FORMAT_MACROS
#include <inttypes.h>
#include <qcommon/qcommon.h>
#include <shared/logs/logs.h>
#include "sys_local.h"
#include "sys_loadlib.h"
#include "sys_public.h"
#include "con_local.h"
#ifndef DEDICATED
// the engines that open a window, on the platform layer: its message box and clipboard, and SDL's entry point of the
// program (WinMain on Windows), which this file's main becomes
#include <shared/platform/engine/engine.h>
#include <shared/platform/main.h>
#include <shared/platform/platform.h>

#include <string>
#endif
#include <shared/qcommon/q_pacing.h>
#if defined(_M_X64) || defined(__x86_64__)
#include <immintrin.h> // _mm_pause, Sys_WaitUntil's spin
#elif defined(_M_ARM64)
#include <intrin.h> // __yield
#endif

static char binaryPath[MAX_OSPATH] = {0};
static char installPath[MAX_OSPATH] = {0};

cvar_t* com_minimized;
cvar_t* com_unfocused;
cvar_t* com_maxfps;
cvar_t* com_maxfpsMinimized;
cvar_t* com_maxfpsUnfocused;
cvar_t* com_unpackLibraries;

/*
=================
Sys_SetBinaryPath
=================
*/
void Sys_SetBinaryPath(const char* path)
{
    Q_strncpyz(binaryPath, path, sizeof(binaryPath));
}

/*
=================
Sys_BinaryPath
=================
*/
char* Sys_BinaryPath(void)
{
    return binaryPath;
}

/*
=================
Sys_SetDefaultInstallPath
=================
*/
void Sys_SetDefaultInstallPath(const char* path)
{
    Q_strncpyz(installPath, path, sizeof(installPath));
}

/*
=================
Sys_DefaultInstallPath
=================
*/
char* Sys_DefaultInstallPath(void)
{
    if (*installPath)
        return installPath;
    else
        return Sys_Cwd();
}

/*
=================
Sys_DefaultAppPath
=================
*/
char* Sys_DefaultAppPath(void)
{
    return Sys_BinaryPath();
}

#ifndef DEDICATED
/*
==================
Sys_Nanoseconds

The client's one clock, the platform layer's, the one its input is dated on
==================
*/
int64_t Sys_Nanoseconds(void)
{
    return Platform_Nanoseconds();
}

/*
==================
Sys_SleepNanoseconds

The client's sleep, the platform layer's
==================
*/
void Sys_SleepNanoseconds(int64_t duration)
{
    platform::SleepFor(platform::Time{duration});
}
#endif

// one turn of a spin: the processor told the loop waits (x86's pause, ARM's yield)
static void Sys_Pause(void)
{
#if defined(_M_X64) || defined(__x86_64__)
    _mm_pause();
#elif defined(_M_ARM64)
    __yield();
#elif defined(__aarch64__)
    __asm__ __volatile__("yield");
#endif
}

/*
==================
Sys_WaitUntil

The main loop's wait, the client's and the dedicated server's: the system's sleep until the deadline less how late its
last sleeps woke (SleepLateness, q_pacing.h), then a spin over what is left; a wait shorter than that lateness is spun
whole.

Which late sleeps count, by the system, as measured. Windows' waitable timer wakes a few times in ten seconds 0.1 to
0.3 ms past its grid of 0.5 ms: its own lateness, every sleep kept (left out, a wake over 0.1 ms late in 48 spans of
2 s of a game out of 100, kept in 10; 3 to 10 points more of a core for a client). Elsewhere the sleep wakes 50 to
100 us late and a later one is the scheduler's (about fifteen of 0.3 to 2 ms in a hundred seconds on a shared virtual
processor): a span's four latest left out (kept, ten times the spin for 5 wakes in 10,000 made up).
==================
*/
#ifdef _WIN32
static constexpr std::size_t kLateSleepsIgnored = 0;
#else
static constexpr std::size_t kLateSleepsIgnored = SleepLateness::kMostIgnored;
#endif

void Sys_WaitUntil(int64_t deadline)
{
    static SleepLateness lateness{kLateSleepsIgnored};

    for (;;) {
        const int64_t now = Sys_Nanoseconds();
        const std::chrono::nanoseconds sleep = lateness.SleepFor(std::chrono::nanoseconds{deadline - now});
        if (sleep == std::chrono::nanoseconds{0}) {
            break;
        }
        Sys_SleepNanoseconds(sleep.count());
        const int64_t woke = Sys_Nanoseconds();
        lateness.Record({.asked = sleep, .lasted = std::chrono::nanoseconds{woke - now}, .end = std::chrono::nanoseconds{woke}});
    }
    while (Sys_Nanoseconds() < deadline) {
        Sys_Pause();
    }
}

/*
==================
Sys_SleepUntil

The main loop's wait where no rate is asked (timedemo): the system's sleep until the deadline, without a spin, waking as
late as the system does
==================
*/
void Sys_SleepUntil(int64_t deadline)
{
    for (int64_t now = Sys_Nanoseconds(); now < deadline; now = Sys_Nanoseconds()) {
        Sys_SleepNanoseconds(deadline - now);
    }
}

/*
==================
Sys_GetClipboardData
==================
*/
char* Sys_GetClipboardData(void)
{
#ifdef DEDICATED
    return nullptr;
#else
    const std::string text = platform::ClipboardText();

    if (text.empty()) {
        return nullptr;
    }

    char* buf = (char*)Mem_Allocate(text.size() + 1, memory::Tag::CLIPBOARD);
    memcpy(buf, text.c_str(), text.size() + 1); // the text and its terminating zero
    return buf;
#endif
}

/*
=================
Sys_ConsoleInput

Handle new console input
=================
*/
char* Sys_ConsoleInput(void)
{
    return CON_Input();
}

void Sys_Print(const char* msg)
{
    // TTimo - prefix for text that shows up in console but not in notify
    // backported from RTCW
    if (!Q_strncmp(msg, "[skipnotify]", 12)) {
        msg += 12;
    }
    if (msg[0] == '*') {
        msg += 1;
    }
    ConsoleLogAppend(msg);
    CON_Print(msg);
}

/*
=================
Sys_PrintDated

A message to the terminal and the console's log, each line after its date. A message may be a part of a line, which the
next one continues. The log follows its setting, logfile, which may change at any time; the lines of the program's start,
printed before the setting is known, wait for it.
=================
*/
void Sys_PrintDated(const char* msg)
{
    static bool newLine = true;
    static bool logOpened = false;

    if (!logOpened && com_logfile && com_logfile->integer && FS_Initialized()) {
        logOpened = true; // first: the opening may print
        if (!FS_OpenLog(logs::Log::CONSOLE, CONSOLE_LOG, logs::Start::NEW_FILE)) {
            logOpened = false;
            Cvar_Set("logfile", "0");
            Q_PrintlnWarning("{} cannot be opened", CONSOLE_LOG);
        }
    }

    while (*msg) {
        char line[MAXPRINTMSG];
        size_t lineLen;

        if (newLine && com_timestamps && com_timestamps->integer) {
            const time_t now = time(nullptr);
            lineLen = strftime(line, sizeof(line), "%Y-%m-%d %H:%M:%S ", localtime(&now));
            newLine = false;
        }
        else {
            const char* end = strchr(msg, '\n');
            newLine = end != nullptr;
            lineLen = Q_min(end ? (size_t)(end - msg + 1) : strlen(msg), sizeof(line) - 1);
            Com_Memcpy(line, msg, lineLen);
            line[lineLen] = '\0';
            msg += lineLen;
        }

        Sys_Print(line);
        if (!com_logfile || com_logfile->integer) {
            logs::Write(logs::Log::CONSOLE, {line, lineLen});
        }
    }

    if (com_logfile && com_logfile->integer > 1) {
        logs::Flush();
    }
}

/*
================
Sys_Init

Called after the common systems (cvars, files, etc)
are initialized
================
*/
void Sys_Init(void)
{
    Cvar_Get("arch", OS_STRING " " ARCH_STRING, cvarFlags_t::CVAR_ROM);
    Cvar_Get("username", Sys_GetCurrentUser(), cvarFlags_t::CVAR_ROM);

    com_unfocused = Cvar_Get("com_unfocused", "0", cvarFlags_t::CVAR_ROM);
    com_minimized = Cvar_Get("com_minimized", "0", cvarFlags_t::CVAR_ROM);
#ifdef _JK2EXE
    com_maxfps = Cvar_Get("com_maxfps", "125", cvarFlags_t::CVAR_ARCHIVE);
#else
    com_maxfps = Cvar_Get("com_maxfps", "125", cvarFlags_t::CVAR_ARCHIVE, "Maximum frames per second");
#endif
    com_maxfpsUnfocused = Cvar_Get("com_maxfpsUnfocused", "0", cvarFlags_t::CVAR_ARCHIVE_ND);
    com_maxfpsMinimized = Cvar_Get("com_maxfpsMinimized", "50", cvarFlags_t::CVAR_ARCHIVE_ND);

    com_unpackLibraries = Cvar_Get("com_unpackLibraries", "0", cvarFlags_t::CVAR_INIT | cvarFlags_t::CVAR_PROTECTED);
}

/*
=================
Sys_InitRand

Seed the engine's random number stream (q_rand.h), if possible with an OS supplied random seed.
=================
*/
void Sys_InitRand(void)
{
    unsigned int seed;

    if (!Sys_RandomBytes((byte*)&seed, sizeof(seed)))
        seed = (unsigned int)time(nullptr);
    Rand_Init((int)seed);
}

/*
=================
Sys_InitRandForLevel

At a level's start, the engine's stream from com_debugSeed when it is set, as every module's stream is: with fixedtime
set before the level loads, a run draws the same numbers again (the multiplayer navigation's retries, the effects of
the multiplayer client, the sound's ambient sets and music).
=================
*/
void Sys_InitRandForLevel(void)
{
    if (com_debugSeed->integer != 0) {
        Rand_InitFixed(com_debugSeed->integer, randStream_t::RAND_ENGINE);
    }
}

/*
==================
Com_RandomBytes

fills string array with len radom bytes, peferably from the OS randomizer
==================
*/
void Com_RandomBytes(byte* string, int len)
{
    int i;

    if (Sys_RandomBytes(string, len))
        return;

    Q_Println("Com_RandomBytes: using weak randomization");
    for (i = 0; i < len; i++)
        string[i] = (unsigned char)Q_irand(0, 255);
}

static void NORETURN Sys_Exit(int ex)
{
    // before the platform layer: the thread that receives the packets reads its clock
    NET_Shutdown();

#ifndef DEDICATED
    Platform_Shutdown();
#endif

    Sys_PlatformExit();

    Mem_Shutdown();

    CON_Shutdown();

    exit(ex);
}

#if !defined(DEDICATED)
static void Sys_ErrorDialog(const char* error)
{
    time_t rawtime;
    char timeStr[32] = {}; // should really only reach ~19 chars
    char crashLogPath[MAX_OSPATH];

    time(&rawtime);
    strftime(timeStr, sizeof(timeStr), "%Y-%m-%d_%H-%M-%S", localtime(&rawtime)); // or gmtime
    const char* homePath = Sys_DefaultHomePath();
    const char* logPath = (homePath && homePath[0]) ? homePath : Sys_DefaultInstallPath();
    Q_FormatTo(crashLogPath, "{}{}crashlog-{}.txt", logPath, PATH_SEP, timeStr);

    Sys_Mkdir(logPath);

    FILE* fp = fopen(crashLogPath, "w");
    if (fp) {
        ConsoleLogWriteOut(fp);
        fclose(fp);

        const formatText_t errorMessageText = Q_Format("{}\n\nThe crash log was written to {}", error, crashLogPath);
        const char* errorMessage = errorMessageText.c_str();

        platform::ShowError("Error", errorMessage);
    }
    else {
        // Getting pretty desperate now
        ConsoleLogWriteOut(stderr);
        fflush(stderr);

        const formatText_t errorMessageText =
            Q_Format("{}\nCould not write the crash log file, but we printed it to stderr.\nTry running the game using a command line interface.", error);
        const char* errorMessage = errorMessageText.c_str();
        platform::ShowError("Error", errorMessage);
    }
}
#endif

void NORETURN Sys_VError(fmt::string_view error, fmt::format_args args)
{
    char string[1024];

    Q_VFormatToCut(string, error, args);

    Sys_PrintDated(Q_Format(S_COLOR_RED "ERROR: {}\n", string).c_str());
    logs::Flush(); // the last line, whatever comes of the message box and of the exit

    // Only print Sys_ErrorDialog for client binary. The dedicated
    // server binary is meant to be a command line program so you would
    // expect to see the error printed.
#if !defined(DEDICATED)
    Sys_ErrorDialog(string);
#endif

    Sys_Exit(3);
}

void NORETURN Sys_Quit(void)
{
    Sys_Exit(0);
}

/*
============
Sys_FileTime

returns -1 if not present
============
*/
time_t Sys_FileTime(const char* path)
{
    struct stat buf;

    if (stat(path, &buf) == -1)
        return -1;

    return buf.st_mtime;
}

/*
=================
Sys_UnloadDll
=================
*/
void Sys_UnloadDll(void* dllHandle)
{
    if (!dllHandle) {
        Q_Println("Sys_UnloadDll(NULL)");
        return;
    }

    Sys_UnloadLibrary(dllHandle);
}

/*
=================
Sys_LoadDll

First try to load library name from system library path,
from executable path, then fs_basepath.
=================
*/
void* Sys_LoadDll(const char* name, bool useSystemLib)
{
    void* dllhandle = nullptr;

    // Don't load any DLLs that end with the pk3 extension
    if (COM_CompareExtension(name, ".pk3")) {
        Q_PrintlnWarning("Rejecting DLL named \"{}\"", name);
        return nullptr;
    }

    if (useSystemLib) {
        Q_Println("Trying to load \"{}\"...", name);

        dllhandle = Sys_LoadLibrary(name);
        if (dllhandle)
            return dllhandle;

        Q_Println("{}({}) failed: \"{}\"", __FUNCTION__, name, Sys_LibraryError());
    }

    const char* binarypath = Sys_BinaryPath();
    const char* basepath = Cvar_VariableString("fs_basepath");

    if (!*binarypath)
        binarypath = ".";

    const char* searchPaths[] = {
        binarypath,
        basepath,
    };
    const size_t numPaths = ARRAY_LEN(searchPaths);

    for (size_t i = 0; i < numPaths; i++) {
        const char* libDir = searchPaths[i];
        if (!libDir[0])
            continue;

        Q_Println("Trying to load \"{}\" from \"{}\"...", name, libDir);
        const formatText_t fnText = Q_Format("{}{}{}", libDir, PATH_SEP, name);
        const char* fn = fnText.c_str();
        dllhandle = Sys_LoadLibrary(fn);
        if (dllhandle)
            return dllhandle;

        Q_Println("{}({}) failed: \"{}\"", __FUNCTION__, fn, Sys_LibraryError());
    }
    return nullptr;
}

#if defined(MACOS_X) && !defined(_JK2EXE)
void* Sys_LoadMachOBundle(const char* name)
{
    if (!FS_LoadMachOBundle(name))
        return nullptr;

    char* homepath = Cvar_VariableString("fs_homepath");
    char* gamedir = Cvar_VariableString("fs_game");
    char dllName[MAX_QPATH];

    Q_FormatTo(dllName, "{}_pk3" DLL_EXT, name);

    // load the unzipped library
    char* fn = FS_BuildOSPath(homepath, gamedir, dllName);

    void* libHandle = Sys_LoadLibrary(fn);

    if (libHandle != nullptr) {
        Q_Println("Loaded pk3 bundle {}.", name);
    }

    return libHandle;
}
#endif

enum class SearchPathFlags {
    SEARCH_PATH_NONE = 0,
    SEARCH_PATH_MOD = 1 << 0,
    SEARCH_PATH_BASE = 1 << 1,
    SEARCH_PATH_MODERNJK = 1 << 2,
    SEARCH_PATH_ROOT = 1 << 3
};
template <> inline constexpr bool enableEnumFlags<SearchPathFlags> = true;

static void* Sys_LoadDllFromPaths(const char* filename, const char* gamedir, const char** searchPaths, size_t numPaths, SearchPathFlags searchFlags,
                                  const char* callerName)
{
    const char* fn;
    formatText_t fnText; // holds the text fn points into
    void* libHandle;

    if (Any(searchFlags & SearchPathFlags::SEARCH_PATH_MOD)) {
        for (size_t i = 0; i < numPaths; i++) {
            const char* libDir = searchPaths[i];
            if (!libDir[0])
                continue;

            fn = FS_BuildOSPath(libDir, gamedir, filename);
            libHandle = Sys_LoadLibrary(fn);
            if (libHandle)
                return libHandle;

            Q_Println("{}({}) failed: \"{}\"", callerName, fn, Sys_LibraryError());
        }
    }

    if (Any(searchFlags & SearchPathFlags::SEARCH_PATH_BASE)) {
        for (size_t i = 0; i < numPaths; i++) {
            const char* libDir = searchPaths[i];
            if (!libDir[0])
                continue;

            fn = FS_BuildOSPath(libDir, BASEGAME, filename);
            libHandle = Sys_LoadLibrary(fn);
            if (libHandle)
                return libHandle;

            Q_Println("{}({}) failed: \"{}\"", callerName, fn, Sys_LibraryError());
        }
    }

    if (Any(searchFlags & SearchPathFlags::SEARCH_PATH_MODERNJK)) {
        for (size_t i = 0; i < numPaths; i++) {
            const char* libDir = searchPaths[i];
            if (!libDir[0])
                continue;

            fn = FS_BuildOSPath(libDir, MODERNJKGAME, filename);
            libHandle = Sys_LoadLibrary(fn);
            if (libHandle)
                return libHandle;

            Q_Println("{}({}) failed: \"{}\"", callerName, fn, Sys_LibraryError());
        }
    }

    if (Any(searchFlags & SearchPathFlags::SEARCH_PATH_ROOT)) {
        for (size_t i = 0; i < numPaths; i++) {
            const char* libDir = searchPaths[i];
            if (!libDir[0])
                continue;

            fn = (fnText = Q_Format("{}{}{}", libDir, PATH_SEP, filename)).c_str();
            libHandle = Sys_LoadLibrary(fn);
            if (libHandle)
                return libHandle;

            Q_Println("{}({}) failed: \"{}\"", callerName, fn, Sys_LibraryError());
        }
    }

    return nullptr;
}

static void FreeUnpackDLLResult(UnpackDLLResult* result)
{
    if (result->tempDLLPath)
        Mem_Free((void*)result->tempDLLPath);
}

void* Sys_LoadSPGameDll(const char* name, GetGameAPIProc** GetGameAPI)
{
    void* libHandle = nullptr;
    char filename[MAX_OSPATH];

    assert(GetGameAPI);

    Q_FormatTo(filename, "{}" ARCH_STRING DLL_EXT, name);

#if defined(MACOS_X) && !defined(_JK2EXE)
    // First, look for the old-style mac .bundle that's inside a pk3
    // It's actually zipped, and the zipfile has the same name as 'name'
    libHandle = Sys_LoadMachOBundle(filename);
#endif

    if (!libHandle) {
        const char* basepath = Cvar_VariableString("fs_basepath");
        const char* homepath = Cvar_VariableString("fs_homepath");
        const char* cdpath = Cvar_VariableString("fs_cdpath");
        const char* gamedir = Cvar_VariableString("fs_game");
#ifdef MACOS_X
        const char* apppath = Cvar_VariableString("fs_apppath");
#endif

        const char* searchPaths[] = {
            homepath,
#ifdef MACOS_X
            apppath,
#endif
            basepath,
            cdpath,
        };
        size_t numPaths = ARRAY_LEN(searchPaths);

        libHandle = Sys_LoadDllFromPaths(filename, gamedir, searchPaths, numPaths,
                                         SearchPathFlags::SEARCH_PATH_BASE | SearchPathFlags::SEARCH_PATH_MOD | SearchPathFlags::SEARCH_PATH_MODERNJK |
                                             SearchPathFlags::SEARCH_PATH_ROOT,
                                         __FUNCTION__);
        if (!libHandle)
            return nullptr;
    }

    *GetGameAPI = (GetGameAPIProc*)Sys_LoadFunction(libHandle, "GetGameAPI");
    if (!*GetGameAPI) {
        Q_DPrintln("{}({}) failed to find GetGameAPI function:\n...{}!", __FUNCTION__, name, Sys_LibraryError());
        Sys_UnloadLibrary(libHandle);
        return nullptr;
    }

    return libHandle;
}

void* Sys_LoadGameDll(const char* name, GetModuleAPIProc** moduleAPI)
{
    void* libHandle = nullptr;
    char filename[MAX_OSPATH];

    Q_FormatTo(filename, "{}" ARCH_STRING DLL_EXT, name);

#if defined(_DEBUG)
    libHandle = Sys_LoadLibrary(filename);
    if (!libHandle)
#endif
    {
        if (com_unpackLibraries->integer) {
            UnpackDLLResult unpackResult = Sys_UnpackDLL(filename);
            if (!unpackResult.succeeded) {
                if (Sys_DLLNeedsUnpacking()) {
                    FreeUnpackDLLResult(&unpackResult);
                    Q_DPrintln("Sys_LoadGameDll: Failed to unpack {} from PK3.", filename);
                    return nullptr;
                }
            }
            else {
                libHandle = Sys_LoadLibrary(unpackResult.tempDLLPath);
            }

            FreeUnpackDLLResult(&unpackResult);
        }

        if (!libHandle) {
#if defined(MACOS_X) && !defined(_JK2EXE)
            // First, look for the old-style mac .bundle that's inside a pk3
            // It's actually zipped, and the zipfile has the same name as 'name'
            libHandle = Sys_LoadMachOBundle(name);
#endif

            if (!libHandle) {
                const char* basepath = Cvar_VariableString("fs_basepath");
                const char* homepath = Cvar_VariableString("fs_homepath");
                const char* cdpath = Cvar_VariableString("fs_cdpath");
                const char* gamedir = Cvar_VariableString("fs_game");
#ifdef MACOS_X
                char* apppath = Cvar_VariableString("fs_apppath");
#endif

                const char* searchPaths[] = {
                    homepath,
#ifdef MACOS_X
                    apppath,
#endif
                    basepath,
                    cdpath,
                };
                size_t numPaths = ARRAY_LEN(searchPaths);

                libHandle = Sys_LoadDllFromPaths(filename, gamedir, searchPaths, numPaths, SearchPathFlags::SEARCH_PATH_BASE | SearchPathFlags::SEARCH_PATH_MOD,
                                                 __FUNCTION__);
                if (!libHandle)
                    return nullptr;
            }
        }
    }

    *moduleAPI = (GetModuleAPIProc*)Sys_LoadFunction(libHandle, "GetModuleAPI");
    if (!*moduleAPI) {
        Q_DPrintln("Sys_LoadGameDll({}) failed to find GetModuleAPI function:\n...{}!", name, Sys_LibraryError());
        Sys_UnloadLibrary(libHandle);
        return nullptr;
    }

    return libHandle;
}

/*
=================
Sys_SigHandler
=================
*/
void Sys_SigHandler(int signal)
{
    static bool signalcaught = false;

    if (signalcaught) {
        Q_FilePrintln(stderr, "DOUBLE SIGNAL FAULT: Received signal {}, exiting...", signal);
    }
    else {
        signalcaught = true;
        // VM_Forced_Unload_Start();
        // the server first: its game still calls the renderer, which the client unloads
        SV_Shutdown(Q_Format("Received signal {}", signal).c_str());
#ifndef DEDICATED
        CL_Shutdown();
        // CL_Shutdown(Q_Format("Received signal {}", signal).c_str(), true, true);
#endif
        // VM_Forced_Unload_Done();
    }

    Sys_Exit(2);
}

#ifdef MACOS_X
/*
 =================
 Sys_StripAppBundle

 Discovers if passed dir is suffixed with the directory structure of a Mac OS X
 .app bundle. If it is, the .app directory structure is stripped off the end and
 the result is returned. If not, dir is returned untouched.
 =================
 */
char* Sys_StripAppBundle(char* dir)
{
    static char cwd[MAX_OSPATH];

    Q_strncpyz(cwd, dir, sizeof(cwd));
    if (strcmp(Sys_Basename(cwd), "MacOS"))
        return dir;
    Q_strncpyz(cwd, Sys_Dirname(cwd), sizeof(cwd));
    if (strcmp(Sys_Basename(cwd), "Contents"))
        return dir;
    Q_strncpyz(cwd, Sys_Dirname(cwd), sizeof(cwd));
    if (!strstr(Sys_Basename(cwd), ".app"))
        return dir;
    Q_strncpyz(cwd, Sys_Dirname(cwd), sizeof(cwd));
    return cwd;
}
#endif

#ifndef DEFAULT_BASEDIR
#ifdef MACOS_X
#define DEFAULT_BASEDIR Sys_StripAppBundle(Sys_BinaryPath())
#else
#define DEFAULT_BASEDIR Sys_BinaryPath()
#endif
#endif

int main(int argc, char* argv[])
{
    int i;
    char commandLine[MAX_STRING_CHARS] = {0};

    logs::RescueOnCrash();
    Sys_PlatformInit(argc, argv);
    CON_Init();

    // get the initial time base
    Sys_Milliseconds();

#ifdef MACOS_X
    // This is passed if we are launched by double-clicking
    if (argc >= 2 && Q_strncmp(argv[1], "-psn", 4) == 0)
        argc = 1;
#endif

    Sys_SetBinaryPath(Sys_Dirname(argv[0]));
    Sys_SetDefaultInstallPath(DEFAULT_BASEDIR);

    // Concatenate the command line for passing to Com_Init
    for (i = 1; i < argc; i++) {
        const bool containsSpaces = (strchr(argv[i], ' ') != nullptr);
        if (containsSpaces)
            Q_strcat(commandLine, sizeof(commandLine), "\"");

        Q_strcat(commandLine, sizeof(commandLine), argv[i]);

        if (containsSpaces)
            Q_strcat(commandLine, sizeof(commandLine), "\"");

        Q_strcat(commandLine, sizeof(commandLine), " ");
    }

    Com_Init(commandLine);

    // main game loop
    while (1) {
        // between two frames only: the shutdown reads the console, and so does a map's load
        if (CON_StopAsked()) {
            Com_Quit_f();
        }

        // run the game
        Com_Frame();
    }

    // never gets here
    return 0;
}
