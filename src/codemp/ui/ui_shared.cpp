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

// ui_shared.cpp -- the multiplayer's own part of the menus' code (src/shared/ui/ui_shared.cpp): what only its UI and
// cgame can do, through the engine's calls they are given (a file read, the string package, the Ghoul2 models and the
// tracker that frees them when the UI stops, the keys, the clipboard), and the force powers' icons of its HUD.

#ifdef _CGAME
#include <cgame/cg_local.h>
#else
#include "ui_local.h"
#endif

#include "ui_shared.h"
#include <game/bg_public.h>
#include <game/anims.h>
#include <ghoul2/G2.h>

EnumArray<const char*, forcePowers_t, forcePowers_t::NUM_FORCE_POWERS> HolocronIcons = {
    "gfx/mp/f_icon_lt_heal",       // FP_HEAL,
    "gfx/mp/f_icon_levitation",    // FP_LEVITATION,
    "gfx/mp/f_icon_speed",         // FP_SPEED,
    "gfx/mp/f_icon_push",          // FP_PUSH,
    "gfx/mp/f_icon_pull",          // FP_PULL,
    "gfx/mp/f_icon_lt_telepathy",  // FP_TELEPATHY,
    "gfx/mp/f_icon_dk_grip",       // FP_GRIP,
    "gfx/mp/f_icon_dk_l1",         // FP_LIGHTNING,
    "gfx/mp/f_icon_dk_rage",       // FP_RAGE,
    "gfx/mp/f_icon_lt_protect",    // FP_PROTECT,
    "gfx/mp/f_icon_lt_absorb",     // FP_ABSORB,
    "gfx/mp/f_icon_lt_healother",  // FP_TEAM_HEAL,
    "gfx/mp/f_icon_dk_forceother", // FP_TEAM_FORCE,
    "gfx/mp/f_icon_dk_drain",      // FP_DRAIN,
    "gfx/mp/f_icon_sight",         // FP_SEE,
    "gfx/mp/f_icon_saber_attack",  // FP_SABER_OFFENSE,
    "gfx/mp/f_icon_saber_defend",  // FP_SABER_DEFENSE,
    "gfx/mp/f_icon_saber_throw"    // FP_SABERTHROW
};

int UI_ParseAnimationFile(const char* filename, animSet_t* animset, bool isHumanoid);

#ifdef UI_BUILD
char currLanguage[32][128];
static const char languageString[32] = "@MENUS_MYLANGUAGE";
#endif

typedef struct uiG2PtrTracker_s uiG2PtrTracker_t;

struct uiG2PtrTracker_s {
    void* ghoul2;
    uiG2PtrTracker_t* next;
};

uiG2PtrTracker_t* ui_G2PtrTracker = nullptr;

void UI_InsertG2Pointer(void* ghoul2)
{
    uiG2PtrTracker_t** nextFree = &ui_G2PtrTracker;

    while ((*nextFree) && (*nextFree)->ghoul2) { // check if it has a ghoul2, if not we can reuse it.
        nextFree = &((*nextFree)->next);
    }

    if (!nextFree) { // shouldn't happen
        assert(0);
        return;
    }

    if (!(*nextFree)) { // if we aren't reusing a chain then allocate space for it.
        (*nextFree) = (uiG2PtrTracker_t*)BG_Alloc(sizeof(uiG2PtrTracker_t));
        (*nextFree)->next = nullptr;
    }

    (*nextFree)->ghoul2 = ghoul2;
}

bool UI_ClearG2Pointer(void* ghoul2)
{
    uiG2PtrTracker_t* next = ui_G2PtrTracker;

    if (!ghoul2) {
        return false;
    }

    while (next) {
        if (next->ghoul2 == ghoul2) { // found it, set it to null so we can reuse this link.
            next->ghoul2 = nullptr;
            return true;
        }

        next = next->next;
    }
    return false;
}

void UI_CleanupGhoul2(void)
{
    uiG2PtrTracker_t* next = ui_G2PtrTracker;

    while (next) {
        if (next->ghoul2 && trap->G2_HaveWeGhoul2Models(next->ghoul2)) // found a g2 instance, clean it.
            trap->G2API_CleanGhoul2Models(&next->ghoul2);

        next = next->next;
    }
}

/*
=================
UI_ReadMenuFile
=================
*/
bool UI_ReadMenuFile(const char* fileName, std::string& text)
{
    fileHandle_t f;
    const int len = trap->FS_Open(fileName, &f, fsMode_t::FS_READ);
    if (!f) {
        return false;
    }
    text.resize(len > 0 ? len : 0);
    if (len > 0) {
        trap->FS_Read(text.data(), len, f);
    }
    trap->FS_Close(f);
    return len > 0;
}

void UI_SetScriptItem(itemDef_t* item) {}

/*
=================
UI_LoadMissingMenu
=================
*/
bool UI_LoadMissingMenu(const char* name)
{
    return false;
}

/*
=================
UI_MenuActivated
=================
*/
void UI_MenuActivated(const char* name) {}

/*
=================
UI_OpenGoToMenu
=================
*/
void UI_OpenGoToMenu() {}

/*
=================
UI_FeederIndex
=================
*/
int UI_FeederIndex(itemDef_t* item)
{
    // shortcut: no multiplayer menu steps through a feeder by a script, upgrade when one does
    return -1;
}

/*
=================
UI_MaxAnisotropy
=================
*/
float UI_MaxAnisotropy()
{
    // the cgame's display context has no picture's configuration: its HUD has no such slider
    return DC->glconfig.maxTextureFilterAnisotropy;
}

/*
=================
UI_FeederStrList
=================
*/
bool UI_FeederStrList(itemDef_t* item, multiDef_t* multiPtr)
{
    if (item->special == FEEDER_PLAYER_SPECIES) {
#ifndef _CGAME
        for (; multiPtr->count < uiInfo.playerSpeciesCount; multiPtr->count++) {
            char speciesName[MAX_QPATH];
            Q_FormatTo(speciesName, "@MENUS_{}", uiInfo.playerSpecies[multiPtr->count].Name);
            multiPtr->cvarList[multiPtr->count] = String_Alloc(Q_strupr(speciesName));       // look up translation
            multiPtr->cvarStr[multiPtr->count] = uiInfo.playerSpecies[multiPtr->count].Name; // value
        }
#endif
        return true;
    }
    // languages
    if (item->special == FEEDER_LANGUAGES) {
#ifdef UI_BUILD
        for (; multiPtr->count < uiInfo.languageCount; multiPtr->count++) {
            // The displayed text
            trap->SE_GetLanguageName((const int)multiPtr->count, (char*)currLanguage[multiPtr->count]); // eg "English"
            multiPtr->cvarList[multiPtr->count] = languageString;
            // The cvar value that goes into se_language
            trap->SE_GetLanguageName((const int)multiPtr->count, (char*)currLanguage[multiPtr->count]);
            multiPtr->cvarStr[multiPtr->count] = currLanguage[multiPtr->count];
        }
#endif
        return true;
    }
    return false;
}

/*
=================
UI_GetString
=================
*/
void UI_GetString(const char* reference, std::span<char> text)
{
    trap->SE_GetStringTextString(reference, text.data(), static_cast<int>(text.size()));
}

/*
=================
UI_LanguageCount
=================
*/
std::optional<int> UI_LanguageCount()
{
#ifdef _CGAME
    // the cgame does not follow the language: its HUD's texts keep their first measure
    return std::nullopt;
#else
    return se_language.modificationCount;
#endif
}

/*
=================
UI_LoadModel
=================
*/
bool UI_LoadModel(itemDef_t* item, const char* name)
{
    if (item->ghoul2) {
        // an instance the tracker no longer holds was freed by the UI's shutdown
        if (UI_ClearG2Pointer(item->ghoul2)) {
            trap->G2API_CleanGhoul2Models(&item->ghoul2); // remove ghoul info
        }
        item->ghoul2 = nullptr;
    }

    if (trap->G2API_InitGhoul2Model(&item->ghoul2, name, 0, item->typeData.model->g2skin, 0, 0, 0) < 0) {
        return false;
    }
    UI_InsertG2Pointer(item->ghoul2); // remember it so we can free it when the ui shuts down.
    return true;
}

/*
=================
UI_SetModelAnim
=================
*/
int UI_SetModelAnim(itemDef_t* item, animNumber_t anim, [[maybe_unused]] bool freeze)
{
    // the multiplayer's models stay on an animation's last frame whether it is the datapad's or not
    char GLAName[MAX_QPATH];

    GLAName[0] = 0;
    trap->G2API_GetGLAName(item->ghoul2, 0, GLAName);

    if (!GLAName[0]) {
        return 0;
    }

    char* slash = Q_strrchr(GLAName, '/');
    if (!slash) { // If this isn't true the gla path must be messed up somehow.
        return 0;
    }
    strcpy(slash, "/animation.cfg");

    const int animIndex = UI_ParseAnimationFile(GLAName, nullptr, false);
    if (animIndex == -1) {
        return 0;
    }

    // We parsed out the animation info for whatever model this is
    animation_t* animation = &(*bgAllAnims[animIndex].anims)[anim];

    int sFrame = animation->firstFrame;
    int eFrame = animation->firstFrame + animation->numFrames;
    boneFlags_t flags = boneFlags_t::BONE_ANIM_OVERRIDE_FREEZE;
    int time = DC->realTime;
    float animSpeed = 50.0f / animation->frameLerp;
    int blendTime = 150;

    if (animation->loopFrames != -1) {
        flags |= boneFlags_t::BONE_ANIM_OVERRIDE_LOOP;
    }

    trap->G2API_SetBoneAnim(item->ghoul2, 0, "model_root", sFrame, eFrame, flags, animSpeed, time, -1, blendTime);
    return animation->frameLerp * (animation->numFrames - 2);
}

/*
=================
UI_SetModelSkin
=================
*/
void UI_SetModelSkin(itemDef_t* item, qhandle_t skin)
{
    trap->G2API_SetSkin(item->ghoul2, 0, skin, skin);
}

/*
=================
UI_SetEntityGhoul2
=================
*/
void UI_SetEntityGhoul2(refEntity_t* ent, itemDef_t* item)
{
    ent->ghoul2 = item->ghoul2;
}

/*
=================
UI_TalkingHead
=================
*/
void UI_TalkingHead(itemDef_t* item)
{
    // the multiplayer's menus play no character's voice
}

/*
=================
UI_KeyIsDown
=================
*/
bool UI_KeyIsDown(fakeAscii_t key)
{
    return trap->Key_IsDown(key);
}

/*
=================
UI_GetClipboardData
=================
*/
void UI_GetClipboardData(std::span<char> text)
{
#ifdef UI_BUILD
    trap->GetClipboardData(text.data(), static_cast<int>(text.size()));
#else
    // the cgame's HUD has no text field
    text[0] = '\0';
#endif
}

/*
=================
Menu_FreeGhoulItems
=================
*/
void Menu_FreeGhoulItems(menuDef_t* menu)
{
    for (int i = 0; i < menu->itemCount; i++) {
        itemDef_t* item = menu->items[i];
        if (item->ghoul2) {
            // an instance the tracker no longer holds was freed by the UI's shutdown
            if (UI_ClearG2Pointer(item->ghoul2)) {
                trap->G2API_CleanGhoul2Models(&item->ghoul2); // remove ghoul info
            }
            item->ghoul2 = nullptr;
            item->flags &= ~itemModelFlags_t::ITF_G2VALID;
        }
    }
}
