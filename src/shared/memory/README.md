# The engines' memory

One memory system for the multiplayer's and the single player's engines, on the C library's allocation functions
(`std::malloc`, and `std::calloc`, which gives a large zeroed block without writing it), written after the C++ Core
Guidelines (clang-tidy at zero, `.clang-tidy`); plan step 38,
[docs/modernization/progress/step-38-memory.md](../../../docs/modernization/progress/step-38-memory.md).

A `memory::System` (`memory.h`) hands out memory of three kinds:

- **Blocks freed one by one** (`Allocate(size, tag)`, `Free`): each carries a 16-byte header in front of it: its size and
  its tag, which `Free` reads to keep the tag's figures, and a mark, by which `Free` refuses what is not a block in use.
  Example: a file read whole, freed by its reader.
- **Blocks freed together**: a tag whose blocks all go at once (`FreedTogether`, today `G_ALLOC`, the single player's
  game). They lie in an arena of their own, their sizes rounded up to a power of two: one given back alone is the next
  given for its size, `FreeTag` empties the arena, and `Holds` tells one of them from any other address, a text of the
  program included, by looking where the address lies before it reads anything. Example: the game's strings and records,
  all freed before the next game starts.
- **Arenas** (`Allocate(arena, size, tag)`, `Reset`): what lives exactly as long as a level (`Arena::LEVEL`) or the
  renderer (`Arena::RENDERING`) and is never freed alone. An arena takes blocks of 2 MiB and hands their bytes out in
  order (an allocation is an addition); a request over 256 KB that the block being filled has no room for takes a block
  of its own. Its reset keeps one block of 2 MiB for what comes next and gives the others back. Example: the map's
  surfaces and nodes, freed at the next map.

Every allocation is aligned to 16 bytes. Each tag counts its bytes in use, its blocks in use and its allocations since
the start (`Stats`); `Bytes` and `Peak` give the totals. An allocation that fails calls the purge function the engine
sets (`SetPurge`, which frees caches the engine can load again) and tries again while it frees something, then gives a
null pointer. In a build with AddressSanitizer, what an arena has not given is marked, with a gap behind each allocation:
a read or a write there is reported as one past an ordinary block.

A `System` is used by the thread that made it (checked in debug builds).

The tags, the fill and the arenas are in `tag.h`, apart from the rest, which the game modules include through their
`q_shared.h` to name a tag.

**The engines' part** (`engine/`, `mem_public.h` and `mem_engine.cpp`), which each engine compiles against its own
headers: one `System` for the program, reached by the engine's functions `Mem_Allocate` (a block, or memory of an
arena), `Mem_Free`, `Mem_FreeTag`, `Mem_Reset`, `Mem_TagBytes` and `Mem_CopyString`; an allocation that fails, or
the free of what is not a block, stops the program with a message; the copies of an empty text or of one digit are
shared texts, without a block; the commands `zone_stats` and `zone_details`. Each renderer defines the allocation
functions over its imports, so that the code the engines and the renderers share calls one set of names. Example: a
renderer's shader, `Mem_Allocate(R_RegistrationArena(), sizeof(shader_t), memory::Tag::SHADERS, memory::Fill::ZERO)`,
lives in the level's arena when the server registers it, in the renderer's once the client has started the renderer.
The single players' games, their cgames included, call `Mem_Allocate`, `Mem_Free` and `Mem_Holds` through their imports
(`gi.Mem_Allocate(size, memory::Tag::G_ALLOC, memory::Fill::ZERO)`); the multiplayer's modules have pools of their own.

Its tests: `test/memory`; its fuzzer: `fuzz/` (`memory_fuzz`, sequences of allocations and frees).
