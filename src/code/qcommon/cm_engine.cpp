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

// cm_engine.cpp -- the single player's own part of the engines' collision (src/shared/collision/engine/cm_engine.cpp),
// Jedi Academy's and Jedi Outcast's: always a renderer, no bots, the modules' traces not recorded, Jedi Outcast's
// swamp water.

#include <qcommon/cm_public.h>
#include <qcommon/qcommon.h>

bool CM_RendererReadsMap()
{
    return true;
}

void CM_RecordModuleTraces([[maybe_unused]] bool on)
{
    // the game module copies the engine's table of functions when it is loaded and the cgame traces through its
    // system calls: no table to swap for recording versions, so the debug drawing shows the collision without them
}

void CM_DrawBotAreas([[maybe_unused]] void (*polygon)(int color, int numPoints, float* points), [[maybe_unused]] int value) {}

cvar_t* CM_RegisterDebugContents()
{
    return Cvar_Get("r_debugSurfaceContents", "0", cvarFlags_t::CVAR_CHEAT);
}

bool CM_SlickBrushesNotSolid()
{
#ifdef JK2_MODE
    return true; // the swamp's water of yavin_swamp, which cuts the visible sets and lets the player through
#else
    return false;
#endif
}
