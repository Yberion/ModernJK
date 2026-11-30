# The collision

The collision of the three games, written once: one static library, `modernjk_collision`, which needs no engine, and its engine part (`engine/`), which each engine compiles against its own headers. Since 30 November 2026 the multiplayer's client and dedicated server are built from it; the single player's engines follow.

## In the game

Everything that stops a player, a shot or a saber against the map comes from here: a player's box swept along the move and stopped 0.125 units from the wall it meets, a shot's point traced to the first brush or curved patch in its way, the water, lava and slime a player stands in, the doors and lifts traced where they are, the clusters a player sees (which decide what each snapshot carries) and the areas the doors join (which decide where a sound is heard). A trace's result is the one of Quake 3's and Jedi Academy's code, to the bit: the same operations, in the same order and the same types.

`r_debugSurface 1` (a cheat) draws the collision around the view: every brush and curved patch within 512 units, coloured by what it holds (grey for the solid, magenta for the player clips, blue for the water...), the doors and lifts where they are drawn, the traces of the last 10 ms, and the face at the centre of the screen outlined in yellow with a line in the console that names it (its brush or patch, its contents, surface flags and material, its shader). `r_debugSurfaceContents 16` keeps the player clips alone. A curved patch's collision is a grid of flat facets up to 16 units from the curve, so on a rounded column it lies inside the surface the renderer draws and is hidden by it; `r_drawworld 0` and `r_clear 1` show the collision alone.

## Files

| file | what it does |
|---|---|
| `collision.h` | the library's interface: `ClipMap` (a map read from its file's bytes: the traces, the rotated traces, the contents of a point, the leaves, the visible sets, the areas), `BoxModel` (the temporary box an entity without a brush model is traced as), `Sweep`, `Placement`, the load's result and messages |
| `geometry.h` | what the traces test: the brushes and their sides, each with a copy of its plane, the patches cut into facets, the BSP tree's nodes and leaves, the models; every reference an index |
| `vector.h`, `vector.cpp` | the vector operations of the engine's `q_math.h` written again with the same operations (`q_math.h` is not clean under the strict warnings), `q_libm.h`'s functions |
| `bsp_file.h` | the records of the map's file (RBSP version 1) as they are written there, and the copy of a lump's records |
| `load.cpp` | the clip map read from the file, lump by lump in the engine's order; an index the reading follows checked, and the map refused with a message when it is out of the file's arrays |
| `patch.h`, `patch.cpp` | the curved patches: a patch's control points subdivided into a grid within 16 units of the curve, each quad a facet or two triangles closed by border planes and bevels; the box and the point swept against them |
| `winding.h`, `winding.cpp` | the convex polygons the patches' generation and the debug drawing cut |
| `trace_work.h`, `trace.cpp` | the traces: the box made symmetric around its centre, swept down the BSP tree to its leaves or through a brush model's own list, tested against each brush plane by plane and each patch facet by facet; the rotated traces |
| `world.cpp` | the contents of a point, the leaf of a point and the leaves of a box, the visible sets of the clusters, the areas and their doors |
| `debug.h`, `debug.cpp` | the debug drawing's polygons: every brush side and patch facet as a polygon, built when the drawing is turned on and freed when it is turned off, the shaders' names read from the file again; the primitives of a box; what a trace hit, found back from its plane |
| `engine/cm_engine.cpp` | the engine's `CM_*` functions over the library: the world's clip map and the sub-BSPs `misc_bsp` places in it, their models' handles, the map's file read and kept for the renderer, the errors; the debug drawing (the renderer's hook, the modules' traces recorded while it is on) |

## Rules

- `modernjk_collision` and its engine part follow the C++ Core Guidelines (GUIDELINES section 5), with the strict warnings netcodec has and clang-tidy at zero (`.clang-tidy` here); the engine part keeps the engine's shape at its boundary (free functions, `vec3_t`, `trace_t*`).
- The exact tests keep the engine's arithmetic: the walk, the planes' collision, the brushes', the facets', the patches' planes, their operations in the same order and the same types, each conversion to `double` the engine's code made implicitly written as a named cast at the same place; no fused multiply-add. The proof is the replay of `docs/modernization/tools/collision/replay`: every call recorded in games of 16 bots and calls drawn at random over the 102 maps of the three games give the same bytes as the engine's code before the library.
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

`test/collision` (`modernjk.collision` in `ctest`), on a map built in memory (a floor under the tree's one node, a door, a flat patch): its load and three refusals; a box falling on the floor, a start inside it, the position tests, the door traced and turned, the temporary box, the patch stopping a point from its front only; the contents, the leaves, the visibility and the areas; the debug drawing's polygons (each brush's six faces on their planes with their shaders' names, the patch's one face, no names without the file), the primitives of a box by contents and by model, and what a point trace hit.
