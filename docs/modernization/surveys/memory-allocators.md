# Memory allocators: the engines' zone and hunk, what recent engines and libraries do

Written on 14 December 2026, for plan step 38 (the engines' memory written once), part 0. The inventory of the two engines' managers and of their callers is in [../progress/step-38-memory.md](../progress/step-38-memory.md) section 3; this survey gives what recent engines and the general-purpose allocators do, and the options it opens for the project.

Each source is labelled as in the other surveys: **primary** (the project's own documentation or source code, a talk or paper by its developers), **secondary**, **community**. Every source was read on 14 December 2026; the numbers in brackets point to section 7. Three claims that the choices rest on were read a second time at their source the same day: mimalloc v3.7.2's heap functions [L3], rpmalloc 2.0.1's build files [L22] and the FSF's verdicts on the licences [X1].

## 1. Summary

1. Both engines keep Raven's manager: each block is one call of the C library's `malloc` with a 32-byte header and a 4-byte tail, all blocks of all tags on one list; freeing a tag walks the whole list. The hunk is not a stack any more, as Quake III's was [E1], but a tag (the multiplayer's two marks, the single player's two tags without a mark). There is no size setting, no lock, and a failed allocation purges the renderer's caches before it stops the game.
2. Recent engines sort their memory by lifetime: a frame (Doom 3 BFG's two 64 MB frame buffers [E4], Unity's `Allocator.Temp` [E16], Naughty Dog's frame allocators [E21]), a level or a scope (DICE's scope stacks [E19], Naughty Dog's tagged heap [E21]), and what lives for the program. The general allocator under them is the system's (Godot [E10], Doom 3 BFG [E3]) or one of their own (Unreal Engine's binned allocators and mimalloc in its editor [E8], Unity's TLSF heap [E15], O3DE's HPHA [E18]).
3. Freeing a whole group at once is common: Naughty Dog's tagged heap has "No 'Free(ptr)' interface. Free all blocks associated with a specific tag" [E21]; DICE rewinds a scope [E19]; Unity rewinds its allocators [E16]. Among the libraries, mimalloc v3 (`mi_heap_destroy`, "free all live blocks" [L3]), rpmalloc (`rpmalloc_heap_free_all` [L18]), jemalloc (`arena.<i>.destroy` [L27]), Windows' private heaps (`HeapDestroy` [L56]) and macOS's zones (`malloc_destroy_zone` [L77]) do it.
4. Every engine read tags its memory for its statistics (Doom 3 BFG's 120 tags [E6], Unreal Engine's Low-Level Memory Tracker [E7], Unity's labels [E17], O3DE's allocators [E18]); none keeps Raven's per-block header for it.
5. Out of memory: Quake III stops (`ERR_FATAL` for the zone, `ERR_DROP` for the hunk) [E1]; Unreal Engine frees a 32 MiB reserve to write its crash report (secondary [E9]); O3DE collects and retries once [E18]; Godot logs and returns null [E10]. mimalloc calls a function the program registers before its one retry [L10][L11], rpmalloc asks a callback whether to retry [L18].
6. Of the general-purpose allocators, only mimalloc meets every rule of the project (a licence compatible with the GPL v2, vendored and built with CMake, Windows, Linux and macOS on x86-64 and arm64, MSVC, GCC and clang): MIT, CMake 3.16, v3.7.2 of 1 December 2026, heaps that any thread allocates from and that are destroyed whole [L1][L3][L15]. rpmalloc (MIT or Unlicense) has no CMake build and its heaps belong to one thread [L17][L22]; jemalloc has no CMake build and Windows is not on its maintainer's road map [L26][L28]; snmalloc does not recommend GCC and has no heap to destroy [L32]; TCMalloc is under Apache 2.0, which the FSF calls "not compatible with GPL version 2", and runs on Linux only [L43][L44][X1]; glibc's malloc and macOS's libmalloc can only be the system's own copies.
7. No number of this survey is the game's: the libraries' benchmarks are their authors' or a competitor's [L1][L83]. The game's own figures (the zone's tags, their blocks, the peak, a level's memory) are measured in part 0 of the step.

## 2. What the engines do today

In short (the detail, function by function and caller by caller, is in [../progress/step-38-memory.md](../progress/step-38-memory.md) section 3):

- **The zone** (`src/codemp/qcommon/z_memman_pc.cpp`, `src/code/qcommon/z_memman_pc.cpp`): `Z_Malloc(size, tag, zeroed)` calls `malloc` or `calloc` for the size plus a 32-byte header (a magic number, the tag, the size, two links) and a 4-byte tail (the magic number again), links the block at the head of one list and counts it in its tag's statistics; `Z_Free` checks both magic numbers and calls `free`; `Z_TagFree(tag)` walks the list from its head and frees every block of the tag. The alignment argument is ignored: a block has `malloc`'s alignment.
- **The hunk**: Quake III's was one block used as a stack from both ends, cleared at each map [E1]. Raven's engines made it a tag. The multiplayer's `Hunk_Alloc` is a zone block of `TAG_HUNK_MARK1` until the server's map is loaded, then of `TAG_HUNK_MARK2` (`Hunk_SetMark`); `Hunk_Clear` frees both at each map, `Hunk_ClearToMark` frees the second when a listen server's client reloads its renderer. The single player's renderer allocates its "hunk" as `TAG_HUNKALLOC` and `TAG_HUNKMISCMODELS`, freed at each `RE_BeginRegistration`; its `Hunk_SetMark` is empty.
- **Temporary memory**: the multiplayer's `Hunk_AllocateTempMemory` is a block of `TAG_TEMP_HUNKALLOC`, the single player's of `TAG_TEMP_WORKSPACE`; each is freed by its caller.
- **The game modules**: the single player's game and cgame allocate through the engine with a tag (`gi.Malloc`, `cgi_Z_Malloc`), and the engine frees `TAG_G_ALLOC` before each game's start. The multiplayer's modules have the imports `TrueMalloc` and `TrueFree`, which no live code calls: they allocate from static pools of their own (`bg_pool`, 3,000,000 bytes in the game; `G_Alloc`, 4 MiB; the menus' 4 MiB and 2 MiB), reset when the module is loaded again.
- **Out of memory**: when `malloc` fails, the engine frees the cached map file, then the images, then the models not used by the level, retrying after each (with a pause of one second), then stops the game.
- **Statistics**: `zone_stats` (the bytes in use and the peak) and `zone_details` (bytes and blocks per tag); nothing for the hunk beyond its tags.

## 3. What recent engines do

**Quake III Arena** (primary [E1]). The zone is a first-fit allocator over one block of `com_zoneMegs` (16 MB), with a separate small zone of 512 KB for strings; `Z_FreeTags` frees a tag. The hunk is one block of `com_hunkMegs` (56 MB) used as a stack from both ends; `Hunk_SetMark` is called "after the level and game VM have been loaded", `Hunk_ClearToMark` before a `vid_restart`, `Hunk_Clear` "before shutting down or loading a new map". A full zone is `ERR_FATAL`, a full hunk `ERR_DROP`. Each zone block has an id in its header and a 4-byte trailer, freed memory is filled with `0xaa`, and `Z_CheckHeap` checks the list.

**Doom 3 BFG** (id Tech 4.5, primary [E2] to [E6]). `Mem_Alloc16` is `_aligned_malloc` at 16 bytes, and the global `operator new` goes there; about 120 tags (`memTag_t`) are passed to it but ignored by the released code. `idBlockAlloc` is a pool of fixed-size elements, `idDynamicBlockAlloc` a coalescing allocator of variable sizes. The renderer's frame memory is two buffers of 64 MB used in turn, allocated by an atomic addition, each allocation cleared by cache lines, freed "when the current frame's back end completes"; running out is an error. A debug option replaces the pools by `new` and `delete` "for tool checking".

**Unreal Engine 5.** Its runtime allocators are "usually the Binned Malloc and the default selection (2 or 3) depends on the platform", and its editor uses mimalloc (Epic staff, community [E8]); the engine replaces the standard allocation functions, which breaks libraries that bring their own [E8]. The render graph has "its own linear allocator with proper lifetime guarantees": memory lives until the graph's builder is destroyed (primary [E12]). The Low-Level Memory Tracker counts every allocation under scoped tags; on, it costs 21 bytes per allocation and "can be 100MB or more", off it "will shut itself down … ensuring there is no overhead" (primary [E7]). Memory Insights traces every allocation with its call stack, from the process's start (primary [E13]). On a failed allocation, a 32 MiB reserve is freed so that the crash report can be written (secondary [E9][E14]). The allocators' own code is not public and was not read.

**Godot 4** (primary [E10][E11]). Every allocation goes to the C library's `malloc` through `Memory::alloc_static`, with a size header in debug builds only; the documentation asks for its functions in place of the C library's for "tracking memory usage". `PagedAllocator` pools objects of one type, its pages freed only when all are free; no frame or level allocator was found. A failed allocation logs an error and returns null.

**Unity 6** (primary [E15] to [E17]). The native memory is a TLSF heap, a lock-free bucket allocator for small blocks, per-thread stacks of 4 MB in players and a lock-free linear allocator, each falling back to the next. `Allocator.Temp` "can't cross a frame boundary" and is recycled each frame; `TempJob` must be freed within 4 frames; the ECS's world allocator is two rewindable allocators, each allocation living two frames, never freed one by one. Memory is sorted by labels and roots, freed with its object's root.

**O3DE** (primary [E18]). One `SystemAllocator` (HPHA: buckets up to 512 bytes, a tree above) for everything, each allocator named and counted (`sys_DumpAllocators`); on failure it collects and retries once, then asserts and returns null. Its debug mode adds a 16-byte guard after each block and fills memory with a NaN pattern, "off by default to avoid performance issues".

**DICE, "Scope Stack Allocation"** (A. Fredriksson, primary [E19]). All memory partitioned at the start, a level's part rewound when the level ends; a scope sits on a linear allocator, runs the destructors it recorded when it is rewound, and nests (the program, its systems, the level). "Either the level runs, or doesn't run … Can never fail half through." A good general allocator still wastes "10-15%".

**Naughty Dog, GDC 2015** (C. Gyrling, primary [E21]). Frame allocators sized for the worst case wasted "100-200 MiB"; the tagged heap replaced them: blocks of 2 MiB, each owned by a tag, freed all at once by their tag, one block per worker thread so that "99.9%" of the allocations take no lock.

**SCE London Studio, GDC 2016** (A. MacDougall, primary [E22]). The 64-bit address space split into regions per size class, physical pages mapped on demand: "No fragmentation". Each thread has its own frame allocator; debug builds fill memory with patterns, guard each header and can put each allocation in its own page between unmapped pages.

**Virtual memory** (N. Gray, Our Machinery, primary [E23]). On a 64-bit machine, a large range of addresses can be reserved and committed page by page as it is used ("MEM_RESERVE reserves address space and MEM_COMMIT commits it"; Linux overcommits), so that an array never moves and never needs a size chosen in advance.

## 4. The general-purpose allocators

| | version, date | licence, GPL v2 | platforms, build | destroyed whole | statistics | out of memory |
|---|---|---|---|---|---|---|
| mimalloc | 3.7.2, 1 December 2026 [L2] | MIT, compatible [X1] | Windows, Linux, macOS; x64, arm64, arm64ec; MSVC, clang, GCC; CMake 3.16 [L1][L15] | `mi_heap_destroy`, any thread allocates and frees, none while it is destroyed [L3][L5] | per heap: current, peak, total [L4] | a registered function, then one retry, then null [L6][L10][L11] |
| rpmalloc | 2.0.1, 15 July 2026 [L19] | MIT or Unlicense, compatible [L20][X1] | Windows, Linux, macOS, x64, arm64; a Python script generating Ninja, no CMake [L17][L22] | `rpmalloc_heap_free_all`, one thread per heap [L17][L18] | global with peaks, per heap without [L18] | a callback decides the retry [L18] |
| jemalloc | 5.4.0, 17 September 2026 [L23] | BSD 2-clause, compatible [L25][X1] | autoconf; MSVC through solution files and Cygwin; no CMake [L26] | `arena.<i>.destroy`, the threads' caches flushed first [L27] | `mallctl`, per arena [L27] | null, or abort with `opt.xmalloc` [L27] |
| snmalloc | 0.7.6, 2 October 2026 [L38] | MIT, compatible [X1] | clang, MSVC; "GCC is currently not recommended"; CMake [L32] | none | a build option [L32] | `operator new` calls the new-handler [L42] |
| TCMalloc | no release [L43] | Apache 2.0, "not compatible with GPL version 2" [X1] | Linux only; Bazel [L44] | none | text [L49] | `operator new` terminates [L47] |
| Windows' heaps | the system's | the system's | Windows | `HeapDestroy`, "without first calling the HeapFree function" [L56] | `HeapSummary`, from build 20348 [L58] | null, or an exception [L55] |
| glibc's malloc | 2.44, 25 July 2026 [L66] | LGPL 2.1, the system's copy | Linux | none | `mallinfo2`, no peak [L70] | null [L72] |
| macOS's libmalloc | 812.100.31 [L79] | APSL 2.0, "incompatible with the GNU GPL" [X1] | macOS, the system's copy | `malloc_destroy_zone` [L77] | per zone with its peak [L75] | null; `malloc_zone_pressure_relief` [L75] |

**mimalloc** (primary [L1] to [L15]). Version 3 is the one its README recommends, version 2 "stable, legacy". Its header says: "Heaps: first-class. Can allocate from any thread (and be free'd from any thread)" and "Heaps keep allocations in separate pages from each other (but share the arena's and free'd pages)" [L3]; destroying a heap frees its pages without walking its blocks [L13], and "It is not safe to destroy a heap if other threads are still concurrently allocating or freeing in it" [L5]. Replacing `malloc` is on by default (`MI_OVERRIDE`) and is turned off to use only its own functions; on Windows a replacement of the C library's needs a redirection DLL beside `mimalloc.dll` and the `/MD` runtime, or a static link with `/MT` [L1][L15]. Its debug mode fills new memory with `0xD0`, freed memory with `0xDF` and pads each block to catch an overflow; its secure modes cost "under 5 %" to "under 25 %" by its authors [L1][L14]. It tracks allocations for AddressSanitizer when built with `MI_TRACK` [L15]. Its pages unused are returned to the system after a delay (its documentation says 1,000 ms in version 3 [L8], its header "(=10)" [L3]: they disagree). Its benchmarks were last updated on 30 January 2021 and do not include version 3 [L1]; a competitor's run of mimalloc-bench in November 2026 scores version 3.6.0 below version 2.1.2 for memory (community [L83]).

**rpmalloc** (primary [L16] to [L22]). One C file; it replaces `malloc` by default; its "first-class heaps" are built with `RPMALLOC_FIRST_CLASS_HEAPS`, and "the heap API is not thread-safe, the caller must make sure that each heap is only used in a single thread"; a heap released keeps its memory until `rpmalloc_heap_free_all` [L17][L18].

**jemalloc** (primary [L23] to [L30]). Archived in 2025 ("'upstream' jemalloc development has concluded", its author [L29]), taken up again by Meta in March 2026 with a road map of Linux servers' needs, which names neither Windows nor macOS [L28]. Its arenas can be created and destroyed, after flushing every thread's cache that used them [L27].

**snmalloc** (primary [L31] to [L42]). Header-only C++ with message passing between threads; replacing the allocator on Windows is still an open issue (#782) [L41].

**The systems' heaps.** Windows' private heaps (`HeapCreate`) are serialised by default and freed whole by `HeapDestroy` [L54][L56]; the Segment Heap is chosen for the whole process by the manifest, and Microsoft advised against choosing it for parts of a program [L52][L63]; Chromium measured it 10 % slower on a benchmark in 2020 (secondary [L64]). glibc's malloc and macOS's libmalloc are part of the system's C library: the project's rule of vendored libraries ([../../../GUIDELINES.md](../../../GUIDELINES.md) section 9) leaves them only as the system's own `malloc`, as today.

## 5. Options

Four ways to write the one manager, from the smallest change to the largest; the CPU and memory figures of the game are measured in part 0 (the tags, their blocks and bytes per map, the peak) and at the end of the step (the load's time, the tick). Part 0's measure ([../progress/step-38-memory.md](../progress/step-38-memory.md) section 4): the zone allocates at the loads (about 6,900 hunk blocks per multiplayer map), in play at most 97 times a second (none in the multiplayer); a level holds 25 to 31 MB of zone in the multiplayer client, 54 to 62 MB in the single player. Each can be combined with the choices of the inventory (one set of tags, one meaning of the hunk, the modules' imports).

| | what | CPU | memory | code |
|---|---|---|---|---|
| A | Raven's manager written once: a block per `malloc`, a header and a tail, one list (freeing a tag walks every block: 5,945 to 12,286 at a map's end, measured) | the same as today | 36 bytes a block plus the C library's own, as today | the smallest: one file, no library |
| B | A on mimalloc (vendored, its own functions only, without replacing `malloc`): a heap per tag, a tag freed by `mi_heap_destroy`, the statistics from the heaps | mimalloc's allocation in place of the system's (to measure: the authors' benchmarks are of 2021 and not of version 3); a tag freed by its pages | no header needed for the tag if each tag is a heap; a partly used page per tag and size class | a library of about 30 files, CMake; `Z_MorphMallocTag` (one caller, the models' cache) has no equivalent: a block cannot change heap, the file would be read into the model's tag directly |
| C | The level's memory a linear arena over reserved virtual memory, as Quake III's hunk and DICE's scope stacks: an allocation is an addition, the level's end a reset; the zone (A or B) for the blocks freed one by one | an allocation of the level a few instructions; a level freed in one call | no header, no free list; the pages committed as they are used, returned at the level's end | an arena per lifetime (the level, the renderer's start), only for memory never freed alone: `Hunk_Alloc`'s callers free nothing alone (step-38-memory.md section 3) |
| D | mimalloc replacing `malloc` and `new` for the whole program | every `new` and `std::` container too (the Ghoul2 instances, the effects, the renderer's per-frame surfaces) | as B, for everything | a redirection DLL on Windows with `/MD`, or `/MT` [L1]; a change of the whole program's behaviour, measured on its own |

## 6. What was not read or verified

- Unreal Engine's allocators' code is not public: its allocators, their caches per thread and its handling of a failed allocation come from Epic's staff on its forum and from secondary sources [E8][E9][E14].
- Three slide decks (Naughty Dog 2015, SCE London 2016, DICE) were read as text extracted from their PDF files: a quotation may differ slightly from the slide.
- No library names MSVC 2026 among its compilers; whether the Segment Heap covers the heaps a program creates is not documented [L52].
- No allocator was built or measured here.

## 7. Sources

Engines and talks:

- [E1] Quake III Arena, `code/qcommon/common.c` (primary): https://github.com/id-Software/Quake-III-Arena/blob/master/code/qcommon/common.c
- [E2] Doom 3 BFG, `neo/idlib/Heap.h` (primary): https://github.com/id-Software/DOOM-3-BFG/blob/master/neo/idlib/Heap.h
- [E3] Doom 3 BFG, `neo/idlib/Heap.cpp` (primary): https://github.com/id-Software/DOOM-3-BFG/blob/master/neo/idlib/Heap.cpp
- [E4] Doom 3 BFG, `neo/renderer/tr_frontend_main.cpp` (primary): https://github.com/id-Software/DOOM-3-BFG/blob/master/neo/renderer/tr_frontend_main.cpp
- [E5] Doom 3 BFG, `neo/renderer/tr_local.h` (primary): https://github.com/id-Software/DOOM-3-BFG/blob/master/neo/renderer/tr_local.h
- [E6] Doom 3 BFG, `neo/idlib/sys/sys_alloc_tags.h` (primary): https://github.com/id-Software/DOOM-3-BFG/blob/master/neo/idlib/sys/sys_alloc_tags.h
- [E7] Epic Games, "Using the Low-Level Memory Tracker in Unreal Engine", UE 5.9 (primary): https://dev.epicgames.com/documentation/en-us/unreal-engine/using-the-low-level-memory-tracker-in-unreal-engine
- [E8] Unreal Engine forums, "Difference in memory allocators", Epic staff's reply, 5 February 2026 (community): https://forums.unrealengine.com/t/difference-in-memory-allocators/2704565 ; "Dealing with Allocator Mismatches with External Libraries", Epic staff, 24 November 2023 (community): https://forums.unrealengine.com/t/dealing-with-allocator-mismatches-with-external-libraries/1416830
- [E9] TensorWorks, "Migrating Unreal Engine cook workloads to Linux with Wine", 3 December 2024 (secondary): https://tensorworks.com.au/blog/migrating-unreal-engine-cook-workloads-to-wine/
- [E10] Godot 4.5, `core/os/memory.cpp` and `memory.h` (primary): https://github.com/godotengine/godot/blob/4.5-stable/core/os/memory.cpp ; https://github.com/godotengine/godot/blob/4.5-stable/core/os/memory.h
- [E11] Godot 4.5, `core/templates/paged_allocator.h`, `rid_owner.h` (primary): https://github.com/godotengine/godot/blob/4.5-stable/core/templates/paged_allocator.h ; documentation, "Core types" (primary): https://docs.godotengine.org/en/stable/engine_details/architecture/core_types.html
- [E12] Epic Games, "Render Dependency Graph in Unreal Engine", UE 5.9 (primary): https://dev.epicgames.com/documentation/en-us/unreal-engine/render-dependency-graph-in-unreal-engine
- [E13] Epic Games, "Memory Insights in Unreal Engine" (primary): https://dev.epicgames.com/documentation/en-us/unreal-engine/memory-insights-in-unreal-engine
- [E14] sentry-native, pull request 2274, a memory reserve for the crash handler, 30 October 2026 (secondary): https://github.com/getsentry/sentry-native/pull/2274
- [E15] Unity 6 manual, "Native memory allocators" (primary): https://docs.unity.com/en-us/engine/6000.0/manual/analysis/performance-memory/native-memory/allocators
- [E16] Unity Collections 2.1, "Allocator overview" (primary): https://docs.unity3d.com/Packages/com.unity.collections@2.1/manual/allocator-overview.html ; Entities 1.0, "World update allocator" (primary): https://docs.unity3d.com/Packages/com.unity.entities@1.0/manual/allocators-world-update.html
- [E17] Unity 6 manual, "Unmanaged C# memory" (primary): https://docs.unity.com/en-us/engine/6000.6/manual/analysis/performance-memory/unmanaged-memory
- [E18] O3DE, "Using Memory Allocators" and "HPHA Memory Debugging" (primary): https://github.com/o3de/o3de.org/blob/main/content/docs/user-guide/programming/memory/allocators.md ; https://github.com/o3de/o3de.org/blob/main/content/docs/user-guide/programming/memory/debugging.md ; `SystemAllocator.cpp` at 2409.2 (primary): https://github.com/o3de/o3de/blob/2409.2/Code/Framework/AzCore/AzCore/Memory/SystemAllocator.cpp
- [E19] A. Fredriksson (DICE), "Scope Stack Allocation" (primary): https://www.slideshare.net/DICEStudio/scope-stack-allocation ; the same slides as a PDF: http://sofiacpp.github.io/advanced-cpp/slides/scopestacks_public.pdf
- [E21] C. Gyrling (Naughty Dog), "Parallelizing the Naughty Dog Engine Using Fibers", GDC 2015 (primary): https://media.gdcvault.com/gdc2015/presentations/Gyrling_Christian_Parallelizing_The_Naughty.pdf
- [E22] A. MacDougall (SCE London Studio), "Building a Low-Fragmentation Memory System for 64-bit Games", GDC 2016 (primary): https://media.gdcvault.com/gdc2016/Presentations/MacDougall_Aaron_Building_A_Low.pdf
- [E23] N. Gray (Our Machinery), "Virtual Memory Tricks", 6 November 2017, archived copy (primary): https://ruby0x1.github.io/machinery_blog_archive/post/virtual-memory-tricks/index.html

Libraries:

- [L1] mimalloc, README, branch `main3` (primary): https://github.com/microsoft/mimalloc/blob/main3/readme.md
- [L2] mimalloc, releases (primary): https://github.com/microsoft/mimalloc/releases
- [L3] mimalloc v3.7.2, `include/mimalloc.h` (primary): https://github.com/microsoft/mimalloc/blob/v3.7.2/include/mimalloc.h
- [L4] mimalloc v3.7.2, `include/mimalloc-stats.h` (primary): https://github.com/microsoft/mimalloc/blob/v3.7.2/include/mimalloc-stats.h
- [L5] mimalloc documentation, "Heap Allocation" (primary): https://microsoft.github.io/mimalloc/group__heap.html
- [L6] mimalloc documentation, "Extended Functions" (primary): https://microsoft.github.io/mimalloc/group__extended.html
- [L8] mimalloc documentation, "Environment Options" (primary): https://microsoft.github.io/mimalloc/environment.html
- [L10] mimalloc v3.7.2, `src/alloc/alloc-generic.c` (primary): https://github.com/microsoft/mimalloc/blob/v3.7.2/src/alloc/alloc-generic.c
- [L11] mimalloc v3.7.2, `src/heap/theap.c` (primary): https://github.com/microsoft/mimalloc/blob/v3.7.2/src/heap/theap.c
- [L13] mimalloc v3.7.2, `src/arena/arena-heap.c` (primary): https://github.com/microsoft/mimalloc/blob/v3.7.2/src/arena/arena-heap.c
- [L14] mimalloc v3.7.2, `include/mimalloc/types.h` (primary): https://github.com/microsoft/mimalloc/blob/v3.7.2/include/mimalloc/types.h
- [L15] mimalloc v3.7.2, `CMakeLists.txt` (primary): https://github.com/microsoft/mimalloc/blob/v3.7.2/CMakeLists.txt
- [L16] rpmalloc, README, branch `develop` (primary): https://github.com/mjansson/rpmalloc
- [L17] rpmalloc 2.0.1, README (primary): https://github.com/mjansson/rpmalloc/blob/2.0.1/README.md
- [L18] rpmalloc 2.0.1, `rpmalloc/rpmalloc.h` (primary): https://github.com/mjansson/rpmalloc/blob/2.0.1/rpmalloc/rpmalloc.h
- [L19] rpmalloc, releases (primary): https://github.com/mjansson/rpmalloc/releases
- [L20] rpmalloc 2.0.0, release notes, 10 July 2026 (primary): https://github.com/mjansson/rpmalloc/releases/tag/2.0.0
- [L22] rpmalloc 2.0.1, the repository's files and `LICENSE` (primary): https://github.com/mjansson/rpmalloc/tree/2.0.1
- [L23] jemalloc, releases (primary): https://github.com/jemalloc/jemalloc/releases
- [L25] jemalloc 5.4.0, `COPYING` (primary): https://github.com/jemalloc/jemalloc/blob/5.4.0/COPYING
- [L26] jemalloc 5.4.0, `INSTALL.md` (primary): https://github.com/jemalloc/jemalloc/blob/5.4.0/INSTALL.md
- [L27] jemalloc(3) manual, 5.4.0 (primary): https://jemalloc.net/jemalloc.3.html
- [L28] Meta Engineering, "Investing in Infrastructure: Meta's Renewed Commitment to jemalloc", 2 March 2026 (primary): https://engineering.fb.com/2026/03/02/data-infrastructure/investing-in-infrastructure-metas-renewed-commitment-to-jemalloc/
- [L29] J. Evans, "jemalloc Postmortem", 12 June 2025 (primary): https://jasone.github.io/2025/06/12/jemalloc-postmortem/
- [L31] snmalloc, README (primary): https://github.com/microsoft/snmalloc
- [L32] snmalloc, `docs/BUILDING.md` (primary): https://github.com/microsoft/snmalloc/blob/main/docs/BUILDING.md
- [L38] snmalloc, releases (primary): https://github.com/microsoft/snmalloc/releases
- [L41] snmalloc, issue 782, "Improve Overriding on Windows", opened 2 July 2025 (primary): https://github.com/microsoft/snmalloc/issues/782
- [L42] snmalloc, `src/snmalloc/override/new.cc` (primary): https://github.com/microsoft/snmalloc/blob/main/src/snmalloc/override/new.cc
- [L43] TCMalloc, repository (primary): https://github.com/google/tcmalloc
- [L44] TCMalloc, "Platforms" (primary): https://google.github.io/tcmalloc/platforms.html
- [L47] TCMalloc, "Reference" (primary): https://google.github.io/tcmalloc/reference.html
- [L49] TCMalloc, "Stats" (primary): https://google.github.io/tcmalloc/stats.html
- [L52] Microsoft Learn, "Application manifests" (`heapType`) (primary): https://learn.microsoft.com/en-us/windows/win32/sbscs/application-manifests
- [L54] Microsoft Learn, `HeapCreate` (primary): https://learn.microsoft.com/en-us/windows/win32/api/heapapi/nf-heapapi-heapcreate
- [L55] Microsoft Learn, `HeapAlloc` (primary): https://learn.microsoft.com/en-us/windows/win32/api/heapapi/nf-heapapi-heapalloc
- [L56] Microsoft Learn, `HeapDestroy` (primary): https://learn.microsoft.com/en-us/windows/win32/api/heapapi/nf-heapapi-heapdestroy
- [L58] Microsoft Learn, `HeapSummary` (primary): https://learn.microsoft.com/en-us/windows/win32/api/heapapi/nf-heapapi-heapsummary
- [L63] microsoft/WinDev, issue 39, Microsoft staff's reply on opting parts of a program into the Segment Heap (community): https://github.com/microsoft/WinDev/issues/39
- [L64] XDA Developers, Chrome and the Segment Heap, 18 June 2020 (secondary): https://www.xda-developers.com/google-chrome-memory-use-drop-adopting-windows-10-feature/
- [L66] glibc, home page (primary): https://sourceware.org/glibc/
- [L70] glibc manual, "Statistics of Malloc" (primary): https://sourceware.org/glibc/manual/latest/html_node/Statistics-of-Malloc.html
- [L72] glibc manual, "Basic Allocation" (primary): https://sourceware.org/glibc/manual/latest/html_node/Basic-Allocation.html
- [L75] libmalloc, `include/malloc/malloc.h` (primary): https://github.com/apple-oss-distributions/libmalloc/blob/main/include/malloc/malloc.h
- [L77] libmalloc, `man/malloc_zone_malloc.3` (primary): https://github.com/apple-oss-distributions/libmalloc/blob/main/man/malloc_zone_malloc.3
- [L79] libmalloc, tags (primary): https://github.com/apple-oss-distributions/libmalloc/tags
- [L83] B. Karadžić, "Blocks with ownership", 16 November 2026, mimalloc-bench run by the author of a competing allocator (community): https://bkaradzic.github.io/posts/memory-management/

Licences:

- [X1] Free Software Foundation, "Various Licenses and Comments about Them" (primary): https://www.gnu.org/licenses/license-list.en.html
