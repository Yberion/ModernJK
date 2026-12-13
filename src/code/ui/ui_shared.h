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

// ui_shared.h -- the single player's values of the menus' shared code (Jedi Academy's and Jedi Outcast's): the sizes
// and styles its menus are drawn for (the sliders, the wrapped texts' line gap, the text style 1, Jedi Outcast's turning
// logo), the file of its menus' names, the player's model's cvar, an item's Ghoul2 instance held by value, and the Ghoul2
// functions the engine gives its menus; then the menus' types (src/shared/ui/ui_shared.h).

#pragma once

#include <qcommon/q_shared.h>

#include <iterator>
#include <rd-common/tr_types.h>
#include <shared/qcommon/q_keycodes.h>

#include "menudef.h"

inline constexpr int NUM_CROSSHAIRS = 9;

inline constexpr double SLIDER_WIDTH = 128.0;
inline constexpr double SLIDER_THUMB_HEIGHT = 16.0;
// the slider's bar and thumb below the item's top
inline constexpr double SLIDER_BAR_Y = 2.0;
inline constexpr double SLIDER_THUMB_Y = 2.0;

// the gap between a wrapped text's lines
inline constexpr int WRAPPED_LINE_GAP = 4;

// the text style 1 (ITEM_TEXTSTYLE_BLINK) drawn as a normal text, as Jedi Academy's buttons are written with it
inline constexpr bool TEXTSTYLE_BLINK_SHOWN = false;

// the player's model, asset_model ui_char_model
inline constexpr const char* CHAR_MODEL_CVAR = "g_char_model";

// a model that is not Ghoul2 drawn with a fixed view and turn, as Jedi Outcast's turning logo is
#ifdef JK2_MODE
inline constexpr bool MODEL_FIXED_VIEW = true;
#else
inline constexpr bool MODEL_FIXED_VIEW = false;
#endif

// setitemrect's rectangle in the menu's place, else the screen's, as Jedi Academy's help menus are written
inline constexpr bool ITEMRECT_IN_MENU = false;

// the names the menus' files use, defined in the game's archives
#ifdef JK2_MODE
inline constexpr const char* MENUDEF_FILE = "ui/jk2mp/menudef.h";
#else
inline constexpr const char* MENUDEF_FILE = "ui/jamp/menudef.h";
#endif

// an item's Ghoul2 instance, held by the item
using uiGhoul2_t = CGhoul2Info_v;

// the display context's functions of this game alone: the Ghoul2 functions of the menus' models
struct displayContextGame_t {
    // rww - ghoul2 stuff. Add whatever you need here, remember to set it in _UI_Init or it will crash when you try to use it.
    bool (*g2_SetSkin)(CGhoul2Info_v& ghoul2, int modelIndex, qhandle_t customSkin, qhandle_t renderSkin);
    bool (*g2_RemoveGhoul2Model)(CGhoul2Info_v& ghlInfo, const int modelIndex);
    int (*g2_InitGhoul2Model)(CGhoul2Info_v& ghoul2, const char* fileName, int, qhandle_t customSkin, qhandle_t customShader, int modelFlags, int lodBias);
    int (*g2_AddBolt)(CGhoul2Info_v& ghoul2, const int modelIndex, const char* boneName);
    bool (*g2_GetBoltMatrix)(CGhoul2Info_v& ghoul2, const int modelIndex, const int boltIndex, mdxaBone_t* matrix, const vec3_t angles, const vec3_t position,
                             const int frameNum, qhandle_t* modelList, const vec3_t scale);
    void (*g2_GiveMeVectorFromMatrix)(mdxaBone_t& boltMatrix, orientations_t flags, vec3_t& vec);

    // Utility functions that don't immediately redirect to ghoul2 functions
    int (*g2hilev_SetAnim)(CGhoul2Info_v& ghoul2, int modelIndex, const char* boneName, animNumber_t animNum, const bool freeze);
};

// the commands the controls menus bind, in the order of the controls' rows
inline constexpr const char* g_bindCommands[] = {"+altattack",
                                                 "+attack",
                                                 "+back",
#ifndef JK2_MODE
                                                 "+force_drain",
#endif
                                                 "+force_grip",
                                                 "+force_lightning",
                                                 "+forward",
                                                 "+left",
                                                 "+lookdown",
                                                 "+lookup",
                                                 "+mlook",
                                                 "+movedown",
                                                 "+moveleft",
                                                 "+moveright",
                                                 "+moveup",
                                                 "+right",
                                                 "+speed",
                                                 "+strafe",
                                                 "+use",
                                                 "+useforce",
                                                 "centerview",
                                                 "cg_thirdperson !",
                                                 "datapad",
                                                 "exitview",
#ifndef JK2_MODE
                                                 "force_absorb",
#endif
                                                 "force_distract",
                                                 "force_heal",
#ifndef JK2_MODE
                                                 "force_protect",
#endif
                                                 "force_pull",
#ifndef JK2_MODE
                                                 "force_rage",
                                                 "force_sight",
#endif
                                                 "force_speed",
                                                 "force_throw",
                                                 "forcenext",
                                                 "forceprev",
                                                 "invnext",
                                                 "invprev",
                                                 "invuse",
                                                 "load auto",
#ifdef JK2_MODE
                                                 "load quik",
#else
                                                 "load quick",
#endif
                                                 "saberAttackCycle",
#ifdef JK2_MODE
                                                 "save quik*",
#else
                                                 "save quick",
#endif
                                                 "taunt",
                                                 "uimenu ingameloadmenu",
                                                 "uimenu ingamesavemenu",
                                                 "use_bacta",
                                                 "use_electrobinoculars",
                                                 "use_lightamp_goggles",
                                                 "use_seeker",
                                                 "use_sentry",
                                                 "weapnext",
                                                 "weapon 0",
                                                 "weapon 1",
                                                 "weapon 10",
                                                 "weapon 11",
                                                 "weapon 12",
                                                 "weapon 13",
                                                 "weapon 2",
                                                 "weapon 3",
                                                 "weapon 4",
                                                 "weapon 5",
                                                 "weapon 6",
                                                 "weapon 7",
                                                 "weapon 8",
                                                 "weapon 9",
                                                 "weapprev",
                                                 "zoom"};
inline constexpr std::size_t g_bindCount = std::size(g_bindCommands);

#include <shared/ui/ui_shared.h>
