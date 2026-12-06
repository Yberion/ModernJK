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

// cm_engine.cpp -- the multiplayer's own part of the engines' collision (src/shared/collision/engine/cm_engine.cpp):
// the dedicated server, the modules' traces for the debug drawing, the bots' areas.

#include <qcommon/cm_public.h>
#include <qcommon/qcommon.h>

void BotDrawDebugPolygons(void (*drawPoly)(int color, int numPoints, float* points), int value);

bool CM_RendererReadsMap()
{
    return com_dedicated->integer == 0;
}

void CM_RecordModuleTraces(bool on)
{
    CL_RecordCGameTraces(on);
    SV_RecordGameTraces(on);
}

void CM_DrawBotAreas(void (*polygon)(int color, int numPoints, float* points), int value)
{
    BotDrawDebugPolygons(polygon, value);
}

cvar_t* CM_RegisterDebugContents()
{
    return Cvar_Get("r_debugSurfaceContents", "0", cvarFlags_t::CVAR_CHEAT,
                    "the contents r_debugSurface 1 draws: a mask of the map's contents bits (1 solid, 2 lava, 4 water, 16 player clip, 32 monster clip, "
                    "64 bot clip, 128 shot clip, 131072 slime), 0 for every content");
}

bool CM_SlickBrushesNotSolid()
{
    return false;
}
