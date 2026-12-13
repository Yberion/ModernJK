/*
===========================================================================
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

// g2_game_instances.h -- the games' Ghoul2 instances, which the engine allocates and frees for the game, the cgame and
// the UI: a module holds a pointer to one (given to the engine by its address), null until its first model, set back
// to null once a removal leaves it without a model or once it is cleaned; the renderer's calls take the instance
#pragma once

#include <rd-common/tr_public.h>

#include <cstring>

extern refexport_t* re;

// a module's pointer to an instance, given by its address
inline CGhoul2Info_v*& G2_GameInstance(void* ghoul2Ptr)
{
    return *static_cast<CGhoul2Info_v**>(ghoul2Ptr);
}

// whether the renderer takes a model's name (G2API_InitGhoul2Model): one, held by a model's record
inline bool G2_GameModelNameTaken(const char* fileName)
{
    return fileName != nullptr && fileName[0] != '\0' && std::strlen(fileName) < sizeof(CGhoul2Info::mFileName);
}

// a model added to an instance, the instance allocated for the first: kept when its model does not load, none for a name
// the renderer refuses (the module's pointer left as it was)
inline int G2_GameInitGhoul2Model(void* ghoul2Ptr, const char* fileName, int modelIndex, qhandle_t customSkin, qhandle_t customShader, int modelFlags,
                                  int lodBias)
{
    if (!ghoul2Ptr || !G2_GameModelNameTaken(fileName)) {
        return -1;
    }
    CGhoul2Info_v*& ghoul2 = G2_GameInstance(ghoul2Ptr);
    if (!ghoul2) {
        ghoul2 = new CGhoul2Info_v;
    }
    return re->G2API_InitGhoul2Model(*ghoul2, fileName, modelIndex, customSkin, customShader, modelFlags, lodBias);
}

// an instance whose last model a removal took, freed
inline void G2_GameFreeIfEmptied(CGhoul2Info_v*& ghoul2, bool removed)
{
    if (removed && !ghoul2->IsValid()) {
        delete ghoul2;
        ghoul2 = nullptr;
    }
}

inline bool G2_GameRemoveGhoul2Model(void* ghoul2Ptr, int modelIndex)
{
    if (!ghoul2Ptr || !G2_GameInstance(ghoul2Ptr)) {
        return false;
    }
    CGhoul2Info_v*& ghoul2 = G2_GameInstance(ghoul2Ptr);
    const bool removed = re->G2API_RemoveGhoul2Model(*ghoul2, modelIndex);
    G2_GameFreeIfEmptied(ghoul2, removed);
    return removed;
}

inline bool G2_GameRemoveGhoul2Models(void* ghoul2Ptr)
{
    if (!ghoul2Ptr || !G2_GameInstance(ghoul2Ptr)) {
        return false;
    }
    CGhoul2Info_v*& ghoul2 = G2_GameInstance(ghoul2Ptr);
    const bool removed = re->G2API_RemoveGhoul2Models(*ghoul2);
    G2_GameFreeIfEmptied(ghoul2, removed);
    return removed;
}

// an instance's models and gore marks freed, the instance with them
inline void G2_GameCleanGhoul2Models(void* ghoul2Ptr)
{
    if (!ghoul2Ptr || !G2_GameInstance(ghoul2Ptr)) {
        return;
    }
    CGhoul2Info_v*& ghoul2 = G2_GameInstance(ghoul2Ptr);
    re->G2API_CleanGhoul2Models(*ghoul2);
    delete ghoul2;
    ghoul2 = nullptr;
}

inline bool G2_GameHasGhoul2ModelOnIndex(void* ghoul2Ptr, int modelIndex)
{
    return ghoul2Ptr && G2_GameInstance(ghoul2Ptr) && re->G2API_HasGhoul2ModelOnIndex(*G2_GameInstance(ghoul2Ptr), modelIndex);
}

// a copy of an instance into a new one: refused when the module's pointer holds an instance already
inline void G2_GameDuplicateGhoul2Instance(void* g2From, void* g2To)
{
    if (!g2From || !g2To || G2_GameInstance(g2To)) {
        return;
    }
    CGhoul2Info_v*& ghoul2 = G2_GameInstance(g2To);
    ghoul2 = new CGhoul2Info_v;
    re->G2API_CopyGhoul2Instance(*static_cast<CGhoul2Info_v*>(g2From), *ghoul2, -1);
}
