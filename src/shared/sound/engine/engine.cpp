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

// engine.cpp -- the sound as an engine runs it (engine.h): one sound::System, created at the start with a host that
// reads the engine's file system, prints in its console and draws from its random numbers; the settings read at every
// frame and given to the system; the console's commands; a silent Api when the sound is off, so that the modules call
// it without checking. Example: s_volume set to 0.5 in the console takes effect at the next frame, the effects and the
// cinematics at 0.125 (-18 dB, the cube of the setting), the voices at s_volumeVoice and the music at s_musicvolume as
// before.
// The engine calls free functions, so what they share is one object, made at the first call and reached through one
// function (Running); every other function here is given what it works on.
#include "engine.h"

#include <qcommon/qcommon.h>

#include <shared/sound/names.h>
#include <shared/sound/system.h>
#include <qcommon/q_shared.h>
#include <shared/qcommon/files.h>
#include <shared/qcommon/q_fmt.h>
#include <shared/qcommon/q_rand.h>
#include <shared/qcommon/q_string.h>
#include <shared/sound/bank/bank.h>
#include <shared/sound/decoder/decoder.h>
#include <shared/sound/host.h>
#include <shared/sound/sound.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>
#include <cstdint>

namespace {

// a sound wanted whose device did not open is tried again this often, in milliseconds of the frames' time, as a device
// lost later is
constexpr int kRetryPeriod = 1000;

// The sound's functions when the sound is off: nothing plays, every question answers nothing. A name registered keeps
// the handle a sound started later gives it, since that sound takes back what is kept here.
class Silent final : public sound::Api {
public:
    sound::SoundHandle Register(std::string_view name) override
    {
        std::string key = sound::NormalizeSoundName(name);

        if (key.empty()) {
            return sound::kNoSound;
        }

        if (const auto found = keptHandles_.find(key); found != keptHandles_.end()) {
            return found->second;
        }

        const auto handle = static_cast<sound::SoundHandle>(kept_.sounds.size() + 1);
        kept_.sounds.push_back({.name = key, .loaded = true, .milliseconds = 0});
        keptHandles_.emplace(std::move(key), handle);
        return handle;
    }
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

    // Keeps the state of a sound that stopped, its names' handles with it.
    void Keep(sound::System::State state)
    {
        kept_ = std::move(state);
        keptHandles_.clear();

        for (std::size_t i = 0; i < kept_.sounds.size(); ++i) {
            keptHandles_.emplace(kept_.sounds[i].name, static_cast<sound::SoundHandle>(i + 1));
        }
    }

    // What a sound started later takes back: the last sound's state when it stopped, with the names the modules
    // registered while there was none, so that their handles find their sounds (a restart that fails, a start without a
    // device).
    [[nodiscard]] const sound::System::State& Kept() const noexcept { return kept_; }

private:
    sound::System::State kept_;
    std::unordered_map<std::string, sound::SoundHandle> keptHandles_;
};

// The sound's settings, registered at each start (the same ones again after the first) and never null after.
struct Settings {
    cvar_t* initSound = nullptr;
    cvar_t* volume = nullptr;
    cvar_t* volumeVoice = nullptr;
    cvar_t* musicVolume = nullptr;
    cvar_t* language = nullptr;
    cvar_t* muteWhenUnfocused = nullptr;
    cvar_t* allowDynamicMusic = nullptr;
    cvar_t* show = nullptr;
    cvar_t* debugDynamic = nullptr;
    cvar_t* reverb = nullptr;
    cvar_t* device = nullptr;    // the output's name; empty, the system's default
    cvar_t* musicMult = nullptr; // the multiplayer cgame's: the music lowered under a short tune (0.3, raised back to 1 over a second)
};

// One message of the sound: its kind and its text.
using HeldMessage = std::pair<sound::Message, std::string>;

// What the engine's functions share, from the first call to the program's end.
struct Engine {
    // the functions the modules call while there is no sound, and what a sound started later takes back
    Silent silent;
    Settings cvars;
    bool focused = true;
    // the sound log goes to the console (s_show 1)
    bool logging = false;
    // s_device's modification count when it was last given to the system
    int deviceModification = 0;
    // the sound wanted but no device opened: tried again every kRetryPeriod, from the frame's time of the last try
    bool openFailed = false;
    int lastOpenTry = 0;
    // the messages of a start tried again, held until it is known whether the device opened: printed if it did, dropped if
    // not, so that the console gets no line a second; none outside such a try
    std::optional<std::vector<HeldMessage>> heldMessages;
    // the sound in use; none while it is off or no device opened. Last, so that it is destroyed first: its host prints
    // through heldMessages
    std::unique_ptr<sound::System> system;
};

// The program's one sound state.
Engine& Running()
{
    static Engine engine;
    return engine;
}

// The one Api the modules keep for the whole session: it calls the sound in use, or the silent one, so that a module's
// pointer stays good when the sound restarts or is switched off and on.
class Forward final : public sound::Api {
public:
    explicit Forward(Engine& engine) noexcept : engine_(&engine) {}

    sound::SoundHandle Register(std::string_view name) override { return Target().Register(name); }
    sound::VoiceHandle Play(const sound::Request& request) override { return Target().Play(request); }
    void Stop(sound::VoiceHandle voice) override { Target().Stop(voice); }
    [[nodiscard]] bool IsPlaying(sound::VoiceHandle voice) const override { return Target().IsPlaying(voice); }
    void MoveLoop(sound::VoiceHandle voice, const sound::Vector& origin, const sound::Vector& velocity) override { Target().MoveLoop(voice, origin, velocity); }
    void StopSlot(int entity, sound::Slot slot) override { Target().StopSlot(entity, slot); }
    void StopEntity(int entity) override { Target().StopEntity(entity); }
    void StopSounds() override { Target().StopSounds(); }
    void UpdateEntity(int entity, const sound::Vector& origin, const sound::Vector& velocity) override { Target().UpdateEntity(entity, origin, velocity); }
    void SetListener(const sound::Listener& listener) override { Target().SetListener(listener); }
    [[nodiscard]] sound::VoiceState GetVoiceState(int entity) const override { return Target().GetVoiceState(entity); }
    [[nodiscard]] int Length(sound::SoundHandle sound) const override { return Target().Length(sound); }
    void StartMusic(std::string_view intro, std::string_view loop) override { Target().StartMusic(intro, loop); }
    void StopMusic() override { Target().StopMusic(); }
    void ClearPrecachedSets() override { Target().ClearPrecachedSets(); }
    void PrecacheSet(std::string_view name) override { Target().PrecacheSet(name); }
    void ParseSets() override { Target().ParseSets(); }
    void UpdateAmbientSet(std::string_view name, const sound::Vector& origin) override { Target().UpdateAmbientSet(name, origin); }
    void AddLocalSet(std::string_view name, int entity, const sound::Vector& origin) override { Target().AddLocalSet(name, entity, origin); }
    [[nodiscard]] sound::SoundHandle BrushModelSound(std::string_view name, sound::BrushModelStage stage) const override
    {
        return Target().BrushModelSound(name, stage);
    }
    [[nodiscard]] std::span<const std::string_view> OutputDevices() override { return Target().OutputDevices(); }

private:
    // the sound in use, else the silent one
    [[nodiscard]] sound::Api& Target() const noexcept
    {
        if (engine_->system) {
            return *engine_->system;
        }

        return engine_->silent;
    }

    Engine* engine_;
};

// one line of the sound's messages in the engine's console, shown as the engine shows its own of that kind
void Print(sound::Message kind, std::string_view text)
{
    switch (kind) {
    case sound::Message::Info:
        Q_Println("{}", text);
        break;
    case sound::Message::Warning:
        Q_PrintlnWarning("{}", text);
        break;
    case sound::Message::Error:
        Q_PrintlnError("{}", text);
        break;
    case sound::Message::Debug:
        Q_DPrintln("{}", text);
        break;
    }
}

// reads the engine's file system, prints in its console (or holds the messages of a start tried again), draws from its
// random numbers
sound::Host MakeHost(Engine& engine)
{
    sound::Host host;
    host.readFile = [](std::string_view path) -> std::optional<std::vector<std::byte>> {
        const std::string name(path);
        void* buffer = nullptr;
        const long length = FS_ReadFile(name.c_str(), &buffer);

        if (length < 0 || buffer == nullptr) {
            return std::nullopt;
        }

        const std::span file(static_cast<const std::byte*>(buffer), static_cast<std::size_t>(length));
        std::vector<std::byte> bytes(file.begin(), file.end());
        FS_FreeFile(buffer);
        return bytes;
    };
    host.fileExists = [](std::string_view path) {
        const std::string name(path);
        fileHandle_t file = 0;
        FS_FOpenFileRead(name.c_str(), &file, true);

        if (file == 0) {
            return false;
        }

        FS_FCloseFile(file);
        return true;
    };
    host.print = [&engine](sound::Message kind, std::string_view text) {
        if (engine.heldMessages) {
            engine.heldMessages->emplace_back(kind, std::string(text));
            return;
        }

        Print(kind, text);
    };
    host.random = [](int min, int max) { return Q_irand(min, max); };
    return host;
}

// the voices' language from s_language's names
sound::Language LanguageOf(const char* name)
{
    if (Q_stricmp(name, "DEUTSCH") == 0) {
        return sound::Language::German;
    }

    if (Q_stricmp(name, "FRANCAIS") == 0) {
        return sound::Language::French;
    }

    if (Q_stricmp(name, "ESPANOL") == 0) {
        return sound::Language::Spanish;
    }

    return sound::Language::English;
}

// play <sound> ...: each sound at the listener, as a menu's
void Play_f()
{
    for (int i = 1; i < Cmd_Argc(); ++i) {
        sound::Request request;
        request.sound = SND_Api().Register(Cmd_Argv(i));
        request.soundClass = sound::SoundClass::Interface;
        request.place = sound::Place::Listener;
        SND_Api().Play(request);
    }
}

// music <intro> [loop]
void Music_f()
{
    if (Cmd_Argc() == 2) {
        SND_Api().StartMusic(Cmd_Argv(1), Cmd_Argv(1));
    }
    else if (Cmd_Argc() == 3) {
        SND_Api().StartMusic(Cmd_Argv(1), Cmd_Argv(2));
    }
    else {
        Q_Println("music <musicfile> [loopfile]");
    }
}

// stopmusic: the music stopped
void StopMusic_f()
{
    SND_Api().StopMusic();
}

// every sound registered, with its length, its rate and its memory
void SoundList_f()
{
    const Engine& engine = Running();

    if (!engine.system) {
        return;
    }

    const std::vector<std::string> lines = engine.system->List();

    for (const std::string& line : lines) {
        Q_Println("{}", line);
    }

    Q_Println("{} sounds registered", lines.size());
}

// soundinfo: the device, the voices, the sounds registered, the music
void SoundInfo_f()
{
    const Engine& engine = Running();

    if (!engine.system) {
        Q_Println("the sound is not started");
        return;
    }

    Q_Println("{}", engine.system->Info());
}

// soundstop: every sound and the music stopped
void SoundStop_f()
{
    SND_StopAll();
}

// s_dynamic <explore|action|boss|death|silence>: the dynamic music's state, for testing
void Dynamic_f()
{
    if (Cmd_Argc() != 2) {
        Q_Println("s_dynamic <explore|action|boss|death|silence>");
        return;
    }

    const char* name = Cmd_Argv(1);
    sound::MusicState state = sound::MusicState::Explore;

    if (Q_stricmp(name, "action") == 0) {
        state = sound::MusicState::Action;
    }
    else if (Q_stricmp(name, "boss") == 0) {
        state = sound::MusicState::Boss;
    }
    else if (Q_stricmp(name, "death") == 0) {
        state = sound::MusicState::Death;
    }
    else if (Q_stricmp(name, "silence") == 0) {
        state = sound::MusicState::Silence;
    }

    SND_SetMusicState(state);
}

// A console command of the sound: its name and what runs it.
struct Command {
    const char* name;
    xcommand_t function;
};

// the console's commands, added when a sound opens and removed when it stops
constexpr std::array kCommands{
    Command{.name = "play", .function = Play_f},           Command{.name = "music", .function = Music_f},
    Command{.name = "stopmusic", .function = StopMusic_f}, Command{.name = "soundlist", .function = SoundList_f},
    Command{.name = "soundinfo", .function = SoundInfo_f}, Command{.name = "soundstop", .function = SoundStop_f},
    Command{.name = "s_dynamic", .function = Dynamic_f},
};

// a setting from 0 to 1 as it is applied: at most 1, and a setting under 0 or that is not a number as 0
float UnitInterval(float setting) noexcept
{
    return setting > 0.0f ? std::min(setting, 1.0f) : 0.0f;
}

// a volume setting as a gain: its cube, so that a slider moves the loudness evenly over its whole course, where a linear
// gain crowded the settings heard near 0 (0.05 was -26 dB); now 0.36 gives -26 dB, 0.5 -18 dB, 1 the sounds as recorded;
// at most 1, since a setting above it pushed the mix into the limiter, which raises the quiet sounds (a footstep) against
// the loud ones for that player alone
float VolumeGain(float setting) noexcept
{
    const float position = UnitInterval(setting);
    return position * position * position;
}

// the settings given to the system, at every frame since the console changes them at any time
void ApplySettings(Engine& engine)
{
    const Settings& cvars = engine.cvars;
    sound::System& system = *engine.system;
    system.SetVolumes({
        .effects = VolumeGain(cvars.volume->value),
        .voices = VolumeGain(cvars.volumeVoice->value),
        .music = VolumeGain(cvars.musicVolume->value) * UnitInterval(cvars.musicMult->value),
    });
    system.SetMuteWhenUnfocused(cvars.muteWhenUnfocused->integer != 0);
    system.AllowDynamicMusic(cvars.allowDynamicMusic->integer != 0);
    system.SetMusicDebug(cvars.debugDynamic->integer != 0);
    system.SetReverb(cvars.reverb->integer != 0);

    // another output chosen in the menu or the console: the device moves at the system's next frame
    if (cvars.device->modificationCount != engine.deviceModification) {
        engine.deviceModification = cvars.device->modificationCount;
        system.SetDevice(cvars.device->string);
    }

    // s_show 1: the sound log, each line of it in the console
    const bool log = cvars.show->integer == 1;

    if (log != engine.logging) {
        engine.logging = log;
        system.SetLog(log ? std::function<void(std::string_view)>([](std::string_view line) { Q_Println("{}", line); }) : nullptr);
    }
}

// the sound on the chosen output or the default device, the state kept given back to it (its serial number first, so
// that a restarted sound gives no handle twice), its commands added; false when no device opened
[[nodiscard]] bool Open(Engine& engine)
{
    engine.deviceModification = engine.cvars.device->modificationCount;
    engine.system = sound::System::Create(MakeHost(engine), std::nullopt, engine.silent.Kept().serial, engine.cvars.device->string);

    if (!engine.system) {
        return false;
    }

    for (const Command& command : kCommands) {
        Cmd_AddCommand(command.name, command.function);
    }

    engine.logging = false;
    engine.system->SetLanguage(LanguageOf(engine.cvars.language->string));
    engine.system->SetFocus(engine.focused);
    ApplySettings(engine);
    engine.system->RestoreState(engine.silent.Kept());
    return true;
}

// the sound's settings, the same ones again after the first start
Settings RegisterSettings()
{
    return {
        .initSound = Cvar_Get("s_initsound", "1", cvarFlags_t::CVAR_ARCHIVE),
        .volume = Cvar_Get("s_volume", "0.79", cvarFlags_t::CVAR_ARCHIVE),
        .volumeVoice = Cvar_Get("s_volumeVoice", "1.0", cvarFlags_t::CVAR_ARCHIVE),
        .musicVolume = Cvar_Get("s_musicvolume", "0.63", cvarFlags_t::CVAR_ARCHIVE),
        .language = Cvar_Get("s_language", "english", cvarFlags_t::CVAR_ARCHIVE | cvarFlags_t::CVAR_NORESTART),
        .muteWhenUnfocused = Cvar_Get("s_muteWhenUnfocused", "1", cvarFlags_t::CVAR_ARCHIVE),
        .allowDynamicMusic = Cvar_Get("s_allowDynamicMusic", "1", cvarFlags_t::CVAR_ARCHIVE_ND),
        .show = Cvar_Get("s_show", "0", cvarFlags_t::CVAR_CHEAT),
        .debugDynamic = Cvar_Get("s_debugdynamic", "0", cvarFlags_t::CVAR_CHEAT),
        .reverb = Cvar_Get("s_reverb", "1", cvarFlags_t::CVAR_ARCHIVE),
        .device = Cvar_Get("s_device", "", cvarFlags_t::CVAR_ARCHIVE),
        .musicMult = Cvar_Get("s_musicMult", "1", cvarFlags_t::CVAR_NONE),
    };
}

// the settings registered, then the sound opened unless s_initsound is 0
void Start(Engine& engine)
{
    Q_Println("\n------- sound initialization -------");
    engine.cvars = RegisterSettings();

    if (engine.cvars.initSound->integer == 0) {
        Q_Println("not initializing.");
        engine.openFailed = false;
        return;
    }

    engine.openFailed = !Open(engine);
}

// a start tried again at the frame's time now, its messages printed only if the device opened
void Retry(Engine& engine, int now)
{
    engine.lastOpenTry = now;
    engine.heldMessages.emplace();
    const bool opened = Open(engine);
    engine.openFailed = !opened;
    const std::vector<HeldMessage> messages = std::move(*engine.heldMessages);
    engine.heldMessages.reset();

    if (opened) {
        for (const auto& [kind, line] : messages) {
            Print(kind, line);
        }
    }
}

} // namespace

// a new session's sound: nothing kept from a sound before, the modules registering their sounds again
void SND_Init()
{
    Engine& engine = Running();
    engine.silent.Keep({});
    Start(engine);
}

void SND_Shutdown()
{
    Engine& engine = Running();
    engine.openFailed = false;

    if (!engine.system) {
        return;
    }

    for (const Command& command : kCommands) {
        Cmd_RemoveCommand(command.name);
    }

    engine.silent.Keep(engine.system->SaveState());
    engine.system.reset();
}

// the sound stopped and started again with what it held; kept when the new start fails, for the next one
void SND_Restart()
{
    SND_Shutdown();
    Start(Running());
}

void SND_Frame(int now)
{
    Engine& engine = Running();

    if (!engine.system) {
        if (engine.openFailed && (now - engine.lastOpenTry >= kRetryPeriod || now < engine.lastOpenTry)) {
            Retry(engine, now);
        }

        return;
    }

    ApplySettings(engine);
    engine.system->Frame(now);
}

// the voices' language read when a level starts, since its voices are loaded then
void SND_BeginRegistration()
{
    Engine& engine = Running();

    if (engine.system) {
        engine.system->SetLanguage(LanguageOf(engine.cvars.language->string));
        engine.system->BeginRegistration();
    }
}

void SND_EndRegistration()
{
    if (sound::System* system = Running().system.get()) {
        system->EndRegistration();
    }
}

void SND_StopSounds()
{
    if (sound::System* system = Running().system.get()) {
        system->StopSounds();
    }
}

void SND_StopAll()
{
    if (sound::System* system = Running().system.get()) {
        system->StopAll();
    }
}

void SND_SetFocus(bool focused)
{
    Engine& engine = Running();
    engine.focused = focused;

    if (engine.system) {
        engine.system->SetFocus(focused);
    }
}

void SND_RestartMusic()
{
    if (sound::System* system = Running().system.get()) {
        system->RestartMusic();
    }
}

void SND_LoadZones(const char* map)
{
    if (sound::System* system = Running().system.get()) {
        system->LoadZones(map);
    }
}

void SND_SetMusicLevel(const char* level)
{
    if (sound::System* system = Running().system.get()) {
        system->SetMusicLevel(level);
    }
}

void SND_SetMusicState(sound::MusicState state)
{
    if (sound::System* system = Running().system.get()) {
        system->SetMusicState(state);
    }
}

void SND_OpenStream(sound::Format format)
{
    if (sound::System* system = Running().system.get()) {
        system->OpenStream(format);
    }
}

void SND_QueueStream(std::span<const std::int16_t> samples)
{
    if (sound::System* system = Running().system.get()) {
        system->QueueStream(samples);
    }
}

void SND_CloseStream()
{
    if (sound::System* system = Running().system.get()) {
        system->CloseStream();
    }
}

// the same object for the whole session, whatever sound runs behind it
sound::Api& SND_Api()
{
    static Forward forward(Running());
    return forward;
}
