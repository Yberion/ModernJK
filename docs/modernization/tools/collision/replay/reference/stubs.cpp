/*
===========================================================================
Copyright (C) 2026, ModernJK contributors

This file is part of the ModernJK source code.

ModernJK is free software; you can redistribute it and/or modify it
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

// stubs.cpp -- the few engine functions the multiplayer's collision before the library calls (the files beside this
// one, as they were), so that the replay tool runs it in the same process as the library: the memory from the C
// library (the hunk zero-filled and never freed), the files from the disk by their path, the settings at their
// defaults, the messages on the standard output, an error that stops the program.

#include <qcommon/qcommon.h>

#include "zone.h"

#include <fmt/format.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <vector>

void* Hunk_Alloc(int size, ha_pref preference)
{
    static_cast<void>(preference);
    return std::calloc(1, static_cast<size_t>(size > 0 ? size : 1));
}

void* Z_Malloc(int iSize, memtag_t eTag, bool bZeroit, int iAlign)
{
    static_cast<void>(eTag);
    static_cast<void>(iAlign);
    void* memory = std::malloc(static_cast<size_t>(iSize > 0 ? iSize : 1));
    if (bZeroit) {
        std::memset(memory, 0, static_cast<size_t>(iSize));
    }
    return memory;
}

void Z_Free(void* ptr)
{
    std::free(ptr);
}

cvar_t* Cvar_Get(const char* var_name, const char* value, cvarFlags_t flags, const char* var_desc)
{
    static_cast<void>(var_name);
    static_cast<void>(flags);
    static_cast<void>(var_desc);
    static std::vector<std::unique_ptr<cvar_t>> cvars;
    auto cvar = std::make_unique<cvar_t>();
    cvar->integer = static_cast<int>(std::strtol(value, nullptr, 10));
    cvars.push_back(std::move(cvar));
    return cvars.back().get();
}

static cvar_t dedicated = [] {
    cvar_t c{};
    c.integer = 1; // the map's file is not kept for a renderer
    return c;
}();
cvar_t* com_dedicated = &dedicated;

static std::vector<std::FILE*>& Files()
{
    static std::vector<std::FILE*> files(1, nullptr); // handle 0: none
    return files;
}

long FS_FOpenFileRead(const char* qpath, fileHandle_t* file, bool uniqueFILE)
{
    static_cast<void>(uniqueFILE);
    std::FILE* f = std::fopen(qpath, "rb");
    if (f == nullptr) {
        *file = 0;
        return -1;
    }
    std::fseek(f, 0, SEEK_END);
    const long length = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    Files().push_back(f);
    *file = static_cast<fileHandle_t>(Files().size() - 1);
    return length;
}

int FS_Read(void* buffer, int len, fileHandle_t f)
{
    return static_cast<int>(std::fread(buffer, 1, static_cast<size_t>(len), Files()[static_cast<size_t>(f)]));
}

void FS_FCloseFile(fileHandle_t f)
{
    std::fclose(Files()[static_cast<size_t>(f)]);
    Files()[static_cast<size_t>(f)] = nullptr;
}

uint32_t Com_BlockChecksum(const void* buffer, int length)
{
    static_cast<void>(buffer);
    static_cast<void>(length);
    return 0;
}

bool Sys_LowPhysicalMemory()
{
    return false;
}

void BotDrawDebugPolygons(void (*drawPoly)(int color, int numPoints, float* points), int value)
{
    static_cast<void>(drawPoly);
    static_cast<void>(value);
}

void Q_VPrint(printLevel_t level, lineEnd_t end, fmt::string_view fmt, fmt::format_args args)
{
    if (level == printLevel_t::PRINT_DEVELOPER) {
        return;
    }
    std::fputs(fmt::vformat(fmt, args).c_str(), stdout);
    if (end == lineEnd_t::NEWLINE) {
        std::fputc('\n', stdout);
    }
}

void Q_VError(errorParm_t code, fmt::string_view fmt, fmt::format_args args)
{
    static_cast<void>(code);
    fmt::println(stderr, "reference: {}", fmt::vformat(fmt, args));
    std::exit(2);
}
