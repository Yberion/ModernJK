/*
===========================================================================
Copyright (C) 2000 - 2013, Raven Software, Inc.
Copyright (C) 2001 - 2013, Activision, Inc.
Copyright (C) 2013 - 2015, OpenJK contributors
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

// mem_engine.cpp -- the multiplayer engine's own part of its memory (src/shared/memory/engine/mem_public.h): the purge
// after a failed allocation, and the level's end, which empties both arenas

#include <client/client.h>

void CIN_CloseAllVideos();
void CL_ShutdownCGame(void);
void CL_ShutdownUI(void);
void SV_ShutdownGameProgs(void);

// The map's file the collision keeps for the renderer, then the images and the models' files no level uses, each only
// when its owner is loaded (the renderer's between its load and its unload)
bool Mem_Purge() noexcept
{
    if (CM_DeleteCachedMap(false)) {
        return true;
    }

    if (re == nullptr) {
        return false;
    }

#ifndef DEDICATED
    if (re->RegisterImages_LevelLoadEnd()) {
        return true;
    }
#endif

    return re->RegisterModels_LevelLoadEnd(true);
}

/*
=================
Com_ClearLevel

The server calls this before shutting down or loading a new map, the client before it joins another server or plays a
demo: the game modules shut down, both arenas emptied, and the renderer forgets what they held
=================
*/
void Com_ClearLevel(void)
{

#ifndef DEDICATED
    CL_ShutdownCGame();
    CL_ShutdownUI();
#endif
    SV_ShutdownGameProgs();

#ifndef DEDICATED
    CIN_CloseAllVideos();
#endif

    Mem_Reset(memory::Arena::LEVEL);
    Mem_Reset(memory::Arena::RENDERING);

    if (re && re->ClearRegistrations) {
        re->ClearRegistrations();
    }

    VM_Clear();
}
