# Step 25: one renderer for the single player and the multiplayer, ArcadiaRenderer

Plan step 25 ([../PLAN.md](../PLAN.md)), changed on 14 December 2026: the multiplayer and both single-player games drawn by ArcadiaRenderer, a new Vulkan renderer written apart in its own repository (`E:\Git\ArcadiaRenderer`, MIT licence; its design in `docs/design/README.md`, what ModernJK needs of it in `docs/needs/modernjk/`), in place of today's two OpenGL renderers (`src/codemp/rd-vanilla`, and `src/code/rd-vanilla`, which also builds Jedi Outcast's). JKSunny's Vulkan renderer, the base named when the step was added, is no longer taken. The step waits for ArcadiaRenderer; its part 0 readied the measures of the comparison, taken the day of the change with both renderers (decision 13).

## 1. Parts

| part | what | state |
|---|---|---|
| 0 | the measures of the comparison readied: the harness, the scenes, the trials | ✅ done (14 December 2026): decisions 1 to 13, the harness ([../tools/renderbench/](../tools/renderbench/README.md)), the demos recorded, the single player's `timedemo`, five trials (section 3.3); no reference series before the comparison (decision 13) |
| 1 | what stays in ModernJK written once for the three games, out of the OpenGL renderers (section 4) | ⏳ not started; can start before ArcadiaRenderer exists |
| 2 and later | the change to ArcadiaRenderer, once it is written, measured against today's renderer the same day (decisions 2, 11 to 13) | ⏳ waiting for ArcadiaRenderer |

## 2. Decisions

1. **ArcadiaRenderer as the base** (14 December 2026): a new renderer written apart replaces JKSunny's `rd-vulkan` as the base; the step waits for it, but its part 0 is done now.
2. **The comparison the same day** (14 December 2026): today's renderer kept buildable until the change; both renderers measured the same day on the same machine with part 0's scripts (the drivers, the system and ModernJK will have changed by then); the frame rate without a cap at the same features ("iso feature": the new renderer with today's features only) as well as with the new renderer's own.
3. **Windows with the RTX 5070 Ti only** (14 December 2026): the Linux virtual machine has no graphics card; the Raspberry Pi 4B once arm64 is a target.
4. **The scenes** (14 December 2026, question 1 of section 3.2): the multiplayer's two demos recorded by this build, 60 s each with `com_demoAllSnapshots 1` (16 bots with sabers and the weapons they pick up, the recorder a spectator following the first: `mp/ffa3`, and `mp/ctf2` in capture the flag, the only multiplayer map with weather, its snow; the surface sprites are on one multiplayer map only, `mp/ctf3`'s 24 surfaces, and come from the single player's sessions: [../tools/renderbench/maps_weather.py](../tools/renderbench/maps_weather.py)), and step 34's demo `mp.dm_26`; the single player's five sessions of `sp_sessions.sh`; the main menu.
5. **Two feature sets** (14 December 2026, question 2): the defaults, and the most (MSAA 8×, `r_DynamicGlow` 1, trilinear filtering), at 1920 × 1080 borderless on the main screen.
6. **The graphics clock locked to base** (14 December 2026, question 3): as ArcadiaRenderer's benchmarks, `nvidia-smi -lgc 2300,2300` (the RTX 5070 Ti's base clock, 2.3 GHz on NVIDIA's specifications page), reset after, the clocks, power, temperature and limits logged every 250 ms; one series unlocked, the player's view.
7. **9 runs** (14 December 2026, question 4): per scene, feature set and frame rate, as ArcadiaRenderer's benchmarks; per run the median and the 99th percentile.
8. **The graphics card's and the processor's time per frame** (14 December 2026, question 5, the processor's added): PresentMon's own measures if it sees OpenGL's frames (else OpenGL's timer queries, a temporary patch kept in the tools), the processor's time per frame in milliseconds and its split between the game and the renderer.
9. **PresentMon downloaded** (14 December 2026, question 6): 2.6.1, Intel's, MIT licence, in `C:\Logiciels\PresentMon`, its SHA-256 the release's (`809c339627136cb618b1c702a330045614d90bed42a9a4c74f0d817d8142845a`).
10. **The single player's frames back to back under `timedemo`** (14 December 2026): its main loop given the multiplayer's rule (`src/code/qcommon/common.cpp`: with `timedemo` set, no wait between the frames, what a frame does being `fixedtime`'s), so that its frame rate without a cap is measured past the 1,000 frames a second `com_maxfps 0` keeps (a frame of 1 ms at least, `Com_FramePeriod`); checked by the two release builds.
11. **The series** (14 December 2026), each renderer's at the comparison, the renderers alternated: 9 rounds without a cap with every frame (the noise known before the comparison, whose test needs 9 runs a side: with 3, Mann–Whitney's smallest two-sided p is 0.1), 3 rounds of the capped modes with 2,000 frames a demo at most (their frames come at the cap's pace), one round of every mode with the graphics clock not locked; about 1 h 45 a renderer from the trials' times.
12. **MSVC's build measured** (14 December 2026): the Release build of the Windows virtual machine (`windows-msvc-release`), not clang's, for part 0 and for the comparison.
13. **No reference series before the comparison** (14 December 2026): the measures taken the day of the change only, both renderers alternated; part 0's trials checked the harness with clang's build, MSVC's not yet run through it.
14. **One way of drawing for the three games** (2 January 2027): where the multiplayer and the single player differ, the better way is kept, whichever game it comes from; a game that must keep its own look keeps it by a setting, never by a second copy of the code (section 4.3).
15. **The OpenGL renderers neither repaired nor merged** (2 January 2027): they are removed at the change. What stays in ModernJK leaves them before (section 4.1), and their defects are not carried over (section 4.4).

## 3. Part 0: the measures readied

### 3.1 The machine and today's settings

On 14 December 2026: an NVIDIA GeForce RTX 5070 Ti (driver 617.14), an AMD Ryzen 9 9950X3D; the main screen at 1920 × 1080 and 359 Hz, the second at 144.23 Hz (step 15's vertical sync case, [../tools/pacing/](../tools/pacing/README.md)).

The multiplayer renderer's defaults that a feature set names (`src/codemp/rd-vanilla/tr_init.cpp`): `r_ext_multisample` 0 (no MSAA), `r_DynamicGlow` 0, `r_ext_texture_filter_anisotropic` 16, `r_textureMode` `GL_LINEAR_MIPMAP_NEAREST`, `r_picmip` 0, `r_detailtextures` 1, `r_dynamiclight` 1, `r_flares` 1, `r_surfaceSprites` 1, `r_subdivisions` 4, `r_lodbias` 0. The single player's renderer filters trilinearly by default (`r_textureMode` `GL_LINEAR_MIPMAP_LINEAR`, `src/code/rd-vanilla/tr_init.cpp`), the multiplayer's not: the most feature set gives the three games trilinear filtering.

Two kinds of runs: a fixed frame time without a cap (`fixedtime`, `timedemo 1`: no wait between the frames, both renderers draw the same frames, the most frames a second and each frame's cost), and real time at 100, 125, 144 (vertical sync) and 333 frames a second (the frame times, the presentation's delay, the processor's load).

### 3.2 The decisions asked

Asked on 14 December 2026, each with its options (the recommended first); option a taken the same day for every question (decisions 4 to 9), the processor's time per frame added to question 5:

1. **The scenes.**
   - a. (recommended) the multiplayer: two demos recorded by this build, 60 s each with `com_demoAllSnapshots 1`, 16 bots with sabers and weapons on `mp/ffa3` and a map chosen for its weather and surface sprites (counted in the maps first), and the existing `build/ghoul2/digest/mp.dm_26`; the single player: the five sessions of `sp_sessions.sh`; the main menu (its 3D model and its 2D).
   - b. the existing demo and the five sessions only.
2. **The feature sets measured.**
   - a. (recommended) two: the defaults above, and the most (MSAA 8×, `r_DynamicGlow` 1, trilinear filtering), at 1920 × 1080 borderless on the main screen.
   - b. the defaults only.
3. **The graphics card's clocks.**
   - a. (recommended) as ArcadiaRenderer's benchmarks (its `docs/design/quality.md` section 9): locked to base with `nvidia-smi -lgc` (elevated: one UAC prompt), reset after, logged at each run; one run unlocked, the player's view.
   - b. never locked, logged.
4. **The runs.**
   - a. (recommended) as ArcadiaRenderer's benchmarks: 9 runs per scene and feature set, and an A/A pair for the noise; per run the median and the 99th percentile.
   - b. 3 runs, the best kept (as the server's tick).
5. **The graphics card's time per frame.**
   - a. (recommended) PresentMon's own measure ("GPU busy") if it sees OpenGL's frames (checked first); else OpenGL's timer queries (`GL_TIME_ELAPSED`) around each frame, a temporary patch kept in the tools to apply again at the change.
   - b. not measured: the frame rate and the processor only.
6. **PresentMon** (the copy step 15 used was in a temporary folder, now gone).
   - a. (recommended) downloaded (Intel, MIT licence, its latest release) into `C:\Logiciels\PresentMon`, beside samply, its SHA-256 checked against the release's.
   - b. installed by hand.

### 3.3 The harness and its trials

[../tools/renderbench/](../tools/renderbench/README.md): `renderbench.ps1` runs a series elevated once (PresentMon 2.6.1 with its 2.x metrics, `nvidia-smi`'s lock and log, every run's window put in front and checked each second); `report.py` gives each run and each scene, feature set, mode and clock state; `maps_weather.py` counted the maps' weather and surface sprites. The demos are in `build/renderbench/demos` (not in the repository): `bench_ffa3.dm_26` and `bench_ctf2.dm_26` recorded on 14 December 2026 (the commands in the tools' README, to record them again if the network's format changes before the comparison), `mp.dm_26` step 34's.

Five trials on 14 December 2026, with clang's build (`windows-clang-release`), led to these changes:

| found | change |
|---|---|
| the game's window, started by an elevated script in the background, not in front: Windows composes it (PresentMon's "Composed: Copy with GPU GDI") instead of presenting it directly ("Hardware: Legacy Flip"), in exclusive fullscreen too; `bench_ffa3` about 650 frames a second instead of about 980 | the window put in front through the input of the window in front (`AttachThreadInput`, `SetForegroundWindow`), checked every second: every frame presented directly |
| `com_maxfps 0` keeps a frame of 1 ms: exactly 1,000 frames a second, the graphics card busy 0.15 ms of them | without a cap, the multiplayer's `timedemo 1`; the single player given it (decision 10) |
| PresentMon gives OpenGL's frames their `GPUBusy` and `GPUTime`; its `CPUBusy` is the frame time | decision 8's timer queries not needed; the processor's split between the game, the renderer and the driver from a sampled profile (samply), to write for the comparison |
| the single player's session without a cap drawn in less than a second | the report's window counted in frames, from the 50th after the load |
| the graphics card's memory read every second (`Get-Counter`) | read in one round only (`-Vram`) |

What the trials gave, one run each, the clock locked at 2,295 MHz, indicative only (clang's build, not the one measured: decision 12):

| scene | feature set | frames a second | frame, median | frame, 99th percentile | graphics card busy, median |
|---|---|---|---|---|---|
| `mp.dm_26` | defaults | 1,933 | 0.49 ms | 0.95 ms | 0.13 ms |
| `bench_ffa3` | defaults | 984 | 0.95 ms | 1.68 ms | 0.20 ms |
| `ja_t2_rancor` | defaults | 993 | 0.82 ms | 1.72 ms | 0.27 ms |
| `jo_artus_detention` | defaults | 1,457 | 0.42 ms | 7.86 ms | 0.16 ms |
| the menu | defaults | 2,377 | 0.28 ms | 0.38 ms | 0.22 ms |
| `mp.dm_26` | the most | 950 | 1.01 ms | 1.49 ms | 0.75 ms |
| `bench_ffa3` | the most | 596 | 1.56 ms | 2.80 ms | 0.91 ms |

The processor is the limit, the most feature set included. With the vertical sync at 144 Hz in exclusive fullscreen, 27 ms from a present to the screen (`mp.dm_26`); two runs at 144 Hz gave a 99th percentile of 7.11 and 7.13 ms.

### 3.4 The processor's time split: the game, the renderer, the driver

Taken on 28 December 2026 with samply (4,000 samples a second, [../tools/prof/client_profile.py](../tools/prof/client_profile.py) and [../tools/prof/client_split.py](../tools/prof/client_split.py)), clang's Release build with symbols, 1920 by 1080, uncapped, one profile a scene: orders of magnitude, not a benchmark (the profiler slows the game by up to two fifths, so only its shares are kept, applied to the time of an image without it; the swap, about 0.1 ms an image, is left out).

| scene | images a second | the game | the renderer | the driver | the waits for the card |
|---|---|---|---|---|---|
| `bench_ffa3`, the defaults | 836 | 0.18 ms | 0.39 ms | 0.49 ms | 0 |
| `bench_ffa3`, the most | about 490 | 0.18 ms | 0.48 ms | 0.96 ms | 0.28 ms |
| `bench_ctf2`, the defaults | 1,046 | 0.09 ms | 0.31 ms | 0.32 ms | 0.12 ms |
| Jedi Academy, `t2_rancor` | | 20 % | 23 % | 18 % | 40 % |
| Jedi Outcast, `yavin_swamp` | | 16 % | 52 % | 32 % | 0 |

- The game's column holds what it asks of Ghoul2 (2 to 5 %), which today's renderers compute.
- The driver's time is mostly the draw calls' (`glDrawElements` from the processor's memory: four fifths of it on `bench_ffa3`), which copy the vertices.
- The waits: the flares (`r_flares`, on by default: a pixel of depth read back for each flare on the screen, then a `glFinish` before the swap) and the dynamic glow (`r_DynamicGlow`, off by default: a `glFinish` in the middle of the image). A renderer that never reads back what it has just drawn has neither.
- In game, the graph `cl_frameGraph` shows the game, the renderer with the driver, the waits and the graphics card at each moment ([../CHANGES.md](../CHANGES.md) section 88).

## 4. What stays in ModernJK, and one way of drawing (2 January 2027)

The two OpenGL renderers were compared file by file on 2 January 2027 for ArcadiaRenderer (its `docs/needs/modernjk/`; the differences are in its `three-games.md`): no difference needs two renderers. What follows was checked in ModernJK's code the same day, except the counts marked "its page's". It is provisional and follows the renderer as it is written; nothing of it is started.

### 4.1 What leaves the OpenGL renderers before they are removed

| what | where it is today | copies |
|---|---|---|
| the material scripts | `tr_shader.cpp` | three: both `rd-vanilla` and `src/codemp/rd-dedicated` (the dedicated server reads them too, so the new reader works without a renderer), 3,100 to 3,800 lines each |
| the skins | `tr_skin.cpp` | three, the same |
| the map: its surfaces, lightmaps, fog volumes, grid of light and entities | `tr_bsp.cpp` | two |
| the weather, the wind and the grid that tells the outside from the inside | `tr_WorldEffects.cpp` | two |
| the marks of the shots cut against the map | `tr_marks.cpp`; `tr_decals.cpp` in the multiplayer only | two |
| the grass and the sprites on the ground | `tr_surfacesprites.cpp` | two |
| the shapes built from an entity: electricity, cylinders, lines, beams | `tr_surface.cpp` | two |
| the text: its sheets and its widths | `tr_font.cpp` of each `rd-common` | two; its rewriting is step 26's |
| the skeletons | `src/shared/ghoul2` | one code since step 34, but compiled into each renderer and called through its interface (46 functions in the multiplayer, 52 in the single player) |
| the models, the pictures' decoders, the curved surfaces | `src/shared/rd-common` | one code already, compiled into each renderer |
| what is visible from a place | `tr_world.cpp` | two; the table itself is already the collision library's |

The effects' system is outside the renderers but in three copies of about 8,000 lines: `Fx*` in `src/codemp/client`, `src/code/cgame` and `src/codeJK2/cgame`.

Since today's renderers are measured against ArcadiaRenderer the day of the change (decision 2), what leaves them goes on serving them until then.

### 4.2 What the game asks its renderer, and will answer itself

- **The light at a point.** In both single-player games an enemy notices the player less well in the dark, and a stormtrooper not at all under a threshold (`G_GetLightLevel`, `lightLevel`), from the renderer's grid of light. `G_GetLightLevel` reads the ambient light already multiplied by `r_ambientScale`: the game keeps today's 0.5 for it, whatever look section 4.3 chooses. The multiplayer's server has no such light (255 everywhere); its client asks for it to light a few surfaces (`CG_LightVerts`).
- **The weather at a point**, in Jedi Academy's single player only: outside or not, the rain that hurts, the wind and its gusts (how the characters stand), the shaking, the sparks on a blade.
- **The rest**: the models' sizes and points of attachment, the corners of a door or a pane (`GetBModelVerts`), the map's entities, its far distance, the widths of the texts, a picture's pixels.

### 4.3 The looks to choose

Proposals of 2 January 2027, to confirm. The numbers of maps are its page's.

| look | multiplayer | single player | proposal |
|---|---|---|---|
| a shot's mark on the models built into the map | none (`r_marksOnTriangleMeshes` 0) | yes | the single player's, its code too: the multiplayer's has no test of the triangle's side |
| the distance where a character becomes coarser | `r_lodscale` 5, nearer still from 8 players on (`cl_autolodscale`) | 10: twice as far | the single player's |
| the grass in the wind (1 map, `yavin_swamp`) | 0.3 of the wind's speed, against it | 0.02, with it | the single player's |
| the spot of a shot's light on a wall | a picture of the game, soft at its edge | the same in Jedi Academy; in Jedi Outcast a bright point that fades in a straight line | Jedi Academy's |
| the reflections on metal | the mirrored ray's y and z | its x and y | on pictures side by side |
| the characters in the shade (`r_ambientScale`) | 0.6 | 0.5 | on pictures side by side |
| the dome of the clouds (1 map, `mp/siege_hoth`) | 4,096 units | 65,536: flatter | on pictures side by side |
| the map's fog (2 maps of Jedi Outcast, `yavin_canyon` and `yavin_swamp`) | slow at first, then thick | the same in Jedi Academy; in Jedi Outcast thick from the first metres | on pictures side by side |

### 4.4 The defects not to carry over

| defect | today | in the new code |
|---|---|---|
| the wind counted in images | a step of the wind is an image (`CWindZone::Update`): it changes five times as fast at 300 images a second as at 60; the drops and flakes take their speed in steps of an image too | counted in time |
| the electricity counted in images | its shape is drawn again at random at each image | a pace of its own |
| weather asked and not known | the single player of Jedi Academy can ask for a light snow, a heavy snow and a swirling wind: its renderer prints the list of its commands in the console and draws nothing. Jedi Outcast's number of drops is ignored without a message, as are the numbers written in `vjun1` (2,000) and `mp/ctf2` (1,000). No map of the three games asks for these snows or this wind | to choose with the weather |
| a texture whose size is not a power of two | the single player stops on a fatal error; the multiplayer refuses the file and shows its default picture | taken as it is |

Offered by the interface and asked by nobody, so not in the new one: the additive light, the single player's clip rectangle, the picture for two eyes, the chains of small entities (the function that adds one small entity serves the multiplayer's effects).
