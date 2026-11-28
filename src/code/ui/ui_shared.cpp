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

// ui_shared.cpp -- the single player's own part of the menus' code (src/shared/ui/ui_shared.cpp), for Jedi Academy and
// Jedi Outcast: what only its UI, compiled into the engine, can do (a file read, the string package, the Ghoul2
// models, the keys, the clipboard, its mission selection's and help menus).

// leave this at the top of all UI_xxxx files for PCH reasons...
//
#include <server/exe_headers.h>

#include "ui_local.h"

#include <game/anims.h>
// the animations' names, defined here for the engine
#include <cgame/animtable.h>

#include "ui_shared.h"
#include "menudef.h"

#include <qcommon/stringed_ingame.h>

void UI_LoadMenus(const char* menuFile, bool reset);

/*
===============
UI_ReadMenuFile
===============
*/
bool UI_ReadMenuFile(const char* fileName, std::string& text)
{
    char* buffer = nullptr;
    const int len = ui.FS_ReadFile(fileName, (void**)&buffer);
    if (!buffer) {
        return false;
    }
    text.assign(buffer, len > 0 ? len : 0);
    ui.FS_FreeFile(buffer);
    return len > 0;
}

/*
=================
UI_SetScriptItem
=================
*/
void UI_SetScriptItem(itemDef_t* item)
{
    uiInfo.runScriptItem = item;
}

/*
=================
UI_LoadMissingMenu
=================
*/
bool UI_LoadMissingMenu(const char* name)
{
    // A hack so we don't have to load all three mission menus before we know what tier we're on
    static const char* const missions[][2] = {
        {"ingameMissionSelect1", "ui/tier1.txt"}, {"ingameMissionSelect2", "ui/tier2.txt"}, {"ingameMissionSelect3", "ui/tier3.txt"}};
    for (const auto& mission : missions) {
        if (!Q_stricmp(name, mission[0])) {
            UI_LoadMenus(mission[1], false);
            Menus_CloseAll();
            Menus_OpenByName(mission[0]);
            return true;
        }
    }
    return false;
}

/*
=================
UI_MenuActivated
=================
*/
void UI_MenuActivated(const char* name)
{
    if (!Q_stricmp(name, "ingameForceSelect")) {
        int tier_storyinfo = Cvar_VariableIntegerValue("tier_storyinfo");
        if (tier_storyinfo == 1) {
            Menus_OpenByName("ingameForceHelp");
        }
    }

    if (!Q_stricmp(name, "ingameWpnSelect")) {
        int tier_storyinfo = Cvar_VariableIntegerValue("tier_storyinfo");
        if (tier_storyinfo == 1) {
            Menus_OpenByName("ingameWpnSelectHelp");
        }
    }
}

/*
=================
UI_OpenGoToMenu
=================
*/
void UI_OpenGoToMenu()
{
    extern char GoToMenu[1024];
    Menus_OpenByName(GoToMenu); // Give warning
}

/*
=================
UI_FeederIndex
=================
*/
int UI_FeederIndex(itemDef_t* item)
{
    float feederID = item->special;
    const char* name;
    int i, max;

    if (feederID == FEEDER_PLAYER_SPECIES) {
        return uiInfo.playerSpeciesIndex;
    }
    if (feederID == FEEDER_PLAYER_SKIN_HEAD) {
        name = Cvar_VariableString("ui_char_skin_head");
        max = uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].SkinHeadCount;
        for (i = 0; i < max; i++) {
            if (!Q_stricmp(name, uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].SkinHead[i].name)) {
                return i;
            }

            //	Cvar_Set("ui_char_skin_head", uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].SkinHeadNames[index]);
        }
        return -1;
    }
    else if (feederID == FEEDER_PLAYER_SKIN_TORSO) {
        name = Cvar_VariableString("ui_char_skin_torso");
        max = uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].SkinTorsoCount;
        for (i = 0; i < max; i++) {
            if (!Q_stricmp(name, uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].SkinTorso[i].name)) {
                return i;
            }
            //	Cvar_Set("ui_char_skin_head", uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].SkinHeadNames[index]);
        }
        return -1;
    }
    else if (feederID == FEEDER_PLAYER_SKIN_LEGS) {
        name = Cvar_VariableString("ui_char_skin_legs");
        max = uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].SkinLegCount;
        for (i = 0; i < max; i++) {
            if (!Q_stricmp(name, uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].SkinLeg[i].name)) {
                return i;
            }
            //	Cvar_Set("ui_char_skin_head", uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].SkinHeadNames[index]);
        }
        return -1;

        //	if (index >= 0 && index < uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].SkinLegCount)
        //	{
        //		Cvar_Set("ui_char_skin_legs", uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].SkinLegNames[index]);
        //	}
    }

    else if (feederID == FEEDER_COLORCHOICES) {
        extern void Item_RunScript(itemDef_t * item, const char* s); // from ui_shared;
        int currR, currG, currB, newR, newG, newB;
        currR = Cvar_VariableIntegerValue("ui_char_color_red");
        currG = Cvar_VariableIntegerValue("ui_char_color_green");
        currB = Cvar_VariableIntegerValue("ui_char_color_blue");

        max = uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].ColorCount;
        for (i = 0; i < max; i++) {
            Item_RunScript(item, uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].Color[i].actionText);
            newR = Cvar_VariableIntegerValue("ui_char_color_red");
            newG = Cvar_VariableIntegerValue("ui_char_color_green");
            newB = Cvar_VariableIntegerValue("ui_char_color_blue");
            if (currR == newR && currG == newG && currB == newB)
                return i;
        }
        return -1;

        // JLF junk copied code
        /*
extern void	Item_RunScript(itemDef_t *item, const char *s);		//from ui_shared;
        name = Cvar_VariableString("ui_char_skin_legs");
        max = uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].ColorCount;
        for ( i = 0; i < max ; i++)
        if (!qstrcmp(name, uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].SkinLegNames[i]))
        {
            return i;
        //	Cvar_Set("ui_char_skin_head", uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].SkinHeadNames[index]);
        }
        return -1;



        if (index >= 0 && index < uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].ColorCount)
        {
            Item_RunScript(item, uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].ColorActionText[index]);
        }
    */
    }
    return -1;
}

/*
=================
UI_MaxAnisotropy
=================
*/
float UI_MaxAnisotropy()
{
    return cls.glconfig.maxTextureFilterAnisotropy;
}

/*
=================
UI_FeederStrList
=================
*/
bool UI_FeederStrList(itemDef_t* item, multiDef_t* multiPtr)
{
    if (item->special == FEEDER_PLAYER_SPECIES) {
        for (; multiPtr->count < uiInfo.playerSpeciesCount; multiPtr->count++) {
            char speciesName[MAX_QPATH];
            Q_FormatTo(speciesName, "@MENUS_{}", uiInfo.playerSpecies[multiPtr->count].Name);
            multiPtr->cvarList[multiPtr->count] = String_Alloc(Q_strupr(speciesName));       // look up translation
            multiPtr->cvarStr[multiPtr->count] = uiInfo.playerSpecies[multiPtr->count].Name; // value
        }
        return true;
    }
    // languages
    if (item->special == FEEDER_LANGUAGES) {
        for (; multiPtr->count < uiInfo.languageCount; multiPtr->count++) {
            // The displayed text
            multiPtr->cvarList[multiPtr->count] = "@MENUS_MYLANGUAGE";
            // The cvar value that goes into se_language

#ifndef JK2_MODE // FIXME
            multiPtr->cvarStr[multiPtr->count] = SE_GetLanguageName(multiPtr->count);
#endif
        }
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
    Q_strncpyz(text.data(), SE_GetString(reference), static_cast<int>(text.size()));
}

/*
=================
UI_LanguageCount
=================
*/
std::optional<int> UI_LanguageCount()
{
#ifdef JK2_MODE
    return sp_language->modificationCount;
#else
    return se_language->modificationCount;
#endif
}

/*
=================
UI_LoadModel
=================
*/
bool UI_LoadModel(itemDef_t* item, const char* name)
{
    if (item->ghoul2.size() && item->ghoul2[0].mModelindex >= 0) {
        DC->g2_RemoveGhoul2Model(item->ghoul2, 0);
    }
    return DC->g2_InitGhoul2Model(item->ghoul2, name, 0, 0, 0, 0, 0) >= 0;
}

/*
=================
UI_SetModelAnim
=================
*/
int UI_SetModelAnim(itemDef_t* item, animNumber_t anim, bool freeze)
{
    return DC->g2hilev_SetAnim(&item->ghoul2[0], "model_root", anim, freeze);
}

/*
=================
UI_SetModelSkin
=================
*/
void UI_SetModelSkin(itemDef_t* item, qhandle_t skin)
{
    if (skin) {
        DC->g2_SetSkin(&item->ghoul2[0], 0, skin);
    }
    else {
        DC->g2_SetSkin(&item->ghoul2[0], -1, 0); // turn off custom skin
    }
}

/*
=================
UI_SetEntityGhoul2
=================
*/
void UI_SetEntityGhoul2(refEntity_t* ent, itemDef_t* item)
{
    ent->ghoul2 = &item->ghoul2;
}

void UI_TalkingHead(itemDef_t* item)
{
    //	static int facial_blink = DC->realTime + Q_flrand(4000.0, 8000.0);
    static int facial_timer = DC->realTime + Q_flrand(10000.0, 30000.0);
    //	static animNumber_t facial_anim = animNumber_t::FACE_ALERT;
    std::optional<animNumber_t> anim;

    // are we blinking?
    /*	if (facial_blink < 0)
        {	// yes, check if we are we done blinking ?
            if (-(facial_blink) < DC->realTime)
            {	// yes, so reset blink timer
                facial_blink = DC->realTime + Q_flrand(4000.0, 8000.0);
                CG_G2SetHeadBlink( cent, false );	//stop the blink
            }
        }
        else // no we aren't blinking
        {
            if (facial_blink < DC->realTime)// but should we start ?
            {
                CG_G2SetHeadBlink( cent, true );
                if (facial_blink == 1)
                {//requested to stay shut by SET_FACEEYESCLOSED
                    facial_blink = -(DC->realTime + 99999999.0f);// set blink timer
                }
                else
                {
                    facial_blink = -(DC->realTime + 300.0f);// set blink timer
                }
            }
        }
    */

    const sound::VoiceState voiceState = DC->sound->GetVoiceState(0);

    if (voiceState >= sound::VoiceState::Level1) // talking: the face by the voice's loudness
    {
        anim = animNumber_t::FACE_TALK1 + (std::to_underlying(voiceState) - std::to_underlying(sound::VoiceState::Level1));
        if (anim > animNumber_t::FACE_TALK4) {
            anim = animNumber_t::FACE_TALK4;
        }
        // reset timers so we don't start right away after talking
        facial_timer = DC->realTime + Q_flrand(2000.0, 7000.0);
    }
    else if (voiceState == sound::VoiceState::Silent) { // talking, but silent
        anim = animNumber_t::FACE_TALK0;
        // reset timers so we don't start right away after talking
        facial_timer = DC->realTime + Q_flrand(2000.0, 7000.0);
    }
    /*	else if (voiceState == sound::VoiceState::NotTalking)	//don't anim if in a slient part of speech
        {//not talking
            if (facial_timer < 0)	// are animating ?
            {	//yes
                if (-(facial_timer) < DC->realTime)// are we done animating ?
                {	// yes, reset timer
                    facial_timer = DC->realTime + Q_flrand(10000.0, 30000.0);
                }
                else
                {	// not yet, so choose anim
                    anim = facial_anim;
                }
            }
            else // no we aren't animating
            {	// but should we start ?
                if (facial_timer < DC->realTime)
                {//yes
                    facial_anim = animNumber_t::FACE_ALERT + Q_irand(0,2);	//alert, smile, frown
                    // set aux timer
                    facial_timer = -(DC->realTime + 2000.0);
                    anim = facial_anim;
                }
            }
        }//talking
    */
    if (facial_timer < DC->realTime) { // restart the base anim
        //		modelDef_t *modelPtr = item->typeData.model;
        // ItemParse_model_g2anim_go( item, "BOTH_STAND5IDLE1" );
        //		facial_timer = DC->realTime + Q_flrand(2000.0, 7000.0) + DC->g2hilev_SetAnim(&item->ghoul2[0], "model_root", modelPtr->g2anim, true);
    }
    if (anim) {
        DC->g2hilev_SetAnim(&item->ghoul2[0], "face", *anim, false);
    }
}

/*
=================
UI_KeyIsDown
=================
*/
bool UI_KeyIsDown(fakeAscii_t key)
{
    return Key_IsDown(key);
}

/*
=================
UI_GetClipboardData
=================
*/
void UI_GetClipboardData(std::span<char> text)
{
    ui.GetClipboardData(text.data(), static_cast<int>(text.size()));
}

void Menu_FreeGhoulItems(menuDef_t* menu)
{
    int i, j;
    for (i = 0; i < menu->itemCount; i++) {
        for (j = 0; j < menu->items[i]->ghoul2.size(); j++) {
            if (menu->items[i]->ghoul2[j].mModelindex >= 0) {
                DC->g2_RemoveGhoul2Model(menu->items[i]->ghoul2, j);
            }
        }
        (menu->items[i]->ghoul2).clear(); // clear is the public Free so i can actually remove this slot
    }
}
