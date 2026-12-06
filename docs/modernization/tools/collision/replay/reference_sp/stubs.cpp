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

// stubs.cpp -- the few engine functions the single player's collision before the library calls (the files beside this
// one, as they were), so that the replay tool runs it: the memory from the C library, the files from the disk by their
// path, the settings at their defaults, the messages on the standard output, an error that stops the program.

#include "qcommon.h"
#include "ojk_saved_game.h"

#include <fmt/format.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <vector>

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

int Z_Free(void* ptr)
{
    std::free(ptr);
    return 0;
}

// the clip map's memory is freed with the program
void Z_TagFree(memtag_t eTag)
{
    static_cast<void>(eTag);
}

cvar_t* Cvar_Get(const char* var_name, const char* value, cvarFlags_t flags)
{
    static_cast<void>(var_name);
    static_cast<void>(flags);
    static std::vector<std::unique_ptr<cvar_t>> cvars;
    auto cvar = std::make_unique<cvar_t>();
    cvar->integer = static_cast<int>(std::strtol(value, nullptr, 10));
    cvar->value = static_cast<float>(cvar->integer);
    cvars.push_back(std::move(cvar));
    return cvars.back().get();
}

static std::vector<std::FILE*>& Files()
{
    static std::vector<std::FILE*> files{nullptr}; // 0 is no file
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

// the saved games' portals (CM_WritePortalState, CM_ReadPortalState): never called by the replay
ojk::SavedGame& ojk::SavedGame::get_instance()
{
    std::abort();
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
