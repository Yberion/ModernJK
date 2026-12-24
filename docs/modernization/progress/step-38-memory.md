# Step 38: the engines' memory written once

Plan step 38 ([../PLAN.md](../PLAN.md)), started on 14 December 2026: the two memory managers, copied from Raven's two code bases (the multiplayer's `src/codemp/qcommon/z_memman_pc.cpp`, which holds its hunk too; the single player's `src/code/qcommon/z_memman_pc.cpp`, its hunk in `src/code/qcommon/common.cpp`, built for Jedi Academy and, with `JK2_MODE`, for Jedi Outcast), written once in `src/shared` for both engines; the renderers' and the game modules' memory imports one set; each difference shown and decided. The survey of what recent engines and allocators do: [../surveys/memory-allocators.md](../surveys/memory-allocators.md).

## 1. Parts

| part | what | state |
|---|---|---|
| 0 | the inventory of the two managers and of their callers (section 3), the survey, the memory measured over several maps, the decisions | ✅ done (14 December 2026): the inventory (section 3), the survey ([../surveys/memory-allocators.md](../surveys/memory-allocators.md)), the memory measured (section 4), decisions 1 to 16 (section 2), the saved game's check made to replay (section 4.3) |
| 1 | the library: the blocks, the tags freed together, the arenas, its tests (decisions 3, 11, 12, 15, 17) | ✅ done (14 December 2026, section 5): `src/shared/memory`, `test/memory`; VM validations ALL OK |
| 2 | both engines and the renderers on it, the hunk's one meaning, the new names, each call reviewed (decisions 4, 13, 16) | ✅ done (14 December 2026, section 6: decisions 18 to 27; the engines' part of the library, `src/shared/memory/engine`; the single player's `.shader` files read once a map) and audited (22 December 2026, section 7: decisions 28 to 35); VM validations ALL OK |
| 3 | the defects left, in the new code (decision 6; section 7.4 tells which), the string pool of the single player's game that a release build overflows (section 3.8) with them | ✅ done (23 December 2026, section 8: decisions 36 to 44) and audited the same day (section 8.4: decisions 45 and 46); VM validations ALL OK |
| 4 | the modules' imports one set (decisions 5 and 29) | ✅ done (23 December 2026, section 9: decisions 47 to 54); VM validations ALL OK; audited the same day (section 9.4: decision 55), the audit's fixes validated on the VMs with part 5, ALL OK |
| 5 | the review of what allocates outside the zone (decision 16) | ✅ done (23 December 2026, section 10: the allocations in play counted, what is never given back looked for; decisions 56 to 62) and audited the same day (section 10.6); VM validations ALL OK |
| 6 | the whole program on mimalloc, measured (decision 17) | ❌ cancelled (23 December 2026, decision 63) |
| 7 | the end: the load's time, the tick and the processes' memory against the code before the step, in the same session (decision 2) | ✅ done (24 December 2026, section 11: decisions 64 to 67): the loads and the tick the same, the memory the same but 3.5 MB reserved by decision 40; the whole step audited the same day (section 11.4: decisions 68 to 72); VM validations ALL OK |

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
15. **No magic numbers** (14 December 2026; changed by decision 29, which puts a mark back in the header): the blocks carry no magic number in their header and no tail; the builds with AddressSanitizer of the tests and the fuzzers find the overflows, the blocks freed twice and the pointers the system did not give (mimalloc's debug mode was to check the debug builds too, until decision 17), the release builds check nothing, as Doom 3 BFG's, O3DE's and Unreal Engine's keep such checks to their debug builds (the survey's section 3). Today's tail only sees a write into the 4 bytes after a block, when the block is freed: Jedi Outcast's skin (defect 7) writes 64 bytes past its block and is not seen.
16. **Each call reviewed when it is renamed** (14 December 2026): part 2 renames the calls of the zone and the hunk and reviews each one (its tag, its lifetime, its moment), read once; part 5 reviews what allocates outside the zone (the `new` at each frame, the standard containers, the single player cgame's random draws).
17. **mimalloc taken out** (14 December 2026, after part 1 was first written on it; the C++ allocation functions replaced by the C library's, decision 31): the library on the C++ allocation functions (`::operator new` without exceptions), the C library's allocator under them. The measure of part 0 (section 4.2) gives the zone at most 97 allocations a second in play, none in the multiplayer, and about 7,000 per map at the loads: the allocator's speed, which mimalloc was for, does not matter there. What it still gave: a heap destroyed whole, for one tag (`G_ALLOC`, 2,093 to 5,413 blocks a level), which a list of the tag's blocks gives as well (16 bytes more per block of that tag only); its debug checks, which AddressSanitizer gives in its builds, and better without it, since it then sees every block itself with the three compilers (mimalloc's tracking of AddressSanitizer was for GCC and clang only); against 1.9 MB of code to keep up to date and its settings to watch (its arm64 default beyond the Raspberry Pi 4, its AddressSanitizer flag that MSVC's link refuses). The one place it may make a difference is the whole program's `new`, made at each frame (the Ghoul2 surfaces, the effects): part 6 keeps that trial, mimalloc vendored again then if the measure asks for it. Decisions 9 and 10 replaced, 11 and 15 without mimalloc.
18. **The engines' side of the library** (14 December 2026, part 2's question 1): an engine part, `src/shared/memory/engine`, which each engine compiles as it does the collision's: one `memory::System` per program, reached by free functions in the engine's style: `Mem_Allocate(size, tag, fill)` for `Z_Malloc` and `S_Malloc`, `Mem_Free` for `Z_Free`, `Mem_FreeTag` for `Z_TagFree`, `Mem_Allocate(arena, size, tag, fill)` for `Hunk_Alloc`, `Mem_TagBytes` for `Z_MemSize`, `Mem_CopyString` for `CopyString`; `Hunk_Clear` named `Com_ClearLevel` (it still shuts the modules and the videos down). The renderers define the same names over `ri`, which the code they share with the engines calls. The zeroing `bool` becomes `memory::Fill`; `memory::Tag` has a header of its own (`src/shared/memory/tag.h`), which `q_shared.h` includes, so that the modules do not include the rest of the library's headers.
19. **The arena of each allocation** (14 December 2026, question 2): one rule for both engines, the renderer choosing: what is registered before the client's renderer has started (the server's registrations, the bots' data) goes into `Arena::LEVEL`, reset when the server loads a map; what the started renderer registers goes into `Arena::RENDERER` (`Arena::RENDERING` in the code, decision 28), reset by the engine at each stop of the renderer (each map, `vid_restart`). The dedicated server puts everything into `LEVEL`. `Hunk_SetMark`, `Hunk_CheckMark`, `Com_TheHunkMarkHasBeenMade`, the single player's import `Hunk_ClearToMark` and the bots' check of the mark are removed. The single player's first start of its renderer after a map's load keeps what its server registered (decision 4); a `vid_restart` empties both arenas in the single player and in the multiplayer without a local server, as today.
20. **The tags sorted** (14 December 2026, question 3): `HUNK` replaced by what the arenas hold: `WORLD` (the renderer's map, the curves' grids, the single player's triangle soups), `SHADERS`, `SKINS`, `MODELS` (the models' records), `RENDERER` (the back end's buffers, the extensions' list) and `BOTLIB_LEVEL` (the bots' map and chat files), named `RENDER_BUFFERS` and `BOTS_LEVEL` in the code, and `BOTLIB` `BOTS` (decision 28); the latter outside the bots' budget of 8 MB of `BOTLIB` (`src/codemp/server/sv_bot.cpp:627-631`), by which the bots free their routes' caches when less than 1 MB is left (`src/codemp/botlib/be_aas_route.cpp:1594`): counted in `BOTLIB`, the arena's bytes would change the bots' play. `TEXTPOOL` and `GP2` are one `PARSER` (the same GenericParser2); `BSP_DISKIMAGE` is named `MAP_FILE`, `IMAGE_T` `IMAGES`, `POINTCACHE` `WEATHER`, `NEWDEL` `LOOPBACK`.
21. **The modules' tags** (14 December 2026, question 4): `memtag` replaced by `memory::Tag` everywhere in part 2, the game modules included (59 uses), both trees' `tags.h` removed; the single player cgame's tag, a number across its system call (`src/code/client/cl_cgame.cpp:1055`), converted there. The modules' imports keep their form until part 4.
22. **No static blocks** (14 December 2026, question 5; replaced by decision 32, its estimate having missed the configuration strings): `Mem_CopyString` always allocates, and a request of 0 bytes gets a block, in place of today's static blocks for `""`, `"0"` to `"9"` and `Z_Malloc(0)` (`TAG_STATIC`, which `Z_Free` recognised by their header and did not free; the library has no such block, and freeing one would be undefined). Over 400 of the multiplayer's cvars have an empty or one-digit value (counted in its `Cvar_Get` calls), each kept with its default: about 1,000 blocks, 35 to 70 KB by estimate, allocated at the program's start.
23. **The models' files read with their tag** (14 December 2026, question 6): `FS_ReadFile` takes a tag (`FILESYS` when none is given), and the models' cache passes the tag of the file's extension (`.md3`, `.glm`, `.gla`); `Z_MorphMallocTag` and its two `ri` imports are removed. A file's type is known from its header only once it is read: a file whose header does not match its extension is counted under its extension's tag.
24. **The temporary memory** (14 December 2026, question 7): blocks freed one by one, `Mem_Allocate(size, memory::Tag::TEMP_WORKSPACE)` and `Mem_Free`; `Hunk_AllocateTempMemory`, `Hunk_FreeTempMemory`, `Hunk_ClearTempMemory` and their two `ri` imports removed.
25. **The purge** (14 December 2026, question 8): today's order (the map's file, the images not of this level, the models not of this level), without a pause, each step only when its owner is loaded (defect 5 fixed in that code, shown in part 3); then `zone_details` and a fatal error naming the size and the tag, as today. `zone_memrecovertest` (5 MB blocks allocated until a purge happens: today, the machine's whole memory first), `com_validateZone` and `Com_TouchMemory` removed (the cvar's default, 0, checked nothing).
26. **The commands** (14 December 2026, question 9): `zone_stats` and `zone_details` keep their names, which the tools and the documents use; `zone_details` prints the lines the tools read (`ZONETAG <tag> bytes=<n> blocks=<n> calls=<n>`, `ZONESTATS bytes=<n> blocks=<n> peak=<n> calls=<n> msec=<n>`) and a line per arena with its reserved bytes, which `docs/modernization/tools/memory/zone_report.py` reads too.
27. **Part 2 in one commit** (14 December 2026, question 10): the code the engines share needs the new names in both at once; no time measured in it (part 7 measures the load's time and the tick).
28. **The names the macros forced kept** (22 December 2026): `Arena::RENDERING`, `Tag::RENDER_BUFFERS`, `Tag::BOTS` and `Tag::BOTS_LEVEL`; `RENDERER` and `BOTLIB` are compile definitions of the project, which would have had to be renamed (17 and 25 uses).
29. **The mark back in the header, the game's blocks in an arena of their own** (22 December 2026; decision 15 changed): the 4 bytes the 16-byte header left unused hold a mark, so that `Mem_Free` refuses in every build, with a message, what is not a block in use (memory of an arena, another allocator's, most blocks freed twice), at no memory and one comparison. The blocks of a tag freed together (`G_ALLOC`) lie in an arena of their own, rounded up to a power of two, one given back the next given for its size (after the pool of `soal_core`, the core library of a port of Skies of Arcadia Legends): the list and its 16 bytes a block, and the table of addresses part 2 had added, are gone. Whether a text is the game's own block (`gi.bIsFromZone`, 32 calls) is answered by the address first, within the few blocks of that arena, then by the mark in front of it: no byte is read in front of a literal, as the old zone did, nor of the number a saved game's load can leave in a saber's model. Part 4 keeps the question as the single player's third import: having the game copy each literal instead touches about 250 places, where one forgotten corrupts the heap.
30. **The `.shader` files' text kept, the shaders made again** (22 December 2026; decision 4's extent): the client's start of the renderer makes its own shaders and models' records again (about 0.4 MB beside the server's); keeping the server's tables too would need `R_Init` to clear all of `tr` but them, for no gain a player sees.
31. **The C library's allocation functions** (22 December 2026; decision 17's changed): `std::calloc` for a zeroed block, `std::malloc` for the others. `::operator new` then a fill wrote every page of a large zeroed block: a dedicated server's working set 57.2 MB in place of 46.6 (0.87 MB for each client's slot nobody uses). An exception to R.10 of the C++ Core Guidelines, in [GUIDELINES.md](../../../GUIDELINES.md) section 5.
32. **The short texts shared again** (22 December 2026; decision 22 replaced): `Mem_CopyString` gives one shared text for `""` and for each digit, which `Mem_Free` knows by their addresses, without a header. Decision 22 counted the cvars only: every configuration string is set to `""` at each map's load, 1,700 in the multiplayer, 1,300 in Jedi Academy, 1,024 in Jedi Outcast; without the shared texts a listen server had 3,277 blocks more.
33. **The arenas keep a block, a large request apart** (22 December 2026; decision 11 made precise): at its reset an arena keeps one block of 2 MiB, so that one emptied often takes nothing from the system (300 small records of a frame: 0.7 µs, where it was 14 and `new` and `delete` take 6; what part 3 or 5 needs for the surfaces of each frame, defect 9); a request over 256 KB that the block being filled has no room for takes a block of its own, that block going on being filled (the renderer's arena on Jedi Outcast's `yavin_swamp` 20.4 million bytes in place of 22.0; on `t2_rancor` 20.1 in place of 19.9, its last block being hardly used). In the builds with AddressSanitizer what an arena has not given is marked, with a gap behind each allocation: a write past one is reported, as past an ordinary block.
34. **The memory outlives the program's end, its purge raises nothing, the console's signals on the main thread** (22 December 2026): the engine's `System` is never destroyed (a renderer's library still loaded after an error inside an error frees its gore marks later); the purge is `noexcept`, as an allocation is in progress; on Windows Ctrl+C or the console's closing, which Windows tells on a thread of its own, is taken by the main thread at its next read of the console, where the handler shut the server down while the main thread ran (section 3.5).
35. **Defect 2 fixed in part 2** (22 December 2026; decision 6's order changed for it): the OpenGL extensions' list freed at each map lay in a small block of the heap, whose page stayed readable; in an arena's block of 2 MiB, its read by the menu "Driver info" would likely crash. The multiplayer keeps the driver's own text, as the single player does.
36. **The models' files freed when the renderer stops** (23 December 2026): by `RE_Shutdown`, with the images, and the single player's `animation.cfg` files with them; a `vid_restart` already read them again. Keeping them in the engine would save an estimated 10 to 15 ms of each `vid_restart` for a cache handed from one library to the next.
37. **A gore mark's matrices removed** (23 December 2026): with the size made right, the two matrices written after it would have run past the block; nothing reads them.
38. **`r_patchStitching` removed** (23 December 2026): the patches stitched, as its default did; the leak went with the setting.
39. **The single player's map file kept** (23 December 2026; decision 6 changed for it): the 8.5 to 20 MB stay during the level, so that a death or a saved game of the same level does not read them again (7 to 18 ms).
40. **The Ghoul2 surfaces among the frame's data, in this part** (23 December 2026; decision 6 left defect 9 to the step's end): it was a leak too. The single player's ring of 2,048 in both renderers was shorter, and wrong with many players.
41. **A full string pool is an error** (23 December 2026): it ends the game with a message; a pool that grows was not judged worth it at 8 % of use.
42. **Defects 7 and 8 fixed** (23 December 2026), though no data of the games reaches the first.
43. **Six points of section 3.11's second table fixed** (23 December 2026): the empty files, the ROFF files' notes, Jedi Outcast's screenshot, `com_unpackLibraries`, the vehicles' texts, `testG2Model`.
44. **Two points left as they are** (23 December 2026): the interface that Jedi Academy's `ShutdownGame` makes again to free ICARUS, then frees (nothing lost; the other order would close ICARUS over an interface still full, for no gain); the temporary blocks of a load that fails (about 1 MB of grids at most on `mp/ffa3`, a sub-BSP's file; the map's own file is freed at the next load), since freeing all temporary memory at a drop would free blocks still in use, and each of the fifty or so places that take some would have to be reviewed.
45. **The audit's four points fixed** (23 December 2026, section 8.4): a skeleton's animation file compared before it is kept, the ROFF notes' `delete[]` in the multiplayer and their free in Jedi Outcast, the commands of an interrupted frame not executed when the renderer stops.
46. **The single player's screen dissolve ended when the renderer stops** (23 December 2026, section 8.4): an older defect, met by the audit's measure.
47. **The single players' imports take the engine's names** (23 December 2026; decision 5's names replaced, after decision 13): `gi.Mem_Allocate(size, tag, fill)`, `gi.Mem_Free(block)`, `gi.Mem_Holds(address, tag)`, as the renderers' imports; the engine gives its own functions, without a function between.
48. **A text freed by one function** (23 December 2026): `G_FreeString` beside `G_NewString` in Jedi Academy's game, in place of 31 copies of "is this text the game's own? then free it".
49. **The multiplayer's memory imports removed, none given in their place** (23 December 2026; decision 5's extent): no module allocates through the engine; an import nobody calls would be tested by nothing.
50. **`Mem_Holds` kept in Jedi Outcast** (23 December 2026), which never calls it: one set for the two single players.
51. **The single players' cgames allocate through the game's imports** (23 December 2026): they are in the game's module and already call `gi` 747 times; the two system calls, their translation for Jedi Outcast and the check of a tag passed as a number go.
52. **One container allocator for the two single players** (23 December 2026): `src/code/qcommon/safe/memory.h`, which GenericParser2's lists use, without the engine's branch, which nothing compiled, nor the smart pointer nobody used; Jedi Outcast's copy removed.
53. **The sabers' texts freed** (23 December 2026, section 9.2), found when the calls were read: they stayed until the level's end.
54. **The player's sound folder's name and a map's shooter's client freed** (23 December 2026, section 9.2): the two remainders of the same kind met with decision 53's; the other texts replaced without a free stay the level's.
55. **The audit's points fixed, in a commit of their own** (23 December 2026, section 9.4), before part 5, whose VM validations cover them.
56. **A turned model's copy asked for only by a trace that may reach it** (23 December 2026, section 10.2): the collision built the shape of a moving model at each new angle for every trace that named it, far ones included.
57. **The Ghoul2 instances' array freed when the renderer stops** (23 December 2026, section 10.3), once it is stored for the next one.
58. **The message of a saved game that cannot be opened** (23 December 2026, section 10.4): made without a fixed buffer; Jedi Outcast's text read as printf's.
59. **A team vote's text copied to its own size** (23 December 2026, section 10.4).
60. **The effects' primitives left on `new`** (23 December 2026): about 2,250 a second in the multiplayer at most, all given back; a pool in the three games for a time no player sees was not judged worth it.
61. **The single player's cgame keeps drawing from the game's stream** (23 December 2026), as decided on 25 November 2026 ([step-30-random-seed.md](step-30-random-seed.md)): about 360 calls to change for nothing a player sees.
62. **The audit's points fixed** (23 December 2026, section 10.6), before the VM validations.
63. **The whole program on mimalloc not tried** (23 December 2026; the part decision 17 had kept): at most 3,900 allocations a second in play (section 10.1), too few for an allocator's speed to be seen.
64. **The loads timed in four programs** (24 December 2026): the multiplayer's client hosting its game, the dedicated server, Jedi Academy and Jedi Outcast, three maps each, the code before the step and the step's in alternate sessions (reference, new, new, reference).
65. **The tick on Windows, the VPS only if it differs** (24 December 2026): three rounds of `tick_windows.sh`; the VPS with GCC only if the two builds are more than 1 % apart.
66. **The memory's peaks taken from the loads' sessions** (24 December 2026): no session more; the detail by tag was compared in section 7.3.
67. **The program's folder found with a path written with `/`** (24 December 2026, section 11.3), fixed after the measures' binaries were set aside, so that they stay those of part 5's commit.
68. **An audit of the whole step** (24 December 2026, section 11.4): one reader over the step's seven commits, for what the parts' own audits could not see.
69. **The server shut down before the client at a fatal error or a signal** (24 December 2026, section 11.4), as the single player's errors did.
70. **An empty text copied is no text, in Jedi Outcast too** (24 December 2026, section 11.4): `G_NewString` gives null, as Jedi Academy's.
71. **An entity's scripts' names and second model freed with it, Jedi Academy** (24 December 2026, section 11.4; decision 55 completed): at most 6 KB a level in the game's own maps, but nothing keeps them.
72. **The step's leftovers removed** (24 December 2026, section 11.4).

## 3. Part 0: the inventory (14 December 2026)

### 3.1 The method

- Four readers in parallel, read only: the two managers function by function; the multiplayer engine's callers (with the code of `src/shared` it compiles); the single-player engine's callers (its menus are part of the engine, not a module); the game modules of the three games. Each difference classed as in step 34: form (the same result for every input), type (it follows a difference of types or interfaces), behaviour, a check one copy has, one tree only.
- The points this section's decisions rest on were verified at the code at the step's start (the files and lines cited); the defects found by reading only, not yet reproduced in a game, are marked "read"; those a reader reported and that were not verified again are in section 3.11's second table.

The lines this section cites are those of the code before the step (the worktree `E:/Git/jka/ModernJK_pre38`), several files being gone since.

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

## 6. Part 2: both engines and the renderers on the library (14 December 2026)

### 6.1 What changed

- **The engines' part of the library** (decision 18): `src/shared/memory/engine` (`mem_public.h`, `mem_engine.cpp`), compiled by each engine, after the C++ Core Guidelines (clang-tidy at zero with the library's checks): one `memory::System` for the program, made at its first use by the main thread; an allocation that fails once the purge has freed what it could prints `zone_details` and stops the program with a fatal error naming the size and the tag, as before; the commands `zone_stats` and `zone_details`. Each tree's own part, `qcommon/mem_engine.cpp`: the purge (`Mem_Purge`) and the level's end (`Com_ClearLevel`). Both `z_memman_pc.cpp` and both `tags.h` are removed; the tags, the fill and the arenas are in `src/shared/memory/tag.h`, which both trees' `q_shared.h` include.
- **The names** (decision 13), what replaces what:

| before | now |
|---|---|
| `Z_Malloc`, `S_Malloc` (tag `SMALL`), the renderers' `R_Malloc`, the single player's `CL_Malloc` | `Mem_Allocate(size, tag, fill)` |
| `Z_Free`, `R_Free`, `R_ImageFree`, `Hunk_FreeTempMemory` | `Mem_Free` |
| `Z_TagFree` | `Mem_FreeTag` (`G_ALLOC` only, the one tag freed together) |
| `Z_MemSize`, `R_MemSize` | `Mem_TagBytes` |
| `CopyString` | `Mem_CopyString` (the short texts shared, decision 32) |
| `Hunk_Alloc`, `R_Hunk_Alloc` | `Mem_Allocate(R_RegistrationArena(), size, tag, fill)`, the tag the content (decision 20), the arena the renderer's (decision 19); the bots' `Mem_Allocate(memory::Arena::LEVEL, size, memory::Tag::BOTS_LEVEL, memory::Fill::ZERO)` |
| `Hunk_AllocateTempMemory`, `R_ImageMalloc` | `Mem_Allocate(size, memory::Tag::TEMP_WORKSPACE)` (decision 24) |
| `Hunk_Clear` | `Com_ClearLevel` (the multiplayer's still shuts the modules and the videos down) |
| `Hunk_ClearToMark` | `Mem_Reset(memory::Arena::RENDERING)` |
| `Z_IsFromZone` (the single player game's `gi.bIsFromZone`) | `Mem_Holds`: the address, then the mark in front of it (decision 29) |
| `Z_MorphMallocTag` | the models' file read with its tag (decision 23): `FS_ReadFile(name, buffer, tag)`, the renderers' `ri.FS_ReadFileWithTag`; the default `.gla` in `MODEL_GLA` |
| `re->HunkClearCrap` | `re->ClearRegistrations` |
| `Hunk_SetMark`, `Hunk_CheckMark`, `Com_TheHunkMarkHasBeenMade`, `Hunk_ClearTempMemory`, the renderer's `Hunk_MemoryRemaining`, `Z_Size`, `Z_Validate`, `Com_TouchMemory`, `com_validateZone`, `zone_memrecovertest`, the static block of `Z_Malloc(0)` | removed |

- **The interfaces**: the renderers' imports `Mem_Allocate`, `Mem_AllocateInArena`, `Mem_Free`, `Mem_TagBytes`, `FS_ReadFileWithTag` in place of the eight of the multiplayer and the five of the single player; `REF_API_VERSION` 24 in the multiplayer, 28 in the single player; the single players' `GAME_API_VERSION` 21, as the tags' numbers their games pass changed (section 7). The modules' imports keep their form until part 4 (decision 21): their 59 tags are `memory::Tag`'s; the single player cgame's tag, a number across its system call, is checked against the tags' count there, and its size (`CG_Z_MALLOC`); the multiplayer's `MemoryRemaining`, which no module calls, gives 64 MB.
- **The names the macros take**: `RENDERER` and `BOTLIB` are compile definitions (`-DRENDERER` of the renderers and the Ghoul2 fuzzers, `-DBOTLIB` of the bots' library), which no enumerator can take: the arena of decision 19 is `Arena::RENDERING`, the tags of decision 20 `RENDER_BUFFERS`, `BOTS` (the bots' budget) and `BOTS_LEVEL` (the bots' map and chat files).
- **The arenas** (decision 19): each renderer has a flag, `r_clientStarted`, set at the start of `RE_BeginRegistration` and cleared by `RE_Shutdown`; `R_RegistrationArena()` gives `LEVEL` before it, `RENDERING` after it; the dedicated server's renderer always `LEVEL`. The multiplayer's listen server tells its server's registrations from its client's by that flag in place of the mark (`G2_ShouldRegisterServer`, `RE_RegisterServerSkin`); the dedicated server's renderer, which has no client, always registers for the server. The engine resets the arenas where it freed the hunk's parts before: `Com_ClearLevel` (both: a map's load by the server, the program's start, the client joining a remote server or a demo, the multiplayer's `vid_restart` without a local server, the single player's return to the menu after a disconnection or an error, which part 2 had first missed, section 7), the multiplayer's client with a local server (`RENDERING`: its renderer's restart in `CL_FlushMemory` and `vid_restart`), the single player's `vid_restart` (both).
- **The single player's `.shader` files read once a map** (decision 4): the text of every `.shader` file, which its server's registration (`RE_SVModelInit`) reads into the level's arena, is kept by the client's start of the renderer (`R_InitShaders` reads the files only while it holds no text) and forgotten when the arenas are emptied (`R_ShaderTextFreed`, through `R_ClearStuffToStopGhoul2CrashingThings`) or the renderer's window closed (`RE_Shutdown`: glibc may keep its library loaded); a `vid_restart` reads them again into the renderer's own arena. The shaders themselves are made again by the client, as before.
- **The calls reviewed** (decision 16): 310 calls of the zone and the temporary memory converted by a script that reads each call's arguments (the tags mapped, the zeroing argument a `memory::Fill`), the hunk's 90 by the file they are in (`tr_bsp.cpp` and `tr_curve.cpp` `WORLD`, `tr_shader.cpp` `SHADERS`, `tr_skin.cpp` `SKINS`, `tr_model.cpp` `MODELS`, `tr_init.cpp` `RENDER_BUFFERS`), the rest by hand; then each call read again in the diff. The multiplayer renderer's hunk blocks are all zeroed, as `Hunk_Alloc` did; the single player's as each call asks, as `R_Hunk_Alloc` did. Found on the way: the multiplayer world's size (`worldData.dataSize`, for listing only) measured as the difference of two `Hunk_Alloc(0)`, which the zone always gave the same static block (0 bytes): read by nothing, removed; the casts to `int` that `Z_Malloc`'s size asked for removed (the clipboard's text no longer refused past 2 GB). The defects of section 3.11 are left as they were, but defects 2, 5 and 6 (section 7.4).
- **The tools**: `zone_details` prints the lines the measuring tools read and a line per arena (`ZONEARENA <arena> reserved=<n>`, decision 26); the collision's replay tool's copies of the code before the library keep their old names, declared beside them (`docs/modernization/tools/collision/replay/reference/zone.h`, `reference_sp/qcommon.h`); the Ghoul2 fuzzers' and netcodec's legacy bench's stubs on the new names.

### 6.2 The checks

| check | result |
|---|---|
| clang's release build | no error, no warning; its 24 tests passed (`modernjk.memory` included) |
| clang's debug build | no error, no warning; its 24 tests passed |
| clang's AddressSanitizer build | no error, no warning; its 24 tests passed; the game under it stops at its start in the C library's `_setmaxstdio` (`src/shared/sys/sys_win32.cpp`), before the engine allocates (the game under the sanitizers is plan step 28) |
| clang-tidy (`windows-clang-tidy`) | zero on the library, its test, the engines' part (`mem_engine.cpp`) and the collision's (`cm_engine.cpp`) |
| clang-format 23 | no change |
| the scenarios | `golden: SAME`, `ghoul2: SAME` |
| the demo `build/ghoul2/digest/mp.dm_26` | `broadsword 1` bd34cf76efcbe988 (647,341 calls), `broadsword 2` f21cb299273e82f8 (689,568): the same |
| the single player's sessions (references of the settings of that day, replaced in section 7.3) | `ja_t2_rancor` 2402352d9d9bf885, `ja_kor1` 26992bf38c0ce45d, `jo_artus_detention` e994d52ce86da954, `jo_yavin_swamp` a834fde8f6b44036, `ja_ragdoll` a9991c69289cdd77: the same |
| the saved game (`sp_save_load.sh`; the same) | Jedi Academy 97623c2b8176361f, 54,291 calls, 498 entities, list a8bb6171b34dd156; Jedi Outcast c527ef2404fedc92, 48,910 calls, 292 entities, list 57abb5bfdef7429c: the same |
| the Ghoul2 calls' fuzzers against part 1's (`digest_fuzz.sh`) | SAME: 16,255, 6,057, 11,997 and 13,621 inputs |
| a listen server (`devmap mp/ffa3` with 4 bots, `vid_restart`, `map mp/ffa1`) and the single player's `vid_restart` (`t2_rancor`), by a script | no error; the multiplayer's level's arena (2 MiB, its bots' and its server's registrations) kept across the `vid_restart`, its renderer's made again; the single player's both emptied, the `.shader` files read again once |

The references of part 1 were played again on part 1's code at the part's start, all the same.

### 6.3 The memory

Measured at the audit's end, on the audited code: section 7.3.

## 7. Part 2's audit (22 December 2026)

### 7.1 The method

Seven readers in parallel over part 2's code before its commit (the library, the arenas' lives in the multiplayer and in the single player, the calls converted in the engines and in the renderers, the decisions and the documents, how a block is told), each point verified in the code, then by a run where one could show it, before its fix; the library measured beside the one it replaced and beside another project's (`soal_core`, the arena and the pool of a port of Skies of Arcadia Legends, 22 December 2026).

### 7.2 What it found and changed

| found | before the audit | now |
|---|---|---|
| the single player's return to the menu (part 2's regression, reproduced) | the level's memory kept until the next map: 72,063,350 bytes in the menu after `t2_rancor`, where the code before the step had 53,886,677 | emptied (`Com_CatchError`): 53,886,650 |
| a large zeroed block (part 2's, measured) | every page written: a dedicated server's peak working set 57.2 MB in place of 46.6 | as the system gives it: 46.3 MB (decision 31) |
| the `.shader` files' text at a single player's `vid_restart` on Linux (part 2's, read) | with the libraries glibc keeps loaded (GCC's debug and AddressSanitizer builds), read after its arena was emptied | forgotten when the renderer closes its window |
| the single players' `GAME_API_VERSION` (part 2's) | not raised, though the tags' numbers changed: a game of before loaded, its blocks under another tag | 21 |
| the empty and one-digit texts (decision 22) | a block each, 1,700 more at each multiplayer map | shared (decision 32) |
| the game's own strings told by a table of addresses | an entry a block, 352 µs for 5,400 blocks where the list alone took 134 | by address and mark (decision 29): 21 µs |
| the arenas (decision 33) | every block given back at a reset; a large request's predecessor's end lost; a write past an allocation unseen by AddressSanitizer; a first request of 0 bytes a fatal error | a block kept, the end used, the write reported, an address |
| the extensions' list (defect 2) | a likely crash of the menu "Driver info" after a map | the driver's text (decision 35) |
| Ctrl+C on a Windows dedicated server | the server shut down by another thread; an assertion of the debug builds | by the main thread, tried on both builds: ended in 0.09 s |
| `CG_Z_MALLOC` | the size and the tag read with bits the call does not define | their 32 bits |
| the vehicles' files' buffers in the single player (256 KB and 1 MB) | in `G_ALLOC` | in `TEMP_WORKSPACE`, their lifetime |
| a second zero fill of the clients when `sv_maxclients` changes | every slot's pages written | none |

Older defects met on the way, fixed too:

| defect | before | now |
|---|---|---|
| a demo played while hosting (reproduced) | "CM_ClipHandleToModel: bad handle 0", the demo dropped: the server ended a frame later and took the demo's collision with it | the server ended first (`CL_PlayDemo_f`) |
| a `vid_restart` in the frame of a map's load (reproduced in the single player) | "Ghoul2 model was reloaded and has changed, map must be restarted": the game dropped, the server's Ghoul2 instances not kept | kept, the map plays |
| a skin's line without a shader, on a server (a mod's; read) | a null shader read: a dedicated server stopped by a player's model | a default shader |
| `fx_explosion_trail` with `fxfile2`, `misc_teleporter` (custom maps; read) | a string two entities shared, freed by the first | a copy each |
| an empty text of the translated strings (a mod's; read) | a buffer of 0 bytes read and written past | room for its end |

Checked and right: 447 converted calls read again beside their old lines (about 265 of the engines, 182 of the renderers), none wrong but those above; every path of the multiplayer between two starts of its renderer; the models' cache; the import tables. The comments that still told of the hunk, the zone and the tags' old files are corrected, and five lines of commented-out code that would not have compiled.

### 7.3 The checks and the memory

The single player's sessions and saved games read the machine's own `modernjk_sp.cfg`: a setting changed on 16 December 2026 changed `ja_t2_rancor`'s digest with every build, the code before the step's too. `sp_sessions.sh` and `sp_save_load.sh` now start from the game's defaults, as the multiplayer's scripts do; the references are new, the same with the code before the step and the audited code:

| | digest | calls |
|---|---|---|
| `ja_t2_rancor` | e3dacb8d847d7e3c | 255,599 |
| `ja_kor1` | 5d2fe0ac81903b44 | 240,064 |
| `jo_artus_detention` | 373aaa80ef2c810c | 306,210 |
| `jo_yavin_swamp` | 8f4a9177288e0602 | 352,417 |
| `ja_ragdoll` | 1578b03a6a3ba21c | 139,328 |
| saved game, Jedi Academy | eb623a83948fd855 | 53,178 (496 entities, list 23527b07ada6a93e) |
| saved game, Jedi Outcast | 4a202e80e8cfe3e1 | 42,610 (288 entities, list 45c0e6467a115560) |

- The scenarios `golden: SAME` and `ghoul2: SAME`; the demo and the four Ghoul2 fuzzers (47,930 inputs) the same as part 1's code.
- `docs/modernization/tools/memory/rare_paths.sh`: seven clients at once (12 s) through the paths no other check takes (a level left for the menu, a `vid_restart` in a level, while hosting and in the frame of a load, a demo while hosting): no error, the arenas emptied each time; `docs/modernization/tools/memory/console_signal.py`: Ctrl+C sent to a dedicated server in a console of its own, in the debug and the release builds.
- `test/memory` extended (what is not a block refused, any address asked of `Holds`, memory given again zeroed, a purge that frees and allocates, a failed arena's request); a fuzzer of the library, `src/shared/memory/fuzz` (`memory_fuzz`): sequences of allocations and frees, each block's bytes and the figures checked at each step, under AddressSanitizer: 19,853 sequences in 61 s, no finding once its first (a freed block of fewer than 8 bytes written while marked, in the sanitizer's builds only) was fixed.
- clang's release, debug and AddressSanitizer builds without a warning, their 24 tests passed; clang-tidy at zero on the library, its test, its fuzzer and the engines' part. VM validations ALL OK: GCC 15 (release, debug, AddressSanitizer) and clang (release, AddressSanitizer) on Linux, MSVC (release, debug, AddressSanitizer) on Windows, no compiler warning, the 24 tests passed in each.

| | the code before the step | the audited code |
|---|---|---|
| dedicated server, `mp/ffa1`: zone, blocks, peak working set | 26,468,274 bytes, 1,125, 46.1 MB | 26,468,265 bytes, 1,049, 46.3 MB |
| its client: zone, blocks | 26,741,101 bytes, 9,106 | 26,741,094 bytes, 3,194 |
| listen server, `mp/ffa3`: zone, blocks | 57,955,786 bytes, 12,704 | 57,955,777 bytes, 3,968 |
| Jedi Academy, `t2_rancor`: zone, blocks | 63,198,906 bytes, 10,617 | 63,238,811 bytes, 4,896 |
| the menu after it | 53,886,677 bytes | 53,886,650 bytes |

(The working sets in millions of bytes; the blocks counted now are those freed one by one, an arena's allocations having no header.) The 137 `.shader` files are read once a map in place of twice.

The library beside what it replaced, microseconds, the least of many rounds (Ryzen 9 9950X3D, clang, one thread):

| | the zone before | part 2 before the audit | now | `soal_core` |
|---|---|---|---|---|
| 7,642 requests of a level, zeroed then written, and their end | 1,000 | 1,220 | 1,120 | 106 (it keeps all its memory) |
| the game's 5,400 blocks, half of them freed alone, then all | | 280 (without the table) | 21 | 15 |
| 300 records of a frame, the arena then emptied | (`new` and `delete`: 6) | 14 | 0.7 | 0.2 |

(`docs/modernization/tools/memory/library_bench.cpp`; the first column's game blocks and the second column by the audit's own program, on the code of that moment.) What is left of the first line is the first write to memory the system gives anew, about 1 ms a map: keeping a level's 10 to 20 MB in the menu to save it was not judged worth it.

### 7.4 The defects of section 3.11 now

Fixed: 2 (decision 35), 5 (the purge asks a loaded renderer only), 6 (no header read in front of a pointer the system did not give). Left to part 3: 1, 3, 4, 7, 8, 9 and the single player's map file kept. Defect 7 (Jedi Outcast's skin of 16 bytes written as 72) now writes over the next allocation of its arena where it wrote past its heap block. Of the section's second table, seven of the eight points still match the code; the eighth, a dropped game's temporary blocks, was not read again.

## 8. Part 3: the defects left (23 December 2026)

### 8.1 What the reading and the games showed

Each defect of section 3.11 read again at the code of part 2, then shown in a game where one could show it (`docs/modernization/tools/memory/leaks.sh`; the surfaces, the names and the map's read counted by lines added for the measure and taken out):

| defect | shown |
|---|---|
| 1, the models' files at a `vid_restart` | 14.8 MB more at each in the multiplayer (`mp/ffa3`), 23 MB in the single player (`t2_rancor`) |
| 3, a gore mark's size | 5.2 MB for 642 marks of a demo. The size was not only four times too large: after what it counts, each mark wrote two matrices of 48 bytes, which the excess hid and which nothing reads |
| 4, the curves' grids with `r_patchStitching 0` | 1.57 MB after five maps |
| the single player's map file | 8.5 to 20 MB kept during the level (thirteen levels); 7 to 18 ms to read it again, the disk's cache warm |
| 7, Jedi Outcast's skin | every skin the game registers ends in `.skin`: only a mod's name of 64 characters or more, cut, reaches it |
| 9, the Ghoul2 surfaces | not only a matter of time: a scene without a world has no glow's pass, by which a surface with a glowing shader was freed. In the sabers' menu with `r_DynamicGlow 1` and the hilt `single_5`: 4,518 surfaces allocated in 1,000 frames, none freed; 4,518 freed with the glow off |
| the string pool | at most 5,232 of its 65,536 bytes used over thirteen levels, each played for a few seconds. A second defect: a name whose hash is 0 got the handle 0, "no string", and was read as empty (none of the 18,703 names of the two games' maps, models and timers) |

Of the second table, seven points were right; of the vehicles' files, only the vehicles' own texts (128 bytes) overflowed, the weapons' being cut to their 1,024 bytes. The interface that Jedi Academy's `ShutdownGame` makes again is freed by the second `IGameInterface::Destroy()` that follows: nothing is lost.

### 8.2 What changed

| | before | now |
|---|---|---|
| the models' files and the `animation.cfg` files (decision 36) | lost with the renderer's library | freed by `RE_Shutdown` when the renderer closes its window |
| a gore mark (decision 37) | four times its size, two matrices nobody reads computed and written past what was counted | its size, no matrix |
| the curves' grids (decision 38) | kept with `r_patchStitching 0` | the setting removed, the patches always stitched, as in the single player and in the collision |
| the Ghoul2 surfaces of a frame (decision 40) | `new` for each in the multiplayer; a ring of 2,048 in the single player, which past that number a frame overwrote surfaces not drawn yet (read) | in both, an array of the frame's data (`backEndData`), one per draw surface at most (65,536 of 56 bytes), begun again at each frame |
| the string pool (decision 41) | written past its end in a release build | an error that names it; the handle 0 the empty text's only |
| defects 7 and 8 (decision 42) | 8 bytes for a structure of 72; `delete` on `new[]` | the structure's size; `delete[]` |
| an empty file read (decision 43) | a block that most callers did not free | one shared empty text, which `FS_FreeFile` knows |
| the ROFF files' notes (decision 43) | never freed | freed when the game stops (`G_FreeRoffs`) |
| Jedi Outcast's saved game's screenshot (decision 43) | its size read uninitialised when the image does not decode | 0: no image |
| `com_unpackLibraries 1` and a module the file system does not find (decision 43) | a fatal error, "FS_FreeFile( NULL )" | the search goes on |
| a vehicle's text of more than 127 characters, multiplayer (decision 43) | written past its block | a block of its length |
| `testG2Model` (decision 43) | an instance lost at each call | the last one's freed |

Left as they are: the single player's map file (decision 39), the interface made again by `ShutdownGame` and a dropped game's temporary blocks (decision 44).

### 8.3 The checks

| check | result |
|---|---|
| clang's release, debug and AddressSanitizer builds | no error, no warning; their 25 tests passed, `modernjk.ratl` (`test/Ratl`, the string pool) new: on the pool of before, AddressSanitizer stops it at a write past the pool |
| clang-tidy | zero |
| `leaks.sh` | after five `vid_restart`: 39,761,596 then 39,759,213 bytes in the multiplayer, the same after each (before: 36,091,638 then 110,212,105), 66,951,141 then 66,862,010 in the single player (63,281,116 then 178,108,259); no grid left; 1,421,008 bytes for 703 gore marks |
| the scenarios | `golden: SAME`, `ghoul2: SAME` |
| the demo, the single player's five sessions, the two saved games | the digests of section 7.3 and of section 6.2's demo |
| the Ghoul2 calls' fuzzers | 47,930 inputs, the same as part 2's |
| `rare_paths.sh`, on the release and the debug builds | no error, no assertion |
| by a script | the sabers' menu with the glow, an empty `.cfg` executed, a vehicle named by 200 characters spawned, `testG2Model` four times in both single players |
| the VM validations, before the audit and after it | ALL OK: GCC 15 (release, debug, AddressSanitizer) and clang (release, AddressSanitizer) on Linux, MSVC (release, debug, AddressSanitizer) on Windows, no compiler warning, the 25 tests passed in each |

The totals hold 3.7 MB more on a client: the array of the frame's surfaces, which the system gives zeroed and of which only the pages a frame uses are written. `com_unpackLibraries`, defects 7 and 8, the notes and the screenshot were verified by reading only. In the single player about 180 short texts of the game's (1.7 KB) stay at each `vid_restart`, as before: they are freed with the level.

### 8.4 The audit (23 December 2026)

One reader over the part's change before its commit, given the code and six questions (who still reaches a model's file once the renderer has stopped, the life of the frame's surfaces, the shared empty text at every reader of a file, the size of a gore mark, the string pool, the small ones and the same defects elsewhere), each point it raised verified in the code. No memory error of the change for a player, on Windows or in a release build on Linux. Four points, fixed (decision 45), and a fifth that their measure met (decision 46):

| found | before | now |
|---|---|---|
| a skeleton kept across a `vid_restart` whose library stays loaded (GCC's Debug and AddressSanitizer builds on Linux, whose unique symbols glibc never unloads); this part's, since the models' files are freed | its bones could read the animation's file freed, when a bolt is asked at the time of before and the model's record lies at the address of before | the file compared, the skeleton made again |
| the ROFF files' notes in the multiplayer (`src/codemp/qcommon/RoffSystem.cpp`) | `delete` on `new[]` | `delete[]` |
| the ROFF files' notes in Jedi Outcast | never freed; the list of the level before read after its names were freed, where the module stays loaded | freed when the game stops, the list emptied (`G_FreeRoffs`); none of the game's 68 files has notes, 3 of Jedi Academy's 92 do |
| an error raised by the cgame once its view is given to the renderer (older) | the renderer, stopping, drew the interrupted frame, whose skeletons the cgame had freed: an assertion of the debug build, a crash possible | the frame's commands are not executed |
| a `vid_restart` during the second of a single player's level's opening dissolve, where the renderer's library stays loaded (older) | the screen dissolved freed with the images, then read at the next level's start | the dissolve ended before the images are freed (`RE_KillDissolve`) |

Shown by lines added for the measure and taken out, on clang's debug build under a debugger, whose heap fills what is freed: the error after the scene stopped the game at `G2_skeleton.h`'s bound before, and gives the menu then another map now; the renderer kept loaded over four `vid_restart` in each engine never met the first point's two conditions, but stopped at the second in the single player on the dissolve's freed image; with the fix the four pass.

The checks of section 8.3 run again on the result: clang's three builds and their 25 tests, clang-tidy at zero, the scenarios, the demo, the sessions, the saved games and the 47,930 inputs of the fuzzers the same, `leaks.sh` and `rare_paths.sh` without an error.

## 9. Part 4: the modules' imports (23 December 2026)

### 9.1 What changed

Every call was read again as it changed (decision 16).

| | before | now |
|---|---|---|
| the two single players' imports (`g_public.h` of each game, filled by `src/code/server/sv_game.cpp`) | `Malloc(int, tag, bool)`, `Free` (an `int` nobody read), `bIsFromZone`, the first two through functions of the engine's side | `Mem_Allocate`, `Mem_Free`, `Mem_Holds`, the engine's own (decision 47): 24 allocations, 31 frees and 2 questions, where there were 21, 53 and 32 |
| Jedi Academy's texts | 31 times three lines around `bIsFromZone` | `G_FreeString` (decision 48) |
| the single players' cgames | `cgi_Z_Malloc`, `cgi_Z_Free` by the system calls `CG_Z_MALLOC` and `CG_Z_FREE`, translated for Jedi Outcast by `src/code/client/cl_cgame.cpp` | `gi.Mem_Allocate`, `gi.Mem_Free` (decision 51): the rolling texts and the credits, 4 allocations |
| GenericParser2's lists in the single players | a header in each tree | one, `src/code/qcommon/safe/memory.h` (decision 52) |
| the multiplayer (decision 49) | `TrueMalloc`, `TrueFree` (the game, the cgame), `MemoryRemaining` (the cgame, the UI), the engine's `VM_Shifted_Alloc` and `VM_Shifted_Free`, the commented lines that called them | removed, with the single player's menus' `UI_MEMORY_REMAINING`, a name nobody used |
| the interfaces' versions | the single players' game 21; the multiplayer's game 13, cgame 21, UI 15 | 22; 14, 22, 16 |

The Ghoul2 fuzzers fill the renderers' imports only: nothing of them changed.

### 9.2 The sabers' texts (decision 53)

A saber read from its `.sab` entry holds up to six texts of the game's (its name, its full name, its hilt's model, its skin, its two broken halves). Replacing or removing a saber forgot them, and so did a saber read only to know its model or its sound; the memory came back at the level's end. No player saw it: 130 bytes for each change of a pair of sabers.

- `WP_SaberParseParms` frees the texts of the saber it replaces, last: the name it is given may be one of them (a saved game's saber is read again by its own name). `WP_RemoveSaber` and `G_FreeEntity` free all six, where the latter freed two.
- The sabers read for a moment (an NPC's, registered before it appears; a saber on the ground, its sound when it falls) and the names copied to look one up are freed after their use.
- The cgame copies the player's state at each frame (`cg.predicted_player_state`, the snapshots), the pointers to these texts with it: it reads none of them in those copies.

Shown by `docs/modernization/tools/memory/saber_texts.sh`, the same game played by the build of before and by this one (`t2_rancor`; the blocks of the tag `G_ALLOC`):

| | before | now |
|---|---|---|
| at the start | 2,308 | 2,302 |
| after 50 changes of a pair of sabers | 2,608 | 2,302 |
| after six reborns killed | 2,448 | 2,134 |
| their bodies removed | 2,391 | 2,075 |
| a saved game loaded | 1,902 | 1,890 |

The two builds play the same game: the same Ghoul2 digest over 732,447 calls, the same log. With each text overwritten just before its free (a line added for the check and taken out), the digest and the log stay the same: nothing reads a text once it is freed. A reborn's staff broken in two by another line added for the check gives its two halves.

Two more of the same kind (decision 54):

- the name of the player's sound folder (`customBasicSoundDir`), copied again by the cgame at each change of the player's settings (`CG_NewClientinfo`): 47 blocks more after 50 changes of name before, none now;
- the client a map's `misc_weapon_shooter` is given for the weapons' code (7,336 bytes), forgotten by `G_FreeEntity` when the entity is removed: it freed an NPC's only. The player's client, the level's own, is left.

Shown on `t2_rancor`, which has such a shooter, removed by a command added for the check just after its shot, with and without the two fixes: the same digest over 139,796 calls, the same log, the freed client and texts overwritten.

The other places where a text replaces another without a free (the names the scripts set on an entity; about fifteen in Jedi Academy, more in Jedi Outcast) stay as they are: the tag's blocks are the level's and go together.

### 9.3 The checks

| check | result |
|---|---|
| clang's release, debug and AddressSanitizer builds | no error, no warning; their 25 tests passed |
| clang-tidy | zero |
| the scenarios | `golden: SAME`, `ghoul2: SAME` |
| the demo, the single player's five sessions, the two saved games | the digests of section 7.3 and of section 6.2's demo |
| the Ghoul2 calls' fuzzers | 47,930 inputs, the same as part 2's |
| `leaks.sh` | 39,759,216 bytes after each of five `vid_restart` in the multiplayer, 66,861,895 after the fifth in the single player: as part 3 |
| `rare_paths.sh`, on the release and the debug builds | no error, no assertion |
| the VM validations | ALL OK: GCC 15 (release, debug, AddressSanitizer) and clang (release, AddressSanitizer) on Linux, MSVC (release, debug, AddressSanitizer) on Windows, no compiler warning, the 25 tests passed in each |

### 9.4 The audit (23 December 2026)

One reader over the part's commit, given the code and eight questions, each point it raised verified in the code. No read of freed memory, no block freed twice and no uninitialised read brought by the part. Fixed (decision 55):

| found | before | now |
|---|---|---|
| the NPCs' sound folders' names, read for a moment when a level or a `vid_restart` registers the NPCs still to come (`CG_NPC_Precache`, Jedi Outcast's `NPC_Precache`); older. They are the 180 short texts of section 8.3 | kept until the level's end: about 185 blocks more at each `vid_restart` on `t2_rancor`, 330 on Jedi Outcast's `artus_mine` | freed after their use: none more in Jedi Academy, one in three `vid_restart` in Jedi Outcast; seven types of NPCs in Jedi Academy and nine in Jedi Outcast give their folder twice, the first freed too |
| the same names when the player takes an NPC's model (`playermodel`), Jedi Academy | the player's own forgotten | freed |
| an NPC's scripts and a droid's second model, Jedi Academy; older | the spawner's texts shared with its NPC: a saved game's load, which frees each entity's text when the saved one differs, freed the spawner's | a copy each, as the map's start script's runner |
| four functions of the multiplayer that did nothing (`BG_ClearAnimsets`, `BG_AnimsetFree`, `G_FreeFakeClient`, `G_CleanAllFakeClients`) | called, with comments that said they freed memory | removed |
| comments that were false, or that called functions the multiplayer does not have; the numbers beside the single player's menus' calls after the name removed | | corrected or removed |

The shared text was shown on `t2_rancor` by lines added for the check and taken out: a spawner used in the level's first frame, its NPC given another use script, as its own script can do, then a saved game written and loaded. Before, the spawner came back with its NPC's script, which its next NPCs would have run; now with its own.

Left: a saved game's load forgets the sabers' texts and the clients of the NPCs that appeared in the few frames before it; it cannot add up, each load starting with the game's memory emptied.

The checks of section 9.3 run again on the result: clang's three builds and their 25 tests, the scenarios, the demo, the sessions, the saved games and the fuzzers' 47,930 inputs the same, `rare_paths.sh` on the release and the debug builds without an error; `leaks.sh`: 66,852,105 bytes in 4,738 blocks after each `vid_restart` of the single player from the second on, 39,759,220 in the multiplayer. The VM validations were run with part 5: ALL OK (section 10.6).

## 10. Part 5: what allocates outside the zone (started on 23 December 2026)

### 10.1 The allocations in play, counted

`docs/modernization/tools/memory/alloc_sites.sh` makes a build of its own whose modules count every `new`, `malloc`, `calloc` and `realloc` by the calls that led to it (`alloc_sites.cpp`, linked in without a change of the sources), and plays one client per game, 10 seconds counted at 125 frames a second once the level is loaded. The figures are those of the part's code, decision 56 included.

| | allocations a second | the most of them |
|---|---|---|
| multiplayer, `mp/ffa3`, 8 bots | about 2,700 | the effects' primitives (2,270: particles, cylinders, oriented particles), the bots' navigation (270), models loaded in play (100) |
| Jedi Academy, `t2_rancor` | about 890 | the collision's turned models (780), the sounds' names (70), the scripts' tasks (20) |
| Jedi Outcast, `artus_detention` | about 3,900 | the collision's turned models (1,680; about 4,500 before decision 56), the sounds' names looked up at each frame (820), the effects (770), the navigation (300), the sabers' trails (190) |

The multiplayer's game, cgame and UI allocate nothing in play.

### 10.2 The turned models (decision 56)

A model placed with angles is traced through a copy turned to the world's axes ([step-24-collision.md](step-24-collision.md) decisions 53 and 67), built again for each new angle: 4 to 10 microseconds for a model of a few brushes, 68 for the fan of `t2_rancor` (56 brushes), 478 for the one of `artus_detention` (8 patches). The models built in the counts: that fan of `t2_rancor`, at each of the server's ticks (20 a second); in `artus_detention`, three pieces of track that swing in the level's opening beside the player (150 a second, most of them by the cgame, whose traces test every solid entity of the snapshot, however far).

`TurnedModels::MayReach` tells first whether the sweep comes into the cube the model turns in; when it does not, the trace is written as the miss its copy would give. In `artus_detention` 70 builds a second are left of 150, those of the traces that pass beside the pieces. The gain is under a thousandth of the time, and beside the 478 microsecond fan the game keeps its 1,000 frames a second before and after: no player sees it.

The results are the same to the bit: 12,288 sweeps around a turned door in `test/collision`, the replay's 100,000 calls drawn at random on each of four maps (`t2_rancor`, `artus_detention`, `cairn_reactor`, `mp/ffa3_turned`), `artus_detention`'s session. The traces' fuzzer, which compares the kept copy with one built for the angles, first stopped on places and angles that are no number and on boxes of 10^20 units and more, where the copy answered "in solid": these are left to the copy as before; then 129,000 inputs on three maps without a difference. It now prints the trace that differs. The contents of a point (`TransformedPointContents`), which the multiplayer's cgame asks of every solid entity for its view, pass the same test.

### 10.3 What is never given back

`alloc_sites.sh live` keeps every block in use in a table the modules share, with the step of the session it was asked for in: two maps loaded in turn (five loads in the single players, with their automatic saved game loaded three times; six in the multiplayer), then three `vid_restart`. The blocks still in use at the end, by step, are what each step left. Its first version named false leaks (the music's names, the effects' parser, Jedi Outcast's scripts): a block given back by a library's call the tool does not see stayed in the table, and hid the free of the block that took its address; found by comparing it with `zone_details`, which held none of them.

- **From a map to the next, none of the three games loses memory.** The Ghoul2 instances' lists keep their capacity from one use to the next, at most one per instance; the last reliable commands and the capacity of the engine's tables are kept too.
- **At a `vid_restart`, the renderer stored its Ghoul2 instances for the next one and forgot its own array** (`SaveGhoul2InfoArray`), whose memory went with its library: the lists, the bones, the surfaces and the skeletons of every instance, the menus' characters first.

| left by a `vid_restart` in a level | before | now |
|---|---|---|
| Jedi Academy, `t2_rancor` | 1,428,996 bytes, 1,181 blocks | 0 |
| Jedi Outcast, `artus_mine` | 354,884 bytes, 1,168 blocks | 4,608 bytes, 1 block (the capacity of a table) |
| multiplayer, `mp/ffa1`, 4 bots | 72,505 bytes, 1,075 blocks | 2,978 bytes, 6 blocks (the same) |

The array is freed once it is stored (decision 57). Where the library stays loaded (glibc keeps one that holds GCC's unique symbols), the next start reads the array back from what is stored too, where it went on with the old one and left what was stored. The instances' wounds (the gore sets), which the array names, are freed with it: read in the code, the sessions played having made none.

### 10.4 Three writes past their place, found on the way

| found | before | now |
|---|---|---|
| a saved game that does not open or cannot be written, single players (`GetString_FailedToOpenSaveGame`, `src/code/server/sv_savegame.cpp`) | a copy given the whole size of its buffer two bytes after its start: `strncpy` fills with zeros to the end, so the two bytes of the variable that follows were zeroed. In the measuring build it was the address of the entities' sectors: `load nosuchgame` crashed the game; in the release build another variable, nothing seen | the text made by `Q_Format` |
| the same message | Jedi Outcast printed `Failed to open savegame '%s'`; Jedi Academy asked for the text of a write that fails in a package it does not have (`MENUS3`), then printed the one of an opening that fails with `'{}'` in place of the name | the name; the text of `MENUS` |
| a blue team's vote for its leader, multiplayer (`CG_ConfigStringModified`) | the text copied with the size of both teams' texts: 1,024 bytes after them zeroed on every client (the level's start, the scores, the flags' state, 241 of the models' handles). On `mp/ctf2` with bots, the scores 1 to 0 became 0 to 0 and the map's model was lost | its own size |
| an `@` in a bot's file, multiplayer (`PC_ReadToken`, `src/codemp/botlib/l_precomp.cpp`), found by the audit | a token's text moved by one place with its whole size: the first byte of its type, after it, overwritten | one byte less |

The third was missed by a search for the copies whose destination is written as a place in the array, its start being kept in a pointer; the audit's search, of every size that names something other than its destination, finds no other in the three trees.

### 10.5 The checks

clang's release, debug and AddressSanitizer builds without an error or a warning, their 25 tests passed; clang-tidy at zero on the collision; the scenarios `golden: SAME` and `ghoul2: SAME`; the demo, the single player's five sessions, the two saved games and the Ghoul2 fuzzers' 47,930 inputs the same; `rare_paths.sh` on the release and the debug builds without an error; `leaks.sh` as in section 9.4.

### 10.6 The audit (23 December 2026)

One reader over the part's change before its commit, given the code and seven questions; each point verified in the code, then fixed (decision 62). In the game's code: the wounds the array's delete forgot, the bot library's copy, the message of a write that fails (section 10.4), the contents of a point without the test of decision 56, and that test's limit, which two huge places close to each other passed. In the tool: the first function of each stack was missing, since the compiler had turned the last call of the allocation functions into a jump, and a session could end inside the seconds counted; the figures of section 10.1 were taken again. Two statements of this section were wrong and are corrected (the closing said left out of the figures, no other write past its place).

Run again on the result, what these fixes touch: the three builds and their 25 tests (the points' contents added to the turned door's sweeps), clang-tidy on the collision, its fuzzer (57,000 inputs on three maps), the replay on the four maps, the scenarios, the Ghoul2 fuzzers, a demo and `artus_detention`'s session, all the same. The VM validations, on the result and on part 4's audit: ALL OK, GCC 15 (release, debug, AddressSanitizer) and clang (release, AddressSanitizer) on Linux, MSVC (release, debug, AddressSanitizer) on Windows, no compiler warning, the 25 tests passed in each.

## 11. Part 7: the step's end (24 December 2026)

### 11.1 The method

- The code before the step: the worktree `E:/Git/jka/ModernJK_pre38` (decision 2), its sources clean, built anew whole; the step's: part 5's commit. Both with clang's release preset, the same configuration, their `bin` folders set aside before the measures.
- The loads and the memory's peaks: `docs/modernization/tools/memory/load_times.py`. It reads each game's log while it is written, so that the code before the step is timed without a change; a load goes from the server's first line to the end of the last frame it holds up, what a player waits for. The first load of a map in a session is told apart from the second.
- The tick: `docs/modernization/tools/gamestats/tick_windows.sh`, three rounds, the lowest kept, the hash of the games' statistics compared first.
- The machine quiet, the virtual machines off.

### 11.2 The results

**The loads take the same time.** In milliseconds, the lower of the two sessions of each build; "again" is the map's second load in the session.

| program | map | before | now | again, before | again, now |
|---|---|---|---|---|---|
| multiplayer, hosting | `mp/ffa3` | 555 | 558 | 372 | 375 |
| | `mp/ctf5` | 316 | 316 | 314 | 313 |
| | `mp/ffa1` | 339 | 336 | 353 | 339 |
| dedicated server | `mp/ffa3` | 83 | 72 | 52 | 51 |
| | `mp/ctf5` | 52 | 52 | 75 | 75 |
| | `mp/ffa1` | 64 | 63 | 40 | 40 |
| Jedi Academy | `t2_rancor` | 2,922 | 2,903 | 2,598 | 2,594 |
| | `kor1` | 2,447 | 2,476 | 2,570 | 2,554 |
| | `yavin1` | 2,101 | 2,114 | 2,130 | 2,124 |
| Jedi Outcast | `artus_detention` | 1,694 | 1,700 | 1,029 | 1,037 |
| | `yavin_swamp` | 2,784 | 2,768 | 1,462 | 1,462 |
| | `kejim_post` | 1,664 | 1,709 | 1,744 | 1,736 |

The six loads together: the multiplayer 2,249 ms before and 2,237 now, the dedicated server 366 and 353, Jedi Academy 14,768 and 14,765, Jedi Outcast 10,377 and 10,412. For one map the two sessions of a build are up to 15 ms apart in the multiplayer and 61 ms in the single player, so no map's difference tells a gain or a loss. The single player's `.shader` files read once a map in place of twice do not show in a load of 2 seconds.

**The server's tick is the same.** Microseconds, the lowest of three rounds; the two builds play the same games at each round, those of step 34's end (`f5e81fbd`, `00216bee`, `fe2aad72`). The VPS was not needed (decision 65).

| map | before | now | change |
|---|---|---|---|
| `mp/ffa3` | 118.9 | 118.4 | -0.4 % |
| `mp/ctf5` | 126.0 | 126.0 | 0.0 % |
| `mp/ffa2` | 113.4 | 113.6 | +0.2 % |

**The memory's peaks**, in MB of 1,048,576 bytes, over the six loads, the higher of the two sessions:

| program | private, before | private, now | working set, before | working set, now |
|---|---|---|---|---|
| multiplayer, hosting | 946.5 | 946.2 | 224.3 | 225.7 |
| dedicated server | 137.4 | 139.8 | 48.1 | 47.9 |
| Jedi Academy | 622.8 | 636.3 | 267.9 | 267.7 |
| Jedi Outcast | 472.9 | 472.6 | 233.7 | 229.4 |

- Jedi Academy's private peak moves from a session of one build to the next: four more sessions gave 623.0 and 629.5 MB before, 629.6 and 626.4 now. The engine's own count is steady: its peak 72.2 MB before, 75.8 now. Those 3.5 MB are the array of a frame's Ghoul2 surfaces (decision 40, 65,536 of 56 bytes in place of a ring of 2,048 outside the count), of which a frame touches only what it draws: the working set is the same.
- The dedicated server's zone is the same to 5 bytes (40,912,696); its private peak is 1.4 MB higher (137.3 and 137.7 before, 139.1 and 138.8 now, two more sessions each): the level's arena reserves a block of 2 MiB for 0.2 MB of a server's level. The working set is the same.
- The memory a `vid_restart` lost, which no session here shows, is in sections 8 to 10.

### 11.3 Found on the way: a path written with `/` (decision 67)

`Sys_Dirname` of Windows (`src/shared/sys/sys_win32.cpp`) cut the program's path at its last `\` only.

| the game started by a script as `E:/games/ja/modernjk_sp.x86_64.exe` | before | now |
|---|---|---|
| its renderer | looked for in the folder above, or in the current one, then taken from the game's installed folder without a word: another build's | its own, beside it |
| what is seen | with another version, "Couldn't initialize refresh"; with the same one built by another compiler, "SG: Not all expected data read" at each map of Jedi Academy | the game |

Windows' Explorer, its shortcuts and Steam write `\`: a player who starts the game from them never met it.

Checked: Jedi Outcast started from another folder by its whole path written with `/`, and Jedi Academy as `./modernjk_sp.x86_64.exe` (as every script here starts it), each loads its own renderer and plays its map; clang's release, debug and AddressSanitizer builds without a warning, their 25 tests passed.

### 11.4 The whole step's audit (24 December 2026)

One reader over the step's whole change (211 files), given the decisions but not the parts' audits, to follow each lifetime from end to end: the arenas on every path (a map, a `vid_restart`, the menu, a demo, a saved game, an error), the modules' boundaries, a fix made in one game and missing in another. Each point verified in the code, the first two reproduced in a game under the debugger.

| found | before | now |
|---|---|---|
| a fatal error while hosting a game, multiplayer's client; older (decision 69) | the client shut down first and its renderer unloaded, then the server's game, which still calls it: a crash in `SV_G2API_HaveWeGhoul2Models`, the error's message never shown (`devmap mp/ffa3`, `developer 1`, `error`) | the server first: the message |
| the same order at a signal (`Sys_SigHandler`), the three games' clients on Linux; older, read only | the same crash | the server first |
| an NPC whose sounds' folder is empty in a mod's file, Jedi Outcast; brought by decision 55 (decision 70) | `G_NewString` gave back the empty text it was given, a local array: freed, it ended the game at the map's load (`kejim_post`, the stormtrooper's `sndcombat ""`). None of the game's 188 folders is empty, nor any of the 211,961 keys of its 45 maps' entities | null: the map plays. A spawned NPC no longer keeps the address of an array gone (older) |
| an NPC's scripts' names and a droid's second model, Jedi Academy; brought by decision 55, whose copies nothing freed (decision 71) | kept until the level's end | freed with their entity: on `t2_rancor`, once the bodies are gone, 1,840 blocks in place of 1,893. `RunScript` keeps its own copy of the name it prints once the script has run, since a script can destroy its entity |
| a comment on a dedicated server's second Ctrl+C on Windows, the dedicated renderer's `world_s::dataSize`, `Bot_GetMemoryGame` and `Bot_FreeMemoryGame`, which nothing calls (decision 72) | | corrected, removed |

Found sound: the two arenas on every path above, the models' and the Ghoul2 instances' tables, the game's own blocks, the library's limits, the threads (only the main one allocates), the empty files, the interfaces' versions.

Left: a renderer that does not start again after a `vid_restart` while hosting is a fatal error with no renderer left for the server's game to call: the crash of the first line stays there (read, not reproduced).

The checks: clang's release, debug and AddressSanitizer builds without a warning, their 25 tests passed; the two defects replayed, the second with a saved game loaded and a `vid_restart` after it; `saber_texts.sh`, the four single player sessions and the scenarios (`golden: SAME`, `ghoul2: SAME`) the same as before; each freed text overwritten just before its free, by a line added for the check and taken out: the sessions the same, no overwritten name printed; the two saved games the same as section 7.3's. The VM validations, on part 7's change and the audit's together: ALL OK, GCC 15 (release, debug, AddressSanitizer) and clang (release, AddressSanitizer) on Linux, MSVC (release, debug, AddressSanitizer) on Windows, no compiler warning, the 25 tests passed in each.

**The step is done.** Next in the plan's order: step 25, the renderer, which waits for ArcadiaRenderer ([step-25-renderer.md](step-25-renderer.md)).
