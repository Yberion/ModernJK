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

// tr_model.cpp -- the multiplayer client renderer's part of the models' code (src/shared/rd-common/tr_model.cpp has the
// rest, the two multiplayer renderers' part src/codemp/rd-common/tr_ghoul2_common.cpp): a level's start and end, its
// registration's start

#include "tr_local.h"

// a level's start (the server's map load, and the client's own, where it joins a server's map): the models' files freed
// for a reload (devmapmdl, devmapall), else those a pure server's pk3s do not give; the lightmaps deleted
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

    R_Images_DeleteLightMaps(); // always do this now, makes no real load time difference, and lets designers work ok

    RE_RegisterModels_LevelLoadBegin(psMapName);
}

// this is now only called by the client, so should be ok to dump media...
//
void RE_RegisterMedia_LevelLoadEnd(void)
{
    RE_RegisterModels_LevelLoadEnd(false);

    RE_RegisterImages_LevelLoadEnd();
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

    // rww - 9-13-01 [1-26-01-sof2]
    // R_ClearFlares();

    RE_ClearScene();

    tr.registered = true;

    // NOTE: this sucks, for some reason the first stretch pic is never drawn
    // without this we'd see a white flash on a level load because the very
    // first time the level shot would not be drawn
    //	RE_StretchPic(0, 0, 0, 0, 0, 0, 1, 1, 0);
}
