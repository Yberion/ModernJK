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

// ui_shared.h -- the multiplayer's values of the menus' shared code: the sizes and styles its menus are drawn for (the
// sliders, the wrapped texts' line gap, the text style 1), the file of its menus' names, the player's model's cvar, an
// item's Ghoul2 instance as the handle the module is given; then the menus' types (src/shared/ui/ui_shared.h).

#pragma once

#include <qcommon/q_shared.h>

#include <iterator>
#include <rd-common/tr_types.h>
#include <shared/qcommon/q_keycodes.h>

#include "menudef.h"

inline constexpr double SLIDER_WIDTH = 96.0;
inline constexpr double SLIDER_THUMB_HEIGHT = 20.0;
// the slider's bar and thumb below the item's top
inline constexpr double SLIDER_BAR_Y = 0.0;
inline constexpr double SLIDER_THUMB_Y = -2.0;

// the gap between a wrapped text's lines
inline constexpr int WRAPPED_LINE_GAP = 5;

// the text style 1 (ITEM_TEXTSTYLE_BLINK) pulsing and blinking, as the main menu's texts under its large buttons are
// written with it
inline constexpr bool TEXTSTYLE_BLINK_SHOWN = true;

// the player's model, asset_model ui_char_model
inline constexpr const char* CHAR_MODEL_CVAR = "ui_char_model";

// a model that is not Ghoul2 drawn with a fixed view and turn: none of the multiplayer's
inline constexpr bool MODEL_FIXED_VIEW = false;

// setitemrect's rectangle in the menu's place, else the screen's, as its pop-up menus are written
inline constexpr bool ITEMRECT_IN_MENU = true;

// the names the menus' files use, defined in the game's archives
inline constexpr const char* MENUDEF_FILE = "ui/jamp/menudef.h";

// an item's Ghoul2 instance: the handle the engine gives the module
using uiGhoul2_t = void*;

// the display context's functions of this game alone: none
struct displayContextGame_t {};

// the commands the controls menus bind, in the order of the controls' rows
inline constexpr const char* g_bindCommands[] = {"+altattack",
                                                 "+attack",
                                                 "+back",
                                                 "+button2",
                                                 "+force_drain",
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
                                                 "+scores",
                                                 "+speed",
                                                 "+strafe",
                                                 "+use",
                                                 "+useforce",
                                                 "automap_button",
                                                 "automap_toggle",
                                                 "bow",
                                                 "centerview",
                                                 "cg_thirdperson !",
                                                 "engage_duel",
                                                 "flourish",
                                                 "force_absorb",
                                                 "force_distract",
                                                 "force_forcepowerother",
                                                 "force_heal",
                                                 "force_healother",
                                                 "force_protect",
                                                 "force_pull",
                                                 "force_rage",
                                                 "force_seeing",
                                                 "force_speed",
                                                 "force_throw",
                                                 "forcenext",
                                                 "forceprev",
                                                 "gloat",
                                                 "invnext",
                                                 "invprev",
                                                 "meditate",
                                                 "messagemode",
                                                 "messagemode2",
                                                 "messagemode3",
                                                 "messagemode4",
                                                 "saberAttackCycle",
                                                 "taunt",
                                                 "use_bacta",
                                                 "use_electrobinoculars",
                                                 "use_field",
                                                 "use_seeker",
                                                 "use_sentry",
                                                 "voicechat",
                                                 "weapnext",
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

extern EnumArray<const char*, forcePowers_t, forcePowers_t::NUM_FORCE_POWERS> HolocronIcons;
