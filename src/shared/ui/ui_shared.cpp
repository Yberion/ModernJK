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

// ui_shared.cpp -- the menus' code of the three games, compiled by each menus' module (the multiplayer's UI and cgame, the
// single player's engine for Jedi Academy and Jedi Outcast) against its own headers: a menu and its items set up, drawn,
// given the keys and the pointer, their scripts run, their keywords read (the files themselves are read by
// ui_parse.cpp). What only a tree can do is a small function of that tree's ui/ui_shared.cpp, and a game's own values
// are given by its ui/ui_shared.h (src/shared/ui/README.md).

#ifdef _CGAME
#include <cgame/cg_local.h>
#else
#include <ui/ui_local.h>
#endif

#include <ui/ui_shared.h>
#include <game/bg_public.h>
#include <game/anims.h>
#include <ghoul2/G2.h>

#include <shared/client/field.h>
#include <shared/ui/navigation/navigation.h>

#include <algorithm>
#include <array>
#include <string>

constexpr int SCROLL_TIME_START = 500;
constexpr int SCROLL_TIME_ADJUST = 150;
constexpr int SCROLL_TIME_ADJUSTOFFSET = 40;
constexpr int SCROLL_TIME_FLOOR = 20;

typedef struct scrollInfo_s {
    int nextScrollTime;
    int nextAdjustTime;
    int adjustValue;
    fakeAscii_t scrollKey;
    float xStart;
    float yStart;
    itemDef_t* item;
    bool scrollDir;
} scrollInfo_t;

#ifndef _CGAME // the UI's, defined in its other files
extern void UI_SaberDrawBlades(itemDef_t* item, vec3_t origin, vec3_t angles);

extern void UI_SaberLoadParms(void);
extern bool ui_saber_parms_parsed;
extern void UI_CacheSaberGlowGraphics(void);

extern vmCvar_t ui_char_color_red;
extern vmCvar_t ui_char_color_green;
extern vmCvar_t ui_char_color_blue;
#endif

bool Item_SetFocus(itemDef_t* item, float x, float y);
static bool Item_Paint(itemDef_t* item, bool bDraw);

static scrollInfo_t scrollInfo;

static void (*captureFunc)(void* p) = nullptr;
static void* captureData = nullptr;
static itemDef_t* itemCapture = nullptr; // item that has the mouse captured ( if any )

displayContextDef_t* DC = nullptr;

static bool g_waitingForKey = false;
static bool g_editingField = false;

static itemDef_t* g_bindItem = nullptr;
static itemDef_t* g_editItem = nullptr;

menuDef_t Menus[MAX_MENUS]; // defined menus
int menuCount = 0;          // how many

menuDef_t* menuStack[MAX_OPEN_MENUS];
int openMenuCount = 0;

static bool debugMode = false;

constexpr int DOUBLE_CLICK_DELAY = 300;
static int lastListBoxClickTime = 0;

void Item_RunScript(itemDef_t* item, const char* s);
void Item_SetupKeywordHash(void);
void Menu_SetupKeywordHash(void);
int BindingIDFromName(const char* name);
bool Item_Bind_HandleKey(itemDef_t* item, std::optional<fakeAscii_t> key, bool down);
itemDef_t* Menu_SetPrevCursorItem(menuDef_t* menu);
itemDef_t* Menu_SetNextCursorItem(menuDef_t* menu);
static void Menu_Navigate(menuDef_t* menu, menu_navigation::Direction direction);
static bool Menu_OverActiveItem(menuDef_t* menu, float x, float y);
static void Item_TextScroll_BuildLines(itemDef_t* item);
void Menu_SetItemText(const menuDef_t* menu, const char* itemName, const char* text);
extern bool ItemParse_asset_model_go(itemDef_t* item, const char* name, int* runTimeLength);
extern bool ItemParse_model_g2anim_go(itemDef_t* item, const char* animName);

#ifdef _CGAME
constexpr int MEM_POOL_SIZE = 128 * 1024;
#else
constexpr int MEM_POOL_SIZE = 4 * 1024 * 1024;
#endif

static char memoryPool[MEM_POOL_SIZE];
static int allocPoint;
static bool outOfMemory;

typedef struct itemFlagsDef_s {
    const char* string;
    windowFlags_t value;
} itemFlagsDef_t;

itemFlagsDef_t itemFlags[] = {{"WINDOW_INACTIVE", windowFlags_t::WINDOW_INACTIVE}, {nullptr, windowFlags_t::WINDOW_NONE}};

/*
===============
UI_Alloc
===============
*/
void* UI_Alloc(int size)
{
    char* p;

    if (allocPoint + size > MEM_POOL_SIZE) {
        outOfMemory = true;
        Q_Println("UI_Alloc: Failure. Out of memory!");
        return nullptr;
    }

    p = &memoryPool[allocPoint];

    allocPoint += (size + 15) & ~15;

    return p;
}

/*
===============
UI_InitMemory
===============
*/
void UI_InitMemory(void)
{
    allocPoint = 0;
    outOfMemory = false;
}

bool UI_OutOfMemory(void)
{
    return outOfMemory;
}

constexpr int HASH_TABLE_SIZE = 2048;
/*
================
return a hash value for the string
================
*/
static unsigned hashForString(const char* str)
{
    int i;
    unsigned hash;
    char letter;

    hash = 0;
    i = 0;
    while (str[i] != '\0') {
        letter = tolower((unsigned char)str[i]);
        hash += (unsigned)(letter) * (i + 119);
        i++;
    }
    hash &= (HASH_TABLE_SIZE - 1);
    return hash;
}

typedef struct stringDef_s {
    struct stringDef_s* next;
    const char* str;
} stringDef_t;

static int strPoolIndex = 0;
static char strPool[STRING_POOL_SIZE];

static stringDef_t* strHandle[HASH_TABLE_SIZE];

const char* String_Alloc(const char* p)
{
    int len;
    unsigned hash;
    stringDef_t *str, *last;
    static const char* staticNULL = "";

    if (p == nullptr) {
        return nullptr;
    }

    if (*p == 0) {
        return staticNULL;
    }

    hash = hashForString(p);

    str = strHandle[hash];
    while (str) {
        if (strcmp(p, str->str) == 0) {
            return str->str;
        }
        str = str->next;
    }

    len = strlen(p);
    if (len + strPoolIndex + 1 < STRING_POOL_SIZE) {
        int ph = strPoolIndex;
        strcpy(&strPool[strPoolIndex], p);
        strPoolIndex += len + 1;

        str = strHandle[hash];
        last = str;
        while (last && last->next) {
            last = last->next;
        }

        str = (stringDef_t*)UI_Alloc(sizeof(stringDef_t));
        if (!str) {
            return &strPool[ph]; // the menus' memory full (UI_Alloc told it): the text kept, without its entry in the table
        }
        str->next = nullptr;
        str->str = &strPool[ph];
        if (last) {
            last->next = str;
        }
        else {
            strHandle[hash] = str;
        }
        return &strPool[ph];
    }

    // Increase STRING_POOL_SIZE.
    Q_Println(S_COLOR_RED "String pool has been exhausted.");
    return nullptr;
}

void String_Report()
{
    float f;
    Q_Println("Memory/String Pool Info");
    Q_Println("----------------");
    f = strPoolIndex;
    f /= STRING_POOL_SIZE;
    f *= 100;
    Q_Println("String Pool is {:.1f}% full, {} bytes out of {} used.", f, strPoolIndex, STRING_POOL_SIZE);
    f = allocPoint;
    f /= MEM_POOL_SIZE;
    f *= 100;
    Q_Println("Memory Pool is {:.1f}% full, {} bytes out of {} used.", f, allocPoint, MEM_POOL_SIZE);
}

/*
=================
String_Init
=================
*/
void String_Init()
{
    int i;
    for (i = 0; i < HASH_TABLE_SIZE; i++) {
        strHandle[i] = nullptr;
    }
    strPoolIndex = 0;
    // the menus hold their texts in the pool: they go with it, their models freed
    Menu_Reset();
    openMenuCount = 0;
    UI_InitMemory();
    Item_SetupKeywordHash();
    Menu_SetupKeywordHash();
    if (DC && DC->getBindingBuf) {
        Controls_GetConfig();
    }
}

/*
=================
LerpColor
=================
*/
void LerpColor(vec4_t a, vec4_t b, vec4_t c, float t)
{
    int i;

    // lerp and clamp each component
    for (i = 0; i < 4; i++) {
        c[i] = a[i] + t * (b[i] - a[i]);
        if (c[i] < 0)
            c[i] = 0;
        else if (c[i] > 1.0)
            c[i] = 1.0;
    }
}

/*
=================
Float_Parse
=================
*/
bool Float_Parse(const char** p, float* f)
{
    char* token;
    token = COM_ParseExt(p, false);
    if (token && token[0] != 0) {
        *f = Q_atof(token);
        return true;
    }
    else {
        return false;
    }
}

/*
=================
Color_Parse
=================
*/
bool Color_Parse(const char** p, vec4_t* c)
{
    int i;
    float f;

    for (i = 0; i < 4; i++) {
        if (!Float_Parse(p, &f)) {
            return false;
        }
        (*c)[i] = f;
    }
    return true;
}

/*
=================
Int_Parse
=================
*/
bool Int_Parse(const char** p, int* i)
{
    char* token;
    token = COM_ParseExt(p, false);

    if (token && token[0] != 0) {
        *i = atoi(token);
        return true;
    }
    else {
        return false;
    }
}

/*
=================
Rect_Parse
=================
*/
bool Rect_Parse(const char** p, rectDef_t* r)
{
    if (Float_Parse(p, &r->x)) {
        if (Float_Parse(p, &r->y)) {
            if (Float_Parse(p, &r->w)) {
                if (Float_Parse(p, &r->h)) {
                    return true;
                }
            }
        }
    }
    return false;
}

/*
=================
String_Parse
=================
*/
bool String_Parse(const char** p, const char** out)
{
    char* token;

    token = COM_ParseExt(p, false);
    if (token && token[0] != 0) {
        *(out) = String_Alloc(token);
        return *(out) != nullptr;
    }
    return false;
}

// display, window, menu, item code
//

/*
==================
Init_Display

Initializes the display with a structure to all the drawing routines
 ==================
*/
void Init_Display(displayContextDef_t* dc)
{
    DC = dc;
}

// type and style painting

void GradientBar_Paint(rectDef_t* rect, vec4_t color)
{
    // gradient bar takes two paints
    DC->setColor(color);
    DC->drawHandlePic(rect->x, rect->y, rect->w, rect->h, DC->Assets.gradientBar);
    DC->setColor(nullptr);
}

/*
==================
Window_Init

Initializes a window structure ( windowDef_t ) with defaults

==================
*/
void Window_Init(windowDef_t* w)
{
    memset(w, 0, sizeof(windowDef_t));
    w->borderSize = 1;
    w->foreColor[0] = w->foreColor[1] = w->foreColor[2] = w->foreColor[3] = 1.0;
    w->cinematic = -1;
}

void Fade(windowFlags_t* flags, float* f, float clamp, int* nextTime, int offsetTime, bool bFlags, float fadeAmount)
{
    if (Any(*flags & (windowFlags_t::WINDOW_FADINGOUT | windowFlags_t::WINDOW_FADINGIN))) {
        if (DC->realTime > *nextTime) {
            *nextTime = DC->realTime + offsetTime;
            if (Any(*flags & windowFlags_t::WINDOW_FADINGOUT)) {
                *f -= fadeAmount;
                if (bFlags && *f <= 0.0)
                    *flags &= ~(windowFlags_t::WINDOW_FADINGOUT | windowFlags_t::WINDOW_VISIBLE);
            }
            else {
                *f += fadeAmount;
                if (*f >= clamp) {
                    *f = clamp;
                    if (bFlags)
                        *flags &= ~windowFlags_t::WINDOW_FADINGIN;
                }
            }
        }
    }
}

void Window_Paint(Window* w, float fadeAmount, float fadeClamp, float fadeCycle)
{
    // float bordersize = 0;
    vec4_t color;
    rectDef_t fillRect;

    if (w == nullptr) {
        return;
    }

    if (debugMode) {
        color[0] = color[1] = color[2] = color[3] = 1;
        DC->drawRect(w->rect.x, w->rect.y, w->rect.w, w->rect.h, 1, color);
    }

    if (w->style == 0 && w->border == 0) {
        return;
    }

    fillRect = w->rect;
    if (w->border != 0) {
        fillRect.x += w->borderSize;
        fillRect.y += w->borderSize;
        fillRect.w -= w->borderSize + 1;
        fillRect.h -= w->borderSize + 1;
    }

    if (w->style == WINDOW_STYLE_FILLED) {
        // box, but possible a shader that needs filled
        if (w->background) {
            Fade(&w->flags, &w->backColor[3], fadeClamp, &w->nextTime, fadeCycle, true, fadeAmount);
            DC->setColor(w->backColor);
            DC->drawHandlePic(fillRect.x, fillRect.y, fillRect.w, fillRect.h, w->background);
            DC->setColor(nullptr);
        }
        else {
            DC->fillRect(fillRect.x, fillRect.y, fillRect.w, fillRect.h, w->backColor);
        }
    }
    else if (w->style == WINDOW_STYLE_GRADIENT) {
        GradientBar_Paint(&fillRect, w->backColor);
        // gradient bar
    }
    else if (w->style == WINDOW_STYLE_SHADER) {
        bool playerColor = false;
#ifndef _CGAME
        playerColor = Any(w->flags & windowFlags_t::WINDOW_PLAYERCOLOR);
        if (playerColor) {
            vec4_t color;
            color[0] = ui_char_color_red.integer / 255.0f;
            color[1] = ui_char_color_green.integer / 255.0f;
            color[2] = ui_char_color_blue.integer / 255.0f;
            color[3] = 1;
            DC->setColor(color);
        }
#endif
        if (!playerColor && Any(w->flags & windowFlags_t::WINDOW_FORECOLORSET)) {
            DC->setColor(w->foreColor);
        }
        DC->drawHandlePic(fillRect.x, fillRect.y, fillRect.w, fillRect.h, w->background);
        DC->setColor(nullptr);
    }
    else if (w->style == WINDOW_STYLE_TEAMCOLOR) {
        if (DC->getTeamColor) {
            DC->getTeamColor(&color);
            DC->fillRect(fillRect.x, fillRect.y, fillRect.w, fillRect.h, color);
        }
    }
    else if (w->style == WINDOW_STYLE_CINEMATIC) {
        if (w->cinematic == -1) {
            w->cinematic = DC->playCinematic(w->cinematicName, fillRect.x, fillRect.y, fillRect.w, fillRect.h);
            if (w->cinematic == -1)
                w->cinematic = -2;
        }
        if (w->cinematic >= 0) {
            DC->runCinematicFrame(w->cinematic);
            DC->drawCinematic(w->cinematic, fillRect.x, fillRect.y, fillRect.w, fillRect.h);
        }
    }

    if (w->border == WINDOW_BORDER_FULL) {
        // full
        // HACK HACK HACK
        if (w->style == WINDOW_STYLE_TEAMCOLOR) {
            if (color[0] > 0) {
                // red
                color[0] = 1;
                color[1] = color[2] = .5;
            }
            else {
                color[2] = 1;
                color[0] = color[1] = .5;
            }
            color[3] = 1;
            DC->drawRect(w->rect.x, w->rect.y, w->rect.w, w->rect.h, w->borderSize, color);
        }
        else {
            DC->drawRect(w->rect.x, w->rect.y, w->rect.w, w->rect.h, w->borderSize, w->borderColor);
        }
    }
    else if (w->border == WINDOW_BORDER_HORZ) {
        // top/bottom
        DC->setColor(w->borderColor);
        DC->drawTopBottom(w->rect.x, w->rect.y, w->rect.w, w->rect.h, w->borderSize);
        DC->setColor(nullptr);
    }
    else if (w->border == WINDOW_BORDER_VERT) {
        // left right
        DC->setColor(w->borderColor);
        DC->drawSides(w->rect.x, w->rect.y, w->rect.w, w->rect.h, w->borderSize);
        DC->setColor(nullptr);
    }
    else if (w->border == WINDOW_BORDER_KCGRADIENT) {
        // this is just two gradient bars along each horz edge
        rectDef_t r = w->rect;
        r.h = w->borderSize;
        GradientBar_Paint(&r, w->borderColor);
        r.y = w->rect.y + w->rect.h - 1;
        GradientBar_Paint(&r, w->borderColor);
    }
}

void Item_SetScreenCoords(itemDef_t* item, float x, float y)
{
    if (item == nullptr)
        return;

    if (item->window.border != 0) {
        x += item->window.borderSize;
        y += item->window.borderSize;
    }

    item->window.rect.x = x + item->window.rectClient.x;
    item->window.rect.y = y + item->window.rectClient.y;
    item->window.rect.w = item->window.rectClient.w;
    item->window.rect.h = item->window.rectClient.h;

    // force the text rects to recompute
    item->textRect.w = 0;
    item->textRect.h = 0;

    if (item->type == ITEM_TYPE_TEXTSCROLL) {
        textScrollDef_t* scrollPtr = item->typeData.textscroll;
        if (scrollPtr) {
            scrollPtr->startPos = 0;
            scrollPtr->endPos = 0;
        }

        Item_TextScroll_BuildLines(item);
    }
}

// FIXME: consolidate this with nearby stuff
void Item_UpdatePosition(itemDef_t* item)
{
    float x, y;
    menuDef_t* menu;

    if (item == nullptr || item->parent == nullptr)
        return;

    menu = (menuDef_t*)item->parent;

    x = menu->window.rect.x;
    y = menu->window.rect.y;

    if (menu->window.border != 0) {
        x += menu->window.borderSize;
        y += menu->window.borderSize;
    }

    Item_SetScreenCoords(item, x, y);
}

// menus
void Menu_UpdatePosition(menuDef_t* menu)
{
    int i;
    float x, y;

    if (menu == nullptr) {
        return;
    }

    x = menu->window.rect.x;
    y = menu->window.rect.y;
    if (menu->window.border != 0) {
        x += menu->window.borderSize;
        y += menu->window.borderSize;
    }

    for (i = 0; i < menu->itemCount; i++) {
        Item_SetScreenCoords(menu->items[i], x, y);
    }
}

void Menu_PostParse(menuDef_t* menu)
{
    if (menu == nullptr)
        return;

    if (menu->fullScreen) {
        menu->window.rect.x = 0;
        menu->window.rect.y = 0;
        menu->window.rect.w = 640;
        menu->window.rect.h = 480;
    }
    Menu_UpdatePosition(menu);
}

itemDef_t* Menu_ClearFocus(menuDef_t* menu)
{
    int i;
    itemDef_t* ret = nullptr;

    if (menu == nullptr)
        return nullptr;

    for (i = 0; i < menu->itemCount; i++) {
        if (Any(menu->items[i]->window.flags & windowFlags_t::WINDOW_HASFOCUS))
            ret = menu->items[i];

        menu->items[i]->window.flags &= ~windowFlags_t::WINDOW_HASFOCUS;
        if (menu->items[i]->leaveFocus)
            Item_RunScript(menu->items[i], menu->items[i]->leaveFocus);
    }

    return ret;
}

bool IsVisible(windowFlags_t flags)
{
    return (Any(flags & windowFlags_t::WINDOW_VISIBLE) && !Any(flags & windowFlags_t::WINDOW_FADINGOUT));
}

bool Rect_ContainsPoint(rectDef_t* rect, float x, float y)
{
    if (rect) {
        if (x > rect->x && x < rect->x + rect->w && y > rect->y && y < rect->y + rect->h)
            return true;
    }
    return false;
}

// a mouse's button or its wheel, which acts on the item under the pointer
static bool Key_IsPointer(fakeAscii_t key)
{
    switch (key) {
    case fakeAscii_t::A_MOUSE1:
    case fakeAscii_t::A_MOUSE2:
    case fakeAscii_t::A_MOUSE3:
    case fakeAscii_t::A_MOUSE4:
    case fakeAscii_t::A_MOUSE5:
    case fakeAscii_t::A_MWHEELUP:
    case fakeAscii_t::A_MWHEELDOWN:
        return true;
    default:
        return false;
    }
}

// whether the item that has the focus takes a key: the keyboard's wherever the pointer is, the mouse's only under it
static bool Item_TakesKey(itemDef_t* item, fakeAscii_t key)
{
    return Any(item->window.flags & windowFlags_t::WINDOW_HASFOCUS) &&
           (!Key_IsPointer(key) || Rect_ContainsPoint(&item->window.rect, DC->cursorx, DC->cursory));
}

int Menu_ItemsMatchingGroup(menuDef_t* menu, const char* name)
{
    int i;
    int count = 0;

    for (i = 0; i < menu->itemCount; i++) {
        if (!VALIDSTRING(menu->items[i]->window.name) && !VALIDSTRING(menu->items[i]->window.group)) {
            Q_PrintlnWarning("item has neither name or group");
            continue;
        }

        if (!Q_stricmp(menu->items[i]->window.name, name) || (VALIDSTRING(menu->items[i]->window.group) && !Q_stricmp(menu->items[i]->window.group, name)))
            count++;
    }

    return count;
}

itemDef_t* Menu_GetMatchingItemByNumber(menuDef_t* menu, int index, const char* name)
{
    int i;
    int count = 0;
    for (i = 0; i < menu->itemCount; i++) {
        if (Q_stricmp(menu->items[i]->window.name, name) == 0 || (menu->items[i]->window.group && Q_stricmp(menu->items[i]->window.group, name) == 0)) {
            if (count == index) {
                return menu->items[i];
            }
            count++;
        }
    }
    return nullptr;
}

bool Script_SetColor(itemDef_t* item, const char** args)
{
    const char* name;
    int i;
    float f;
    vec4_t* out;

    // expecting type of color to set and 4 args for the color
    if (String_Parse(args, &name)) {
        out = nullptr;
        if (Q_stricmp(name, "backcolor") == 0) {
            out = &item->window.backColor;
            item->window.flags |= windowFlags_t::WINDOW_BACKCOLORSET;
        }
        else if (Q_stricmp(name, "forecolor") == 0) {
            out = &item->window.foreColor;
            item->window.flags |= windowFlags_t::WINDOW_FORECOLORSET;
        }
        else if (Q_stricmp(name, "bordercolor") == 0) {
            out = &item->window.borderColor;
        }

        if (out) {
            for (i = 0; i < 4; i++) {
                if (!Float_Parse(args, &f)) {
                    return true;
                }
                (*out)[i] = f;
            }
        }
    }

    return true;
}

bool Script_SetAsset(itemDef_t* item, const char** args)
{
    const char* name;
    // expecting name to set asset to
    if (String_Parse(args, &name)) {
        // check for a model
        if (item->type == ITEM_TYPE_MODEL) {
        }
    }
    return true;
}

bool Script_SetBackground(itemDef_t* item, const char** args)
{
    const char* name;
    // expecting name to set asset to
    if (String_Parse(args, &name)) {
        item->window.background = DC->registerShaderNoMip(name);
    }
    return true;
}

bool Script_SetItemRectCvar(itemDef_t* item, const char** args)
{
    const char* itemName;
    const char* cvarName;
    char cvarBuf[1024];
    const char* holdVal;
    const char* holdBuf;
    itemDef_t* item2 = nullptr;
    menuDef_t* menu;

    // expecting item group and cvar to get value from
    if (String_Parse(args, &itemName) && String_Parse(args, &cvarName)) {
        item2 = Menu_FindItemByName((menuDef_t*)item->parent, itemName);

        if (item2) {
            // get cvar data
            DC->getCVarString(cvarName, cvarBuf, sizeof(cvarBuf));

            holdBuf = cvarBuf;
            if (String_Parse(&holdBuf, &holdVal)) {
                menu = (menuDef_t*)item->parent;

                item2->window.rectClient.x = Q_atof(holdVal) + menu->window.rect.x;
                if (String_Parse(&holdBuf, &holdVal)) {
                    item2->window.rectClient.y = Q_atof(holdVal) + menu->window.rect.y;
                    if (String_Parse(&holdBuf, &holdVal)) {
                        item2->window.rectClient.w = Q_atof(holdVal);
                        if (String_Parse(&holdBuf, &holdVal)) {
                            item2->window.rectClient.h = Q_atof(holdVal);

                            item2->window.rect.x = item2->window.rectClient.x;
                            item2->window.rect.y = item2->window.rectClient.y;
                            item2->window.rect.w = item2->window.rectClient.w;
                            item2->window.rect.h = item2->window.rectClient.h;

                            return true;
                        }
                    }
                }
            }
        }
    }

    // Default values in case things screw up
    if (item2) {
        item2->window.rectClient.x = 0;
        item2->window.rectClient.y = 0;
        item2->window.rectClient.w = 0;
        item2->window.rectClient.h = 0;
    }

    //	Q_PrintlnWarning("SetItemRectCvar: problems. Set cvar to 0's");

    return true;
}

bool Script_SetItemBackground(itemDef_t* item, const char** args)
{
    const char* itemName;
    const char* name;

    // expecting name of shader
    if (String_Parse(args, &itemName) && String_Parse(args, &name)) {
        Menu_SetItemBackground((menuDef_t*)item->parent, itemName, name);
    }
    return true;
}

bool Script_SetItemText(itemDef_t* item, const char** args)
{
    const char* itemName;
    const char* text;

    // expecting text
    if (String_Parse(args, &itemName) && String_Parse(args, &text)) {
        Menu_SetItemText((menuDef_t*)item->parent, itemName, text);
    }
    return true;
}

itemDef_t* Menu_FindItemByName(menuDef_t* menu, const char* p)
{
    int i;
    if (menu == nullptr || p == nullptr) {
        return nullptr;
    }

    for (i = 0; i < menu->itemCount; i++) {
        if (Q_stricmp(p, menu->items[i]->window.name) == 0) {
            return menu->items[i];
        }
    }

    return nullptr;
}

bool Script_SetTeamColor(itemDef_t* item, const char** args)
{
    if (DC->getTeamColor) {
        int i;
        vec4_t color;
        DC->getTeamColor(&color);
        for (i = 0; i < 4; i++) {
            item->window.backColor[i] = color[i];
        }
    }
    return true;
}

bool Script_SetItemColor(itemDef_t* item, const char** args)
{
    const char* itemname;
    const char* name;
    vec4_t color;
    int i;
    vec4_t* out;

    // expecting type of color to set and 4 args for the color
    if (String_Parse(args, &itemname) && String_Parse(args, &name)) {
        itemDef_t* item2;
        int j, count;
        char buff[1024];

        // Is is specifying a cvar to get the item name from?
        if (itemname[0] == '*') {
            itemname += 1;
            DC->getCVarString(itemname, buff, sizeof(buff));
            itemname = buff;
        }

        count = Menu_ItemsMatchingGroup((menuDef_t*)item->parent, itemname);

        if (!Color_Parse(args, &color)) {
            return true;
        }

        for (j = 0; j < count; j++) {
            item2 = Menu_GetMatchingItemByNumber((menuDef_t*)item->parent, j, itemname);
            if (item2 != nullptr) {
                out = nullptr;
                if (Q_stricmp(name, "backcolor") == 0) {
                    out = &item2->window.backColor;
                }
                else if (Q_stricmp(name, "forecolor") == 0) {
                    out = &item2->window.foreColor;
                    item2->window.flags |= windowFlags_t::WINDOW_FORECOLORSET;
                }
                else if (Q_stricmp(name, "bordercolor") == 0) {
                    out = &item2->window.borderColor;
                }

                if (out) {
                    for (i = 0; i < 4; i++) {
                        (*out)[i] = color[i];
                    }
                }
            }
        }
    }

    return true;
}

bool Script_SetItemColorCvar(itemDef_t* item, const char** args)
{
    const char* itemname;
    char *colorCvarName, *holdVal;
    const char* holdBuf;
    char cvarBuf[1024];
    const char* name;
    vec4_t color = {0.0f};
    int i;
    vec4_t* out;

    // expecting type of color to set and 4 args for the color
    if (String_Parse(args, &itemname) && String_Parse(args, &name)) {
        itemDef_t* item2;
        int j, count;
        char buff[1024];

        // Is is specifying a cvar to get the item name from?
        if (itemname[0] == '*') {
            itemname += 1;
            DC->getCVarString(itemname, buff, sizeof(buff));
            itemname = buff;
        }

        count = Menu_ItemsMatchingGroup((menuDef_t*)item->parent, itemname);

        // Get the cvar with the color
        if (!String_Parse(args, (const char**)&colorCvarName)) {
            return true;
        }
        else {
            DC->getCVarString(colorCvarName, cvarBuf, sizeof(cvarBuf));

            holdBuf = cvarBuf;
            if (String_Parse(&holdBuf, (const char**)&holdVal)) {
                color[0] = Q_atof(holdVal);
                if (String_Parse(&holdBuf, (const char**)&holdVal)) {
                    color[1] = Q_atof(holdVal);
                    if (String_Parse(&holdBuf, (const char**)&holdVal)) {
                        color[2] = Q_atof(holdVal);
                        if (String_Parse(&holdBuf, (const char**)&holdVal)) {
                            color[3] = Q_atof(holdVal);
                        }
                    }
                }
            }
        }

        for (j = 0; j < count; j++) {
            item2 = Menu_GetMatchingItemByNumber((menuDef_t*)item->parent, j, itemname);
            if (item2 != nullptr) {
                out = nullptr;
                if (Q_stricmp(name, "backcolor") == 0) {
                    out = &item2->window.backColor;
                }
                else if (Q_stricmp(name, "forecolor") == 0) {
                    out = &item2->window.foreColor;
                    item2->window.flags |= windowFlags_t::WINDOW_FORECOLORSET;
                }
                else if (Q_stricmp(name, "bordercolor") == 0) {
                    out = &item2->window.borderColor;
                }

                if (out) {
                    for (i = 0; i < 4; i++) {
                        (*out)[i] = color[i];
                    }
                }
            }
        }
    }

    return true;
}

bool Script_SetItemRect(itemDef_t* item, const char** args)
{
    const char* itemname;
    rectDef_t* out;
    rectDef_t rect;
    menuDef_t* menu;

    // expecting type of color to set and 4 args for the color
    if (String_Parse(args, &itemname)) {
        itemDef_t* item2;
        int j;
        int count = Menu_ItemsMatchingGroup((menuDef_t*)item->parent, itemname);

        if (!Rect_Parse(args, &rect)) {
            return true;
        }

        menu = (menuDef_t*)item->parent;
        // the rectangle in the menu's place or the screen's, as the game's menus are written
        const float x = ITEMRECT_IN_MENU ? menu->window.rect.x : 0.0f;
        const float y = ITEMRECT_IN_MENU ? menu->window.rect.y : 0.0f;

        for (j = 0; j < count; j++) {
            item2 = Menu_GetMatchingItemByNumber(menu, j, itemname);
            if (item2 != nullptr) {
                out = &item2->window.rect;

                if (out) {
                    item2->window.rect.x = rect.x + x;
                    item2->window.rect.y = rect.y + y;
                    item2->window.rect.w = rect.w;
                    item2->window.rect.h = rect.h;
                }
            }
        }
    }
    return true;
}

void Menu_ShowGroup(menuDef_t* menu, const char* groupName, bool showFlag)
{
    itemDef_t* item;
    int count, j;

    count = Menu_ItemsMatchingGroup(menu, groupName);
    for (j = 0; j < count; j++) {
        item = Menu_GetMatchingItemByNumber(menu, j, groupName);
        if (item != nullptr) {
            if (showFlag) {
                item->window.flags |= windowFlags_t::WINDOW_VISIBLE;
            }
            else {
                item->window.flags &= ~(windowFlags_t::WINDOW_VISIBLE | windowFlags_t::WINDOW_HASFOCUS);
            }
        }
    }
}

// while Enter runs an item's action: the items of the menu its script shows, visible before or not; null otherwise
static std::array<bool, MAX_MENUITEMS>* s_shownByAction = nullptr;

void Menu_ShowItemByName(menuDef_t* menu, const char* p, bool bShow)
{
    itemDef_t* item;
    int i;
    int count;

    count = Menu_ItemsMatchingGroup(menu, p);

    if (!count) {
        Q_DPrintln("Menu_ShowItemByName - unable to locate any items named: \"{}\"", p);
    }

    for (i = 0; i < count; i++) {
        item = Menu_GetMatchingItemByNumber(menu, i, p);
        if (item != nullptr) {
            if (bShow) {
                item->window.flags |= windowFlags_t::WINDOW_VISIBLE;
                if (s_shownByAction) {
                    for (int shown = 0; shown < menu->itemCount; shown++) {
                        if (menu->items[shown] == item) {
                            (*s_shownByAction)[shown] = true;
                        }
                    }
                }
            }
            else {
                item->window.flags &= ~(windowFlags_t::WINDOW_VISIBLE | windowFlags_t::WINDOW_HASFOCUS);
                // stop cinematics playing in the window
                if (item->window.cinematic >= 0) {
                    DC->stopCinematic(item->window.cinematic);
                    item->window.cinematic = -1;
                }
            }
        }
    }
}

void Menu_FadeItemByName(menuDef_t* menu, const char* p, bool fadeOut)
{
    itemDef_t* item;
    int i;
    int count = Menu_ItemsMatchingGroup(menu, p);
    for (i = 0; i < count; i++) {
        item = Menu_GetMatchingItemByNumber(menu, i, p);
        if (item != nullptr) {
            if (fadeOut) {
                item->window.flags |= (windowFlags_t::WINDOW_FADINGOUT | windowFlags_t::WINDOW_VISIBLE);
                item->window.flags &= ~windowFlags_t::WINDOW_FADINGIN;
            }
            else {
                item->window.flags |= (windowFlags_t::WINDOW_VISIBLE | windowFlags_t::WINDOW_FADINGIN);
                item->window.flags &= ~windowFlags_t::WINDOW_FADINGOUT;
            }
        }
    }
}

menuDef_t* Menus_FindByName(const char* p)
{
    int i;
    for (i = 0; i < menuCount; i++) {
        if (Q_stricmp(Menus[i].window.name, p) == 0) {
            return &Menus[i];
        }
    }
    return nullptr;
}

void Menus_OpenByName(const char* p)
{
    Menus_ActivateByName(p);
}

void Menu_PlaySound(sfxHandle_t sfx, sound::Slot slot, float volume)
{
    sound::Request request;
    request.sound = sfx;
    request.soundClass = sound::SoundClass::Interface;
    request.place = sound::Place::Listener;
    request.slot = slot;
    request.volume = volume;
    DC->sound->Play(request);
}

static void Menu_RunCloseScript(menuDef_t* menu)
{
    if (menu && Any(menu->window.flags & windowFlags_t::WINDOW_VISIBLE) && menu->onClose) {
        itemDef_t item;
        item.parent = menu;
        Item_RunScript(&item, menu->onClose);
    }
}

void Menus_CloseByName(const char* p)
{
    menuDef_t* menu = Menus_FindByName(p);

    // If the menu wasnt found just exit
    if (menu == nullptr) {
        return;
    }

    // Run the close script for the menu
    Menu_RunCloseScript(menu);

    // If this window had the focus then take it away
    if (Any(menu->window.flags & windowFlags_t::WINDOW_HASFOCUS)) {
        // If there is something still in the open menu list then
        // set it to have focus now
        if (openMenuCount) {
            // Subtract one from the open menu count to prepare to
            // remove the top menu from the list
            openMenuCount -= 1;

            // Set the top menu to have focus now
            menuStack[openMenuCount]->window.flags |= windowFlags_t::WINDOW_HASFOCUS;

            // Remove the top menu from the list
            menuStack[openMenuCount] = nullptr;
        }
    }

    // Window is now invisible and doenst have focus
    menu->window.flags &= ~(windowFlags_t::WINDOW_VISIBLE | windowFlags_t::WINDOW_HASFOCUS);
}

int FPMessageTime = 0;

void Menus_CloseAll()
{
    int i;

    g_waitingForKey = false;
    DC->setCVar("com_waitingForKey", "0");

    for (i = 0; i < menuCount; i++) {
        Menu_RunCloseScript(&Menus[i]);
        Menus[i].window.flags &= ~(windowFlags_t::WINDOW_HASFOCUS | windowFlags_t::WINDOW_VISIBLE);
    }

    // Clear the menu stack
    openMenuCount = 0;

    FPMessageTime = 0;
}

bool Script_Show(itemDef_t* item, const char** args)
{
    const char* name;
    if (String_Parse(args, &name)) {
        Menu_ShowItemByName((menuDef_t*)item->parent, name, true);
    }
    return true;
}

bool Script_Hide(itemDef_t* item, const char** args)
{
    const char* name;
    if (String_Parse(args, &name)) {
        Menu_ShowItemByName((menuDef_t*)item->parent, name, false);
    }
    return true;
}

bool Script_FadeIn(itemDef_t* item, const char** args)
{
    const char* name;
    if (String_Parse(args, &name)) {
        Menu_FadeItemByName((menuDef_t*)item->parent, name, false);
    }

    return true;
}

bool Script_FadeOut(itemDef_t* item, const char** args)
{
    const char* name;
    if (String_Parse(args, &name)) {
        Menu_FadeItemByName((menuDef_t*)item->parent, name, true);
    }
    return true;
}

bool Script_Open(itemDef_t* item, const char** args)
{
    const char* name;
    if (String_Parse(args, &name)) {
        Menus_OpenByName(name);
    }
    return true;
}

bool Script_Close(itemDef_t* item, const char** args)
{
    const char* name;
    if (String_Parse(args, &name)) {
        if (Q_stricmp(name, "all") == 0) {
            Menus_CloseAll();
        }
        else {
            Menus_CloseByName(name);
        }
    }
    return true;
}

void Menu_TransitionItemByName(menuDef_t* menu, const char* p, const rectDef_t* rectFrom, const rectDef_t* rectTo, int time, float amt)
{
    itemDef_t* item;
    int i;
    int count = Menu_ItemsMatchingGroup(menu, p);
    for (i = 0; i < count; i++) {
        item = Menu_GetMatchingItemByNumber(menu, i, p);
        if (item != nullptr) {
            if (!rectFrom) {
                rectFrom = &item->window.rect; // if there are more than one of these with the same name, they'll all use the FIRST one's FROM.
            }
            item->window.flags |= (windowFlags_t::WINDOW_INTRANSITION | windowFlags_t::WINDOW_VISIBLE);
            item->window.offsetTime = time;
            memcpy(&item->window.rectClient, rectFrom, sizeof(rectDef_t));
            memcpy(&item->window.rectEffects, rectTo, sizeof(rectDef_t));
            item->window.rectEffects2.x = Q_fabsf(rectTo->x - rectFrom->x) / amt;
            item->window.rectEffects2.y = Q_fabsf(rectTo->y - rectFrom->y) / amt;
            item->window.rectEffects2.w = Q_fabsf(rectTo->w - rectFrom->w) / amt;
            item->window.rectEffects2.h = Q_fabsf(rectTo->h - rectFrom->h) / amt;
            Item_UpdatePosition(item);
        }
    }
}

/*
=================
Menu_Transition3ItemByName
=================
*/
// JLF
#define _TRANS3
#ifdef _TRANS3
void Menu_Transition3ItemByName(menuDef_t* menu, const char* p, const float minx, const float miny, const float minz, const float maxx, const float maxy,
                                const float maxz, const float fovtx, const float fovty, const int time, const float amt)
{
    itemDef_t* item;
    int i;
    int count = Menu_ItemsMatchingGroup(menu, p);
    modelDef_t* modelptr;
    for (i = 0; i < count; i++) {
        item = Menu_GetMatchingItemByNumber(menu, i, p);
        if (item != nullptr) {
            if (item->type == ITEM_TYPE_MODEL) {
                modelptr = item->typeData.model;

                item->window.flags |= (windowFlags_t::WINDOW_INTRANSITIONMODEL | windowFlags_t::WINDOW_VISIBLE);
                item->window.offsetTime = time;
                modelptr->fov_x2 = fovtx;
                modelptr->fov_y2 = fovty;
                VectorSet(modelptr->g2maxs2, maxx, maxy, maxz);
                VectorSet(modelptr->g2mins2, minx, miny, minz);

                //				//modelptr->g2maxs2.x= maxx;
                //				modelptr->g2maxs2.y= maxy;
                //				modelptr->g2maxs2.z= maxz;
                //				modelptr->g2mins2.x= minx;
                //				modelptr->g2mins2.y= miny;
                //				modelptr->g2mins2.z= minz;

                //				VectorSet(modelptr->g2maxs2, maxx, maxy, maxz);

                modelptr->g2maxsEffect[0] = Q_fabsf(modelptr->g2maxs2[0] - modelptr->g2maxs[0]) / amt;
                modelptr->g2maxsEffect[1] = Q_fabsf(modelptr->g2maxs2[1] - modelptr->g2maxs[1]) / amt;
                modelptr->g2maxsEffect[2] = Q_fabsf(modelptr->g2maxs2[2] - modelptr->g2maxs[2]) / amt;

                modelptr->g2minsEffect[0] = Q_fabsf(modelptr->g2mins2[0] - modelptr->g2mins[0]) / amt;
                modelptr->g2minsEffect[1] = Q_fabsf(modelptr->g2mins2[1] - modelptr->g2mins[1]) / amt;
                modelptr->g2minsEffect[2] = Q_fabsf(modelptr->g2mins2[2] - modelptr->g2mins[2]) / amt;

                modelptr->fov_Effectx = Q_fabsf(modelptr->fov_x2 - modelptr->fov_x) / amt;
                modelptr->fov_Effecty = Q_fabsf(modelptr->fov_y2 - modelptr->fov_y) / amt;
            }
        }
    }
}

#endif

constexpr int MAX_DEFERRED_SCRIPT = 2048;

char ui_deferredScript[MAX_DEFERRED_SCRIPT];
itemDef_t* ui_deferredScriptItem = nullptr;

/*
=================
Script_Defer

Defers the rest of the script based on the defer condition.  The deferred
portion of the script can later be run with the "rundeferred"
=================
*/
bool Script_Defer(itemDef_t* item, const char** args)
{
    // Should the script be deferred?
    if (DC->deferScript(args)) {
        // Need the item the script was being run on
        ui_deferredScriptItem = item;

        // Save the rest of the script
        Q_strncpyz(ui_deferredScript, *args, MAX_DEFERRED_SCRIPT);

        // No more running
        return false;
    }

    // Keep running the script, its ok
    return true;
}

/*
=================
Script_RunDeferred

Runs the last deferred script, there can only be one script deferred at a
time so be careful of recursion
=================
*/
bool Script_RunDeferred(itemDef_t* item, const char** args)
{
    // Make sure there is something to run.
    if (!ui_deferredScript[0] || !ui_deferredScriptItem) {
        return true;
    }

    // Run the deferred script now
    Item_RunScript(ui_deferredScriptItem, ui_deferredScript);

    return true;
}

bool Script_Transition(itemDef_t* item, const char** args)
{
    const char* name;
    rectDef_t rectFrom, rectTo;
    int time;
    float amt;

    if (String_Parse(args, &name)) {
        if (Rect_Parse(args, &rectFrom) && Rect_Parse(args, &rectTo) && Int_Parse(args, &time) && Float_Parse(args, &amt)) {
            Menu_TransitionItemByName((menuDef_t*)item->parent, name, &rectFrom, &rectTo, time, amt);
        }
        else {
            Q_PrintlnWarning("Script_Transition: error parsing '{}'", name);
        }
    }
    return true;
}

void Menu_OrbitItemByName(menuDef_t* menu, const char* p, float x, float y, float cx, float cy, int time)
{
    itemDef_t* item;
    int i;
    int count = Menu_ItemsMatchingGroup(menu, p);
    for (i = 0; i < count; i++) {
        item = Menu_GetMatchingItemByNumber(menu, i, p);
        if (item != nullptr) {
            item->window.flags |= (windowFlags_t::WINDOW_ORBITING | windowFlags_t::WINDOW_VISIBLE);
            item->window.offsetTime = time;
            item->window.rectEffects.x = cx;
            item->window.rectEffects.y = cy;
            item->window.rectClient.x = x;
            item->window.rectClient.y = y;
            Item_UpdatePosition(item);
        }
    }
}

void Menu_ItemDisable(menuDef_t* menu, const char* name, bool disableFlag)
{
    int j, count;
    itemDef_t* itemFound;

    count = Menu_ItemsMatchingGroup(menu, name);
    // Loop through all items that have this name
    for (j = 0; j < count; j++) {
        itemFound = Menu_GetMatchingItemByNumber(menu, j, name);
        if (itemFound != nullptr) {
            itemFound->disabled = disableFlag;
            // Just in case it had focus
            itemFound->window.flags &= ~windowFlags_t::WINDOW_MOUSEOVER;
        }
    }
}

// Set item disable flags
bool Script_Disable(itemDef_t* item, const char** args)
{
    char* name;
    int value;
    menuDef_t* menu;

    if (String_Parse(args, (const char**)&name)) {
        char buff[1024];

        // Is is specifying a cvar to get the item name from?
        if (name[0] == '*') {
            name += 1;
            DC->getCVarString(name, buff, sizeof(buff));
            name = buff;
        }

        if (Int_Parse(args, &value)) {
            menu = Menu_GetFocused();
            Menu_ItemDisable(menu, name, value);
        }
    }

    return true;
}

// Scale the given item instantly.
bool Script_Scale(itemDef_t* item, const char** args)
{
    const char* name;
    float scale;
    int j, count;
    itemDef_t* itemFound;
    rectDef_t rectTo;

    if (String_Parse(args, &name)) {
        char buff[1024];

        // Is is specifying a cvar to get the item name from?
        if (name[0] == '*') {
            name += 1;
            DC->getCVarString(name, buff, sizeof(buff));
            name = buff;
        }

        count = Menu_ItemsMatchingGroup((menuDef_t*)item->parent, name);

        if (Float_Parse(args, &scale)) {
            for (j = 0; j < count; j++) {
                itemFound = Menu_GetMatchingItemByNumber((menuDef_t*)item->parent, j, name);
                if (itemFound != nullptr) {
                    rectTo.h = itemFound->window.rect.h * scale;
                    rectTo.w = itemFound->window.rect.w * scale;

                    rectTo.x = itemFound->window.rect.x + ((itemFound->window.rect.h - rectTo.h) / 2);
                    rectTo.y = itemFound->window.rect.y + ((itemFound->window.rect.w - rectTo.w) / 2);

                    Menu_TransitionItemByName((menuDef_t*)item->parent, name, nullptr, &rectTo, 1, 1);
                }
            }
        }
    }

    return true;
}

bool Script_Orbit(itemDef_t* item, const char** args)
{
    const char* name;
    float cx, cy, x, y;
    int time;

    if (String_Parse(args, &name)) {
        if (Float_Parse(args, &x) && Float_Parse(args, &y) && Float_Parse(args, &cx) && Float_Parse(args, &cy) && Int_Parse(args, &time)) {
            Menu_OrbitItemByName((menuDef_t*)item->parent, name, x, y, cx, cy, time);
        }
    }

    return true;
}

bool Script_SetFocus(itemDef_t* item, const char** args)
{
    const char* name;
    itemDef_t* focusItem;

    if (String_Parse(args, &name)) {
        focusItem = Menu_FindItemByName((menuDef_t*)item->parent, name);
        if (focusItem && !Any(focusItem->window.flags & windowFlags_t::WINDOW_DECORATION) && !Any(focusItem->window.flags & windowFlags_t::WINDOW_HASFOCUS)) {
            Menu_ClearFocus((menuDef_t*)item->parent);
            focusItem->window.flags |= windowFlags_t::WINDOW_HASFOCUS;

            if (focusItem->onFocus) {
                Item_RunScript(focusItem, focusItem->onFocus);
            }
            if (DC->Assets.itemFocusSound) {
                Menu_PlaySound(DC->Assets.itemFocusSound);
            }
        }
    }

    return true;
}

bool Script_SetPlayerModel(itemDef_t* item, const char** args)
{
    const char* name;
    if (String_Parse(args, &name)) {
        DC->setCVar("model", name);
    }

    return true;
}

/*
=================
ParseRect
=================
*/
bool ParseRect(const char** p, rectDef_t* r)
{
    if (!COM_ParseFloat(p, &r->x)) {
        if (!COM_ParseFloat(p, &r->y)) {
            if (!COM_ParseFloat(p, &r->w)) {
                if (!COM_ParseFloat(p, &r->h)) {
                    return true;
                }
            }
        }
    }
    return false;
}

/*
=================
Script_Transition2
uses current origin instead of specifing a starting origin

transition2		lfvscr		25 0 202 264  20 25
=================
*/
bool Script_Transition2(itemDef_t* item, const char** args)
{
    const char* name;
    rectDef_t rectTo;
    int time;
    float amt;

    if (String_Parse(args, &name)) {
        if (ParseRect(args, &rectTo) && Int_Parse(args, &time) && !COM_ParseFloat(args, &amt)) {
            Menu_TransitionItemByName((menuDef_t*)item->parent, name, nullptr, &rectTo, time, amt);
        }
        else {
            Q_PrintlnWarning("Script_Transition2: error parsing '{}'", name);
        }
    }

    return true;
}

#ifdef _TRANS3
/*
JLF
=================
Script_Transition3

used exclusively with model views
uses current origin instead of specifing a starting origin


transition3		lfvscr		(min extent) (max extent) (fovx,y)  20 25
=================
*/
bool Script_Transition3(itemDef_t* item, const char** args)
{
    const char *name = nullptr, *value = nullptr;
    float minx, miny, minz, maxx, maxy, maxz, fovtx, fovty;
    int time;
    float amt;

    if (String_Parse(args, &name)) {
        if (String_Parse(args, &value)) {
            minx = Q_atof(value);
            if (String_Parse(args, &value)) {
                miny = Q_atof(value);
                if (String_Parse(args, &value)) {
                    minz = Q_atof(value);
                    if (String_Parse(args, &value)) {
                        maxx = Q_atof(value);
                        if (String_Parse(args, &value)) {
                            maxy = Q_atof(value);
                            if (String_Parse(args, &value)) {
                                maxz = Q_atof(value);
                                if (String_Parse(args, &value)) {
                                    fovtx = Q_atof(value);
                                    if (String_Parse(args, &value)) {
                                        fovty = Q_atof(value);

                                        if (String_Parse(args, &value)) {
                                            time = atoi(value);
                                            if (String_Parse(args, &value)) {
                                                amt = Q_atof(value);
                                                // set up the variables
                                                Menu_Transition3ItemByName((menuDef_t*)item->parent, name, minx, miny, minz, maxx, maxy, maxz, fovtx, fovty,
                                                                           time, amt);

                                                return true;
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    if (name) {
        Q_PrintlnWarning("Script_Transition2: error parsing '{}'", name);
    }
    return true;
}
#endif

bool Script_SetCvar(itemDef_t* item, const char** args)
{
    const char *cvar, *val;
    if (String_Parse(args, &cvar) && String_Parse(args, &val)) {
        if (!Q_stricmp(val, "(NULL)")) {
            DC->setCVar(cvar, "");
        }
        else {
            DC->setCVar(cvar, val);
        }
    }

    return true;
}

bool Script_SetCvarToCvar(itemDef_t* item, const char** args)
{
    const char *cvar, *val;
    if (String_Parse(args, &cvar) && String_Parse(args, &val)) {
        char cvarBuf[1024];
        DC->getCVarString(val, cvarBuf, sizeof(cvarBuf));
        DC->setCVar(cvar, cvarBuf);
    }
    return true;
}

bool Script_Exec(itemDef_t* item, const char** args)
{
    const char* val;
    if (String_Parse(args, &val)) {
        DC->executeText(cbufExec_t::EXEC_APPEND, Q_Format("{} ; ", val).c_str());
    }
    return true;
}

static bool Script_Play(itemDef_t* item, const char** args)
{
    const char* val;
    if (String_Parse(args, &val)) {
        Menu_PlaySound(DC->sound->Register(val), sound::Slot::None, 0.75f);
    }
    return true;
}

bool Script_playLooped(itemDef_t* item, const char** args)
{
    const char* val;
    if (String_Parse(args, &val)) {
        DC->sound->StopMusic();
        DC->sound->StartMusic(val, val);
    }
    return true;
}

// a command of the menus' scripts: its name, and its handler, false when the script stops there
typedef struct commandDef_s {
    const char* name;
    bool (*handler)(itemDef_t* item, const char** args);
} commandDef_t;

void Menu_PlayVoice(sfxHandle_t sfx)
{
    sound::Request request;
    request.sound = sfx;
    request.soundClass = sound::SoundClass::Voice;
    request.entity = 0;
    request.slot = sound::Slot::Voice;
    DC->sound->Play(request);
}

void Menus_ShowItems(const char* menuName)
{
    menuDef_t* menu;
    int i;

    menu = Menus_FindByName(menuName); // Get menu

    if (!menu) {
        Q_PrintlnWarning("No menu was found. Could not show items.");
        return;
    }

    menu->window.flags |= (windowFlags_t::WINDOW_HASFOCUS | windowFlags_t::WINDOW_VISIBLE);

    for (i = 0; i < menu->itemCount; i++) {
        menu->items[i]->cvarFlags = itemCvarFlags_t::CVAR_SHOW;
    }
}

void Item_ActivateByName(const char* menuName, const char* itemName)
{
    itemDef_t* item;
    menuDef_t* menu;

    menu = Menus_FindByName(menuName);

    item = (itemDef_s*)Menu_FindItemByName((menuDef_t*)menu, itemName);

    if (item != nullptr) {
        item->window.flags &= ~windowFlags_t::WINDOW_INACTIVE;
    }
}

bool Script_ShowMenu(itemDef_t* item, const char** args)
{
    const char* name;
    if (String_Parse(args, &name)) {
        Menus_ShowItems(name);
    }

    return true;
}

bool Script_OpenGoToMenu(itemDef_t* item, const char** args)
{
    UI_OpenGoToMenu();
    return true;
}

bool Script_Activate(itemDef_t* item, const char** args)
{
    const char *name, *menu;

    if (String_Parse(args, &menu)) {
        if (String_Parse(args, &name)) {
            Item_ActivateByName(menu, name);
        }
    }

    return true;
}

bool Script_SetItemFlag(itemDef_t* item, const char** args)
{
    const char *itemName, *number;

    if (String_Parse(args, &itemName)) {
        item = (itemDef_s*)Menu_FindItemByName((menuDef_t*)item->parent, itemName);

        if (String_Parse(args, &number)) {
            windowFlags_t amount = static_cast<windowFlags_t>(atoi(number)); // a menu script's number
            item->window.flags |= amount;
        }
    }

    return true;
}

bool Script_Delay(itemDef_t* item, const char** args)
{
    int time;

    if (Int_Parse(args, &time)) {
        item->window.flags |= windowFlags_t::WINDOW_SCRIPTWAITING;
        item->window.delayTime = DC->realTime + time; // Flag to set delay time on next paint
        item->window.delayedScript = (char*)*args;    // Copy current location, we'll resume executing here later
    }
    else {
        Q_PrintlnWarning("Script_Delay: error parsing");
    }

    // Stop running
    return false;
}

bool Script_IncrementFeeder(itemDef_t* item, const char** args)
{

    int feedercount = DC->feederCount(item->special);
    int value = UI_FeederIndex(item);
    value++;
    if (value >= feedercount)
        value = 0;
    DC->feederSelection(item->special, value, item);
    return true;
}

bool Script_DecrementFeeder(itemDef_t* item, const char** args)
{

    int feedercount = DC->feederCount(item->special);
    int value = UI_FeederIndex(item);
    value--;
    if (value < 0)
        value = feedercount - 1;
    DC->feederSelection(item->special, value, item);
    return true;
}

static bool Script_PlayVoice(itemDef_t* item, const char** args)
{
    const char* val;
    if (String_Parse(args, &val)) {
        Menu_PlayVoice(DC->sound->Register(val));
    }

    return true;
}

static bool Script_StopVoice(itemDef_t* item, const char** args)
{
    Menu_PlayVoice(DC->Assets.nullSound);

    return true;
}

commandDef_t commandList[] = {
    {"activate", &Script_Activate},                   // menu
    {"close", &Script_Close},                         // menu
    {"decrementfeeder", &Script_DecrementFeeder},     // item
    {"defer", &Script_Defer},                         // menu
    {"delay", &Script_Delay},                         // works on this (script)
    {"disable", &Script_Disable},                     // group/name
    {"exec", &Script_Exec},                           // group/name
    {"fadein", &Script_FadeIn},                       // group/name
    {"fadeout", &Script_FadeOut},                     // group/name
    {"hide", &Script_Hide},                           // group/name
    {"incrementfeeder", &Script_IncrementFeeder},     // item
    {"open", &Script_Open},                           // menu
    {"openGoToMenu", &Script_OpenGoToMenu},           // menu
    {"orbit", &Script_Orbit},                         // group/name
    {"play", &Script_Play},                           // group/name
    {"playlooped", &Script_playLooped},               // group/name
    {"playVoice", &Script_PlayVoice},                 // group/name
    {"rundeferred", &Script_RunDeferred},             //
    {"scale", &Script_Scale},                         // group/name
    {"setasset", &Script_SetAsset},                   // works on this
    {"setbackground", &Script_SetBackground},         // works on this
    {"setcolor", &Script_SetColor},                   // works on this
    {"setcvar", &Script_SetCvar},                     // group/name
    {"setcvartocvar", &Script_SetCvarToCvar},         // group/name
    {"setfocus", &Script_SetFocus},                   // name
    {"setitembackground", &Script_SetItemBackground}, // group/name
    {"setitemcolor", &Script_SetItemColor},           // group/name
    {"setitemcolorcvar", &Script_SetItemColorCvar},   // group/name
    {"setitemflag", &Script_SetItemFlag},             // name
    {"setitemrect", &Script_SetItemRect},             // group/name
    {"setitemrectcvar", &Script_SetItemRectCvar},     // group/name
    {"setitemtext", &Script_SetItemText},             // group/name
    {"setplayermodel", &Script_SetPlayerModel},       // sets model
    {"setteamcolor", &Script_SetTeamColor},           // sets this background color to team color
    {"show", &Script_Show},                           // group/name
    {"showMenu", &Script_ShowMenu},                   // menu
    {"stopVoice", &Script_StopVoice},                 // group/name
    {"transition", &Script_Transition},               // group/name
    {"transition2", &Script_Transition2},             // group/name
    {"transition3", &Script_Transition3},             // group/name
};

// Set all the items within a given menu, with the given itemName, to the given shader
void Menu_SetItemBackground(const menuDef_t* menu, const char* itemName, const char* background)
{
    itemDef_t* item;
    int j, count;

    if (!menu) // No menu???
    {
        return;
    }

    count = Menu_ItemsMatchingGroup((menuDef_t*)menu, itemName);

    for (j = 0; j < count; j++) {
        item = Menu_GetMatchingItemByNumber((menuDef_t*)menu, j, itemName);
        if (item != nullptr) {
            item->window.background = DC->registerShaderNoMip(background);
        }
    }
}

// Set all the items within a given menu, with the given itemName, to the given text
void Menu_SetItemText(const menuDef_t* menu, const char* itemName, const char* text)
{
    itemDef_t* item;
    int j, count;

    if (!menu) // No menu???
    {
        return;
    }

    count = Menu_ItemsMatchingGroup((menuDef_t*)menu, itemName);

    for (j = 0; j < count; j++) {
        item = Menu_GetMatchingItemByNumber((menuDef_t*)menu, j, itemName);

        if (item != nullptr) {
            if (text[0] == '*') {
                item->text = nullptr; // Null this out because this would take presidence over cvar text.
                item->cvar = text + 1;
                switch (item->type) {
                case ITEM_TYPE_EDITFIELD:
                case ITEM_TYPE_NUMERICFIELD:
                case ITEM_TYPE_YESNO:
                case ITEM_TYPE_BIND:
                case ITEM_TYPE_SLIDER:
                case ITEM_TYPE_TEXT: {
                    if (item->typeData.edit) {
                        item->typeData.edit->minVal = -1;
                        item->typeData.edit->maxVal = -1;
                        item->typeData.edit->defVal = -1;
                    }
                    break;
                }
                default:
                    break;
                }
            }
            else {
                item->text = text;
                if (item->type == ITEM_TYPE_TEXTSCROLL) {
                    textScrollDef_t* scrollPtr = item->typeData.textscroll;
                    if (scrollPtr) {
                        scrollPtr->startPos = 0;
                        scrollPtr->endPos = 0;
                    }
                    // a scrolled text with a cvar shows the cvar's text, kept with the menus' strings
                    if (item->cvar) {
                        char cvartext[1024];
                        DC->getCVarString(item->cvar, cvartext, sizeof(cvartext));
                        item->text = String_Alloc(cvartext);
                    }
                    Item_TextScroll_BuildLines(item);
                }
            }
        }
    }
}

int scriptCommandCount = sizeof(commandList) / sizeof(commandDef_t);

void Item_RunScript(itemDef_t* item, const char* s)
{
    const char* p;
    int i;
    bool bRan;

    UI_SetScriptItem(item);

    if (item && s && s[0]) {
        p = s;
        COM_BeginParseSession("Item_RunScript");
        while (1) {
            const char* command;
            // expect command then arguments, ; ends command, nullptr ends script
            if (!String_Parse(&p, &command)) {
                break;
            }

            if (command[0] == ';' && command[1] == '\0') {
                continue;
            }

            bRan = false;
            for (i = 0; i < scriptCommandCount; i++) {
                if (Q_stricmp(command, commandList[i].name) == 0) {
                    if (!(commandList[i].handler(item, &p))) {
                        COM_EndParseSession();
                        return;
                    }

                    bRan = true;
                    break;
                }
            }
            // not in our auto list, pass to handler
            if (!bRan) {
                // Allow any script command to fail
                if (!DC->runScript(&p)) {
                    break;
                }
            }
        }
        COM_EndParseSession();
    }
}

bool Item_EnableShowViaCvar(itemDef_t* item, itemCvarFlags_t flag)
{
    if (item && item->enableCvar && *item->enableCvar && item->cvarTest && *item->cvarTest) {
        char script[2048];
        const char* p;
        char buff[2048];
        if (Any(item->cvarFlags & itemCvarFlags_t::CVAR_SUBSTRING)) {
            const char* val;
            p = item->enableCvar;
            COM_BeginParseSession("Item_EnableShowViaCvar");
            if (!String_Parse(&p, &val)) { // strip the quotes off
                COM_EndParseSession();
                return Any(item->cvarFlags & flag) ? false : true;
            }

            COM_EndParseSession();
            Q_strncpyz(buff, val, sizeof(buff));
            DC->getCVarString(item->cvarTest, script, sizeof(script));
            p = script;
        }
        else {
            DC->getCVarString(item->cvarTest, buff, sizeof(buff));
            Q_strncpyz(script, item->enableCvar, sizeof(script));
            p = script;
        }
        COM_BeginParseSession("Item_EnableShowViaCvar");
        while (1) {
            const char* val;
            // expect value then ; or nullptr, nullptr ends list
            if (!String_Parse(&p, &val)) {
                COM_EndParseSession();
                return Any(item->cvarFlags & flag) ? false : true;
            }

            if (val[0] == ';' && val[1] == '\0') {
                continue;
            }

            // enable it if any of the values are true
            if (Any(item->cvarFlags & flag)) {
                if (Q_stricmp(buff, val) == 0) {
                    COM_EndParseSession();
                    return true;
                }
            }
            else {
                // disable it if any of the values are true
                if (Q_stricmp(buff, val) == 0) {
                    COM_EndParseSession();
                    return false;
                }
            }
        }
        COM_EndParseSession();
        return Any(item->cvarFlags & flag) ? false : true;
    }
    return true;
}

// will optionaly set focus to this item
// whether an item takes the focus: not a decoration, shown, active and enabled
static bool Item_CanTakeFocus(itemDef_t* item)
{
    if (Any(item->window.flags & (windowFlags_t::WINDOW_DECORATION | windowFlags_t::WINDOW_INACTIVE)) ||
        !Any(item->window.flags & windowFlags_t::WINDOW_VISIBLE) || item->disabled) {
        return false;
    }

    if (Any(item->cvarFlags & (itemCvarFlags_t::CVAR_ENABLE | itemCvarFlags_t::CVAR_DISABLE)) && !Item_EnableShowViaCvar(item, itemCvarFlags_t::CVAR_ENABLE)) {
        return false;
    }

    if (Any(item->cvarFlags & (itemCvarFlags_t::CVAR_SHOW | itemCvarFlags_t::CVAR_HIDE)) && !Item_EnableShowViaCvar(item, itemCvarFlags_t::CVAR_SHOW)) {
        return false;
    }

    return true;
}

// whether an item takes the focus at a place: a text only under its text
static bool Item_TakesFocus(itemDef_t* item, float x, float y)
{
    return Item_CanTakeFocus(item) && (item->type != ITEM_TYPE_TEXT || Rect_ContainsPoint(&item->textRect, x, y));
}

bool Item_SetFocus(itemDef_t* item, float x, float y)
{
    int i;
    itemDef_t* oldFocus;
    sfxHandle_t* sfx = &DC->Assets.itemFocusSound;
    bool playSound = false;
    // sanity check, non-null, not a decoration and does not already have the focus
    if (item == nullptr || Any(item->window.flags & windowFlags_t::WINDOW_DECORATION) || Any(item->window.flags & windowFlags_t::WINDOW_HASFOCUS) ||
        !Any(item->window.flags & windowFlags_t::WINDOW_VISIBLE) || Any(item->window.flags & windowFlags_t::WINDOW_INACTIVE)) {
        return false;
    }
    menuDef_t* parent = (menuDef_t*)item->parent;

    // items can be enabled and disabled
    if (item->disabled) {
        return false;
    }

    // items can be enabled and disabled based on cvars
    if (Any(item->cvarFlags & (itemCvarFlags_t::CVAR_ENABLE | itemCvarFlags_t::CVAR_DISABLE)) && !Item_EnableShowViaCvar(item, itemCvarFlags_t::CVAR_ENABLE)) {
        return false;
    }

    if (Any(item->cvarFlags & (itemCvarFlags_t::CVAR_SHOW | itemCvarFlags_t::CVAR_HIDE)) && !Item_EnableShowViaCvar(item, itemCvarFlags_t::CVAR_SHOW)) {
        return false;
    }

    oldFocus = Menu_ClearFocus((menuDef_t*)item->parent);

    if (item->type == ITEM_TYPE_TEXT) {
        rectDef_t r;
        r = item->textRect;
        // r.y -= r.h;
        // JLFMOUSE
        if (Rect_ContainsPoint(&r, x, y)) {
            item->window.flags |= windowFlags_t::WINDOW_HASFOCUS;
            if (item->focusSound) {
                sfx = &item->focusSound;
            }
            playSound = true;
        }
        else

        {
            if (oldFocus) {
                oldFocus->window.flags |= windowFlags_t::WINDOW_HASFOCUS;
                if (oldFocus->onFocus) {
                    Item_RunScript(oldFocus, oldFocus->onFocus);
                }
            }
        }
    }
    else {
        item->window.flags |= windowFlags_t::WINDOW_HASFOCUS;
        if (item->onFocus) {
            Item_RunScript(item, item->onFocus);
        }
        if (item->focusSound) {
            sfx = &item->focusSound;
        }
        playSound = true;
    }

    if (playSound && sfx) {
        Menu_PlaySound(*sfx);
    }

    for (i = 0; i < parent->itemCount; i++) {
        if (parent->items[i] == item) {
            parent->cursorItem = i;
            break;
        }
    }

    return true;
}

int Item_TextScroll_MaxScroll(itemDef_t* item)
{
    textScrollDef_t* scrollPtr = item->typeData.textscroll;

    int count = scrollPtr->iLineCount;
    int max = count - (int)(item->window.rect.h / scrollPtr->lineHeight) + 1;

    if (max < 0) {
        return 0;
    }

    return max;
}

int Item_TextScroll_ThumbPosition(itemDef_t* item)
{
    float max, pos, size;
    textScrollDef_t* scrollPtr = item->typeData.textscroll;

    max = Item_TextScroll_MaxScroll(item);
    size = item->window.rect.h - (SCROLLBAR_SIZE * 2) - 2;

    if (max > 0) {
        pos = (size - SCROLLBAR_SIZE) / (float)max;
    }
    else {
        pos = 0;
    }

    pos *= scrollPtr->startPos;

    return item->window.rect.y + 1 + SCROLLBAR_SIZE + pos;
}

float Item_TextScroll_ThumbDrawPosition(itemDef_t* item)
{
    int min, max;

    if (itemCapture == item) {
        min = item->window.rect.y + SCROLLBAR_SIZE + 1;
        max = item->window.rect.y + item->window.rect.h - 2 * SCROLLBAR_SIZE - 1;

        if (DC->cursory >= min + SCROLLBAR_SIZE / 2 && DC->cursory <= max + SCROLLBAR_SIZE / 2) {
            return DC->cursory - SCROLLBAR_SIZE / 2;
        }

        return Item_TextScroll_ThumbPosition(item);
    }

    return Item_TextScroll_ThumbPosition(item);
}

windowFlags_t Item_TextScroll_OverLB(itemDef_t* item, float x, float y)
{
    rectDef_t r;
    textScrollDef_t* scrollPtr;
    int thumbstart;

    scrollPtr = item->typeData.textscroll;

    // Scroll bar isn't drawing so ignore this input
    if (((scrollPtr->iLineCount * scrollPtr->lineHeight) <= (item->window.rect.h - 2)) && (item->type == ITEM_TYPE_TEXTSCROLL)) {
        return windowFlags_t::WINDOW_NONE;
    }

    r.x = item->window.rect.x + item->window.rect.w - SCROLLBAR_SIZE;
    r.y = item->window.rect.y;
    r.h = r.w = SCROLLBAR_SIZE;
    if (Rect_ContainsPoint(&r, x, y)) {
        return windowFlags_t::WINDOW_LB_LEFTARROW;
    }

    r.y = item->window.rect.y + item->window.rect.h - SCROLLBAR_SIZE;
    if (Rect_ContainsPoint(&r, x, y)) {
        return windowFlags_t::WINDOW_LB_RIGHTARROW;
    }

    thumbstart = Item_TextScroll_ThumbPosition(item);
    r.y = thumbstart;
    if (Rect_ContainsPoint(&r, x, y)) {
        return windowFlags_t::WINDOW_LB_THUMB;
    }

    r.y = item->window.rect.y + SCROLLBAR_SIZE;
    r.h = thumbstart - r.y;
    if (Rect_ContainsPoint(&r, x, y)) {
        return windowFlags_t::WINDOW_LB_PGUP;
    }

    r.y = thumbstart + SCROLLBAR_SIZE;
    r.h = item->window.rect.y + item->window.rect.h - SCROLLBAR_SIZE;
    if (Rect_ContainsPoint(&r, x, y)) {
        return windowFlags_t::WINDOW_LB_PGDN;
    }

    return windowFlags_t::WINDOW_NONE;
}

void Item_TextScroll_MouseEnter(itemDef_t* item, float x, float y)
{
    item->window.flags &= ~(windowFlags_t::WINDOW_LB_LEFTARROW | windowFlags_t::WINDOW_LB_RIGHTARROW | windowFlags_t::WINDOW_LB_THUMB |
                            windowFlags_t::WINDOW_LB_PGUP | windowFlags_t::WINDOW_LB_PGDN);
    item->window.flags |= Item_TextScroll_OverLB(item, x, y);
}

bool Item_TextScroll_HandleKey(itemDef_t* item, fakeAscii_t key, bool down, bool force)
{
    textScrollDef_t* scrollPtr = item->typeData.textscroll;
    int max;
    int viewmax;

    if (force || Item_TakesKey(item, key)) {
        max = Item_TextScroll_MaxScroll(item);

        viewmax = (item->window.rect.h / scrollPtr->lineHeight);
        if (key == fakeAscii_t::A_CURSOR_UP || key == fakeAscii_t::A_KP_8) {
            scrollPtr->startPos--;
            if (scrollPtr->startPos < 0) {
                scrollPtr->startPos = 0;
            }
            return true;
        }

        if (key == fakeAscii_t::A_CURSOR_DOWN || key == fakeAscii_t::A_KP_2) {
            scrollPtr->startPos++;
            if (scrollPtr->startPos > max) {
                scrollPtr->startPos = max;
            }

            return true;
        }

        if (key == fakeAscii_t::A_MWHEELUP) {
            int count = (UI_KeyIsDown(fakeAscii_t::A_CTRL) || UI_KeyIsDown(fakeAscii_t::A_CTRL2)) ? 5 : 1;
            scrollPtr->startPos -= count;
            if (scrollPtr->startPos < 0) {
                scrollPtr->startPos = 0;
                Display_MouseMove(nullptr, DC->cursorx, DC->cursory);
                return false;
            }
            Display_MouseMove(nullptr, DC->cursorx, DC->cursory);
            return true;
        }
        if (key == fakeAscii_t::A_MWHEELDOWN) {
            int count = (UI_KeyIsDown(fakeAscii_t::A_CTRL) || UI_KeyIsDown(fakeAscii_t::A_CTRL2)) ? 5 : 1;
            scrollPtr->startPos += count;
            if (scrollPtr->startPos > max) {
                scrollPtr->startPos = max;
                Display_MouseMove(nullptr, DC->cursorx, DC->cursory);
                return false;
            }
            Display_MouseMove(nullptr, DC->cursorx, DC->cursory);
            return true;
        }

        // mouse hit
        if (key == fakeAscii_t::A_MOUSE1 || key == fakeAscii_t::A_MOUSE2) {
            if (Any(item->window.flags & windowFlags_t::WINDOW_LB_LEFTARROW)) {
                scrollPtr->startPos--;
                if (scrollPtr->startPos < 0) {
                    scrollPtr->startPos = 0;
                }
            }
            else if (Any(item->window.flags & windowFlags_t::WINDOW_LB_RIGHTARROW)) {
                // one down
                scrollPtr->startPos++;
                if (scrollPtr->startPos > max) {
                    scrollPtr->startPos = max;
                }
            }
            else if (Any(item->window.flags & windowFlags_t::WINDOW_LB_THUMB)) {
                // Display_SetCaptureItem(item);
            }

            return true;
        }

        if (key == fakeAscii_t::A_HOME || key == fakeAscii_t::A_KP_7) {
            // home
            scrollPtr->startPos = 0;
            return true;
        }
        if (key == fakeAscii_t::A_END || key == fakeAscii_t::A_KP_1) {
            // end
            scrollPtr->startPos = max;
            return true;
        }
        if (key == fakeAscii_t::A_PAGE_UP || key == fakeAscii_t::A_KP_9) {
            scrollPtr->startPos -= viewmax;
            if (scrollPtr->startPos < 0) {
                scrollPtr->startPos = 0;
            }

            return true;
        }
        if (key == fakeAscii_t::A_PAGE_DOWN || key == fakeAscii_t::A_KP_3) {
            scrollPtr->startPos += viewmax;
            if (scrollPtr->startPos > max) {
                scrollPtr->startPos = max;
            }
            return true;
        }
    }

    return false;
}

int Item_ListBox_MaxScroll(itemDef_t* item)
{
    listBoxDef_t* listPtr = item->typeData.listbox;
    int count = DC->feederCount(item->special);
    int max;

    if (Any(item->window.flags & windowFlags_t::WINDOW_HORIZONTAL)) {
        max = count - (item->window.rect.w / listPtr->elementWidth) + 1;
    }
    else {
        max = count - (item->window.rect.h / listPtr->elementHeight) + 1;
    }
    if (max < 0) {
        return 0;
    }
    return max;
}

int Item_ListBox_ThumbPosition(itemDef_t* item)
{
    float max, pos, size;
    listBoxDef_t* listPtr = item->typeData.listbox;

    max = Item_ListBox_MaxScroll(item);
    if (Any(item->window.flags & windowFlags_t::WINDOW_HORIZONTAL)) {
        size = item->window.rect.w - (SCROLLBAR_SIZE * 2) - 2;
        if (max > 0) {
            pos = (size - SCROLLBAR_SIZE) / (float)max;
        }
        else {
            pos = 0;
        }
        pos *= listPtr->startPos;
        return item->window.rect.x + 1 + SCROLLBAR_SIZE + pos;
    }
    else {
        size = item->window.rect.h - (SCROLLBAR_SIZE * 2) - 2;
        if (max > 0) {
            pos = (size - SCROLLBAR_SIZE) / (float)max;
        }
        else {
            pos = 0;
        }
        pos *= listPtr->startPos;
        return item->window.rect.y + 1 + SCROLLBAR_SIZE + pos;
    }
}

float Item_ListBox_ThumbDrawPosition(itemDef_t* item)
{
    int min, max;

    if (itemCapture == item) {
        if (Any(item->window.flags & windowFlags_t::WINDOW_HORIZONTAL)) {
            min = item->window.rect.x + SCROLLBAR_SIZE + 1;
            max = item->window.rect.x + item->window.rect.w - 2 * SCROLLBAR_SIZE - 1;
            if (DC->cursorx >= min + SCROLLBAR_SIZE / 2 && DC->cursorx <= max + SCROLLBAR_SIZE / 2) {
                return DC->cursorx - SCROLLBAR_SIZE / 2;
            }
            else {
                return Item_ListBox_ThumbPosition(item);
            }
        }
        else {
            min = item->window.rect.y + SCROLLBAR_SIZE + 1;
            max = item->window.rect.y + item->window.rect.h - 2 * SCROLLBAR_SIZE - 1;
            if (DC->cursory >= min + SCROLLBAR_SIZE / 2 && DC->cursory <= max + SCROLLBAR_SIZE / 2) {
                return DC->cursory - SCROLLBAR_SIZE / 2;
            }
            else {
                return Item_ListBox_ThumbPosition(item);
            }
        }
    }
    else {
        return Item_ListBox_ThumbPosition(item);
    }
}

float Item_Slider_ThumbPosition(itemDef_t* item)
{
    float value, range, x;
    editFieldDef_t* editDef = item->typeData.edit;

    if (item->text) {
        x = item->textRect.x + item->textRect.w + 8;
    }
    else {
        x = item->window.rect.x;
    }

    if (!editDef || !item->cvar) {
        return x;
    }

    value = DC->getCVarValue(item->cvar);

    if (value < editDef->minVal) {
        value = editDef->minVal;
    }
    else if (value > editDef->maxVal) {
        value = editDef->maxVal;
    }

    range = editDef->maxVal - editDef->minVal;
    value -= editDef->minVal;
    value /= range;
    // value /= (editDef->maxVal - editDef->minVal);
    value *= SLIDER_WIDTH;
    x += value;
    // vm fuckage
    // x = x + (((float)value / editDef->maxVal) * SLIDER_WIDTH);
    return x;
}

windowFlags_t Item_Slider_OverSlider(itemDef_t* item, float x, float y)
{
    rectDef_t r;

    r.x = Item_Slider_ThumbPosition(item) - (SLIDER_THUMB_WIDTH / 2);
    r.y = item->window.rect.y - 2;
    r.w = SLIDER_THUMB_WIDTH;
    r.h = SLIDER_THUMB_HEIGHT;

    if (Rect_ContainsPoint(&r, x, y)) {
        return windowFlags_t::WINDOW_LB_THUMB;
    }
    return windowFlags_t::WINDOW_NONE;
}

// the place where a mouse's button takes a slider's value: its bar, from half a thumb before its start to its end, as
// tall as the item
static rectDef_t Item_Slider_BarRect(itemDef_t* item)
{
    rectDef_t r = item->window.rect;
    r.x = (item->text ? item->textRect.x + item->textRect.w + 8 : item->window.rect.x) - SLIDER_THUMB_WIDTH / 2;
    r.w = SLIDER_WIDTH + SLIDER_THUMB_WIDTH / 2;
    return r;
}

windowFlags_t Item_ListBox_OverLB(itemDef_t* item, float x, float y)
{
    rectDef_t r;
    listBoxDef_t* listPtr;
    int thumbstart;

    listPtr = item->typeData.listbox;
    if (Any(item->window.flags & windowFlags_t::WINDOW_HORIZONTAL)) {
        // check if on left arrow
        r.x = item->window.rect.x;
        r.y = item->window.rect.y + item->window.rect.h - SCROLLBAR_SIZE;
        r.h = r.w = SCROLLBAR_SIZE;
        if (Rect_ContainsPoint(&r, x, y)) {
            return windowFlags_t::WINDOW_LB_LEFTARROW;
        }

        // check if on right arrow
        r.x = item->window.rect.x + item->window.rect.w - SCROLLBAR_SIZE;
        if (Rect_ContainsPoint(&r, x, y)) {
            return windowFlags_t::WINDOW_LB_RIGHTARROW;
        }

        // check if on thumb
        thumbstart = Item_ListBox_ThumbPosition(item);
        r.x = thumbstart;
        if (Rect_ContainsPoint(&r, x, y)) {
            return windowFlags_t::WINDOW_LB_THUMB;
        }

        r.x = item->window.rect.x + SCROLLBAR_SIZE;
        r.w = thumbstart - r.x;
        if (Rect_ContainsPoint(&r, x, y)) {
            return windowFlags_t::WINDOW_LB_PGUP;
        }

        r.x = thumbstart + SCROLLBAR_SIZE;
        r.w = item->window.rect.x + item->window.rect.w - SCROLLBAR_SIZE;
        if (Rect_ContainsPoint(&r, x, y)) {
            return windowFlags_t::WINDOW_LB_PGDN;
        }
    }
    // Vertical Scroll
    else {
        // Multiple rows and columns (since it's more than twice as wide as an element)
        if ((item->window.rect.w > (listPtr->elementWidth * 2)) && (listPtr->elementStyle == LISTBOX_IMAGE)) {
            r.x = item->window.rect.x + item->window.rect.w - SCROLLBAR_SIZE;
            r.y = item->window.rect.y;
            r.h = r.w = SCROLLBAR_SIZE;
            if (Rect_ContainsPoint(&r, x, y)) {
                return windowFlags_t::WINDOW_LB_PGUP;
            }

            r.y = item->window.rect.y + item->window.rect.h - SCROLLBAR_SIZE;
            if (Rect_ContainsPoint(&r, x, y)) {
                return windowFlags_t::WINDOW_LB_PGDN;
            }

            thumbstart = Item_ListBox_ThumbPosition(item);
            r.y = thumbstart;
            if (Rect_ContainsPoint(&r, x, y)) {
                return windowFlags_t::WINDOW_LB_THUMB;
            }
        }
        else {
            r.x = item->window.rect.x + item->window.rect.w - SCROLLBAR_SIZE;
            r.y = item->window.rect.y;
            r.h = r.w = SCROLLBAR_SIZE;
            if (Rect_ContainsPoint(&r, x, y)) {
                return windowFlags_t::WINDOW_LB_LEFTARROW;
            }

            r.y = item->window.rect.y + item->window.rect.h - SCROLLBAR_SIZE;
            if (Rect_ContainsPoint(&r, x, y)) {
                return windowFlags_t::WINDOW_LB_RIGHTARROW;
            }

            thumbstart = Item_ListBox_ThumbPosition(item);
            r.y = thumbstart;
            if (Rect_ContainsPoint(&r, x, y)) {
                return windowFlags_t::WINDOW_LB_THUMB;
            }

            r.y = item->window.rect.y + SCROLLBAR_SIZE;
            r.h = thumbstart - r.y;
            if (Rect_ContainsPoint(&r, x, y)) {
                return windowFlags_t::WINDOW_LB_PGUP;
            }

            r.y = thumbstart + SCROLLBAR_SIZE;
            r.h = item->window.rect.y + item->window.rect.h - SCROLLBAR_SIZE;
            if (Rect_ContainsPoint(&r, x, y)) {
                return windowFlags_t::WINDOW_LB_PGDN;
            }
        }
    }
    return windowFlags_t::WINDOW_NONE;
}

// whether a point is on a list's drawn scroll bar between its arrows, the thumb included (a grid of pictures' arrows are
// its pages' up and down, its shaft no part of Item_ListBox_OverLB)
static bool Item_ListBox_OverShaft(itemDef_t* item, float x, float y)
{
    rectDef_t r;

    if (item->typeData.listbox->scrollhidden) {
        return false;
    }

    if (Any(item->window.flags & windowFlags_t::WINDOW_HORIZONTAL)) {
        r.x = item->window.rect.x + SCROLLBAR_SIZE;
        r.y = item->window.rect.y + item->window.rect.h - SCROLLBAR_SIZE;
        r.w = item->window.rect.w - 2 * SCROLLBAR_SIZE;
        r.h = SCROLLBAR_SIZE;
    }
    else {
        r.x = item->window.rect.x + item->window.rect.w - SCROLLBAR_SIZE;
        r.y = item->window.rect.y + SCROLLBAR_SIZE;
        r.w = SCROLLBAR_SIZE;
        r.h = item->window.rect.h - 2 * SCROLLBAR_SIZE;
    }

    return Rect_ContainsPoint(&r, x, y);
}

void Item_ListBox_MouseEnter(itemDef_t* item, float x, float y)
{
    rectDef_t r;
    listBoxDef_t* listPtr = item->typeData.listbox;

    item->window.flags &= ~(windowFlags_t::WINDOW_LB_LEFTARROW | windowFlags_t::WINDOW_LB_RIGHTARROW | windowFlags_t::WINDOW_LB_THUMB |
                            windowFlags_t::WINDOW_LB_PGUP | windowFlags_t::WINDOW_LB_PGDN);
    item->window.flags |= Item_ListBox_OverLB(item, x, y);

    if (Any(item->window.flags & windowFlags_t::WINDOW_HORIZONTAL)) {
        if (!Any(item->window.flags & (windowFlags_t::WINDOW_LB_LEFTARROW | windowFlags_t::WINDOW_LB_RIGHTARROW | windowFlags_t::WINDOW_LB_THUMB |
                                       windowFlags_t::WINDOW_LB_PGUP | windowFlags_t::WINDOW_LB_PGDN))) {
            // check for selection hit as we have exausted buttons and thumb
            if (listPtr->elementStyle == LISTBOX_IMAGE) {
                r.x = item->window.rect.x;
                r.y = item->window.rect.y;
                r.h = item->window.rect.h - SCROLLBAR_SIZE;
                r.w = item->window.rect.w - listPtr->drawPadding;
                if (Rect_ContainsPoint(&r, x, y)) {
                    listPtr->cursorPos = (int)((x - r.x) / listPtr->elementWidth) + listPtr->startPos;
                    if (listPtr->cursorPos >= listPtr->endPos) {
                        listPtr->cursorPos = listPtr->endPos;
                    }
                }
            }
            else {
                // text hit..
            }
        }
    }
    // Window Vertical Scroll
    else if (!Any(item->window.flags & (windowFlags_t::WINDOW_LB_LEFTARROW | windowFlags_t::WINDOW_LB_RIGHTARROW | windowFlags_t::WINDOW_LB_THUMB |
                                        windowFlags_t::WINDOW_LB_PGUP | windowFlags_t::WINDOW_LB_PGDN))) {
        // Calc which element the mouse is over
        r.x = item->window.rect.x;
        r.y = item->window.rect.y;
        r.w = item->window.rect.w - SCROLLBAR_SIZE;
        r.h = item->window.rect.h - listPtr->drawPadding;
        if (Rect_ContainsPoint(&r, x, y)) {
            // Multiple rows and columns (since it's more than twice as wide as an element)
            if ((item->window.rect.w > (listPtr->elementWidth * 2)) && (listPtr->elementStyle == LISTBOX_IMAGE)) {
                int row, column, rowLength;

                row = (int)((y - 2 - r.y) / listPtr->elementHeight);
                rowLength = (int)r.w / listPtr->elementWidth;
                column = (int)((x - r.x) / listPtr->elementWidth);

                listPtr->cursorPos = (row * rowLength) + column + listPtr->startPos;
                if (listPtr->cursorPos >= listPtr->endPos) {
                    listPtr->cursorPos = listPtr->endPos;
                }
            }
            // single column
            else {
                listPtr->cursorPos = (int)((y - 2 - r.y) / listPtr->elementHeight) + listPtr->startPos;
                if (listPtr->cursorPos > listPtr->endPos) {
                    listPtr->cursorPos = listPtr->endPos;
                }
            }
        }
    }
}

void Item_MouseEnter(itemDef_t* item, float x, float y)
{
    rectDef_t r;
    // JLFMOUSE
    if (item) {
        r = item->textRect;
        //		r.y -= r.h;			// NOt sure why this is here, but I commented it out.
        // in the text rect?

        // items can be enabled and disabled
        if (item->disabled) {
            return;
        }

        // items can be enabled and disabled based on cvars
        if (Any(item->cvarFlags & (itemCvarFlags_t::CVAR_ENABLE | itemCvarFlags_t::CVAR_DISABLE)) &&
            !Item_EnableShowViaCvar(item, itemCvarFlags_t::CVAR_ENABLE)) {
            return;
        }

        if (Any(item->cvarFlags & (itemCvarFlags_t::CVAR_SHOW | itemCvarFlags_t::CVAR_HIDE)) && !Item_EnableShowViaCvar(item, itemCvarFlags_t::CVAR_SHOW)) {
            return;
        }

        // JLFMOUSE
        if (Rect_ContainsPoint(&r, x, y)) {
            if (!Any(item->window.flags & windowFlags_t::WINDOW_MOUSEOVERTEXT)) {
                Item_RunScript(item, item->mouseEnterText);
                item->window.flags |= windowFlags_t::WINDOW_MOUSEOVERTEXT;
            }

            if (!Any(item->window.flags & windowFlags_t::WINDOW_MOUSEOVER)) {
                Item_RunScript(item, item->mouseEnter);
                item->window.flags |= windowFlags_t::WINDOW_MOUSEOVER;
            }
        }
        else {
            // not in the text rect
            if (Any(item->window.flags & windowFlags_t::WINDOW_MOUSEOVERTEXT)) {
                // if we were
                Item_RunScript(item, item->mouseExitText);
                item->window.flags &= ~windowFlags_t::WINDOW_MOUSEOVERTEXT;
            }

            if (!Any(item->window.flags & windowFlags_t::WINDOW_MOUSEOVER)) {
                Item_RunScript(item, item->mouseEnter);
                item->window.flags |= windowFlags_t::WINDOW_MOUSEOVER;
            }

            if (item->type == ITEM_TYPE_LISTBOX) {
                Item_ListBox_MouseEnter(item, x, y);
            }
            else if (item->type == ITEM_TYPE_TEXTSCROLL) {
                Item_TextScroll_MouseEnter(item, x, y);
            }
        }
    }
}

void Item_MouseLeave(itemDef_t* item)
{
    if (item) {
        if (Any(item->window.flags & windowFlags_t::WINDOW_MOUSEOVERTEXT)) {
            Item_RunScript(item, item->mouseExitText);
            item->window.flags &= ~windowFlags_t::WINDOW_MOUSEOVERTEXT;
        }
        Item_RunScript(item, item->mouseExit);
        item->window.flags &= ~(windowFlags_t::WINDOW_LB_RIGHTARROW | windowFlags_t::WINDOW_LB_LEFTARROW);
    }
}

void Item_SetMouseOver(itemDef_t* item, bool focus)
{
    if (item) {
        if (focus) {
            item->window.flags |= windowFlags_t::WINDOW_MOUSEOVER;
        }
        else {
            item->window.flags &= ~windowFlags_t::WINDOW_MOUSEOVER;
        }
    }
}

bool Item_OwnerDraw_HandleKey(itemDef_t* item, fakeAscii_t key)
{
    if (item && DC->ownerDrawHandleKey) {
        // a mouse button acts on the row under the pointer only, whichever row has the focus
        if ((key == fakeAscii_t::A_MOUSE1 || key == fakeAscii_t::A_MOUSE2) && !Rect_ContainsPoint(&item->window.rect, DC->cursorx, DC->cursory)) {
            return false;
        }
        return DC->ownerDrawHandleKey(item->window.ownerDraw, item->window.ownerDrawFlags, &item->special, key);
    }
    return false;
}

bool Item_ListBox_HandleKey(itemDef_t* item, fakeAscii_t key, bool down, bool force)
{
    listBoxDef_t* listPtr = item->typeData.listbox;
    int count = DC->feederCount(item->special);
    int max, viewmax;
    if (force || Item_TakesKey(item, key)) {
        max = Item_ListBox_MaxScroll(item);
        if (Any(item->window.flags & windowFlags_t::WINDOW_HORIZONTAL)) {
            viewmax = (item->window.rect.w / listPtr->elementWidth);
            if (key == fakeAscii_t::A_CURSOR_LEFT || key == fakeAscii_t::A_KP_4) {
                // the keys move the chosen row, whatever row the pointer is over
                listPtr->cursorPos = item->cursorPos - 1;
                if (listPtr->cursorPos < 0) {
                    listPtr->cursorPos = 0;
                    return false;
                }
                if (listPtr->cursorPos < listPtr->startPos) {
                    listPtr->startPos = listPtr->cursorPos;
                }
                if (listPtr->cursorPos >= listPtr->startPos + viewmax) {
                    listPtr->startPos = listPtr->cursorPos - viewmax + 1;
                }
                item->cursorPos = listPtr->cursorPos;
                DC->feederSelection(item->special, item->cursorPos, item);
                return true;
            }
            if (key == fakeAscii_t::A_CURSOR_RIGHT || key == fakeAscii_t::A_KP_6) {
                // the keys move the chosen row, whatever row the pointer is over
                listPtr->cursorPos = item->cursorPos + 1;
                if (listPtr->cursorPos >= count) {
                    listPtr->cursorPos = count - 1;
                    return false;
                }
                if (listPtr->cursorPos < listPtr->startPos) {
                    listPtr->startPos = listPtr->cursorPos;
                }
                if (listPtr->cursorPos >= listPtr->startPos + viewmax) {
                    listPtr->startPos = listPtr->cursorPos - viewmax + 1;
                }
                item->cursorPos = listPtr->cursorPos;
                DC->feederSelection(item->special, item->cursorPos, item);
                return true;
            }
        }
        // Vertical scroll
        else {

            // Multiple rows and columns (since it's more than twice as wide as an element)
            if ((item->window.rect.w > (listPtr->elementWidth * 2)) && (listPtr->elementStyle == LISTBOX_IMAGE)) {
                viewmax = (item->window.rect.w / listPtr->elementWidth);
            }
            else {
                viewmax = (item->window.rect.h / listPtr->elementHeight);
            }

            if (key == fakeAscii_t::A_CURSOR_UP || key == fakeAscii_t::A_KP_8) {
                // the keys move the chosen row, whatever row the pointer is over
                listPtr->cursorPos = item->cursorPos - 1;
                if (listPtr->cursorPos < 0) {
                    listPtr->cursorPos = 0;
                    return false;
                }
                if (listPtr->cursorPos < listPtr->startPos) {
                    listPtr->startPos = listPtr->cursorPos;
                }
                if (listPtr->cursorPos >= listPtr->startPos + viewmax) {
                    listPtr->startPos = listPtr->cursorPos - viewmax + 1;
                }
                item->cursorPos = listPtr->cursorPos;
                DC->feederSelection(item->special, item->cursorPos, item);
                return true;
            }
            if (key == fakeAscii_t::A_CURSOR_DOWN || key == fakeAscii_t::A_KP_2) {
                // the keys move the chosen row, whatever row the pointer is over
                listPtr->cursorPos = item->cursorPos + 1;
                if (listPtr->cursorPos >= count) {
                    listPtr->cursorPos = count - 1;
                    return false;
                }
                if (listPtr->cursorPos < listPtr->startPos) {
                    listPtr->startPos = listPtr->cursorPos;
                }
                if (listPtr->cursorPos >= listPtr->startPos + viewmax) {
                    listPtr->startPos = listPtr->cursorPos - viewmax + 1;
                }
                item->cursorPos = listPtr->cursorPos;
                DC->feederSelection(item->special, item->cursorPos, item);
                return true;
            }

            if (key == fakeAscii_t::A_MWHEELUP) {
                int count = (UI_KeyIsDown(fakeAscii_t::A_CTRL) || UI_KeyIsDown(fakeAscii_t::A_CTRL2)) ? 5 : 1;
                listPtr->startPos -= ((int)item->special == FEEDER_Q3HEADS) ? viewmax : count;
                if (listPtr->startPos < 0) {
                    listPtr->startPos = 0;
                    Display_MouseMove(nullptr, DC->cursorx, DC->cursory);
                    return false;
                }
                Display_MouseMove(nullptr, DC->cursorx, DC->cursory);
                return true;
            }
            if (key == fakeAscii_t::A_MWHEELDOWN) {
                int count = (UI_KeyIsDown(fakeAscii_t::A_CTRL) || UI_KeyIsDown(fakeAscii_t::A_CTRL2)) ? 5 : 1;
                listPtr->startPos += ((int)item->special == FEEDER_Q3HEADS) ? viewmax : count;
                if (listPtr->startPos > max) {
                    listPtr->startPos = max;
                    Display_MouseMove(nullptr, DC->cursorx, DC->cursory);
                    return false;
                }
                Display_MouseMove(nullptr, DC->cursorx, DC->cursory);
                return true;
            }
        }
        // mouse hit
        if (key == fakeAscii_t::A_MOUSE1 || key == fakeAscii_t::A_MOUSE2) {
            if (Any(item->window.flags & windowFlags_t::WINDOW_LB_LEFTARROW)) {
                listPtr->startPos--;
                if (listPtr->startPos < 0) {
                    listPtr->startPos = 0;
                }
            }
            else if (Any(item->window.flags & windowFlags_t::WINDOW_LB_RIGHTARROW)) {
                // one down
                listPtr->startPos++;
                if (listPtr->startPos > max) {
                    listPtr->startPos = max;
                }
            }
            else if (Any(item->window.flags & windowFlags_t::WINDOW_LB_PGUP)) {
                // page up
                listPtr->startPos -= viewmax;
                if (listPtr->startPos < 0) {
                    listPtr->startPos = 0;
                }
            }
            else if (Any(item->window.flags & windowFlags_t::WINDOW_LB_PGDN)) {
                // page down
                listPtr->startPos += viewmax;
                if (listPtr->startPos > (max)) {
                    listPtr->startPos = (max);
                }
            }
            else if (Any(item->window.flags & windowFlags_t::WINDOW_LB_THUMB)) {
                // Display_SetCaptureItem(item);
            }
            else {
                // select an item
                if (DC->realTime < lastListBoxClickTime && listPtr->doubleClick) {
                    Item_RunScript(item, listPtr->doubleClick);
                }
                lastListBoxClickTime = DC->realTime + DOUBLE_CLICK_DELAY;
                //				if (item->cursorPos != listPtr->cursorPos)
                {
                    int prePos = item->cursorPos;

                    item->cursorPos = listPtr->cursorPos;

                    if (!DC->feederSelection(item->special, item->cursorPos, item)) {
                        item->cursorPos = listPtr->cursorPos = prePos;
                    }
                }
            }
            return true;
        }
        if (key == fakeAscii_t::A_HOME || key == fakeAscii_t::A_KP_7) {
            // home
            listPtr->startPos = 0;
            return true;
        }
        if (key == fakeAscii_t::A_END || key == fakeAscii_t::A_KP_1) {
            // end
            listPtr->startPos = max;
            return true;
        }
        if (key == fakeAscii_t::A_PAGE_UP || key == fakeAscii_t::A_KP_9) {
            // page up
            listPtr->cursorPos = item->cursorPos - viewmax;
            if (listPtr->cursorPos < 0) {
                listPtr->cursorPos = 0;
            }
            if (listPtr->cursorPos < listPtr->startPos) {
                listPtr->startPos = listPtr->cursorPos;
            }
            if (listPtr->cursorPos >= listPtr->startPos + viewmax) {
                listPtr->startPos = listPtr->cursorPos - viewmax + 1;
            }
            item->cursorPos = listPtr->cursorPos;
            DC->feederSelection(item->special, item->cursorPos, item);
            return true;
        }
        if (key == fakeAscii_t::A_PAGE_DOWN || key == fakeAscii_t::A_KP_3) {
            // page down
            listPtr->cursorPos = item->cursorPos + viewmax;
            if (listPtr->cursorPos < listPtr->startPos) {
                listPtr->startPos = listPtr->cursorPos;
            }
            if (listPtr->cursorPos >= count) {
                listPtr->cursorPos = count - 1;
            }
            if (listPtr->cursorPos >= listPtr->startPos + viewmax) {
                listPtr->startPos = listPtr->cursorPos - viewmax + 1;
            }
            item->cursorPos = listPtr->cursorPos;
            DC->feederSelection(item->special, item->cursorPos, item);
            return true;
        }
    }
    return false;
}

bool Item_YesNo_HandleKey(itemDef_t* item, fakeAscii_t key)
{
    if (Item_TakesKey(item, key) && item->cvar) {
        if (UI_KeyPreviousValue(key) || UI_KeyNextValue(key) || key == fakeAscii_t::A_MOUSE3) {
            DC->setCVar(item->cvar, Q_Format("{:d}", !DC->getCVarValue(item->cvar)).c_str());
            return true;
        }
    }

    return false;
}

int Item_Multi_CountSettings(itemDef_t* item)
{
    multiDef_t* multiPtr = item->typeData.multi;
    if (multiPtr == nullptr) {
        return 0;
    }
    return multiPtr->count;
}

int Item_Multi_FindCvarByValue(itemDef_t* item)
{
    char buff[2048];
    float value = 0;
    int i;
    multiDef_t* multiPtr = item->typeData.multi;
    if (multiPtr) {
        if (multiPtr->strDef) {
            DC->getCVarString(item->cvar, buff, sizeof(buff));
        }
        else {
            value = DC->getCVarValue(item->cvar);
        }
        for (i = 0; i < multiPtr->count; i++) {
            if (multiPtr->strDef) {
                if (Q_stricmp(buff, multiPtr->cvarStr[i]) == 0) {
                    return i;
                }
            }
            else {
                if (multiPtr->cvarValue[i] == value) {
                    return i;
                }
            }
        }
    }
    return 0;
}

const char* Item_Multi_Setting(itemDef_t* item)
{
    char buff[2048];
    float value = 0;
    int i;
    multiDef_t* multiPtr = item->typeData.multi;
    if (multiPtr) {
        if (multiPtr->strDef) {
            if (item->cvar) {
                DC->getCVarString(item->cvar, buff, sizeof(buff));
            }
        }
        else {
            if (item->cvar) // Was a cvar given?
            {
                value = DC->getCVarValue(item->cvar);
            }
            else {
                value = item->value;
            }
        }

        for (i = 0; i < multiPtr->count; i++) {
            if (multiPtr->strDef) {
                if (Q_stricmp(buff, multiPtr->cvarStr[i]) == 0) {
                    return multiPtr->cvarList[i];
                }
            }
            else {
                if (multiPtr->cvarValue[i] == value) {
                    return multiPtr->cvarList[i];
                }
            }
        }
    }
#ifdef JK2_MODE
    return "@MENUS1_CUSTOM";
#else
    return "@MENUS_CUSTOM";
#endif
}

bool Item_Multi_HandleKey(itemDef_t* item, fakeAscii_t key)
{
    multiDef_t* multiPtr = item->typeData.multi;
    if (multiPtr) {
        if (Item_TakesKey(item, key)) {
            // the previous value by the right button, left or the wheel down; the next by the left and the middle buttons,
            // Enter, right or the wheel up
            const bool back = UI_KeyPreviousValue(key) || key == fakeAscii_t::A_MWHEELDOWN;
            if (back || UI_KeyNextValue(key) || key == fakeAscii_t::A_MOUSE3 || key == fakeAscii_t::A_MWHEELUP)
            // if (key == fakeAscii_t::A_MOUSE1 || key == fakeAscii_t::A_ENTER || key == fakeAscii_t::A_MOUSE2 || key == fakeAscii_t::A_MOUSE3)
            {
                if (item->cvar) {
                    int current = Item_Multi_FindCvarByValue(item);
                    int max = Item_Multi_CountSettings(item);

                    if (back) {
                        current--;
                        if (current < 0) {
                            current = max - 1;
                        }
                    }
                    else {
                        current++;
                        if (current >= max) {
                            current = 0;
                        }
                    }

                    if (multiPtr->strDef) {
                        DC->setCVar(item->cvar, multiPtr->cvarStr[current]);
                    }
                    else {
                        float value = multiPtr->cvarValue[current];
                        if (((float)((int)value)) == value) {
                            DC->setCVar(item->cvar, Q_Format("{}", (int)value).c_str());
                        }
                        else {
                            DC->setCVar(item->cvar, Q_Format("{:f}", value).c_str());
                        }
                    }
                    if (item->special) { // its a feeder?
                        DC->feederSelection(item->special, current, item);
                    }
                }
                else {
                    int max = Item_Multi_CountSettings(item);

                    if (back) {
                        item->value--;
                        if (item->value < 0) {
                            item->value = max - 1;
                        }
                    }
                    else {
                        item->value++;
                        if (item->value >= max) {
                            item->value = 0;
                        }
                    }
                    if (item->special) { // its a feeder?
                        DC->feederSelection(item->special, item->value, item);
                    }
                }

                return true;
            }
        }
    }
    return false;
}

// Leaving an edit field so reset it so it prints from the beginning.
void Leaving_EditField(itemDef_t* item)
{
    // switching fields so reset printed text of edit field
    if ((g_editingField == true) && (item->type == ITEM_TYPE_EDITFIELD)) {
        editFieldDef_t* editPtr = item->typeData.edit;
        if (editPtr) {
            editPtr->paintOffset = 0;
        }
    }
}

// the field being edited, edited by the clients' text field as the console's line: its item's cvar copied in when the
// editing starts, written back after each key and character; the part shown kept in pixels by the menus
static field_t g_editField;

// a field's limits: the count of characters its menu writes (maxChars, none: the buffer's), its digits alone for a
// field of numbers
static client_input::FieldLimits Item_TextField_Limits(const itemDef_t* item)
{
    const editFieldDef_t* editPtr = item->typeData.edit;
    const int maxLength = (editPtr && editPtr->maxChars > 0) ? std::min(editPtr->maxChars, MAX_EDIT_LINE - 1) : MAX_EDIT_LINE - 1;
    return {.maxLength = maxLength, .digitsOnly = item->type == ITEM_TYPE_NUMERICFIELD};
}

// where an edit field's text starts, after its label, and how wide it is drawn, to the field's right edge
static float Item_TextField_TextX(const itemDef_t* item)
{
    return item->textRect.x + item->textRect.w + ((item->text && *item->text) ? 8 : 0);
}

static float Item_TextField_Width(const itemDef_t* item)
{
    return std::max(0.0f, item->window.rect.x + item->window.rect.w - Item_TextField_TextX(item));
}

// the width of the field's characters from one place to another
static float Item_TextField_Measure(const itemDef_t* item, const char* text, int from, int to)
{
    const std::string part(text + from, text + to);
    return static_cast<float>(DC->textWidth(part.c_str(), item->textscale, item->font));
}

// the first character shown: the cursor inside the field's width, the line scrolled no further than it needs
static void Item_TextField_KeepCursorInView(itemDef_t* item)
{
    editFieldDef_t* editPtr = item->typeData.edit;
    const char* text = g_editField.buffer;
    const int length = static_cast<int>(strlen(text));
    const int cursor = std::clamp(g_editField.cursor, 0, length);
    const float width = Item_TextField_Width(item);
    int start = std::clamp(editPtr->paintOffset, 0, length);

    if (cursor < start) {
        start = cursor;
    }
    while (start < cursor && Item_TextField_Measure(item, text, start, cursor) > width) {
        start++;
    }
    while (start > 0 && Item_TextField_Measure(item, text, start - 1, length) <= width) {
        start--;
    }
    editPtr->paintOffset = start;
}

// the field's text written back into its cvar, the cursor's place given to the item
static void Item_TextField_Store(itemDef_t* item)
{
    DC->setCVar(item->cvar, g_editField.buffer);
    item->cursorPos = g_editField.cursor;
    Item_TextField_KeepCursorInView(item);
}

// the place between two characters nearest a point of the screen, in the part of the field shown
static int Item_TextField_PlaceAt(const itemDef_t* item, float x)
{
    const char* text = g_editField.buffer;
    const int length = static_cast<int>(strlen(text));
    const int start = std::clamp(item->typeData.edit->paintOffset, 0, length);
    const float textX = Item_TextField_TextX(item);
    int place = start;
    float best = Q_fabsf(textX - x);

    for (int i = start + 1; i <= length; i++) {
        const float distance = Q_fabsf(textX + Item_TextField_Measure(item, text, start, i) - x);
        if (distance < best) {
            best = distance;
            place = i;
        }
    }
    return place;
}

// the editing of a field starts: its cvar's text in the field, the cursor at its end, or by a click at the place
// between the two characters nearest the pointer
static void Item_TextField_StartEditing(itemDef_t* item, bool byPointer)
{
    char buff[MAX_EDIT_LINE] = {};
    if (item->cvar) {
        DC->getCVarString(item->cvar, buff, sizeof(buff));
    }

    client_input::ClearField(g_editField);
    // the menus keep the part shown themselves, in pixels
    g_editField.widthInChars = MAX_EDIT_LINE;
    Q_strncpyz(g_editField.buffer, buff, std::min(Item_TextField_Limits(item).maxLength + 1, MAX_EDIT_LINE));
    g_editField.cursor = byPointer ? Item_TextField_PlaceAt(item, DC->cursorx) : static_cast<int>(strlen(g_editField.buffer));

    item->cursorPos = g_editField.cursor;
    Item_TextField_KeepCursorInView(item);
    g_editingField = true;
    g_editItem = item;
}

// the clipboard's printable characters typed in turn, so that the overstrike mode and the field's limits apply
void Item_TextField_Paste(itemDef_t* item)
{
    char buff[2048] = {0};

    UI_GetClipboardData(buff);

    const client_input::FieldLimits limits = Item_TextField_Limits(item);
    for (const char* p = buff; *p; p++) {
        const unsigned char character = static_cast<unsigned char>(*p);
        if (character >= ' ') {
            (void)client_input::TypeCharacter(g_editField, character, DC->getOverstrikeMode(), limits);
        }
    }
}

// A character typed into the field being edited: as in the console's line (Ctrl-V pastes, Ctrl-C empties the field,
// Ctrl-H deletes, Ctrl-A and Ctrl-E go to its start and end), within the field's limits.
bool Item_TextField_HandleChar(itemDef_t* item, int ch)
{
    if (!item->cvar) {
        return false;
    }

    if (client_input::TypeCharacter(g_editField, ch, DC->getOverstrikeMode(), Item_TextField_Limits(item)) == client_input::FieldRequest::Paste) {
        Item_TextField_Paste(item);
    }
    Item_TextField_Store(item);
    return true;
}

bool Item_TextField_HandleKey(itemDef_t* item, fakeAscii_t key)
{
    itemDef_t* newItem = nullptr;

    if (item->cvar) {
        // a key of the console's line: Delete, the arrows, Home and End (the keypad's too), Insert, Shift with Insert
        const bool shift = UI_KeyIsDown(fakeAscii_t::A_SHIFT) || UI_KeyIsDown(fakeAscii_t::A_SHIFT2);
        switch (client_input::PressKey(g_editField, key, shift)) {
        case client_input::FieldRequest::Paste:
            Item_TextField_Paste(item);
            break;
        case client_input::FieldRequest::SwitchOverstrike:
            DC->setOverstrikeMode(!DC->getOverstrikeMode());
            break;
        case client_input::FieldRequest::None:
            break;
        }
        Item_TextField_Store(item);

        // Tab and Shift+Tab, up and down leave the field for the next item, as in the menu; another field is edited at once
        if (key == fakeAscii_t::A_TAB || key == fakeAscii_t::A_CURSOR_DOWN || key == fakeAscii_t::A_KP_2 || key == fakeAscii_t::A_CURSOR_UP ||
            key == fakeAscii_t::A_KP_8) {
            menuDef_t* menu = (menuDef_t*)item->parent;
            // switching fields so reset printed text of edit field
            Leaving_EditField(item);
            g_editingField = false;
            if (key == fakeAscii_t::A_TAB) {
                if (shift) {
                    Menu_SetPrevCursorItem(menu);
                }
                else {
                    Menu_SetNextCursorItem(menu);
                }
            }
            else {
                const bool up = key == fakeAscii_t::A_CURSOR_UP || key == fakeAscii_t::A_KP_8;
                Menu_Navigate(menu, up ? menu_navigation::Direction::Up : menu_navigation::Direction::Down);
            }
            for (int i = 0; i < menu->itemCount; i++) {
                if (Any(menu->items[i]->window.flags & windowFlags_t::WINDOW_HASFOCUS)) {
                    newItem = menu->items[i];
                }
            }
            if (newItem && (newItem->type == ITEM_TYPE_EDITFIELD || newItem->type == ITEM_TYPE_NUMERICFIELD)) {
                Item_TextField_StartEditing(newItem, false);
            }
        }

        //	if ( key == fakeAscii_t::A_ENTER || key == fakeAscii_t::A_KP_ENTER || key == fakeAscii_t::A_ESCAPE)  {
        if (key == fakeAscii_t::A_ENTER || key == fakeAscii_t::A_KP_ENTER || key == fakeAscii_t::A_ESCAPE ||
            (key == fakeAscii_t::A_MOUSE1 && !Rect_ContainsPoint(&item->window.rect, DC->cursorx, DC->cursory))) {
            DC->setOverstrikeMode(false);
            return false;
        }

        return true;
    }
    return false;
}

static void Scroll_TextScroll_AutoFunc(void* p)
{
    scrollInfo_t* si = (scrollInfo_t*)p;

    if (DC->realTime > si->nextScrollTime) {
        // need to scroll which is done by simulating a click to the item
        // this is done a bit sideways as the autoscroll "knows" that the item is a listbox
        // so it calls it directly
        Item_TextScroll_HandleKey(si->item, si->scrollKey, true, false);
        si->nextScrollTime = DC->realTime + si->adjustValue;
    }

    if (DC->realTime > si->nextAdjustTime) {
        si->nextAdjustTime = DC->realTime + SCROLL_TIME_ADJUST;
        if (si->adjustValue > SCROLL_TIME_FLOOR) {
            si->adjustValue -= SCROLL_TIME_ADJUSTOFFSET;
        }
    }
}

static void Scroll_TextScroll_ThumbFunc(void* p)
{
    scrollInfo_t* si = (scrollInfo_t*)p;
    rectDef_t r;
    int pos;
    int max;

    textScrollDef_t* scrollPtr = si->item->typeData.textscroll;

    if (DC->cursory != si->yStart) {
        r.x = si->item->window.rect.x + si->item->window.rect.w - SCROLLBAR_SIZE - 1;
        r.y = si->item->window.rect.y + SCROLLBAR_SIZE + 1;
        r.h = si->item->window.rect.h - (SCROLLBAR_SIZE * 2) - 2;
        r.w = SCROLLBAR_SIZE;
        max = Item_TextScroll_MaxScroll(si->item);
        //
        pos = (DC->cursory - r.y - SCROLLBAR_SIZE / 2) * max / (r.h - SCROLLBAR_SIZE);
        if (pos < 0) {
            pos = 0;
        }
        else if (pos > max) {
            pos = max;
        }

        scrollPtr->startPos = pos;
        si->yStart = DC->cursory;
    }

    if (DC->realTime > si->nextScrollTime) {
        // need to scroll which is done by simulating a click to the item
        // this is done a bit sideways as the autoscroll "knows" that the item is a listbox
        // so it calls it directly
        Item_TextScroll_HandleKey(si->item, si->scrollKey, true, false);
        si->nextScrollTime = DC->realTime + si->adjustValue;
    }

    if (DC->realTime > si->nextAdjustTime) {
        si->nextAdjustTime = DC->realTime + SCROLL_TIME_ADJUST;
        if (si->adjustValue > SCROLL_TIME_FLOOR) {
            si->adjustValue -= SCROLL_TIME_ADJUSTOFFSET;
        }
    }
}

static void Scroll_ListBox_AutoFunc(void* p)
{
    scrollInfo_t* si = (scrollInfo_t*)p;
    if (DC->realTime > si->nextScrollTime) {
        // need to scroll which is done by simulating a click to the item
        // this is done a bit sideways as the autoscroll "knows" that the item is a listbox
        // so it calls it directly
        Item_ListBox_HandleKey(si->item, si->scrollKey, true, false);
        si->nextScrollTime = DC->realTime + si->adjustValue;
    }

    if (DC->realTime > si->nextAdjustTime) {
        si->nextAdjustTime = DC->realTime + SCROLL_TIME_ADJUST;
        if (si->adjustValue > SCROLL_TIME_FLOOR) {
            si->adjustValue -= SCROLL_TIME_ADJUSTOFFSET;
        }
    }
}

static void Scroll_ListBox_ThumbFunc(void* p)
{
    scrollInfo_t* si = (scrollInfo_t*)p;
    rectDef_t r;
    int pos, max;

    listBoxDef_t* listPtr = si->item->typeData.listbox;
    if (Any(si->item->window.flags & windowFlags_t::WINDOW_HORIZONTAL)) {
        if (DC->cursorx == si->xStart) {
            return;
        }
        r.x = si->item->window.rect.x + SCROLLBAR_SIZE + 1;
        r.y = si->item->window.rect.y + si->item->window.rect.h - SCROLLBAR_SIZE - 1;
        r.h = SCROLLBAR_SIZE;
        r.w = si->item->window.rect.w - (SCROLLBAR_SIZE * 2) - 2;
        max = Item_ListBox_MaxScroll(si->item);
        //
        pos = (DC->cursorx - r.x - SCROLLBAR_SIZE / 2) * max / (r.w - SCROLLBAR_SIZE);
        if (pos < 0) {
            pos = 0;
        }
        else if (pos > max) {
            pos = max;
        }
        listPtr->startPos = pos;
        si->xStart = DC->cursorx;
    }
    else if (DC->cursory != si->yStart) {

        r.x = si->item->window.rect.x + si->item->window.rect.w - SCROLLBAR_SIZE - 1;
        r.y = si->item->window.rect.y + SCROLLBAR_SIZE + 1;
        r.h = si->item->window.rect.h - (SCROLLBAR_SIZE * 2) - 2;
        r.w = SCROLLBAR_SIZE;
        max = Item_ListBox_MaxScroll(si->item);

        // Multiple rows and columns (since it's more than twice as wide as an element)
        if ((si->item->window.rect.w > (listPtr->elementWidth * 2)) && (listPtr->elementStyle == LISTBOX_IMAGE)) {
            int rowLength, rowMax;
            rowLength = si->item->window.rect.w / listPtr->elementWidth;
            rowMax = max / rowLength;

            pos = (DC->cursory - r.y - SCROLLBAR_SIZE / 2) * rowMax / (r.h - SCROLLBAR_SIZE);
            pos *= rowLength;
        }
        else {
            pos = (DC->cursory - r.y - SCROLLBAR_SIZE / 2) * max / (r.h - SCROLLBAR_SIZE);
        }

        if (pos < 0) {
            pos = 0;
        }
        else if (pos > max) {
            pos = max;
        }
        listPtr->startPos = pos;
        si->yStart = DC->cursory;
    }

    if (DC->realTime > si->nextScrollTime) {
        // need to scroll which is done by simulating a click to the item
        // this is done a bit sideways as the autoscroll "knows" that the item is a listbox
        // so it calls it directly
        Item_ListBox_HandleKey(si->item, si->scrollKey, true, false);
        si->nextScrollTime = DC->realTime + si->adjustValue;
    }

    if (DC->realTime > si->nextAdjustTime) {
        si->nextAdjustTime = DC->realTime + SCROLL_TIME_ADJUST;
        if (si->adjustValue > SCROLL_TIME_FLOOR) {
            si->adjustValue -= SCROLL_TIME_ADJUSTOFFSET;
        }
    }
}

static void Scroll_Slider_ThumbFunc(void* p)
{
    float x, value, cursorx;
    scrollInfo_t* si = (scrollInfo_t*)p;
    editFieldDef_t* editDef = si->item->typeData.edit;

    if (si->item->text) {
        x = si->item->textRect.x + si->item->textRect.w + 8;
    }
    else {
        x = si->item->window.rect.x;
    }

    cursorx = DC->cursorx;

    if (cursorx < x) {
        cursorx = x;
    }
    else if (cursorx > x + SLIDER_WIDTH) {
        cursorx = x + SLIDER_WIDTH;
    }
    value = cursorx - x;
    value /= SLIDER_WIDTH;
    value *= (editDef->maxVal - editDef->minVal);
    value += editDef->minVal;
    DC->setCVar(si->item->cvar, Q_Format("{:f}", value).c_str());
}

void Item_StartCapture(itemDef_t* item, fakeAscii_t key)
{
    windowFlags_t flags;
    switch (item->type) {
    case ITEM_TYPE_EDITFIELD:
    case ITEM_TYPE_NUMERICFIELD:
    case ITEM_TYPE_LISTBOX: {
        flags = Item_ListBox_OverLB(item, DC->cursorx, DC->cursory);
        if (Any(flags & (windowFlags_t::WINDOW_LB_LEFTARROW | windowFlags_t::WINDOW_LB_RIGHTARROW))) {
            scrollInfo.nextScrollTime = DC->realTime + SCROLL_TIME_START;
            scrollInfo.nextAdjustTime = DC->realTime + SCROLL_TIME_ADJUST;
            scrollInfo.adjustValue = SCROLL_TIME_START;
            scrollInfo.scrollKey = key;
            scrollInfo.scrollDir = Any(flags & windowFlags_t::WINDOW_LB_LEFTARROW) ? true : false;
            scrollInfo.item = item;
            captureData = &scrollInfo;
            captureFunc = &Scroll_ListBox_AutoFunc;
            itemCapture = item;
        }
        else if (Any(flags & windowFlags_t::WINDOW_LB_THUMB) || (item->type == ITEM_TYPE_LISTBOX && Item_ListBox_OverShaft(item, DC->cursorx, DC->cursory))) {
            scrollInfo.scrollKey = key;
            scrollInfo.item = item;
            scrollInfo.xStart = DC->cursorx;
            scrollInfo.yStart = DC->cursory;
            captureData = &scrollInfo;
            captureFunc = &Scroll_ListBox_ThumbFunc;
            itemCapture = item;

            // a click in the shaft puts the thumb's middle under the pointer, then drags it while the button is held
            if (!Any(flags & windowFlags_t::WINDOW_LB_THUMB)) {
                item->window.flags = (item->window.flags & ~(windowFlags_t::WINDOW_LB_PGUP | windowFlags_t::WINDOW_LB_PGDN)) | windowFlags_t::WINDOW_LB_THUMB;
                scrollInfo.xStart = scrollInfo.yStart = -1;
                Scroll_ListBox_ThumbFunc(&scrollInfo);
            }
        }
        break;
    }

    case ITEM_TYPE_TEXTSCROLL:
        flags = Item_TextScroll_OverLB(item, DC->cursorx, DC->cursory);
        if (Any(flags & (windowFlags_t::WINDOW_LB_LEFTARROW | windowFlags_t::WINDOW_LB_RIGHTARROW))) {
            scrollInfo.nextScrollTime = DC->realTime + SCROLL_TIME_START;
            scrollInfo.nextAdjustTime = DC->realTime + SCROLL_TIME_ADJUST;
            scrollInfo.adjustValue = SCROLL_TIME_START;
            scrollInfo.scrollKey = key;
            scrollInfo.scrollDir = Any(flags & windowFlags_t::WINDOW_LB_LEFTARROW) ? true : false;
            scrollInfo.item = item;
            captureData = &scrollInfo;
            captureFunc = &Scroll_TextScroll_AutoFunc;
            itemCapture = item;
        }
        else if (Any(flags & (windowFlags_t::WINDOW_LB_THUMB | windowFlags_t::WINDOW_LB_PGUP | windowFlags_t::WINDOW_LB_PGDN))) {
            scrollInfo.scrollKey = key;
            scrollInfo.item = item;
            scrollInfo.xStart = DC->cursorx;
            scrollInfo.yStart = DC->cursory;
            captureData = &scrollInfo;
            captureFunc = &Scroll_TextScroll_ThumbFunc;
            itemCapture = item;

            // a click in the shaft puts the thumb's middle under the pointer, then drags it while the button is held
            if (!Any(flags & windowFlags_t::WINDOW_LB_THUMB)) {
                item->window.flags = (item->window.flags & ~(windowFlags_t::WINDOW_LB_PGUP | windowFlags_t::WINDOW_LB_PGDN)) | windowFlags_t::WINDOW_LB_THUMB;
                scrollInfo.yStart = -1;
                Scroll_TextScroll_ThumbFunc(&scrollInfo);
            }
        }
        break;

    case ITEM_TYPE_SLIDER: {
        flags = Item_Slider_OverSlider(item, DC->cursorx, DC->cursory);
        rectDef_t bar = Item_Slider_BarRect(item);
        // a press on the thumb, or on the bar beside it (the item's key then puts the value under the pointer), drags the
        // thumb while the button is held
        if (Any(flags & windowFlags_t::WINDOW_LB_THUMB) || Rect_ContainsPoint(&bar, DC->cursorx, DC->cursory)) {
            scrollInfo.scrollKey = key;
            scrollInfo.item = item;
            scrollInfo.xStart = DC->cursorx;
            scrollInfo.yStart = DC->cursory;
            captureData = &scrollInfo;
            captureFunc = &Scroll_Slider_ThumbFunc;
            itemCapture = item;
        }
        break;
    }
    }
}

void Item_StopCapture(itemDef_t* item) {}

bool Item_Slider_HandleKey(itemDef_t* item, fakeAscii_t key, bool down)
{
    float x, value, width, work;
    editFieldDef_t* editDef = item->typeData.edit;

    // Q_Println("slider handle key");
    if (!Item_TakesKey(item, key) || !item->cvar || !editDef) {
        return false;
    }

    // the keyboard, as WAI-ARIA's slider has it: the arrows by a hundredth of the range, Page Up and Page Down by a
    // tenth, Home and End to its ends; a value outside the range moved from the end the thumb is drawn at
    const float range = editDef->maxVal - editDef->minVal;
    const float current = Com_Clamp(editDef->minVal, editDef->maxVal, DC->getCVarValue(item->cvar));
    std::optional<float> keyed;
    switch (key) {
    case fakeAscii_t::A_CURSOR_LEFT:
    case fakeAscii_t::A_KP_4:
        keyed = current - range / 100;
        break;
    case fakeAscii_t::A_CURSOR_RIGHT:
    case fakeAscii_t::A_KP_6:
        keyed = current + range / 100;
        break;
    case fakeAscii_t::A_PAGE_DOWN:
    case fakeAscii_t::A_KP_3:
        keyed = current - range / 10;
        break;
    case fakeAscii_t::A_PAGE_UP:
    case fakeAscii_t::A_KP_9:
        keyed = current + range / 10;
        break;
    case fakeAscii_t::A_HOME:
    case fakeAscii_t::A_KP_7:
        keyed = editDef->minVal;
        break;
    case fakeAscii_t::A_END:
    case fakeAscii_t::A_KP_1:
        keyed = editDef->maxVal;
        break;
    default:
        break;
    }
    if (keyed) {
        DC->setCVar(item->cvar, Q_Format("{:f}", Com_Clamp(editDef->minVal, editDef->maxVal, *keyed)).c_str());
        return true;
    }

    // a mouse's button: the value under the pointer
    if (key == fakeAscii_t::A_MOUSE1 || key == fakeAscii_t::A_MOUSE2 || key == fakeAscii_t::A_MOUSE3) {
        rectDef_t testRect = Item_Slider_BarRect(item);
        width = SLIDER_WIDTH;
        x = testRect.x + SLIDER_THUMB_WIDTH / 2;
        if (Rect_ContainsPoint(&testRect, DC->cursorx, DC->cursory)) {
            work = DC->cursorx - x;
            value = work / width;
            value *= (editDef->maxVal - editDef->minVal);
            // vm fuckage
            // value = (((float)(DC->cursorx - x)/ SLIDER_WIDTH) * (editDef->maxVal - editDef->minVal));
            value += editDef->minVal;
            DC->setCVar(item->cvar, Q_Format("{:f}", value).c_str());
            return true;
        }
    }
    // Q_Println("slider handle key exit");
    return false;
}

bool Item_Text_HandleKey(itemDef_t* item, fakeAscii_t key)
{
    if (Item_TakesKey(item, key) && Any(item->window.flags & windowFlags_t::WINDOW_AUTOWRAPPED))

    {
        if (key == fakeAscii_t::A_MOUSE1 || key == fakeAscii_t::A_ENTER || key == fakeAscii_t::A_KP_ENTER || key == fakeAscii_t::A_MOUSE2 ||
            key == fakeAscii_t::A_MOUSE3) {
            if (key == fakeAscii_t::A_MOUSE2) {
                item->cursorPos--;
                if (item->cursorPos < 0) {
                    item->cursorPos = 0;
                }
            }
            else if (item->special) {
                item->cursorPos++;
                if (item->cursorPos >= item->value) {
                    item->cursorPos = 0;
                }
            }
            return true;
        }
    }

    return false;
}

bool Item_HandleKey(itemDef_t* item, std::optional<fakeAscii_t> key, bool down)
{
    if (itemCapture) {
        Item_StopCapture(itemCapture);
        itemCapture = nullptr;
        captureFunc = nullptr;
        captureData = nullptr;
    }
    else {
        if (down && (key == fakeAscii_t::A_MOUSE1 || key == fakeAscii_t::A_MOUSE2 || key == fakeAscii_t::A_MOUSE3)) {
            // what the pointer is over at a click: a page turned by a click before moves the thumb and the rows, not the
            // pointer; the clicks the capture repeats while an arrow is held or the thumb dragged keep the press's part
            if (item->type == ITEM_TYPE_LISTBOX) {
                Item_ListBox_MouseEnter(item, DC->cursorx, DC->cursory);
            }
            else if (item->type == ITEM_TYPE_TEXTSCROLL) {
                Item_TextScroll_MouseEnter(item, DC->cursorx, DC->cursory);
            }
            Item_StartCapture(item, *key);
        }
    }

    // no item type here reads a character
    if (!down || !key) {
        return false;
    }

    switch (item->type) {
    case ITEM_TYPE_BUTTON:
        return false;
        break;
    case ITEM_TYPE_RADIOBUTTON:
        return false;
        break;
    case ITEM_TYPE_CHECKBOX:
        return false;
        break;
    case ITEM_TYPE_EDITFIELD:
    case ITEM_TYPE_NUMERICFIELD:
        if (key == fakeAscii_t::A_MOUSE1 || key == fakeAscii_t::A_MOUSE2 || key == fakeAscii_t::A_ENTER) {
            editFieldDef_t* editPtr = item->typeData.edit;

            if (item->cvar && editPtr) {
                editPtr->paintOffset = 0;
            }

            // return Item_TextField_HandleKey(item, std::to_underlying( *key ));
        }
        return false;
        break;
    case ITEM_TYPE_COMBO:
        return false;
        break;
    case ITEM_TYPE_LISTBOX:
        return Item_ListBox_HandleKey(item, *key, down, false);
        break;
    case ITEM_TYPE_TEXTSCROLL:
        return Item_TextScroll_HandleKey(item, *key, down, false);
        break;
    case ITEM_TYPE_YESNO:
        return Item_YesNo_HandleKey(item, *key);
        break;
    case ITEM_TYPE_MULTI:
        return Item_Multi_HandleKey(item, *key);
        break;
    case ITEM_TYPE_OWNERDRAW:
        return Item_OwnerDraw_HandleKey(item, *key);
        break;
    case ITEM_TYPE_BIND:
        return Item_Bind_HandleKey(item, key, down);
        break;
    case ITEM_TYPE_SLIDER:
        return Item_Slider_HandleKey(item, *key, down);
        break;
    case ITEM_TYPE_TEXT:
        return Item_Text_HandleKey(item, *key);
        break;
    default:
        return false;
        break;
    }
}

// JLFACCEPT MPMOVED
/*
-----------------------------------------
Item_HandleAccept
    If Item has an accept script, run it.
-------------------------------------------
*/
bool Item_HandleAccept(itemDef_t* item)
{
    if (item->accept) {
        Item_RunScript(item, item->accept);
        return true;
    }
    return false;
}

void Item_Action(itemDef_t* item)
{
    if (item) {
        Item_RunScript(item, item->action);
    }
}

// whether the keyboard gives an item the focus: an item that takes it, drawn somewhere; a text only when a click on it
// does something
static bool Item_TakesKeyboardFocus(itemDef_t* item)
{
    if (item->window.rect.w <= 0 || item->window.rect.h <= 0 || !Item_CanTakeFocus(item)) {
        return false;
    }
    return item->type != ITEM_TYPE_TEXT || item->action;
}

static menu_navigation::Rect Item_NavigationRect(const itemDef_t* item)
{
    return {item->window.rect.x, item->window.rect.y, item->window.rect.w, item->window.rect.h};
}

// the focus given by the keyboard, as the pointer gives it: the item the pointer was over left, the item entered (its
// mouseEnter script, a button's glow) and focused (its onFocus script, its sound)
static void Menu_FocusByKey(menuDef_t* menu, itemDef_t* item)
{
    for (int i = 0; i < menu->itemCount; i++) {
        itemDef_t* other = menu->items[i];
        if (other != item && Any(other->window.flags & windowFlags_t::WINDOW_MOUSEOVER)) {
            Item_MouseLeave(other);
            Item_SetMouseOver(other, false);
        }
        if (other == item) {
            menu->cursorItem = i;
        }
    }

    if (!Any(item->window.flags & windowFlags_t::WINDOW_MOUSEOVER)) {
        Item_RunScript(item, item->mouseEnter);
        Item_SetMouseOver(item, true);
    }

    if (!Any(item->window.flags & windowFlags_t::WINDOW_HASFOCUS)) {
        Menu_ClearFocus(menu);
        item->window.flags |= windowFlags_t::WINDOW_HASFOCUS;
        if (item->onFocus) {
            Item_RunScript(item, item->onFocus);
        }
        Menu_PlaySound(item->focusSound ? item->focusSound : DC->Assets.itemFocusSound);
    }
}

// an arrow: the focus to the closest item in its direction (src/shared/ui/navigation/navigation.h), from the item that
// has it, or to the first item in reading order when none has it; it stays when no item lies in the direction
static void Menu_Navigate(menuDef_t* menu, menu_navigation::Direction direction)
{
    std::array<menu_navigation::Rect, MAX_MENUITEMS> rects{};
    std::array<int, MAX_MENUITEMS> indices{};
    std::size_t count = 0;
    const itemDef_t* focused = nullptr;

    for (int i = 0; i < menu->itemCount; i++) {
        itemDef_t* item = menu->items[i];
        if (Any(item->window.flags & windowFlags_t::WINDOW_HASFOCUS)) {
            focused = item;
        }
        else if (Item_TakesKeyboardFocus(item)) {
            rects[count] = Item_NavigationRect(item);
            indices[count] = i;
            count++;
        }
    }

    const std::span<const menu_navigation::Rect> candidates(rects.data(), count);
    const std::optional<std::size_t> next =
        focused ? menu_navigation::Neighbour(Item_NavigationRect(focused), direction, candidates) : menu_navigation::FirstInReadingOrder(candidates);
    if (next) {
        Menu_FocusByKey(menu, menu->items[indices[*next]]);
    }
}

// Enter on a button that shows rows (a category's, such as Display): the focus to the first row it showed, in reading
// order, and Escape back to the button; shown holds which items were visible before its action, byAction those its
// script showed. The rows it made visible are taken first; when it made none visible (the category was the one
// already open), the rows its script showed, which were visible already
static void Menu_FocusShownRows(menuDef_t* menu, itemDef_t* button, const std::array<bool, MAX_MENUITEMS>& shown,
                                const std::array<bool, MAX_MENUITEMS>& byAction)
{
    if (!Any(menu->window.flags & windowFlags_t::WINDOW_VISIBLE)) {
        return;
    }

    std::array<menu_navigation::Rect, MAX_MENUITEMS> rects{};
    std::array<int, MAX_MENUITEMS> indices{};
    std::size_t count = 0;
    for (const bool fresh : {true, false}) {
        for (int i = 0; i < menu->itemCount && count < rects.size(); i++) {
            itemDef_t* item = menu->items[i];
            const bool wanted = fresh ? !shown[i] : byAction[i] && item != button;
            if (wanted && Any(item->window.flags & windowFlags_t::WINDOW_VISIBLE) && Item_TakesKeyboardFocus(item)) {
                rects[count] = Item_NavigationRect(item);
                indices[count] = i;
                count++;
            }
        }
        if (count > 0) {
            break;
        }
    }

    const std::optional<std::size_t> first = menu_navigation::FirstInReadingOrder(std::span<const menu_navigation::Rect>(rects.data(), count));
    if (first) {
        Menu_FocusByKey(menu, menu->items[indices[*first]]);
        menu->keyOrigin = button;
    }
}

// whether Escape takes the focus back to the category's button whose Enter gave it to its rows
static bool Menu_KeyOriginWaits(const menuDef_t* menu)
{
    return menu && menu->keyOrigin && IsVisible(menu->keyOrigin->window.flags) && !Any(menu->keyOrigin->window.flags & windowFlags_t::WINDOW_HASFOCUS);
}

// Shift+Tab: the previous item the keyboard reaches, in the file's order, wrapping
itemDef_t* Menu_SetPrevCursorItem(menuDef_t* menu)
{
    int start = menu->itemCount;
    for (int i = 0; i < menu->itemCount; i++) {
        if (Any(menu->items[i]->window.flags & windowFlags_t::WINDOW_HASFOCUS)) {
            start = i;
            break;
        }
    }

    for (int step = 1; step <= menu->itemCount; step++) {
        itemDef_t* item = menu->items[((start - step) % menu->itemCount + menu->itemCount) % menu->itemCount];
        if (Item_TakesKeyboardFocus(item)) {
            Menu_FocusByKey(menu, item);
            return item;
        }
    }
    return nullptr;
}

// Tab: the next item the keyboard reaches, in the file's order, wrapping
itemDef_t* Menu_SetNextCursorItem(menuDef_t* menu)
{
    int start = -1;
    for (int i = 0; i < menu->itemCount; i++) {
        if (Any(menu->items[i]->window.flags & windowFlags_t::WINDOW_HASFOCUS)) {
            start = i;
            break;
        }
    }

    for (int step = 1; step <= menu->itemCount; step++) {
        itemDef_t* item = menu->items[(start + step) % menu->itemCount];
        if (Item_TakesKeyboardFocus(item)) {
            Menu_FocusByKey(menu, item);
            return item;
        }
    }
    return nullptr;
}

static void Window_CloseCinematic(windowDef_t* window)
{
    if (window->style == WINDOW_STYLE_CINEMATIC && window->cinematic >= 0) {
        DC->stopCinematic(window->cinematic);
        window->cinematic = -1;
    }
}

static void Menu_CloseCinematics(menuDef_t* menu)
{
    if (menu) {
        int i;
        Window_CloseCinematic(&menu->window);
        for (i = 0; i < menu->itemCount; i++) {
            Window_CloseCinematic(&menu->items[i]->window);
            if (menu->items[i]->type == ITEM_TYPE_OWNERDRAW) {
                DC->stopCinematic(0 - menu->items[i]->window.ownerDraw);
            }
        }
    }
}

static void Display_CloseCinematics()
{
    int i;
    for (i = 0; i < menuCount; i++) {
        Menu_CloseCinematics(&Menus[i]);
    }
}

void Menus_Activate(menuDef_t* menu)
{
    menu->window.flags |= (windowFlags_t::WINDOW_HASFOCUS | windowFlags_t::WINDOW_VISIBLE);
    menu->keyOrigin = nullptr;
    if (menu->onOpen) {
        itemDef_t item;
        item.parent = menu;
        item.window.flags = windowFlags_t::WINDOW_NONE; // err, item is fake here, but we want a valid flag before calling runscript
        Item_RunScript(&item, menu->onOpen);

        if (Any(item.window.flags & windowFlags_t::WINDOW_SCRIPTWAITING)) // in case runscript set waiting, copy it up to the menu
        {
            menu->window.flags |= windowFlags_t::WINDOW_SCRIPTWAITING;
            menu->window.delayedScript = item.window.delayedScript;
            menu->window.delayTime = item.window.delayTime;
        }
    }

    if (menu->soundName && *menu->soundName) {
        DC->sound->StartMusic(menu->soundName, menu->soundName);
    }

    menu->appearanceTime = 0;
    menu->appearanceCnt = 0;
    Display_CloseCinematics();
}

int Display_VisibleMenuCount()
{
    int i, count;
    count = 0;
    for (i = 0; i < menuCount; i++) {
        if (Any(Menus[i].window.flags & (windowFlags_t::WINDOW_FORCED | windowFlags_t::WINDOW_VISIBLE))) {
            count++;
        }
    }
    return count;
}

void Menus_HandleOOBClick(menuDef_t* menu, int key, bool down)
{
    if (menu) {
        int i;
        // basically the behaviour we are looking for is if there are windows in the stack.. see if
        // the cursor is within any of them.. if not close them otherwise activate them and pass the
        // key on.. force a mouse move to activate focus and script stuff
        if (down && Any(menu->window.flags & windowFlags_t::WINDOW_OOB_CLICK)) {
            Menu_RunCloseScript(menu);
            menu->window.flags &= ~(windowFlags_t::WINDOW_HASFOCUS | windowFlags_t::WINDOW_VISIBLE);
        }

        for (i = 0; i < menuCount; i++) {
            if (Menu_OverActiveItem(&Menus[i], DC->cursorx, DC->cursory)) {
                Menu_RunCloseScript(menu);
                menu->window.flags &= ~(windowFlags_t::WINDOW_HASFOCUS | windowFlags_t::WINDOW_VISIBLE);
                //	Menus_Activate(&Menus[i]);
                Menu_HandleMouseMove(&Menus[i], DC->cursorx, DC->cursory);
                Menu_HandleKey(&Menus[i], key, down);
            }
        }

        if (Display_VisibleMenuCount() == 0) {
            if (DC->Pause) {
                DC->Pause(false);
            }
        }
        Display_CloseCinematics();
    }
}

// Whether a row waits for the key to bind or a field is being edited: Escape then ends that, and closes no menu.
bool Menu_TakesEscape(void)
{
    return g_waitingForKey || g_editingField || Menu_KeyOriginWaits(Menu_GetFocused());
}

// A typed character, for the field being edited.
void Menu_HandleChar(int ch)
{
    if (g_editingField && g_editItem && !Item_TextField_HandleChar(g_editItem, ch)) {
        g_editingField = false;
        g_editItem = nullptr;
    }
}

void Menu_HandleKey(menuDef_t* menu, int event, bool down)
{
    int i;
    itemDef_t* item = nullptr;
    fakeAscii_t key = static_cast<fakeAscii_t>(event);

    if (g_waitingForKey && down) {
        Item_Bind_HandleKey(g_bindItem, key, down);
        return;
    }

    if (g_editingField && down) {
        if (!Item_TextField_HandleKey(g_editItem, key)) {
            g_editingField = false;
            g_editItem = nullptr;
            return;
        }
        else if (key == fakeAscii_t::A_MOUSE1 || key == fakeAscii_t::A_MOUSE2 || key == fakeAscii_t::A_MOUSE3) {
            // switching fields so reset printed text of edit field
            Leaving_EditField(g_editItem);
            g_editingField = false;
            g_editItem = nullptr;
            Display_MouseMove(nullptr, DC->cursorx, DC->cursory);
        }
        else {
            // the field took the key (left and right move its cursor, Tab, up and down the focus): the menu does not act on
            // it too
            return;
        }
    }

    if (menu == nullptr) {
        return;
    }

    // JLFMOUSE  MPMOVED
    //  see if the mouse is within the window bounds and if so is this a mouse click
    if (down && !Any(menu->window.flags & windowFlags_t::WINDOW_POPUP) && !Rect_ContainsPoint(&menu->window.rect, DC->cursorx, DC->cursory)) {
        static bool inHandleKey = false;
        if (!inHandleKey && (key == fakeAscii_t::A_MOUSE1 || key == fakeAscii_t::A_MOUSE2 || key == fakeAscii_t::A_MOUSE3)) {
            inHandleKey = true;
            Menus_HandleOOBClick(menu, event, down);
            inHandleKey = false;
            return;
        }
    }

    // get the item with focus
    for (i = 0; i < menu->itemCount; i++) {
        if (Any(menu->items[i]->window.flags & windowFlags_t::WINDOW_HASFOCUS)) {
            item = menu->items[i];
            break;
        }
    }

    // Ignore if disabled
    if (item && item->disabled) {
        return;
    }

    if (item != nullptr) {
        if (Item_HandleKey(item, key, down))
        // JLFLISTBOX
        {
            // It is possible for an item to be disable after Item_HandleKey is run (like in Voice Chat)
            if (!item->disabled) {
                Item_Action(item);
            }
            return;
        }
    }

    if (!down) {
        return;
    }

    // Special Data Pad key handling (gotta love the datapad)
    {
        char b[256];
        DC->getBindingBuf(key, b, 256);
        if (Q_stricmp(b, "datapad") == 0) // They hit the datapad key again.
        {
            if ((Q_stricmp(menu->window.name, "datapadMissionMenu") == 0) || (Q_stricmp(menu->window.name, "datapadWeaponsMenu") == 0) ||
                (Q_stricmp(menu->window.name, "datapadForcePowersMenu") == 0) || (Q_stricmp(menu->window.name, "datapadInventoryMenu") == 0)) {
                key = fakeAscii_t::A_ESCAPE; // pop on outta here
            }
        }
    }
    // default handling
    switch (key) {
    case fakeAscii_t::A_F11:
        if (DC->getCVarValue("developer")) {
            debugMode = !debugMode;
        }
        break;

    case fakeAscii_t::A_F12:
        if (DC->getCVarValue("developer")) {
            switch (DC->screenshotFormat) {
            case screenshotFormat_t::SSF_JPEG:
                DC->executeText(cbufExec_t::EXEC_APPEND, "screenshot\n");
                break;
            case screenshotFormat_t::SSF_TGA:
                DC->executeText(cbufExec_t::EXEC_APPEND, "screenshot_tga\n");
                break;
            case screenshotFormat_t::SSF_PNG:
                DC->executeText(cbufExec_t::EXEC_APPEND, "screenshot_png\n");
                break;
            default:
                Q_Println(S_COLOR_YELLOW "Menu_HandleKey[F12]: Unknown screenshot format assigned! This should not happen.");
                break;
            }
        }
        break;
    case fakeAscii_t::A_KP_8:
    case fakeAscii_t::A_CURSOR_UP:
        Menu_Navigate(menu, menu_navigation::Direction::Up);
        break;

    case fakeAscii_t::A_KP_2:
    case fakeAscii_t::A_CURSOR_DOWN:
        Menu_Navigate(menu, menu_navigation::Direction::Down);
        break;

    case fakeAscii_t::A_KP_4:
    case fakeAscii_t::A_CURSOR_LEFT:
        Menu_Navigate(menu, menu_navigation::Direction::Left);
        break;

    case fakeAscii_t::A_KP_6:
    case fakeAscii_t::A_CURSOR_RIGHT:
        Menu_Navigate(menu, menu_navigation::Direction::Right);
        break;

    case fakeAscii_t::A_ESCAPE:
        // the focus Enter gave to a category's rows goes back to its button
        if (Menu_KeyOriginWaits(menu)) {
            Menu_FocusByKey(menu, menu->keyOrigin);
            menu->keyOrigin = nullptr;
            break;
        }
        if (!g_waitingForKey && menu->onESC) {
            itemDef_t it;
            it.parent = menu;
            Item_RunScript(&it, menu->onESC);
        }
        g_waitingForKey = false;
        DC->setCVar("com_waitingForKey", "0");
        break;
    case fakeAscii_t::A_TAB:
        if (UI_KeyIsDown(fakeAscii_t::A_SHIFT) || UI_KeyIsDown(fakeAscii_t::A_SHIFT2)) {
            Menu_SetPrevCursorItem(menu);
        }
        else {
            Menu_SetNextCursorItem(menu);
        }
        break;

    case fakeAscii_t::A_MOUSE1:
    case fakeAscii_t::A_MOUSE2:
        if (item) {
            if (item->type == ITEM_TYPE_TEXT) {
                if (Rect_ContainsPoint(&item->window.rect, DC->cursorx, DC->cursory)) {
                    if (item->action)
                        Item_Action(item);
                    else {
                        if (menu->onAccept) {
                            itemDef_t it;
                            it.parent = menu;
                            Item_RunScript(&it, menu->onAccept);
                        }
                    }
                }
            }
            else if (item->type == ITEM_TYPE_EDITFIELD || item->type == ITEM_TYPE_NUMERICFIELD) {
                if (Rect_ContainsPoint(&item->window.rect, DC->cursorx, DC->cursory)) {
                    Item_Action(item);
                    Item_TextField_StartEditing(item, true);
                    // DC->setOverstrikeMode(true);
                }
            }
            // JLFACCEPT
            //  add new types here as needed
            /* Notes:
                Most controls will use the dpad to move through the selection possibilies.  Buttons are the only exception.
                Buttons will be assumed to all be on one menu together.  If the start or A button is pressed on a control focus, that
                means that the menu is accepted and move onto the next menu.  If the start or A button is pressed on a button focus it
                should just process the action and not support the accept functionality.
            */
            // JLFACCEPT
            else if (item->type == ITEM_TYPE_MULTI || item->type == ITEM_TYPE_YESNO || item->type == ITEM_TYPE_SLIDER) {

                if (Item_HandleAccept(item)) {
                    // Item processed it overriding the menu processing
                    return;
                }
                else if (menu->onAccept) {
                    itemDef_t it;
                    it.parent = menu;
                    Item_RunScript(&it, menu->onAccept);
                }
            }

            // END JLFACCEPT
            else {
                if (Rect_ContainsPoint(&item->window.rect, DC->cursorx, DC->cursory)) {
                    Item_Action(item);
                }
            }
        }
        else if (menu->onAccept) {
            itemDef_t it;
            it.parent = menu;
            Item_RunScript(&it, menu->onAccept);
        }
        break;

    case fakeAscii_t::A_AUX0:
    case fakeAscii_t::A_AUX1:
    case fakeAscii_t::A_AUX2:
    case fakeAscii_t::A_AUX3:
    case fakeAscii_t::A_AUX4:
    case fakeAscii_t::A_AUX5:
    case fakeAscii_t::A_AUX6:
    case fakeAscii_t::A_AUX7:
    case fakeAscii_t::A_AUX8:
    case fakeAscii_t::A_AUX9:
    case fakeAscii_t::A_AUX10:
    case fakeAscii_t::A_AUX11:
    case fakeAscii_t::A_AUX12:
    case fakeAscii_t::A_AUX13:
    case fakeAscii_t::A_AUX14:
    case fakeAscii_t::A_AUX15:
    case fakeAscii_t::A_AUX16:
        break;
    case fakeAscii_t::A_KP_ENTER:
    case fakeAscii_t::A_ENTER:
        if (item) {
            if (item->type == ITEM_TYPE_EDITFIELD || item->type == ITEM_TYPE_NUMERICFIELD) {
                Item_TextField_StartEditing(item, false);
                // DC->setOverstrikeMode(true);
            }
            else if (item->type == ITEM_TYPE_LISTBOX && item->typeData.listbox && item->typeData.listbox->doubleClick) {
                // Enter on a list acts on its chosen row as a double click does: the servers' list joins the server
                Item_RunScript(item, item->typeData.listbox->doubleClick);
            }
            else {
                std::array<bool, MAX_MENUITEMS> shown{};
                for (i = 0; i < menu->itemCount; i++) {
                    shown[i] = Any(menu->items[i]->window.flags & windowFlags_t::WINDOW_VISIBLE);
                }
                std::array<bool, MAX_MENUITEMS> byAction{};
                s_shownByAction = &byAction;
                Item_Action(item);
                s_shownByAction = nullptr;
                Menu_FocusShownRows(menu, item, shown, byAction);
            }
        }
        break;
    default:
        break;
    }
}

void ToWindowCoords(float* x, float* y, windowDef_t* window)
{
    if (window->border != 0) {
        *x += window->borderSize;
        *y += window->borderSize;
    }
    *x += window->rect.x;
    *y += window->rect.y;
}

void Item_SetTextExtents(itemDef_t* item, int* width, int* height, const char* text)
{
    const char* textPtr = (text) ? text : item->text;

    if (textPtr == nullptr) {
        return;
    }

    *width = item->textRect.w;
    *height = item->textRect.h;

    // a text of the string package is measured again when the language changes
    const std::optional<int> language = UI_LanguageCount();
    const bool fromPackage = item->text && item->text[0] == '@';

    // keeps us from computing the widths and heights more than once
    if (*width == 0 || (item->type == ITEM_TYPE_OWNERDRAW && item->textalignment == ITEM_ALIGN_CENTER) ||
        (language && fromPackage && item->asset != *language)) {
        int originalWidth = DC->textWidth(textPtr, item->textscale, item->font);

        if (item->type == ITEM_TYPE_OWNERDRAW && (item->textalignment == ITEM_ALIGN_CENTER || item->textalignment == ITEM_ALIGN_RIGHT)) {
            originalWidth += DC->ownerDrawWidth(item->window.ownerDraw, item->textscale);
        }
        else if (item->type == ITEM_TYPE_EDITFIELD && item->textalignment == ITEM_ALIGN_CENTER && item->cvar) {
            char buff[256];
            DC->getCVarString(item->cvar, buff, 256);
            originalWidth += DC->textWidth(buff, item->textscale, item->font);
        }

        *width = DC->textWidth(textPtr, item->textscale, item->font);
        *height = DC->textHeight(textPtr, item->textscale, item->font);

        item->textRect.w = *width;
        item->textRect.h = *height;
        item->textRect.x = item->textalignx;
        item->textRect.y = item->textaligny;
        if (item->textalignment == ITEM_ALIGN_RIGHT) {
            item->textRect.x = item->textalignx - originalWidth;
        }
        else if (item->textalignment == ITEM_ALIGN_CENTER) {
            item->textRect.x = item->textalignx - originalWidth / 2;
        }

        ToWindowCoords(&item->textRect.x, &item->textRect.y, &item->window);
        if (language && fromPackage) {
            item->asset = *language; // mark language
        }
    }
}

void Item_TextColor(itemDef_t* item, vec4_t* newColor)
{
    vec4_t lowLight;
    const vec4_t greyColor = {.5, .5, .5, 1};
    menuDef_t* parent = (menuDef_t*)item->parent;
    // the text style 1 pulses where the game's menus are written for it
    const bool blinks = TEXTSTYLE_BLINK_SHOWN && item->textStyle == ITEM_TEXTSTYLE_BLINK;

    Fade(&item->window.flags, &item->window.foreColor[3], parent->fadeClamp, &item->window.nextTime, parent->fadeCycle, true, parent->fadeAmount);

    // an automatically wrapped text keeps its colour under the focus
    if (!(item->type == ITEM_TYPE_TEXT && Any(item->window.flags & windowFlags_t::WINDOW_AUTOWRAPPED)) &&
        Any(item->window.flags & windowFlags_t::WINDOW_HASFOCUS)) {
        lowLight[0] = 0.8 * parent->focusColor[0];
        lowLight[1] = 0.8 * parent->focusColor[1];
        lowLight[2] = 0.8 * parent->focusColor[2];
        lowLight[3] = 0.8 * parent->focusColor[3];
        LerpColor(parent->focusColor, lowLight, *newColor, 0.5 + 0.5 * Q_sinf((float)(DC->realTime / PULSE_DIVISOR)));
    }
    else if (blinks && !((DC->realTime / BLINK_DIVISOR) & 1)) {
        lowLight[0] = 0.8 * item->window.foreColor[0];
        lowLight[1] = 0.8 * item->window.foreColor[1];
        lowLight[2] = 0.8 * item->window.foreColor[2];
        lowLight[3] = 0.8 * item->window.foreColor[3];
        LerpColor(item->window.foreColor, lowLight, *newColor, 0.5 + 0.5 * Q_sinf((float)(DC->realTime / PULSE_DIVISOR)));
    }
    else {
        memcpy(newColor, &item->window.foreColor, sizeof(vec4_t));
    }

    if (item->disabled) {
        memcpy(newColor, &parent->disableColor, sizeof(vec4_t));
    }

    // items can be enabled and disabled based on cvars
    if (item->enableCvar && *item->enableCvar && item->cvarTest && *item->cvarTest) {
        if (Any(item->cvarFlags & (itemCvarFlags_t::CVAR_ENABLE | itemCvarFlags_t::CVAR_DISABLE)) &&
            !Item_EnableShowViaCvar(item, itemCvarFlags_t::CVAR_ENABLE)) {
            memcpy(newColor, &parent->disableColor, sizeof(vec4_t));
        }
    }

    // grey while a key is awaited for another item
    if (Any(item->window.flags & windowFlags_t::WINDOW_INACTIVE)) {
        memcpy(newColor, &greyColor, sizeof(vec4_t));
    }
}

void Item_Text_AutoWrapped_Paint(itemDef_t* item)
{
    char text[2048];
    const char *p, *textPtr, *newLinePtr;
    char buff[2048];
    int height, len, textWidth, newLine, newLineWidth;
    float y;
    vec4_t color;

    textWidth = 0;
    newLinePtr = nullptr;

    if (item->text == nullptr) {
        if (item->cvar == nullptr) {
            return;
        }
        else {
            DC->getCVarString(item->cvar, text, sizeof(text));
            textPtr = text;
        }
    }
    else {
        textPtr = item->text;
    }
    if (*textPtr == '@') // string reference
    {
        UI_GetString(&textPtr[1], text);
        textPtr = text;
    }
    if (*textPtr == '\0') {
        return;
    }
    Item_TextColor(item, &color);

    // a line fits in the box by its alignment: right of the text's place, left of it, or on both sides of it
    float lineWidth = item->window.rect.w - item->textalignx;
    if (item->textalignment == ITEM_ALIGN_RIGHT) {
        lineWidth = item->textalignx;
    }
    else if (item->textalignment == ITEM_ALIGN_CENTER) {
        lineWidth = 2 * std::min(item->textalignx, item->window.rect.w - item->textalignx);
    }

    // the lines' count, about, for the clicks that show the next lines
    if (item->value == 0) {
        item->value = (int)(0.5 + (float)DC->textWidth(textPtr, item->textscale, item->font) / item->window.rect.w);
    }
    height = DC->textHeight(textPtr, item->textscale, item->font);
    item->special = 0;

    y = item->textaligny;
    len = 0;
    buff[0] = '\0';
    newLine = 0;
    newLineWidth = 0;
    p = textPtr;
    int line = 1;
    while (1) // findmeste (this will break widechar languages)!
    {
        if (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\0') {
            newLine = len;
            newLinePtr = p + 1;
            newLineWidth = textWidth;
        }
        textWidth = DC->textWidth(buff, item->textscale, item->font);
        if ((newLine && textWidth >= lineWidth) || *p == '\n' || *p == '\0') {
            if (line > item->cursorPos) // scroll
            {
                if (len) {
                    if (item->textalignment == ITEM_ALIGN_LEFT) {
                        item->textRect.x = item->textalignx;
                    }
                    else if (item->textalignment == ITEM_ALIGN_RIGHT) {
                        item->textRect.x = item->textalignx - newLineWidth;
                    }
                    else if (item->textalignment == ITEM_ALIGN_CENTER) {
                        item->textRect.x = item->textalignx - newLineWidth / 2;
                    }
                    item->textRect.y = y;
                    ToWindowCoords(&item->textRect.x, &item->textRect.y, &item->window);
                    //
                    buff[newLine] = '\0';

                    if (*p && y + height + WRAPPED_LINE_GAP > item->window.rect.h - height) {
                        item->special = 1;
                        strcat(buff, "..."); // uhh, let's render some ellipses
                    }

                    DC->drawText(item->textRect.x, item->textRect.y, item->textscale, color, buff, 0, item->textStyle, item->font);
                }
                y += height + WRAPPED_LINE_GAP;
                if (y > item->window.rect.h - height) { // reached the bottom of the box, so stop
                    break;
                }
                len = 0;
            }
            else {
                strcpy(buff, "...");
                len = 3;
            }

            if (*p == '\0') { // end of string
                break;
            }
            //
            p = newLinePtr;
            newLine = 0;
            newLineWidth = 0;
            line++;
        }
        buff[len++] = *p++;
        buff[len] = '\0';
    }
    item->textRect = item->window.rect;
}

void Item_Text_Wrapped_Paint(itemDef_t* item)
{
    char text[1024];
    const char *p, *start, *textPtr;
    char buff[1024];
    int width, height;
    float x, y;
    vec4_t color;

    // now paint the text and/or any optional images
    // default to left

    if (item->text == nullptr) {
        if (item->cvar == nullptr) {
            return;
        }
        else {
            DC->getCVarString(item->cvar, text, sizeof(text));
            textPtr = text;
        }
    }
    else {
        textPtr = item->text;
    }
    if (*textPtr == '@') // string reference
    {
        UI_GetString(&textPtr[1], text);
        textPtr = text;
    }
    if (*textPtr == '\0') {
        return;
    }

    Item_TextColor(item, &color);
    Item_SetTextExtents(item, &width, &height, textPtr);

    x = item->textRect.x;
    y = item->textRect.y;
    start = textPtr;
    p = strchr(textPtr, '\r');
    while (p && *p) {
        strncpy(buff, start, p - start + 1);
        buff[p - start] = '\0';
        DC->drawText(x, y, item->textscale, color, buff, 0, item->textStyle, item->font);
        y += height + WRAPPED_LINE_GAP;
        start += p - start + 1;
        p = strchr(p + 1, '\r');
    }
    DC->drawText(x, y, item->textscale, color, start, 0, item->textStyle, item->font);
}

void Item_Text_Paint(itemDef_t* item)
{
    char text[1024];
    const char* textPtr;
    int height, width;
    vec4_t color;

    if (Any(item->window.flags & windowFlags_t::WINDOW_WRAPPED)) {
        Item_Text_Wrapped_Paint(item);
        return;
    }
    if (Any(item->window.flags & windowFlags_t::WINDOW_AUTOWRAPPED)) {
        Item_Text_AutoWrapped_Paint(item);
        return;
    }

    if (item->text == nullptr) {
        if (item->cvar == nullptr) {
            return;
        }
        else {
            DC->getCVarString(item->cvar, text, sizeof(text));
            textPtr = text;
        }
    }
    else {
        textPtr = item->text;
    }
    if (*textPtr == '@') // string reference
    {
        UI_GetString(&textPtr[1], text);
        textPtr = text;
    }

    // this needs to go here as it sets extents for cvar types as well
    Item_SetTextExtents(item, &width, &height, textPtr);

    if (*textPtr == '\0') {
        return;
    }

    Item_TextColor(item, &color);

    DC->drawText(item->textRect.x, item->textRect.y, item->textscale, color, textPtr, 0, item->textStyle, item->font);

    if (item->text2) // Is there a second line of text?
    {
        textPtr = item->text2;
        if (*textPtr == '@') // string reference
        {
            UI_GetString(&textPtr[1], text);
            textPtr = text;
        }
        Item_TextColor(item, &color);
        DC->drawText(item->textRect.x + item->text2alignx, item->textRect.y + item->text2aligny, item->textscale, color, textPtr, 0, item->textStyle,
                     item->font);
    }
}

void Item_TextField_Paint(itemDef_t* item)
{
    char buff[1024];
    vec4_t newColor, lowLight;
    menuDef_t* parent = (menuDef_t*)item->parent;
    editFieldDef_t* editPtr = item->typeData.edit;

    Item_Text_Paint(item);

    buff[0] = '\0';

    if (item->cvar) {
        DC->getCVarString(item->cvar, buff, sizeof(buff));
        if (buff[0] == '@') // string reference
        {
            UI_GetString(&buff[1], buff);
        }
    }

    if (Any(item->window.flags & windowFlags_t::WINDOW_HASFOCUS)) {
        lowLight[0] = 0.8 * parent->focusColor[0];
        lowLight[1] = 0.8 * parent->focusColor[1];
        lowLight[2] = 0.8 * parent->focusColor[2];
        lowLight[3] = 0.8 * parent->focusColor[3];
        LerpColor(parent->focusColor, lowLight, newColor, 0.5 + 0.5 * Q_sinf((float)(DC->realTime / PULSE_DIVISOR)));
    }
    else {
        memcpy(&newColor, &item->window.foreColor, sizeof(vec4_t));
    }

    const float textX = Item_TextField_TextX(item);
    const char* text = buff + std::clamp(editPtr->paintOffset, 0, static_cast<int>(strlen(buff)));
    DC->drawText(textX, item->textRect.y, item->textscale, newColor, text, static_cast<int>(Item_TextField_Width(item)), item->textStyle, item->font);

    // the editing cursor, blinking twice a second as the console's: a thin bar on the boundary between the characters
    // around it, as tall as the font and a twelfth of that wide on the screen (at least a pixel), centred on its letters
    // (the menus' fonts draw their letters' middle about three quarters of their height below the text's place), or in
    // overstrike mode an underscore under the character after it
    if (Any(item->window.flags & windowFlags_t::WINDOW_HASFOCUS) && g_editingField && !((DC->realTime >> 8) & 1)) {
        char before[1024];
        Q_strncpyz(before, text, std::clamp(item->cursorPos - editPtr->paintOffset, 0, (int)sizeof(before) - 1) + 1);
        const float cursorX = textX + DC->textWidth(before, item->textscale, item->font);

        if (DC->getOverstrikeMode()) {
            DC->drawText(cursorX, item->textRect.y, item->textscale, newColor, "_", 0, item->textStyle, item->font);
        }
        else {
            // its width and its left edge whole pixels of the screen, so that it is drawn as wide as it is
            const float height = DC->textHeight("", item->textscale, item->font);
            const float widthPixels = std::max(1.0f, Q_roundf(height * DC->yscale / 12));
            const float leftPixel = Q_roundf(cursorX * DC->xscale - widthPixels / 2);
            DC->fillRect(leftPixel / DC->xscale, item->textRect.y + 0.25f * height, widthPixels / DC->xscale, height, newColor);
        }
    }
}

void Item_YesNo_Paint(itemDef_t* item)
{
    char sYES[20];
    char sNO[20];
    vec4_t color;
    float value;
    const char* yesnovalue;

    value = (item->cvar) ? DC->getCVarValue(item->cvar) : 0;

#ifdef JK2_MODE
    UI_GetString("MENUS0_YES", sYES);
    UI_GetString("MENUS0_NO", sNO);
#else
    UI_GetString("MENUS_YES", sYES);
    UI_GetString("MENUS_NO", sNO);
#endif

    // JLFYESNO MPMOVED
    if (item->invertYesNo)
        yesnovalue = (value == 0) ? sYES : sNO;
    else
        yesnovalue = (value != 0) ? sYES : sNO;

    Item_TextColor(item, &color);
    if (item->text) {
        Item_Text_Paint(item);
        DC->drawText(item->textRect.x + item->textRect.w + 8, item->textRect.y, item->textscale, color, yesnovalue, 0, item->textStyle, item->font);
    }
    else {
        DC->drawText(item->textRect.x, item->textRect.y, item->textscale, color, yesnovalue, 0, item->textStyle, item->font);
    }
}

void Item_Multi_Paint(itemDef_t* item)
{
    vec4_t color;
    const char* text = "";
    char temp[MAX_STRING_CHARS];

    text = Item_Multi_Setting(item);
    if (*text == '@') // string reference
    {
        UI_GetString(&text[1], temp);
        text = temp;
    }
    // Is is specifying a cvar to get the item name from?
    else if (*text == '*') {
        DC->getCVarString(&text[1], temp, sizeof(temp));
        text = temp;
    }

    Item_TextColor(item, &color);
    if (item->text) {
        Item_Text_Paint(item);
        DC->drawText(item->textRect.x + item->textRect.w + 8, item->textRect.y, item->textscale, color, text, 0, item->textStyle, item->font);
    }
    else {
        // JLF added xoffset
        DC->drawText(item->textRect.x + item->xoffset, item->textRect.y, item->textscale, color, text, 0, item->textStyle, item->font);
    }
}

static std::optional<fakeAscii_t> g_bindKeys[g_bindCount][2];

/*
=================
Controls_GetKeyAssignment
=================
*/
static void Controls_GetKeyAssignment(const char* command, std::optional<fakeAscii_t>* twokeys)
{
    int count;
    fakeAscii_t j;
    char b[256];

    twokeys[0] = twokeys[1] = std::nullopt;
    count = 0;

    for (j = fakeAscii_t::A_NULL; j < fakeAscii_t::MAX_KEYS; j++) {
        DC->getBindingBuf(j, b, sizeof(b));
        if (*b && !Q_stricmp(b, command)) {
            twokeys[count] = j;
            count++;
            if (count == 2)
                break;
        }
    }
}

/*
=================
Controls_GetConfig
=================
*/
void Controls_GetConfig(void)
{
    size_t i;

    // iterate each command, get its numeric binding
    for (i = 0; i < g_bindCount; i++)
        Controls_GetKeyAssignment(g_bindCommands[i], g_bindKeys[i]);
}

/*
=================
Controls_SetConfig
=================
*/
void Controls_SetConfig(void)
{
    size_t i;

    // iterate each command, get its numeric binding
    for (i = 0; i < g_bindCount; i++) {
        if (g_bindKeys[i][0]) {
            DC->setBinding(*g_bindKeys[i][0], g_bindCommands[i]);

            if (g_bindKeys[i][1])
                DC->setBinding(*g_bindKeys[i][1], g_bindCommands[i]);
        }
    }
}

void Controls_SetDefaults(void)
{
    size_t i;

    for (i = 0; i < g_bindCount; i++) {
        g_bindKeys[i][0] = std::nullopt;
        g_bindKeys[i][1] = std::nullopt;
    }
}

int BindingIDFromName(const char* name)
{
    size_t i;

    // iterate each command, set its default binding
    for (i = 0; i < g_bindCount; i++) {
        if (!Q_stricmp(name, g_bindCommands[i]))
            return i;
    }
    return -1;
}

char g_nameBind[96];

void BindingFromName(const char* cvar)
{
    size_t i;
    std::optional<fakeAscii_t> b1, b2;
    char sOR[32];

    // iterate each command, set its default binding
    for (i = 0; i < g_bindCount; i++) {
        if (!Q_stricmp(cvar, g_bindCommands[i])) {
            b2 = g_bindKeys[i][1];
            b1 = g_bindKeys[i][0];
            if (!b1)
                break;

            if (b2) {
                char keyname[2][32];

                DC->keynumToStringBuf(*b1, keyname[0], sizeof(keyname[0]));
                // do NOT do this or it corrupts asian text!!!					Q_strupr(keyname[0]);
                DC->keynumToStringBuf(*b2, keyname[1], sizeof(keyname[1]));
                // do NOT do this or it corrupts asian text!!!					Q_strupr(keyname[1]);

#ifdef JK2_MODE
                UI_GetString("MENUS3_KEYBIND_OR", sOR);
#else
                UI_GetString("MENUS_KEYBIND_OR", sOR);
#endif

                Q_FormatTo(g_nameBind, "{} {} {}", keyname[0], sOR, keyname[1]);
            }
            else {
                DC->keynumToStringBuf(*b1, g_nameBind, sizeof(g_nameBind));
                // do NOT do this or it corrupts asian text!!!					Q_strupr(g_nameBind);
            }
            return;
        }
    }
    Q_strncpyz(g_nameBind, "???", sizeof(g_nameBind));
}

void Item_Slider_Paint(itemDef_t* item)
{
    vec4_t newColor, lowLight;
    float x, y;
    menuDef_t* parent = (menuDef_t*)item->parent;

    if (Any(item->window.flags & windowFlags_t::WINDOW_HASFOCUS)) {
        lowLight[0] = 0.8 * parent->focusColor[0];
        lowLight[1] = 0.8 * parent->focusColor[1];
        lowLight[2] = 0.8 * parent->focusColor[2];
        lowLight[3] = 0.8 * parent->focusColor[3];
        LerpColor(parent->focusColor, lowLight, newColor, 0.5 + 0.5 * Q_sinf((float)(DC->realTime / PULSE_DIVISOR)));
    }
    else {
        memcpy(&newColor, &item->window.foreColor, sizeof(vec4_t));
    }

    y = item->window.rect.y;
    if (item->text) {
        Item_Text_Paint(item);
        x = item->textRect.x + item->textRect.w + 8;
    }
    else {
        x = item->window.rect.x;
    }
    DC->setColor(newColor);
    DC->drawHandlePic(x, y + SLIDER_BAR_Y, SLIDER_WIDTH, SLIDER_HEIGHT, DC->Assets.sliderBar);

    x = Item_Slider_ThumbPosition(item);
    DC->drawHandlePic(x - (SLIDER_THUMB_WIDTH / 2), y + SLIDER_THUMB_Y, SLIDER_THUMB_WIDTH, SLIDER_THUMB_HEIGHT, DC->Assets.sliderThumb);
}

void Item_Bind_Paint(itemDef_t* item)
{
    vec4_t newColor, lowLight;
    float value, textScale, textWidth;
    int textHeight, yAdj, startingXPos;

    menuDef_t* parent = (menuDef_t*)item->parent;

    value = (item->cvar) ? DC->getCVarValue(item->cvar) : 0;

    if (Any(item->window.flags & windowFlags_t::WINDOW_HASFOCUS)) {
        if (g_bindItem == item) {
            lowLight[0] = 0.8f * 1.0f;
            lowLight[1] = 0.8f * 0.0f;
            lowLight[2] = 0.8f * 0.0f;
            lowLight[3] = 0.8f * 1.0f;
        }
        else {
            lowLight[0] = 0.8f * parent->focusColor[0];
            lowLight[1] = 0.8f * parent->focusColor[1];
            lowLight[2] = 0.8f * parent->focusColor[2];
            lowLight[3] = 0.8f * parent->focusColor[3];
        }
        LerpColor(parent->focusColor, lowLight, newColor, 0.5 + 0.5 * Q_sinf((float)(DC->realTime / PULSE_DIVISOR)));
    }
    else {
        Item_TextColor(item, &newColor);
    }

    if (item->text) {
        Item_Text_Paint(item);
        BindingFromName(item->cvar);

        // If the text runs past the limit bring the scale down until it fits.
        textScale = item->textscale;
        textWidth = DC->textWidth(g_nameBind, (float)textScale, item->font);
        startingXPos = (item->textRect.x + item->textRect.w + 8);

        while ((startingXPos + textWidth) >= SCREEN_WIDTH) {
            textScale -= .05f;
            textWidth = DC->textWidth(g_nameBind, (float)textScale, item->font);
        }

        // Try to adjust it's y placement if the scale has changed.
        yAdj = 0;
        if (textScale != item->textscale) {
            textHeight = DC->textHeight(g_nameBind, item->textscale, item->font);
            yAdj = textHeight - DC->textHeight(g_nameBind, textScale, item->font);
        }

        DC->drawText(startingXPos, item->textRect.y + yAdj, textScale, newColor, g_nameBind, 0, item->textStyle, item->font);
    }
    else {
        DC->drawText(item->textRect.x, item->textRect.y, item->textscale, newColor, (value != 0) ? "FIXME 1" : "FIXME 0", 0, item->textStyle, item->font);
    }
}

bool Display_KeyBindPending(void)
{
    return g_waitingForKey;
}

void Item_Bind_Ungrey(itemDef_t* item)
{
    menuDef_t* menu;
    int i;

    menu = (menuDef_t*)item->parent;
    for (i = 0; i < menu->itemCount; ++i) {
        if (menu->items[i] == item) {
            continue;
        }

        menu->items[i]->window.flags &= ~windowFlags_t::WINDOW_INACTIVE;
    }
}

bool Item_Bind_HandleKey(itemDef_t* item, std::optional<fakeAscii_t> key, bool down)
{
    int id;
    int i;
    menuDef_t* menu;

    if (key == fakeAscii_t::A_MOUSE1 && Rect_ContainsPoint(&item->window.rect, DC->cursorx, DC->cursory) && !g_waitingForKey) {
        if (down) {
            g_waitingForKey = true;
            DC->setCVar("com_waitingForKey", "1");
            g_bindItem = item;

            // Set all others in the menu to grey
            menu = (menuDef_t*)item->parent;
            for (i = 0; i < menu->itemCount; ++i) {
                if (menu->items[i] == item) {
                    continue;
                }
                menu->items[i]->window.flags |= windowFlags_t::WINDOW_INACTIVE;
            }
        }
        return true;
    }
    else if (key == fakeAscii_t::A_ENTER && !g_waitingForKey) {
        if (down) {
            g_waitingForKey = true;
            DC->setCVar("com_waitingForKey", "1");
            g_bindItem = item;

            // Set all others in the menu to grey
            menu = (menuDef_t*)item->parent;
            for (i = 0; i < menu->itemCount; ++i) {
                if (menu->items[i] == item) {
                    continue;
                }
                menu->items[i]->window.flags |= windowFlags_t::WINDOW_INACTIVE;
            }
        }
        return true;
    }
    else {
        if (!g_waitingForKey || g_bindItem == nullptr) {
            return false;
        }

        if (!key) {
            return true;
        }

        switch (*key) {
        case fakeAscii_t::A_ESCAPE:
            g_waitingForKey = false;
            DC->setCVar("com_waitingForKey", "0");
            Item_Bind_Ungrey(item);
            return true;

        case fakeAscii_t::A_BACKSPACE:
            id = BindingIDFromName(item->cvar);
            if (id != -1) {
                if (g_bindKeys[id][0])
                    DC->setBinding(*g_bindKeys[id][0], "");

                if (g_bindKeys[id][1])
                    DC->setBinding(*g_bindKeys[id][1], "");

                g_bindKeys[id][0] = std::nullopt;
                g_bindKeys[id][1] = std::nullopt;
            }
            Controls_SetConfig();
            g_waitingForKey = false;
            DC->setCVar("com_waitingForKey", "0");
            g_bindItem = nullptr;
            Item_Bind_Ungrey(item);
            return true;
            break;
        case fakeAscii_t::A_LEFT_SINGLE_QUOTE:
            return true;
        default:
            break;
        }
    }

    // Is the same key being bound to something else?
    if (key) {
        size_t b;

        for (b = 0; b < g_bindCount; b++) {
            if (g_bindKeys[b][1] == key)
                g_bindKeys[b][1] = std::nullopt;

            if (g_bindKeys[b][0] == key) {
                g_bindKeys[b][0] = g_bindKeys[b][1];
                g_bindKeys[b][1] = std::nullopt;
            }
        }
    }

    id = BindingIDFromName(item->cvar);

    if (id != -1) {
        if (!key) {
            if (g_bindKeys[id][0]) {
                DC->setBinding(*g_bindKeys[id][0], "");
                g_bindKeys[id][0] = std::nullopt;
            }
            if (g_bindKeys[id][1]) {
                DC->setBinding(*g_bindKeys[id][1], "");
                g_bindKeys[id][1] = std::nullopt;
            }
        }
        else if (!g_bindKeys[id][0])
            g_bindKeys[id][0] = key;
        else if (g_bindKeys[id][0] != key && !g_bindKeys[id][1])
            g_bindKeys[id][1] = key;
        else {
            DC->setBinding(*g_bindKeys[id][0], "");
            DC->setBinding(*g_bindKeys[id][1], "");
            g_bindKeys[id][0] = key;
            g_bindKeys[id][1] = std::nullopt;
        }
    }

    Controls_SetConfig();
    g_waitingForKey = false;
    DC->setCVar("com_waitingForKey", "0");
    Item_Bind_Ungrey(item);

    return true;
}

// scale the model should we need to
void UI_ScaleModelAxis(refEntity_t* ent)
{
    if (ent->modelScale[0] && ent->modelScale[0] != 1.0f) {
        VectorScale(ent->axis[0], ent->modelScale[0], ent->axis[0]);
        ent->nonNormalizedAxes = true;
    }
    if (ent->modelScale[1] && ent->modelScale[1] != 1.0f) {
        VectorScale(ent->axis[1], ent->modelScale[1], ent->axis[1]);
        ent->nonNormalizedAxes = true;
    }
    if (ent->modelScale[2] && ent->modelScale[2] != 1.0f) {
        VectorScale(ent->axis[2], ent->modelScale[2], ent->axis[2]);
        ent->nonNormalizedAxes = true;
    }
}

#ifndef _CGAME
#endif

void Item_Model_Paint(itemDef_t* item)
{
    float x, y, w, h;
    refdef_t refdef;
    refEntity_t ent;
    vec3_t mins, maxs, origin;
    vec3_t angles;
    modelDef_t* modelPtr = item->typeData.model;

    if (modelPtr == nullptr) {
        return;
    }

#ifndef _CGAME
    // a moves datapad anim is playing
    if (uiInfo.moveAnimTime && (uiInfo.moveAnimTime < uiInfo.uiDC.realTime)) {
        // HACKHACKHACK: check for any multi-part anim sequences, and play the next anim, if needbe
        switch (modelPtr->g2anim) {
        case animNumber_t::BOTH_FORCEWALLREBOUND_FORWARD:
        case animNumber_t::BOTH_FORCEJUMP1:
            ItemParse_model_g2anim_go(item, BG_AnimName(animNumber_t::BOTH_FORCEINAIR1));
            uiInfo.moveAnimTime = UI_SetModelAnim(item, modelPtr->g2anim, true);
            if (!uiInfo.moveAnimTime) {
                uiInfo.moveAnimTime = 500;
            }
            uiInfo.moveAnimTime += uiInfo.uiDC.realTime;
            break;
        case animNumber_t::BOTH_FORCEINAIR1:
            ItemParse_model_g2anim_go(item, BG_AnimName(animNumber_t::BOTH_FORCELAND1));
            uiInfo.moveAnimTime = UI_SetModelAnim(item, modelPtr->g2anim, true);
            uiInfo.moveAnimTime += uiInfo.uiDC.realTime;
            break;
        case animNumber_t::BOTH_FORCEWALLRUNFLIP_START:
            ItemParse_model_g2anim_go(item, BG_AnimName(animNumber_t::BOTH_FORCEWALLRUNFLIP_END));
            uiInfo.moveAnimTime = UI_SetModelAnim(item, modelPtr->g2anim, true);
            uiInfo.moveAnimTime += uiInfo.uiDC.realTime;
            break;
        case animNumber_t::BOTH_FORCELONGLEAP_START:
            ItemParse_model_g2anim_go(item, BG_AnimName(animNumber_t::BOTH_FORCELONGLEAP_LAND));
            uiInfo.moveAnimTime = UI_SetModelAnim(item, modelPtr->g2anim, true);
            uiInfo.moveAnimTime += uiInfo.uiDC.realTime;
            break;
        case animNumber_t::BOTH_KNOCKDOWN3: // on front - into force getup
            Menu_PlaySound(uiInfo.uiDC.Assets.moveJumpSound, sound::Slot::Menu, 0.75f);
            ItemParse_model_g2anim_go(item, BG_AnimName(animNumber_t::BOTH_FORCE_GETUP_F1));
            uiInfo.moveAnimTime = UI_SetModelAnim(item, modelPtr->g2anim, true);
            uiInfo.moveAnimTime += uiInfo.uiDC.realTime;
            break;
        case animNumber_t::BOTH_KNOCKDOWN2: // on back - kick forward getup
            Menu_PlaySound(uiInfo.uiDC.Assets.moveJumpSound, sound::Slot::Menu, 0.75f);
            ItemParse_model_g2anim_go(item, BG_AnimName(animNumber_t::BOTH_GETUP_BROLL_F));
            uiInfo.moveAnimTime = UI_SetModelAnim(item, modelPtr->g2anim, true);
            uiInfo.moveAnimTime += uiInfo.uiDC.realTime;
            break;
        case animNumber_t::BOTH_KNOCKDOWN1: // on back - roll-away
            Menu_PlaySound(uiInfo.uiDC.Assets.moveRollSound, sound::Slot::Menu, 0.75f);
            ItemParse_model_g2anim_go(item, BG_AnimName(animNumber_t::BOTH_GETUP_BROLL_R));
            uiInfo.moveAnimTime = UI_SetModelAnim(item, modelPtr->g2anim, true);
            uiInfo.moveAnimTime += uiInfo.uiDC.realTime;
            break;
        default:
            ItemParse_model_g2anim_go(item, uiInfo.movesBaseAnim);
            UI_SetModelAnim(item, modelPtr->g2anim, true);
            uiInfo.moveAnimTime = 0;
            break;
        }
    }
#endif

    // setup the refdef
    memset(&refdef, 0, sizeof(refdef));

    refdef.rdflags = refdefFlags_t::RDF_NOWORLDMODEL;
    AxisClear(refdef.viewaxis);
    x = item->window.rect.x + 1;
    y = item->window.rect.y + 1;
    w = item->window.rect.w - 2;
    h = item->window.rect.h - 2;

    refdef.x = x * DC->xscale;
    refdef.y = y * DC->yscale;
    refdef.width = w * DC->xscale;
    refdef.height = h * DC->yscale;

    const bool ghoul2 = Any(item->flags & itemModelFlags_t::ITF_G2VALID);
    // a model that is not Ghoul2 drawn with the game's fixed view and turn (Jedi Outcast's logo)
    const bool fixedView = MODEL_FIXED_VIEW && !ghoul2;

    if (ghoul2) { // ghoul2 models don't have bounds, so we have to parse them.
        VectorCopy(modelPtr->g2mins, mins);
        VectorCopy(modelPtr->g2maxs, maxs);

        if (!mins[0] && !mins[1] && !mins[2] && !maxs[0] && !maxs[1] && !maxs[2]) { // we'll use defaults then I suppose.
            VectorSet(mins, -16, -16, -24);
            VectorSet(maxs, 16, 16, 32);
        }
    }
    else {
        DC->modelBounds(item->asset, mins, maxs);
    }

    origin[2] = -0.5 * (mins[2] + maxs[2]);
    origin[1] = 0.5 * (mins[1] + maxs[1]);

    // calculate distance so the model nearly fills the box
    float len = 0.5 * (maxs[2] - mins[2]);
    origin[0] = len / 0.268; // len / tan( fov/2 )

    if (fixedView) {
        refdef.fov_x = 45;
        refdef.fov_y = 45;
    }
    else {
        // the default view from the box's width in the menu's units: 90 degrees across the screen
        refdef.fov_x = (modelPtr->fov_x) ? modelPtr->fov_x : (int)(w / SCREEN_WIDTH * 90.0f);
        refdef.fov_y = (modelPtr->fov_y) ? modelPtr->fov_y : 2.0f * Q_atan2degf(refdef.height, refdef.width / Q_tanpif(refdef.fov_x / 360.0f));
    }

    DC->clearScene();

    refdef.time = DC->realTime;

    // add the model

    memset(&ent, 0, sizeof(ent));

    // use item storage to track
    float curYaw = modelPtr->angle;
    if (fixedView) {
        curYaw = (float)refdef.time / 20.0f;
    }
    else if (modelPtr->rotationSpeed) {
        curYaw += (float)refdef.time / modelPtr->rotationSpeed;
    }
    if (Any(item->flags & itemModelFlags_t::ITF_ISANYSABER) && !Any(item->flags & itemModelFlags_t::ITF_ISCHARACTER)) { // hack to put saber on it's side
        VectorSet(angles, curYaw, 0, 90);
    }
    else {
        VectorSet(angles, 0, curYaw, 0);
    }

    AnglesToAxis(angles, ent.axis);

    if (ghoul2) {
        UI_SetEntityGhoul2(&ent, item);
        ent.radius = 1000;
        ent.customSkin = modelPtr->g2skin;

        VectorCopy(modelPtr->g2scale, ent.modelScale);
        UI_ScaleModelAxis(&ent);
#ifndef _CGAME
        if (Any(item->flags & itemModelFlags_t::ITF_ISCHARACTER)) {
            ent.shaderRGBA[0] = ui_char_color_red.integer;
            ent.shaderRGBA[1] = ui_char_color_green.integer;
            ent.shaderRGBA[2] = ui_char_color_blue.integer;
            ent.shaderRGBA[3] = 255;
            UI_TalkingHead(item);
        }
        if (Any(item->flags & itemModelFlags_t::ITF_ISANYSABER)) { // UGH, draw the saber blade!
            UI_SaberDrawBlades(item, origin, angles);
        }
#endif
    }
    else {
        ent.hModel = item->asset;
    }
    VectorCopy(origin, ent.origin);
    VectorCopy(ent.origin, ent.oldorigin);

    // Set up lighting
    if (fixedView) {
        VectorCopy(refdef.vieworg, ent.lightingOrigin);
        ent.renderfx = renderFxFlags_t::RF_LIGHTING_ORIGIN | renderFxFlags_t::RF_NOSHADOW;
    }
    else {
        // a white light at the camera
        ent.renderfx = renderFxFlags_t::RF_NOSHADOW;
        DC->addLightToScene(refdef.vieworg, 500, 1, 1, 1);
    }

    DC->addRefEntityToScene(&ent);
    DC->renderScene(&refdef);
}

void Item_TextScroll_Paint(itemDef_t* item)
{
    char cvartext[1024];
    float x, y, size, count, thumb;
    int i;
    textScrollDef_t* scrollPtr = item->typeData.textscroll;

    size = item->window.rect.h - 2;

    // Re-arranged this function. Previous version had a plethora of bugs.
    // Still a little iffy - BTO (VV)
    if (item->cvar) {
        DC->getCVarString(item->cvar, cvartext, sizeof(cvartext));
        item->text = cvartext;
    }

    Item_TextScroll_BuildLines(item);
    count = scrollPtr->iLineCount;

    // Draw scroll bar if text goes beyond bottom
    if ((scrollPtr->iLineCount * scrollPtr->lineHeight) > size) {
        // draw scrollbar to right side of the window
        x = item->window.rect.x + item->window.rect.w - SCROLLBAR_SIZE - 1;
        y = item->window.rect.y + 1;
        DC->drawHandlePic(x, y, SCROLLBAR_SIZE, SCROLLBAR_SIZE, DC->Assets.scrollBarArrowUp);
        y += SCROLLBAR_SIZE - 1;

        scrollPtr->endPos = scrollPtr->startPos;
        size = item->window.rect.h - (SCROLLBAR_SIZE * 2);
        DC->drawHandlePic(x, y, SCROLLBAR_SIZE, size + 1, DC->Assets.scrollBar);
        y += size - 1;
        DC->drawHandlePic(x, y, SCROLLBAR_SIZE, SCROLLBAR_SIZE, DC->Assets.scrollBarArrowDown);

        // thumb
        thumb = Item_TextScroll_ThumbDrawPosition(item);
        if (thumb > y - SCROLLBAR_SIZE - 1) {
            thumb = y - SCROLLBAR_SIZE - 1;
        }
        DC->drawHandlePic(x, thumb, SCROLLBAR_SIZE, SCROLLBAR_SIZE, DC->Assets.scrollBarThumb);
    }

    // adjust size for item painting
    size = item->window.rect.h - 2;
    x = item->window.rect.x + item->textalignx + 1;
    y = item->window.rect.y + item->textaligny + 1;

    for (i = scrollPtr->startPos; i < count; i++) {
        const char* text;

        text = scrollPtr->pLines[i];
        if (!text) {
            continue;
        }

        DC->drawText(x + 4, y, item->textscale, item->window.foreColor, text, 0, item->textStyle, item->font);

        size -= scrollPtr->lineHeight;
        if (size < scrollPtr->lineHeight) {
            scrollPtr->drawPadding = scrollPtr->lineHeight - size;
            break;
        }

        scrollPtr->endPos++;
        y += scrollPtr->lineHeight;
    }
}

[[maybe_unused]] constexpr float COLOR_MAX = 255.0f;

// Draw routine for list boxes
void Item_ListBox_Paint(itemDef_t* item)
{
    float x, y, sizeWidth, count, i, i2, sizeHeight, thumb;
    int startPos;
    qhandle_t image;
    qhandle_t optionalImage1, optionalImage2, optionalImage3;
    listBoxDef_t* listPtr = item->typeData.listbox;
    // JLF MPMOVED

    // the listbox is horizontal or vertical and has a fixed size scroll bar going either direction
    // elements are enumerated from the DC and either text or image handles are acquired from the DC as well
    // textscale is used to size the text, textalignx and textaligny are used to size image elements
    // there is no clipping available so only the last completely visible item is painted
    count = DC->feederCount(item->special);

    if (listPtr->startPos > (count ? count - 1 : count)) { // probably changed feeders, so reset
        listPtr->startPos = 0;
    }
    // JLF END
    if (item->cursorPos > (count ? count - 1 : count)) { // probably changed feeders, so reset
        item->cursorPos = (count ? count - 1 : count);
        // NOTE : might consider moving this to any spot in here we change the cursor position
        DC->feederSelection(item->special, item->cursorPos, nullptr);
    }

    // default is vertical if horizontal flag is not here
    if (Any(item->window.flags & windowFlags_t::WINDOW_HORIZONTAL)) {
#ifdef _DEBUG
        const char* text;
#endif

        // JLF new variable (code just indented) MPMOVED
        if (!listPtr->scrollhidden) {
            // draw scrollbar in bottom of the window
            // bar
            if (Item_ListBox_MaxScroll(item) > 0) {
                x = item->window.rect.x + 1;
                y = item->window.rect.y + item->window.rect.h - SCROLLBAR_SIZE - 1;
                DC->drawHandlePic(x, y, SCROLLBAR_SIZE, SCROLLBAR_SIZE, DC->Assets.scrollBarArrowLeft);
                x += SCROLLBAR_SIZE - 1;
                sizeWidth = item->window.rect.w - (SCROLLBAR_SIZE * 2);
                DC->drawHandlePic(x, y, sizeWidth + 1, SCROLLBAR_SIZE, DC->Assets.scrollBar);
                x += sizeWidth - 1;
                DC->drawHandlePic(x, y, SCROLLBAR_SIZE, SCROLLBAR_SIZE, DC->Assets.scrollBarArrowRight);
                // thumb
                thumb = Item_ListBox_ThumbDrawPosition(item); // Item_ListBox_ThumbPosition(item);
                if (thumb > x - SCROLLBAR_SIZE - 1) {
                    thumb = x - SCROLLBAR_SIZE - 1;
                }
                DC->drawHandlePic(thumb, y, SCROLLBAR_SIZE, SCROLLBAR_SIZE, DC->Assets.scrollBarThumb);
            }
            else if (listPtr->startPos > 0) {
                listPtr->startPos = 0;
            }
        }
        // JLF end
        //
        listPtr->endPos = listPtr->startPos;
        sizeWidth = item->window.rect.w - 2;
        // items
        // size contains max available space
        if (listPtr->elementStyle == LISTBOX_IMAGE) {
            // fit = 0;
            x = item->window.rect.x + 1;
            y = item->window.rect.y + 1;
            for (i = listPtr->startPos; i < count; i++) {
                // always draw at least one
                // which may overdraw the box if it is too small for the element
                image = DC->feederItemImage(item->special, i);
                if (image) {
#ifndef _CGAME
                    if (Any(item->window.flags & windowFlags_t::WINDOW_PLAYERCOLOR)) {
                        vec4_t color;

                        color[0] = ui_char_color_red.integer / 255.0f;
                        color[1] = ui_char_color_green.integer / 255.0f;
                        color[2] = ui_char_color_blue.integer / 255.0f;
                        color[3] = 1.0f;
                        DC->setColor(color);
                    }
#endif
                    DC->drawHandlePic(x + 1, y + 1, listPtr->elementWidth - 2, listPtr->elementHeight - 2, image);
                }

                if (i == item->cursorPos) {
                    DC->drawRect(x, y, listPtr->elementWidth - 1, listPtr->elementHeight - 1, item->window.borderSize, item->window.borderColor);
                }

                sizeWidth -= listPtr->elementWidth;
                if (sizeWidth < listPtr->elementWidth) {
                    listPtr->drawPadding = sizeWidth; // listPtr->elementWidth - size;
                    break;
                }
                x += listPtr->elementWidth;
                listPtr->endPos++;
                // fit++;
            }
        }
        else {
            //
        }

#ifdef _DEBUG
        // Show pic name
        text = DC->feederItemText(item->special, item->cursorPos, 0, &optionalImage1, &optionalImage2, &optionalImage3);
        if (text) {
            DC->drawText(item->window.rect.x, item->window.rect.y + item->window.rect.h, item->textscale, item->window.foreColor, text, 0, item->textStyle,
                         item->font);
        }
#endif
    }
    // A vertical list box
    else {
        // JLF new variable (code idented with if)
        if (!listPtr->scrollhidden) {

            // draw scrollbar to right side of the window
            x = item->window.rect.x + item->window.rect.w - SCROLLBAR_SIZE - 1;

            if ((int)item->special == FEEDER_Q3HEADS)
                x -= 2;

            y = item->window.rect.y + 1;
            DC->drawHandlePic(x, y, SCROLLBAR_SIZE, SCROLLBAR_SIZE, DC->Assets.scrollBarArrowUp);
            y += SCROLLBAR_SIZE - 1;

            listPtr->endPos = listPtr->startPos;
            sizeHeight = item->window.rect.h - (SCROLLBAR_SIZE * 2);
            DC->drawHandlePic(x, y, SCROLLBAR_SIZE, sizeHeight + 1, DC->Assets.scrollBar);
            y += sizeHeight - 1;
            DC->drawHandlePic(x, y, SCROLLBAR_SIZE, SCROLLBAR_SIZE, DC->Assets.scrollBarArrowDown);
            // thumb
            thumb = Item_ListBox_ThumbDrawPosition(item); // Item_ListBox_ThumbPosition(item);
            if (thumb > y - SCROLLBAR_SIZE - 1) {
                thumb = y - SCROLLBAR_SIZE - 1;
            }
            DC->drawHandlePic(x, thumb, SCROLLBAR_SIZE, SCROLLBAR_SIZE, DC->Assets.scrollBarThumb);
        }
        // JLF end

        // adjust size for item painting
        sizeWidth = item->window.rect.w - 2;
        sizeHeight = item->window.rect.h - 2;

        if (listPtr->elementStyle == LISTBOX_IMAGE) {
            // Multiple rows and columns (since it's more than twice as wide as an element)
            if (item->window.rect.w > (listPtr->elementWidth * 2)) {
                startPos = listPtr->startPos;
                x = item->window.rect.x + 1;
                y = item->window.rect.y + 1;
                // Next row
                for (i2 = startPos; i2 < count; i2++) {
                    x = item->window.rect.x + 1;
                    sizeWidth = item->window.rect.w - 2;
                    // print a row
                    for (i = startPos; i < count; i++) {
                        // always draw at least one
                        // which may overdraw the box if it is too small for the element
                        image = DC->feederItemImage(item->special, i);
                        if (image) {
#ifndef _CGAME
                            if (Any(item->window.flags & windowFlags_t::WINDOW_PLAYERCOLOR)) {
                                vec4_t color;

                                color[0] = ui_char_color_red.integer / 255.0f;
                                color[1] = ui_char_color_green.integer / 255.0f;
                                color[2] = ui_char_color_blue.integer / 255.0f;
                                color[3] = 1.0f;
                                DC->setColor(color);
                            }
#endif
                            DC->drawHandlePic(x + 1, y + 1, listPtr->elementWidth - 2, listPtr->elementHeight - 2, image);
                        }

                        if (i == item->cursorPos) {
                            DC->drawRect(x, y, listPtr->elementWidth - 1, listPtr->elementHeight - 1, item->window.borderSize, item->window.borderColor);
                        }

                        sizeWidth -= listPtr->elementWidth;
                        if (sizeWidth < listPtr->elementWidth) {
                            listPtr->drawPadding = sizeWidth; // listPtr->elementWidth - size;
                            break;
                        }
                        x += listPtr->elementWidth;
                        listPtr->endPos++;
                    }

                    sizeHeight -= listPtr->elementHeight;
                    if (sizeHeight < listPtr->elementHeight) {
                        listPtr->drawPadding = sizeHeight; // listPtr->elementWidth - size;
                        break;
                    }
                    // NOTE : Is endPos supposed to be valid or not? It was being used as a valid entry but I changed those
                    // few spots that were causing bugs
                    listPtr->endPos++;
                    startPos = listPtr->endPos;
                    y += listPtr->elementHeight;
                }
            }
            // single column
            else {
                x = item->window.rect.x + 1;
                y = item->window.rect.y + 1;
                for (i = listPtr->startPos; i < count; i++) {
                    // always draw at least one
                    // which may overdraw the box if it is too small for the element
                    image = DC->feederItemImage(item->special, i);
                    if (image) {
                        DC->drawHandlePic(x + 1, y + 1, listPtr->elementWidth - 2, listPtr->elementHeight - 2, image);
                    }

                    if (i == item->cursorPos) {
                        DC->drawRect(x, y, listPtr->elementWidth - 1, listPtr->elementHeight - 1, item->window.borderSize, item->window.borderColor);
                    }

                    listPtr->endPos++;
                    sizeHeight -= listPtr->elementHeight;
                    if (sizeHeight < listPtr->elementHeight) {
                        listPtr->drawPadding = listPtr->elementHeight - sizeHeight;
                        break;
                    }
                    y += listPtr->elementHeight;
                    // fit++;
                }
            }
        }
        else {
            menuDef_t* parent = (menuDef_t*)item->parent;
            // a row's text centred in its selection bar: the menus' fonts draw their letters' middle about three quarters of
            // their height below the text's place
            const float textY = listPtr->elementHeight + 2 + listPtr->elementHeight / 2.0f - 0.75f * DC->textHeight("", item->textscale, item->font);

            x = item->window.rect.x + 1;
            y = item->window.rect.y + 1 - listPtr->elementHeight;
            i = listPtr->startPos;

            for (; i < count; i++) {
                const char* text;
                // the chosen row's text in the menu's focus colour
                float* color = (i == item->cursorPos) ? parent->focusColor : item->window.foreColor;

                // always draw at least one
                // which may overdraw the box if it is too small for the element
                if (listPtr->numColumns > 0) {
                    int j;

                    for (j = 0; j < listPtr->numColumns; j++) {
                        char temp[MAX_STRING_CHARS];
                        int imageStartX = listPtr->columnInfo[j].pos;
                        text = DC->feederItemText(item->special, i, j, &optionalImage1, &optionalImage2, &optionalImage3);

                        if (!text) {
                            continue;
                        }

                        if (text[0] == '@') {
                            UI_GetString(&text[1], temp);
                            text = temp;
                        }

                        // a column's text cut at its width in pixels
                        DC->drawText(x + 4 + listPtr->columnInfo[j].pos, y + textY, item->textscale, color, text, listPtr->columnInfo[j].maxChars,
                                     item->textStyle, item->font);

                        if (j < listPtr->numColumns - 1) {
                            imageStartX = listPtr->columnInfo[j + 1].pos;
                        }
                        DC->setColor(nullptr);
                        if (optionalImage3 >= 0) {
                            DC->drawHandlePic(imageStartX - listPtr->elementHeight * 3, y + listPtr->elementHeight + 2, listPtr->elementHeight,
                                              listPtr->elementHeight, optionalImage3);
                        }
                        if (optionalImage2 >= 0) {
                            DC->drawHandlePic(imageStartX - listPtr->elementHeight * 2, y + listPtr->elementHeight + 2, listPtr->elementHeight,
                                              listPtr->elementHeight, optionalImage2);
                        }
                        if (optionalImage1 >= 0) {
                            DC->drawHandlePic(imageStartX - listPtr->elementHeight, y + listPtr->elementHeight + 2, listPtr->elementHeight,
                                              listPtr->elementHeight, optionalImage1);
                        }
                    }
                }
                else {
                    text = DC->feederItemText(item->special, i, 0, &optionalImage1, &optionalImage2, &optionalImage3);
                    if (optionalImage1 >= 0 || optionalImage2 >= 0 || optionalImage3 >= 0) {
                        // DC->drawHandlePic(x + 4 + listPtr->elementHeight, y, listPtr->columnInfo[j].width, listPtr->columnInfo[j].width, optionalImage);
                    }
                    else if (text) {
                        DC->drawText(x + 4, y + textY, item->textscale, color, text, 0, item->textStyle, item->font);
                    }
                }

                if (i == item->cursorPos) {
                    DC->fillRect(x + 2, y + listPtr->elementHeight + 2, item->window.rect.w - SCROLLBAR_SIZE - 4, listPtr->elementHeight,
                                 item->window.outlineColor);
                }

                sizeHeight -= listPtr->elementHeight;
                if (sizeHeight < listPtr->elementHeight) {
                    listPtr->drawPadding = listPtr->elementHeight - sizeHeight;
                    break;
                }
                listPtr->endPos++;
                y += listPtr->elementHeight;
                // fit++;
            }
        }
    }
}

void Item_OwnerDraw_Paint(itemDef_t* item)
{

    if (item == nullptr) {
        return;
    }

    if (DC->ownerDrawItem) {
        vec4_t color, lowLight;
        menuDef_t* parent = (menuDef_t*)item->parent;
        Fade(&item->window.flags, &item->window.foreColor[3], parent->fadeClamp, &item->window.nextTime, parent->fadeCycle, true, parent->fadeAmount);
        memcpy(&color, &item->window.foreColor, sizeof(color));
        if (item->numColors > 0 && DC->getValue) {
            // if the value is within one of the ranges then set color to that, otherwise leave at default
            int i;
            float f = DC->getValue(item->window.ownerDraw);
            for (i = 0; i < item->numColors; i++) {
                if (f >= item->colorRanges[i].low && f <= item->colorRanges[i].high) {
                    memcpy(&color, &item->colorRanges[i].color, sizeof(color));
                    break;
                }
            }
        }

        if (Any(item->window.flags & windowFlags_t::WINDOW_HASFOCUS)) {
            lowLight[0] = 0.8 * parent->focusColor[0];
            lowLight[1] = 0.8 * parent->focusColor[1];
            lowLight[2] = 0.8 * parent->focusColor[2];
            lowLight[3] = 0.8 * parent->focusColor[3];
            LerpColor(parent->focusColor, lowLight, color, 0.5 + 0.5 * Q_sinf((float)(DC->realTime / PULSE_DIVISOR)));
        }
        else if (item->textStyle == ITEM_TEXTSTYLE_BLINK && !((DC->realTime / BLINK_DIVISOR) & 1)) {
            lowLight[0] = 0.8 * item->window.foreColor[0];
            lowLight[1] = 0.8 * item->window.foreColor[1];
            lowLight[2] = 0.8 * item->window.foreColor[2];
            lowLight[3] = 0.8 * item->window.foreColor[3];
            LerpColor(item->window.foreColor, lowLight, color, 0.5 + 0.5 * Q_sinf((float)(DC->realTime / PULSE_DIVISOR)));
        }

        if (item->disabled)
            memcpy(color, parent->disableColor, sizeof(vec4_t));

        if (Any(item->cvarFlags & (itemCvarFlags_t::CVAR_ENABLE | itemCvarFlags_t::CVAR_DISABLE)) &&
            !Item_EnableShowViaCvar(item, itemCvarFlags_t::CVAR_ENABLE))
            memcpy(color, parent->disableColor, sizeof(vec4_t));

        if (item->text) {
            Item_Text_Paint(item);
            if (item->text[0]) {
                // +8 is an offset kludge to properly align owner draw items that have text combined with them
                DC->ownerDrawItem(item->textRect.x + item->textRect.w + 8, item->window.rect.y, item->window.rect.w, item->window.rect.h, 0, item->textaligny,
                                  item->window.ownerDraw, item->window.ownerDrawFlags, item->alignment, item->special, item->textscale, color,
                                  item->window.background, item->textStyle, item->font);
            }
            else {
                DC->ownerDrawItem(item->textRect.x + item->textRect.w, item->window.rect.y, item->window.rect.w, item->window.rect.h, 0, item->textaligny,
                                  item->window.ownerDraw, item->window.ownerDrawFlags, item->alignment, item->special, item->textscale, color,
                                  item->window.background, item->textStyle, item->font);
            }
        }
        else {
            DC->ownerDrawItem(item->window.rect.x, item->window.rect.y, item->window.rect.w, item->window.rect.h, item->textalignx, item->textaligny,
                              item->window.ownerDraw, item->window.ownerDrawFlags, item->alignment, item->special, item->textscale, color,
                              item->window.background, item->textStyle, item->font);
        }
    }
}

static bool Item_Paint(itemDef_t* item, bool bDraw)
{
    int xPos, textWidth;
    vec4_t red;
    menuDef_t* parent;
    red[0] = red[3] = 1;
    red[1] = red[2] = 0;

    if (item == nullptr) {
        return false;
    }

    parent = (menuDef_t*)item->parent;

    if (Any(item->window.flags & windowFlags_t::WINDOW_SCRIPTWAITING)) {
        if (DC->realTime > item->window.delayTime) { // Time has elapsed, resume running whatever script we saved
            item->window.flags &= ~windowFlags_t::WINDOW_SCRIPTWAITING;
            Item_RunScript(item, item->window.delayedScript);
        }
    }

    if (Any(item->window.flags & windowFlags_t::WINDOW_ORBITING)) {
        if (DC->realTime > item->window.nextTime) {
            float rx, ry, c, s, w, h;
            item->window.nextTime = DC->realTime + item->window.offsetTime;
            // translate
            w = item->window.rectClient.w / 2;
            h = item->window.rectClient.h / 2;
            rx = item->window.rectClient.x + w - item->window.rectEffects.x;
            ry = item->window.rectClient.y + h - item->window.rectEffects.y;
            c = Q_cospif(3.0f / 180.0f);
            s = Q_sinpif(3.0f / 180.0f);
            item->window.rectClient.x = (rx * c - ry * s) + item->window.rectEffects.x - w;
            item->window.rectClient.y = (rx * s + ry * c) + item->window.rectEffects.y - h;
            Item_UpdatePosition(item);
        }
    }

    if (Any(item->window.flags & windowFlags_t::WINDOW_INTRANSITION)) {
        if (DC->realTime > item->window.nextTime) {
            int done = 0;
            item->window.nextTime = DC->realTime + item->window.offsetTime;

            // transition the x,y
            if (item->window.rectClient.x == item->window.rectEffects.x) {
                done++;
            }
            else {
                if (item->window.rectClient.x < item->window.rectEffects.x) {
                    item->window.rectClient.x += item->window.rectEffects2.x;
                    if (item->window.rectClient.x > item->window.rectEffects.x) {
                        item->window.rectClient.x = item->window.rectEffects.x;
                        done++;
                    }
                }
                else {
                    item->window.rectClient.x -= item->window.rectEffects2.x;
                    if (item->window.rectClient.x < item->window.rectEffects.x) {
                        item->window.rectClient.x = item->window.rectEffects.x;
                        done++;
                    }
                }
            }

            if (item->window.rectClient.y == item->window.rectEffects.y) {
                done++;
            }
            else {
                if (item->window.rectClient.y < item->window.rectEffects.y) {
                    item->window.rectClient.y += item->window.rectEffects2.y;
                    if (item->window.rectClient.y > item->window.rectEffects.y) {
                        item->window.rectClient.y = item->window.rectEffects.y;
                        done++;
                    }
                }
                else {
                    item->window.rectClient.y -= item->window.rectEffects2.y;
                    if (item->window.rectClient.y < item->window.rectEffects.y) {
                        item->window.rectClient.y = item->window.rectEffects.y;
                        done++;
                    }
                }
            }

            if (item->window.rectClient.w == item->window.rectEffects.w) {
                done++;
            }
            else {
                if (item->window.rectClient.w < item->window.rectEffects.w) {
                    item->window.rectClient.w += item->window.rectEffects2.w;
                    if (item->window.rectClient.w > item->window.rectEffects.w) {
                        item->window.rectClient.w = item->window.rectEffects.w;
                        done++;
                    }
                }
                else {
                    item->window.rectClient.w -= item->window.rectEffects2.w;
                    if (item->window.rectClient.w < item->window.rectEffects.w) {
                        item->window.rectClient.w = item->window.rectEffects.w;
                        done++;
                    }
                }
            }

            if (item->window.rectClient.h == item->window.rectEffects.h) {
                done++;
            }
            else {
                if (item->window.rectClient.h < item->window.rectEffects.h) {
                    item->window.rectClient.h += item->window.rectEffects2.h;
                    if (item->window.rectClient.h > item->window.rectEffects.h) {
                        item->window.rectClient.h = item->window.rectEffects.h;
                        done++;
                    }
                }
                else {
                    item->window.rectClient.h -= item->window.rectEffects2.h;
                    if (item->window.rectClient.h < item->window.rectEffects.h) {
                        item->window.rectClient.h = item->window.rectEffects.h;
                        done++;
                    }
                }
            }

            Item_UpdatePosition(item);

            if (done == 4) {
                item->window.flags &= ~windowFlags_t::WINDOW_INTRANSITION;
            }
        }
    }

#ifdef _TRANS3

    // JLF begin model transition stuff
    if (Any(item->window.flags & windowFlags_t::WINDOW_INTRANSITIONMODEL)) {
        if (item->type == ITEM_TYPE_MODEL) {
            // fields ing modelptr
            //				vec3_t g2mins2, g2maxs2, g2minsEffect, g2maxsEffect;
            //	float fov_x2, fov_y2, fov_Effectx, fov_Effecty;

            modelDef_t* modelptr = item->typeData.model;

            if (DC->realTime > item->window.nextTime) {
                int done = 0;
                item->window.nextTime = DC->realTime + item->window.offsetTime;

                // transition the x,y,z max
                if (modelptr->g2maxs[0] == modelptr->g2maxs2[0]) {
                    done++;
                }
                else {
                    if (modelptr->g2maxs[0] < modelptr->g2maxs2[0]) {
                        modelptr->g2maxs[0] += modelptr->g2maxsEffect[0];
                        if (modelptr->g2maxs[0] > modelptr->g2maxs2[0]) {
                            modelptr->g2maxs[0] = modelptr->g2maxs2[0];
                            done++;
                        }
                    }
                    else {
                        modelptr->g2maxs[0] -= modelptr->g2maxsEffect[0];
                        if (modelptr->g2maxs[0] < modelptr->g2maxs2[0]) {
                            modelptr->g2maxs[0] = modelptr->g2maxs2[0];
                            done++;
                        }
                    }
                }
                // y
                if (modelptr->g2maxs[1] == modelptr->g2maxs2[1]) {
                    done++;
                }
                else {
                    if (modelptr->g2maxs[1] < modelptr->g2maxs2[1]) {
                        modelptr->g2maxs[1] += modelptr->g2maxsEffect[1];
                        if (modelptr->g2maxs[1] > modelptr->g2maxs2[1]) {
                            modelptr->g2maxs[1] = modelptr->g2maxs2[1];
                            done++;
                        }
                    }
                    else {
                        modelptr->g2maxs[1] -= modelptr->g2maxsEffect[1];
                        if (modelptr->g2maxs[1] < modelptr->g2maxs2[1]) {
                            modelptr->g2maxs[1] = modelptr->g2maxs2[1];
                            done++;
                        }
                    }
                }

                // z

                if (modelptr->g2maxs[2] == modelptr->g2maxs2[2]) {
                    done++;
                }
                else {
                    if (modelptr->g2maxs[2] < modelptr->g2maxs2[2]) {
                        modelptr->g2maxs[2] += modelptr->g2maxsEffect[2];
                        if (modelptr->g2maxs[2] > modelptr->g2maxs2[2]) {
                            modelptr->g2maxs[2] = modelptr->g2maxs2[2];
                            done++;
                        }
                    }
                    else {
                        modelptr->g2maxs[2] -= modelptr->g2maxsEffect[2];
                        if (modelptr->g2maxs[2] < modelptr->g2maxs2[2]) {
                            modelptr->g2maxs[2] = modelptr->g2maxs2[2];
                            done++;
                        }
                    }
                }

                // transition the x,y,z min
                if (modelptr->g2mins[0] == modelptr->g2mins2[0]) {
                    done++;
                }
                else {
                    if (modelptr->g2mins[0] < modelptr->g2mins2[0]) {
                        modelptr->g2mins[0] += modelptr->g2minsEffect[0];
                        if (modelptr->g2mins[0] > modelptr->g2mins2[0]) {
                            modelptr->g2mins[0] = modelptr->g2mins2[0];
                            done++;
                        }
                    }
                    else {
                        modelptr->g2mins[0] -= modelptr->g2minsEffect[0];
                        if (modelptr->g2mins[0] < modelptr->g2mins2[0]) {
                            modelptr->g2mins[0] = modelptr->g2mins2[0];
                            done++;
                        }
                    }
                }
                // y
                if (modelptr->g2mins[1] == modelptr->g2mins2[1]) {
                    done++;
                }
                else {
                    if (modelptr->g2mins[1] < modelptr->g2mins2[1]) {
                        modelptr->g2mins[1] += modelptr->g2minsEffect[1];
                        if (modelptr->g2mins[1] > modelptr->g2mins2[1]) {
                            modelptr->g2mins[1] = modelptr->g2mins2[1];
                            done++;
                        }
                    }
                    else {
                        modelptr->g2mins[1] -= modelptr->g2minsEffect[1];
                        if (modelptr->g2mins[1] < modelptr->g2mins2[1]) {
                            modelptr->g2mins[1] = modelptr->g2mins2[1];
                            done++;
                        }
                    }
                }

                // z

                if (modelptr->g2mins[2] == modelptr->g2mins2[2]) {
                    done++;
                }
                else {
                    if (modelptr->g2mins[2] < modelptr->g2mins2[2]) {
                        modelptr->g2mins[2] += modelptr->g2minsEffect[2];
                        if (modelptr->g2mins[2] > modelptr->g2mins2[2]) {
                            modelptr->g2mins[2] = modelptr->g2mins2[2];
                            done++;
                        }
                    }
                    else {
                        modelptr->g2mins[2] -= modelptr->g2minsEffect[2];
                        if (modelptr->g2mins[2] < modelptr->g2mins2[2]) {
                            modelptr->g2mins[2] = modelptr->g2mins2[2];
                            done++;
                        }
                    }
                }

                // fovx
                if (modelptr->fov_x == modelptr->fov_x2) {
                    done++;
                }
                else {
                    if (modelptr->fov_x < modelptr->fov_x2) {
                        modelptr->fov_x += modelptr->fov_Effectx;
                        if (modelptr->fov_x > modelptr->fov_x2) {
                            modelptr->fov_x = modelptr->fov_x2;
                            done++;
                        }
                    }
                    else {
                        modelptr->fov_x -= modelptr->fov_Effectx;
                        if (modelptr->fov_x < modelptr->fov_x2) {
                            modelptr->fov_x = modelptr->fov_x2;
                            done++;
                        }
                    }
                }

                // fovy
                if (modelptr->fov_y == modelptr->fov_y2) {
                    done++;
                }
                else {
                    if (modelptr->fov_y < modelptr->fov_y2) {
                        modelptr->fov_y += modelptr->fov_Effecty;
                        if (modelptr->fov_y > modelptr->fov_y2) {
                            modelptr->fov_y = modelptr->fov_y2;
                            done++;
                        }
                    }
                    else {
                        modelptr->fov_y -= modelptr->fov_Effecty;
                        if (modelptr->fov_y < modelptr->fov_y2) {
                            modelptr->fov_y = modelptr->fov_y2;
                            done++;
                        }
                    }
                }

                if (done == 5) {
                    item->window.flags &= ~windowFlags_t::WINDOW_INTRANSITIONMODEL;
                }
            }
        }
    }
#endif
    // JLF end transition stuff for models

    if (item->window.ownerDrawFlags && DC->ownerDrawVisible) {
        if (!DC->ownerDrawVisible(item->window.ownerDrawFlags)) {
            item->window.flags &= ~windowFlags_t::WINDOW_VISIBLE;
        }
        else {
            item->window.flags |= windowFlags_t::WINDOW_VISIBLE;
        }
    }

    if (item->disabled && item->disabledHidden) {
        return false;
    }

    if (Any(item->cvarFlags & (itemCvarFlags_t::CVAR_SHOW | itemCvarFlags_t::CVAR_HIDE))) {
        if (!Item_EnableShowViaCvar(item, itemCvarFlags_t::CVAR_SHOW)) {
            return false;
        }
    }

    if (Any(item->window.flags & windowFlags_t::WINDOW_TIMEDVISIBLE)) {
    }

    if (!Any(item->window.flags & windowFlags_t::WINDOW_VISIBLE)) {
        return false;
    }

    if (!bDraw) {
        return true;
    }
    // okay to paint
    // JLFMOUSE

    if (Any(item->window.flags & (windowFlags_t::WINDOW_MOUSEOVER | windowFlags_t::WINDOW_MOUSEOVERDISABLED))) {
        // the description, a greyed item's too
        if (item->descText && !Display_KeyBindPending()) {
            // Make DOUBLY sure that this item should have desctext.
            // NOTE : we can't just check the mouse position on this, what if we TABBED
            // to the current menu item -- in that case our mouse isn't over the item.
            // Removing the WINDOW_MOUSEOVER flag just prevents the item's OnExit script from running
            //	if (!Rect_ContainsPoint(&item->window.rect, DC->cursorx, DC->cursory))
            //	{	// It isn't something that should, because it isn't live anymore.
            //		item->window.flags &= ~windowFlags_t::WINDOW_MOUSEOVER;
            //	}
            //	else

            // END JLFMOUSE

            const char* textPtr = item->descText;
            char temp[MAX_STRING_CHARS];
            if (*textPtr == '@') // string reference
            {
                UI_GetString(&textPtr[1], temp);
                textPtr = temp;
            }

            vec4_t color = {1, 1, 1, 1};
            Item_TextColor(item, &color);

            float fDescScale = parent->descScale ? parent->descScale : 1;
            float fDescScaleCopy = fDescScale;
            while (1) {
                // FIXME - add some type of parameter in the menu file like descfont to specify the font for the descriptions for this menu.
                textWidth = DC->textWidth(textPtr, fDescScale, menuFont_t::FONT_SMALL2); //  item->font);

                if (parent->descAlignment == ITEM_ALIGN_RIGHT) {
                    xPos = parent->descX - textWidth; // Right justify
                }
                else if (parent->descAlignment == ITEM_ALIGN_CENTER) {
                    xPos = parent->descX - (textWidth / 2); // Center justify
                }
                else // Left justify
                {
                    xPos = parent->descX;
                }

                if (parent->descAlignment == ITEM_ALIGN_CENTER) {
                    // only this one will auto-shrink the scale until we eventually fit...
                    //
                    if (xPos + textWidth > (SCREEN_WIDTH - 4)) {
                        fDescScale -= 0.001f;
                        continue;
                    }
                }

                // Try to adjust it's y placement if the scale has changed...
                //
                int iYadj = 0;
                if (fDescScale != fDescScaleCopy) {
                    int iOriginalTextHeight = DC->textHeight(textPtr, fDescScaleCopy, menuFont_t::FONT_MEDIUM);
                    iYadj = iOriginalTextHeight - DC->textHeight(textPtr, fDescScale, menuFont_t::FONT_MEDIUM);
                }

                // the menu's style when it writes one, else the item's
                const int style = parent->hasDescTextStyle ? parent->descTextStyle : item->textStyle;
                // FIXME - add some type of parameter in the menu file like descfont to specify the font for the descriptions for this menu.
                DC->drawText(xPos, parent->descY + iYadj, fDescScale, parent->descColor, textPtr, 0, style, menuFont_t::FONT_SMALL2); // item->font);
                break;
            }
        }
    }

    // paint the rect first..
    Window_Paint(&item->window, parent->fadeAmount, parent->fadeClamp, parent->fadeCycle);

    // Print a box showing the extents of the rectangle, when in debug mode
    if (debugMode) {
        vec4_t color;
        color[1] = color[3] = 1;
        color[0] = color[2] = 0;
        DC->drawRect(item->window.rect.x, item->window.rect.y, item->window.rect.w, item->window.rect.h, 1, color);
    }

    // DC->drawRect(item->window.rect.x, item->window.rect.y, item->window.rect.w, item->window.rect.h, 1, red);

    switch (item->type) {
    case ITEM_TYPE_OWNERDRAW:
        Item_OwnerDraw_Paint(item);
        break;
    case ITEM_TYPE_TEXT:
    case ITEM_TYPE_BUTTON:
        Item_Text_Paint(item);
        break;
    case ITEM_TYPE_RADIOBUTTON:
        break;
    case ITEM_TYPE_CHECKBOX:
        break;
    case ITEM_TYPE_EDITFIELD:
    case ITEM_TYPE_NUMERICFIELD:
        Item_TextField_Paint(item);
        break;
    case ITEM_TYPE_COMBO:
        break;
    case ITEM_TYPE_LISTBOX:
        Item_ListBox_Paint(item);
        break;
    case ITEM_TYPE_TEXTSCROLL:
        Item_TextScroll_Paint(item);
        break;
    case ITEM_TYPE_MODEL:
        Item_Model_Paint(item);
        break;
    case ITEM_TYPE_YESNO:
        Item_YesNo_Paint(item);
        break;
    case ITEM_TYPE_MULTI:
        Item_Multi_Paint(item);
        break;
    case ITEM_TYPE_BIND:
        Item_Bind_Paint(item);
        break;
    case ITEM_TYPE_SLIDER:
        Item_Slider_Paint(item);
        break;
    default:
        break;
    }

    // FIXME: this might be bad
    DC->setColor(nullptr);
    return true;
}

void Menu_Init(menuDef_t* menu)
{
    memset(menu, 0, sizeof(menuDef_t));
    menu->cursorItem = -1;

    if (DC) {
        menu->fadeAmount = DC->Assets.fadeAmount;
        menu->fadeClamp = DC->Assets.fadeClamp;
        menu->fadeCycle = DC->Assets.fadeCycle;
    }

    Window_Init(&menu->window);
}

menuDef_t* Menu_GetFocused()
{
    int i;
    for (i = 0; i < menuCount; i++) {
        if (Any(Menus[i].window.flags & windowFlags_t::WINDOW_HASFOCUS) && Any(Menus[i].window.flags & windowFlags_t::WINDOW_VISIBLE)) {
            return &Menus[i];
        }
    }
    return nullptr;
}

void Menu_SetFeederSelection(menuDef_t* menu, int feeder, int index, const char* name)
{
    if (menu == nullptr) {
        if (name == nullptr) {
            menu = Menu_GetFocused();
        }
        else {
            menu = Menus_FindByName(name);
        }
    }

    if (menu) {
        int i;
        for (i = 0; i < menu->itemCount; i++) {
            if (menu->items[i]->special == feeder) {
                if (index == 0) {
                    listBoxDef_t* listPtr = menu->items[i]->typeData.listbox;
                    listPtr->cursorPos = 0;
                    listPtr->startPos = 0;
                }
                menu->items[i]->cursorPos = index;
                DC->feederSelection(menu->items[i]->special, menu->items[i]->cursorPos, nullptr);
                return;
            }
        }
    }
}

bool Menus_AnyFullScreenVisible(void)
{
    int i;
    for (i = 0; i < menuCount; i++) {
        if (Any(Menus[i].window.flags & windowFlags_t::WINDOW_VISIBLE) && Menus[i].fullScreen) {
            return true;
        }
    }
    return false;
}

menuDef_t* Menus_ActivateByName(const char* p)
{
    int i;
    menuDef_t* m = nullptr;
    menuDef_t* focus = Menu_GetFocused();
    for (i = 0; i < menuCount; i++) {
        if (Q_stricmp(Menus[i].window.name, p) == 0) {
            m = &Menus[i];
            Menus_Activate(m);
            if (openMenuCount < MAX_OPEN_MENUS && focus != nullptr) {
                menuStack[openMenuCount++] = focus;
            }
        }
        else {
            Menus[i].window.flags &= ~windowFlags_t::WINDOW_HASFOCUS;
        }
    }

    // a menu the game loads when it is asked for, else a menu no file has: nothing drawn changes
    if (!m && !UI_LoadMissingMenu(p)) {
        Q_DPrintln("Menus_ActivateByName: Unable to find menu \"{}\"", p);
    }
    UI_MenuActivated(p);

    Display_CloseCinematics();
    Menu_HandleMouseMove(m, DC->cursorx, DC->cursory);
    return m;
}

void Item_Init(itemDef_t* item)
{
    // all zero is every member's empty state: ghoul2, the only non-trivial member, is a handle (0: none)
    memset((void*)item, 0, sizeof(itemDef_t));
    item->textscale = 0.55f;
    Window_Init(&item->window);
}

void Menu_HandleMouseMove(menuDef_t* menu, float x, float y)
{
    int i, pass;

    itemDef_t* overItem;
    if (menu == nullptr) {
        return;
    }

    if (!Any(menu->window.flags & (windowFlags_t::WINDOW_VISIBLE | windowFlags_t::WINDOW_FORCED))) {
        return;
    }

    if (itemCapture) {
        // Item_MouseMove(itemCapture, x, y);
        return;
    }

    if (g_waitingForKey || g_editingField) {
        return;
    }

    // among the items that take the focus, the pointer is over one only, the first under it in the file's order: the
    // others under it are left (their glow, their white text), whatever the items' overlap
    itemDef_t* target = nullptr;
    for (i = 0; i < menu->itemCount; i++) {
        if (Rect_ContainsPoint(&menu->items[i]->window.rect, x, y) && Item_TakesFocus(menu->items[i], x, y)) {
            target = menu->items[i];
            break;
        }
    }

    // FIXME: this is the whole issue of focus vs. mouse over..
    // need a better overall solution as i don't like going through everything twice
    for (pass = 0; pass < 2; pass++) {
        for (i = 0; i < menu->itemCount; i++) {
            // turn off focus each item
            // menu->items[i].window.flags &= ~windowFlags_t::WINDOW_HASFOCUS;

            if (!Any(menu->items[i]->window.flags & (windowFlags_t::WINDOW_VISIBLE | windowFlags_t::WINDOW_FORCED))) {
                continue;
            }

            if (Any(menu->items[i]->window.flags & windowFlags_t::WINDOW_INACTIVE)) {
                continue;
            }

            if (menu->items[i]->disabled) {
                continue;
            }

            // items can be enabled and disabled based on cvars: a disabled one under the pointer shows its description, it
            // takes neither the focus nor its mouseEnter script
            if (Any(menu->items[i]->cvarFlags & (itemCvarFlags_t::CVAR_ENABLE | itemCvarFlags_t::CVAR_DISABLE)) &&
                !Item_EnableShowViaCvar(menu->items[i], itemCvarFlags_t::CVAR_ENABLE)) {
                if (pass == 1) {
                    if (Rect_ContainsPoint(&menu->items[i]->window.rect, x, y)) {
                        menu->items[i]->window.flags |= windowFlags_t::WINDOW_MOUSEOVERDISABLED;
                    }
                    else {
                        menu->items[i]->window.flags &= ~windowFlags_t::WINDOW_MOUSEOVERDISABLED;
                    }
                }
                continue;
            }
            menu->items[i]->window.flags &= ~windowFlags_t::WINDOW_MOUSEOVERDISABLED;

            if (Any(menu->items[i]->cvarFlags & (itemCvarFlags_t::CVAR_SHOW | itemCvarFlags_t::CVAR_HIDE)) &&
                !Item_EnableShowViaCvar(menu->items[i], itemCvarFlags_t::CVAR_SHOW)) {
                continue;
            }

            if (Rect_ContainsPoint(&menu->items[i]->window.rect, x, y) && menu->items[i] != target && Item_TakesFocus(menu->items[i], x, y)) {
                if (Any(menu->items[i]->window.flags & windowFlags_t::WINDOW_MOUSEOVER)) {
                    Item_MouseLeave(menu->items[i]);
                    Item_SetMouseOver(menu->items[i], false);
                }
            }
            else if (Rect_ContainsPoint(&menu->items[i]->window.rect, x, y)) {
                if (pass == 1) {
                    overItem = menu->items[i];
                    if (overItem->type == ITEM_TYPE_TEXT && overItem->text) {
                        if (!Rect_ContainsPoint(&overItem->window.rect, x, y)) {
                            continue;
                        }
                    }

                    // if we are over an item
                    if (IsVisible(overItem->window.flags)) {
                        // different one
                        Item_MouseEnter(overItem, x, y);
                        // Item_SetMouseOver(overItem, true);

                        // the item the pointer is over takes the focus
                        if (overItem == target) {
                            Item_SetFocus(overItem, x, y);
                        }
                    }
                }
            }
            else if (Any(menu->items[i]->window.flags & windowFlags_t::WINDOW_MOUSEOVER)) {
                Item_MouseLeave(menu->items[i]);
                Item_SetMouseOver(menu->items[i], false);
            }
        }
    }
}

void Menu_Paint(menuDef_t* menu, bool forcePaint)
{
    int i;

    if (menu == nullptr) {
        return;
    }

    if (Any(menu->window.flags & windowFlags_t::WINDOW_SCRIPTWAITING)) {
        if (DC->realTime > menu->window.delayTime) { // Time has elapsed, resume running whatever script we saved
            itemDef_t item;
            item.parent = menu;
            item.window.flags = windowFlags_t::WINDOW_NONE; // clear before calling RunScript
            menu->window.flags &= ~windowFlags_t::WINDOW_SCRIPTWAITING;
            Item_RunScript(&item, menu->window.delayedScript);

            // Could have hit another delay. Need to hoist from fake item
            if (Any(item.window.flags & windowFlags_t::WINDOW_SCRIPTWAITING)) {
                menu->window.flags |= windowFlags_t::WINDOW_SCRIPTWAITING;
                menu->window.delayedScript = item.window.delayedScript;
                menu->window.delayTime = item.window.delayTime;
            }
        }
    }

    if (!Any(menu->window.flags & windowFlags_t::WINDOW_VISIBLE) && !forcePaint) {
        return;
    }

    if (menu->window.ownerDrawFlags && DC->ownerDrawVisible && !DC->ownerDrawVisible(menu->window.ownerDrawFlags)) {
        return;
    }

    if (forcePaint) {
        menu->window.flags |= windowFlags_t::WINDOW_FORCED;
    }

    // draw the background if necessary
    if (menu->fullScreen) {
        // tinted by the menu's back colour, white without a picture: invisible without a back colour
        DC->setColor(menu->window.backColor);
        if (menu->window.background == 0) {
            menu->window.background = DC->whiteShader;
        }
        DC->drawHandlePic(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, menu->window.background);
        DC->setColor(nullptr);
    }
    else if (menu->window.background) {
        // this allows a background shader without being full screen
        // UI_DrawHandlePic(menu->window.rect.x, menu->window.rect.y, menu->window.rect.w, menu->window.rect.h, menu->backgroundShader);
    }

    // paint the background and or border
    Window_Paint(&menu->window, menu->fadeAmount, menu->fadeClamp, menu->fadeCycle);

    // Loop through all items for the menu and paint them
    int iSlotsVisible = 0;
    for (i = 0; i < menu->itemCount; i++) {
        if (!menu->items[i]->appearanceSlot) {
            Item_Paint(menu->items[i], true);
        }
        else // Timed order of appearance
        {
            if (Item_Paint(menu->items[i], false)) {
                iSlotsVisible++; // It would paint
            }
            if (menu->items[i]->appearanceSlot <= menu->appearanceCnt) {
                Item_Paint(menu->items[i], true);
            }
        }
    }

    if (iSlotsVisible && menu->appearanceTime < DC->realTime && menu->appearanceCnt < menu->itemCount) // Time to show another item
    {
        menu->appearanceTime = DC->realTime + menu->appearanceIncrement;
        menu->appearanceCnt++;
    }

    if (debugMode) {
        vec4_t color;
        color[0] = color[2] = color[3] = 1;
        color[1] = 0;
        DC->drawRect(menu->window.rect.x, menu->window.rect.y, menu->window.rect.w, menu->window.rect.h, 1, color);
    }
}

/*
===============
Item_ValidateTypeData
===============
*/
// the structure of an item's type for its data
static itemDataKind_t Item_DataKind(int type)
{
    switch (type) {
    case ITEM_TYPE_LISTBOX:
        return itemDataKind_t::LISTBOX;
    case ITEM_TYPE_TEXT:
    case ITEM_TYPE_EDITFIELD:
    case ITEM_TYPE_NUMERICFIELD:
    case ITEM_TYPE_YESNO:
    case ITEM_TYPE_BIND:
    case ITEM_TYPE_SLIDER:
        return itemDataKind_t::EDIT;
    case ITEM_TYPE_MULTI:
        return itemDataKind_t::MULTI;
    case ITEM_TYPE_MODEL:
        return itemDataKind_t::MODEL;
    case ITEM_TYPE_TEXTSCROLL:
        return itemDataKind_t::TEXTSCROLL;
    default:
        return itemDataKind_t::NONE;
    }
}

// the item's data made for its type: kept while its type has the same structure (a text item, the type of an item that
// gives none, becoming a field keeps its maxChars), made again when the type changed to one of another structure, the
// data made before left to the menus' memory, which is freed whole; none when the menus' memory is full
void Item_ValidateTypeData(itemDef_t* item)
{
    const itemDataKind_t kind = Item_DataKind(item->type);

    if (item->typeDataKind == kind && (item->typeData.data || kind == itemDataKind_t::NONE)) {
        return;
    }

    size_t size = 0;
    switch (kind) {
    case itemDataKind_t::LISTBOX:
        size = sizeof(listBoxDef_t);
        break;
    case itemDataKind_t::EDIT:
        size = sizeof(editFieldDef_t);
        break;
    case itemDataKind_t::MULTI:
        size = sizeof(multiDef_t);
        break;
    case itemDataKind_t::MODEL:
        size = sizeof(modelDef_t);
        break;
    case itemDataKind_t::TEXTSCROLL:
        size = sizeof(textScrollDef_t);
        break;
    case itemDataKind_t::NONE:
        break;
    }

    item->typeData.data = size > 0 ? UI_Alloc(static_cast<int>(size)) : nullptr;
    item->typeDataKind = item->typeData.data ? kind : itemDataKind_t::NONE;
    if (!item->typeData.data) {
        return;
    }
    memset(item->typeData.data, 0, size);
    if (kind == itemDataKind_t::MODEL) {
        item->typeData.model->g2anim = animNumber_t::ANIM_NONE; // until a model_g2anim names one
    }
}

// the item's data as one structure's, made for its type when needed; null when its type has another structure or none
// (a list's keyword in a text item, a model's in a button)
static bool Item_HasTypeData(itemDef_t* item, itemDataKind_t kind)
{
    Item_ValidateTypeData(item);
    return item->typeDataKind == kind;
}

static listBoxDef_t* Item_ListBoxData(itemDef_t* item)
{
    return Item_HasTypeData(item, itemDataKind_t::LISTBOX) ? item->typeData.listbox : nullptr;
}

static editFieldDef_t* Item_EditData(itemDef_t* item)
{
    return Item_HasTypeData(item, itemDataKind_t::EDIT) ? item->typeData.edit : nullptr;
}

static multiDef_t* Item_MultiData(itemDef_t* item)
{
    return Item_HasTypeData(item, itemDataKind_t::MULTI) ? item->typeData.multi : nullptr;
}

static modelDef_t* Item_ModelData(itemDef_t* item)
{
    return Item_HasTypeData(item, itemDataKind_t::MODEL) ? item->typeData.model : nullptr;
}

static textScrollDef_t* Item_TextScrollData(itemDef_t* item)
{
    return Item_HasTypeData(item, itemDataKind_t::TEXTSCROLL) ? item->typeData.textscroll : nullptr;
}

/*
===============
Keyword Hash
===============
*/

constexpr int KEYWORDHASH_SIZE = 512;

// internal to this file: cgame also links bg_saberLoad.cpp, which defines another keywordHash_s
namespace {
typedef struct keywordHash_s {
    const char* keyword;
    bool (*func)(itemDef_t* item);
    struct keywordHash_s* next;
} keywordHash_t;
} // namespace

static int KeywordHash_Key(const char* keyword)
{
    int hash, i;

    hash = 0;
    for (i = 0; keyword[i] != '\0'; i++) {
        if (keyword[i] >= 'A' && keyword[i] <= 'Z')
            hash += (keyword[i] + ('a' - 'A')) * (119 + i);
        else
            hash += keyword[i] * (119 + i);
    }
    hash = (hash ^ (hash >> 10) ^ (hash >> 20)) & (KEYWORDHASH_SIZE - 1);
    return hash;
}

static void KeywordHash_Add(keywordHash_t* table[], keywordHash_t* key)
{
    int hash;

    hash = KeywordHash_Key(key->keyword);
    /*
        if (table[hash]) {
            int collision = true;
        }
    */
    key->next = table[hash];
    table[hash] = key;
}

static keywordHash_t* KeywordHash_Find(keywordHash_t* table[], const char* keyword)
{
    keywordHash_t* key;
    int hash;

    hash = KeywordHash_Key(keyword);
    for (key = table[hash]; key; key = key->next) {
        if (!Q_stricmp(key->keyword, keyword))
            return key;
    }
    return nullptr;
}

/*
===============
Item Keyword Parse functions
===============
*/

// name <string>
bool ItemParse_name(itemDef_t* item)
{
    if (!PC_ParseStringMem(&item->window.name)) {
        return false;
    }
    return true;
}

// name <string>
bool ItemParse_focusSound(itemDef_t* item)
{
    const char* token;
    if (!PC_ParseString(&token)) {
        return false;
    }
    item->focusSound = DC->sound->Register(token);
    return true;
}

// text <string>
bool ItemParse_text(itemDef_t* item)
{
    if (!PC_ParseStringMem(&item->text)) {
        return false;
    }
    return true;
}

/*
===============
ItemParse_descText
    text <string>
===============
*/
bool ItemParse_descText(itemDef_t* item)
{

    if (!PC_ParseStringMem(&item->descText)) {
        return false;
    }

    return true;
}

/*
===============
ItemParse_text
    text <string>
===============
*/
bool ItemParse_text2(itemDef_t* item)
{

    if (!PC_ParseStringMem(&item->text2)) {
        return false;
    }

    return true;
}

/*
===============
ItemParse_text2alignx
===============
*/
bool ItemParse_text2alignx(itemDef_t* item)
{
    if (!PC_ParseFloat(&item->text2alignx)) {
        return false;
    }
    return true;
}

/*
===============
ItemParse_text2aligny
===============
*/
bool ItemParse_text2aligny(itemDef_t* item)
{
    if (!PC_ParseFloat(&item->text2aligny)) {
        return false;
    }
    return true;
}

// group <string>
bool ItemParse_group(itemDef_t* item)
{
    if (!PC_ParseStringMem(&item->window.group)) {
        return false;
    }
    return true;
}

// Insert the pointer into our chain so we can keep track of it for freeing.
// Remove a ghoul2 pointer from the chain if it's there.
// Called on shutdown, cleans up all the ghoul2 instances laying around.
// asset_model <string>

/*
===============
ItemParse_asset_model
    asset_model <string>
===============
*/
bool ItemParse_asset_model_go(itemDef_t* item, const char* name, int* runTimeLength)
{
    modelDef_t* modelPtr;
    *runTimeLength = 0;
    modelPtr = Item_ModelData(item);
    if (!modelPtr) {
        return false;
    }

    const size_t nameLength = strlen(name);
    if (nameLength >= 4 && !Q_stricmp(&name[nameLength - 4], ".glm")) { // it's a ghoul2 model then
        item->flags &= ~itemModelFlags_t::ITF_G2VALID;
        if (UI_LoadModel(item, name)) {
            item->flags |= itemModelFlags_t::ITF_G2VALID;

            if (modelPtr->g2anim != animNumber_t::ANIM_NONE) { // does the menu request this model be playing an animation?
                *runTimeLength = UI_SetModelAnim(item, modelPtr->g2anim, false);
            }
            if (modelPtr->g2skin) {
                UI_SetModelSkin(item, modelPtr->g2skin); // this is going to set the surfs on/off matching the skin file
            }
        }
    }
    else if (!(item->asset)) { // guess it's just an md3
        item->asset = DC->registerModel(name);
        item->flags &= ~itemModelFlags_t::ITF_G2VALID;
    }
    return true;
}

bool ItemParse_asset_model(itemDef_t* item)
{
    int animRunLength;
    const char* temp;
    Item_ValidateTypeData(item);

    if (!PC_ParseString(&temp)) {
        return false;
    }
    char modelPath[MAX_QPATH];

    // the player's model, from the game's cvar
    if (!Q_stricmp(temp, "ui_char_model")) {
        char charModel[MAX_QPATH];
        DC->getCVarString(CHAR_MODEL_CVAR, charModel, sizeof(charModel));
        Q_FormatTo(modelPath, "models/players/{}/model.glm", charModel);
    }
    else {
        Q_FormatTo(modelPath, "{}", temp);
    }
    return (ItemParse_asset_model_go(item, modelPath, &animRunLength));
}

// asset_shader <string>
bool ItemParse_asset_shader(itemDef_t* item)
{
    const char* token;
    if (!PC_ParseString(&token)) {
        return false;
    }
    item->asset = DC->registerShaderNoMip(token);
    return true;
}

// model_origin <number> <number> <number>
bool ItemParse_model_origin(itemDef_t* item)
{
    modelDef_t* modelPtr;
    modelPtr = Item_ModelData(item);
    if (!modelPtr) {
        return false;
    }

    if (PC_ParseFloat(&modelPtr->origin[0])) {
        if (PC_ParseFloat(&modelPtr->origin[1])) {
            if (PC_ParseFloat(&modelPtr->origin[2])) {
                return true;
            }
        }
    }
    return false;
}

// model_fovx <number>
bool ItemParse_model_fovx(itemDef_t* item)
{
    modelDef_t* modelPtr;
    modelPtr = Item_ModelData(item);
    if (!modelPtr) {
        return false;
    }

    if (!PC_ParseFloat(&modelPtr->fov_x)) {
        return false;
    }
    return true;
}

// model_fovy <number>
bool ItemParse_model_fovy(itemDef_t* item)
{
    modelDef_t* modelPtr;
    modelPtr = Item_ModelData(item);
    if (!modelPtr) {
        return false;
    }

    if (!PC_ParseFloat(&modelPtr->fov_y)) {
        return false;
    }
    return true;
}

// model_rotation <integer>
bool ItemParse_model_rotation(itemDef_t* item)
{
    modelDef_t* modelPtr;
    modelPtr = Item_ModelData(item);
    if (!modelPtr) {
        return false;
    }

    if (!PC_ParseInt(&modelPtr->rotationSpeed)) {
        return false;
    }
    return true;
}

// model_angle <integer>
bool ItemParse_model_angle(itemDef_t* item)
{
    modelDef_t* modelPtr;
    modelPtr = Item_ModelData(item);
    if (!modelPtr) {
        return false;
    }

    if (!PC_ParseInt(&modelPtr->angle)) {
        return false;
    }
    return true;
}

// model_g2mins <number> <number> <number>
bool ItemParse_model_g2mins(itemDef_t* item)
{
    modelDef_t* modelPtr;
    modelPtr = Item_ModelData(item);
    if (!modelPtr) {
        return false;
    }

    if (PC_ParseFloat(&modelPtr->g2mins[0])) {
        if (PC_ParseFloat(&modelPtr->g2mins[1])) {
            if (PC_ParseFloat(&modelPtr->g2mins[2])) {
                return true;
            }
        }
    }
    return false;
}

// model_g2maxs <number> <number> <number>
bool ItemParse_model_g2maxs(itemDef_t* item)
{
    modelDef_t* modelPtr;
    modelPtr = Item_ModelData(item);
    if (!modelPtr) {
        return false;
    }

    if (PC_ParseFloat(&modelPtr->g2maxs[0])) {
        if (PC_ParseFloat(&modelPtr->g2maxs[1])) {
            if (PC_ParseFloat(&modelPtr->g2maxs[2])) {
                return true;
            }
        }
    }
    return false;
}

// model_g2scale <number> <number> <number>
bool ItemParse_model_g2scale(itemDef_t* item)
{
    modelDef_t* modelPtr;
    modelPtr = Item_ModelData(item);
    if (!modelPtr) {
        return false;
    }

    if (PC_ParseFloat(&modelPtr->g2scale[0])) {
        if (PC_ParseFloat(&modelPtr->g2scale[1])) {
            if (PC_ParseFloat(&modelPtr->g2scale[2])) {
                return true;
            }
        }
    }
    return false;
}

bool ItemParse_model_g2skin_go(itemDef_t* item, const char* skinName)
{
    modelDef_t* modelPtr;

    modelPtr = Item_ModelData(item);
    if (!modelPtr) {
        return false;
    }

    if (!skinName || !skinName[0]) { // it was parsed correctly so still return true.
        modelPtr->g2skin = 0;
        if (Any(item->flags & itemModelFlags_t::ITF_G2VALID)) {
            UI_SetModelSkin(item, 0); // turn off custom skin
        }
        return true;
    }

    modelPtr->g2skin = DC->registerSkin(skinName);
    if (Any(item->flags & itemModelFlags_t::ITF_G2VALID)) {
        UI_SetModelSkin(item, modelPtr->g2skin); // this is going to set the surfs on/off matching the skin file
    }

    return true;
}

bool ItemParse_model_g2skin(itemDef_t* item)
{
    const char* skinName;

    if (!PC_ParseString(&skinName)) {
        return false;
    }

    return (ItemParse_model_g2skin_go(item, skinName));
}

// model_g2anim <number>
bool ItemParse_model_g2anim(itemDef_t* item)
{
    const char* animName;

    if (!PC_ParseString(&animName)) {
        return false;
    }

    return ItemParse_model_g2anim_go(item, animName);
}

// model_g2skin <string>
// model_g2anim <number>
bool ItemParse_model_g2anim_go(itemDef_t* item, const char* animName)
{
    modelDef_t* modelPtr;

    modelPtr = Item_ModelData(item);
    if (!modelPtr) {
        return false;
    }

    if (!animName || !animName[0]) { // it was parsed correctly so still return true.
        return true;
    }

    if (const std::optional<animNumber_t> anim = BG_AnimFromName(animName)) { // found it
        modelPtr->g2anim = *anim;
        return true;
    }

    Q_Println("Could not find '{}' in the anim table", animName);
    return true;
}

// Get the cvar, get the values and stuff them in the rect structure.
bool ItemParse_rectcvar(itemDef_t* item)
{
    char cvarBuf[1024];
    const char* holdVal;
    const char* holdBuf;

    // get Cvar name
    const char* token;
    if (!PC_ParseString(&token)) {
        return false;
    }

    // get cvar data
    DC->getCVarString(token, cvarBuf, sizeof(cvarBuf));

    holdBuf = cvarBuf;
    if (String_Parse(&holdBuf, &holdVal)) {
        item->window.rectClient.x = Q_atof(holdVal);
        if (String_Parse(&holdBuf, &holdVal)) {
            item->window.rectClient.y = Q_atof(holdVal);
            if (String_Parse(&holdBuf, &holdVal)) {
                item->window.rectClient.w = Q_atof(holdVal);
                if (String_Parse(&holdBuf, &holdVal)) {
                    item->window.rectClient.h = Q_atof(holdVal);
                    return true;
                }
            }
        }
    }

    // There may be no cvar built for this, and that's okay. . . I guess.
    return true;
}

// rect <rectangle>
bool ItemParse_rect(itemDef_t* item)
{
    if (!PC_ParseRect(&item->window.rectClient)) {
        return false;
    }
    return true;
}

/*
===============
ItemParse_flag
    flag <flag string>
===============
*/
bool ItemParse_flag(itemDef_t* item)
{
    int i;
    const char* tempStr;

    if (!PC_ParseString(&tempStr)) {
        return false;
    }

    i = 0;
    while (itemFlags[i].string) {
        if (Q_stricmp(tempStr, itemFlags[i].string) == 0) {
            item->window.flags |= itemFlags[i].value;
            break;
        }
        i++;
    }

    if (itemFlags[i].string == nullptr) {
        PC_ParseWarning(Q_Format("Unknown item flag value '{}'", tempStr).c_str());
    }

    return true;
}

/*
===============
ItemParse_style
    style <integer>
===============
*/
bool ItemParse_style(itemDef_t* item)
{
    if (!PC_ParseInt(&item->window.style)) {
        Q_Println(S_COLOR_YELLOW "Unknown item style value");
        return false;
    }

    return true;
}

// decoration
bool ItemParse_decoration(itemDef_t* item)
{
    item->window.flags |= windowFlags_t::WINDOW_DECORATION;
    return true;
}

// notselectable: read and left; the keys choose a row in every list, as the mouse does
bool ItemParse_notselectable(itemDef_t* item)
{
    Item_ValidateTypeData(item);
    return true;
}

/*
===============
ItemParse_scrollhidden
    scrollhidden
===============
*/
bool ItemParse_scrollhidden(itemDef_t* item)
{
    listBoxDef_t* listPtr;
    listPtr = Item_ListBoxData(item);

    if (item->type == ITEM_TYPE_LISTBOX && listPtr) {
        listPtr->scrollhidden = true;
    }
    return true;
}

// manually wrapped
bool ItemParse_wrapped(itemDef_t* item)
{
    item->window.flags |= windowFlags_t::WINDOW_WRAPPED;
    return true;
}

// auto wrapped
bool ItemParse_autowrapped(itemDef_t* item)
{
    item->window.flags |= windowFlags_t::WINDOW_AUTOWRAPPED;
    return true;
}

// horizontalscroll
bool ItemParse_horizontalscroll(itemDef_t* item)
{
    item->window.flags |= windowFlags_t::WINDOW_HORIZONTAL;
    return true;
}

/*
===============
ItemParse_type
    type <integer>
===============
*/
bool ItemParse_type(itemDef_t* item)
{
    if (!PC_ParseInt(&item->type)) {
        return false;
    }
    Item_ValidateTypeData(item);
    return true;
}

// elementwidth, used for listbox image elements
// uses textalignx for storage
bool ItemParse_elementwidth(itemDef_t* item)
{
    listBoxDef_t* listPtr;

    listPtr = Item_ListBoxData(item);
    if (!listPtr || !PC_ParseFloat(&listPtr->elementWidth)) {
        return false;
    }
    return true;
}

// elementheight, used for listbox image elements
// uses textaligny for storage
bool ItemParse_elementheight(itemDef_t* item)
{
    listBoxDef_t* listPtr;

    listPtr = Item_ListBoxData(item);
    if (!listPtr || !PC_ParseFloat(&listPtr->elementHeight)) {
        return false;
    }
    return true;
}

// feeder <float>
bool ItemParse_feeder(itemDef_t* item)
{
    if (!PC_ParseFloat(&item->special)) {
        return false;
    }
    return true;
}

// elementtype, used to specify what type of elements a listbox contains
// uses textstyle for storage
bool ItemParse_elementtype(itemDef_t* item)
{
    listBoxDef_t* listPtr;

    listPtr = Item_ListBoxData(item);
    if (!listPtr || !PC_ParseInt(&listPtr->elementStyle)) {
        return false;
    }
    return true;
}

// columns sets a number of columns and an x pos and width per..
bool ItemParse_columns(itemDef_t* item)
{
    int i;
    listBoxDef_t* listPtr;

    listPtr = Item_ListBoxData(item);
    if (listPtr && PC_ParseInt(&listPtr->numColumns)) {
        if (listPtr->numColumns > MAX_LB_COLUMNS) {
            listPtr->numColumns = MAX_LB_COLUMNS;
        }
        for (i = 0; i < listPtr->numColumns; i++) {
            int pos, width, maxChars;

            if (PC_ParseInt(&pos) && PC_ParseInt(&width) && PC_ParseInt(&maxChars)) {
                listPtr->columnInfo[i].pos = pos;
                listPtr->columnInfo[i].width = width;
                listPtr->columnInfo[i].maxChars = maxChars;
            }
            else {
                return false;
            }
        }
    }
    else {
        return false;
    }
    return true;
}

bool ItemParse_border(itemDef_t* item)
{
    if (!PC_ParseInt(&item->window.border)) {
        return false;
    }
    return true;
}

bool ItemParse_bordersize(itemDef_t* item)
{
    if (!PC_ParseFloat(&item->window.borderSize)) {
        return false;
    }
    return true;
}

bool ItemParse_visible(itemDef_t* item)
{
    int i;

    if (!PC_ParseInt(&i)) {
        return false;
    }
    if (i) {
        item->window.flags |= windowFlags_t::WINDOW_VISIBLE;
    }
    return true;
}

bool ItemParse_ownerdraw(itemDef_t* item)
{
    if (!PC_ParseInt(&item->window.ownerDraw)) {
        return false;
    }
    item->type = ITEM_TYPE_OWNERDRAW;
    return true;
}

bool ItemParse_align(itemDef_t* item)
{
    if (!PC_ParseInt(&item->alignment)) {
        return false;
    }
    return true;
}

/*
===============
ItemParse_isCharacter

Sets item flag showing this is a character
===============
*/
bool ItemParse_isCharacter(itemDef_t* item)
{
    int flag;

    if (PC_ParseInt(&flag)) {
        if (flag) {
            item->flags |= itemModelFlags_t::ITF_ISCHARACTER;
        }
        else {
            item->flags &= ~itemModelFlags_t::ITF_ISCHARACTER;
        }
        return true;
    }
    return false;
}

/*
===============
ItemParse_textalign
===============
*/
bool ItemParse_textalign(itemDef_t* item)
{
    if (!PC_ParseInt(&item->textalignment)) {
        Q_Println(S_COLOR_YELLOW "Unknown text alignment value");

        return false;
    }

    return true;
}

bool ItemParse_textalignx(itemDef_t* item)
{
    if (!PC_ParseFloat(&item->textalignx)) {
        return false;
    }
    return true;
}

bool ItemParse_textaligny(itemDef_t* item)
{
    if (!PC_ParseFloat(&item->textaligny)) {
        return false;
    }
    return true;
}

bool ItemParse_textscale(itemDef_t* item)
{
    if (!PC_ParseFloat(&item->textscale)) {
        return false;
    }
    return true;
}

bool ItemParse_textstyle(itemDef_t* item)
{
    if (!PC_ParseInt(&item->textStyle)) {
        return false;
    }
    return true;
}

/*
===============
ItemParse_invertyesno
===============
*/
// JLFYESNO MPMOVED
bool ItemParse_invertyesno(itemDef_t* item)
{
    if (!PC_ParseInt(&item->invertYesNo)) {
        return false;
    }
    return true;
}

/*
===============
ItemParse_xoffset (used for yes/no and multi)
===============
*/
bool ItemParse_xoffset(itemDef_t* item)
{
    if (!PC_ParseInt(&item->xoffset)) {
        return false;
    }
    return true;
}

bool ItemParse_backcolor(itemDef_t* item)
{
    int i;
    float f;

    for (i = 0; i < 4; i++) {
        if (!PC_ParseFloat(&f)) {
            return false;
        }
        item->window.backColor[i] = f;
    }
    return true;
}

bool ItemParse_forecolor(itemDef_t* item)
{
    int i;
    float f;

    for (i = 0; i < 4; i++) {
        if (!PC_ParseFloat(&f)) {
            return false;
        }

        if (f < 0) { // special case for player color
            item->window.flags |= windowFlags_t::WINDOW_PLAYERCOLOR;
            return true;
        }

        item->window.foreColor[i] = f;
        item->window.flags |= windowFlags_t::WINDOW_FORECOLORSET;
    }
    return true;
}

bool ItemParse_bordercolor(itemDef_t* item)
{
    int i;
    float f;

    for (i = 0; i < 4; i++) {
        if (!PC_ParseFloat(&f)) {
            return false;
        }
        item->window.borderColor[i] = f;
    }
    return true;
}

bool ItemParse_outlinecolor(itemDef_t* item)
{
    if (!PC_ParseColor(&item->window.outlineColor)) {
        return false;
    }
    return true;
}

bool ItemParse_background(itemDef_t* item)
{
    const char* token;

    if (!PC_ParseString(&token)) {
        return false;
    }
    item->window.background = DC->registerShaderNoMip(token);
    return true;
}

bool ItemParse_cinematic(itemDef_t* item)
{
    if (!PC_ParseStringMem(&item->window.cinematicName)) {
        return false;
    }
    return true;
}

bool ItemParse_doubleClick(itemDef_t* item)
{
    listBoxDef_t* listPtr;

    listPtr = Item_ListBoxData(item);

    if (!listPtr || !PC_Script_Parse(&listPtr->doubleClick)) {
        return false;
    }
    return true;
}

bool ItemParse_onFocus(itemDef_t* item)
{
    if (!PC_Script_Parse(&item->onFocus)) {
        return false;
    }
    return true;
}

bool ItemParse_leaveFocus(itemDef_t* item)
{
    if (!PC_Script_Parse(&item->leaveFocus)) {
        return false;
    }
    return true;
}

bool ItemParse_mouseEnter(itemDef_t* item)
{
    if (!PC_Script_Parse(&item->mouseEnter)) {
        return false;
    }
    return true;
}

bool ItemParse_mouseExit(itemDef_t* item)
{
    if (!PC_Script_Parse(&item->mouseExit)) {
        return false;
    }
    return true;
}

bool ItemParse_mouseEnterText(itemDef_t* item)
{
    if (!PC_Script_Parse(&item->mouseEnterText)) {
        return false;
    }
    return true;
}

bool ItemParse_mouseExitText(itemDef_t* item)
{
    if (!PC_Script_Parse(&item->mouseExitText)) {
        return false;
    }
    return true;
}

bool ItemParse_action(itemDef_t* item)
{
    if (!PC_Script_Parse(&item->action)) {
        return false;
    }
    return true;
}

bool ItemParse_special(itemDef_t* item)
{
    if (!PC_ParseFloat(&item->special)) {
        return false;
    }
    return true;
}

bool ItemParse_cvarTest(itemDef_t* item)
{
    if (!PC_ParseStringMem(&item->cvarTest)) {
        return false;
    }
    return true;
}

bool ItemParse_cvar(itemDef_t* item)
{
    Item_ValidateTypeData(item);
    if (!PC_ParseStringMem(&item->cvar)) {
        return false;
    }

    switch (item->type) {
    case ITEM_TYPE_EDITFIELD:
    case ITEM_TYPE_NUMERICFIELD:
    case ITEM_TYPE_YESNO:
    case ITEM_TYPE_BIND:
    case ITEM_TYPE_SLIDER:
    case ITEM_TYPE_TEXT: {
        if (item->typeData.edit) {
            item->typeData.edit->minVal = -1;
            item->typeData.edit->maxVal = -1;
            item->typeData.edit->defVal = -1;
        }
        break;
    }
    }
    return true;
}

bool ItemParse_font(itemDef_t* item)
{
    int font;

    if (!PC_ParseInt(&font)) {
        return false;
    }
    item->font = static_cast<menuFont_t>(font);
    return true;
}

bool ItemParse_maxChars(itemDef_t* item)
{
    editFieldDef_t* editPtr;

    editPtr = Item_EditData(item);

    if (!editPtr || !PC_ParseInt(&editPtr->maxChars)) {
        return false;
    }
    return true;
}

// read and left: an edit field shows its text to its right edge, scrolled in pixels so that its cursor stays in view
bool ItemParse_maxPaintChars(itemDef_t* item)
{
    int count;

    return Item_EditData(item) && PC_ParseInt(&count);
}

bool ItemParse_maxLineChars(itemDef_t* item)
{
    textScrollDef_t* scrollPtr;

    scrollPtr = Item_TextScrollData(item);

    if (!scrollPtr || !PC_ParseInt(&scrollPtr->maxLineChars)) {
        return false;
    }
    return true;
}

bool ItemParse_lineHeight(itemDef_t* item)
{
    textScrollDef_t* scrollPtr;
    int height;

    scrollPtr = Item_TextScrollData(item);

    if (!scrollPtr || !PC_ParseInt(&height)) {
        return false;
    }
    scrollPtr->lineHeight = height;
    return true;
}

bool ItemParse_cvarFloat(itemDef_t* item)
{
    editFieldDef_t* editPtr;

    editPtr = Item_EditData(item);

    if (!editPtr)
        return false;

    if (PC_ParseStringMem(&item->cvar) && PC_ParseFloat(&editPtr->defVal) && PC_ParseFloat(&editPtr->minVal) && PC_ParseFloat(&editPtr->maxVal)) {
        // the anisotropic filter's slider ends at the graphics card's maximum
        if (!Q_stricmp(item->cvar, "r_ext_texture_filter_anisotropic")) {
            editPtr->maxVal = UI_MaxAnisotropy();
        }
        return true;
    }
    return false;
}

/*
=================
UI_SetScriptItem
=================
*/
void UI_SetItemVisible(menuDef_t* menu, const char* itemname, bool visible)
{
    itemDef_t* item;
    int j;
    int count = Menu_ItemsMatchingGroup(menu, itemname);

    for (j = 0; j < count; j++) {
        item = Menu_GetMatchingItemByNumber(menu, j, itemname);
        if (item != nullptr) {
            if (visible == true) {
                item->window.flags |= windowFlags_t::WINDOW_VISIBLE;
            }
            else {
                item->window.flags &= ~windowFlags_t::WINDOW_VISIBLE;
            }
        }
    }
}

void UI_SetItemColor(itemDef_t* item, const char* itemname, const char* name, vec4_t color)
{
    itemDef_t* item2;
    int i, j;
    vec4_t* out;
    int count = Menu_ItemsMatchingGroup((menuDef_t*)item->parent, itemname);

    for (j = 0; j < count; j++) {
        item2 = Menu_GetMatchingItemByNumber((menuDef_t*)item->parent, j, itemname);
        if (item2 != nullptr) {
            out = nullptr;
            if (Q_stricmp(name, "backcolor") == 0) {
                out = &item2->window.backColor;
            }
            else if (Q_stricmp(name, "forecolor") == 0) {
                out = &item2->window.foreColor;
                item2->window.flags |= windowFlags_t::WINDOW_FORECOLORSET;
            }
            else if (Q_stricmp(name, "bordercolor") == 0) {
                out = &item2->window.borderColor;
            }

            if (out) {
                for (i = 0; i < 4; i++) {
                    (*out)[i] = color[i];
                }
            }
        }
    }
}

bool ItemParse_cvarStrList(itemDef_t* item)
{
    const char* token;
    multiDef_t* multiPtr;
    int pass;

    multiPtr = Item_MultiData(item);

    if (!multiPtr)
        return false;

    multiPtr->count = 0;
    multiPtr->strDef = true;

    if (!PC_ParseString(&token)) {
        return false;
    }

    // a list the game gives: the player's species, the languages
    if (!Q_stricmp(token, "feeder") && UI_FeederStrList(item, multiPtr)) {
        return true;
    }

    if (*token != '{') {
        return false;
    }

    pass = 0;
    while (1) {
        char* psString;

        if (!PC_ParseStringMem((const char**)&psString)) {
            PC_ParseWarning("end of file inside menu item");
            return false;
        }

        // a normal StringAlloc ptr
        if (psString) {
            if (*psString == '}') {
                return true;
            }

            if (*psString == ',' || *psString == ';') {
                continue;
            }
        }

        if (pass == 0) {
            multiPtr->cvarList[multiPtr->count] = psString;
            pass = 1;
        }
        else {
            multiPtr->cvarStr[multiPtr->count] = psString;
            pass = 0;
            multiPtr->count++;
            if (multiPtr->count >= MAX_MULTI_CVARS) {
                return false;
            }
        }
    }
    return false;
}

bool ItemParse_cvarFloatList(itemDef_t* item)
{
    const char* token;
    multiDef_t* multiPtr;

    multiPtr = Item_MultiData(item);

    if (!multiPtr)
        return false;

    multiPtr->count = 0;
    multiPtr->strDef = false;

    if (!PC_ParseString(&token)) {
        return false;
    }

    if (*token != '{') {
        return false;
    }

    while (1) {
        char* string;

        if (!PC_ParseStringMem((const char**)&string)) {
            PC_ParseWarning("end of file inside menu item");
            return false;
        }

        // a normal StringAlloc ptr
        if (string) {
            if (*string == '}') {
                return true;
            }

            if (*string == ',' || *string == ';') {
                continue;
            }
        }

        multiPtr->cvarList[multiPtr->count] = string;
        if (!PC_ParseFloat(&multiPtr->cvarValue[multiPtr->count])) {
            return false;
        }

        multiPtr->count++;
        if (multiPtr->count >= MAX_MULTI_CVARS) {
            return false;
        }
    }
    return false;
}

bool ItemParse_addColorRange(itemDef_t* item)
{
    colorRangeDef_t color;

    if (PC_ParseFloat(&color.low) && PC_ParseFloat(&color.high) && PC_ParseColor(&color.color)) {
        if (item->numColors < MAX_COLOR_RANGES) {
            memcpy(&item->colorRanges[item->numColors], &color, sizeof(color));
            item->numColors++;
        }
        return true;
    }
    return false;
}

bool ItemParse_ownerdrawFlag(itemDef_t* item)
{
    int i;
    if (!PC_ParseInt(&i)) {
        return false;
    }
    item->window.ownerDrawFlags |= i;
    return true;
}

bool ItemParse_enableCvar(itemDef_t* item)
{
    if (PC_Script_Parse(&item->enableCvar)) {
        item->cvarFlags = itemCvarFlags_t::CVAR_ENABLE;
        return true;
    }
    return false;
}

bool ItemParse_disableCvar(itemDef_t* item)
{
    if (PC_Script_Parse(&item->enableCvar)) {
        item->cvarFlags = itemCvarFlags_t::CVAR_DISABLE;
        return true;
    }
    return false;
}

bool ItemParse_showCvar(itemDef_t* item)
{
    if (PC_Script_Parse(&item->enableCvar)) {
        item->cvarFlags = itemCvarFlags_t::CVAR_SHOW;
        return true;
    }
    return false;
}

bool ItemParse_hideCvar(itemDef_t* item)
{
    if (PC_Script_Parse(&item->enableCvar)) {
        item->cvarFlags = itemCvarFlags_t::CVAR_HIDE;
        return true;
    }
    return false;
}

/*
===============
ItemParse_align
===============
*/
bool ItemParse_Appearance_slot(itemDef_t* item)
{
    if (!PC_ParseInt(&item->appearanceSlot)) {
        return false;
    }
    return true;
}

bool ItemParse_isSaber(itemDef_t* item)
{
#ifndef _CGAME

    int i;

    if (PC_ParseInt(&i)) {
        if (i) {
            item->flags |= itemModelFlags_t::ITF_ISSABER;
            UI_CacheSaberGlowGraphics();
            if (!ui_saber_parms_parsed) {
                UI_SaberLoadParms();
            }
        }
        else {
            item->flags &= ~itemModelFlags_t::ITF_ISSABER;
        }

        return true;
    }
#endif
    return false;
}

bool ItemParse_isSaber2(itemDef_t* item)
{
#ifndef _CGAME
    int i;
    if (PC_ParseInt(&i)) {
        if (i) {
            item->flags |= itemModelFlags_t::ITF_ISSABER2;
            UI_CacheSaberGlowGraphics();
            if (!ui_saber_parms_parsed) {
                UI_SaberLoadParms();
            }
        }
        else {
            item->flags &= ~itemModelFlags_t::ITF_ISSABER2;
        }

        return true;
    }
#endif

    return false;
}

bool ItemParse_accept(itemDef_t* item)
{
    if (!PC_Script_Parse(&item->accept)) {
        return false;
    }
    return true;
}

bool ItemParse_selectionNext(itemDef_t* item)
{
    if (!PC_Script_Parse(&item->selectionNext)) {
        return false;
    }
    return true;
}

bool ItemParse_selectionPrev(itemDef_t* item)
{
    if (!PC_Script_Parse(&item->selectionPrev)) {
        return false;
    }
    return true;
}

bool ItemParse_cvarsubstring(itemDef_t* item)
{
    assert(Any(item->cvarFlags)); // need something set first, then we or in our flag.
    item->cvarFlags |= itemCvarFlags_t::CVAR_SUBSTRING;
    return true;
}

keywordHash_t itemParseKeywords[] = {{"action", ItemParse_action, nullptr},
                                     {"addColorRange", ItemParse_addColorRange, nullptr},
                                     {"align", ItemParse_align, nullptr},
                                     {"autowrapped", ItemParse_autowrapped, nullptr},
                                     {"appearance_slot", ItemParse_Appearance_slot, nullptr},
                                     {"asset_model", ItemParse_asset_model, nullptr},
                                     {"asset_shader", ItemParse_asset_shader, nullptr},
                                     {"backcolor", ItemParse_backcolor, nullptr},
                                     {"background", ItemParse_background, nullptr},
                                     {"border", ItemParse_border, nullptr},
                                     {"bordercolor", ItemParse_bordercolor, nullptr},
                                     {"bordersize", ItemParse_bordersize, nullptr},
                                     {"cinematic", ItemParse_cinematic, nullptr},
                                     {"columns", ItemParse_columns, nullptr},
                                     {"cvar", ItemParse_cvar, nullptr},
                                     {"cvarFloat", ItemParse_cvarFloat, nullptr},
                                     {"cvarFloatList", ItemParse_cvarFloatList, nullptr},
                                     {"cvarStrList", ItemParse_cvarStrList, nullptr},
                                     {"cvarTest", ItemParse_cvarTest, nullptr},
                                     {"desctext", ItemParse_descText, nullptr},
                                     {"decoration", ItemParse_decoration, nullptr},
                                     {"disableCvar", ItemParse_disableCvar, nullptr},
                                     {"doubleclick", ItemParse_doubleClick, nullptr},
                                     {"elementheight", ItemParse_elementheight, nullptr},
                                     {"elementtype", ItemParse_elementtype, nullptr},
                                     {"elementwidth", ItemParse_elementwidth, nullptr},
                                     {"enableCvar", ItemParse_enableCvar, nullptr},
                                     {"feeder", ItemParse_feeder, nullptr},
                                     {"flag", ItemParse_flag, nullptr},
                                     {"focusSound", ItemParse_focusSound, nullptr},
                                     {"font", ItemParse_font, nullptr},
                                     {"forecolor", ItemParse_forecolor, nullptr},
                                     {"group", ItemParse_group, nullptr},
                                     {"hideCvar", ItemParse_hideCvar, nullptr},
                                     {"horizontalscroll", ItemParse_horizontalscroll, nullptr},
                                     {"isCharacter", ItemParse_isCharacter, nullptr},
                                     {"isSaber", ItemParse_isSaber, nullptr},
                                     {"isSaber2", ItemParse_isSaber2, nullptr},
                                     {"leaveFocus", ItemParse_leaveFocus, nullptr},
                                     {"maxChars", ItemParse_maxChars, nullptr},
                                     {"maxPaintChars", ItemParse_maxPaintChars, nullptr},
                                     {"model_angle", ItemParse_model_angle, nullptr},
                                     {"model_fovx", ItemParse_model_fovx, nullptr},
                                     {"model_fovy", ItemParse_model_fovy, nullptr},
                                     {"model_origin", ItemParse_model_origin, nullptr},
                                     {"model_rotation", ItemParse_model_rotation, nullptr},
                                     // rww - g2 begin
                                     {"model_g2mins", ItemParse_model_g2mins, nullptr},
                                     {"model_g2maxs", ItemParse_model_g2maxs, nullptr},
                                     {"model_g2scale", ItemParse_model_g2scale, nullptr},
                                     {"model_g2skin", ItemParse_model_g2skin, nullptr},
                                     {"model_g2anim", ItemParse_model_g2anim, nullptr},
                                     // rww - g2 end
                                     {"mouseEnter", ItemParse_mouseEnter, nullptr},
                                     {"mouseEnterText", ItemParse_mouseEnterText, nullptr},
                                     {"mouseExit", ItemParse_mouseExit, nullptr},
                                     {"mouseExitText", ItemParse_mouseExitText, nullptr},
                                     {"name", ItemParse_name, nullptr},
                                     {"notselectable", ItemParse_notselectable, nullptr},
                                     {"onFocus", ItemParse_onFocus, nullptr},
                                     {"outlinecolor", ItemParse_outlinecolor, nullptr},
                                     {"ownerdraw", ItemParse_ownerdraw, nullptr},
                                     {"ownerdrawFlag", ItemParse_ownerdrawFlag, nullptr},
                                     {"rect", ItemParse_rect, nullptr},
                                     {"rectcvar", ItemParse_rectcvar, nullptr},
                                     {"showCvar", ItemParse_showCvar, nullptr},
                                     {"special", ItemParse_special, nullptr},
                                     {"style", ItemParse_style, nullptr},
                                     {"text", ItemParse_text, nullptr},
                                     {"textalign", ItemParse_textalign, nullptr},
                                     {"textalignx", ItemParse_textalignx, nullptr},
                                     {"textaligny", ItemParse_textaligny, nullptr},
                                     {"textscale", ItemParse_textscale, nullptr},
                                     {"textstyle", ItemParse_textstyle, nullptr},
                                     {"text2", ItemParse_text2, nullptr},
                                     {"text2alignx", ItemParse_text2alignx, nullptr},
                                     {"text2aligny", ItemParse_text2aligny, nullptr},
                                     {"type", ItemParse_type, nullptr},
                                     {"visible", ItemParse_visible, nullptr},
                                     {"wrapped", ItemParse_wrapped, nullptr},

                                     // Text scroll specific
                                     {"maxLineChars", ItemParse_maxLineChars, nullptr},
                                     {"lineHeight", ItemParse_lineHeight, nullptr},
                                     {"invertyesno", ItemParse_invertyesno, nullptr},
                                     // JLF MPMOVED
                                     {"scrollhidden", ItemParse_scrollhidden, nullptr},
                                     {"xoffset		", ItemParse_xoffset, nullptr},
                                     // JLF end
                                     {"accept", ItemParse_accept, nullptr},
                                     {"selectNext", ItemParse_selectionNext, nullptr},
                                     {"selectPrev", ItemParse_selectionPrev, nullptr},
                                     {"cvarSubString", ItemParse_cvarsubstring, nullptr},
                                     {"xoffset", ItemParse_xoffset, nullptr},

                                     {nullptr, nullptr, nullptr}};

keywordHash_t* itemParseKeywordHash[KEYWORDHASH_SIZE];

/*
===============
Item_SetupKeywordHash
===============
*/
void Item_SetupKeywordHash(void)
{
    int i;

    memset(itemParseKeywordHash, 0, sizeof(itemParseKeywordHash));
    for (i = 0; itemParseKeywords[i].keyword; i++) {
        KeywordHash_Add(itemParseKeywordHash, &itemParseKeywords[i]);
    }
}

/*
===============
Item_ApplyHacks
Hacks to fix issues with Team Arena menu scripts
===============
*/
static void Item_ApplyHacks(itemDef_t* item)
{
    // Fix length of favorite address in createfavorite.menu
    if (item->type == ITEM_TYPE_EDITFIELD && item->cvar && !Q_stricmp(item->cvar, "ui_favoriteAddress")) {
        editFieldDef_t* editField = item->typeData.edit;

        // enough to hold an IPv6 address plus null
        if (editField->maxChars < 48) {
            Q_Println("Extended create favorite address edit field length to hold an IPv6 address");
            editField->maxChars = 48;
        }
    }

    if (item->type == ITEM_TYPE_EDITFIELD && item->cvar && (!Q_stricmp(item->cvar, "ui_Name") || !Q_stricmp(item->cvar, "ui_findplayer"))) {
        editFieldDef_t* editField = item->typeData.edit;

        // enough to hold a full player name
        if (editField->maxChars < MAX_NAME_LENGTH) {
            Q_Println("Extended player name field using cvar {} to {} characters", item->cvar, MAX_NAME_LENGTH);
            editField->maxChars = MAX_NAME_LENGTH;
        }
    }

    if (item->type == ITEM_TYPE_MULTI && item->window.name && !Q_stricmp(item->window.name, "voice") && item->cvar && !Q_stricmp(item->cvar, "g_subtitles")) {
        multiDef_t* multiPtr = item->typeData.multi;
        int i;
        bool found = false;
        for (i = 0; i < multiPtr->count; i++) {
            if (multiPtr->cvarValue[i] == 1) {
                found = true;
                break;
            }
        }
        if (!found && multiPtr->count < MAX_MULTI_CVARS) {
#ifdef JK2_MODE
            multiPtr->cvarList[multiPtr->count] = String_Alloc("@MENUS3_ALL_VOICEOVERS");
#else
            multiPtr->cvarList[multiPtr->count] = String_Alloc("@MENUS_ALL_VOICEOVERS");
#endif
            multiPtr->cvarValue[multiPtr->count] = 1;
            multiPtr->count++;
            Q_Println("Extended subtitles field to contain all voiceovers option.");
        }
    }

#ifdef JK2_MODE
    if (item->type == ITEM_TYPE_MULTI && item->window.name && !Q_stricmp(item->window.name, "video_mode") && item->cvar &&
        !Q_stricmp(item->cvar, "r_ext_texture_filter_anisotropic")) {
        item->cvarFlags = itemCvarFlags_t::CVAR_DISABLE;
        item->type = ITEM_TYPE_SLIDER;

        // a slider's data in place of the multiple choice's
        editFieldDef_t* editPtr = Item_EditData(item);
        if (!editPtr) {
            return;
        }
        editPtr->minVal = 0.5f;
        editPtr->maxVal = UI_MaxAnisotropy();
        editPtr->defVal = 1.0f;
        Q_Println("Converted anisotropic filter field to slider.");
    }
#endif
}

/*
===============
Item_Parse
===============
*/
bool Item_Parse(itemDef_t* item)
{
    keywordHash_t* key;
    const char* token;

    if (!PC_ParseString(&token)) {
        return false;
    }

    if (*token != '{') {
        return false;
    }

    while (1) {
        if (!PC_ParseString(&token)) {
            PC_ParseWarning("End of file inside menu item");
            return false;
        }

        if (*token == '}') {
            return true;
        }

        key = KeywordHash_Find(itemParseKeywordHash, token);
        if (!key) {
            PC_ParseWarning(Q_Format("Unknown item keyword '{}'", token).c_str());
            continue;
        }

        if (!key->func(item)) {
            PC_ParseWarning(Q_Format("Couldn't parse item keyword '{}'", key->keyword).c_str());
            return false;
        }
    }
}

static void Item_TextScroll_BuildLines(itemDef_t* item)
{
    // new asian-aware line breaker...  (pasted from elsewhere late @ night, hence aliasing-vars ;-)
    //
    char text[2048];
    textScrollDef_t* scrollPtr = item->typeData.textscroll;
    const char* psText = item->text; // for copy/paste ease
    int iBoxWidth = item->window.rect.w - SCROLLBAR_SIZE - 10;

    // this could probably be simplified now, but it was converted from something else I didn't originally write,
    //	and it works anyway so wtf...
    //
    const char* psCurrentTextReadPos;
    const char* psReadPosAtLineStart;
    const char* psBestLineBreakSrcPos;
    const char* psLastGood_s; // needed if we get a full screen of chars with no punctuation or space (see usage notes)
    bool bIsTrailingPunctuation;
    unsigned int uiLetter;

    if (!psText) {
        return;
    }

    if (*psText == '@') // string reference
    {
        UI_GetString(&psText[1], text);
        psText = text;
    }

    psCurrentTextReadPos = psText;
    psReadPosAtLineStart = psCurrentTextReadPos;
    psBestLineBreakSrcPos = psCurrentTextReadPos;

    scrollPtr->iLineCount = 0;
    memset((char*)scrollPtr->pLines, 0, sizeof(scrollPtr->pLines));

    while (*psCurrentTextReadPos && (scrollPtr->iLineCount < MAX_TEXTSCROLL_LINES)) {
        char sLineForDisplay[2048]; // ott

        // construct a line...
        //
        psCurrentTextReadPos = psReadPosAtLineStart;
        sLineForDisplay[0] = '\0';
        while (*psCurrentTextReadPos) {
            int iAdvanceCount;
            psLastGood_s = psCurrentTextReadPos;

            // read letter...
            //
            uiLetter = DC->AnyLanguage_ReadCharFromString(psCurrentTextReadPos, &iAdvanceCount, &bIsTrailingPunctuation);
            psCurrentTextReadPos += iAdvanceCount;

            // concat onto string so far...
            //
            if (uiLetter == 32 && sLineForDisplay[0] == '\0') {
                psReadPosAtLineStart++;
                continue; // unless it's a space at the start of a line, in which case ignore it.
            }

            if (uiLetter > 255) {
                Q_strcat(sLineForDisplay, sizeof(sLineForDisplay), Q_Format("{:c}{:c}", uiLetter >> 8, uiLetter & 0xFF).c_str());
            }
            else {
                Q_strcat(sLineForDisplay, sizeof(sLineForDisplay), Q_Format("{:c}", uiLetter & 0xFF).c_str());
            }

            if (uiLetter == '\n') {
                // explicit new line...
                //
                sLineForDisplay[strlen(sLineForDisplay) - 1] = '\0'; // kill the CR
                psReadPosAtLineStart = psCurrentTextReadPos;
                psBestLineBreakSrcPos = psCurrentTextReadPos;

                // hack it to fit in with this code...
                //
                scrollPtr->pLines[scrollPtr->iLineCount] = String_Alloc(sLineForDisplay);
                break; // print this line
            }
            else if (DC->textWidth(sLineForDisplay, item->textscale, item->font) >= iBoxWidth) {
                // reached screen edge, so cap off string at bytepos after last good position...
                //
                if (uiLetter > 255 && bIsTrailingPunctuation && !DC->Language_UsesSpaces()) {
                    // Special case, don't consider line breaking if you're on an asian punctuation char of
                    //	a language that doesn't use spaces...
                    //
                }
                else {
                    if (psBestLineBreakSrcPos == psReadPosAtLineStart) {
                        //  aarrrggh!!!!!   we'll only get here is someone has fed in a (probably) garbage string,
                        //		since it doesn't have a single space or punctuation mark right the way across one line
                        //		of the screen.  So far, this has only happened in testing when I hardwired a taiwanese
                        //		string into this function while the game was running in english (which should NEVER happen
                        //		normally).  On the other hand I suppose it's entirely possible that some taiwanese string
                        //		might have no punctuation at all, so...
                        //
                        psBestLineBreakSrcPos = psLastGood_s; // force a break after last good letter
                    }

                    sLineForDisplay[psBestLineBreakSrcPos - psReadPosAtLineStart] = '\0';
                    psReadPosAtLineStart = psCurrentTextReadPos = psBestLineBreakSrcPos;

                    // hack it to fit in with this code...
                    //
                    scrollPtr->pLines[scrollPtr->iLineCount] = String_Alloc(sLineForDisplay);
                    break; // print this line
                }
            }

            // record last-good linebreak pos...  (ie if we've just concat'd a punctuation point (western or asian) or space)
            //
            if (bIsTrailingPunctuation || uiLetter == ' ' || (uiLetter > 255 && !DC->Language_UsesSpaces())) {
                psBestLineBreakSrcPos = psCurrentTextReadPos;
            }
        }

        /// arrgghh, this is gettng horrible now...
        //
        if (scrollPtr->pLines[scrollPtr->iLineCount] == nullptr && strlen(sLineForDisplay)) {
            // then this is the last line and we've just run out of text, no CR, no overflow etc...
            //
            scrollPtr->pLines[scrollPtr->iLineCount] = String_Alloc(sLineForDisplay);
        }

        scrollPtr->iLineCount++;
    }
}

// Item_InitControls
// init's special control types
void Item_InitControls(itemDef_t* item)
{
    if (item == nullptr) {
        return;
    }

    if (item->type == ITEM_TYPE_LISTBOX) {
        listBoxDef_t* listPtr = item->typeData.listbox;
        item->cursorPos = 0;
        if (listPtr) {
            listPtr->cursorPos = 0;
            listPtr->startPos = 0;
            listPtr->endPos = 0;
            listPtr->cursorPos = 0;
        }
    }
}

/*
===============
Menu Keyword Parse functions
===============
*/

bool MenuParse_font(itemDef_t* item)
{
    menuDef_t* menu = (menuDef_t*)item;
    if (!PC_ParseStringMem(&menu->font)) {
        return false;
    }
    if (!DC->Assets.fontRegistered) {
        // DC->registerFont(menu->font, 48, &DC->Assets.textFont);
        DC->Assets.qhMediumFont = DC->RegisterFont(menu->font);
        DC->Assets.fontRegistered = true;
    }
    return true;
}

bool MenuParse_name(itemDef_t* item)
{
    menuDef_t* menu = (menuDef_t*)item;

    if (!PC_ParseStringMem((const char**)&menu->window.name)) {
        return false;
    }

    //	if (Q_stricmp(menu->window.name, "main") == 0)
    //	{
    // default main as having focus
    //		menu->window.flags |= windowFlags_t::WINDOW_HASFOCUS;
    //	}
    return true;
}

bool MenuParse_fullscreen(itemDef_t* item)
{
    menuDef_t* menu = (menuDef_t*)item;
    int fullScreen;

    if (!PC_ParseInt(&fullScreen)) {
        return false;
    }
    menu->fullScreen = fullScreen != 0;
    return true;
}

bool MenuParse_rect(itemDef_t* item)
{
    menuDef_t* menu = (menuDef_t*)item;
    if (!PC_ParseRect(&menu->window.rect)) {
        return false;
    }
    return true;
}

/*
=================
MenuParse_style
=================
*/
bool MenuParse_style(itemDef_t* item)
{
    menuDef_t* menu = (menuDef_t*)item;

    if (!PC_ParseInt(&menu->window.style)) {
        Q_Println(S_COLOR_YELLOW "Unknown menu style value");
        return false;
    }

    return true;
}

bool MenuParse_visible(itemDef_t* item)
{
    int i;
    menuDef_t* menu = (menuDef_t*)item;

    if (!PC_ParseInt(&i)) {
        return false;
    }
    if (i) {
        menu->window.flags |= windowFlags_t::WINDOW_VISIBLE;
    }
    return true;
}

bool MenuParse_onOpen(itemDef_t* item)
{
    menuDef_t* menu = (menuDef_t*)item;
    if (!PC_Script_Parse(&menu->onOpen)) {
        return false;
    }
    return true;
}

bool MenuParse_onClose(itemDef_t* item)
{
    menuDef_t* menu = (menuDef_t*)item;
    if (!PC_Script_Parse(&menu->onClose)) {
        return false;
    }
    return true;
}

// JLFACCEPT MPMOVED
/*
=================
MenuParse_onAccept
=================
*/
bool MenuParse_onAccept(itemDef_t* item)
{
    menuDef_t* menu = (menuDef_t*)item;

    if (!PC_Script_Parse(&menu->onAccept)) {
        return false;
    }
    return true;
}

bool MenuParse_onESC(itemDef_t* item)
{
    menuDef_t* menu = (menuDef_t*)item;
    if (!PC_Script_Parse(&menu->onESC)) {
        return false;
    }
    return true;
}

bool MenuParse_border(itemDef_t* item)
{
    menuDef_t* menu = (menuDef_t*)item;
    if (!PC_ParseInt(&menu->window.border)) {
        return false;
    }
    return true;
}

bool MenuParse_borderSize(itemDef_t* item)
{
    menuDef_t* menu = (menuDef_t*)item;
    if (!PC_ParseFloat(&menu->window.borderSize)) {
        return false;
    }
    return true;
}

bool MenuParse_backcolor(itemDef_t* item)
{
    int i;
    float f;
    menuDef_t* menu = (menuDef_t*)item;

    for (i = 0; i < 4; i++) {
        if (!PC_ParseFloat(&f)) {
            return false;
        }
        menu->window.backColor[i] = f;
    }
    return true;
}

/*
=================
MenuParse_descAlignment
=================
*/
bool MenuParse_descAlignment(itemDef_t* item)
{
    menuDef_t* menu = (menuDef_t*)item;

    if (!PC_ParseInt(&menu->descAlignment)) {
        Q_Println(S_COLOR_YELLOW "Unknown desc alignment value");
        return false;
    }

    return true;
}

/*
=================
MenuParse_descX
=================
*/
bool MenuParse_descX(itemDef_t* item)
{
    menuDef_t* menu = (menuDef_t*)item;

    if (!PC_ParseInt(&menu->descX)) {
        return false;
    }
    return true;
}

/*
=================
MenuParse_descY
=================
*/
bool MenuParse_descY(itemDef_t* item)
{
    menuDef_t* menu = (menuDef_t*)item;

    if (!PC_ParseInt(&menu->descY)) {
        return false;
    }
    return true;
}

/*
=================
MenuParse_descScale
=================
*/
bool MenuParse_descScale(itemDef_t* item)
{
    menuDef_t* menu = (menuDef_t*)item;

    if (!PC_ParseFloat(&menu->descScale)) {
        return false;
    }
    return true;
}

/*
=================
MenuParse_descColor
=================
*/
bool MenuParse_descColor(itemDef_t* item)
{
    int i;
    float f;
    menuDef_t* menu = (menuDef_t*)item;

    for (i = 0; i < 4; i++) {
        if (!PC_ParseFloat(&f)) {
            return false;
        }
        menu->descColor[i] = f;
    }
    return true;
}

bool MenuParse_forecolor(itemDef_t* item)
{
    int i;
    float f;
    menuDef_t* menu = (menuDef_t*)item;

    for (i = 0; i < 4; i++) {
        if (!PC_ParseFloat(&f)) {
            return false;
        }
        if (f < 0) { // special case for player color
            menu->window.flags |= windowFlags_t::WINDOW_PLAYERCOLOR;
            return true;
        }
        menu->window.foreColor[i] = f;
        menu->window.flags |= windowFlags_t::WINDOW_FORECOLORSET;
    }
    return true;
}

bool MenuParse_bordercolor(itemDef_t* item)
{
    int i;
    float f;
    menuDef_t* menu = (menuDef_t*)item;

    for (i = 0; i < 4; i++) {
        if (!PC_ParseFloat(&f)) {
            return false;
        }
        menu->window.borderColor[i] = f;
    }
    return true;
}

bool MenuParse_focuscolor(itemDef_t* item)
{
    int i;
    float f;
    menuDef_t* menu = (menuDef_t*)item;

    for (i = 0; i < 4; i++) {
        if (!PC_ParseFloat(&f)) {
            return false;
        }
        menu->focusColor[i] = f;
    }
    return true;
}

bool MenuParse_disablecolor(itemDef_t* item)
{
    int i;
    float f;
    menuDef_t* menu = (menuDef_t*)item;
    for (i = 0; i < 4; i++) {
        if (!PC_ParseFloat(&f)) {
            return false;
        }
        menu->disableColor[i] = f;
    }
    return true;
}

bool MenuParse_outlinecolor(itemDef_t* item)
{
    menuDef_t* menu = (menuDef_t*)item;
    if (!PC_ParseColor(&menu->window.outlineColor)) {
        return false;
    }
    return true;
}

bool MenuParse_background(itemDef_t* item)
{
    const char* token;
    menuDef_t* menu = (menuDef_t*)item;

    if (!PC_ParseString(&token)) {
        return false;
    }
    menu->window.background = DC->registerShaderNoMip(token);
    return true;
}

bool MenuParse_cinematic(itemDef_t* item)
{
    menuDef_t* menu = (menuDef_t*)item;

    if (!PC_ParseStringMem(&menu->window.cinematicName)) {
        return false;
    }
    return true;
}

bool MenuParse_ownerdrawFlag(itemDef_t* item)
{
    int i;
    menuDef_t* menu = (menuDef_t*)item;

    if (!PC_ParseInt(&i)) {
        return false;
    }
    menu->window.ownerDrawFlags |= i;
    return true;
}

bool MenuParse_ownerdraw(itemDef_t* item)
{
    menuDef_t* menu = (menuDef_t*)item;

    if (!PC_ParseInt(&menu->window.ownerDraw)) {
        return false;
    }
    return true;
}

// decoration
bool MenuParse_popup(itemDef_t* item)
{
    menuDef_t* menu = (menuDef_t*)item;
    menu->window.flags |= windowFlags_t::WINDOW_POPUP;
    return true;
}

bool MenuParse_outOfBounds(itemDef_t* item)
{
    menuDef_t* menu = (menuDef_t*)item;

    menu->window.flags |= windowFlags_t::WINDOW_OOB_CLICK;
    return true;
}

bool MenuParse_soundLoop(itemDef_t* item)
{
    menuDef_t* menu = (menuDef_t*)item;

    if (!PC_ParseStringMem(&menu->soundName)) {
        return false;
    }
    return true;
}

bool MenuParse_fadeClamp(itemDef_t* item)
{
    menuDef_t* menu = (menuDef_t*)item;

    if (!PC_ParseFloat(&menu->fadeClamp)) {
        return false;
    }
    return true;
}

bool MenuParse_fadeAmount(itemDef_t* item)
{
    menuDef_t* menu = (menuDef_t*)item;

    if (!PC_ParseFloat(&menu->fadeAmount)) {
        return false;
    }
    return true;
}

bool MenuParse_fadeCycle(itemDef_t* item)
{
    menuDef_t* menu = (menuDef_t*)item;

    if (!PC_ParseInt(&menu->fadeCycle)) {
        return false;
    }
    return true;
}

bool MenuParse_itemDef(itemDef_t* item)
{
    menuDef_t* menu = (menuDef_t*)item;
    if (menu->itemCount < MAX_MENUITEMS) {
        itemDef_t* newItem = (itemDef_t*)UI_Alloc(sizeof(itemDef_t));
        if (!newItem) {
            return false; // the menus' memory full (UI_Alloc told it): the menu left out
        }
        menu->items[menu->itemCount] = newItem;
        Item_Init(newItem);
        if (!Item_Parse(newItem)) {
            return false;
        }
        Item_InitControls(newItem);
        newItem->parent = menu->items[menu->itemCount]->parent = menu;
        menu->itemCount++;
        Item_ApplyHacks(newItem);
    }
    else {
        PC_ParseWarning(Q_Format("Exceeded item/menu max of {}", MAX_MENUITEMS).c_str());
    }
    return true;
}
/*
=================
MenuParse_focuscolor
=================
*/
bool MenuParse_appearanceIncrement(itemDef_t* item)
{
    menuDef_t* menu = (menuDef_t*)item;

    if (!PC_ParseFloat(&menu->appearanceIncrement)) {
        return false;
    }
    return true;
}

bool MenuParse_descTextStyle(itemDef_t* item)
{
    menuDef_t* menu = (menuDef_t*)item;

    if (!PC_ParseInt(&menu->descTextStyle)) {
        return false;
    }
    menu->hasDescTextStyle = true;
    return true;
}

bool MenuParse_ignoreescape(itemDef_t* item)
{
    int i;
    menuDef_t* menu = (menuDef_t*)item;

    if (!PC_ParseInt(&i)) {
        return false;
    }

    if (i) {
        menu->window.flags |= windowFlags_t::WINDOW_IGNORE_ESCAPE;
    }
    return true;
}

keywordHash_t menuParseKeywords[] = {{"appearanceIncrement", MenuParse_appearanceIncrement, nullptr},
                                     {"backcolor", MenuParse_backcolor, nullptr},
                                     {"background", MenuParse_background, nullptr},
                                     {"border", MenuParse_border, nullptr},
                                     {"bordercolor", MenuParse_bordercolor, nullptr},
                                     {"borderSize", MenuParse_borderSize, nullptr},
                                     {"cinematic", MenuParse_cinematic, nullptr},
                                     {"descAlignment", MenuParse_descAlignment, nullptr},
                                     {"desccolor", MenuParse_descColor, nullptr},
                                     {"descX", MenuParse_descX, nullptr},
                                     {"descY", MenuParse_descY, nullptr},
                                     {"descScale", MenuParse_descScale, nullptr},
                                     {"disablecolor", MenuParse_disablecolor, nullptr},
                                     {"fadeAmount", MenuParse_fadeAmount, nullptr},
                                     {"fadeClamp", MenuParse_fadeClamp, nullptr},
                                     {"fadeCycle", MenuParse_fadeCycle, nullptr},
                                     {"focuscolor", MenuParse_focuscolor, nullptr},
                                     {"font", MenuParse_font, nullptr},
                                     {"forecolor", MenuParse_forecolor, nullptr},
                                     {"fullscreen", MenuParse_fullscreen, nullptr},
                                     {"itemDef", MenuParse_itemDef, nullptr},
                                     {"name", MenuParse_name, nullptr},
                                     {"onClose", MenuParse_onClose, nullptr},
                                     // JLFACCEPT MPMOVED
                                     {"onAccept", MenuParse_onAccept, nullptr},

                                     {"onESC", MenuParse_onESC, nullptr},
                                     {"outOfBoundsClick", MenuParse_outOfBounds, nullptr},
                                     {"onOpen", MenuParse_onOpen, nullptr},
                                     {"outlinecolor", MenuParse_outlinecolor, nullptr},
                                     {"ownerdraw", MenuParse_ownerdraw, nullptr},
                                     {"ownerdrawFlag", MenuParse_ownerdrawFlag, nullptr},
                                     {"popup", MenuParse_popup, nullptr},
                                     {"rect", MenuParse_rect, nullptr},
                                     {"soundLoop", MenuParse_soundLoop, nullptr},
                                     {"style", MenuParse_style, nullptr},
                                     {"visible", MenuParse_visible, nullptr},
                                     {"descTextStyle", MenuParse_descTextStyle, nullptr},
                                     {"ignoreescape", MenuParse_ignoreescape, nullptr},
                                     {nullptr, nullptr, nullptr}};

keywordHash_t* menuParseKeywordHash[KEYWORDHASH_SIZE];

/*
===============
Menu_SetupKeywordHash
===============
*/
void Menu_SetupKeywordHash(void)
{
    int i;

    memset(menuParseKeywordHash, 0, sizeof(menuParseKeywordHash));
    for (i = 0; menuParseKeywords[i].keyword; i++) {
        KeywordHash_Add(menuParseKeywordHash, &menuParseKeywords[i]);
    }
}

/*
===============
Menu_Parse
===============
*/
bool Menu_Parse(menuDef_t* menu)
{
    keywordHash_t* key;
    const char* token2;

    token2 = PC_ParseExt();

    if (!token2) {
        return false;
    }

    if (*token2 != '{') {
        PC_ParseWarning("Misplaced {");
        return false;
    }
    while (1) {

        token2 = PC_ParseExt();
        if (!token2) {
            PC_ParseWarning("End of file inside menu.");
            return false;
        }

        if (*token2 == '}') {
            return true;
        }

        key = KeywordHash_Find(menuParseKeywordHash, token2);

        if (!key) {
            PC_ParseWarning(Q_Format("Unknown menu keyword {}", token2).c_str());
            continue;
        }

        if (!key->func((itemDef_t*)menu)) {
            PC_ParseWarning(Q_Format("Couldn't parse menu keyword {}", key->keyword).c_str());
            return false;
        }
    }
}

/*
===============
Menu_New
===============
*/
void Menu_New()
{
    menuDef_t* menu = &Menus[menuCount];

    if (menuCount < MAX_MENUS) {
        Menu_Init(menu);
        if (Menu_Parse(menu)) {
            Menu_PostParse(menu);
            menuCount++;
        }
    }
}

int Menu_Count()
{
    return menuCount;
}

void Menu_PaintAll()
{
    int i;
    if (captureFunc) {
        captureFunc(captureData);
    }

    for (i = 0; i < Menu_Count(); i++) {
        Menu_Paint(&Menus[i], false);
    }

    if (debugMode) {
        vec4_t v = {1, 1, 1, 1};
        DC->drawText(5, 25, .75, v, Q_Format("fps: {:f}", DC->FPS).c_str(), 0, 0, menuFont_t::FONT_NONE);
        DC->drawText(5, 45, .75, v, Q_Format("x: {}  y:{}", DC->cursorx, DC->cursory).c_str(), 0, 0, menuFont_t::FONT_NONE);
    }
}

void Menu_Reset(void)
{
    // FIXME iterate menus to destoy G2 assets.
    int i;

    for (i = 0; i < menuCount; i++) {
        Menu_FreeGhoulItems(&Menus[i]);
    }

    menuCount = 0;
}

void* Display_CaptureItem(float x, float y)
{
    int i;

    for (i = 0; i < menuCount; i++) {
        // turn off focus each item
        // menu->items[i].window.flags &= ~windowFlags_t::WINDOW_HASFOCUS;
        if (Rect_ContainsPoint(&Menus[i].window.rect, x, y)) {
            return &Menus[i];
        }
    }
    return nullptr;
}

// FIXME:
bool Display_MouseMove(void* p, float x, float y)
{
    int i;
    menuDef_t* menu = (menuDef_t*)p;

    if (menu == nullptr) {
        menu = Menu_GetFocused();
        if (menu) {
            if (Any(menu->window.flags & windowFlags_t::WINDOW_POPUP)) {
                Menu_HandleMouseMove(menu, x, y);
                return true;
            }
        }
        for (i = 0; i < menuCount; i++) {
            Menu_HandleMouseMove(&Menus[i], x, y);
        }
    }
    else {
        menu->window.rect.x += x;
        menu->window.rect.y += y;
        Menu_UpdatePosition(menu);
    }
    return true;
}

cursorType_t Display_CursorType(float x, float y)
{
    int i;
    for (i = 0; i < menuCount; i++) {
        rectDef_t r2;
        r2.x = Menus[i].window.rect.x - 3;
        r2.y = Menus[i].window.rect.y - 3;
        r2.w = r2.h = 7;
        if (Rect_ContainsPoint(&r2, x, y)) {
            return cursorType_t::CURSOR_SIZER;
        }
    }
    return cursorType_t::CURSOR_ARROW;
}

void Display_HandleKey(int key, bool down, float x, float y)
{
    menuDef_t* menu = (menuDef_t*)Display_CaptureItem(x, y);
    if (menu == nullptr) {
        menu = Menu_GetFocused();
    }
    if (menu) {
        Menu_HandleKey(menu, key, down);
    }
}

static void Window_CacheContents(windowDef_t* window)
{
    if (window) {
        if (window->cinematicName) {
            int cin = DC->playCinematic(window->cinematicName, 0, 0, 0, 0);
            DC->stopCinematic(cin);
        }
    }
}

static void Item_CacheContents(itemDef_t* item)
{
    if (item) {
        Window_CacheContents(&item->window);
    }
}

static void Menu_CacheContents(menuDef_t* menu)
{
    if (menu) {
        int i;
        Window_CacheContents(&menu->window);
        for (i = 0; i < menu->itemCount; i++) {
            Item_CacheContents(menu->items[i]);
        }
    }
}

void Display_CacheAll()
{
    int i;
    for (i = 0; i < menuCount; i++) {
        Menu_CacheContents(&Menus[i]);
    }
}

static bool Menu_OverActiveItem(menuDef_t* menu, float x, float y)
{
    if (menu && Any(menu->window.flags & (windowFlags_t::WINDOW_VISIBLE | windowFlags_t::WINDOW_FORCED))) {
        if (Rect_ContainsPoint(&menu->window.rect, x, y)) {
            int i;
            for (i = 0; i < menu->itemCount; i++) {
                // turn off focus each item
                // menu->items[i].window.flags &= ~windowFlags_t::WINDOW_HASFOCUS;

                if (!Any(menu->items[i]->window.flags & (windowFlags_t::WINDOW_VISIBLE | windowFlags_t::WINDOW_FORCED))) {
                    continue;
                }

                if (Any(menu->items[i]->window.flags & windowFlags_t::WINDOW_DECORATION)) {
                    continue;
                }

                if (Rect_ContainsPoint(&menu->items[i]->window.rect, x, y)) {
                    itemDef_t* overItem = menu->items[i];
                    if (overItem->type == ITEM_TYPE_TEXT && overItem->text) {
                        if (Rect_ContainsPoint(&overItem->window.rect, x, y)) {
                            return true;
                        }
                        else {
                            continue;
                        }
                    }
                    else {
                        return true;
                    }
                }
            }
        }
    }
    return false;
}
