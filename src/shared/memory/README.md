# The engines' memory

One memory system for the multiplayer's and the single player's engines, on the C++ allocation functions
(`::operator new` without exceptions), written after the C++ Core Guidelines (clang-tidy at zero, `.clang-tidy`); plan
step 38, [docs/modernization/progress/step-38-memory.md](../../../docs/modernization/progress/step-38-memory.md).

A `memory::System` (`memory.h`) hands out memory of three kinds:

- **Blocks freed one by one** (`Allocate(size, tag)`, `Free`): each carries a 16-byte header in front of it, its size
  and its tag, which `Free` reads to keep the tag's figures. Example: a file read whole, freed by its reader.
- **Blocks freed together**: a tag whose blocks all go at once (`FreedTogether`, today `G_ALLOC`, the single player's
  game) keeps its blocks in a list, two links of 16 bytes more in front of each header, which `FreeTag` walks to free
  them all; they can still be freed one by one before. Example: the game's strings and records, all freed before the
  next game starts.
- **Arenas** (`Allocate(arena, size, tag)`, `Reset`): what lives exactly as long as a level (`Arena::LEVEL`) or the
  renderer (`Arena::RENDERER`) and is never freed alone. An arena takes blocks of 2 MiB, hands their bytes out in order
  (an allocation is an addition), and gives every block back at its reset; a request larger than a block gets a block
  of its own. Example: the map's surfaces and nodes, freed at the next map.

Every allocation is aligned to 16 bytes. Each tag counts its bytes in use, its blocks in use and its allocations since
the start (`Stats`); `Bytes` and `Peak` give the totals. An allocation that fails calls the purge function the engine
sets (`SetPurge`, which frees caches the engine can load again) and tries again while it frees something, then gives a
null pointer. There is no magic number or guard: AddressSanitizer checks the builds that have it, every block being one
of its own allocations.

A `System` is used by the thread that made it (checked in debug builds).

Its tests: `test/memory`.
