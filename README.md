# ModernJK

ModernJK is a fork of [OpenJK](https://github.com/JACoders/OpenJK) that modernizes three games: the multiplayer of Jedi Academy, its single player, and the single player of Jedi Outcast. The work is in progress.

## What it brings

### Rewritten from scratch

The old code of these parts is gone. The new one is shared by the three games (the network's messages are the multiplayer's alone).

| part | in OpenJK | rewritten as | where |
|---|---|---|---|
| **The sound** | the original mixer: 32 channels, no reverb | a sound module on OpenAL Soft, with the reverb of each map | `src/shared/sound` |
| **The window, the keyboard and the mouse** | SDL 2 and a layer inherited from ioquake3 | a new layer on SDL 3 | `src/shared/platform` |
| **The gamepad** | one joystick chosen by its number, without a layout | every gamepad SDL 3 knows, as soon as it is plugged in | `src/shared/platform/gamepad` |
| **The brightness and the anti-aliasing** | the brightness changed the colours of the whole screen | both applied by the game to its own picture | `src/shared/rd-common/output` |
| **The network's messages** | a bit stream and one fixed Huffman table | a codec of its own, trained on recorded games | `src/codemp/netcodec` |
| **The memory** | two memory managers, one in each engine | one, with a third of the blocks | `src/shared/memory` |
| **The logs** | the last lines lost in a crash | written by a thread, nothing lost in a crash | `src/shared/logs` |
| **The build** | OpenJK's CMake files | one CMake project with presets, every library built with it | `CMakeLists.txt`, `cmake` |

### Largely rewritten

These parts keep a piece of the original on purpose, so that the games still answer as they did.

| part | what is new | what is kept | where |
|---|---|---|---|
| **The server's tick** (multiplayer) | the movement and the sending, 100 times a second; the clocks, the prediction | the rules of the game, 20 times a second | `src/codemp/server`, `src/codemp/game` |
| **The collision with the maps** | the search through a hierarchy of boxes, the reading of the map's file, the curved surfaces, the double precision | how a box or a shot is stopped by a wall | `src/shared/collision` |
| **The animated models** (Ghoul2) | the skeletons' computation, the blends between animations, the hits on the models, the reading of their files; one code instead of up to three copies | the ragdoll, the cut limbs, the gore | `src/shared/ghoul2` |
| **The menus, the binds and the console** | the way through the menus by the keyboard or a gamepad, the text fields, the reading of the menus' files; one code instead of two copies | the menus themselves and their scripts | `src/shared/ui`, `src/shared/client` |

**Not rewritten yet**: the renderer. The games still draw with the original OpenGL renderers, which a new one is planned to replace.

### The network and the server (multiplayer)

The messages are rewritten from scratch, the server's tick largely.

- The server runs and sends **100 times a second**. The rules of the game (saber, force powers, weapons, damage) still run 20 times, so that the fights keep their balance.
- The messages are **about 2.5 times smaller** for the same values, which pays for most of the higher rate.
- **Every player is equal**: the same movement and the same delay from a key to the server at 100, 125 or 333 frames a second.
- **No network setting is left** (`rate`, `snaps`, `cl_maxpackets`, `cl_timeNudge`...): the game fixes or computes them.
- A packet is dated when it arrives, by a thread of its own, not when the game gets to it.
- The positions reach the client exactly as the server holds them, and **Windows and Linux compute the same game, to the bit**: the same mathematical functions, random numbers and roundings.
- A demo is complete even after lost packets, about 12 MB an hour with ten bots, and `nextdemo` plays one after another.

### The fights (multiplayer)

- **The other players are drawn 7 to 11 ms behind the server's news**, where OpenJK's default gives about 30 ms, and never at a guessed place.
- **The saber cuts where it is drawn**: the server follows the blade's real path at each of its 100 ticks, 50 to 90 ms nearer the player's command than before. The clashes are resolved once every blade has been followed, so that a player's number in the list decides nothing.
- **A hit is a hit on the drawn body**: the blade, the shot or the missile is tested on the model's own triangles.
- **Shots land where you aim**, at the centre of the screen.
- Your player, your vehicle, the doors, the lifts and the missiles are predicted and drawn where the server has them: a fast lift is drawn 4 units from its place where it was 24, a walking AT-ST under your control less than 1 where it was 16.

### The animations

The computation of the poses and the blends between two animations are rewritten, once for the three games.

A strong attack, seen by the server. Each red line follows one point of the blade during the swing:

| with the original blends | now |
|---|---|
| ![The lines fold and cross at the start of the swing: the blade jumps](docs/images/blade-before.jpg) | ![The lines are side by side arcs: the blade follows its swing](docs/images/blade-after.jpg) |

- **An animation blends into the next without folding the arm.** Half way between two poses far apart, the arm was squashed and flipped, and the blade jumped with it, on the screen and in the hits.
- **A blend starts from the pose you see.** At a change of animation, a swing that bounces for example, the blade could jump by 95 units; it now moves by 10 at most.
- **An arm or a leg keeps its length** between two frames of its animation. In a strong attack the hand was pulled in to 59 % of its length half way.
- An animation played backwards no longer starts with a frame of another one.
- **The other players' blades are drawn where the server has them**: 1.8 units apart on average, where it was 4.3 (at 125 frames a second and 25 ms each way).
- In the single players, the torso no longer jerks when an attack begins or ends in motion: 11.5 degrees in one image at most in the same scene, where it was 62.

### The sound

Rewritten from scratch, on OpenAL Soft.

- **64 sounds at once** instead of 32, the loudest where you stand. The others go on silently and come back when they become loud enough; a new sound no longer cuts the oldest.
- **A clearer sound, closer to the recordings.** The old mixer added everything in 16 bits, cut what was too loud and changed a sound's rate by taking the nearest sample. The "High" quality of the menus even mixed at 22 kHz, which loses everything above 11 kHz. The sounds are now mixed in floating point, at the sound card's own rate and with a proper filter.
- **The reverb of each map**, as its designers made it for the sound cards of the time (EAX), unheard since those cards are gone: the hall you stand in, the next room through its door, the walls and pillars that muffle what is behind them.
- **It is heard sooner**: about 50 ms from the game to the system's mix, against 110 to 116.
- A real Doppler effect, a muffled sound under water, and a loudness measured against the standard of the games played at home (ASWG-R001).
- The output is **chosen in the menus**, and followed when a headset is unplugged and plugged back in. The game can be muted while it is not in front.
- FLAC, WAV, Ogg Vorbis and MP3 files.

The code that asks for the sounds was gone through as well, and many sounds that were wrong are corrected. Among them:

- **A shot was louder at a high frame rate**: 3 copies of its sound at 125 frames a second, 7 at 333. It is now played once at every frame rate.
- **Sounds played twice**: every multiplayer shot (by the weapon and by its muzzle flash), a rocket's explosion, a saber turning on. Fifteen bots joining a game were heard turning their sabers on 60 times; now 25.
- **Sounds that cut one another**: a saber hitting a wall cut the sound of every other one in the level, and each piece of a breaking object cut the piece before. Each now has its own.
- Your own rocket started 18 semitones too high, from a wrong Doppler formula.
- The whole game was mixed too loud, and a crowd was clipped by the sound card. The mix has been lowered to the standard and a limiter holds the peaks.
- The old MP3 decoder cut the end of 3,054 sounds.

### The window, the mouse and the keyboard

Rewritten from scratch, on SDL 3.

- **Window, borderless and exclusive fullscreen.** Alt+Enter, another resolution or another screen is applied in 5 to 18 ms, without a restart of the video (about half a second to three quarters before).
- The menus list **the screen's own resolutions and refresh rates**, and every screen by its name.
- Wayland and X11 on Linux. SDL 3 and OpenAL Soft are built with the game: no library to put beside it.
- A key is dated when it moves, to the nanosecond, and the mouse's movement is never rounded: the same precision at every frame rate.
- In the menus the pointer is the system's own: it moves at the desktop's speed and leaves the window freely.
- **The frame rate is the one you ask**: `com_maxfps 144` gives 144 frames a second, where it gave 166.

| | |
|---|---|
| ![The video page of the menus: display, screen, resolution, refresh rate](docs/images/menu-video.jpg) | ![The second video page: brightness, anti-aliasing](docs/images/menu-more-video.jpg) |
| ![The sound page: device, volumes, reverb, mute when unfocused](docs/images/menu-sound.jpg) | ![The gamepad page](docs/images/menu-gamepad.jpg) |

### The gamepad

Rewritten from scratch, on SDL 3.

- It works as soon as it is plugged in, during a game too, and can be turned off in the menus.
- A bind names a button by its place (`bind PAD_SOUTH +moveup`), the same on an Xbox, a PlayStation or a Nintendo gamepad; the menus show what is printed on yours.
- The left stick moves at the speed of its push and the right one looks, with a dead zone, a response curve, two speeds and inverted axes to set.
- **It drives all the menus**: the cross or the left stick to move, the bottom button to accept, the right one to go back.
- It vibrates with the game: an explosion, a hit taken, a shot, a clash of sabers.

### The menus

The way through the menus is rewritten, once for the three games. The mouse, the keyboard alone and the gamepad each reach every row.

- **An arrow goes to the closest item in its direction.** Before, up and down stepped through every item in the order of the menu's file, the buttons and the rows mixed.
- Enter on a category (Video, Sound, Gamepad...) goes to its first row, and Escape comes back to it.
- **Left and right change every value**: the sliders, the choices, the yes and no rows. Before, most rows took a key only while the mouse's pointer was over them.
- A list is browsed with the arrows, and a saved game can be chosen and loaded without the mouse.
- The pointer is read to the pixel, no longer by steps of 2 to 4 pixels, and two buttons that touch no longer fight for it.
- A text field is edited as the console's line (Ctrl+A, Ctrl+E, Ctrl+V), and a long name stays inside its frame.
- New rows: the display, the screen, the refresh rate, the anti-aliasing, the sound device, the reverb and the gamepad's page (the pictures above).

### The picture

- **The brightness changes the game alone**, at once, in a window as in fullscreen; the desktop keeps its colours, and a screenshot shows what the screen shows. Dark gradients no longer show bands.
- **Anti-aliasing in the menus** (2x, 4x, 8x), applied without a restart.
- A room behind a closed door is no longer drawn.

### The loads

**The maps load about three times as fast.** The graphics driver used to compress every texture while it was loaded, and the game waited for it: a choice of 2003, for the small video memory of the time. The textures are now given as they are in the files, which also keeps their detail, for more video memory:

| | six map loads, before | now | video memory at most, before | now |
|---|---|---|---|---|
| Jedi Academy, multiplayer | 7.1 s | 2.7 s | 218 MB | 555 MB |
| Jedi Academy, single player | 14.5 s | 4.4 s | 356 MB | 993 MB |
| Jedi Outcast, single player | 12.8 s | 4.9 s | 223 MB | 677 MB |

- The new libraries help too: the images are decoded at least twice as fast, and the archives read 1.8 times as fast.
- In the multiplayer, a new player's model is loaded in 20 ms instead of 71: the freeze when the scoreboard first shows the players is that much shorter.
- For a graphics card short of memory, `r_ext_compress_textures 1` brings the compression back.

### The maps and the files

- **The curved surfaces stop what is drawn**: no shot passes between two curved walls or through a lamp any more.
- **A damaged or malicious file is refused with a message** (a map, a model, a menu, a bot's routes) instead of crashing the game or writing in its memory. The checks were run on a thousand models and 144 maps, mods included.

### The single players

- **Your player moves with your key**: on the screen 0 ms after its command, where it took 59 to 66 ms. The shots leave the muzzle with their sound.
- The blows and the shots are judged on the bodies as they are, no longer on what the last image had drawn.
- Jedi Outcast's single player has everything above that is not the multiplayer's own.

### What the game shows of itself

Two graphs at the right of the screen, one above the other:

| | |
|---|---|
| <img src="docs/images/frame-graph.png" alt="The frame graph" width="351"> | **`cl_frameGraph 1`**, in the three games: where the time of an image goes. The game in dark blue, the renderer in light blue, the time lost waiting for the graphics card in grey, and the graphics card's own time as an orange line. The processor and the graphics card work at the same time: the longer of the two holds the frame rate. The time at the left (5 ms here) is the graph's scale, what a column as high as the graph is worth; it follows the game. The swap, the image given to the window, is also the processor's time (with the vertical sync, mostly the wait for the screen): it is in the texts only, not in the columns. (The tall column is this screenshot being written.) |
| <img src="docs/images/lagometer.png" alt="The lagometer" width="291"> | **`cg_lagometer 1`**, in a game on a server, rewritten to count in time (2.4 seconds at every frame rate). From the top: how long your commands wait at the server (cyan; magenta for one that came too late), how far behind the server's news the others are drawn (blue; yellow when the news is late), the ping (green), a lost snapshot (red). |

Also `cg_drawFPS 1`, exact, `netstats` and `svnetstats` for the network and the server's time, `soundinfo` for the sound, and `r_debugSurface 1`, which draws the collision around you (with the cheats on).

### The libraries

The old ones are replaced. Each new one is in `libs/` at a fixed version and built with the game, the same on every system.

| before | now | what it gives |
|---|---|---|
| SDL 2.0.12 (2020) | [SDL 3](https://github.com/libsdl-org/SDL) | the window, the input and the gamepads |
| the original sound mixer | [OpenAL Soft](https://github.com/kcat/openal-soft) | the mixing, the 3D, the reverb, the sound devices |
| an MP3 decoder of 1995 | [dr_libs](https://github.com/mackron/dr_libs), [libFLAC](https://github.com/xiph/flac), [stb_vorbis](https://github.com/nothings/stb) | the sounds decoded correctly, in four formats |
| libjpeg and libpng | [Wuffs](https://github.com/google/wuffs) | the images decoded 2 to 2.4 times as fast, with the same pixels on every system |
| zlib 1.2.8 (2013) and minizip (2010) | [zlib-ng](https://github.com/zlib-ng/zlib-ng) | the game's archives read 1.8 times as fast |
| the mathematical functions of each system | [LLVM libc](https://github.com/llvm/llvm-project/tree/main/libc)'s | the same result on Windows and Linux |
| `printf` and its family | [{fmt}](https://github.com/fmtlib/fmt) | a text whose format is wrong does not compile |

Their authors and licences are in the [credits](#credits).

### And the rest

- Dozens of defects of the original games found on the way are fixed: a crash, a rule that read the wrong number, a script that stopped. They are listed with the others.
- The log keeps its last lines when the game crashes, and the log of the game before is kept.
- The code is in C++23, 64-bit, in one CMake project.

Every change, with its measures before and now, is in **[what ModernJK changes compared with OpenJK](docs/modernization/CHANGES.md)**.

## What it is not

ModernJK is not compatible with OpenJK or the base game: a ModernJK client does not play on their servers, and their demos do not play on ModernJK. **Backward compatibility is not a goal**: the protocol, the file formats, the settings and the game's own code change wherever that gives a better result, and the bugs found on the way are fixed even when the fix changes how the game plays. Every change is listed in [CHANGES.md](docs/modernization/CHANGES.md).

## How it is checked

- **Tests**: 27 test programs, run with MSVC and clang (llvm-mingw) on Windows, with GCC and Clang on Linux.
- **Scripted scenarios** (multiplayer): 297 small scenes played by bots on a server (sabers, weapons, force powers, flags, vehicles), their results compared with the recorded ones. A difference is either a regression, which is fixed, or a change that is wanted: it is then explained and recorded as the new reference ([GOLDEN.md](docs/modernization/tools/gamestats/GOLDEN.md)).
- **The sanitizers**, which find memory read or written out of its place or never freed, what C++ leaves undefined and two threads on the same data: every multiplayer game type, hosted by the dedicated server and by a client, and every map of the three games, and the scenarios above, played without a report ([step-28-sanitizers.md](docs/modernization/progress/step-28-sanitizers.md)):

  | | AddressSanitizer | UndefinedBehaviorSanitizer | LeakSanitizer | ThreadSanitizer |
  |---|---|---|---|---|
  | Windows, MSVC | ✅ | it has none | it has none | it has none |
  | Windows, clang (llvm-mingw) | ✅ | ✅ | it has none | it has none |
  | Linux, GCC | ✅ | ✅ | ✅ | not run |
  | Linux, Clang | ✅ | ✅ | ✅ | ✅ (a server, a client that joins it, a hosted game) |

- **Fuzzing**: the network's messages, the sounds, the maps, the models and the calls the games make to them, the menus' files and the memory, given random data.
- **By hand**, for what changes in the game.

## Documentation

- [What ModernJK changes compared with OpenJK](docs/modernization/CHANGES.md), with the delays before and now.
- [The project's guidelines](GUIDELINES.md): the rules for the code, the documents and the changes.
- [The documentation of the work](docs/modernization/README.md): the study, the plan, the progress and the design surveys.

## Running

ModernJK needs the game data of Jedi Academy (the `base` folder of the `GameData` folder). The multiplayer client is `modernjk.x86_64` (`modernjk.x86_64.exe` on Windows) and the dedicated server `modernjkded.x86_64`; their modules go in the `ModernJK` folder next to them or in `base`. The configuration is `modernjk.cfg` (`modernjk_server.cfg` for the dedicated server), in `~/.local/share/modernjk` on Linux, and on Windows in the game's folder with the builds of the presets (portable) or in `Documents\My Games\ModernJK` otherwise. A configuration of OpenJK (`openjk.cfg`) is not read: copy it under the new name to keep it.

The single-player game is `modernjk_sp.x86_64` (`modernjk_sp.x86_64.exe` on Windows), with its renderer `rdsp-vanilla_x86_64` next to it and its game module `jagamex86_64` in the `ModernJK` folder; its configuration is `modernjk_sp.cfg`, in the same folder as the multiplayer one. Jedi Outcast's single player, in a Jedi Outcast game folder, is `openjo_sp.x86_64` (`openjo_sp.x86_64.exe` on Windows), with its renderer `rdjosp-vanilla_x86_64` next to it, its game module `jospgamex86_64` in the `ModernJK` folder and its `z_ModernJK.pk3` in `base`; its configuration is `openjo_sp.cfg`.

## Building

CMake presets, one per system, compiler and build type. The libraries are in `libs/` and built with the project; on Linux, OpenGL comes from the system, and the development files of X11, Wayland and the sound servers too, whose libraries SDL 3 and OpenAL Soft open at run time. Run the commands from the repository's folder; the programs and modules go to `build/<preset>/bin`.

### Prerequisites

Common:

| what | version |
|---|---|
| CMake | 4.5.0 or later |
| Ninja | any recent release (1.13.2 tested) |

Windows:

| what | version |
|---|---|
| MSVC (Visual Studio 2026) | 19.52.37029 or later |
| or clang with MinGW | llvm-mingw 20261104 (clang 23) tested |

MSVC builds from Visual Studio's x64 environment, for example in a PowerShell:

```
Set-ExecutionPolicy -Scope Process -ExecutionPolicy Bypass
& "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\Tools\Launch-VsDevShell.ps1" -Arch amd64 -HostArch amd64 -SkipAutomaticLocation
```

The programs built with llvm-mingw need its `bin` folder in the `PATH` to run (`libc++.dll`, `libunwind.dll`).

Linux:

| what | version |
|---|---|
| GCC or Clang | GCC 16, Clang 23 tested |
| OpenGL, development files (the client only) | the system's |
| PipeWire, PulseAudio, ALSA and D-Bus, development files, and pkg-config (the client only: OpenAL Soft's backends, required) | the system's (PipeWire 0.3.23 or later) |
| X11 (with Xext, Xcursor, Xfixes, Xi, Xrandr), Wayland, libdecor, xkbcommon, EGL and udev, development files (the client only: SDL 3's video drivers and gamepads, required) | the system's (Wayland 1.18 or later) |

On Debian or Ubuntu, OpenGL and the sound servers, then X11 and Wayland:

```
sudo apt install libgl1-mesa-dev libpipewire-0.3-dev libpulse-dev libasound2-dev libdbus-1-dev pkg-config
sudo apt install libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxfixes-dev libxi-dev libxkbcommon-dev libwayland-dev libdecor-0-dev libegl1-mesa-dev libudev-dev
```

### Commands

| command | what it does |
|---|---|
| `cmake --workflow --preset <preset>` | configures, builds and runs the tests |
| `cmake --build --preset <preset>` | builds again after a change |
| `cmake --build --preset <preset> --target clean` | cleans the build |
| `cmake --workflow --preset <preset> --fresh` | builds from scratch, the configuration included |
| `cmake --install build/<preset> --strip` | installs into `build/install/<preset>` (`JediAcademy`, `JediOutcast`) |
| `cmake --build --preset <preset> --target eal_converter` | builds the converter of the game's EAX zone files, out of the other builds (`tools/eal_converter`, its README) |

### Presets

| preset | what it builds |
|---|---|
| `windows-msvc-release`, `windows-msvc-debug` | everything, with MSVC |
| `windows-clang-release`, `windows-clang-debug` | everything, with clang (llvm-mingw) |
| `linux-gcc-release`, `linux-gcc-debug` | everything, with GCC 16 |
| `linux-clang-release` | everything, with Clang 23 |
| `linux-gcc-server` | the dedicated server and the multiplayer game module (the servers' build), with the C++ library inside: built on Ubuntu 22.04, they run on any system with glibc 2.35 or later (Ubuntu 22.04, Debian 12) and nothing to install |
| `linux-gcc-debug-lto` | everything, in Debug with link-time optimization: a check of the types and declarations across files, which `validate.sh` builds |
| `windows-msvc-asan`, `windows-clang-asan`, `linux-gcc-asan`, `linux-clang-asan` | everything, with AddressSanitizer (and UndefinedBehaviorSanitizer but with MSVC) |
| `windows-clang-fuzz` | the fuzzers: the network codec's, the sound's, the collision's, the models', the menus' and the memory's |
| `windows-clang-tidy`, `windows-clang-cppcheck` | everything, with the report of clang-tidy or cppcheck |

The Release presets build with link-time optimization, the Debug and sanitizer presets without. Everything: the multiplayer client and dedicated server with their renderer and modules, the single-player games of Jedi Academy and Jedi Outcast, a `z_ModernJK.pk3` for each game (from `assets/jka`, installed in `JediAcademy/base`, and `assets/jk2`, in `JediOutcast/base`), the tests, the network codec's benchmarks and tools. The full checks (`validate.sh`, `validate.bat`) are in "How to resume" of [the progress page](docs/modernization/progress/README.md).

### Formatting

The C and C++ code of `src/` and `test/` is laid out by clang-format 23 (`.clang-format`; another major version lays it out differently): `clang-format -i <files>` before a change is handed over, run again until nothing changes. The Linux validation (`validate.sh`) checks it.

## Tools

The programs and scripts beside the game, none of them installed with it:

| tool | where | what it does | how it is built or run |
|---|---|---|---|
| `eal_converter` | `tools/eal_converter` | converts the game's EAX zone files (`eagle/<map>.eal`) into the reverb's zones the sound plays (`assets/jka/eagle`, `assets/jk2/eagle`), each file checked against EalMan | the target `eal_converter`, out of the other builds; `extract.py` takes the zone files out of a game's archives; its [README](tools/eal_converter/README.md) |
| `netcodec_train`, `netcodec_train_client` | `src/codemp/netcodec/tools` | train the network codec's probability tables from recorded traces (`src/codemp/netcodec/src/generated`) | built with the presets (`modernjk_BUILD_TOOLS`); the traces in `docs/modernization/data/traces` |
| `netcodec_bench_codec`, `netcodec_bench_size`, `netcodec_bench_client`, `netcodec_bench_rans` | `src/codemp/netcodec/bench` | the codec's speed and sizes against OpenJK's coder | built with the presets (`modernjk_BUILD_BENCHMARKS`) |
| `validate.sh`, `validate.bat` | `scripts` | the full checks of every preset on Linux and Windows | "How to resume" of [the progress page](docs/modernization/progress/README.md) |
| `ab_*` | `src/codemp/netcodec/scripts` | the A/B timings of two builds | "How to resume" of [the progress page](docs/modernization/progress/README.md) |
| the study's and the surveys' tools | `docs/modernization/tools` | the scripts behind every measurement of the documents: the scripted bot scenarios and their goldens (`gamestats`), the loudness and true peak (`soundlevel`), the sound libraries and decoders (`audiobench`, `audiodec`), the math and random numbers (`mathlib`, `rng`), the inventories of the code (`printinv`, `soundinv`), the culling's prototype (`visibility`) | run by hand, each with its usage at its top; not built by the presets; by subject in [the documentation of the work](docs/modernization/README.md) |

## The use of AI

The modernization is done with an AI assistant, Claude, by Anthropic: it searches the sources, measures, and writes the code, the tools and the documents. Every decision is taken by a person, written in [the plan](docs/modernization/PLAN.md) with its date; every change is built on the three compilers, checked by the tests and the scripted scenarios, tried in game where it changes the game, and committed by a person.

## Credits

- Star Wars Jedi Knight: Jedi Academy and Star Wars Jedi Knight II: Jedi Outcast, by Raven Software, published by LucasArts and Activision; Raven Software and Activision released their source code under the GPLv2 in 2013 ([Jedi Academy](https://github.com/jedis/jediacademy), [Jedi Outcast](https://github.com/jedis/jedioutcast)). The game data is theirs and is not part of this repository.
- The engine of [Quake III Arena](https://github.com/id-Software/Quake-III-Arena), by id Software, released under the GPLv2 in 2005, on which both games are built, and [ioquake3](https://github.com/ioquake/ioq3)'s work on it.
- [OpenJK](https://github.com/JACoders/OpenJK), of which ModernJK is a fork.

The libraries in `libs/`, each under its own licence:

| library | by | used for | licence |
|---|---|---|---|
| [zlib-ng](https://github.com/zlib-ng/zlib-ng) | Jean-loup Gailly, Mark Adler and the zlib-ng contributors | reading the game's archives (`.pk3`) | zlib |
| [Wuffs](https://github.com/google/wuffs) | the Wuffs Authors | decoding the JPEG, PNG and TGA images | MIT |
| [stb_image_write](https://github.com/nothings/stb) | Sean Barrett | writing the screenshots (JPEG, PNG) | public domain |
| [LLVM libc](https://github.com/llvm/llvm-project/tree/main/libc) (its math functions and text-to-float parser) | the LLVM contributors | the same floating-point results on every platform and compiler | Apache 2.0 with LLVM Exceptions |
| [gsl-lite](https://github.com/gsl-lite/gsl-lite) | Martin Moene | spans in the single-player code | MIT |
| [{fmt}](https://github.com/fmtlib/fmt) | Victor Zverovich and the {fmt} contributors | every printed and formatted text, its format checked at compile time | MIT |
| [SDL](https://github.com/libsdl-org/SDL) | Sam Lantinga and the SDL contributors | the window and the input (SDL 3, linked statically) | zlib |
| [OpenAL Soft](https://github.com/kcat/openal-soft) | Chris Robinson and the OpenAL Soft contributors | playing the sound: mixing, 3D, reverb, the sound device | LGPL 2 or later |
| [libFLAC](https://github.com/xiph/flac) | the Xiph.Org Foundation and the FLAC contributors | decoding the FLAC sounds | BSD (Xiph.Org) |
| [dr_mp3 and dr_wav](https://github.com/mackron/dr_libs) | David Reid (dr_mp3's decoder from lieff's minimp3) | decoding the MP3 and WAV sounds | public domain or MIT-0 |
| [stb_vorbis](https://github.com/nothings/stb) | Sean Barrett | decoding the Ogg Vorbis sounds | public domain or MIT |
| [EalMan](https://github.com/senneschall/EalMan) | senneschall | reading the game's EAX zone files (`eagle/<map>.eal`) for their converter, `tools/eal_converter`, which writes the reverb's zones the game plays; the game does not link it | LGPL 2.1 |

The methods the code implements:

- the random numbers (`src/shared/qcommon/q_rand.cpp`): [xoshiro128++](https://prng.di.unimi.it/), by David Blackman and Sebastiano Vigna; [SplitMix64](https://doi.org/10.1145/2660193.2660195), by Guy Steele, Doug Lea and Christine Flood, for the seeds; integers in a range by [Daniel Lemire's unbiased method](https://arxiv.org/abs/1805.10941);
- the reverb's zones (`src/shared/sound/zones`): the zone of a point and a sound's obstruction and occlusion as Creative's EAX Manager computed them, after EalMan's rewrite of it (checked equal on every zone file by `tools/eal_converter`); EAX's reverb, obstruction and occlusion turned into EFX's values as OpenAL Soft's own EAX layer turns them;
- the network codec's entropy coder (`src/codemp/netcodec`): [rANS](https://arxiv.org/abs/1311.2540), the asymmetric numeral systems of Jarek Duda, after the design of Fabian Giesen's [ryg_rans](https://github.com/rygorous/ryg_rans), whose `rans_byte.h`, public domain, is in netcodec's benchmark for comparison.

The study of the network codec used client demos recorded and supplied by a player. The prototype of the anti-wallhack culling (`docs/modernization/tools/visibility`, not part of the game) uses [tinybvh](https://github.com/jbikker/tinybvh), by Jacco Bikker, and [bvh](https://github.com/madmann91/bvh), by madmann91, both MIT, which are not in this repository.

## License

GPLv2, as OpenJK: see [LICENSE.txt](LICENSE.txt); the copyright notices of the files are kept, and every file ModernJK changed carries `Copyright (C) 2026, ModernJK contributors` (the GPLv2's section 2(a) asks the modified files to say so). The libraries in `libs/` keep their own licences (Credits).
