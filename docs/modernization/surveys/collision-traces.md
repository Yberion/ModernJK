# The map's collision and the traces: what recent engines and games do, what this engine does, the measures and the options

Plan step 24 ([../PLAN.md](../PLAN.md)): everything that touches the map's BSP and every trace (the world, the entities, the boxes and capsules, the doors' brush models, Ghoul2 and the saber), with the same results as today unless a defect is fixed knowingly. This page is the survey the step starts with (29 and 30 November 2026): what the engine does, what recent engines, games and libraries do, a prototype measured on recorded traces, the defects found, and the options. Five background reports hold the detail and every source: [collision-traces/01-engines.md](collision-traces/01-engines.md) (world collision in 15 engines), [collision-traces/02-melee.md](collision-traces/02-melee.md) (melee, sword and skinned-model hit detection), [collision-traces/03-libraries.md](collision-traces/03-libraries.md) (hierarchies and query libraries, their licences), [collision-traces/04-precision.md](collision-traces/04-precision.md) (precision, robustness, speed), [collision-traces/05-inventory.md](collision-traces/05-inventory.md) (every trace of the code, with file and line). The prototype's tools are in [../tools/collision/](../tools/collision/README.md). The decisions taken on 30 November 2026, the step's parts and how to resume: [../progress/step-24-collision.md](../progress/step-24-collision.md).

Sources are labelled primary (the project's own code, documents, talks, papers), secondary (articles and books by others) or community (forums, wikis, issue threads, reverse-engineering notes), and listed in section 10.

## 1. Summary

- **Where the time goes.** The world's traces are 37 % of a server tick with 16 bots (65.5 µs of 175 µs on `mp/ffa3`, measured by replaying every recorded call). The engine's BSP walk visits few nodes (16 to 25) and leaves (1.3 to 3.5) per trace, but tests 17 to 55 brushes per trace, of which 1 to 3.3 pass their own box test: most of the time is spent rejecting brushes one by one. A saber's Ghoul2 test costs 8.8 to 9.7 µs (skinning every vertex 4.6 µs, the triangles 4 µs), 10.6 % of a tick in a saber game.
- **What others do.** Several engines left the BSP walk for a hierarchy of boxes: DarkPlaces (a bounding interval hierarchy over Quake 3 brushes since 2010, always on since 2020), Apex Legends (a 4-wide tree of 64-byte nodes, "more than twice as fast"), Source 2 and every physics library (trees of boxes). None of them kept Quake 3's results bit for bit. Melee games trace several points of the weapon from their last position to the current one; shooters test boxes or capsules on bones, rewinding the animation state; Doom 3 traced the exact render model, the nearest to Ghoul2.
- **Measured here** on 1.6 to 2.2 million recorded calls per map (four maps, 16 bots): the engine's walk kept with a box filter per leaf gives exactly the same results (every record, every scenario, the same game replayed) at 0.61 to 0.79 of the collision time, a server tick 8 to 13 % shorter; a 4-wide bounding volume hierarchy with SSE2 node tests (written for the prototype) takes 0.32 to 0.68 of the collision time, a tick 26 to 32 % shorter, but differs from today on 0.004 to 1 % of the world's traces.
- **Why a hierarchy differs.** Not its culling (no hit lost in 4.5 million traces): the engine's own results depend on the order it visits brushes. Two brushes hit at the same distance (a floor made of two brushes with other materials, a clip brush over a wall) keep the first one visited: its surface flags give the footsteps' material, the impact effect, the marks. The engine also stops at the first hit at distance 0, so whether a trace "starts in solid" depends on the order too. A hierarchy visits in another order. In the 302 scenarios this changed one count of 4,530 with the binary hierarchy (a distance moved, 12,095 against 12,094 units) and none with the 4-wide one.
- **Defects found and checked in the code** (section 7), the largest: the server tests the saber and the shots against each player's model turned to his view, while the model is drawn, and the sabers placed, turned to his legs, which follow his movement up to 60° away: in a saber game of bots, 15.5 % of the saber's hits change between the two; the single player turns the model to its legs. Others: the Ghoul2 test of player 0 runs even when his box is missed, the area test of the snapshots is inverted for entities over more than 16 clusters, the potentially visible set read before its buffer for a point in solid, a facet's border planes written past their array, the brush stamps that stop working after 65,535 traces.

## 2. What the engine does today

### 2.1 The world

The multiplayer's world collision is Quake 3's (primary: `src/codemp/qcommon/cm_trace.cpp`, `cm_patch.cpp`, `cm_load.cpp`, `cm_test.cpp`; the single player has its own copy in `src/code/qcommon`, different in several functions: [05-inventory.md](collision-traces/05-inventory.md) section 1.5).

- `CM_TraceThroughTree` walks the BSP from the start of the segment to its end; each leaf lists brushes (convex, defined by planes, the first six axial, then the edge bevels the map compiler adds) and curved patches (turned at load into facets, each a surface plane and border planes).
- A trace sweeps a point or a box; the box is made symmetric and each plane is moved by the box's corner chosen by the normal's signs (`dist - dot(offsets[signbits], normal)`), which is the box's Minkowski sum only where the compiler added every bevel. A capsule exists in the code but no multiplayer caller uses one, and the capsule handle has no case in `CM_ClipHandleToModel` (an error if one were used).
- `CM_TraceThroughBrush` takes the latest entering and the earliest leaving fractions of the segment against the brush's planes; a hit is pulled back by `SURFACE_CLIP_EPSILON` (0.125 units, a `double`); a brush replaces the result only if its fraction is strictly smaller (`enterFrac < trace.fraction`), so the first of equal hits stays.
- Point traces against patches take a special path (`CM_TracePointThroughPatchCollide`) that compares the crossing of each facet's plane, without the epsilon, to the trace's current fraction, with it.
- Box traces through a slanted BSP node take both sides unless both ends are more than 2,049 units from its plane (`offset = 2048`, "this is silly", inherited from Quake 3, which the Quake 2 code computed exactly and Enemy Territory replaced by the sum of the box's half extents) (primary: id's Quake 2 and Quake 3 code, Enemy Territory's GPL code).
- A world test with the start equal to the end and no box goes through the sweep (the world's model has a tree, so `CM_PositionTest` is never reached in the multiplayer): a box inside a patch is never "start in solid" there.
- `CM_PointContents` ORs the contents of the brushes of the leaf holding the point (not the patches).

### 2.2 The entities and the brush models

`SV_Trace` (`src/codemp/server/sv_world.cpp`) traces the world, then each entity of the sector tree whose box overlaps the move: a box entity becomes a temporary box brush (`CM_TempBoxModel`), a door or a mover its brush model (`CM_TransformedBoxTrace`, the segment rotated into the model's frame, the box not: "still incorrect for bounding boxes", primary: the code's comment, as in Quake 3). The entity pass covers the whole move, not only the part before the world's hit.

### 2.3 Ghoul2 and the saber

- A trace with `G2TRFLAG_DOGHOULTRACE`, or the saber's own call to `G2API_CollisionDetect` after a plain trace hits a player (`G_G2TraceCollide`, `src/codemp/game/w_saber.cpp`), builds the target's skeleton, skins every vertex of the trace LOD (`g_g2TraceLod`, 3 on the server), and tests every triangle: an exact segment-triangle test for a point, an approximate prism test for a radius (the saber's ±2 box gives a radius of 2), the records stopping at 16 in the order of the model's surfaces, then sorted by distance. Nothing is cached between two tests of the same model in the same frame (primary: `src/codemp/rd-dedicated/G2_API.cpp`, `G2_misc.cpp`).
- The saber is sampled at the game's 20 Hz instants on the 100 Hz tick (plan step 14). Between two instants `G_SPSaberDamageTraceLerped` traces points every 8 units along the blade from their old to their new place, the blade's turn split in steps of `MAX_SABER_SWING_INC` (primary: `w_saber.cpp`), the method melee games publish (section 3.2).

### 2.4 The potentially visible sets and the areas

`CM_ClusterPVS`, `CM_AreasConnected`, `SV_inPVS` (the game and the bots) and `SV_AddEntitiesVisibleFromPoint` (the entities a snapshot carries) read the map's visibility rows and the areas the doors split ([05-inventory.md](collision-traces/05-inventory.md) section 5). The culling against wallhacks that would replace them is plan step 16 ([visibility-culling.md](visibility-culling.md)).

### 2.5 The calls, counted

In the multiplayer game and cgame: 360 trace calls (227 boxes, 133 points, 36 with the start equal to the end, 16 asking for Ghoul2), 51 tests of the visible set, 29 entity listings, 9 point contents; the largest users are the bots' AI (33), the movement (33), the saber (21 traces and 2 direct Ghoul2 tests) and the weapons (20) ([05-inventory.md](collision-traces/05-inventory.md) section 4, every call with its line in its appendix).

## 3. What recent engines and games do

### 3.1 World collision (detail and sources: [01-engines.md](collision-traces/01-engines.md))

| engine | structure | swept shapes | curved surfaces | rotated movers | licence for this project |
|---|---|---|---|---|---|
| Quake 1 | a BSP per player size (3 hulls) | point in a hull | none | segment rotated | GPL v2 or later: usable |
| Quake 2 and its descendants | BSP walk, exact box offset on slanted nodes | point, box | none | segment rotated | GPL v2 or later: usable |
| Quake 3, ioquake3, Quake3e | BSP walk, offset 2048 | point, box, capsule | facets | segment rotated | GPL v2 or later: usable |
| Enemy Territory | BSP walk with three culls (`MRE_OPTIMIZE`) | as Quake 3 | facets | as Quake 3 | GPL v3 and terms: not usable |
| DarkPlaces / Xonotic | bounding interval hierarchy, always on since 2020 | point, box, any convex brush (separating axes) | triangles | exact (box turned into an oriented brush) | GPL v2 or later, the hierarchy public domain: usable |
| Doom 3 | axial kd-tree built at load | any convex model, translations and rotations | polygons | exact | GPL v3 and terms: not usable |
| Source 1 | BSP brushes with bevels, a 4-wide tree per displacement | point, box | displacements | physics library | SDK licence: not usable |
| Source 2 | tree over triangle meshes and hulls | sphere, capsule, hull | meshes | exact | proprietary |
| Apex Legends | 4-wide tree, 64-byte nodes, 16-bit bounds | capsule | triangles | not published | proprietary |
| Unreal, Unity (PhysX), Godot (Jolt) | trees of boxes | box, sphere, capsule, hull | meshes | exact | Unreal's licence forbids the GPL; PhysX up to 5.10.0 and Jolt usable |

What matters for this step:

- DarkPlaces' hierarchy was "not yet consistently faster than q3bsp collisions" at first, then "faster than BSP" once its line clipping was fixed, then gained "nearly 50%" and "about 12%" on line traces (primary: its commit messages, 2010 and 2011). Its curves are triangles, so it does not reproduce Quake 3 (primary: its code).
- Respawn made "already optimized continuous collision detection code more than twice as fast" with a 4-wide tree, swept capsules and SIMD (primary: the GDC 2018 session page; community: a transcript, which adds node boxes widened by half the capsule's radius and slab tests ordered so that a ray in a box's face plane keeps the box). Activision's model collision got "1/5th the size, Twice as fast" with 8-bit bounds rounded outward (primary: GDC 2021 slides).
- ioquake3 added a box test before each brush in 2007 and had to widen it by `SURFACE_CLIP_EPSILON` after a bug report (primary: its commits 6423903 and da8f451): a cull must reach as far as the epsilon. Quake3e computes collision in double to match the original 1.32 binaries, whose x87 code kept more precision (primary: its commits); an SSE build cannot match the original game bit for bit without that, and the reference of "the same results" is today's build, not 1.01.
- No published comparison of a Quake-style BSP walk against a hierarchy for box sweeps with identical results was found.

### 3.2 Melee and the saber (detail and sources: [02-melee.md](collision-traces/02-melee.md))

- The published melee systems trace points of the weapon from their place at the last sample to their place now: ten points per blade at every tick in Chivalry: Medieval Warfare, several tracers on the server in Mordhau, nodes per server tick in Life is Feudal, which lost precision when its tick grew longer and fixed it by running the swing's animation several times within a tick (primary: the developers' blogs and patch notes). This engine already does it at 20 Hz with points every 8 units.
- A straight line between two samples of a turning blade cuts inside its arc by L·(1 − cos(θ/2)): 11.7 units for a 40-unit blade turning 90° between samples, 0.77 at 22.5° (analysis in [02-melee.md](collision-traces/02-melee.md)); the engine splits the turn, but follows the bolt positions of two instants 50 ms apart, not the animation between them.
- The physics engines' continuous collision follows straight motion only: Unity's and PhysX's sweeps "only" linear, Jolt warning that "fast rotating long objects" can rotate through a collision (primary: their documentation). A blade needs its own swept test.
- Ghost hits come from a view that differs from the server's: Mordhau's kick smoothing, Chivalry 2's first- and third-person tracers, ragdolls tested "as if they were standing upright" (primary: patch notes). This is the class of the orientation defect of section 7.1.
- Shooters test boxes or capsules on bones and rewind the animation state, not only the positions: Source stores the animation layers and rebuilds the bones (primary: Source SDK 2013), VALORANT keeps poses in a history and animates on the server every fourth frame (primary: Riot's blog); Overwatch rewinds only the heroes whose half-second movement volume the shot crosses (secondary: a transcript of the GDC 2017 talk). Doom 3 traced the exact render model and returned the joint (primary: its code), the nearest to Ghoul2's triangles.
- Halo Infinite compensates melee as shots and gets "double back smacks", both players hitting since each saw his own hit (primary: 343's article); a duel where both blades matter argues for deciding blade against blade on one server timeline.

### 3.3 Precision and identical results (detail and sources: [04-precision.md](collision-traces/04-precision.md))

- The narrow phase (the brush and patch tests) uses the whole segment, never the piece the walk passes down, so the walk only decides which brushes are tested and in what order; a hierarchy that culls conservatively and keeps the narrow phase gives the same nearest fraction, but not the same tie-break or "start in solid" (analysis, confirmed by the measures of section 5).
- A cull is exact without padding when it uses the narrow phase's own box comparison (`tw->bounds` against the brush's stored bounds, the same "reject if" form); a tighter test (the segment's slab against a box, an early end by the current fraction) needs padding: two ulps on the exit distance after Ize (primary: JCGT 2013), and boxes widened by the 0.125 epsilon and a margin.
- No fused multiply-add in the collision: GCC's C++ default contracts (`-ffp-contract=fast`), clang's too (`on`); the project builds with `-ffp-contract=off` and `/fp:precise` (primary: the compilers' manuals, `ProjectOptions.cmake`). Box2D and Jolt state the same rule for determinism (primary).
- Node bounds stored in fewer bits must be rounded outward (Bullet, Jolt, Ylitie et al., primary).

## 4. Libraries (detail, versions and sources: [03-libraries.md](collision-traces/03-libraries.md))

The licence must be compatible with the GPL version 2 only: MIT, BSD, zlib, Boost and public domain are; Apache 2.0 is not (primary: the FSF's list). Excluded by licence: Embree, PhysX from 5.11.0 (Apache 2.0 since that release, while the repository's root still shows BSD), CGAL's tree (GPL v3), parry and rapier.

| library | licence | what it gives | fit |
|---|---|---|---|
| madmann91/bvh v2 | MIT | binary tree from boxes, a top-down traversal with our own node test and leaf callback, refit; 3,200 lines, header-only C++20, no intrinsics | a hierarchy with our exact narrow phase; its fused helper outside our path |
| Box3D's dynamic tree | MIT | a swept box query with a leaf callback, insert and move for entities, SAH rebuild; built with contraction off | the only tree with a box cast already; v0.1.0 of June 2026, lifted out of the engine |
| DarkPlaces' hierarchy | public domain | the exact replacement this step considers, used on Quake 3 brushes and facets since 2010; 9 KB | a precedent to read, not a maintained library |
| tinybvh | MIT | the best builders and refit; rays only; fused on arm64, scalar on an SSE2 x86-64 | a builder at most |
| Jolt 5.7.0 | MIT | ray, box, capsule and hull casts; cross-platform determinism documented and tested (`CROSS_PLATFORM_DETERMINISTIC`) | a full replacement that changes the results (another narrow phase) |
| Bullet 3 | zlib | box casts on a quantized tree, refit of deforming meshes | no determinism guarantee, releases stopped in 2022 |

The search done for part 2's decisions (building four children per node, the binned SAH, the order of the children hit, eight children with AVX2, choosing AVX2 at run time, the players' processors, prefetching) is in [../progress/step-24-collision.md](../progress/step-24-collision.md) section 8.1.

The prototype of section 5 uses a hierarchy written here (about 300 lines for the build and the two traversals): the narrow phase must stay the engine's, the traversal is small, and the libraries' trees would bring code paths the project does not need (a library's traversal can replace it later if it measures faster). Skinning needs no library: the engine already skins Ghoul2 meshes on the processor; a hierarchy over the skinned triangles would replace the triangle loop.

## 5. The prototype: every collision call recorded and replayed (29 and 30 November 2026)

### 5.1 The method

A temporary patch in a scratch worktree of the commit of the day ([../tools/collision/README.md](../tools/collision/README.md)): the dedicated server records every call of `CM_BoxTrace`, `CM_TransformedBoxTrace`, `CM_PointContents`, `CM_TransformedPointContents` and `CM_TempBoxModel` with its arguments and its whole result; a console command replays the records on the same map, checks every result byte for byte, and times each call by the processor's counter, the variants alternated pass after pass in one process. Recorded: 90 s of game with 16 saber bots on `mp/ffa3`, `mp/ctf5`, `mp/ffa2` and `mp/siege_desert` (fast mode, seed 7), 1,647,094 to 2,161,320 calls per map. Replayed on the development machine, quiet, the virtual machines off.

The variants of the world's traces, the rest unchanged:

- **the engine's walk** (today's code);
- **the walk with leaf boxes**: the same walk, the same order, but each leaf's brushes and patches have their box and contents copied in the leaf's order, so that a brush the sweep's box misses is rejected without reading the brush; the brushes left are tested in the same order with the same marks;
- **a binary hierarchy** over the world's brushes and patches (binned surface area heuristic, leaves of 2 or 4), the segment's slab tested against each node's box widened by the swept box and 1 unit, nearest child first, a node skipped when its entry is beyond the current fraction; the engine's brush and patch tests unchanged;
- **a 4-wide hierarchy** collapsed from the binary one, the four children's boxes tested at once with SSE2 (the project's baseline), the same leaves.

### 5.2 Speed (collision time of one replay pass, 5 passes, the 90 s of game)

| map | engine | walk with leaf boxes | binary hierarchy | 4-wide hierarchy, SSE2 |
|---|---|---|---|---|
| `mp/ffa3` | 589.5 ms | 0.735 | 0.379 | 0.324 |
| `mp/ctf5` | 506.6 ms | 0.607 | 0.466 | 0.388 |
| `mp/ffa2` | 244.1 ms | 0.793 | 0.820 | 0.675 |
| `mp/siege_desert` | 419.6 ms | 0.691 | 0.605 | 0.499 |

Per call on `mp/ffa3`: a world point trace 659 ns on average (the median 180 ns, the 99th percentile 9.8 µs: the bots' long sight lines), 142 ns with the 4-wide hierarchy; a world box trace 433 ns, 130 ns. The point contents (288,000 to 347,000 calls per map) through the binary hierarchy: 0.43 to 0.68 of the engine's time, the same results in every call (an OR does not depend on the order). The temporary boxes of the entities (50 ns each, 105,000 to 230,000 traces per map) and the doors (37 to 260 ns) were not changed.

What the engine's walk does per world trace: 15.8 to 24.8 nodes, 1.3 to 3.5 leaves, 16.7 to 54.5 brushes tested, of which 1.0 to 3.3 pass their box test, 0 to 5.3 patches. Subtree bounds added to the walk (a subtree skipped when the sweep cannot reach its brushes) gained nothing: the walk does not visit too many nodes, it tests too many brushes in each leaf. A working de-duplication of the brushes (an `int` stamp, section 7.7) changed the walk with leaf boxes by −5 % to +5 %: duplicates are rare once the box filter runs.

The binary hierarchy's leaves of 2 were slightly faster than 4 (0.384 against 0.392 on `mp/ffa3`), 8 slower; a margin of 0.25 instead of 1 changed nothing measurable.

### 5.3 Results: what differs and why

| map | world traces | the walk with leaf boxes differs | the hierarchy differs | ties at the nearest fraction | of which another plane, surface or contents | a nearer hit the engine misses | "start in solid" differs | a hit the hierarchy's culling loses |
|---|---|---|---|---|---|---|---|---|
| `mp/ffa3` | 1,102,246 | 0 | 3,716 (0.34 %) | 49,911 | 9,986 (0.91 %) | 3 | 3 | 0 |
| `mp/ctf5` | 1,124,460 | 0 | 8,673 (0.77 %) | 39,744 | 12,638 (1.12 %) | 95 | 14 | 0 |
| `mp/ffa2` | 1,082,233 | 0 | 11,142 (1.03 %) | 87,468 | 20,767 (1.92 %) | 0 | 35 | 0 |
| `mp/siege_desert` | 1,232,617 | 0 | 53 (0.004 %) | 38,891 | 75 (0.006 %) | 0 | 2 | 0 |

(The hierarchy's differences are the 4-wide one's; "ties" counts the traces where two or more primitives give the same nearest fraction, each tested alone.)

- **Ties.** Examples from `mp/ffa3`: a player's ground trace (0.25 units down, fraction 0) over two floor brushes, material 3 and material 11 (the engine keeps 11); a shot hitting a wall at x = 768 where a brush with `SURF_NOIMPACT | SURF_NOMARKS` (0x00300000) and the wall's brush share the plane (the engine keeps the first: no impact effect, no mark). The engine keeps the primitive with the highest number in 60 to 86 % of the differing ties, the lowest in the rest: the order comes from the leaves, not from a rule.
- **Nearer hits the engine misses**: 3 on `mp/ffa3`, at distances 6×10⁻⁸ to 6×10⁻⁵ of the trace from the engine's (the walk's early end at the far side of a node, rounding); 95 point traces on `mp/ctf5` through a curved patch the walk visits after a brush hit: the patch's point test skips a facet whose crossing without the epsilon lies beyond the current fraction, although its pulled-back fraction is nearer (section 2.1).
- **"Start in solid"**: the engine stops at the first hit at fraction 0; a brush holding the start visited later does not set the flag.
- **The culling**: no trace of the 4.5 million lost a hit (the hierarchy's widened boxes against the engine's result and against every primitive tested alone).
- **A first version's error**, kept as a warning: the map's file holds a leaf for each brush model (doors, an elevator) outside the world's tree; a hierarchy built from every leaf of the file collides with the doors at their spawn place (2,279 false nearer hits on `mp/ffa3`). Only the leaves reached from the world's root belong to the world.

### 5.4 In game: the scenarios and the server's tick

The 302 scripted scenarios ([../tools/gamestats/GOLDEN.md](../tools/gamestats/GOLDEN.md)), 2 min 38 s each run: the walk with leaf boxes `golden: SAME`; the binary hierarchy one line of 4,530 different (`saber_staff_cartwheel`, the attacker's distance moved 12,095 against 12,094 units over 48 repetitions); the 4-wide hierarchy `golden: SAME` (its order of ties happens to match the engine's in the scenarios' cases, not in every trace: section 5.3).

The server's tick, 16 saber bots, 2 min of game in fast mode, seed 5, three servers per variant in one batch (the method of plan step 14 part 7):

| map | engine | walk with leaf boxes | 4-wide hierarchy |
|---|---|---|---|
| `mp/ffa3` | 176.4, 185.6, 177.2 µs (179.7) | 157.9, 163.1, 152.9 (158.0, −12.1 %) | 120.8, 123.0, 122.0 (121.9, −32.2 %) |
| `mp/ctf5` | 159.7, 165.0, 157.2 (160.6) | 137.3, 141.0, 139.4 (139.2, −13.3 %) | 115.5, 120.1, 122.6 (119.4, −25.7 %) |

The walk with leaf boxes replays the same game as the engine (the same `gamestats` line on every server); the hierarchy's games diverge after a while, as its differences of 5.3 allow (one of the six servers kept the same game). A first batch on `mp/ffa3`, with the walk without the int stamps of section 5.2: the walk with leaf boxes −7.9 %, the binary hierarchy −23.8 %.

### 5.5 Ghoul2: the cost and the orientation of the target

Measured in the same worktree, 16 saber bots on `mp/ffa3`, 2 min of game:

- 20,493 Ghoul2 tests from the saber, 9.7 µs each: the skeleton 0.5 µs, the skinning 4.7 µs, the triangles 4.4 µs; 16.5 µs per tick, 10.6 % of the 155 µs tick. In a second run of the same game, 14,944 of the 20,493 tests (73 %) were on a model already tested in the same frame (up to 20 points per blade per instant), each building the skeleton and skinning the model again: a cache of the skinned model per frame, valid while its pose does not change, would save up to that share of the skeleton and the skinning (5.2 to 5.8 µs of a test of 9.7 to 10.5 µs).
- The saber's test run a second time with the target turned to its legs' yaw (as the cgame draws it and as the server places the bolts): of 20,000 tests, both hit 4,696, only the view's turn hit 456, only the legs' turn 406, neither 14,442: 862 of 5,558 hits (15.5 %) change. The legs differed from the view by less than 1° in 61.5 % of the tests, 1° to 15° in 13.1 %, 15° to 45° in 8.6 %, more than 45° in 16.7 %. When both hit, the hit points were 1.4 units apart on average. In the scenarios, where the bots stand, 3.2 % of the hits changed.
- The 302 scenarios with the saber's test turned to the legs (the shots' hook unchanged): 4 scenarios differ, 24 lines of 4,530. `saber_fast_attack` (both bots attack): 84 wounds become 96, the 12 more on the attacker's right leg (the line counts the hits by the role of the one hit: `right_leg 12` added to the attacker's), 1,452 damage become 1,488; `duel_saber_fast_attack` likewise; the reborn NPC 10 wounds become 12 and 54 blocks 56; the wampa 126 wounds 128.

### 5.6 Other checks

- The facets' border planes: at most 20, 23, 11 and 18 on the four maps, for an array of 26 (section 7.5): no overflow on them.
- The zero-length box tests of the bots' games (178 to 1,136 per map) never overlapped a patch: the defect of section 7.6 exists in the code, the bots do not meet it.

## 6. What the measures say

- The walk with leaf boxes is a gain without any change of result: 21 to 39 % of the collision time, 8 to 13 % of the tick, proven identical on every record, every scenario and two games replayed. It keeps the BSP walk and its quirks (the order, the offset of 2048), and its gain stops there.
- A hierarchy gains two to three times more (26 to 32 % of the tick with the 4-wide one) but changes the result of a trace in 0.004 to 1 % of the cases, almost all by the order of ties. The order today is an accident of the map's leaves: the surface a player stands on, or a shot hits, on a seam between two brushes is whichever the BSP lists first. A hierarchy can keep the engine's order only by running the walk again for those traces (a tie at the nearest fraction, a hit at fraction 0, a patch near a brush: about 1 to 2 % of the traces), or define the order by a rule (for example: among the primitives hit at the same fraction, the one whose face holds the point of contact under the centre of the swept box, then the lowest number), which fixes the footsteps' material on seams knowingly and changes the scenarios little.
- The saber's Ghoul2 test is the second cost (10.6 % of a tick) and has the largest precision defect (section 7.1); a cache of the skinned model per frame and a hierarchy over its triangles address the cost, the orientation is a one-line decision with a measurable effect.

## 7. Defects found, checked in the code at the commit of the day

Each with what a player sees; none fixed yet (the original code is kept until decided).

### 7.1 The saber and the shots test a player's model turned to his view, not to his legs

- Where: `G_G2TraceCollide` (`src/codemp/game/w_saber.cpp`) turns the target to `ps.viewangles[YAW]`; the Ghoul2 hook of `SV_ClipMoveToEntities` (`src/codemp/server/sv_world.cpp`) to `s.apos.trBase` (the view angles of a client); the cgame's crosshair test to `lerpAngles[YAW]`. The cgame draws the model on the legs' axis (`CG_G2PlayerAngles(cent, legs.axis, rootAngles)`, `cg_players.cpp`), the server places the sabers with the same legs angles (`properAngles` after `G_G2PlayerAngles`), and the legs follow the movement up to 60° from the view (`BG_G2PlayerAngles`, `bg_pmove.cpp`, with `BONE_BASED_LEG_ANGLES` off). The single player turns the model to `client->legsYaw` for its Ghoul2 test (`src/code/server/sv_world.cpp`).
- Before: a player running diagonally or turning has his hit mesh turned by the difference between his view and his legs; a blade that visibly cuts his arm or leg can miss, one passing beside him can hit. Measured: 15.5 % of the saber's hits change in a game of bots (section 5.5). The same for the disruptor's and the missiles' Ghoul2 tests.
- After: the mesh tested is the one drawn (the legs' yaw); the scenarios' hit locations will change.

### 7.2 Player 0's Ghoul2 test runs when his box is missed

- Where: `SV_ClipMoveToEntities` tests Ghoul2 when `trace.entityNum == touch->s.number`; `CM_TransformedBoxTrace` returns `entityNum` 0 when it misses, so for player 0 the test runs whenever his box overlaps the move's box.
- Before: for player 0 only, a shot passing just beside his box runs a full Ghoul2 test (a cost), and if his mesh reaches outside the box (an arm, the saber's hand) the shot's end point and normal are moved onto his model while the trace still says it hit nothing else, or something else: the impact effect drawn on him, without damage. No other player slot has this.
- After: the test runs only for an entity whose box was hit. Not reproduced in game yet.

### 7.3 The snapshot's cluster test inverted for entities over more than 16 clusters

- Where: `SV_AddEntitiesVisibleFromPoint` (`src/codemp/server/sv_snapshot.cpp`): for an entity touching more than 16 clusters, the overflow loop ends with `if (l == svEnt->lastCluster) continue;`: an entity seen only through its last cluster is not sent, one seen through none is sent; `if (svEnt->lastCluster)` also takes cluster 0 as no overflow.
- Before: a very large entity (a long mover or platform over many clusters) can vanish from a client's view when only its last cluster is visible, and be sent when not visible at all. Which entities of the base maps reach 16 clusters: not measured.
- After: sent exactly when one of its clusters is visible.

### 7.4 The visible set read before its buffer for a point in solid

- Where: `SV_inPVS` (`src/codemp/server/sv_game.cpp`) reads `mask[cluster >> 3]` with `cluster = -1` when the second point is in solid (one byte before the visibility rows); when the first point is in solid, `CM_ClusterPVS(-1)` returns cluster 0's row.
- Before: a test from or to a point inside a wall (an NPC's or a bot's eye pushed into a brush) answers from a byte outside the table or from another place's row.
- After: a point in solid sees nothing (or is decided by the caller).

### 7.5 A facet's border planes written past their array

- Where: `CM_AddFacetBevels` (`cm_patch.cpp`, both trees) prints "too many bevels" when `numBorders > 26` but writes `borderPlanes[numBorders]` anyway, and adds the opposite plane without a check; the array holds 26. ioquake3 fixed it in 2015 (primary: commit ee2541e).
- Before: a map whose facet needs 26 border planes or more overwrites the facet's next arrays at load. None of the four maps measured needs more than 23 (section 5.6); a crafted map could.
- After: the plane refused with a warning, as ioquake3 does.

### 7.6 A box inside a curved patch is never "start in solid" in the multiplayer

- Where: a world test with the start equal to the end goes through the sweep (section 2.1), whose patch test needs a plane crossed; `CM_PositionTestInPatchCollide` is reached only for brush models. The single player runs the real position test.
- Before: a test such as "can I stand up here" (`PM_CheckDuck`, a box traced from a point to itself) under a curved ceiling does not see the curve: a player can stand up into it, then move through it. Not met by the bots (section 5.6); not reproduced by hand.
- After: the position test sees the patches, as in the single player.

### 7.7 The brush stamps stop working after 65,535 traces

- Where: `cbrush_t::checkcount` is an `unsigned short`, the map's counter an `int` (`cm_local.h`): once the counter passes 65,535 (about 6 s of a 100 Hz server with 100 traces a tick) a brush listed in several leaves is tested again in each. The results do not change (a second test is a no-op), only time is lost.

### 7.8 Smaller ones

- `cm_playerCurveClip 0` makes the multiplayer's point traces (shots, sight lines) pass through curves, the opposite of its name; the single player's condition never takes effect. Default 1: no effect today.
- The brush's box test in `CM_TraceThroughBrush` has no epsilon: a trace can end less than 0.125 units from a brush whose box it does not overlap, which Quake 3 never allows (ioquake3 padded the same test in 2007). Visible effect: none known.
- The radius Ghoul2 test (the saber's) divides by the ray's angle to the triangle without a guard (the single player has one) and takes a triangle as hit when its vertices straddle a prism around the ray; its records stop at 16 in the order of the model's surfaces ("happens OFTEN", says the code), before the sort by distance, so the nearest hit can be dropped.
- A patch hit by a point trace leaves the trace's plane `type` and `signbits` from an earlier hit (only the normal and distance are written); no multiplayer code reads them.
- The near-side split of `CM_TraceThroughTree` adds the epsilon where it shortens the near piece (`t1 - offset + SURFACE_CLIP_EPSILON` for `t1 < t2`); q2pro-ng changed the same line in "Fix typo." (primary: its commit of 17 September 2026). Its effect is among the 3 rounding-level misses of `mp/ffa3` at most.

## 8. The options

Decided on 30 November 2026: 1 (b), 2 (the rule), 3 (written here, optimized in depth), 4 (one code), 5 (the legs), 6 (the cache and a hierarchy over the triangles, the radius test exact), 7 (every defect fixed); the loader's checks of the map's file added; 6, the saber's path traced from the animation at every tick ([../PLAN.md](../PLAN.md) step 24).

1. **The world's structure.** (a) The engine's walk with leaf boxes (identical, 8 to 13 % of the tick); (b) a 4-wide hierarchy over the brushes and patches, the engine's narrow phase kept, and the order of ties either reproduced by running the walk again for the ambiguous traces or defined by a rule (26 to 32 % of the tick); (c) a full library (Jolt): another narrow phase, other results everywhere, not the step's goal (kept as plan step 32, hypothetical).
2. **The order of ties and "start in solid"**: kept as today, or a rule (the face holding the contact point, then the lowest number; "start in solid" set by every primitive holding the start).
3. **The hierarchy's code**: written here (as the prototype), or a library's tree (madmann91/bvh, Box3D's).
4. **The single player's collision**: the same code for the trees (GUIDELINES.md section 6), which brings the single player's behaviours that differ (the position test, the patch test's condition, the brush test's division) to one.
5. **Ghoul2**: the orientation (7.1); a cache of the skinned model per entity and frame; a hierarchy over the skinned triangles; the radius test made exact; the 16 records.
6. **The saber's sampling**: the 20 Hz instants as today, every tick of 100 Hz, or the animation sampled between instants as Life is Feudal does.
7. **The defects 7.2 to 7.8**, each fixed or kept.

## 9. What was not read or verified

- The Titanfall talk's slides (only the session page and a community transcript), Unreal's mesh internals, later id Tech, Chivalry 2's and the FromSoftware games' methods (not published).
- The prototype ran on four maps with bots, not human players; the scenarios cover the game's systems, not every map. The timings are clang on Windows; GCC on the VPS (the server's target) and MSVC are to measure before any decision on speed.
- The defects 7.2, 7.3, 7.4 and 7.6 are checked in the code, not reproduced in game; 7.1 is measured by the server's own two tests, not by comparing with what a client draws.
- The single player's collision was read, not measured.
- How often the Ghoul2 records reach 16 for the saber: not counted.

## 10. Sources

Each background report lists all its sources with labels; those this page relies on:

1. id Software, Quake III Arena: `code/qcommon/cm_trace.c`, `cm_patch.c`, `q3map/map.c` (primary). https://github.com/id-Software/Quake-III-Arena
2. id Software, Quake 2: `qcommon/cmodel.c` (primary). https://github.com/id-Software/Quake-2
3. q2pro-ng: `src/common/cmodel.c`, commit "Fix typo." of 17 September 2026 (primary). https://github.com/skullernet/q2pro-ng
4. ioquake3: commits 6423903 and da8f451 (2007), ee2541e (2015) (primary). https://github.com/ioquake/ioq3
5. Quake3e: the collision precision commits of 2017 and 2026 (primary). https://github.com/ec-/Quake3e
6. Enemy Territory GPL source, `cm_trace.c` and `MRE_OPTIMIZE` (primary). https://github.com/id-Software/Enemy-Territory
7. DarkPlaces: `bih.c`, `model_brush.c`, `collision.c` and their commit messages (primary). https://github.com/DarkPlacesEngine/darkplaces
8. Doom 3 GPL source, `neo/cm/` (primary). https://github.com/id-Software/DOOM-3
9. Valve, Source SDK 2013: `dispcoll_common.cpp`, lag compensation (primary). https://github.com/ValveSoftware/source-sdk-2013
10. D. Gregorius, "Robust Contact Creation for Physics Simulations", GDC 2015 (primary). https://media.steampowered.com/apps/valve/2015/DirkGregorius_Contacts.pdf
11. E. Hammon, "Extreme SIMD: Optimized Collision Detection in 'Titanfall'", GDC 2018, session page (primary). https://www.gdcvault.com/play/1025126/Extreme-SIMD-Optimized-Collision-Detection
12. bsp_tool, `docs/titanfall_research.md` and the Apex Legends lumps (community). https://github.com/snake-biscuits/bsp_tool
13. A. Shurney, "Model Collision: Balancing Speed and Size in Black Ops Cold War", GDC 2021 (primary). https://media.gdcvault.com/GDC+2021/ModelCollision.1.pdf
14. NVIDIA PhysX 5.4.1 documentation, Geometry and Scene Queries; `physx/CHANGELOG.md` v5.11.0 (primary). https://nvidia-omniverse.github.io/PhysX/physx/5.4.1/docs/Geometry.html , https://github.com/NVIDIA-Omniverse/PhysX
15. Jolt Physics: `Docs/Architecture.md` (determinism, continuous collision), `MeshShape` (primary). https://github.com/jrouwe/JoltPhysics
16. madmann91/bvh (primary). https://github.com/madmann91/bvh
17. Box3D, `src/dynamic_tree.c`, `docs/collision.md` (primary). https://github.com/erincatto/box3d
18. tinybvh (primary). https://github.com/jbikker/tinybvh
19. Free Software Foundation, "Various Licenses and Comments about Them" (primary). https://www.gnu.org/licenses/license-list.html
20. T. Ize, "Robust BVH Ray Traversal", JCGT 2(2), 2013 (primary). https://jcgt.org/published/0002/02/02/
21. S. Woop, C. Benthin, I. Wald, "Watertight Ray/Triangle Intersection", JCGT 2(1), 2013 (primary). https://jcgt.org/published/0002/01/05/
22. E. Catto, "Continuous Collision", GDC 2013, and "Determinism", 2024 (primary). https://box2d.org/files/ErinCatto_ContinuousCollision_GDC2013.pdf , https://box2d.org/posts/2024/08/determinism/
23. GCC manual, Optimize Options; Clang Users Manual; Microsoft, "/fp" (primary). https://gcc.gnu.org/onlinedocs/gcc/Optimize-Options.html , https://clang.llvm.org/docs/UsersManual.html , https://learn.microsoft.com/en-us/cpp/build/reference/fp-specify-floating-point-behavior
24. Torn Banner, Chivalry: Medieval Warfare developer blog of 17 April 2011 (primary, read through the search engine's copy). Details in [02-melee.md](collision-traces/02-melee.md).
25. Triternion, Mordhau patch notes (primary). Details in [02-melee.md](collision-traces/02-melee.md).
26. Bitbox, Life is Feudal: MMO, Dev News #88, 26 January 2018 (primary). Details in [02-melee.md](collision-traces/02-melee.md).
27. Riot Games, VALORANT's netcode and server performance articles (primary). Details in [02-melee.md](collision-traces/02-melee.md).
28. 343 Industries, Halo Infinite networking article (primary). Details in [02-melee.md](collision-traces/02-melee.md).
29. Unity and PhysX continuous collision documentation (primary). Details in [02-melee.md](collision-traces/02-melee.md).
30. This project's code at the commit of 29 November 2026 (primary): `src/codemp/qcommon/cm_*.cpp`, `src/codemp/server/sv_world.cpp`, `sv_game.cpp`, `sv_snapshot.cpp`, `src/codemp/game/w_saber.cpp`, `bg_pmove.cpp`, `src/codemp/cgame/cg_players.cpp`, `src/codemp/rd-dedicated/G2_API.cpp`, `G2_misc.cpp`, `src/code/server/sv_world.cpp`.
