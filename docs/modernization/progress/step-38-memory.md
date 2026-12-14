# Step 38: the engines' memory written once

Plan step 38 ([../PLAN.md](../PLAN.md)), started on 14 December 2026: the two memory managers, copied from Raven's two code bases (the multiplayer's `src/codemp/qcommon/z_memman_pc.cpp`, which holds its hunk too; the single player's `src/code/qcommon/z_memman_pc.cpp`, its hunk in `src/code/qcommon/common.cpp`, built for Jedi Academy and, with `JK2_MODE`, for Jedi Outcast), written once in `src/shared` for both engines; the renderers' and the game modules' memory imports one set; each difference shown and decided. The survey of what recent engines and allocators do: [../surveys/memory-allocators.md](../surveys/memory-allocators.md).

## 1. Parts

| part | what | state |
|---|---|---|
| 0 | the inventory of the two managers and of their callers (section 3), the survey, the memory measured over several maps, the decisions | ✅ done (14 December 2026): the inventory (section 3), the survey ([../surveys/memory-allocators.md](../surveys/memory-allocators.md)), the memory measured (section 4), decisions 1 to 16 (section 2), the saved game's check made to replay (section 4.3) |
| 1 | the library: the blocks, the tags freed together, the arenas, its tests (decisions 3, 11, 12, 15, 17) | ✅ done (14 December 2026, section 5): `src/shared/memory`, `test/memory`; VM validations ALL OK |
| 2 | both engines and the renderers on it, the hunk's one meaning, the new names, each call reviewed (decisions 4, 13, 16) | ⏳ |
| 3 | the defects, in the new code (decision 6) | ⏳ |
| 4 | the modules' imports one set (decision 5) | ⏳ |
| 5 | the review of what allocates outside the zone (decision 16) | ⏳ |
| 6 | the whole program on mimalloc, measured (decision 17) | ⏳ |
| 7 | the end: the load's time and the tick against the code before the step, in the same session (decision 2) | ⏳ |

## 2. The decisions

1. **The step's place** (14 December 2026): now, right after step 34, before step 25 resumes. The step sets the names by which the renderers reach the engine's memory: ArcadiaRenderer, which step 25 waits for, is then joined to the final interface once.
2. **Part 0's order** (14 December 2026): the inventory and the survey at once (readers in parallel, each point verified at the code before it is used), then the memory measured over several maps (the tags, their blocks, the peak; no time), then every decision in one go. The load's time and the server's tick are measured at the step's end, the code before the step and the result in the same session with the same script (the lesson of step 25's part 0, decision 13). The code before the step: the worktree `E:/Git/jka/ModernJK_pre38`, at the commit of step 25's part 0.
3. **A new memory system on mimalloc** (14 December 2026, question 1, option C of the survey's section 5 on mimalloc): the manager written again, cleanly, in `src/shared` after the C++ Core Guidelines, on mimalloc (vendored), the level's memory in linear arenas, the blocks freed one by one on mimalloc; the defects and the leaks fixed, the whole made faster, and every place that allocates reviewed again (the right lifetime, the right moment). Its form's details are decided before the part that writes it. mimalloc taken out on the same day: decision 17.
4. **One meaning of the hunk** (14 December 2026, question 2): for both engines, the level's memory, freed at each map, and the renderer's, freed when it starts again; the single player no longer frees what its server loaded when the client starts its renderer (the `.shader` files read once a map instead of twice, section 4.2). The detail verified in the part.
5. **The modules' memory imports one set** (14 December 2026, question 3): `Malloc(size, tag, zeroed)` and `Free(pointer)` for the game, the cgame and the UI of the three games; the multiplayer's unused imports (`TrueMalloc`, `TrueFree`, `MemoryRemaining`) removed; the multiplayer modules' fixed pools (`bg_pool`, `G_Alloc`, the menus') kept as they are.
6. **The defects fixed in the step** (14 December 2026, question 4): defects 1 to 8 of section 3.11 and the single player's map file freed once its renderer has read it (12 to 20 MB less during each level, section 4.2), each shown before and after in a game, the code before kept until its fix is decided; defect 9 (an allocation per Ghoul2 surface per frame) judged by the time at the step's end; the points of section 3.11's second table verified first.
7. **The allocations counted** (14 December 2026, question 5): `zone_details` prints each tag's allocations since the start beside its bytes and blocks (an addition per allocation, 8 bytes a tag), so that part 0's measure can be made again without a patch.
8. **The manager first** (14 December 2026, question 6): the new manager written first, the defects fixed after it in the new code; then the modules' imports; the load's time and the tick at the end.
9. **mimalloc's last release** (14 December 2026): version 3, its last release when it is vendored (v3.7.2 of 1 December 2026 when it was read, [../surveys/memory-allocators.md](../surveys/memory-allocators.md) [L2]): the version its authors recommend, its heaps allocated from and freed by any thread. Replaced by decision 17.
10. **mimalloc for the engines' memory** (14 December 2026): its own functions, without replacing `malloc` (`MI_OVERRIDE` off); `new` and the standard containers stay on the C library's allocator. Replacing it for the whole program (the survey's option D) is tried in a part of its own at the step's end, measured, and kept if it is faster. Replaced by decision 17, which keeps that part.
11. **The level's linear arenas in blocks of 2 MiB** (14 December 2026; taken from mimalloc until decision 17): filled one after the other, given back at the level's end, as Naughty Dog's tagged heap (the survey's [E21]); no code of each system; a request larger than a block gets a block of its own.
12. **A 16-byte header for the blocks freed one by one** (14 December 2026): their tag and size, in place of today's 36 bytes, so that `zone_details` keeps its figures per tag (and decision 7's count) and the blocks keep 16 bytes' alignment; the arenas count per tag without a header.
13. **New names everywhere** (14 December 2026): the engines', the renderers' and the modules' calls take the new system's names (about 900 calls), each call read again when it changes.
14. **The parts** (14 December 2026): 1, the library (the blocks, the tags freed together, the arenas, its tests); 2, both engines and the renderers on it, the hunk's one meaning; 3, the defects, in the new code; 4, the modules' imports; 5, the review of every place that allocates, outside the zone too (the right lifetime, the right moment: the allocations at each frame, the single player cgame's random draws); 6, the whole program on mimalloc (decision 17), measured; 7, the end: the load's time and the tick, the code before the step and the result in the same session.
15. **No magic numbers** (14 December 2026): the blocks carry no magic number in their header and no tail; the builds with AddressSanitizer of the tests and the fuzzers find the overflows, the blocks freed twice and the pointers the system did not give (mimalloc's debug mode was to check the debug builds too, until decision 17), the release builds check nothing, as Doom 3 BFG's, O3DE's and Unreal Engine's keep such checks to their debug builds (the survey's section 3). Today's tail only sees a write into the 4 bytes after a block, when the block is freed: Jedi Outcast's skin (defect 7) writes 64 bytes past its block and is not seen.
16. **Each call reviewed when it is renamed** (14 December 2026): part 2 renames the calls of the zone and the hunk and reviews each one (its tag, its lifetime, its moment), read once; part 5 reviews what allocates outside the zone (the `new` at each frame, the standard containers, the single player cgame's random draws).
17. **mimalloc taken out** (14 December 2026, after part 1 was first written on it): the library on the C++ allocation functions (`::operator new` without exceptions), the C library's allocator under them. The measure of part 0 (section 4.2) gives the zone at most 97 allocations a second in play, none in the multiplayer, and about 7,000 per map at the loads: the allocator's speed, which mimalloc was for, does not matter there. What it still gave: a heap destroyed whole, for one tag (`G_ALLOC`, 2,093 to 5,413 blocks a level), which a list of the tag's blocks gives as well (16 bytes more per block of that tag only); its debug checks, which AddressSanitizer gives in its builds, and better without it, since it then sees every block itself with the three compilers (mimalloc's tracking of AddressSanitizer was for GCC and clang only); against 1.9 MB of code to keep up to date and its settings to watch (its arm64 default beyond the Raspberry Pi 4, its AddressSanitizer flag that MSVC's link refuses). The one place it may make a difference is the whole program's `new`, made at each frame (the Ghoul2 surfaces, the effects): part 6 keeps that trial, mimalloc vendored again then if the measure asks for it. Decisions 9 and 10 replaced, 11 and 15 without mimalloc.

## 3. Part 0: the inventory (14 December 2026)

### 3.1 The method

- Four readers in parallel, read only: the two managers function by function; the multiplayer engine's callers (with the code of `src/shared` it compiles); the single-player engine's callers (its menus are part of the engine, not a module); the game modules of the three games. Each difference classed as in step 34: form (the same result for every input), type (it follows a difference of types or interfaces), behaviour, a check one copy has, one tree only.
- The points this section's decisions rest on were verified at the code at the step's start (the files and lines cited); the defects found by reading only, not yet reproduced in a game, are marked "read"; those a reader reported and that were not verified again are in section 3.11's second table.

### 3.2 The two managers, function by function

The block: a 32-byte header (`iMagic` 0x21436587, the tag, the size, padding, two links) and a 4-byte tail holding the magic number again; one `malloc` or `calloc` per block (`src/codemp/qcommon/z_memman_pc.cpp:48-66`, `:160-260`; the single player's `:53-81`, `:227-336`). Abbreviations below: MP the multiplayer's `z_memman_pc.cpp`, SP the single player's.

| function | multiplayer | single player | class |
|---|---|---|---|
| static blocks (`Z_Malloc(0)`, `CopyString` of `""` and of one digit) | mutable globals (MP:129-157) | `const` (SP:159-195) | type |
| `Z_Malloc` | one block per call, linked at the list's head, counted per tag, then `Z_Validate`; the alignment ignored (MP:160-260) | the same (SP:227-336); a debug variant never compiled | form |
| `Z_Free` | `void`; a null pointer accepted; a static block ignored; both magic numbers checked, else a fatal error (MP:349-384) | returns `int`, read by no caller; a null pointer read before its address; an empty zone printed and -1 returned; a block's header read after it was freed to find the 'FREE' mark its free wrote (SP:471-513) | behaviour, type |
| `Zone_FreeBlock` | `void` (MP:293-327) | returns the size, writes 'FREE' in the header before `free` (SP:369-408) | a check one copy has |
| `Z_TagFree` | walks the whole list, frees every block of the tag or all with `TAG_ALL` (MP:393-411) | the same (SP:522-540) | form |
| `Z_MorphMallocTag` | moves a block's count from its tag to another (MP:265-291) | the same (SP:341-367) | form |
| `Z_MemSize`, `Z_Size`, `S_Malloc`, `CopyString` | MP:386-389, 331-345, 413-416, 522-538 | the same (SP:515-518, 436-450, 542-552, 806-825); `Z_Size` called by nobody in either | form |
| `Z_Validate` | walks the list when `com_validateZone` is set (MP:96-125) | the same, and reads a byte every 4 KB of each block (SP:111-155) | behaviour |
| `Z_IsFromZone`, `Z_Label` | none | SP:412-432 (the game's `gi.bIsFromZone`), SP:452-467 (compiled out, `DEBUG_ZONE_ALLOCS` off) | one tree only |
| `Com_ShutdownZoneMemory` | removes its commands, frees all, asserts nothing is left (MP:474-488) | the same without the assertions (SP:743-769) | a check one copy has |
| `Com_TouchMemory` | `Z_Validate` (MP:550-559) | the same (SP:835-838) | form |
| `Hunk_Alloc` | `Z_Malloc` of the hunk's tag, always zeroed; its preference ignored (MP:681-684) | declared, never defined; the renderer's `R_Hunk_Alloc` allocates `TAG_HUNKALLOC` and honours its zeroing argument (`src/code/rd-vanilla/tr_subs.cpp:81-84`) | behaviour |
| `Hunk_SetMark`, `Hunk_CheckMark`, `Com_TheHunkMarkHasBeenMade` | the tag becomes `TAG_HUNK_MARK2` (MP:604-607); the two others return whether it has (MP:561-567, 627-634) | empty (`common.cpp:707`); none | behaviour |
| `Hunk_ClearToMark` | frees `TAG_HUNK_MARK2` (MP:616-620) | frees `TAG_HUNKALLOC` and `TAG_HUNKMISCMODELS`, all of its hunk (`common.cpp:716-720`) | behaviour |
| `Hunk_Clear` | shuts the cgame, the UI and the game down, closes the videos, frees both marks, calls the renderer's `HunkClearCrap`, then `VM_Clear` (MP:649-672) | frees its two tags, closes the videos, clears the renderer's `tr` (`common.cpp:729-739`) | behaviour |
| temporary memory | `Hunk_AllocateTempMemory`, `TAG_TEMP_HUNKALLOC`; `Hunk_ClearTempMemory` called by nobody (MP:695-723) | only for the file system, `TAG_TEMP_WORKSPACE` (`src/code/qcommon/files_engine.h:44-51`) | type |
| `Hunk_MemoryRemaining` | 64 MB minus the hunk's tags, below 0 if they pass it (MP:592-595); given to the cgame and the UI, which never call it | none | one tree only |
| `Com_ShutdownHunkMemory` | frees both marks (MP:580-585) | empty | behaviour |

### 3.3 The tags

The two enumerations are ordered differently: a tag has another number in each tree, and the single player's game modules pass it as a number across the module's boundary (`src/code/client/cl_cgame.cpp:1055`).

- In both (26): `ALL`, `CLIENTS`, `CLIPBOARD`, `BSP_DISKIMAGE`, `SPECIAL_MEM_TEST`, `EVENT`, `FILESYS`, `GHOUL2`, `LISTFILES`, `STATIC`, `SMALL`, `MODEL_MD3`, `MODEL_GLM`, `MODEL_GLA`, `ICARUS`, `SHADERTEXT`, `TEMP_WORKSPACE`, `TEMP_PNG`, `IMAGE_T`, `INFLATE`, `DEFLATE`, `BSP`, `GRIDMESH`, `POINTCACHE`, `R_TERRAIN`, `CM_TERRAIN`.
- The multiplayer's only (18): `BOTLIB`, `BOTGAME`, `DOWNLOAD`, `GENERAL`, `VM`, `HUNK_MARK1`, `HUNK_MARK2`, `ICARUS2` to `ICARUS5`, `TEXTPOOL`, `TERRAIN`, `RESAMPLE`, `CM_TERRAIN_TEMP`, `TEMP_IMAGE`, `VM_ALLOCATED`, `TEMP_HUNKALLOC`.
- The single player's only (14): `HUNKALLOC`, `HUNKMISCMODELS`, `AMBIENTSET`, `G_ALLOC`, `MODEL`, `TEMP_TGA`, `TEMP_JPG`, `SND_MP3STREAMHDR`, `SND_DYNAMICMUSIC`, `SND_RAWDATA`, `GP2`, `ANIMATION_CFG`, `SAVEGAME`, `NEWDEL`.
- No allocation in either tree: `SHADERTEXT`, `TEMP_PNG`, `INFLATE`, `DEFLATE`, `BSP`, `R_TERRAIN`, `CM_TERRAIN`; the multiplayer's `ICARUS`, `TERRAIN`, `RESAMPLE`, `CM_TERRAIN_TEMP`, `TEMP_IMAGE`, `BOTGAME` (its two functions have no caller), `VM_ALLOCATED` (its imports `TrueMalloc` and `TrueFree` are called only in comments); the single player's `AMBIENTSET`, `MODEL`, `TEMP_TGA`, `TEMP_JPG`, `SND_MP3STREAMHDR`, `SND_DYNAMICMUSIC`, `SND_RAWDATA`, `SAVEGAME`.
- `TAG_ALL`, meant for freeing everything, is an allocation tag in the multiplayer's automap (`src/codemp/rd-vanilla/tr_world.cpp:681`, `726`; drawn only with `r_autoMapDisable 0`, its default 1; the file save and load at `921` to `987` are live code no caller reaches).
- Tags crossing owners: the single player's engine frees `TAG_G_ALLOC`, which only the game allocates, before each game's start (`src/code/server/sv_game.cpp:918`).

### 3.4 The hunk, and when each engine clears it

| moment | multiplayer | single player |
|---|---|---|
| the program's start | `Hunk_Clear` (`common.cpp:1130`) | `Hunk_Clear` (`common.cpp:1152`) |
| a map's load by the server (`map`, `devmap`, a level's change; the single player's saved game's load too) | `Hunk_Clear` (`src/codemp/server/sv_init.cpp:493`), `Hunk_SetMark` at its end (`:724`) | `Hunk_Clear` (`src/code/server/sv_init.cpp:224`); the empty `Hunk_SetMark` (`:357`) |
| a client joining a remote server, a demo | `Hunk_Clear` (`src/codemp/client/cl_main.cpp:570`) | none |
| a listen server's client loading its renderer | `Hunk_ClearToMark` (`cl_main.cpp:574`) | `Hunk_ClearToMark` at each `RE_BeginRegistration` (`src/code/rd-vanilla/tr_model.cpp:91`), which also frees what the server registered while it loaded the map (every `.shader` file read again) |
| `vid_restart` | `Hunk_Clear` without a local server, `Hunk_ClearToMark` with one (`cl_main.cpp:1134`, `1138`) | `Hunk_ClearToMark` at the new renderer's registration |
| an error that drops the game | `Hunk_Clear` (`Com_CatchError`) | the next `RE_BeginRegistration` |
| the program's end | both marks freed, then all (`src/shared/sys/sys_main.cpp:343-344`) | all (`sys_main.cpp:344`) |

`Hunk_Alloc`'s callers never free a block alone (the multiplayer's botlib through `BotImport_HunkAlloc`, `src/codemp/server/sv_bot.cpp:434-439`; the renderers' world, shaders, skins and models); the multiplayer's renderer tells the server's registrations from the client's by `Com_TheHunkMarkHasBeenMade` (`src/codemp/rd-vanilla/tr_ghoul2.cpp:844`, `tr_skin.cpp:347`).

### 3.5 The zone's checks, a failed allocation, the sizes

- **Checks**: `Z_Free` checks the header and the tail, `Z_Size` and `Z_MorphMallocTag` the header only; `Z_Validate` walks every block only when `com_validateZone` is set (default 0). A corruption found is a fatal error, after which the program's exit frees the whole list, the corrupt block included.
- **A failed allocation** (MP:176-223, SP:248-292): after a failure the engine frees the cached map file (`CM_DeleteCachedMap`), else the images not used by the level, else the models not of the level (`RegisterModels_LevelLoadEnd(true)`), retrying after each with a pause of one second, then prints the tags' details and stops with a fatal error. Neither checks that a renderer is loaded before calling it (`re->` at MP:202, 210 and `re.` at SP:272, 279): before the renderer's load or after its shutdown, the recovery would crash (read).
- **Sizes**: no setting (no `com_hunkmegs`, no zone size): the zone grows with `malloc`. 36 bytes a block beyond the C library's own; the sizes and the counters in `int`. The multiplayer's botlib has a fixed budget of 8 MB of `TAG_BOTLIB` (`sv_bot.cpp:627-631`).
- **Commands**: `zone_stats` (the bytes in use, the peak) and `zone_details` (bytes and blocks per tag), printed too when an allocation fails; `zone_memrecovertest` in debug builds.
- **Threads**: no lock. No thread of the engines allocates, but the Windows dedicated server's console handler (`src/shared/sys/con_win32.cpp:274`), which Windows runs on a thread of its own, and the Unix signal handlers (`src/shared/sys/sys_unix.cpp:62-66`) shut the engine down and free the whole zone while the main thread may be inside it (read).

### 3.6 The renderers' imports

| | multiplayer (`src/codemp/rd-common/tr_public.h:233-240`, `282`) | single player (`src/code/rd-common/tr_public.h:48-52`) |
|---|---|---|
| imports | `Hunk_AllocateTempMemory`, `Hunk_FreeTempMemory`, `Hunk_Alloc`, `Hunk_MemoryRemaining`, `Z_Malloc`, `Z_Free`, `Z_MemSize`, `Z_MorphMallocTag`, `Com_TheHunkMarkHasBeenMade` | `Hunk_ClearToMark` (filled twice, `src/code/client/cl_main.cpp:1221`, `1229`), `Malloc` (`CL_Malloc`, which drops the alignment), `Z_Free`, `Z_MemSize`, `Z_MorphMallocTag` |
| filled by | the client (`cl_main.cpp:2362-2369`, `2407`) and the dedicated server, which links its renderer statically (`sv_init.cpp:810-817`, `856`) | the client (`cl_main.cpp:1221-1229`) |
| the renderer's names | `tr_subs.cpp:40-79` forwards the engine's names to `ri`; `R_Malloc`, `R_Free`, `R_MemSize`, `R_MorphMallocTag`, `R_Hunk_Alloc` (which ignores its zeroing argument), `R_ImageMalloc` in `src/codemp/rd-common/tr_common.h:87-122` | `R_Malloc`, `R_Free`, `R_MemSize`, `R_MorphMallocTag`, `R_Hunk_Alloc` and the engine's `Z_Malloc` and `Z_Free` in `src/code/rd-vanilla/tr_subs.cpp:50-84` |
| the shared code | `src/shared/rd-common/tr_model.cpp` calls the `R_` names; `tr_curve.cpp`, `G2_misc.cpp`, `G2_gore.cpp` call `Z_Malloc` and `Z_Free` by name | the same |

The engine calls back into the renderer from its allocator (the recovery of section 3.5) and from its hunk (`HunkClearCrap`, `R_ClearStuffToStopGhoul2CrashingThings`).

### 3.7 The engines' callers, by lifetime

| lifetime | multiplayer | single player |
|---|---|---|
| the level (freed with the hunk) | the world (`tr_bsp.cpp`, about 20 calls), the shaders (and every `.shader` file's text, `tr_shader.cpp:3700`), the skins, the models' records (`src/shared/rd-common/tr_model.cpp:463`, `512`), the renderer's back end's data (`tr_init.cpp:1543`), the botlib's map data | the same in `TAG_HUNKALLOC` (`src/code/rd-vanilla/tr_bsp.cpp`, `tr_shader.cpp`, `tr_skin.cpp`, `tr_init.cpp:1604`), the triangle soups in `TAG_HUNKMISCMODELS` (`tr_bsp.cpp:546`); the game's `TAG_G_ALLOC` freed before each game |
| kept across levels, purged | the images (`TAG_IMAGE_T`, `tr_image.cpp:881`), the models' files (`TAG_MODEL_*`, beyond `r_modelpoolmegs`, 20 MB), the map's file (`TAG_BSP_DISKIMAGE`, `src/shared/collision/engine/cm_engine.cpp:267`, kept until the next map) | the same, and the `animation.cfg` files (`TAG_ANIMATION_CFG`, `tr_skin.cpp:163`) |
| the program | the cvars' and commands' strings (`TAG_SMALL`), the pk3 files' directories (`TAG_FILESYS`, `src/shared/qcommon/files.cpp`, `q_pk3.cpp`), the clients (`TAG_CLIENTS`), the botlib (`TAG_BOTLIB`), ICARUS (`TAG_ICARUS2` to `5`, `src/codemp/icarus/Memory.cpp:32`) | the same but the botlib and ICARUS (in the game module); the loopback buffers (`TAG_NEWDEL`, `net_chan.cpp:84`) |
| freed by their caller | every file read (`FS_ReadFile`, `TAG_FILESYS`, `files.cpp:1895`), an open pk3 file's 64 KB buffer (`q_pk3.cpp:439`), the decoded images, the screenshots, the cinematic's 256 KB per resampled frame (`cl_cin.cpp:1671`, `1764`) | the same (`cl_cin.cpp:1805`, `2131`), the screen's dissolve at each level's end (`tr_draw.cpp:735`, 16 MiB at 1920×1080) |

Per frame: the cvars and configuration strings changed, the reliable commands' strings, the gore's marks on a hit, a cinematic's resampling, the botlib's routing caches; outside the zone, the multiplayer renderer's `new CRenderableSurface` for each Ghoul2 surface of each frame (`src/codemp/rd-vanilla/tr_ghoul2.cpp:293-321`, deleted when it is drawn), the effects' primitives, the Ghoul2 bone caches.

### 3.8 The game modules

| | memory imports | their own pools | freed |
|---|---|---|---|
| multiplayer game, cgame (`src/codemp/game`, `cgame`) | `TrueMalloc`, `TrueFree` (`g_public.h:398-399`, `cg_public.h:151-152`, the engine's `VM_Shifted_Alloc` in `TAG_VM_ALLOCATED`), called by no live code; `MemoryRemaining` called by nobody | `bg_pool` (game 3,000,000 bytes, cgame 2,048,000, UI 512,000; `bg_misc.cpp:2977-2983`), `G_Alloc` (4 MiB, `g_mem.cpp:46`), the menus' `UI_Alloc` (4 MiB, 128 KiB in the cgame) and strings (2 MiB) (`src/shared/ui/ui_shared.cpp:120-262`), 512 vehicles (`g_utils.cpp:391-414`); a full pool is `ERR_DROP` | only by the module's reload at each map (the free functions of `bg_pool` are empty) |
| multiplayer UI (`src/codemp/ui`) | `MemoryRemaining` only | `bg_pool`, the menus' pools; the C library's `malloc` for the species' lists (`ui_main.cpp:9115-9300`) | at the UI's shutdown |
| Jedi Academy's game and cgame (one module, `src/code/game`, `cgame`) | `gi.Malloc(size, tag, zeroed)`, `gi.Free`, `gi.bIsFromZone` (`src/code/game/g_public.h:261-263`); the cgame's `cgi_Z_Malloc`, `cgi_Z_Free` | `G_Alloc` over `gi.Malloc` in `TAG_G_ALLOC`; ICARUS in `TAG_ICARUS` through its classes' `operator new` (`Q3_Interface.cpp:10324-10332`); a pool of 16,384 timers and a string pool that a release build overflows without a check (`src/code/Rufl/hstring.cpp:51-62`, read) | `TAG_G_ALLOC` by the engine before each game; the entities' strings freed one by one behind `bIsFromZone` |
| Jedi Outcast's (`src/codeJK2/game`, `cgame`) | the same (`src/codeJK2/game/g_public.h:254-256`) | `G_Alloc` in `TAG_G_ALLOC`; ICARUS with the C library's `malloc` and `new` (`Q3_Interface.cpp:8497-8507`) | `TAG_G_ALLOC` by the engine; nothing one by one |
| the single player's menus | part of the engine | `UI_Alloc` and the strings, 4 MiB and 2 MiB; the cgame's HUD menus go into them (`cl_cgame.cpp:1069-1075`) | at their reset |

### 3.9 Memory outside the managers

Both engines use the C library's heap beside the zone: the server's snapshot entities (the multiplayer's `calloc`, `src/codemp/server/sv_init.cpp:546`: 69.7 MB of addresses at a window of 128 messages by its comment, zeroed by the system, so that only the pages stored into are memory in use), the collision's map, the Ghoul2 instances, their bone caches and the gore's sets, the renderers' images' and models' maps, the fonts, the effects (`new` for each primitive), the navigation, the netcodec, the sound library, the saved games' buffers, zlib-ng's state for each open pk3 file. The multiplayer's Ghoul2 vertex space for the server's traces (256 KB) is a `malloc`, the single player's a zone block (`MiniHeap.h:43` and `:51`). No module or engine replaces the global `operator new`.

### 3.10 The code no game reaches

The multiplayer's `Z_Size`, `Hunk_ClearTempMemory`, `Hunk_MemoryRemaining`'s callers, `Hunk_Log` and `Hunk_Trash` (declared only), `TrueMalloc` and `TrueFree`'s callers, `Bot_GetMemoryGame`, the `DETAILED_ZONE_DEBUG_CODE` blocks, `Hunk_Alloc`'s preference, the alignment argument of both engines; the single player's `Z_Size`, `Hunk_Alloc` (declared only), the `DEBUG_ZONE_ALLOCS` code, the second filling of `Hunk_ClearToMark`, the return values of `Z_Validate` and `Z_Free`, Jedi Outcast's `bIsFromZone`.

### 3.11 The defects found

Verified at the code at the step's start (read: not reproduced in a game yet):

| # | defect | where | what a player sees |
|---|---|---|---|
| 1 | The models' files are lost at each `vid_restart`: the cache is a static of the renderer's library, which is unloaded, and `RE_Shutdown` frees none of its blocks; the single player's `animation.cfg` cache the same | `src/shared/rd-common/tr_model.cpp:916`; `src/codemp/client/cl_main.cpp:2152`; `src/code/rd-vanilla/tr_skin.cpp:137` | the memory grows at each `vid_restart`; the lost blocks still count against `r_modelpoolmegs`, so a level's end frees more of the live models (read) |
| 2 | The OpenGL extensions' list is allocated in the hunk, freed by the next `Hunk_Clear`, and kept: the menu "Driver info" (`ui/jamp/videodriver.menu`, the owner draw `UI_GLINFO`) reads it after a map's load | `src/codemp/rd-vanilla/tr_init.cpp:681`, `701`, `716`; `src/codemp/ui/ui_main.cpp:2817` | memory already freed read when the menu is opened after a map (read) |
| 3 | A gore mark's block is four times its size: a size in bytes multiplied by `sizeof(int)` | `src/shared/ghoul2/engine/G2_misc.cpp:526-535` | memory wasted at each mark |
| 4 | With `r_patchStitching 0` (archived, default 1) the curves' grids are never freed | `src/shared/rd-common/tr_curve.cpp:316-322`; `src/codemp/rd-vanilla/tr_bsp.cpp:709-711` | memory lost at each map (read) |
| 5 | The recovery after a failed allocation calls the renderer without checking it is loaded | MP:202, 210; SP:272, 279 | a crash in place of the error's message (read) |
| 6 | The single player's `Z_Free` reads a null pointer's header and a freed block's header; `Z_IsFromZone` reads the header before any pointer it is given, string literals included | SP:412-432, 471-486 | undefined behaviour; nothing seen so far |
| 7 | Jedi Outcast's skin of a name not ending in `.skin` allocates the size of a pointer (8 bytes) for a 72-byte `skinSurface_t` and writes past it | `src/code/rd-vanilla/tr_skin.cpp:376-377` | a heap overflow, if a level registers such a skin (read; whether Jedi Outcast's data does is not checked) |
| 8 | Jedi Outcast's strings package frees with `delete` what it allocated with `new[]` | `src/code/qcommon/strip.cpp:408`, `429`, `527`, `538`, `686`, `694` | undefined behaviour; nothing seen so far |
| 9 | The multiplayer's renderer allocates a `CRenderableSurface` with `new` for each Ghoul2 surface at each frame and loses it when `R_AddDrawSurf` refuses it (a shader seen only with the Force sight, or the surfaces' list full) | `src/codemp/rd-vanilla/tr_ghoul2.cpp:293-321`; `tr_main.cpp:1066-1073` | no loss with the game's data (its only Force sight shaders are walls' textures, `textures/rift/symbol1` to `12`); an allocation per surface per frame |

Reported by a reader, not verified again yet:

| defect | where |
|---|---|
| Jedi Academy's `ShutdownGame` allocates again the game's interface it has just destroyed, through `CIcarus`'s `operator delete` | `src/code/game/Q3_Interface.cpp:6757-6764` |
| A file of length 0 returns 0 with a 1-byte block that callers testing `<= 0` never free | `src/shared/qcommon/files.cpp:1895`; `src/code/game/g_roff.cpp:585-588` and others |
| The ROFF files' note tracks (`new[]`) are never freed: Jedi Academy's `G_FreeRoffs` has no caller | `src/code/game/g_roff.cpp:530-531`, `609` |
| A dropped game (`ERR_DROP`) loses the temporary blocks allocated before it: no tag of temporary memory is ever freed whole | `src/codemp/rd-vanilla/tr_bsp.cpp:1334-1356` and others |
| Jedi Outcast's saved game's screenshot reads its width and height uninitialised when the image does not decode | `src/code/server/sv_savegame.cpp:769-780` |
| The multiplayer's `FS_FreeFile(nullptr)` is a fatal error after a failed read of a module, with `com_unpackLibraries 1` | `src/shared/sys/sys_win32.cpp:565-577` |
| The multiplayer's vehicle files copy a value into blocks of 1,024 and 128 bytes without checking its length | `src/codemp/game/bg_vehicleLoad.cpp:161`, `770` |
| `CG_TestG2Model_f`'s instance is never deleted | `src/code/cgame/cg_view.cpp:102` |

## 4. Part 0: the memory measured (14 December 2026)

### 4.1 The method

- The code before the step (`E:/Git/jka/ModernJK_pre38`, built with clang's release preset) with a counter of `Z_Malloc`'s calls per tag added for the measure only, never committed: `zone_details` then prints a line per tag (its bytes, its blocks, its allocations since the start) and the totals with the clock.
- The multiplayer: `ZONE=1 docs/modernization/tools/ghoul2/model_cache_levels.sh` (a client on a dedicated server, 6 bots, `mp/ffa1` to `ffa5`, `duel1`, `ffa1` and `ffa2` again), the client's and the server's zone printed at the half and at the end of each map's play, a `vid_restart` at the end; the single player: `ZONE=1 docs/modernization/tools/collision/sp_sessions.sh` (the four sessions, printed before and after the player's moves) and `ZONE=1 docs/modernization/tools/ghoul2/sp_save_load.sh`; the processes' peaks by `docs/modernization/tools/memory/peak_memory.ps1`, the tables by `docs/modernization/tools/memory/zone_report.py`.
- No time measured (decision 2). The allocations per second are those between the two prints of a map or a session, over the real time between them; the client's frames are not capped while its window has no focus.

### 4.2 The results

| | the zone at a map's end | its peak | blocks | allocations in play | the process's peak (private, working set) |
|---|---|---|---|---|---|
| multiplayer client | 24.9 to 30.9 MB | 43.1 MB | 5,945 to 12,286 | 0 a second | 866 MB, 234 MB |
| dedicated server | 25.2 MB | 34.1 MB | 1,122 to 1,129 | 0 to 2 a second | 132 MB, 54 MB |
| Jedi Academy, `t2_rancor`, `kor1` | 61.2 MB, 56.0 MB | 71.2 MB, 58.2 MB | 10,722, 9,737 | 18, 48 a second | 444 MB, 213 MB; 432 MB, 194 MB |
| Jedi Outcast, `artus_detention`, `yavin_swamp` | 54.5 MB, 57.5 MB | 60.8 MB, 61.0 MB | 10,088, 6,656 | 97, 4 a second | 352 MB, 191 MB; 309 MB, 180 MB |
| a saved game loaded (`t2_rancor`, `yavin_swamp`) | 61.2 MB, 57.2 MB | 72.0 MB, 61.1 MB | 10,748, 6,479 | | |

The megabytes are of 1,048,576 bytes, as the game's `zone_stats` counts them.

- **The allocations are at the load, not in play**: about 6,900 hunk blocks per map on the multiplayer client (55,021 over eight maps), 15,344 temporary blocks and 11,218 files read; in play the multiplayer allocates nothing from the zone, the single player at most 97 times a second (the gore's marks, the cvars, ICARUS, Jedi Outcast's effects registered in play). What the program allocates outside the zone (`new`, the standard containers) is not counted.
- **The level's memory**: the multiplayer client's hunk is 10.5 MB in 7,642 blocks; the single player's 12.5 to 19.1 MB in 2,172 to 5,838 blocks (`TAG_HUNKALLOC`), plus up to 2.5 MB of triangle soups.
- **The models' files** are the largest part kept across levels: 16.3 MB on the multiplayer client (`MODEL_GLA` 11.3 MB in 3 blocks: the humanoid animations), 11.8 MB on the server, 13.3 to 24.2 MB in the single player.
- **Defect 1 reproduced**: after the `vid_restart`, the multiplayer client's models' files went from 16.3 MB to 32.4 MB (`MODEL_GLA` from 3 blocks to 6): the old renderer's are lost, the new one reads them again.
- **The single player keeps the map's whole file during the level** (`TAG_BSP_DISKIMAGE`, 12.0 to 19.5 MB): its renderer's free is commented out (`src/code/rd-vanilla/tr_bsp.cpp:1434-1443`, "in case we need it to respawn"), but the collision reads the file again at every map's load (`src/shared/collision/engine/cm_engine.cpp:255-258`); the multiplayer's renderer frees it once read (`src/codemp/rd-vanilla/tr_bsp.cpp:1388`).
- **The single player reads every `.shader` file twice a map**: the server's `RE_SVModelInit` (`src/code/server/sv_init.cpp:257`) fills the hunk, then the client's `RE_BeginRegistration` frees it all and starts the renderer again (`src/code/rd-vanilla/tr_model.cpp:91-93`).
- The dedicated server's clients take 10.4 MB (`TAG_CLIENTS`, one block, `sv_maxclients 12`).

### 4.3 The saved game's check made to replay

`sp_save_load.sh`'s loads were not replayed bit for bit: two loads of the same saved game by the same build gave other Ghoul2 digests, and now and then another entity list (Jedi Academy's `t2_rancor`: 497 entities, or a severed limb at another number, in 7 of 23 loads on 14 December 2026; the reference 498, the limb at 589). Step 34 put it down to "the game resuming at the real time"; the cause, found by tracing every random draw of the game's module over four loads of one saved game:

| | before | now |
|---|---|---|
| the loads | the loader starts a new game and loads the saved game; a loaded game does not set the server's cheat flag (`helpUsObi` 0: only `devmap` sets it, `src/code/server/sv_ccmds.cpp:218-228`), so the client resets the cheat cvars when the game starts (`Cvar_SetCheatState`, `src/code/client/cl_parse.cpp:336-338`), `fixedtime` among them (10 before the load, 0 after it, read in the log): the frames after the load run at the real time, the cgame's draws, which share the game's stream (one module in the single player), come at other moments, and the game's later draws differ (a limb's time before it is freed, `LimbThink`, `src/code/game/g_combat.cpp:1417-1420`) | the loader starts with `helpUsObi 1`: four loads of one saved game give the same trace of draws, line for line; two runs of the check, each with its saved game, give the same digests |
| the reference | Jedi Academy 498 entities, list `108ffac8e307f0ac`, 48,956 to 49,520 Ghoul2 calls; Jedi Outcast 292 entities, list `57abb5bfdef7429c`, 46,030 calls | Jedi Academy: digest `97623c2b8176361f`, 54,291 calls, 498 entities, list `a8bb6171b34dd156`; Jedi Outcast: digest `c527ef2404fedc92`, 48,910 calls, 292 entities, list `57abb5bfdef7429c` (the build of step 25's part 0) |

The game itself is unchanged: a player's load of a saved game turns the cheats off, as before. The single player's cgame drawing from the game's stream (the rule of one stream per module, [GUIDELINES.md](../../../GUIDELINES.md) section 7) is noted for the step's review of what each module does at which moment.

## 5. Part 1: the library (14 December 2026)

### 5.1 What changed

- **`src/shared/memory`** ([../../../src/shared/memory/README.md](../../../src/shared/memory/README.md)), after the C++ Core Guidelines, clang-tidy at zero, on the C++ allocation functions (`::operator new` without exceptions, aligned to 16 bytes on the three compilers' 64-bit targets; decision 17): a `memory::System` hands out blocks freed one by one (a 16-byte header, the size and the tag, decision 12), the blocks of a tag freed together (`G_ALLOC`) in a list that `FreeTag` walks (two links of 16 bytes more in front of their header), and two arenas (`LEVEL`, `RENDERER`) in blocks of 2 MiB (decision 11), a request larger than a block in a block of its own; every allocation aligned to 16 bytes; per tag the bytes and the blocks in use and the allocations since the start (decision 7), the total and its peak; a purge function the engine sets, called after a failed allocation while it frees something (no pause); no magic number (decision 15); a null pointer freed does nothing. The tags are today's tags in use of both engines, `ICARUS2` to `ICARUS5` as `ICARUS`, `TEMP_HUNKALLOC` as `TEMP_WORKSPACE`, the automap's `TAG_ALL` as `AUTOMAP`, the hunk's as the arenas' `HUNK`; part 2 sorts them again with the calls it reviews.
- Not yet used by the engines: part 2.
- mimalloc was first vendored (v3.7.2) and built under the library the same day, then taken out (decision 17).

### 5.2 The checks

- `test/memory` (`modernjk.memory`): the blocks and their figures, the zero fill and the alignment, an empty block, a tag freed together with blocks of its list freed alone before (its head, its middle, its tail) and a block of another tag kept, an empty list freed, 100,000 arena allocations over three blocks, a request of 5,000,000 bytes in a block of its own, the other arena apart, the reset, the peak, the purge called twice for a size no machine gives, the sizes a header would overflow refused without a purge, every tag named: passed with clang's release, debug and AddressSanitizer builds (the test runs with `allocator_may_return_null=1`, so that the size no machine gives returns a null pointer under AddressSanitizer as without it).
- clang-tidy (`windows-clang-tidy`) at zero on the library and its test; clang-format 23 without a change; the whole of clang's release build, its 24 tests passed.
- VM validations ALL OK: `modernjk.memory` passed with GCC 15 and clang on Linux (release, debug, AddressSanitizer) and MSVC on Windows (release, debug, AddressSanitizer); no warning.
