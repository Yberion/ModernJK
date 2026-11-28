# The menus' shared code

The menus of the three games (the multiplayer's UI module and its cgame's HUD menus, Jedi Academy's and Jedi Outcast's single player, whose UI is compiled into the engine) read the same menu files' language and draw the same kinds of items. Their code is one: the types, `ui_shared.h`, the menus' code, `ui_shared.cpp`, and the reader of the menus' files, `ui_parse.cpp`, compiled by each menus' module against its own headers; each tree's `ui/ui_shared.cpp` keeps what only that tree can do.

## Files

| file | what it does |
|---|---|
| `ui_shared.h` | a menu and its items, their window and its flags, each kind of item's parsed data (a list box, an edit field or a slider, a row of choices, a model, a scrolled text), the cached assets, the display context through which the menus draw and reach their module, and the functions of each tree's `ui_shared.cpp` |
| `ui_shared.cpp` | the menus' code, compiled by each menus' module (the multiplayer's UI and cgame, the single player's engine) against its own headers (`<cgame/cg_local.h>` for the cgame, else `<ui/ui_local.h>`, then `<ui/ui_shared.h>`): a menu and its items set up, drawn, given the keys and the pointer, their scripts run, their keywords read, the menus opened and closed |
| `ui_parse.cpp` | the menus' reader, compiled by each menus' module (the multiplayer's UI and cgame, the single player's engine) against its own `<ui/ui_shared.h>`: a menu file read whole and split by `COM_ParseExt`, the numbers, texts, colours, rectangles and scripts its keywords take, the names of the game's `menudef.h` read where a number is, a menu file's top level (`UI_ParseMenu`) and a list of menu files (`UI_ParseMenuList`) |

## Rules

- Each tree's `ui/ui_shared.h` gives its game's values, then includes this header: the sizes and styles its menus are drawn for (the sliders' width, thumb height and places, `SLIDER_WIDTH`, `SLIDER_THUMB_HEIGHT`, `SLIDER_BAR_Y`, `SLIDER_THUMB_Y`; the wrapped texts' line gap, `WRAPPED_LINE_GAP`; the text style 1 pulsing or not, `TEXTSTYLE_BLINK_SHOWN`; a model that is not Ghoul2 drawn with a fixed view, `MODEL_FIXED_VIEW`, Jedi Outcast's logo; a script's `setitemrect` given in the menu's place or the screen's, `ITEMRECT_IN_MENU`), the player's model's cvar (`CHAR_MODEL_CVAR`), the type of an item's Ghoul2 instance (`uiGhoul2_t`: the multiplayer's handle, the single player's `CGhoul2Info_v`), the display context's functions of that game alone (`displayContextGame_t`, from which the display context derives: the single player's Ghoul2 functions), the file of its menus' names (`MENUDEF_FILE`: Jedi Academy's `ui/jamp/menudef.h`, Jedi Outcast's `ui/jk2mp/menudef.h`), the commands its controls menus bind (`g_bindCommands`, `g_bindCount`).
- Each tree's `ui/ui_shared.cpp` reads a file whole (`UI_ReadMenuFile`: the single player's `FS_ReadFile`, the multiplayer's `FS_Open` and `FS_Read` for the UI and the cgame); each module reads a menu file's `assetGlobalDef` block (`Asset_Parse`) and its menus' keywords (`Menu_New`).
- The reader's functions return true when they read a value, false at the file's end; a number may be on the lines after its keyword. A name of `menudef.h`, from its `#define NAME value` lines whose value is one decimal or hexadecimal number, is read where a number is; a word it does not define is read as 0, with a warning that gives the file and the line. Names are never read in a text or a script.
- A script keeps its tokens as they are written, a token of more than one character quoted; a `;` against a word without quotes is a command's end of its own. An empty quoted string is a value; quoted strings side by side are values of their own.
- A word outside a menu in a menu file is reported with `developer` 1 only; a keyword unknown or not read inside a menu is a warning.
- An item's font is the number its menu writes (`menuFont_t`), turned into a font when drawn by each module: the multiplayer's by the four fonts its `assetGlobalDef` names (`smallFont`, `mediumFont`, `bigFont`, `small2Font`), the single player's by the order it registers them. A text's limit is a width in pixels, as both renderers cut it (`drawText`; 0 for none). An edit field's cursor is drawn by the menus' code, a thin bar on the boundary between two characters measured by `textWidth`.
- What only a tree can do is a small function of the same name in each tree's `ui/ui_shared.cpp`, declared here as "each tree's": a menu file read, a text of the string package (`UI_GetString`), the language's changes (`UI_LanguageCount`), a model's Ghoul2 calls (`UI_LoadModel`, `UI_SetModelAnim`, `UI_SetModelSkin`, `UI_SetEntityGhoul2`, `Menu_FreeGhoulItems`), a key held (`UI_KeyIsDown`), the clipboard (`UI_GetClipboardData`), and the game's own features (a script's item, a missing menu, a feeder's row, a talking head).
- A change of these types or of the menus' code is checked by the menus' dump, the same before and after in the three games: `docs/modernization/tools/menudump/` (`menudump_tmpdbg.py` inserts a temporary trace, `dump_sessions.sh` runs the three games).

## Example

```cpp
// a slider's thumb, at its game's width
const float x = item->window.rect.x + (value * SLIDER_WIDTH) - (SLIDER_THUMB_WIDTH / 2);
DC->drawHandlePic(x, item->window.rect.y - 2, SLIDER_THUMB_WIDTH, SLIDER_THUMB_HEIGHT, DC->Assets.sliderThumb);

// a keyword's value: a number, or a name of menudef.h such as ITEM_TYPE_LISTBOX
if (!PC_ParseInt(&item->type)) {
    return false;
}
```
