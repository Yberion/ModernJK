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
// rest, the two multiplayer renderers' part src/codemp/rd-common/tr_ghoul2_common.cpp): a level's start and end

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

// no sub-BSP: the dedicated server registers no client model
void RE_LoadWorldMap_Actual(const char* /*name*/, world_t& /*worldData*/, int /*index*/) {}
