# The collision

The collision of the three games, written once: one static library, `modernjk_collision`, which needs no engine, and its engine part (`engine/`), which each engine compiles against its own headers. Since 30 November 2026 the multiplayer's client and dedicated server are built from it; the single player's engines follow.

## In the game

Everything that stops a player, a shot or a saber against the map comes from here: a player's box swept along the move and stopped 0.125 units from the wall it meets, a shot's point traced to the first brush or curved patch in its way, the water, lava and slime a player stands in, the doors and lifts traced where they are, the clusters a player sees (which decide what each snapshot carries) and the areas the doors join (which decide where a sound is heard). Each brush and patch is tested with the operations of Quake 3's and Jedi Academy's code, in the same order, computed in `double` from the map's floats since 1 December 2026, and the trace is rounded to floats once, when it is written: a box sliding along a slope 0.125 units from it touches it or not by the exact answer, not by the floats' rounding; the game's positions and the network stay floats. The world's are found by a hierarchy of boxes, eight children per node, instead of the walk down the BSP tree, and the trace keeps the nearest by a rule that does not depend on the order they are tested in: of the brushes and patches hit at the same distance (a player landing on the seam of two floor brushes of other materials, a shot on a wall a clip brush covers), the one whose face holds the box's centre there gives the plane, the surface (the footsteps, the impact) and the contents, then the lowest number; the box starts in solid if it starts in any of them.

`r_debugSurface 1` (a cheat) draws the collision around the view: every brush and curved patch within 512 units, coloured by what it holds (grey for the solid, magenta for the player clips, blue for the water...), the doors and lifts where they are drawn, the traces of the last 10 ms, the boxes of the world's hierarchy a colour per depth, and the face at the centre of the screen outlined in yellow with a line in the console that names it (its brush or patch, its contents, surface flags and material, its shader). `r_debugSurfaceContents 16` keeps the player clips alone. A curved patch's collision is a grid of flat facets up to 16 units from the curve, so on a rounded column it lies inside the surface the renderer draws and is hidden by it; `r_drawworld 0` and `r_clear 1` show the collision alone.

## Files

| file | what it does |
|---|---|
| `collision.h` | the library's interface: `ClipMap` (a map read from its file's bytes: the traces, the rotated traces, the contents of a point, the leaves, the visible sets, the areas), `BoxModel` (the temporary box an entity without a brush model is traced as), `Sweep`, `Placement`, the load's result and messages |
| `geometry.h` | what the traces test: the brushes and their sides, each with a copy of its plane, the patches cut into facets, the BSP tree's nodes and leaves, the models, the world's hierarchy; every reference an index |
| `hierarchy.h`, `hierarchy.cpp` | the world's brushes and patches in a bounding volume hierarchy of eight children per node (split directly by the surface area heuristic, leaves of at most 8), built when the map is read the same on every compiler and system; a node of 256 bytes, its boxes tested four at once with SSE2 on x86-64 and NEON on arm64, the eight in one with AVX2 where the processor has it (chosen when the map is read, the same results), the nearest child taken first; each primitive's contents beside the leaves' list |
| `vector.h`, `vector.cpp` | the vector operations of the engine's `q_math.h` written again with the same operations (`q_math.h` is not clean under the strict warnings), as templates on the number a trace computes (`Real`: `double` in the games, `__float128` in the replay's oracle of precision), a box's sides rounded outward to floats, `q_libm.h`'s functions |
| `exact.h` | the exact tests, written once as templates on `Real`: a brush's planes four at once (two `double` lanes at a time with SSE2 or NEON, each lane the scalar test's operations), the planes' collision, the nearest contact and its tie rule (two contacts whose fractions give the same float are at the same place), the trace written in floats once (`WriteTrace`) |
| `bsp_file.h` | the records of the map's file (RBSP version 1) as they are written there, and the copy of a lump's records |
| `load.cpp` | the clip map read from the file, lump by lump in the engine's order; an index the reading follows checked, and the map refused with a message when it is out of the file's arrays |
| `patch.h`, `patch_impl.h`, `patch.cpp` | the curved patches, generated and kept in `double` with id's epsilons for merging their planes: a patch's control points subdivided into a grid within 16 units of the curve, each quad a facet or two triangles closed by border planes and bevels; the box and the point swept against them; a patch's box rounded outward to floats for the hierarchy |
| `winding.h` | the convex polygons the patches' generation and the debug drawing cut, templates on `Real` |
| `trace_work.h`, `trace.cpp` | the traces: the box made symmetric around its centre in `Real`, swept through the world's hierarchy (in floats: the trace's points rounded for its ray, under the margin), nearest child first, or a brush model's own list, tested against each brush plane by plane and each patch facet by facet, each on its own; the nearest kept by the tie rule; the rotated traces, their matrix in `double` |
| `oracle.h` | for the tools and the tests: the world traced with every brush and patch tested, without the hierarchy, and each one's own result |
| `fuzz/fuzz_trace.cpp`, `fuzz/fuzz_load.cpp` | the libFuzzer targets (`windows-clang-fuzz`): the traces through a map, any coordinate, each world trace against the oracle; the loader on any map file |
| `world.cpp` | the contents of a point in `double` (the world's through its hierarchy: a point on a brush's face is inside, wherever the BSP's planes pass), the leaf of a point and the leaves of a box in `double` (the renderer's view leaf takes the same test), the visible sets of the clusters, the areas and their doors |
| `debug.h`, `debug.cpp` | the debug drawing's polygons: every brush side and patch facet as a polygon, built when the drawing is turned on and freed when it is turned off, the shaders' names read from the file again; the primitives of a box; the hierarchy's boxes around the view; what a trace hit, found back from its plane |
| `engine/cm_engine.cpp` | the engine's `CM_*` functions over the library: the world's clip map and the sub-BSPs `misc_bsp` places in it, their models' handles, the map's file read and kept for the renderer, the errors; the debug drawing (the renderer's hook, the modules' traces recorded while it is on) |

## Rules

- `modernjk_collision` and its engine part follow the C++ Core Guidelines (GUIDELINES section 5), with the strict warnings netcodec has and clang-tidy at zero (`.clang-tidy` here); the engine part keeps the engine's shape at its boundary (free functions, `vec3_t`, `trace_t*`).
- The exact tests keep the engine's operations in their order (the planes' collision, the brushes', the facets', the patches' planes), computed in `Real` from the map's floats, each float converted exactly where it is used and the result rounded to floats once; no fused multiply-add. The hierarchy's walk stays in floats: it only culls, with its margin.
- A trace's work and ray built where they are returned (`MakeTraceWork`, `MakeRay`; GUIDELINES section 6): copied from arrays filled apart, GCC read them back by wider loads the processor cannot forward from the stores.
- AVX2 only through functions marked `COLLISION_TARGET_AVX2` (`[[gnu::target("avx2")]]` with GCC and clang), never a file built with `-mavx2`: a shared function inlined into them is compiled for them alone, so that no AVX2 copy can reach a processor without it; what their loops call is always inlined (`COLLISION_ALWAYS_INLINE`) or called after the registers' upper halves are cleared, never SSE code run with them in use, which some processors pay for at each instruction; no fused multiply-add anywhere (`-ffp-contract=off`, `/fp:precise`, the binaries checked for none).
- A trace's result never depends on the order its brushes and patches are tested in, nor on the hierarchy: each is tested on its own from the whole move (a patch as if nothing were hit before it), the nearest kept by the tie rule, the start in solid set by each. The hierarchy only culls, conservatively (a node's test widened by the swept box and a margin of 1 unit), and the replay of `docs/modernization/tools/collision/replay` proves it: its traces give the bytes of every primitive tested (`--oracle`), and each difference from the engine's code before the hierarchy, in the calls recorded in games of 16 bots and drawn at random over the 102 maps of the three games, is explained by the primitives' own results (a tie, a start in solid, a nearer hit the walk missed, a patch's plane).
- Nothing of the debug drawing exists or runs while it is off: its polygons are built when it is turned on, the modules' traces recorded through their tables of the engine's functions swapped meanwhile.
- A malformed map is refused with a message naming the element and the index, never read past its arrays.

## Example

```cpp
// a player's move through the world
trace_t trace;
world.Trace(trace, 0, {.start = from, .end = to, .mins = {-15, -15, -24}, .maxs = {15, 15, 40}, .mask = MASK_PLAYERSOLID});
// trace.fraction: how far the box went before a brush stopped it, trace.plane: what stopped it

// a door, turned half round, in its own frame
world.TransformedTrace(trace, door, {.start = from, .end = to, .mask = MASK_SHOT}, {.origin = doorOrigin, .angles = {0, 180, 0}});
```

## Tests

`test/collision` (`modernjk.collision` in `ctest`), on a map built in memory (a floor under the tree's one node, a door, a flat patch): its load and three refusals; a box falling on the floor, a start inside it, the position tests, the door traced and turned, the temporary box, the patch stopping a point from its front only; on a second map, the rules: a box on the seam of two floor brushes taking the one under its centre, a start in solid with a hit at fraction 0, a patch hit nearer than a brush, the hierarchy against every primitive tested; the contents, the leaves, the visibility and the areas; the debug drawing's polygons (each brush's six faces on their planes with their shaders' names, the patch's one face, no names without the file), the primitives of a box by contents and by model, and what a point trace hit. `test/collision/exact.cpp`: the `double` lanes and the scalar test the same bits on 20,000 random planes and sweeps, a fraction just below 1 never written as 1, the outward roundings.

The fuzzers, on cores the games do not use: `COLLISION_FUZZ_MAP=build/collision/maps/mp/ffa3.bsp collision_fuzz_trace <work folder>` (a difference from the oracle stops it and prints both traces), `collision_fuzz_load -max_len=16777216 <work folder> <maps' folder>`.
