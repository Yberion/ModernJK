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

// tr_model.cpp -- the dedicated server renderer's part of the models' code (src/shared/rd-common/tr_model.cpp has the
// rest): a level's start and end, the models' files a pure server allows, its hunk cleared

#include "tr_local.h"

// a level's start: the models' files freed for a reload (devmapmdl, devmapall), else those a pure server's pk3s do not
// give
void RE_RegisterMedia_LevelLoadBegin(const char* psMapName, ForceReload_e eForceReload)
{
    // for development purposes we may want to ditch certain media just before loading a map...
    //
    if (eForceReload == ForceReload_e::eForceReload_MODELS || eForceReload == ForceReload_e::eForceReload_ALL) {
        RE_RegisterModels_DeleteAll();
    }
    else if (ri.Cvar_VariableIntegerValue("sv_pure")) {
        RE_RegisterModels_DumpNonPure();
    }

    RE_RegisterModels_LevelLoadBegin(psMapName);
}

void RE_RegisterMedia_LevelLoadEnd(void)
{
    RE_RegisterModels_LevelLoadEnd(false);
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
void RE_HunkClearCrap(void)
{ // get your dirty sticky assets off me, you damn dirty hunk!
    KillTheShaderHashTable();
    R_ClearModels();
    tr.numShaders = 0;
    tr.numSkins = 0;
}

void R_SVModelInit()
{
    R_ModelInit();
}
