# Steps 28 and 31: the games under the sanitizers, the Windows programs started without a debugger

Plan steps 28 and 31 ([../PLAN.md](../PLAN.md)), taken together, started on 24 December 2026: the four programs (the dedicated server, the multiplayer's client, Jedi Academy, Jedi Outcast) run under AddressSanitizer (memory read or written out of its place, or already freed) and UndefinedBehaviorSanitizer (what C++ leaves undefined), and started in every way.

## 1. The inventory (24 December 2026)

Windows, scripted sessions: two maps with seven bots for the multiplayer, three maps with NPCs, weapons fired, a saved game loaded and a `vid_restart` for the single players. MSVC's AddressSanitizer build (`windows-msvc-asan`), and clang's with both sanitizers, a build apart that goes on after a report. Linux: section 5.

### 1.1 The starts (step 31)

| program | its own console | output to a file or a pipe, no console |
|---|---|---|
| the dedicated server, clang Release and Debug, MSVC Debug | plays, quits with 0 | access violation before its first line |
| the dedicated server, MSVC Release | plays, quits with 0 | the same by luck; its AddressSanitizer build stops at the same place |
| the three clients, clang Release and Debug, MSVC Release | (no console) | play, quit with 0 |

The cause, by the debugger: `CON_Show` (`src/shared/sys/con_win32.cpp`) uses the console's size without looking whether `GetConsoleScreenBufferInfo` gave one. Without a console the size is what the stack held, and `WriteConsoleOutput` reads that far from its line.

clang's AddressSanitizer stops every program at its start in the C library's `_setmaxstdio` (`src/shared/sys/sys_win32.cpp`): the table of open files was allocated before the sanitizer. With `-maxfds 512`, an option the engine has, the table keeps its size and the programs run.

### 1.2 Memory read out of its place

| what | where | games |
|---|---|---|
| the curved surfaces stitched when a map loads: the detail level of a point is read two places after the right one, past the array at an edge | `R_StitchPatches`, `src/shared/rd-common/tr_patch_stitch.cpp` | the three |
| a trace that ignores nobody (-1): the server reads the entity before the first | `SV_ClipMoveToEntities`, `src/codemp/server/sv_world.cpp` | multiplayer |
| an NPC with no combat point (-1) frees one: the point before the first is read, and its mark written when it is not zero | `NPC_FreeCombatPoint`, `NPC_combat.cpp` | seen in Jedi Outcast, the same code in the three |
| the calls between the engine and the cgame read 8 or 16 arguments, whatever the number given | `VM_Call`, `VM_DllSyscall`, `src/code/client/vmachine.cpp` | the two single players |

### 1.3 Undefined, without an effect seen on x86-64

785 places reported by clang's UndefinedBehaviorSanitizer:

| places | what | where |
|---|---|---|
| 700 | one cause: `BG_Alloc` gives addresses that are multiples of 4, the bots' `bot_state_t` holds pointers and wants 8 | `src/codemp/game/bg_misc.cpp`; read in `ai_main.cpp`, `ai_util.cpp`, `w_force.cpp` |
| 85 | integers and pointers read at an address that is not a multiple of their size | the single player's `msg.cpp`, `net_chan.cpp`, `BlockStream.cpp`, `g_savegame.cpp`, `tr_bsp.cpp`; the renderers' `tr_backend.cpp`, `tr_patch_stitch.cpp` |
| | functions called through a pointer of another type | the image library (`libs/wuffs`), the renderers' table of surfaces, `cl_cin.cpp`, `sv_game.cpp`, Jedi Outcast's `Cmd_Argv` |
| | a negative or too large number made a byte | `tr_surfacesprites.cpp` (the grass; another result on ARM) |
| | a shift by a negative number, an array read as a flat one, an offset taken from a null pointer | `msg.cpp:144`, `tr_marks.cpp:409`, `ratl_common.h:565` |

## 2. The decisions

1. **The defects of sections 1.1 and 1.2** (24 December 2026): all fixed, the renderer's too.
2. **Section 1.3** (24 December 2026): `BG_Alloc` and the other causes fixed; the check of the functions' types turned off for clang (`cmake/Sanitizers.cmake`): harmless on the project's systems, the image library is made so, GCC has no such check.
3. **clang's AddressSanitizer on Windows** (24 December 2026): started with `-maxfds 512`, nothing changed in the code.
4. **Afterwards** (24 December 2026): one pass, its defects fixed at once; nothing added to the VM validations. The sessions are a script of the repository (section 4), for Windows and Linux; Linux in one command.
5. **ThreadSanitizer once, no MemorySanitizer** (24 December 2026): the project has one thread of its own, which receives the multiplayer's packets (`src/codemp/qcommon/net_ip.cpp`), beside the sound library's; MemorySanitizer wants every library built with it, the graphics driver included.
6. **A tricked NPC in the multiplayer has no glow** (24 December 2026): the mind trick's marks hold 64 numbers, an NPC's is greater, so that the glow showed on some tricked NPCs only, and on another NPC which shared the mark.

## 3. What more was found

The sessions made longer, then a pass over what the change of `qboolean` (4 bytes) to `bool` (1) of step 18 could have left, then every game type and every map:

| what | before | now | seen |
|---|---|---|---|
| a game saved while a character says a line its script waits for, Jedi Academy | the script never goes on after the load: an int put to 0 as a pointer, 8 bytes, erased the entity's voice task beside it (every 64-bit build of OpenJK too) | it goes on | in game: `t1_rail/talk_jaden_2` stops at `wait("jtalk")` before, plays to its end now |
| the binoculars and the light goggles while the saber is thrown, Jedi Outcast | they open: the message of "saber thrown", read as 4 bytes, erased "saber lit" in the next byte (since step 18) | refused, as the game means it | in game, pictures of both builds |
| a Jedi with no alert (-1), Jedi Outcast, Jedi Academy, multiplayer; an NPC that looks for an enemy, Jedi Outcast, multiplayer | the alert before the first read | no alert | `jomaps` |
| the bots at the first or the last waypoint of a path | the waypoint before the first read, a crash possible | none | `cty` |
| an opening scene's first picture, single players | its field of view computed before the picture's size was known: 0, nothing drawn | drawn | `jamaps`, `jomaps` |
| a distortion's place on the screen, behind the view, the three games | a value never given, unused after | 0 | `mpmaps` |

The pass on the booleans: 796 entries of the tables that name a field by its offset (the entities', the vehicles', the bots' weapons and items, the saved games') checked by the compiler against the field's type; every address of a `bool` turned into another type's, 109 places in 724 files, found by a clang-tidy query and read. Nothing else than the two defects above. One entry of Raven's names an int as a float (`"type"` for `count`): no map of the two games uses it, left as it is.

## 4. The result on Windows

`docs/modernization/tools/sanitizers/games.py`, 34 programs at once: the dedicated server and a client that joins it; every game type on the dedicated server (three minutes of game each, the match's end and the next with them) and hosted by the client, who joins, shoots, rides a swoop and a tauntaun and dies; every map of the three games; the fights, the saved game and the `vid_restart` of section 1.

| build | reports |
|---|---|
| clang, AddressSanitizer and UndefinedBehaviorSanitizer | none (1 min 05) |
| MSVC, AddressSanitizer | none (1 min 18) |

With clang's build, a client in about fifty stops at its start (an access violation before its window opens, no report) when 14 to 36 start at once: 2 in 144 starts, none in 1,080 of the Release, Debug and MSVC AddressSanitizer builds. Taken as the sanitizer's own, not proven; the same session plays to its end when it is started again.

Two reports in OpenAL Soft (`wasapi.cpp`, Microsoft's own `CONTAINING_RECORD`) are a library's: listed, not counted. The same tool on MSVC's build of before the fixes reports them. The 297 scripted scenarios, bots' swoop, AT-ST and X-wing among them, under clang's two sanitizers: no report, `golden: SAME`, `ghoul2: SAME`, as with the Release build. The 25 tests pass in clang's Release, Debug and AddressSanitizer builds.

The starts (step 31): the dedicated server built with clang and with MSVC, Release and Debug, plays and quits with 0 with a console of its own, its output in a file, without a window and without any handle; the three clients with their output in a file, and in Release without any handle. The scripts that measure the server start it without a debugger.

Not covered: the menus, the cinematics to their end, the mods.

## 5. Linux

`bash docs/modernization/tools/sanitizers/linux.sh` on the Linux VM (Ubuntu 22.04, Mesa's software renderer), from its desktop: GCC's and Clang's builds with AddressSanitizer, UndefinedBehaviorSanitizer and LeakSanitizer play the same sessions and the scenarios, then Clang's ThreadSanitizer. The games' archives are linked in `build/gamedata`.

The first pass (24 December 2026):

| found | by | cause | now |
|---|---|---|---|
| the dedicated server crashes two seconds after its second map, Jedi Outcast at a change of map, Jedi Academy reads a vehicle's freed name | GCC | the game module never unloaded, its last map's data kept: symbols GCC makes unique to the process ({fmt}'s, the standard library's). The Debug build too; no such symbol in Release | `-fno-gnu-unique` for the whole project; `CNavigator::Free` leaves no freed node in its list |
| with 32 dynamic lights at once, none lights the walls | GCC, Clang | the mask of the lights: a shift by 32 (the single player's renderer too) | the 32 lights |
| the flash of two sabers, single players | GCC | a colour of three numbers given where four are read: its transparency was what followed in memory | opaque, as in the multiplayer |
| 11 KB of the NPCs' paths not freed | LeakSanitizer | at the server's end only | freed |
| an effect's list of shaders read as another type | GCC | the cast, the same functions called | no cast |

The server's crash is that one, shown on Windows with the module kept in memory on purpose: 8 sessions of 8 stop at the second map, none of 8 when it is unloaded; no map of the game names a waypoint that does not exist. The bot takes no such waypoint any more (`CheckForShorterRoutes`), which a mod's map could name.

ThreadSanitizer: no report, for a dedicated server, a client that joins it and a game the client hosts. 240 bytes per client are a system library's (its frames without a frame pointer, unloaded at the end): listed, not counted. One session of Clang's pass, `jamaps1` on `t1_inter`, was stopped by hand after four minutes without a line: the main thread waited in Mesa's software driver (`swrast_dri.so`) for the picture to be shown. In the second pass another one, `jamaps2` on `t2_dpred`, waited 278 s and went on by itself.

The second pass, the same day, with these fixes:

| | the 34 programs | the 297 scenarios |
|---|---|---|
| GCC | no report (4 of 34 without one before) | no report, `golden: SAME`, `ghoul2: SAME` |
| Clang | no report | no report, `golden: SAME`, `ghoul2: SAME` |

ThreadSanitizer then found one race, the project's, which the script first listed as SDL's: the program closed the platform layer before it stopped the thread that receives the packets, which reads SDL's clock for each one (`Sys_Exit`, `src/shared/sys/sys_main.cpp`). The network now stops first; no report since.

On the VM's software renderer the client missed the swoop: its view turned down for a number of frames, longer ones. The rides are now played at 8 ms of game a frame, whatever the machine's speed. With GCC the client then rides in the eleven sessions, without a report; with Clang in nine: `siege_desert` was stopped after 15 minutes, its main thread waiting in Mesa's software driver as before, and `ctf4` comes after it (both played by the client in the second pass, without the ride). These pauses, up to seven minutes just after a ride's start, are not on Windows, where the same moment takes two seconds; why the driver waits so long was not looked for.
