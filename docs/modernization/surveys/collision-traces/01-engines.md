# World collision in Quake-family and modern engines: a cited survey

Date of the survey: 2026-11-29/30. Scope: how the world is traced (structure, swept shapes, curved surfaces, rotated movers, precision, performance, licence), with the aim of replacing Quake 3's BSP walk (`CM_TraceThroughTree`) by a faster structure while keeping identical results.

How to read this report:

- Every factual statement carries a source number `[n]`; the list is at the end. Labels: **P** = primary (the project's own code, docs, official talk slides, the authors' papers), **S** = secondary, **C** = community (wikis, reverse-engineering notes, issue discussions, transcripts).
- Code was read from the repositories themselves (raw files or a blob-less git clone; commit hashes are given in the source list). Commit messages are quoted from `git show`.
- Paragraphs marked **Analysis** are my reading of the code, not a claim taken from a source.
- "Not verified" means I looked and found no fetchable source.

---

## 0. The baseline: Quake 3 / ModernJK, and three facts found in the code

The context given (BSP walk, brushes with compiler bevels, patch facets, AABB/capsule sweeps, `SURFACE_CLIP_EPSILON` 0.125, rotated movers with an unrotated box) matches id's Quake III code [7]. Three details of that code matter for any replacement:

1. **Box traces barely prune on slanted BSP nodes.** In `CM_TraceThroughTree`, for a non-axial node plane and a non-point trace, the box offset is a constant: `// this is silly` / `offset = 2048;` (the exact projected radius is in a dead `#if 0 // bk010201 - DEAD` block with the comment "an axial brush right behind a slanted bsp plane will poke through when expanded, so adjust by sqrt(3)") [7]. A trace therefore only goes to one side of a slanted node when both ends are more than 2049 units from the plane (`t1 >= offset + 1 && t2 >= offset + 1`) [7]. The same lines are in ModernJK, `src/codemp/qcommon/cm_trace.cpp` lines 1077–1090; `tw.maxOffset` is still computed at line 1237 but only used inside the dead block [45]. Quake 2 used the exact projected radius `fabs(ex*nx)+fabs(ey*ny)+fabs(ez*nz)` there [3]; Wolfenstein: ET shipped with `offset = tw->maxOffset` (sum of the half extents) under `MRE_OPTIMIZE` [10] (section 4).
2. **The near-side split fraction has an epsilon sign that one maintainer calls a typo.** For `t1 < t2`, Quake 2 and Quake 3 compute `frac = (t1 - offset + EPSILON) * idist` [3][7]. q2pro-ng changed it to `- DIST_EPSILON` in a commit titled "Fix typo." (2026-09-17) [5]. ModernJK has the Quake 3 form at line 1109 [45]. **Analysis:** with `idist = 1/(t1-t2) < 0`, `+EPS` makes the near-side segment shorter by `EPS/|t1-t2|` instead of longer, so the walk can end the near child's segment slightly before the box leaves that half-space. Brushes are tested whole, so this only matters when a brush is referenced only by leaves reached through that shortened segment; how often this happens on real maps is not verified.
3. **Some result fields depend on visiting order.** `CM_TraceThroughLeaf` returns as soon as `tw->trace.fraction` becomes 0, and `CM_TraceThroughTree` stops when `tw->trace.fraction <= p1f` [7]; a brush replaces the result only if `enterFrac < tw->trace.fraction` (strict) and an all-solid brush writes `fraction = 0` and its `contents` [7]. **Analysis:** on exact ties the first brush visited keeps `plane`/`surfaceFlags`/`contents`, and after a fraction-0 hit later brushes are not tested, so `startsolid`/`allsolid` can depend on order. A new structure that visits brushes in another order can change these fields even when `fraction` is the same.

---

## 1. Quake 1 (and GoldSrc maps as seen by DarkPlaces)

**Structure.** Precomputed clipping hulls: the BSP file stores `MAX_MAP_HULLS` (4) head nodes per model [1]; the engine loads hull 1 as `-16,-16,-24 .. 16,16,32` and hull 2 as `-32,-32,-24 .. 32,32,64` [1]. A trace is a point walk of one hull's clip-node tree (`SV_RecursiveHullCheck`) [1].

**Swept shapes.** For brush models the hull is chosen from the box size: `size[0] < 3` → hull 0 (point), `<= 32` → hull 1, else hull 2; the start/end are offset by `hull->clip_mins - mins` [1]. Other entities get a temporary box hull from the Minkowski difference of the two boxes (`SV_HullForBox`) [1]. DarkPlaces documents that for Half-Life BSP the second hull is the crouching player (32×32×36) [13].

**How the hulls are made.** The compiler expands every brush per hull: `ExpandBrush` moves each plane by the hull corner, then "add any axis planes not contained in the brush to bevel off corners", and `AddHullEdge` "Creates all of the hull planes around the given edge" [2]. The bevelled hull is exact for that one box size; any other size is rounded to a hull.

**Precision.** `DIST_EPSILON (0.03125)`; "put the crosspoint DIST_EPSILON pixels on the near side"; after a hit, if the midpoint is still in solid, the fraction is backed off by 0.1 steps ("shouldn't really happen, but does occasionally") [1].

**Rotated movers.** Only under `#ifdef QUAKE2` does `SV_ClipMoveToEntity` rotate the start and end into the model's frame [1] (the box itself is not rotated).

**Licence.** GPL v2 or later [1]; the compiler tools GPL v2 [2].

---

## 2. Quake 2, Yamagi Quake II, q2pro-ng, Quake 2 re-release

**Structure.** BSP tree whose leaves list brushes; the trace walks the tree (`CM_RecursiveHullCheck`) and clips against each leaf's brushes with a `checkcount` to skip repeats [3]. The brushes carry compiler bevels, as in Quake 3.

**Swept shapes.** Point (`trace_ispoint`, "optimized case") or AABB; for an AABB each plane is pushed out by the box corner chosen from the normal's signs ("FIXME: use signbits into 8 way lookup") [3]. Entities are a box brush (`CM_HeadnodeForBox`) [3].

**Brush test.** `CM_ClipBoxToBrush`: classic enter/leave fractions with `DIST_EPSILON (0.03125)` pushback; early out `if (d1 > 0 && d2 >= d1) return;` [3]. Slanted nodes use the exact projected box radius (section 0) [3].

**Rotated movers.** `CM_TransformedBoxTrace` rotates start/end into the model frame, traces the unrotated box, rotates the hit normal back ("FIXME: figure out how to do this with existing angles") [3].

**Fixes in descendants.**
- q2pro-ng (published under the same GitHub account, `skullernet`, as Q2PRO; the `skullernet/q2pro` URL answered 404 on 2026-11-30, so q2pro-ng was read instead) [5]:
  - "Fix negative enterfrac brush clipping bug." (2025-05-02): clamps `f` to 0 (enter) and 1 (leave) *before* comparing with the running enter/leave fractions, instead of clamping `enterfrac` after the loop [5]. Quake 3 already clamps per plane this way [7].
  - "Remove ill-defined 'map_allsolid_bug' cvar. It could cause prediction misses if desynced between client/server." (2024-11-22) [5]; then "Always extended." (2025-05-04) makes the re-release behaviour permanent: an all-solid trace now sets `fraction = 0` and `contents` ("original Q2 didn't set these") [5].
  - "Make bbox symmetric for transformed trace. A fix from Q3A. Needs adjustment to pusher code (not in Q3A). Revert this if it causes more problems than it solves." (2026-06-04) [5].
  - "Fix typo." (2026-09-17): the near-side epsilon sign of section 0 [5].
  - "Fix CM_PointContents() to check brushes." (2026-06-13): point contents from the brushes of the leaf rather than the leaf's contents [5].
- Yamagi Quake II: "Fix less planes reserved for hull box testing than used down below. This is an original bug, already present in Vanilla Quake 2." (2024-12-20): `map_planes[MAX_MAP_PLANES+6]` → `+12` [4].
- Quake 2 re-release (game DLL source only): "When a trace impacts multiple planes at the destination, the collision system will now report both of them" (`plane2`/`surface2`), used to solve "some epsilon issues with the player movement system" [6]. The engine side of the re-release is not in that repository [6].

**Licence.** GPL v2 or later (id, Yamagi, q2pro-ng headers follow id's) [3][5]; re-release DLL: GPL-2.0 per its README [6].

---

## 3. Quake 3, ioquake3, Quake3e

**Structure.** BSP tree; each leaf lists brushes and patch surfaces; `checkcount` dedup; `CM_TraceThroughTree` → `CM_TraceThroughLeaf` → `CM_TraceThroughBrush` / `CM_TraceThroughPatch` [7].

**Swept shapes.** Point, AABB, capsule [7]. The box is made symmetric first ("adjust so that mins and maxs are always symetric, which avoids some complications with plane expanding of rotated bmodels") and planes are pushed by `tw->offsets[plane->signbits]` [7]. The capsule (`sphere.use`) pushes each plane by the radius and picks the capsule end-sphere closest to the plane [7]. Special capsule-vs-capsule and box-vs-capsule paths exist for entity models (`CAPSULE_MODEL_HANDLE`), with `RADIUS_EPSILON 1.0f` [7]. **Analysis:** pushing brush planes by the radius treats the brush's edges and corners as sharp; the exact Minkowski sum would round them, so capsule-vs-brush is slightly conservative at edges.

**Brushes.** Compiler bevels from `AddBrushBevels` in q3map: the six axial planes, then edge bevels for non-axial edges ("this code tends to cause some problems..."): edges shorter than 0.5 are skipped, the edge direction is snapped, and a bevel is kept only if every brush point is behind it within 0.1 [7]. The trace code relies on them: "the first six planes are the axial planes" [7]. Early out per brush: `if (d1 > 0 && ( d2 >= SURFACE_CLIP_EPSILON || d2 >= d1 ))` [7].

**Curved patches.** At load, patches become a grid subdivided until "never more than this units away from curve" with `SUBDIVIDE_DISTANCE 16` [7]; each facet has a surface plane and up to `4+6+16` border planes ("3 or four + 6 axial bevels + 4 or 3 * 4 edge bevels") plus the opposite plane, found with `NORMAL_EPSILON 0.0001`, `DIST_EPSILON 0.02`, `PLANE_TRI_EPSILON 0.1`, `POINT_EPSILON 0.1` [7]. The file warns: "this may misbehave with meshes that have rows or columns that only degenerate a few triangles" [7]. For boxes, border planes are pushed by `fabs(offset)` ("this works even though the plane might be flipped because the bbox is centered"); facets are one-sided ("never clip against the back side") [7].

**Rotated movers.** `CM_TransformedBoxTrace` rotates the segment: "NOTE: This is still incorrect for bounding boxes because the actual bounding box that is swept through the model is not rotated. We cannot rotate the bounding box or the bmodel because that would make all the brush bevels invalid. However this is correct for capsules since a capsule itself is rotated too." [7].

**Precision constants.** `SURFACE_CLIP_EPSILON (0.125)` [7].

**ioquake3 history of `cm_trace.c` / `cm_patch.c`: the behaviour-relevant commits since the 2005 release (warning, typo and style commits left out)** [8]:

| Date | Commit | Change |
|---|---|---|
| 2006-01-27 | ab29f294 | Memory leak in `CM_ValidateFacet` |
| 2007-07-27 | 64239037 | "Early out AABB collision optimisation from Robert Beckebans (Xreal)": `BoundsIntersect` before each brush and patch |
| 2007-10-06 | da8f4512 | "Bug fix to collision optimisation (arQon)": the early-out boxes are widened by `SURFACE_CLIP_EPSILON` (`CM_BoundsIntersect`) |
| 2014-05-25 | 9d742275, 077ab4cb | Out-of-bounds access in `CM_GridPlane`/`CM_EdgePlaneNum`; making it an error "broke JA's mp/ctf4 map", so it became a warning with `-1` checks |
| 2015-07-12 | ee2541ef | Range checks for `numBorders` in `CM_AddFacetBevels` (Coverity) |
| 2015-09-17 | 5e09f20c | `facets[MAX_FACETS]` instead of `MAX_PATCH_PLANES` |
| 2025-10-27 | 7d6350bf | `MAX_PATCH_PLANES` 2048 → 4096: "Some custom maps ... snuck under the limit with original Q3 due to the vagaries of floating point error/modern compilers/fastmath etc." |

**Quake3e precision work** [9]:
- "Fixed precision in collision detection module" (2017-11-22): "fixes long-standing 'ramp jumps' bugs that is happening on all 64-bit builds comparing to original 1.32b release due to lower (and more explicit) precision of SIMD arithmetic"; the explanation: 32-bit x87 builds kept intermediates in 80-bit registers.
- "Fixed precision in patch collide generation functions to avoid 'MAX_PATCH_PLANES' errors" (2018-02-02).
- "CM: fix root of MAX_PATCH_PLANES error ... x86: enforce x87 double precision by default for all platforms to unify behavior/IEEE-754 compliance" (2026-08-23); `USE_FIXED_PRECISION` with `DotProductDP` etc. computes dot products in `double` ("x87 code in fast-math mode often completely ignores size specifiers for local variables and calculates intermediates in double/extended precision").
- "CM: fixed precision for curve mesh collisions — this fixes x86 32-64 bit mispredictions on round corners on red base of q3wc1" (2026-08-24).
- "CM: fixed another tiny precision loss/misprediction on q3dm12" (2026-08-25): `endpos = start + fraction * (double)(end - start)` ("fix ledge at {463, -1067, -39} on q3dm12").

**Licence.** GPL v2 or later for id's code [7], ioq3 [8] and Quake3e (header "either version 2 of the License, or (at your option) any later version") [9].

---

## 4. Wolfenstein: Enemy Territory and ET: Legacy

**Structure and shapes.** Quake 3's BSP walk with brushes, patches, box and capsule [10][11].

**MRE_OPTIMIZE (in the 2010 GPL release, enabled).** `cm_local.h`: "// enable to make the collision detection a bunch faster" / `#define MRE_OPTIMIZE` [10]. It changes three things [10]:
1. Slanted nodes use `offset = tw->maxOffset`, with `maxOffset = size[1][0] + size[1][1] + size[1][2]`, instead of 2048.
2. `CM_CalcTraceBounds` recomputes the trace bounds from the current fraction after each hit (expanded by 1.0), so later brushes are culled against the shortened sweep.
3. `CM_TraceThroughBounds`: besides the AABB test, two planes containing the trace direction (`MakeNormalVectors`) reject brushes whose box is farther from either plane than `traceDist` (+1.0), behind a `cm_optimize` cvar.

**Analysis:** (1) is conservative because the projected radius `Σ|e_i n_i|` is at most `Σ e_i` for a unit normal; (2) and (3) only cull. For boxes, `traceDist` is computed as `|dot(n, offset_i) - plane.dist|` with `plane.dist = dot(n, start)` [10]; since the offsets come in ± pairs, this is `max|dot(n, offset)| + |dot(n, start)|`, larger than needed (less culling), not wrong. Whether the shipped ET results are bit-identical to Quake 3's 2048 path is not verified.

**Patch bevel quirk kept for compatibility.** Vanilla ET changed `CM_AddFacetBevels` to skip axial bevels using a `0.9999` component test; ET:Legacy removed it ("Remove ET patch bevel axial plane optimization, fixes #516", 2014-02-25) [11], then put it back behind `cm_optimizePatchPlanes` "For etjump backward compatibility" (2021-02-05), noted in code as "Vanilla ET behavior, able to walk inside patch bevels on certain angles" [11]. The issue reports players walking into cylinders on Goldrush and Q3 maps with the ET code but not with ioq3's [12]. The cvar is `CVAR_SYSTEMINFO` so the client follows the server [11].

**Precision.** ET:Legacy first widened the patch plane epsilons for SIMD builds ("slightly less precision being used in intermediate calculations compared to the x87 FPU", 2015-09-26), then reverted them and ported Quake3e's double-precision fix (2022-09-13) [11].

**Licence.** Wolf:ET and ET:Legacy are **GPL v3 or later with id's additional terms** [10][11]; the FSF states "GPLv2 is, by itself, not compatible with GPLv3" [44]. The code cannot be copied into a GPL-v2-only tree.

---

## 5. DarkPlaces / Xonotic: the Quake engine that replaced the BSP walk by a BIH

**Structure.** A Bounding Interval Hierarchy built at load over brushes and collision triangles; it is used for all Quake 2 BSP and Quake 3 BSP traces (`mod->TraceBox = Mod_CollisionBIH_TraceBox` etc.) [13]. Builder (2010, public domain): spatial-median split on the longest axis (falling back to the other axes, then to an arbitrary half split), each node stores its box plus `frontmin`/`backmax` intervals, and groups of up to `BIH_MAXUNORDEREDCHILDREN` (8) leaves are stored unordered [13]. `bih.h` says it is "Based on information in http://zach.in.tu-clausthal.de/papers/vrst02.html (in particular vrst02_boxtree.pdf)" [13] (Zachmann's BoxTree [42]). Quake 1 BSP keeps its hulls unless `mod_q1bsp_polygoncollisions` is set ("disables use of precomputed cliphulls and instead collides with polygons (uses Bounding Interval Hierarchy optimizations)") [13].

**History and reasons (commit messages)** [13]:

| Date | Commit | Message (quoted) |
|---|---|---|
| 2010-02-15 | 8c4a05a0 | "implementing Bounding Interval Hierarchy collision culling trees for q3bsp, not used yet" |
| 2010-02-17 | a5c12e55 | "mod_collision_bih cvar added, defaults to 0 because it is not yet consistently faster than q3bsp collisions" |
| 2010-02-20 | 969efaea | "slight improvement to BIH recursion speeds by checking for box overlap on every node (in addition to the side check)" |
| 2010-02-20 | c02ebe7d | "fixed BIH line clipping and enabled it, BIH is now faster than BSP" |
| 2010-02-25 | 63bd4cc6 | `dpmeshcollisions`: render triangles go into the BIH so q3map2's misc_model clip can be turned off, "greatly reducing bsp size and memory usage, as well as possibly improving collisions (no need to reconstruct points from planes)" |
| 2010-04-08 | eb9c296b | "Fix a premature optimization in Mod_CollisionBIH_TraceLine ... BIH collision might actually WORK now." |
| 2011-03-21 | 07724ad4 | leaves only in unordered groups; "changed BIH_MAXUNORDEREDCHILDREN to 8 ... this seems to be the optimal value (values up to 16 sometimes yield minor gains but not consistent)" |
| 2011-03-21 | afe0fd79 | "increased bih traceline speed by nearly 50% by enabling an additional AABB overlap check" |
| 2011-04-08 | a50533d4 | non-recursive traversal; "line traces are about 12% faster due to more precise culling of leafs ... BIH TraceBrush is now considerably faster" |
| 2020-05-27 | 25a16b60 | "removes the mod_collision_bih cvar as it is always using BIH implementations now" |

**Swept shapes and narrowphase.** Everything is a convex "brush" (planes + points + edge directions): `Collision_TraceBrushBrushFloat` is a swept separating-axis test over the other brush's planes, the moving brush's planes and the cross products of edge directions ("Separating Axis Theorem ... Minkowski Sum ...") [13]. Fast path: "fast case for AABB vs compiled brushes (which begin with AABB planes and also have precomputed bevels for AABB collisions)" uses only the static brush's planes [13], i.e. the Quake 3 method. Triangles become small brushes, with cvars for "sloped edge planes" vs "axially-aligned edge planes" [13].

**Curved patches.** Not Quake 3 facets: patches are tessellated into collision triangles with `mod_q3bsp_curves_subdivisions_tolerance 15` ("usually a larger error tolerance than for rendering") [13]. **Analysis:** DarkPlaces therefore does not reproduce Quake 3's results on curves.

**Rotated movers.** If the model has `TraceBrush` and the matrix has a rotation, the box is turned into a box brush, transformed into model space (an OBB) and traced with the full SAT; the plain `TraceBox` path is commented "this is only approximate if rotated, quite useless" [13].

**Precision.** `collision_impactnudge 0.03125`; `collision_extendmovelength 16` "internal bias on trace length to ensure detection of collisions within the collision_impactnudge distance so that short moves do not degrade across frames"; point snapping to 1/32 (`COLLISION_SNAPSCALE 32`); triangle leaves padded by 1 unit in the BIH; `collision_cache` "store results of collision traces for next frame to reuse if possible" [13].

**Licence.** Repository `COPYING` GPL v2; id-derived files say v2 or later; `bih.c`/`bih.h` "placed into public domain" [13]. The FSF lists public domain material as GPL-compatible [44].

---

## 6. FTEQW

**Structure.** Quake 2/3 BSP collision is the classic tree walk; an optional BIH (`com_bih.c`) can replace it: `_q3bsp_bihtraces` defaults to `"0"` with the comment `/*FIXME: generate BIH leafs more carefully*/` and description "Uses runtime-generated bih collision culling for faster traces." [14]. A `BIH_USEBVH` variant exists, `BIH_USEBIH` is the one compiled [14].

**Design notes in the code.** "BIH traces are capable of checking each object only once, thus our collision structures can be fully const. this also allows traces to be threaded" and "in a bih tree there are two values per node instead of a kd-tree's single midpoint ... this allows the two sides to overlap, which prevents the need to chop large objects into multiple leafs" [14].

**Shapes.** Point, box, capsule (`shape_ispoint/isbox/iscapsule`); brushes, patch facets as brushes (`BIH_PATCHBRUSH`), triangles and sub-models as leaves [14]. When the shape is a box it also tests the brush's six axial planes ("bevel the brush axially (to match the player's bbox), in case that wasn't already done") [14].

**Curved patches.** Built like QFusion's (section 7): facets as small brushes from quads or triangles (`CM_CreateFacetFromPoints`), `cm_subdivlevel 15`; position tests give patches a thickness: `thickness = 0.25; //FIXME: patches should probably be infinitely thin, but that makes stuff messy.` [14].

**Rotated movers.** "rotate everything": start/end rotated, box stays axial [14].

**Precision.** `DIST_EPSILON (0.03125)` [14].

**Licence.** GPL v2 ("Engine contributions must be GPL2 licensed") [14].

---

## 7. QFusion / Warsow

**Structure.** BSP tree walk (`CM_RecursiveHullCheck`) over brushes and patch facets [15].

**Shapes.** Box; plus an octagonal prism hull for entities (`CM_InitOctagonHull`, 10 sides, four diagonal planes) [15]. A comment considers a "'cylinder-like' shape, ie width of the aabb is constant for all directions" for rotated models [15].

**Brush test.** Two fractions: the true contact time `realfraction` decides which brush is nearest, and the reported fraction is the nudged `enterfrac2 = (d1 - DIST_EPSILON) / (d1 - d2)` [15]. `DIST_EPSILON (1.0f / 32.0f)` [15].

**Curved patches.** Facets built as brushes with axial planes and edge bevels (`CM_CreateFacetFromPoints`, `MAX_FACET_PLANES 32`) [15], i.e. not Quake 3's facet code.

**Rotated movers.** Segment rotated, box not (unless `CM_ALLOW_ROTATED_BBOXES`) [15].

**Licence.** GPL v2 or later [15].

---

## 8. Doom 3 / id Tech 4, and later id Tech

**Structure.** No BSP for collision: an axial kd-tree built at map load (`CreateAxialBSPTree`). Splitters are taken from brush and polygon bounds, "the most centered splitter", `MIN_NODE_SIZE 64`, forced split above `MAX_NODE_POLYGONS 128`; "a brush or polygon is linked in the node closest to the root where the brush or polygon is inside all children" (no duplication into leaves) [16].

**Geometry.** Brush sides become polygons with shared edges and vertices; polygons are merged, "internal" edges are flagged ("a trace model can never collide with internal edges"), and brushes are also kept in the tree (used by `TestTrmVertsInBrush` and `ContentsTrm`) [16]. Patches are subdivided into polygons (quads when planar within 0.1, else triangles) [16].

**Swept shapes.** Any convex "trace model" (polygons, edges, vertices): translations test trace-model vertices against model polygons, model vertices against trace-model polygons, and edge against edge with Plücker coordinates; rotations are a separate code path (`CollisionModel_rotate.cpp`) [16]. The header: "Short translations are the least expensive ... Position tests are more expensive and rotations are most expensive", and "There is no position test at the start of a translation or rotation" [16]. Two "heart planes" through the movement cull polygons far from the sweep [16].

**Rotated movers.** `Translation`, `Rotation` and `Contents` all take `modelOrigin` and `modelAxis`, and the trace model has its own axis (`endAxis` in `trace_t`) [16], so oriented models and oriented trace models are part of the API (no bevel trick).

**Precision.** `CM_CLIP_EPSILON 0.25f` "always stay this distance away from any model", `CM_BOX_EPSILON 1.0f` "should always be larger than clip epsilon", `CM_MAX_TRACE_DIST 4096.0f` for trace models, `INTEGRAL_EPSILON 0.01f`, `VERTEX_EPSILON 0.1f`, `CHOP_EPSILON 0.1f` [16].

**Performance numbers.** None published in the source; not verified elsewhere.

**Later id Tech (5–8).** No primary source on collision structures found (search on 2026-11-30 returned only rendering material): not verified.

**Licence.** GPL v3 or later with additional terms [16]; not compatible with GPL v2 only [44].

---

## 9. Source 1

**Structure.** The BSP still drives player collision: "Brushsides are used by the engine to calculate all player physics collision with world brushes. (Vphysics objects use lump 29 instead.)"; brushsides carry a `bevel` flag, "1 if the side is a bevel plane (which seem to be used for collision detection)" [18]. The SDK reaches world traces through the `IEngineTrace` interface (`TraceRay`, `ClipRayToEntity`) [17]; the engine-side tree walk was not among the files read (not verified).

**Swept shapes.** `Ray_t` is a point or an axis-aligned box swept along a delta, "starting point, centered within the extents" (the symmetric box, as in Quake 3) [17].

**Displacements.** Each displacement has its own tree: `CDispCollTree` with SIMD nodes holding four child boxes (`FourVectors m_mins, m_maxs`), "a power 4 displacement can have 341 nodes", leaves of two triangles; ray and box sweeps (`AABBTree_Ray`, `AABBTree_SweepAABB`) test four boxes at once (`IntersectRayWithFourBoxes`) [17]. The box-vs-triangle test caches edge-cross-axis planes per triangle (`Cache_EdgeCrossAxisX/Y/Z`) [17], i.e. the separating axes Quake bakes as bevels. `DISPCOLL_DIST_EPSILON 0.03125f` [17].

**Props and rotated objects.** `IPhysicsCollision::TraceBox` traces an AABB against a compiled collide placed at `collideOrigin`/`collideAngles` [17], so rotated convex models are handled by the physics library.

**Licence.** Source 1 SDK licence: use only "to develop a modified Valve game running on Valve's Source 1 engine", distributions free of charge [17]. Not GPL-compatible (analysis of those terms).

---

## 10. Source 2 (Rubikon), with CS2 observations

**Shapes.** "In Rubikon we support four different kinds of collision shapes: Spheres, Capsules, Convex Hulls, Triangle Meshes"; "The main collision shape in Rubikon is the convex hull"; no cylinders, cones or special box ("this can be efficiently handled as convex hull"); "Triangle meshes are usually used to describe the static geometry in a game level"; "all interactions between the introduced shapes but mesh vs mesh" [19].

**Mesh queries.** "a mid-phase to collect all triangles the convex shapes can potentially overlap ... a box query against the triangle mesh. Triangles are usually sorted in a tree for fast AABB queries"; each triangle is treated as a double-sided convex hull [19]. The talk presents two contact approaches; the incremental one inflates shapes "by a small margin" and uses GJK between core shapes, falling back to "EPA, SAT, MPR, or brute force sampling" when the cores overlap [19]; which one each Rubikon pair uses is not stated in the parts I read.

**Mesh tree layout (reverse-engineered).** VRF reads `RnMesh_t` with a node array `RnNode_t`: `m_vMin`, `m_vMax`, a packed word with a 2-bit type (SplitX/Y/Z or Leaf) and a 30-bit child offset (or triangle count), and `m_nTriangleOffset` [20]. VRF's own tracer keeps "The keep-away gap collision code maintains between a hull and a surface, 1/32 unit" and builds its own BVH over hulls [20].

**Observed behaviour.** CS2 movement issues list: "hull rampbugs" from compiled hull physics ("the generated hulls might be invalid and will not be connected to each other") and "mesh rampbugs ... introduced in 2023-06-20 update ... causing the player to collide with the vertices that make up the mesh plane rather than the plane itself" [21]. **Analysis:** this is the internal-edge problem of triangle meshes that convex brushes do not have.

**Licence.** Engine proprietary; VRF is MIT [20].

---

## 11. Titanfall / Titanfall 2 / Apex Legends (Source-derived)

**Titanfall 1/2: collision lumps describe a grid.** Whether a BSP tree is also walked for traces is not verified. Reverse-engineered lumps (loaded by `engine.dll` per the notes): `CM_GRID`, `CM_GRID_CELLS`, `CM_GEO_SETS`, `CM_GEO_SET_BOUNDS`, `CM_PRIMITIVES`, `CM_PRIMITIVE_BOUNDS`, `CM_BRUSHES`, `CM_BRUSH_SIDE_PLANE_OFFSETS`, plus `TRICOLL_*` "Triangle Collision for patches / displacements" with nodes and bevel indices [23]. The grid "splits the map into a grid on the XY-axes", `scale` "256 for r1, 704 for r2"; each cell lists geo sets, each geo set lists primitives (brush or tricoll) with bounds; geo sets that straddle cells carry a `straddle_group` [23]. Brushes store six axial sides plus extra plane offsets [23].

**Apex Legends: a BVH4.** Lumps `BVH_NODES` and `BVH_LEAF_DATA`; each node is 64 bytes: four children's min/max per axis as int16, a 24-bit index and 4-bit type per child, an 8-bit contents-mask index; leaf types include regular and packed triangles and quads, static props; "packed types are most accurate for 'on-grid' coords close to world origin" [23]. bsp_tool matched this layout to the GDC 2018 talk [23].

**The talk.** "Come discover how the 'Titanfall' team made already optimized continuous collision detection code more than twice as fast!"; it covers AABB tree construction, BVH traversal and "swept capsule vs. triangle mesh collision" on x64 SIMD [22]. A community transcript records [23]: BVH2 built by the split that minimises the surface area heuristic, then a "Greedy Top-Down merge BVH2 -> BVH4"; "Added a limit: node box size increased by half player capsule radius. makes tree shallower, saves memory and results in fewer tests"; split methods tried (sorted-centre SAH, big-vs-little geometry, grid; "Big-Little seems to have performed better" than grid); a 4-box slab test against the capsule's projected size with `1/D` precomputed, whose Min/Max argument order makes NaN cases (ray in a box face plane) keep the box rather than drop it ("we'll always test any box if the ray lies in the plane of its face").

**Licence.** Proprietary engine; bsp_tool GPL v3 [23].

---

## 12. Call of Duty: Black Ops Cold War (model collision, GDC 2021)

Scope stated in the talk: "model bullet meshes", "Only triangle meshes", "Only ray casts"; the collision database was "Down to 280MB, but still too big" [24]. Before: triangles stored as three planes (48 bytes), models over 256 triangles in an AABB tree "8 children per node" [24]. Changes: "AABBs only need to contain — nextafterf() is your friend — Store all bounds as 8 bit [0,1)", "Slightly looser bounds - 75% data reduction"; node overhead from 32 to 8 bits; fixed-point triangle strips decoded with SSE; final "1/5th the size, Twice as fast", "Collision for all models: 16MB" [24]. Cites Hammon 2018 [24]. Licence: proprietary.

---

## 13. Unreal Engine (Chaos)

**Structure.** Scene queries use "an AABB (Axis-Aligned Bounding Box) Tree", "a bounding volume hierarchy you can use to determine potential overlaps between objects"; query types: "line traces, sweeps, and overlaps" (UE 5.9 docs) [25].

**Shapes.** "Simple Collision are primitives like cubes, spheres, capsules, and convex hulls"; "Complex Collision is the trimesh of a given object"; complex shapes serve "complex scene queries", and "Use Complex Collision As Simple" makes simple queries use the trimesh [26]. Internal mesh structure, epsilons and numbers: not verified (engine source is not public under an open licence).

**Licence.** The UE EULA: "you may not combine the Licensed Technology with code or content that is licensed under any of the following licenses: GNU General Public License (GPL)..." [27].

---

## 14. Unity and PhysX

**PhysX mesh midphase.** "PxMeshMidPhase::eBVH33 was the one used in older PhysX versions up to PhysX 3.3"; eBVH34 "is a revisited implementation introduced in PhysX 3.4 and it is the default structure by now. It can be significantly faster both in terms of cooking performance and runtime performance"; `numTrisPerLeaf`: "Less triangles per leaf produces larger meshes with general better runtime performance and worse cooking performance" [28]. Pierre Terdiman (PhysX developer) on BVH34: based on Opcode 2, "should be faster than the previous one", "much faster to build", no deformable meshes, Intel-family platforms only at the time (2017-01-20) [32].

**PhysX scene queries.** Two structures, "one for PxRigidStatic actors, and the other for PxRigidBody actors"; tree "builds in O(n log(n)) time, but queries with a single result typically run in O(log(n)) time"; eBVH "generally offers the best overall performance"; eSAH "provides the best trees in terms of query performance, but they can be significantly more costly to build"; "The default value is 4 objects per node" (up to 15 reasonable) [29].

**PhysX sweeps.** Swept shape "a sphere, box, capsule or convex geometry"; `inflation` "inflates the first geometry with a shell ... making any corners rounded"; initial overlap: distance 0, or penetration depth with `eMTD`; `ePRECISE_SWEEP` "enables more accurate sweep code" vs default "potentially faster but less accurate"; warning that "incorrect results may be returned when the objects have very large size disparities" [30].

**Unity.** "By default, PhysX considers Mesh colliders to be concave"; concave mesh colliders only static or kinematic; "Faces in collision meshes are one-sided" [33]. Character Controller: "simply a capsule shaped Collider"; Skin Width: "Two colliders can penetrate each other as deep as their Skin Width ... A good setting is to make this value 10% of the Radius" [34] (Unity 6000.6).

**Licence.** PhysX: BSD 3-Clause [31], GPL-compatible per FSF [44]. Unity engine licence: not verified here.

---

## 15. Godot (Godot Physics and Jolt)

**Godot Physics.** `ConcavePolygonShape3D` builds a binary BVH: sort triangles on the box's longest axis, split at the median count, one triangle per leaf [36].

**Jolt** (added as an alternative engine in Godot 4.4; the current docs say "By default, new projects will use it as the physics engine") [37]: concave shapes map to Jolt's `MeshShape` with `mActiveEdgeCosThresholdAngle` from a project setting [36]. Jolt's mesh is "an axis aligned box tree" with `mMaxTrianglesPerLeaf = 8`, a quad-tree node codec with half-float child bounds rounded outward (`ROUND_TO_NEG_INF` for mins, `ROUND_TO_POS_INF` for maxs) [35]. Broad phase: "Our broad phase is a quad tree", static and dynamic bodies in separate trees [35]. Ghost collisions: active-edge flags (default 5°) make hits on inactive edges use the face normal; `mEnhancedInternalEdgeRemoval` adds run-time checks [35]. Convex shapes use a convex radius (shrink then inflate: "A larger convex radius results in better performance but a less accurate simulation") [35]; Godot notes margins shrink the shape first so its size does not grow [37].

**Licence.** Godot MIT [36], Jolt MIT [35]; Expat licence GPL-compatible per FSF [44].

---

## 16. Academic and industry comparisons (rays; shape casts where published)

- Havran's thesis compares "BSP trees, kd-trees, octrees, bounding volume hierarchies, uniform grids, and three types of hierarchical grids using a set of 30 scenes from Standard Procedural Database" and finds "the ray shooting algorithm based on the kd-tree is the winning candidate" (2000) [38].
- Wald, Boulos, Shirley (2007): "While the best reported frame rates for static geometric models have been achieved using carefully constructed kd-trees, this article shows that bounding volume hierarchies (BVHs) can be used to efficiently ray trace large static models", using an SAH variant and refitting [39].
- Vinkler, Havran, Bittner (2016): on an NVIDIA Kepler GPU "bounding volume hierarchies have higher ray tracing performance than kd-trees for simple and moderately complex scenes. On the other hand, kd-trees have higher performance for complex scenes, in particular for those with high depth complexity" [40].
- BIH: "the storage of 2 planes per node"; construction comparable to a BVH, traversal resembling a kd-tree, no triangle clipping (cites Wächter and Keller 2006; also "BoxTrees by Zachmann") [41][42]. Wald and Havran (2006) on O(N log N) SAH kd-tree building: metadata only [43].
- Shape casts in practice: Titanfall's SIMD BVH4 with swept capsules, more than 2× faster [22][23]; DarkPlaces' BIH "now faster than BSP" after its line-clipping fix (no figure), then two later BIH-only optimisations of "nearly 50%" and "about 12%" on line traces [13]; PhysX BVH34 "significantly faster" than BVH33 [28]; Black Ops Cold War 2× faster at 1/5 the size with quantized 8-wide trees [24].
- No published comparison of a Quake-style BSP walk against a BVH for *box* sweeps with identical results was found: not verified.

---

## 17. Summary table

| Engine | Structure for world traces | Swept shapes | Curved surfaces | Rotated movers | Precision notes | Licence (GPL v2 only?) |
|---|---|---|---|---|---|---|
| Quake 1 | Per-hull clip-node BSP (3 hulls) | Point via hull 0/1/2 | none | Segment rotated (QUAKE2 ifdef), box not | `DIST_EPSILON` 1/32; back-off loop | GPL v2+ — yes |
| Quake 2 (+Yamagi, q2pro-ng) | BSP walk, leaf brushes, exact box radius on slanted nodes | Point, AABB | none | Segment rotated, box not | 1/32; q2pro-ng fixes: per-plane clamp, allsolid fraction 0, epsilon sign; re-release `plane2` | GPL v2+ — yes |
| Quake 3 / ioq3 / Quake3e | BSP walk; slanted nodes use offset 2048 for boxes | Point, AABB (symmetric), capsule | Facets: surface + borders + bevels, one-sided, 16-unit subdivision | Segment rotated; "incorrect for bounding boxes" | 0.125; ioq3 bounds early-out widened by 0.125; Quake3e double-precision dots | GPL v2+ — yes |
| Wolf:ET / ET:Legacy | BSP walk + `MRE_OPTIMIZE` (sum-of-extents offset, shrinking bounds, 2 trace planes) | Point, AABB, capsule | Q3 facets; vanilla axial-bevel skip kept as `cm_optimizePatchPlanes` | as Q3 | ET:L ported Quake3e precision fix | GPL v3 + terms — **no** |
| DarkPlaces / Xonotic | BIH (median split, 8-leaf groups), always on since 2020 | Point, AABB, any convex brush (SAT with edge×edge) | Tessellated triangles (tolerance 15) | Exact: box→OBB brush SAT | nudge 1/32, extend 16, snap 1/32 | GPL v2(+); bih.c public domain — yes |
| FTEQW | BSP walk; BIH optional, off ("FIXME") | Point, AABB, capsule | Facet brushes (QFusion style) | Segment rotated | 1/32; patch thickness 0.25 in tests | GPL v2 — yes |
| QFusion / Warsow | BSP walk | AABB, octagon prism | Facet brushes with bevels | Segment rotated | true vs nudged fraction kept apart | GPL v2+ — yes |
| Doom 3 | Axial kd-tree, objects at highest fully-containing node | Any convex trace model, translation and rotation | Patches → polygons | Exact (rotation traces) | 0.25 clip, 1.0 box eps, 4096 max | GPL v3 + terms — **no** |
| Source 1 | BSP brushes with bevel sides; per-displacement SIMD 4-wide box tree | Point, AABB | Displacements (SAT with cached edge×axis planes) | VPhysics TraceBox with angles | disp 1/32 | Source 1 SDK licence — **no** |
| Source 2 (Rubikon) | Mesh BVH (RnNode, 2-bit axis/leaf); hulls | Sphere, capsule, hull (box as hull) | Meshes | Hull/mesh transforms | margin + GJK/SAT; VRF: 1/32 gap | Proprietary — **no** |
| Titanfall 1/2 | XY grid of geo sets (brush/tricoll) | Capsule (talk) | Tricoll with bevels | not verified | not verified | Proprietary — **no** |
| Apex Legends | BVH4, 64-byte nodes, int16 bounds | Swept capsule (SIMD slab test, per the Titanfall talk) | Triangles/quads leaves | not verified | NaN-robust Min/Max order | Proprietary — **no** |
| Unreal (Chaos) | AABB tree (scene queries) | Box, sphere, capsule, convex | Trimesh ("complex") | Shape transforms | not verified | EULA forbids GPL — **no** |
| Unity (PhysX) | PhysX trees; mesh BVH34 | Sphere, box, capsule, convex | Mesh (one-sided) | Shape transforms | Skin width ~10 % radius; inflation | PhysX BSD-3 — yes (PhysX only) |
| Godot | Godot Physics: binary median BVH; Jolt: half-float quad tree | Jolt shapes | Mesh with active edges | Shape transforms | Jolt convex radius, outward-rounded bounds | MIT — yes |

---

## 18. Design lessons for replacing Quake 3's BSP walk with identical results

1. **Separate "which brushes" from "what result".** The result of a Quake 3 trace is fixed by the narrowphase (`CM_TraceThroughBrush`, `CM_TraceThroughPatchCollide`) over the candidate set [7]. Keep those functions bit-for-bit and only replace candidate finding. DarkPlaces, FTE and QFusion did not do this (triangles or facet-brushes for patches, different epsilons) [13][14][15], so none of them is a drop-in reference for identical results.
2. **Reproduce the order, or decide to change it.** Plane/surface/contents on exact ties and startsolid/allsolid after a fraction-0 hit depend on visit order (section 0, item 3) [7]. A BVH must visit candidates in the same order as the BSP walk for these fields to match, or the merge must become order-independent (a deliberate, documented change). A differential harness must compare every `trace_t` field, not only `fraction`/`endpos`.
3. **Decide about the BSP walk's own quirks before comparing.** The 2048 slanted-node offset (very wide candidate sets for boxes) and the near-side `+EPS` sign (possibly narrow ones) [7][5][45] mean the BSP walk is not "all brushes overlapping the sweep". A BVH that returns exactly the brushes whose padded bounds touch the sweep is a superset of what can lower the fraction, but can include brushes the walk skips. Measure on all shipped maps whether any trace differs; if some do, the BSP result is the one that is arguably wrong.
4. **Pad every cull by at least the narrowphase epsilon.** ioq3's 2007 early-out had to be widened by `SURFACE_CLIP_EPSILON` to stay correct [8]; ET expands its bounds by 1.0 [10], Doom 3 by `CM_BOX_EPSILON 1.0` [16], DarkPlaces pads triangle boxes by 1 [13]. A brush can lower the fraction while its box is up to 0.125 outside the swept box.
5. **Quantize bounds outward only.** Jolt rounds half-float mins down and maxs up [35]; Black Ops Cold War uses 8-bit bounds with `nextafterf()` so "AABBs only need to contain" [24]; Apex uses int16 bounds [23]. Conservative boxes only add candidates, so results stay identical while nodes shrink to one cache line.
6. **Wide nodes, small leaves, SIMD slab tests.** Measured choices: 8 unordered leaves "seems to be the optimal value" (DarkPlaces) [13]; 4 children of 64 bytes (Apex) [23]; 4 objects per node default in PhysX [29]; 8 triangles per leaf in Jolt [35]; an extra box-overlap check per node gave "nearly 50%" on DarkPlaces line traces [13]. Titanfall's capsule-vs-4-boxes test with careful NaN handling is the published shape-cast kernel [23].
7. **Build with SAH, and size leaves to the player.** Titanfall: SAH BVH2, greedy merge to BVH4, minimum node size tied to the capsule radius [23]; PhysX: SAH gives the best query trees at higher build cost [29]. Brushes are few (thousands), so build cost at map load is small (analysis).
8. **Store each brush once.** The BSP references a brush from every leaf it touches and dedups with `checkcount` [7]. A BVH (or Doom 3's "node closest to the root where the brush ... is inside all children" [16]) stores it once, which makes the structure const and traces thread-safe (FTE's comment) [14].
9. **Keep the brush bevels and the Quake 3 rotated-mover approximation.** The bevels are compiled into the BSP with their own heuristics (0.5 edge skip, 0.1 tolerance, "tends to cause some problems") [7]; identical results require the same planes. Exact rotated movers need OBB-vs-brush SAT with edge×edge axes (DarkPlaces) [13] or Doom 3's rotation traces [16], which changes behaviour by design.
10. **Patch facets are float-sensitive.** Facet planes are generated at load, and their count and values changed with compilers and SIMD (ioq3 `MAX_PATCH_PLANES`, Quake3e double-precision fix, ET:L epsilon tweaks) [8][9][11]. For identical results across Windows/Linux/macOS and compilers, keep that generation path deterministic (fixed-precision arithmetic, no fast-math), or compute facets once and store them.
11. **Cheap culls that worked inside the old walk.** ET's sum-of-extents offset, shrinking trace bounds after each hit, and the two planes along the trace [10] (Doom 3's "heart planes" [16]) are conservative and can also be used as leaf tests in a new structure. ET:Legacy keeps them behind `cm_optimize` [11]. Their code is GPL v3; only the ideas can be reused here.
12. **Expect gains of about 2×, not 10×, from structure alone.** Published figures: Titanfall "more than twice as fast" [22], Black Ops Cold War "Twice as fast" [24], DarkPlaces "nearly 50%" then "about 12%" on line traces from optimising its BIH (the BIH-vs-BSP gain itself is unquantified) [13]. Larger gains for Quake 3 box traces may come from fixing the 2048 offset (item 3), but that is not measured anywhere I found.
13. **Licences for reuse in a GPL-v2-only tree** [44][45]: usable — id Quake 1/2/3, ioq3, Quake3e, Yamagi, q2pro-ng, QFusion, DarkPlaces (bih.c public domain), FTE (GPL v2), Jolt and Godot (MIT), PhysX (BSD-3), VRF (MIT); not usable — Doom 3, Wolf:ET, ET:Legacy (GPL v3 + terms), bsp_tool (GPL v3), Source SDK, Unreal (EULA), proprietary engines.

---

## 19. Sources

Repository pins are the commits read (raw files at the pinned branch on 2026-11-29/30, or blob-less clones).

| # | Label | Source | URL / pin |
|---|---|---|---|
| 1 | P | id Software, Quake: `WinQuake/world.c`, `model.c`, `bspfile.h` (GPL v2+) | https://github.com/id-Software/Quake — bf4ac424ce754894ac8f1dae6a3981954bc9852d |
| 2 | P | id Software, Quake-Tools: `qutils/QBSP/BRUSH.C`, `qutils/COPYING` (GPL v2) | https://github.com/id-Software/Quake-Tools — c0d1b91c74eb654365ac7755bc837e497caaca73 |
| 3 | P | id Software, Quake 2: `qcommon/cmodel.c`, `readme.txt` | https://github.com/id-Software/Quake-2 — 372afde46e7defc9dd2d719a1732b8ace1fa096e |
| 4 | P | Yamagi Quake II: `src/common/collision.c`; commit 8c848865 (2024-12-20) | https://github.com/yquake2/yquake2 — 7e75145ce43e2dcc7b76d1a7468908b4cb3d76ed |
| 5 | P | q2pro-ng: `src/common/cmodel.c`; commits aba81ef8, d7069a57, fac62257, a59e8b27, b6845426, 755cf0f6 | https://github.com/skullernet/q2pro-ng — 4976e5d9947643e66cb5c790565d32329fbbdfd6 (https://github.com/skullernet/q2pro returned 404 on 2026-11-30) |
| 6 | P | id Software, Quake 2 re-release game DLL README | https://github.com/id-Software/quake2-rerelease-dll — 8dc1fc9794c01ece06881e703851b768fb3994de |
| 7 | P | id Software, Quake III Arena: `code/qcommon/cm_trace.c`, `cm_patch.c`, `cm_local.h`, `cm_load.c`, `q3map/map.c` (GPL v2+) | https://github.com/id-Software/Quake-III-Arena — dbe4ddb10315479fc00086f08e25d968b4b43c49 |
| 8 | P | ioquake3 history: ab29f294, 64239037, da8f4512, 9d742275, 077ab4cb, ee2541ef, 5e09f20c, 7d6350bf | https://github.com/ioquake/ioq3 — 52088b9eae247d8e321c8dc1fb49a879652854f9 |
| 9 | P | Quake3e: `cm_trace.c`, `cm_patch.c`, `cm_local.h`; commits 182e216, 447cf6d, 290623a, 3e4c1fb, 6efde17, aa66449 | https://github.com/ec-/Quake3e — 93a40f91bac25ad3076515148d5b4161863fb068 (2026-11-29) |
| 10 | P | Wolfenstein: Enemy Territory GPL source as first imported by ET:Legacy: `src/qcommon/cm_local.h`, `cm_trace.c` (GPL v3 + additional terms) | https://github.com/etlegacy/etlegacy commit 31027643 (2010-08-14) |
| 11 | P | ET:Legacy: `cm_trace.c`, `cm_patch.c`, `cm_load.c`; commits abd2d4d9, bbcb6470, da2e0fd4, 4d191a42, 108ffb43 | https://github.com/etlegacy/etlegacy — 57c4683045da173836b319eb81f6fc10b27de92c (2026-11-29) |
| 12 | C | ET:Legacy issue #516 "ET patch collision bug" (discussion of 2014-02-22..25) | https://github.com/etlegacy/etlegacy/issues/516 |
| 13 | P | DarkPlaces: `bih.c`, `bih.h`, `collision.c`, `model_brush.c`, `COPYING`; commits listed in section 5 | https://github.com/DarkPlacesEngine/darkplaces — 6d754e4372fea51fd97689231ecd2ebcbb4c9ad7 (2026-11-05) |
| 14 | P | FTEQW: `engine/common/com_bih.c`, `com_bih.h`, `gl_q2bsp.c`, `README.md`, `LICENSE` | https://github.com/fte-team/fteqw — f09ac7cccd2d713ddf881d3f1324703082c2cfe4 |
| 15 | P | QFusion: `source/qcommon/cm_trace.c`, `cm_q3bsp.c` | https://github.com/Qfusion/qfusion — 132628efc05714c68cbb3a60ffee062de587678a |
| 16 | P | id Software, Doom 3 GPL source: `neo/cm/CollisionModel.h`, `CollisionModel_local.h`, `_load.cpp`, `_translate.cpp`, `_rotate.cpp`, `COPYING.txt` | https://github.com/id-Software/DOOM-3 — a9c49da5afb18201d31e3f0a429a037e56ce2b9a |
| 17 | P | Valve, Source SDK 2013: `src/public/dispcoll_common.h/.cpp`, `cmodel.h`, `vphysics_interface.h`, `engine/IEngineTrace.h`, `LICENSE` | https://github.com/ValveSoftware/source-sdk-2013 — 3e957b70b167929f120360115d359d1ecb4c1699 |
| 18 | C | Valve Developer Community, "BSP (Source)" (Wayback 2024-12-30; the live wiki blocked automated access on 2026-11-30) | https://web.archive.org/web/20241230213300/https://developer.valvesoftware.com/wiki/BSP_(Source) |
| 19 | P | Dirk Gregorius (Valve), "Robust Contact Creation for Physics Simulations", GDC 2015 slides | https://media.steampowered.com/apps/valve/2015/DirkGregorius_Contacts.pdf |
| 20 | C | ValveResourceFormat: `Renderer/Renderer/Rubikon.cs`, `ValveResourceFormat/Resource/ResourceTypes/RubikonPhysics/Shapes/Mesh.cs`, `LICENSE` (MIT) | https://github.com/ValveResourceFormat/ValveResourceFormat — de4b5fd2bcd5897e56ac887f71e3ea8333281d86 (2026-11-28) |
| 21 | C | zer0k-z, "cs2-movement-issues" README | https://github.com/zer0k-z/cs2-movement-issues |
| 22 | P | Earl Hammon (Respawn), "Extreme SIMD: Optimized Collision Detection in 'Titanfall'", GDC 2018 (session page; video https://www.youtube.com/watch?v=6BIfqfC1i7U not watched) | https://www.gdcvault.com/play/1025126/Extreme-SIMD-Optimized-Collision-Detection |
| 23 | C | bsp_tool: `docs/titanfall_research.md` (transcript of [22]), `bsp_tool/branches/respawn/titanfall.py`, `apex_legends.py` (GPL v3) | https://github.com/snake-biscuits/bsp_tool — 5584955b233b7448e9e7ef5c7bd4415aedc4a970 (2026-11-12) |
| 24 | P | Andrew Shurney (Activision), "Model Collision: Balancing Speed and Size in Black Ops Cold War", GDC 2021 slides | https://media.gdcvault.com/GDC+2021/ModelCollision.1.pdf |
| 25 | P | Epic Games, "Data Visualization Flags in Chaos Visual Debugger" (UE 5.9) | https://dev.epicgames.com/documentation/unreal-engine/data-visualization-flags-in-chaos-visual-debugger |
| 26 | P | Epic Games, "Simple versus Complex Collision" (UE 5.9) | https://dev.epicgames.com/documentation/en-us/unreal-engine/simple-versus-complex-collision-in-unreal-engine |
| 27 | P | Unreal Engine EULA (Wayback 2026-01-28) | https://web.archive.org/web/20260128211604/https://www.unrealengine.com/en-US/eula/unreal |
| 28 | P | NVIDIA PhysX 5.4.1 docs, Geometry | https://nvidia-omniverse.github.io/PhysX/physx/5.4.1/docs/Geometry.html |
| 29 | P | NVIDIA PhysX 5.4.1 docs, Scene Queries | https://nvidia-omniverse.github.io/PhysX/physx/5.4.1/docs/SceneQueries.html |
| 30 | P | NVIDIA PhysX 5.4.1 docs, Geometry Queries | https://nvidia-omniverse.github.io/PhysX/physx/5.4.1/docs/GeometryQueries.html |
| 31 | P | NVIDIA PhysX `LICENSE.md` (BSD 3-Clause) | https://github.com/NVIDIA-Omniverse/PhysX — 7d6f6ac8b83e1610bdf715f1f2f1d6b718aee586 |
| 32 | P | Pierre Terdiman, "PhysX tip: use the new Opcode2-based midphase structure", 2017-01-20 | http://www.codercorner.com/blog/?p=1336 |
| 33 | P | Unity Manual 6000.6, Mesh colliders introduction | https://docs.unity.com/en-us/engine/current/manual/physics-section/physics-overview/collision-section/collider-shapes/mesh-colliders/introduction |
| 34 | P | Unity Manual 6000.6, Character Controller | https://docs.unity.com/en-us/engine/current/manual/physics-section/physics-overview/character-control-section/class-character-controller |
| 35 | P | Jolt Physics: `Docs/Architecture.md`, `Jolt/Physics/Collision/Shape/MeshShape.h/.cpp`, `Jolt/AABBTree/NodeCodec/NodeCodecQuadTreeHalfFloat.h`, `LICENSE` (MIT) | https://github.com/jrouwe/JoltPhysics — 7f019b736a52c6ab2585583d588308cd50615292 (2026-11-29) |
| 36 | P | Godot: `modules/godot_physics_3d/godot_shape_3d.cpp`, `modules/jolt_physics/shapes/jolt_concave_polygon_shape_3d.cpp`, `LICENSE.txt` (MIT) | https://github.com/godotengine/godot — 7c97c297793ce4711679491d34693a5719a79ebe (2026-11-26) |
| 37 | P | Godot docs, "Using Jolt Physics" (latest) | https://docs.godotengine.org/en/latest/tutorials/physics/using_jolt_physics.html |
| 38 | P | V. Havran, "Heuristic Ray Shooting Algorithms", PhD thesis, CTU Prague, 2000 (abstract page) | https://dcgi.fel.cvut.cz/home/havran/phdthesis.html |
| 39 | P | I. Wald, S. Boulos, P. Shirley, "Ray tracing deformable scenes using dynamic bounding volume hierarchies", ACM TOG 26(1), 2007 (abstract via Crossref) | https://doi.org/10.1145/1189762.1206075 |
| 40 | P | M. Vinkler, V. Havran, J. Bittner, "Performance Comparison of Bounding Volume Hierarchies and Kd-Trees for GPU Ray Tracing", CGF 35(8):68–79, 2016 (abstract via Crossref) | https://doi.org/10.1111/cgf.12776 |
| 41 | C | Wikipedia, "Bounding interval hierarchy" | https://en.wikipedia.org/wiki/Bounding_interval_hierarchy |
| 42 | P | G. Zachmann, "Minimal hierarchical collision detection", VRST 2002, pp. 121–128 (metadata only via Crossref) | https://doi.org/10.1145/585740.585761 |
| 43 | P | I. Wald, V. Havran, "On building fast kd-Trees for Ray Tracing, and on doing that in O(N log N)", IEEE RT 2006, pp. 61–69 (metadata only) | https://doi.org/10.1109/RT.2006.280216 |
| 44 | P | Free Software Foundation, "Various Licenses and Comments about Them" (GPLv2/GPLv3, Expat, Modified BSD, public domain) | https://www.gnu.org/licenses/license-list.html |
| 45 | P | ModernJK `src/codemp/qcommon/cm_trace.cpp` lines 1077–1090, 1109, 1237 and its GPL-v2-only header (local read, HEAD 75b186cdb) | local repository |

Not verified (looked, no fetchable source): later id Tech collision structures; the Titanfall talk's slides (only the session page and a community transcript); Unreal Chaos mesh internals and epsilons; Unity engine licence terms; the Wächter–Keller BIH paper itself (only the Wikipedia summary); any published BSP-vs-BVH comparison for box sweeps with identical results; how often the Quake 3 near-side epsilon or 2048 offset changes a result on real maps.
