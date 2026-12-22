/*
===========================================================================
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

// tr_ghoul2_common.cpp -- the multiplayer's part of the Ghoul2 calls and the models' code the shared code calls by name
// (src/shared/ghoul2/engine/G2_API.h, src/shared/rd-common/tr_model.h), the same in its two renderers (the client's,
// rd-vanilla, and the dedicated server's, rd-dedicated), each compiling it with its own tr_local.h: a model's
// registration, the instances' memory over a renderer's restart, the gore marks on every model, the models' files a pure
// server allows, the arenas emptied. Each renderer's own: whether a model goes through the server's registration
// (G2_RegistersOnServer, its tr_ghoul2.cpp)

#include <tr_local.h>

qhandle_t G2_RegisterModel(const char* fileName)
{
    if (G2_RegistersOnServer()) {
        return R_RegisterModel(fileName, modelRegistration_t::SERVER);
    }
    return RE_RegisterModel(fileName);
}

// no level has its own copy of an animation in the multiplayer
void G2_RegisterLevelAnimations(const char* /*animName*/) {}

void* G2_PersistentMalloc(size_t size)
{
    return Mem_Allocate(size, memory::Tag::GHOUL2);
}

void G2_PersistentFree(const void* data)
{
    Mem_Free(const_cast<void*>(data));
}

// whether a gore mark is made on every model of an instance
bool G2_GoreMarksAllModels()
{
    static cvar_t* cg_g2MarksAllModels = nullptr;
    if (cg_g2MarksAllModels == nullptr) {
        cg_g2MarksAllModels = ri.Cvar_Get("cg_g2MarksAllModels", "0", cvarFlags_t::CVAR_NONE, "");
    }
    return cg_g2MarksAllModels != nullptr && cg_g2MarksAllModels->integer;
}

// the checksum of the pk3 a model's file is read from, -1 for a file outside a pk3
int R_ModelPakChecksum(const char* name)
{
    int iCheckSum = -1;
    return ri.FS_FileIsInPAK(name, &iCheckSum) == 1 ? iCheckSum : -1;
}

// whether a model's file still comes from the pk3 it was read from, as a pure server allows
bool R_ModelFileStillPure(const char* name, int pakChecksum)
{
    int iCheckSum = -1;
    const int iInPak = ri.FS_FileIsInPAK(name, &iCheckSum);
    return iInPak != -1 && iCheckSum == pakChecksum;
}

extern void KillTheShaderHashTable(void);
// the arenas emptied: the shaders, the models and the skins they held forgotten
void RE_ClearRegistrations(void)
{
    KillTheShaderHashTable();
    R_ClearModels();
    tr.numShaders = 0;
    tr.numSkins = 0;
}

void R_SVModelInit()
{
    R_ModelInit();
}
