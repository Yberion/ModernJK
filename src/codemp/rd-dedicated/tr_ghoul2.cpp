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

#include <client/client.h> //FIXME!! EVIL - just include the definitions needed
#include "tr_local.h"
#include <qcommon/qcommon.h>
#include <ghoul2/G2.h>
#include <shared/ghoul2/skeleton.h>

#include <bit>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <ghoul2/g2_local.h>
#include <ghoul2/G2_skeleton.h>
#include <ghoul2/G2_gore.h>

// rww - RAGDOLL_BEGIN
#ifdef __linux__
#include <math.h>
#else
#include <float.h>
#endif
// rww - RAGDOLL_END

/*
==============
R_AddGHOULSurfaces
==============
*/
void R_AddGhoulSurfaces(trRefEntity_t* ent) {}

//=====================================================================================================================
// the dedicated server's part of the Ghoul2 calls (G2_API.h)

// The cvar "dedicated", found once rather than by its name at every model's registration
static int G2_Dedicated(void)
{
    static cvar_t* dedicated;

    if (!dedicated) {
        dedicated = ri.Cvar_Get("dedicated", "2", cvarFlags_t::CVAR_NONE, "");
    }
    return dedicated->integer;
}

// whether a model is registered by the server's registration: the game's calls
static bool G2_ShouldRegisterServer(void)
{
    if (!ri.GetCurrentVM)
        return false;

    vm_t* currentVM = ri.GetCurrentVM();

    if (currentVM && currentVM->slot == vmSlots_t::VM_GAME) {
        if (ri.Cvar_VariableIntegerValue("cl_running") && ri.Com_TheHunkMarkHasBeenMade() &&
            ShaderHashTableExists()) { // if the hunk has been marked then we are now loading client assets so don't load on server.
            return false;
        }

        return true;
    }
    return false;
}

qhandle_t G2_RegisterModel(const char* fileName)
{
    if (G2_Dedicated() || G2_ShouldRegisterServer()) { // supreme hackery!
        return R_RegisterModel(fileName, modelRegistration_t::SERVER);
    }
    return RE_RegisterModel(fileName);
}

// no level has its own copy of an animation in the multiplayer
void G2_RegisterLevelAnimations(const char* /*animName*/) {}

void* G2_PersistentMalloc(size_t size)
{
    return Z_Malloc(size, memtag::TAG_GHOUL2);
}

void G2_PersistentFree(const void* data)
{
    Z_Free(const_cast<void*>(data));
}

// the ragdoll's traces: the world alone (no cgame)
void Rag_Trace(trace_t* results, const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, const int passEntityNum,
               const contentsFlags_t contentmask, const EG2_Collision eG2TraceType)
{
    results->entityNum = ENTITYNUM_NONE;
    ri.CM_BoxTrace(results, start, end, mins, maxs, 0, contentmask);
    results->entityNum = results->fraction != 1.0 ? ENTITYNUM_WORLD : ENTITYNUM_NONE;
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
