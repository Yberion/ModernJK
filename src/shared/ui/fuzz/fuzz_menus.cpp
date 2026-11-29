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

// fuzz_menus.cpp -- libFuzzer target on the menus' reader, whose files come from the archives of the game's folder,
// which any pk3 a player adds can supply: each input read as a menu file (UI_ParseMenu: its top level, its assets, its
// menus and their items, every keyword and script), then as a list of menu files (UI_ParseMenuList), each file it names
// being the input again. The menus' shared code (src/shared/ui) is built with the multiplayer UI's own part
// (src/codemp/ui/ui_shared.cpp) against its headers, without the rest of the module: this file gives what the module
// would, the engine's import table serving the input and the code's menudef.h, a display context whose functions do
// nothing, and a silent sound. An error of the menus' code (Q_Error) ends the input, as it drops the game to its menu.
// A starting corpus: the game's menu files extracted from its archives (ui/*.menu, ui/jamp/*.menu) and those of
// assets/jka/ui. Example:
//   ui_fuzz_menus <work folder>
#include <ui/ui_local.h>

#include <cgame/animtable.h>

#include <shared/sound/sound.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>
#include <span>
#include <string>
#include <string_view>

// what the multiplayer UI's module defines and the menus' code uses
uiImport_t* trap = nullptr;
uiInfo_t uiInfo;
bgLoadedAnim_t bgAllAnims[MAX_ANIM_FILES];
vmCvar_t se_language;
vmCvar_t ui_char_color_red;
vmCvar_t ui_char_color_green;
vmCvar_t ui_char_color_blue;
bool ui_saber_parms_parsed = true;

namespace {

// an error of the menus' code, which ends the input
struct MenuError {};

// the files the import table serves: the input, under any name but the menudef's, and the code's menudef.h
std::string_view input;
std::string menudef;
std::string_view openFile;

// a bracketed block of the assets skipped: their reader (Asset_Parse) is the module's, outside this target
bool SkipBlock()
{
    const char* token = PC_ParseExt();

    if (token == nullptr || *token != '{') {
        return false;
    }

    for (int depth = 1; depth > 0;) {
        token = PC_ParseExt();

        if (token == nullptr) {
            return false;
        }

        if (*token == '{') {
            ++depth;
        }
        else if (*token == '}') {
            --depth;
        }
    }

    return true;
}

// a sound that plays nothing, every handle valid
class SilentSound final : public sound::Api {
public:
    sound::SoundHandle Register(std::string_view /*name*/) override { return 1; }
    sound::VoiceHandle Play(const sound::Request& /*request*/) override { return sound::VoiceHandle::None; }
    void Stop(sound::VoiceHandle /*voice*/) override {}
    [[nodiscard]] bool IsPlaying(sound::VoiceHandle /*voice*/) const override { return false; }
    void MoveLoop(sound::VoiceHandle /*voice*/, const sound::Vector& /*origin*/, const sound::Vector& /*velocity*/) override {}
    void StopSlot(int /*entity*/, sound::Slot /*slot*/) override {}
    void StopEntity(int /*entity*/) override {}
    void StopSounds() override {}
    void UpdateEntity(int /*entity*/, const sound::Vector& /*origin*/, const sound::Vector& /*velocity*/) override {}
    void SetListener(const sound::Listener& /*listener*/) override {}
    [[nodiscard]] sound::VoiceState GetVoiceState(int /*entity*/) const override { return sound::VoiceState::NotTalking; }
    [[nodiscard]] int Length(sound::SoundHandle /*sound*/) const override { return 0; }
    void StartMusic(std::string_view /*intro*/, std::string_view /*loop*/) override {}
    void StopMusic() override {}
    void ClearPrecachedSets() override {}
    void PrecacheSet(std::string_view /*name*/) override {}
    void ParseSets() override {}
    void UpdateAmbientSet(std::string_view /*name*/, const sound::Vector& /*origin*/) override {}
    void AddLocalSet(std::string_view /*name*/, int /*entity*/, const sound::Vector& /*origin*/) override {}
    [[nodiscard]] sound::SoundHandle BrushModelSound(std::string_view /*name*/, sound::BrushModelStage /*stage*/) const override { return sound::kNoSound; }
    [[nodiscard]] std::span<const std::string_view> OutputDevices() override { return {}; }
};

SilentSound silentSound;

// the engine's import table: the files from memory, every model refused, the other calls the reader makes answering
// nothing
uiImport_t MakeImport()
{
    uiImport_t import{};
    import.FS_Open = [](const char* path, fileHandle_t* f, fsMode_t /*mode*/) {
        openFile = Q_stricmp(path, MENUDEF_FILE) == 0 ? std::string_view(menudef) : input;
        *f = 1;
        return static_cast<int>(openFile.size());
    };
    import.FS_Read = [](void* buffer, int length, fileHandle_t /*f*/) {
        const std::size_t count = std::min(static_cast<std::size_t>(length), openFile.size());
        std::memcpy(buffer, openFile.data(), count);
        return static_cast<int>(count);
    };
    import.FS_Close = [](fileHandle_t /*f*/) {};
    import.Cvar_VariableStringBuffer = [](const char* /*name*/, char* buffer, int size) {
        if (size > 0) {
            buffer[0] = '\0';
        }
    };
    import.SE_GetLanguageName = [](const int /*index*/, char* buffer) { buffer[0] = '\0'; };
    import.SE_GetStringTextString = [](const char* /*text*/, char* buffer, int size) {
        if (size > 0) {
            buffer[0] = '\0';
        }
        return false;
    };
    import.R_RegisterSkin = [](const char* /*name*/) { return qhandle_t{0}; };
    import.G2_HaveWeGhoul2Models = [](void* /*ghoul2*/) { return false; };
    import.G2API_InitGhoul2Model = [](void** /*ghoul2*/, const char* /*name*/, int /*index*/, qhandle_t /*skin*/, qhandle_t /*shader*/, int /*flags*/,
                                      int /*lodBias*/) { return -1; };
    import.G2API_CleanGhoul2Models = [](void** ghoul2) { *ghoul2 = nullptr; };
    import.Key_IsDown = [](fakeAscii_t /*key*/) { return false; };
    import.GetClipboardData = [](char* buffer, int size) {
        if (size > 0) {
            buffer[0] = '\0';
        }
    };
    return import;
}

uiImport_t import = MakeImport();

// a display context that draws nothing, measures every text as empty and gives a handle to everything registered
displayContextDef_t MakeDisplay()
{
    displayContextDef_t dc{};
    dc.registerShaderNoMip = [](const char* /*name*/) { return qhandle_t{1}; };
    dc.setColor = [](const vec4_t /*color*/) {};
    dc.drawHandlePic = [](float /*x*/, float /*y*/, float /*w*/, float /*h*/, qhandle_t /*asset*/) {};
    dc.drawText = [](float /*x*/, float /*y*/, float /*scale*/, vec4_t /*color*/, const char* /*text*/, int /*maxPixelWidth*/, int /*style*/,
                     menuFont_t /*font*/) {};
    dc.textWidth = [](const char* /*text*/, float /*scale*/, menuFont_t /*font*/) { return 0; };
    dc.textHeight = [](const char* /*text*/, float /*scale*/, menuFont_t /*font*/) { return 0; };
    dc.registerModel = [](const char* /*name*/) { return qhandle_t{1}; };
    dc.registerSkin = [](const char* /*name*/) { return qhandle_t{1}; };
    dc.modelBounds = [](qhandle_t /*model*/, vec3_t min, vec3_t max) {
        VectorClear(min);
        VectorClear(max);
    };
    dc.fillRect = [](float /*x*/, float /*y*/, float /*w*/, float /*h*/, const vec4_t /*color*/) {};
    dc.drawRect = [](float /*x*/, float /*y*/, float /*w*/, float /*h*/, float /*size*/, const vec4_t /*color*/) {};
    dc.drawSides = [](float /*x*/, float /*y*/, float /*w*/, float /*h*/, float /*size*/) {};
    dc.drawTopBottom = [](float /*x*/, float /*y*/, float /*w*/, float /*h*/, float /*size*/) {};
    dc.clearScene = [] {};
    dc.addRefEntityToScene = [](const refEntity_t* /*entity*/) {};
    dc.renderScene = [](const refdef_t* /*scene*/) {};
    dc.addLightToScene = [](const vec3_t /*origin*/, float /*intensity*/, float /*r*/, float /*g*/, float /*b*/) {};
    dc.RegisterFont = [](const char* /*name*/) { return qhandle_t{1}; };
    dc.Font_StrLenPixels = [](const char* /*text*/, const int /*font*/, const float /*scale*/) { return 0; };
    dc.Font_StrLenChars = [](const char* text) { return static_cast<int>(std::strlen(text)); };
    dc.Font_HeightPixels = [](const int /*font*/, const float /*scale*/) { return 0; };
    dc.Font_DrawString = [](int /*x*/, int /*y*/, const char* /*text*/, const float* /*rgba*/, const int /*font*/, int /*limit*/, const float /*scale*/) {};
    dc.Language_IsAsian = [] { return false; };
    dc.Language_UsesSpaces = [] { return true; };
    dc.AnyLanguage_ReadCharFromString = [](const char* text, int* advance, bool* trailingPunctuation) {
        *advance = 1;

        if (trailingPunctuation != nullptr) {
            *trailingPunctuation = false;
        }

        return static_cast<unsigned int>(static_cast<unsigned char>(text[0]));
    };
    dc.ownerDrawItem = [](float /*x*/, float /*y*/, float /*w*/, float /*h*/, float /*textX*/, float /*textY*/, int /*ownerDraw*/, int /*flags*/, int /*align*/,
                          float /*special*/, float /*scale*/, vec4_t /*color*/, qhandle_t /*shader*/, int /*textStyle*/, menuFont_t /*font*/) {};
    dc.getValue = [](int /*ownerDraw*/) { return 0.0f; };
    dc.ownerDrawVisible = [](int /*flags*/) { return true; };
    dc.runScript = [](const char** /*script*/) { return true; };
    dc.deferScript = [](const char** /*script*/) { return false; };
    dc.getTeamColor = [](vec4_t* color) { VectorSet4(*color, 1.0f, 1.0f, 1.0f, 1.0f); };
    dc.getCVarString = [](const char* /*name*/, char* buffer, int size) {
        if (size > 0) {
            buffer[0] = '\0';
        }
    };
    dc.getCVarValue = [](const char* /*name*/) { return 0.0f; };
    dc.setCVar = [](const char* /*name*/, const char* /*value*/) {};
    dc.setOverstrikeMode = [](bool /*overstrike*/) {};
    dc.getOverstrikeMode = [] { return false; };
    dc.ownerDrawHandleKey = [](int /*ownerDraw*/, int /*flags*/, float* /*special*/, fakeAscii_t /*key*/) { return false; };
    dc.feederCount = [](float /*feeder*/) { return 0; };
    dc.feederItemText = [](float /*feeder*/, int /*index*/, int /*column*/, qhandle_t* /*handle1*/, qhandle_t* /*handle2*/, qhandle_t* /*handle3*/) {
        return "";
    };
    dc.feederItemImage = [](float /*feeder*/, int /*index*/) { return qhandle_t{0}; };
    dc.feederSelection = [](float /*feeder*/, int /*index*/, itemDef_t* /*item*/) { return false; };
    dc.keynumToStringBuf = [](fakeAscii_t /*key*/, char* buffer, int size) {
        if (size > 0) {
            buffer[0] = '\0';
        }
    };
    dc.setBinding = [](fakeAscii_t /*key*/, const char* /*binding*/) {};
    dc.executeText = [](cbufExec_t /*when*/, const char* /*text*/) {};
    dc.Pause = [](bool /*paused*/) {};
    dc.ownerDrawWidth = [](int /*ownerDraw*/, float /*scale*/) { return 0; };
    dc.sound = &silentSound;
    dc.playCinematic = [](const char* /*name*/, float /*x*/, float /*y*/, float /*w*/, float /*h*/) { return -1; };
    dc.stopCinematic = [](int /*handle*/) {};
    dc.drawCinematic = [](int /*handle*/, float /*x*/, float /*y*/, float /*w*/, float /*h*/) {};
    dc.runCinematicFrame = [](int /*handle*/) {};
    dc.xscale = 1.0f;
    dc.yscale = 1.0f;
    dc.ext.Font_StrLenPixels = [](const char* /*text*/, const int /*font*/, const float /*scale*/) { return 0.0f; };
    return dc;
}

displayContextDef_t display = MakeDisplay();

// the code's menudef.h, whose names the menus' files use where a number is
std::string ReadMenudef()
{
    std::ifstream in(MENUDEF_SOURCE, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// the menus' state emptied for the next input: the menus, their strings and their memory
void Reset()
{
    PC_EndParseSession();
    String_Init();
}

} // namespace

// the module's functions the menus' code calls, outside this target
bool Asset_Parse()
{
    return SkipBlock();
}

void* BG_Alloc(int /*size*/)
{
    Q_Error(errorParm_t::ERR_DROP, "BG_Alloc: no models are loaded here");
}

void UI_CacheSaberGlowGraphics() {}

int UI_ParseAnimationFile(const char* /*filename*/, animSet_t* /*animset*/, bool /*isHumanoid*/)
{
    return -1;
}

void UI_SaberDrawBlades(itemDef_t* /*item*/, vec3_t /*origin*/, vec3_t /*angles*/) {}

void UI_SaberLoadParms() {}

// the engine's printing: nothing shown; an error ends the input
void Q_VPrint(printLevel_t /*level*/, lineEnd_t /*end*/, fmt::string_view /*format*/, fmt::format_args /*args*/) {}

void Q_VError(errorParm_t /*code*/, fmt::string_view /*format*/, fmt::format_args /*args*/)
{
    throw MenuError{};
}

// one input, as libFuzzer calls it: read as a menu file, then as a list of menu files
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size)
{
    static const bool started = [] {
        menudef = ReadMenudef();
        trap = &import;
        Init_Display(&display);
        return true;
    }();
    static_cast<void>(started);

    const std::string text(data, data + size);
    input = text;

    try {
        Reset();
        UI_ParseMenu("ui/fuzz.menu");
        Reset();
        UI_ParseMenuList("ui/fuzz.txt", text.c_str());
    }
    catch (const MenuError&) {
    }

    Reset();
    return 0;
}
