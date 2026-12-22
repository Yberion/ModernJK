/*
===========================================================================
Copyright (C) 1999 - 2005, Id Software, Inc.
Copyright (C) 2000 - 2013, Raven Software, Inc.
Copyright (C) 2001 - 2013, Activision, Inc.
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

// tr_model.cpp -- the single player renderer's part of the models' code (src/shared/rd-common/tr_model.cpp has the
// rest): a level's start and end (the map's collision and the animations' configurations reloaded on demand, the
// screen's dissolve), its registration's start

#include <server/exe_headers.h>

#include <rd-common/tr_common.h>
#include "tr_local.h"

static bool gbAllowScreenDissolve = true;
//
// param "bAllowScreenDissolve" is just a convenient way of getting hold of a bool which can be checked by the code that
//	issues the InitDissolve command later in RE_RegisterMedia_LevelLoadEnd()
//
// a level's start: the map's collision freed for a reload (devmapbsp, devmapall), the models' files and the animations'
// configurations (devmapmdl, devmapall); the lightmaps deleted at every level, as the multiplayer does (the level's are
// made again with its map)
void RE_RegisterMedia_LevelLoadBegin(const char* psMapName, ForceReload_e eForceReload, bool bAllowScreenDissolve)
{
    gbAllowScreenDissolve = bAllowScreenDissolve;

    // for development purposes we may want to ditch certain media just before loading a map...
    //
    if (eForceReload == ForceReload_e::eForceReload_BSP || eForceReload == ForceReload_e::eForceReload_ALL) {
        ri.CM_DeleteCachedMap(true);
    }
    if (eForceReload == ForceReload_e::eForceReload_MODELS || eForceReload == ForceReload_e::eForceReload_ALL) {
        RE_RegisterModels_DeleteAll();
        extern void RE_AnimationCFGs_DeleteAll(void);
        RE_AnimationCFGs_DeleteAll();
    }

    R_Images_DeleteLightMaps();

    RE_RegisterModels_LevelLoadBegin(psMapName);
}

void RE_RegisterMedia_LevelLoadEnd(void)
{
    RE_RegisterModels_LevelLoadEnd(false);
    RE_RegisterImages_LevelLoadEnd();

    if (gbAllowScreenDissolve) {
        RE_InitDissolve(false);
    }

    *(ri.gbAlreadyDoingLoad()) = false;
}

// no pure server in the single player: its models' files are never dumped for it
int R_ModelPakChecksum(const char* /*name*/)
{
    return -1;
}

bool R_ModelFileStillPure(const char* /*name*/, int /*pakChecksum*/)
{
    return true;
}

/*
** RE_BeginRegistration
*/
void RE_BeginRegistration(glconfig_t* glconfigOut)
{
    r_clientStarted = true;

    R_Init();

    *glconfigOut = glConfig;

    R_IssuePendingRenderCommands();

    tr.viewCluster = -1; // force markleafs to regenerate

    RE_ClearScene();

    tr.registered = true;
}
