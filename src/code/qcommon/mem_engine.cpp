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

// mem_engine.cpp -- the single player engine's own part of its memory (src/shared/memory/engine/mem_public.h), Jedi
// Academy's and Jedi Outcast's: the purge after a failed allocation, and the level's end, which empties both arenas

#include <client/client.h>

void CIN_CloseAllVideos();

// The map's file the collision keeps for the renderer, then the images and the models' files no level uses, each only
// when its owner is loaded (the renderer's between its load and its unload, which clears its exports)
bool Mem_Purge() noexcept
{
    if (CM_DeleteCachedMap(false)) {
        return true;
    }

    if (re.RegisterImages_LevelLoadEnd == nullptr || re.RegisterModels_LevelLoadEnd == nullptr) {
        return false;
    }

    if (re.RegisterImages_LevelLoadEnd()) {
        return true;
    }

    return re.RegisterModels_LevelLoadEnd(true);
}

/*
=================
Com_ClearLevel

The server calls this before loading a new map, the program at its start and when an error or a disconnection leads to
the menu: both arenas emptied, the videos closed, and the renderer's Ghoul2 state that pointed into them cleared
=================
*/
void Com_ClearLevel(void)
{
    Mem_Reset(memory::Arena::LEVEL);
    Mem_Reset(memory::Arena::RENDERING);

    CIN_CloseAllVideos();

    if (re.R_ClearStuffToStopGhoul2CrashingThings)
        re.R_ClearStuffToStopGhoul2CrashingThings();
}
