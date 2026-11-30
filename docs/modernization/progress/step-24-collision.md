# Step 24: the map's BSP and the traces

Plan step 24 ([../PLAN.md](../PLAN.md)): everything that touches the map's BSP and every trace (the world, the entities, the boxes, the doors' brush models, Ghoul2 and the saber), faster, with the same results unless a defect is fixed knowingly. This page holds the step's decisions, its parts, what an implementation must keep, how it is measured, and how to resume. The survey, its measures and its sources are in [../surveys/collision-traces.md](../surveys/collision-traces.md), with five background reports beside it ([../surveys/collision-traces/](../surveys/collision-traces/05-inventory.md): `01-engines.md`, `02-melee.md`, `03-libraries.md`, `04-precision.md`, `05-inventory.md`, the last one every trace and collision function of the code with its file and line); the prototype's tools are in [../tools/collision/](../tools/collision/README.md).

## 1. Parts

| part | what | state |
|---|---|---|
| 0 | the survey with sources, the prototype on recorded traces, the decisions | ✅ done (29 and 30 November 2026): [../surveys/collision-traces.md](../surveys/collision-traces.md), section 2 below |
| 1 | one collision module in `src/shared` for the three games, the multiplayer's behaviour, the multiplayer compiled from it, its results identical | ⏳ |
| 2 | the world's traces and point contents through a 4-wide bounding volume hierarchy, the rule for ties, "start in solid" complete, optimized in depth | ⏳ |
| 3 | the single player on the shared module, each of its differences decided (section 5.3) | ⏳ |
| 4 | the map's loader checking every index of the file, every map of the three games checked | ⏳ |
| 5 | the defects of the collision and of the visible sets (decisions 9 to 14) | ⏳ |
| 6 | Ghoul2: the model turned to its legs, the exact capsule test, the nearest record without the limit of 16, the cache of the skinned model per frame, a hierarchy over its triangles, player 0's extra test | ⏳ |
| 7 | the saber's path between its 20 Hz instants from the animation at every tick | ⏳ |
| 8 | the step's end: CHANGES.md, GOLDEN.md, the scenarios, the VM validations, the documents, the commit's title | ⏳ |

The order of parts 1 and 2 was proposed on 30 November 2026 (the module first, so that the hierarchy is written once, in it); parts 3 to 7 may be reordered at their start. Each part ends with its checks (section 4) before the next starts.

## 2. The decisions (30 November 2026)

The numbers are those of the survey's options and of the questions asked the same day. Precision and reactivity first, even where a fix changes the game's behaviour (30 November 2026).

1. **The world's traces through a 4-wide bounding volume hierarchy** over the world's brushes and patches (the survey's option 1b): the hierarchy only finds the candidates; the engine's exact tests (`CM_TraceThroughBrush`, `CM_PlaneCollision`, `CM_TraceThroughPatchCollide`, `CM_TracePointThroughPatchCollide`) decide the contact, their arithmetic unchanged. `CM_PointContents` of the world through it too. The BSP tree stays for the visible sets and the areas (`CM_PointLeafnum`, `CM_ClusterPVS`, the snapshots) and the renderer.
2. **Ties by a rule**: among the primitives hit at the same fraction, the one whose face holds the point of contact under the swept shape's centre, then the lowest number; "start in solid" set by every primitive holding the start (no stop at the first hit at fraction 0 hiding it). The rule replaces the BSP leaves' order; a patch's point test evaluated without depending on the current fraction (section 3.2), so that a trace's result does not depend on any order.
3. **The hierarchy written here**, from the prototype; no library fitted (the survey's section 4: madmann91/bvh binary only and without SIMD, Box3D's tree v0.1.0 inside its engine, tinybvh rays only and fused on arm64, Embree and PhysX from 5.11.0 under Apache 2.0, Jolt another test). **The state of the art, optimized in depth**, every optimization measured (time and results): nodes of 64 bytes (a cache line) with bounds quantized and rounded outward, the brushes' data contiguous in the tree's order, the plane tests in SIMD with the same operations per lane (the same bits), a traversal nearest first with an early end, prefetching; SSE2 the baseline and NEON on arm64; **AVX2 used where it brings a real gain** (processors since 2013: Intel Haswell, AMD since 2015), chosen at run time with SSE2 for the processors without it, the same results (no fused multiply-add, which those processors also have).
4. **One collision code for the three games** in `src/shared` (GUIDELINES.md section 6), the multiplayer's behaviour the reference, each difference of the single player decided (section 5.3), its position test against patches taken everywhere (fixes decision 13).
5. **Ghoul2's tests with the model turned to its legs**, as the cgame draws it and as the server places the sabers: the saber's test (`G_G2TraceCollide`), the engine's Ghoul2 hook of the traces (`SV_ClipMoveToEntities`, the shots), the cgame's crosshair (`CG_G2TraceCollide`). The single player already does it (`client->legsYaw`, `src/code/server/sv_world.cpp`).
6. **Ghoul2's cost**: a cache of the skinned model per entity and frame, valid while its pose does not change, and a hierarchy over its triangles, refitted rather than rebuilt.
7. **Ghoul2's radius test made exact**: a swept capsule (the segment with its radius) against each triangle, the nearest hit kept without the limit of 16 records.
8. **The saber's path between its 20 Hz instants traced from the animation evaluated at every tick of 10 ms** (the bolts' places at the 4 ticks between two instants), the damage still decided at the 20 Hz instants (the model of plan step 14: the damage depends on the blade's move in 50 ms). Precision of the path; the reactivity unchanged (a contact still found at the instant after it, up to 40 ms later).
9. **Player 0's extra Ghoul2 test removed**: the test only for an entity whose box the trace hit.
10. **The snapshot's cluster test over 16 clusters fixed**: an entity sent exactly when one of its clusters is visible.
11. **`SV_inPVS` and `SV_inPVSIgnorePortals` for a point in solid fixed**: a point in solid sees nothing.
12. **The facets' border planes**: a plane beyond the array refused with a warning, as ioquake3 does.
13. **A box in a curved patch "start in solid"** in the multiplayer: the single player's position test.
14. **The small defects fixed in the new code**: the brush stamps (gone with the hierarchy, which visits a primitive once), `cm_playerCurveClip`'s inverted condition, the brush box test's missing epsilon, the plane's `type` and `signbits` of a patch hit, the near-side split's epsilon (gone with the walk).
15. **The map's loader checks every index of the file** (planes, brushes, sides, leaves, leaf lists, patches and their vertices, the visibility's size, the number of areas against `MAX_MAP_AREA_BYTES`) and refuses a malformed map with a clear message (which map, which element, which index, why); every map of the multiplayer, of Jedi Academy's single player and of Jedi Outcast loaded with it to find any that fails.

Also stated on 30 November 2026: the collision is computed by the server, which decides, and by the client for its prediction (the cgame's `CG_Trace` → `CM_BoxTrace`), so the same module serves both and must give the same results on Windows and Linux, client and server alike; a Linux server on any x86-64 or arm64 processor runs the baseline. A collision on Jolt Physics, which would replace the exact test itself and change the movement's feel, is plan step 32, hypothetical.

## 3. What the implementation must keep

### 3.1 The rules (detail and sources: [../surveys/collision-traces/04-precision.md](../surveys/collision-traces/04-precision.md) section 7)

- **The exact tests' arithmetic unchanged**: the same operations in the same order and types, the `double` `SURFACE_CLIP_EPSILON` (`src/shared/qcommon/q_collision.h`), the `double` `1.0 / (t1 - t2)`, `(mins + maxs) * 0.5` in double, `Q_fabs` in double, the multiplayer's `f > enterFrac * (d1 - d2)` before the division (`CM_PlaneCollision`). A float-only rewrite would not be bit-identical.
- **No fused multiply-add** anywhere in the collision (`-ffp-contract=off`, `/fp:precise`, `ProjectOptions.cmake`; no `_mm_fmadd_ps`, `vfmaq_f32`, `fmaf`, contraction pragmas); only IEEE operations (no reciprocal or square root estimates).
- **The culling conservative**: a node's box is the exact union of its primitives' boxes (brush bounds from their six axial sides, `CM_BoundBrush`; patch bounds already widened by 1 unit at load); a test of the segment against a node is widened by the swept shape's half extents and a margin at least `SURFACE_CLIP_EPSILON` plus the rounding of coordinates up to 65,536 (the prototype used 1 unit and lost no hit in 4.5 million traces); a node skipped by the current fraction only when its entry is strictly beyond it; quantized bounds rounded outward; no fixed stack that drops nodes.
- **Only the world tree's leaves**: the map's file holds a leaf for each brush model (doors, an elevator), outside the tree; the hierarchy takes the brushes and patches of the leaves reached from node 0 (the prototype's first version took every leaf and collided with the doors at their spawn place).
- **The same results on the three compilers and on x86-64 and arm64**: checked by replaying recorded traces built by each (section 4).
- **Reentrant traces**: the hierarchy visits each primitive once, so the brush and patch stamps (`checkcount`) go; the temporary box (`CM_TempBoxModel`'s globals) and Ghoul2's globals stay for now (to remove if traces ever run on several threads).

### 3.2 What the decided rule changes, and the cases to handle

- **Ties**: the prototype's statistics (`tmptrace_stats`) count the traces whose nearest fraction is reached by several primitives with another plane, surface or contents: 0.006 to 1.92 % of the world's traces (survey section 5.3). The rule must be computed only then: during the traversal, keep the primitives that reach the current fraction exactly; when a nearer one comes, the list restarts.
- **"Start in solid"**: the engine stops at the first hit at fraction 0, so a brush holding the start visited later does not set the flag; the new code sets it from every primitive holding the start: query the primitives whose box holds the start (the start's position test), not the whole sweep.
- **The patch's point test** (`CM_TracePointThroughPatchCollide`) skips a facet whose crossing, without the epsilon, lies beyond the trace's current fraction, while its fraction with the epsilon is nearer: its result depends on what was tested before (95 point traces of 302,085 on `mp/ctf5`). Evaluate each patch as if the fraction were 1, then compare.
- **A patch hit's plane**: write its `type` and `signbits` (today they are left from an earlier hit).
- **Brushes and patches in one leaf**: the engine tests the brushes first; with the rule, the order between them no longer matters.

### 3.3 The entry points the module serves (detail: [05-inventory.md](../surveys/collision-traces/05-inventory.md) section 1.3)

- The server: `SV_Trace`, `SV_ClipToEntity`, `SV_ClipMoveToEntities`, `SV_PointContents`, `SV_LinkEntity`, `SV_EntityContact`, `SV_inPVS`, `SV_inPVSIgnorePortals`, `SV_AdjustAreaPortalState`, the snapshots, the bots (`sv_bot.cpp`), the engine's NPC navigator (`NPCNav/navigator.cpp`).
- The client: the cgame's `CM_PointContents`, `CM_TempModel`, `CM_Trace`, `CM_TransformedPointContents`, `CM_TransformedTrace` (`client/cl_cgameapi.cpp`); on a listen server the client and the server share one clip map (the client's `CM_LoadMap` returns early when the name matches).
- The renderers: `CM_BoxTrace` for the ragdolls (`G2_bones.cpp`) and the roof culling (`tr_world.cpp`, a point position test in a loop), the visible set for `R_inPVS`, `CM_PointContents` for the weather.
- The sub-BSPs (`misc_bsp`): each its own clip map, its models traced brush by brush; the hierarchy can cover them too.

## 4. How it is measured and checked

### 4.1 The prototype's tools ([../tools/collision/README.md](../tools/collision/README.md))

- The worktree `E:\Git\jka\ModernJK_bsp` (detached at the commit of 29 November 2026, `refactor(platform): step 15, the step's end, ...`), built with the preset `windows-clang-release` (only `modernjkded` and `jampgame`), with `prototype.patch`, `tmptrace.h` and `tmptrace.inc` applied. It stays until the step no longer needs it; `git worktree remove ../ModernJK_bsp` then.
- The recorded traces: `E:\Git\jka\ModernJK_bsp\traces\` (`ffa3.trc`, `ctf5.trc`, `ffa2.trc`, `siege_desert.trc`, 950 MB, untracked): 90 s of game with 16 saber bots, seed 7, fast mode, recorded on 29 November 2026. Recorded again in 15 s per map: `MAP=mp/<map> SEED=7 FAST=1 BUILD=E:/Git/jka/ModernJK_bsp/build/windows-clang-release/bin PREMAP="tmp_tracerec <file>" bash docs/modernization/tools/gamestats/gamestats_windows.sh 1 "rec|<worktree bin>/jampgamex86_64.dll"`.
- `tmptrace_replay <file> <passes> <variant>`: every record checked byte for byte against the engine and the variants, then timed. `tmptrace_stats <file>`: the walk's counters, the ties, the misses, "start in solid". `TMP_WALK=<n>` in the server's environment for the scenarios and the tick (`tickbench.sh`). `TMP_G2CHECK=1`, `TMP_G2LEGS=1`, `tmpg2` for Ghoul2.

### 4.2 The checks of each part

- **Part 1** (the module, the multiplayer's behaviour): every record of the four maps identical byte for byte (the replay against the records); the scenarios `golden: SAME`; `gamestats` lines identical with seeds; the tick unchanged within the noise.
- **Part 2** (the hierarchy, the rule): the replay's differences only in the traces the statistics list as ties, "start in solid" or patch order, each class counted and explained; no lost hit (every primitive tested alone as the oracle); the scenarios, every difference explained in GOLDEN.md; the tick measured with clang on Windows (three servers per build, seed 5, the method of plan step 14 part 7: section 4.3), with GCC on the VPS (the server's target; final measures with GCC 16 as the plan's rule) and MSVC on the Windows VM; the replay timings per optimization (A/B on core 20, the VMs off).
- **Part 3** (the single player): its traces recorded in Jedi Academy's and Jedi Outcast's single player (the recorder ported to `src/code`), each decided difference counted; the single player's maps loaded and played by hand.
- **Part 4** (the loader): every map of the three games loaded by a dedicated server and by the single player, none refused, a crafted map refused with its message (a test in `test/`).
- **Parts 5 and 6**: the defects reproduced where possible (bots, scenarios, a crafted map), before and after shown; Ghoul2's results identical with the cache (the cache only avoids the same computation), the exact test's differences counted (hit locations in the scenarios); the Ghoul2 cost per test and per tick (`tmpg2`'s method).
- **Part 7**: the saber's scenarios, every difference explained; the cost per tick.
- **Every part**: the VM validations (`validate.sh`, `validate.bat`) before its commit, the arm64 build's results checked when the Raspberry Pi 4B is used.

### 4.3 The reference numbers (survey section 5)

- The collision of one replay pass (the 90 s of game): `mp/ffa3` 589.5 ms, `mp/ctf5` 506.6, `mp/ffa2` 244.1, `mp/siege_desert` 419.6 (clang, Windows, 5 passes); the prototype's 4-wide hierarchy 0.324, 0.388, 0.675, 0.499 of it; the walk with leaf boxes 0.735, 0.607, 0.793, 0.691.
- The tick with 16 bots, 2 min of game, seed 5, three servers per variant: `mp/ffa3` 179.7 µs (the prototype's hierarchy 121.9), `mp/ctf5` 160.6 µs (119.4).
- Ghoul2: 9.7 to 10.5 µs per test (skeleton 0.5, skinning 4.7 to 5.2, triangles 4.4 to 4.7), 16.5 µs per tick (10.6 %), 73 % of the tests on a model already tested in the frame.

## 5. Facts an implementation needs

### 5.1 The multiplayer's trace today ([05-inventory.md](../surveys/collision-traces/05-inventory.md) section 1.4)

- `CM_BoxTrace` = `CM_Trace` with origin 0: the box made symmetric, the corner table `offsets[8]` by the planes' sign bits, the swept box `tw.bounds`; the position test only when the start equals the end and the box is a point; the world (`firstNode` 0) always through `CM_TraceThroughTree`, so `CM_PositionTest` is reached only for brush models; `endpos = start + fraction * (end - start)` from the unshifted points, `end` exactly at fraction 1.
- `CM_TransformedBoxTrace`: the segment rotated into the model's frame, the box not; the normal rotated back by the transpose; `plane.dist`, `type`, `signbits` left in the model's frame (no multiplayer code reads them).
- `CM_TempBoxModel`: a 6-sided brush in globals, `BOX_MODEL_HANDLE` 511; the capsule handle 510 has no case in `CM_ClipHandleToModel` and no caller uses a capsule (the capsule code is dead in the multiplayer).
- The brush stamps: `cbrush_t::checkcount` an `unsigned short` against the clip map's `int` counter.

### 5.2 Ghoul2 and the saber

- `G2API_CollisionDetect` (`rd-dedicated/G2_API.cpp`; the client's in `rd-vanilla`): `G2_ConstructGhoulSkeleton` (every bone evaluated again, nothing cached between two tests of a frame), `G2_TransformModel` (every vertex of the trace LOD skinned, its unused normals computed too), `G2_TraceModels`: `G2_TracePolys` (point, exact) or `G2_RadiusTracePolys` (a radius, approximate prism, the hit point on the infinite plane without a guard), records stopping at 16, then `qsort` by distance. LOD: `g_g2TraceLod` 3 on the server, `cg_g2TraceLod` 2 on the client.
- The saber: `CheckSaberDamage` traces a ±2 box (`d_saberGhoul2Collision` and `d_saberSPStyleDamage` 1), then `G_G2TraceCollide` with radius 2 when the trace hits a client or a ghoul2 entity; `G_SPSaberDamageTraceLerped` traces points every 8 units along the blade from the old to the new place, the turn split by `MAX_SABER_SWING_INC`; saber against saber through `G_SaberCollide` and `G_BuildSaberFaces` (8 triangles around the blade).
- The legs' angles on the server: `properAngles` after `G_G2PlayerAngles` in `WP_SaberPositionUpdate` (`w_saber.cpp`), stored in `client->renderInfo.modelAngles`; `WP_SaberPositionUpdate` runs on the 20 Hz instants for every client not spectating and every NPC (`g_main.cpp`); whether it reaches the legs' angles for a client holding another weapon is to check at part 6's start. The engine's hook of `SV_ClipMoveToEntities` turns clients to `s.apos.trBase` and does not know the legs' yaw: how the game gives it to the engine is to decide at part 6's start. The cgame's legs' angles: `CG_G2PlayerAngles(cent, legs.axis, rootAngles)` (`cg_players.cpp`).
- The server's ghoul2 clock is the logic instant (`sv.time / 50 * 50`, `server/sv_main.cpp`, plan step 14): evaluating the bolts at the ticks between two instants (decision 8) needs their own time, not that clock; plan step 14 found the blades 40 ms ahead when the two clocks disagreed ([step-14-fixed-tick.md](step-14-fixed-tick.md) section 9).

### 5.3 The single player's differences to decide at part 3 ([05-inventory.md](../surveys/collision-traces/05-inventory.md) section 1.5)

- The position test whenever the start equals the end, whatever the box (taken everywhere by decision 4); `CM_PositionTestInPatchCollide` by Quake 3's "cross" classification against the multiplayer's per-facet planes.
- The live brush test divides then compares (`f = (d1 - eps) / (d1 - d2)`) where the multiplayer multiplies; on a start inside it ORs `trace.contents`.
- No box culling before a patch's test; `cm_playerCurveClip`'s condition with `&&`; `WORLD_SIZE` against 99999 for "no crossing".
- `CM_PointContents`: a 16-entry cache of points and leaves for the world (to drop with the hierarchy); models always through their own leaf.
- `CM_TransformedBoxTrace` rotates the normal back by `AngleVectors(-angles)`, not the inverse for rotations on several axes; no capsule.
- The clip map kept when the same map is loaded again (a respawn), the counter only incremented; `CM_WritePortalState`, `CM_ReadPortalState` (savegames), `CM_TotalMapContents`, `CM_SameMap`, `CM_SnapPVS`; Jedi Outcast's `JK2_MODE` hack (brushes with `SURF_SLICK` lose `CONTENTS_SOLID`: yavin's swamp water).
- `trace_t` carries 16 Ghoul2 records (about 1 KB copied per trace); `SV_Trace` traces the entities over the segment shortened to the world's hit and scales the fraction.

## 6. What is left to verify

- The VPS's processor (AVX2 or not): `grep -m1 -o 'avx2' /proc/cpuinfo` on the VPS, to ask with the first GCC measures.
- The hierarchy's speed with GCC and MSVC (the prototype was timed with clang only).
- Which base maps' entities touch more than 16 clusters (decision 10's effect); whether a shipped map needs more than 26 border planes for a facet (four maps measured, 23 at most; part 4's pass over every map counts them).
- The defects 9, 10, 11 and 13 reproduced in game (checked in the code only).
- How often the saber's Ghoul2 records reach 16 (not counted).

## 7. How to resume

1. Read this page, then [../surveys/collision-traces.md](../surveys/collision-traces.md) sections 1, 5 and 7, then the part's own sources ([05-inventory.md](../surveys/collision-traces/05-inventory.md) for the code's places, [04-precision.md](../surveys/collision-traces/04-precision.md) section 7 for the rules, [03-libraries.md](../surveys/collision-traces/03-libraries.md) and [01-engines.md](../surveys/collision-traces/01-engines.md) for the optimizations' references: Apex Legends' 64-byte nodes, Jolt's and Call of Duty's outward-rounded bounds, DarkPlaces' hierarchy).
2. Check `git log -3` and `git status` in this repository and in the worktree `E:\Git\jka\ModernJK_bsp` (its build in `build/windows-clang-release/bin`, the traces in `traces/`).
3. Take the first part not done in section 1; at its start, decide what the part lists as "to decide at its start" (sections 5.2 and 5.3) and present it with the rest of its open points in one message.
4. Write the part's code against GUIDELINES.md (the new module follows the C++ Core Guidelines, section 5; one code for the trees, section 6; `q_libm.h` only, section 7), then its checks of section 4.2, then its document here, before the commit's title.
