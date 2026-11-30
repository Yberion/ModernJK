# 04 — Collision queries: precision, robustness, speed

Survey written 2026-11-30 for ModernJK (GPL v2 fork of OpenJK, Jedi Academy, Quake 3 engine family).
Question: how to speed up the world collision (a BVH) while keeping bit-identical results, and which defects the Quake 3 collision has.

Method. Every fact below comes from a page, paper or source file fetched during this survey (2026-11-29/30). Papers were downloaded and read as text. Source files were downloaded at the commits listed in section 9. ModernJK code was read at master, commit "refactor(platform): step 15, the step's end ..." of 2026-11-29.

Labels: **[P]** primary (paper, the code's own repository, author's talk or post, official documentation). **[S]** secondary (book, article by someone else). **[C]** community (issue thread, forum, wiki). **[A]** my own analysis of the code, not found in any source; it says what must be checked.

"Not verified" means I looked and could not confirm.

---

## 0. Findings in short

1. In ModernJK, the brush test (`CM_TraceThroughBrush`, both trees) and the multiplayer patch test start with a pure comparison of the swept box `tw->bounds` against the primitive's stored bounds. No arithmetic is done in that test. A BVH whose node boxes are exact min/max unions of the same bounds, tested with the same comparison form, culls exactly: no ulp padding is needed and NaN behaves the same. [A, from the code]
2. The narrow phase uses the full `tw->start`/`tw->end`, never the sub-segment that `CM_TraceThroughTree` passes down. So traversal clipping changes only which primitives are tested and in what order, not their arithmetic. [A]
3. The result depends on visit order in three places: ties (`enterFrac < trace.fraction` keeps the first), the stop at `trace.fraction == 0` (which decides whether a later brush can still set `startsolid`/`allsolid`), and brushes before patches inside one leaf. Coplanar floor brushes with different shaders tie often, and the winner sets `surfaceFlags`/`contents`. [A]
4. The BSP's early-out `trace.fraction <= p1f` can, in theory, skip a brush whose pulled-back fraction is smaller than the hit already found. That happens for grazing entries through faces nearly parallel to the motion. A BVH that tests more brushes could then return a smaller fraction. I could not prove or exclude it; a differential replay must measure it. [A]
5. A tighter test than the AABB comparison (ray slab test, early termination by fraction) needs padding. Ize (JCGT 2013) shows 2 ulps on the slab exit distance are enough, and multiplying `tmax` by 1.00000024f is a simple safe form. Padding the boxes by a fixed epsilon fails when the origin is far away. [P]
6. The plane-offset method plus bevels is an exact Minkowski sum only if every separating axis is present: brush faces, the 3 axes, and cross(edge, axis). q3map's `AddBrushBevels` adds exactly these, but skips edges shorter than 0.5, near-axial edges after snapping, and planes with a point more than 0.1 in front. [P code, A]
7. FMA contraction is on by default in GCC for C++ (`-ffp-contract=fast` outside ISO C modes) and in Clang (`on`). MSVC stopped emitting contractions under `/fp:precise` in Visual Studio 2022. Box2D, Jolt and Dawson all require contraction off. [P]
8. The original Quake 3 binaries (and so JKA 1.01, an MSVC x87 build) kept intermediates in 80-bit registers. Quake3e had to compute collision in double to match 1.32b on 64-bit builds ("ramp jumps", a ledge on q3dm12, round corners on q3wc1). An SSE float build cannot be bit-identical to 1.01 without that emulation. ModernJK's own pmove test measured up to 2.7 units of divergence between 1.01 x87 builds made with two compilers. [P]
9. OpenJK widened the patch plane-merging epsilons in 2015 (0.0001 → 0.00015, 0.02 → 0.0235) to avoid `MAX_PATCH_PLANES` errors with SSE math. ModernJK inherits this in both trees, so its patch collision already differs from 1.01. [P]
10. Patch collision has known holes. Daemon (2026-11-28) traced them to bad border planes and reduced patches with holes from 932 to about 20 across 72 maps. ioq3 has an open PR for windings lost to SSE precision, which can make players fall through the ground. [P/C]
11. ModernJK lacks ioq3's 2015 bounds fix in `CM_AddFacetBevels`: it writes past `borderPlanes[26]` when a facet needs that many borders. This is verified in the code at HEAD; whether any map reaches it is not verified. [P code, A]
12. `cm_playerCurveClip` means two different things. In multiplayer, 0 makes point traces (bullets, sight checks) pass through curves. In single player it has no effect. [P code, A]
13. Published BVH speed techniques are well documented: 4-wide nodes, conservative quantization, front-to-back order, early termination, stackless traversal. They come from rendering and from physics libraries. I found no published benchmark of a BVH against a Quake-style BSP for collision. DarkPlaces (BIH, 2010) and ET (`MRE_OPTIMIZE`) claim speedups without numbers. [P]

---

## 1. Robust and conservative traversal

### 1.1 Where slab-test errors come from (Ize 2013) [P]

Thiago Ize, "Robust BVH Ray Traversal", JCGT 2(2):12–27, published 2013-07-19.

- A traversal error is either a **false hit** (harmless, it costs time) or a **false miss** (a node is skipped though the ray enters it, so a primitive is lost). The paper removes false misses only.
- It uses the Williams et al. 2005 slab test with precomputed `1/dir` and Berger-Perrin's NaN handling. When the origin lies on a slab plane and `dir.x = 0`, `t = 0·∞ = NaN`. min/max written as `(a < b) ? a : b` return the second argument when the first is NaN. SSE `minss`/`maxss` follow this rule, but "std::min / std::max do not always follow this rule and cannot be safely used". Put the value that may be NaN first and a value that is never NaN second.
- Each computed `t` has at most 3 roundings (subtract, multiply, reciprocal), so `|t̃ − t| ≤ (3/2) ulp(t)`. A false miss needs `0 ≤ tmax − tmin ≤ 2 ulp(tmax)`.
- **InvUlps**: add 2 ulps to `1/dir` used for the exit distances (precomputed once per ray, nothing extra in the loop). **MaxMult**: `tmax *= 1.00000024f`. This adds 2 to 4 ulps and was checked exhaustively for every normal float, NaN and inf. It is not robust for denormal `tmax`; the fix is `tmax*1.00000024f + 2.80259693e-45f`. Double: `1.0000000000000004`.
- **FMA form** (`t = b·(1/d) + (−o/d)`) has an error term `(o/d)·ε` that grows with the origin's distance and with small direction components. The paper says to avoid it when accuracy matters.
- **Padding the boxes by a fixed epsilon** "will always fail" once the origin is far enough away. It also costs time: flower scene 174.4 s with padded bounds, against 79.6 s (InvUlps) and 78.0 s without padding. The paper gives the padding needed for a bounded scene, one ulp of the largest origin-to-box distance, and shows it is the slowest option.
- Section 6: if a primitive's hit distance is computed too small, early termination can skip a nearer box. The fix is to terminate with `t̃ + δ`, δ being the primitive test's maximal error.

### 1.2 Successors and variants

- **pbrt-v3, section 3.9.2** [S, book]: `tFar *= 1 + 2 * gamma(3)` with `gamma(n) = nε/(1 − nε)` and ε = 2⁻²⁴ for float.
- **Woop, Benthin, Wald, "Watertight Ray/Triangle Intersection"**, JCGT 2(1):65–82, 2013-06-28 [P]. To make the whole ray cast watertight they enlarge the traversal bounds per ray. They use `(1/D)(1 − 2⁻²³)` for near planes and `(1/D)(1 + 2⁻²³)` for far planes, and round up or down by multiplying by `1 ± 2⁻²³` instead of changing the rounding mode. This conservative traversal costs about 12% (table 1: 87–92% of Möller–Trumbore's speed).
- **Tavian Barnes, "Fast, Branchless Ray/Bounding Box Intersections, Part 3: Boundaries"**, 2022-07-27, revised up to 2023-02-18 [developer blog]. Same NaN rule: `min(NaN, y)` returns y. The inclusive form `tmin = min(max(t1,tmin), max(t2,tmin)); tmax = max(min(t1,tmax), min(t2,tmax)); return tmin <= tmax;` counts touching rays as hits.
- **Embree** [P]: the scene flag `RTC_SCENE_FLAG_ROBUST` "avoids optimizations that reduce arithmetic accuracy". The 2014 paper also reports that FMA gave 4% in the AVX2 traversal, which is the trade Ize warns about.

### 1.3 What this means for the JKA trace [A]

- **The narrow phase's own culling is comparison-only.** `CM_TraceThroughBrush` (src/codemp/qcommon/cm_trace.cpp and src/code/qcommon/cm_trace.cpp) returns before any plane test when `tw->bounds[0][k] > brush->bounds[1][k] || tw->bounds[1][k] < brush->bounds[0][k]`. Raven's comment: "I'm not sure if test is strictly correct ... It seems to work good enough". `brush->bounds` are the dists of sides 0–5 (`CM_BoundBrush`, cm_load.cpp), the axial bevels. `tw->bounds` is computed once in `CM_Trace`.
  - A BVH node box built with exact `min`/`max` of `brush->bounds` contains every child box exactly, because min/max do not round.
  - Testing the node with the **same reject form** (`skip if tw.min > node.max || tw.max < node.min`) can never skip a brush that the narrow phase would accept.
  - With NaN coordinates every comparison is false. Both the brush test and the node test then accept, so the BVH visits everything, as the BSP does: NaN makes `t1 >= offset+1` and `t1 < -offset-1` both false, and `t1 < t2`/`t1 > t2` false, so both children are visited with `frac = 1, frac2 = 0`.
  - The accept form (`tw.min <= node.max && ...`) is **not** equivalent with NaN. Do not use it.
- **Multiplayer patches** have the same unpadded test against `pc->bounds` (`#ifndef CULL_BBOX`, cm_patch.cpp). `pc->bounds` is the grid's box widened by 1 unit "for epsilon purposes" when the patch collide is built.
- **Single-player patches have no such test** in `CM_TraceThroughPatchCollide` (src/code/qcommon/cm_patch.cpp). A BVH culling them by `pc->bounds` relies on facets never reaching more than 1 unit outside the grid's box. That should hold for well-formed facets (axial bevels, 0.125 epsilon), but it is not proven for facets with bad border planes (section 4, D5).
- **Tighter tests need distance padding.** A test tighter than the AABB comparison must stay conservative with respect to `CM_PlaneCollision`, which reacts to a face up to `SURFACE_CLIP_EPSILON = 0.125` away. Examples are a segment slab test against the node box widened by the box half extents, or pruning by fraction. The world is bounded: `MAX_WORLD_COORD = 65536` (q_shared.h). So Ize's bounded-scene padding applies.
  - Coordinates stay below 2¹⁷ and differences below 2¹⁸.
  - ulp(x) for |x| < 2¹⁶ is at most 2⁻⁷ = 0.0078125. The Quake3e maintainer quotes the same 0.0078125 granularity at ±65535 (Quake3e issue #124) [C].
  - A margin of 0.125 plus a few ulps of 2¹⁷, about 0.0156 each, keeps such a test conservative.
  - This holds only if traces stay inside the world box. Game code may pass endpoints farther out (long weapon traces); I did not audit that. The margin must follow the largest coordinate actually passed to `CM_Trace`, or that coordinate must be checked first.
- **Swept capsules.** `CM_Trace` already builds the capsule's swept box as `start/end ± (|sphere.offset| + radius)` per axis (cm_trace.cpp, `tw.sphere.use`). In JKA, `CM_TraceThroughBrush` has no sphere branch in either tree; brushes are always tested with the box offsets. The capsule only matters against capsule models. So for brushes the culling box is `tw->bounds`, whatever shape fills it.

### 1.4 Watertight triangles and Ghoul2 traces [P + A]

- Woop et al. [P]: an intersection that "calculat[es] the world space hit location and then project[s] this hit location" and then does edge tests (Badouel 1990) is not watertight. Two triangles sharing an edge compute the shared edge test from different values. Watertightness needs edge tests that give exactly opposite results for the two triangles, plus their transform for the vertices, with a double-precision fallback when an edge value is exactly 0. Their test table: Möller–Trumbore misses about 3 hits in a million, mostly through the `u + v ≤ 1` shortcut.
- Ericson, GDC 2007 slides "Numerical Robustness" [P]: "R misses both triangles, seemingly passing through the shared edge!", and the fix "Robust test must share calculations for shared edge AB".
- ModernJK's `G2_SegmentTriangleTest` (src/codemp/rd-vanilla/G2_misc.cpp; the SP renderer and the MP dedicated server have copies) [A]:
  - It computes `t`, then the world-space hit point, then three cross-product edge tests against that point. This is exactly the non-watertight pattern above.
  - It rejects as parallel when `|denom| < 1e-10`, where `denom` is an unnormalised dot product, so the threshold depends on scale.
  - Saber and bullet traces against skinned models (Ghoul2) can therefore, rarely, slip through a shared edge. The visible rate is not verified.

---

## 2. Swept box against a convex polyhedron

### 2.1 Plane offset against the exact Minkowski sum [P]

- **Separating axes between two convex polyhedra**: the face normals of A, the face normals of B, and "the cross products between all edges of A and all edges of B". If the edge pairs are left out, "test is not complete which might result in false positives since we would skip possible separating axes". Source: Gregorius, GDC 2013, "The Separating Axis Test Between Convex Polyhedra" [P]. The same talk prunes edge pairs with the Gauss map and skips parallel edges.
- For an axis-aligned box the box's faces are the 3 axes and its edges are the 3 axes. So the complete axis set for box against brush is: brush faces, ±x/±y/±z, and cross(brush edge, axis k).
- **van Waveren, "The Quake III Arena Bot"** (2001 thesis, section 6) [P]:
  - The engine expands each brush plane by `dot(offset corner, normal)` and traces the box origin as a point.
  - The bare expansion makes a wedge "expand too far": "When two non-axial planes are expanded, the edge that they create is expanded more than it should."
  - The required bevels are "all axial planes going through an edge or corner of the brush", plus along edges "all planes that are parallel to one of the coordinate axes and do not change the shape of the brush".
  - Patch facets get the same treatment: polygons become brushes with bevels.
- **q3map `AddBrushBevels`** (id Quake-III-Arena, q3map/map.c) [P code]:
  - It adds the 6 axial planes in canonical order (missing ones as bevel sides at the brush bounds). The order matters: the engine's `CM_BoundBrush` reads sides 0–5 as the bounds.
  - Then, for each non-axial edge of each non-axial side, it tries the six "slanted axials" `cross(edge, ±axis)`.
  - It keeps a plane only if every point of every side lies at most 0.1 in front.
  - The code comment says "this code tends to cause some problems...".
- [A] These are exactly the box-against-polyhedron axes of the bullet above. With all of them present and exact arithmetic, the expanded brush equals the Minkowski sum. That makes the Quake 3 trace a ray cast against the configuration-space obstacle, the problem van den Bergen solves with GJK (2.3).
- **What stays wrong without some bevels** [P code, A]:
  - Edges shorter than 0.5 are skipped: `if (VectorNormalize(vec) < 0.5) continue`.
  - Edge directions are snapped (`SnapVector` in q3map, `SnapNormal` in q3map2, GtkRadiant HEAD). An edge that snaps to an axis counts as axial and gets no slanted bevel.
  - A candidate with any point more than 0.1 in front is refused.
  - q3map2 (ydnar, "added mrelusive fixes" 2003-01-20) also refuses a candidate when a side lies on it (`minBack > -0.1`).
  - Where a needed axis is missing, the expanded brush keeps a spike past the true Minkowski sum. A box then stops early near that edge or corner, in empty space, and the reported normal can be a neighbouring face's or a bevel's.
- **q3map2 `-snap N`** (GtkRadiant, tools/quake3/q3map2/bsp.c and map.c) [P code]: axial bevels use `floor(maxs/N)*N` and `-ceil(mins/N)*N`, i.e. moved **inward**. The collision brush is then smaller than the drawn brush by up to N units. The default is 0 (`bevelSnap Q_ASSIGN(0)`, q3map2.h).
- **Hit plane** [A]: `trace.plane = *tw->clipplane`, the latest entering plane, which can be a bevel side. At a corner the normal used for sliding (`PM_ClipVelocity`) is then a bevel normal, not a drawn face.

### 2.2 Bevels that become invalid [P]

- **Rotated brush models**, ioq3 `CM_TransformedBoxTrace` comment: "This is still incorrect for bounding boxes because the actual bounding box that is swept through the model is not rotated. We cannot rotate the bounding box or the bmodel because that would make all the brush bevels invalid. However this is correct for capsules". ModernJK keeps the same code: multiplayer with the same comment, single player rotating the segment with `AngleVectors` and sweeping the unrotated box (src/code/qcommon/cm_trace.cpp).
- **Patch facets** get borders and bevels at load (`CM_AddFacetBevels`), with the same 0.5, snapping and 0.1 rules. Daemon PR #2051 (slipher, opened 2026-11-28) [P code + C]:
  - Some border planes were not valid bounding planes: borrowed from a neighbour's neighbour, or "nearly parallel to the surface plane".
  - Some coplanar quads were not convex.
  - Holes appeared in the patch collision. Their position-trace sampling over 72 maps went from 932 patches with holes to about 20.
  - Issue DaemonEngine#1307: players escape the map on staratcs and watah.

### 2.3 GJK, SAT and conservative advancement (exact alternatives, not bit-compatible)

- **van den Bergen 2004**, "Ray Casting against General Convex Objects with Application to Continuous Collision Detection" (dated June 15, 2004) [P]:
  - It casts a ray against the CSO A − B using support mappings, with GJK's sub-algorithm.
  - Finite precision: the termination test is `‖v‖² ≤ tol · max ‖x − p‖²` with tol "an order of magnitude larger" than machine epsilon. A smaller tol "will result in infinite looping".
  - A sphere takes about 8 iterations at tol 1e-6. It worked in single precision. Finite rays allow an early out when λ > λmax.
- **Coumans 2005**, "Continuous Collision Detection and Physics" (draft rev. 5) [P]: van den Bergen's linear cast is "a specific case" of Mirtich's conservative advancement.
- **Catto, GDC 2013 "Continuous Collision"** [P]: conservative advancement "would need hundreds of iterations" in some cases. His bilateral advancement keeps the root bracketed, and "In failure cases I just revert to discrete collision".
- **Catto, GDC 2010 "Computing Distance using GJK"** [P]: the search direction from a barycentric closest point is not exactly perpendicular in float (his single-precision example gives `dot = 3.2e-6`). He computes it as the edge's perpendicular, whose dot product is exactly 0. 3D "may require new/different conditions" (check that the distance decreases).
- **Gregorius, GDC 2015 "Robust Contact Creation"** [P]: when several axes give the same penetration, "apply a bias (or weighting) to prefer face contacts over edge contacts and one face axis over another". This is an explicit tie-break rule.
- [A] None of these reproduces Quake 3's semantics: the plane-wise 0.125 pull-back, the latest-entering plane as the normal, and missing bevels. They are useful as an **oracle** to measure where the beveled brushes deviate from the true Minkowski sum. They cannot replace the narrow phase if results must stay identical.

---

## 3. Floating-point determinism across compilers and CPUs

| Source | What it says |
|---|---|
| Dawson, "Floating-Point Determinism", 2013-07-16 [P] | x87 precision control is per thread. Intermediate precision depends on compiler, 32/64-bit, `/fp`, `/arch` (FLT_EVAL_METHOD; gcc `-ffloat-store`, `-fexcess-precision`). FMA keeps the product unrounded (`-ffp-contract`). Transcendentals are not defined by IEEE; x87 `fsin` is inaccurate near π. rcp/rsqrt estimates "give different results in the low bits" across vendors. Basic operations including square root are correctly rounded. Rounding mode and flush-to-zero are per-thread state. |
| Fiedler, "Floating Point Determinism", 2010-02-24 [P, quoting others] | Same compiler and architecture plus controlled FPU state can be deterministic. Arbitrary C/C++ float code is not portable across compilers, architectures or debug/release builds. Libraries (Direct3D, drivers) change FPU settings; Gas Powered Games asserted FPU settings every tick. |
| Monniaux, "The pitfalls of verifying floating-point computations", arXiv cs/0701192v5, 2008 [P] | With x87, results "depend on how the compiler allocates registers": temporaries are rounded or not depending on spills. Adding a log statement can change results. |
| Catto, "Determinism", box2d.org, 2024-08-27 [P] | "FMA must be disabled for cross-platform determinism" (`-ffp-contract=off`). `sqrtf` compiles to `sqrtss` and is deterministic. `atan2f` differs across platforms, so Box2D ships its own; `sinf`/`cosf` matched in his tests but he does not trust them. Tested on x64 and ARM, MSVC/GCC/Clang. CI compares a hash of body transforms. No noticeable cost. |
| Jolt Physics, Docs/Architecture.md "Deterministic Simulation" (master 7f019b73) [P] | `CROSS_PLATFORM_DETERMINISTIC` is about 8% slower and verified on 14 targets. Use `-ffp-model=precise` / `/fp:precise` and `-ffp-contract=off`. Keep rounding at nearest and DAZ/FTZ consistent. No std `sin`/`cos`. No `std::sort`, `std::push_heap`/`pop_heap` ("different implementation ... when elements are equal") or `std::hash`. Narrow-phase results are consistent, but their order can change. Build/CMakeLists.txt: "FMA is not compatible with cross platform determinism". |
| GCC manual, Optimize Options [P] | "The default is -ffp-contract=off for C in a standards compliant mode (-std=c11 or similar), -ffp-contract=fast otherwise", so **C++ defaults to fast**. `-fexcess-precision=fast` is the default unless a strict conformance option is used. `-fassociative-math` (off by default) allows re-association. `-ffast-math` implies `-funsafe-math-optimizations` (which enables `-fassociative-math`, `-freciprocal-math`, `-fno-signed-zeros`) and `-ffinite-math-only`. |
| Clang Users Manual [P] | `-ffp-contract=on` ("C and C++ standard compliant fusion in the same statement") is the default for C/C++. `-ffp-model=precise` (the default) keeps contraction on; `strict` disables it. |
| MSVC `/fp` docs (ms.date 2021-09-29) [P] | `/fp:contract` is new in Visual Studio 2022. "Floating-point contractions aren't generated by default under /fp:precise. This behavior is new in Visual Studio 2022. Previous compiler versions could generate contractions by default under /fp:precise." `/fp:precise` rounds at assignments, casts, arguments and returns, and does no reassociation. The default environment rounds to nearest and "preserves subnormal (denormal) values". |
| glibc manual, "Errors in Math Functions" [P] | glibc "does not aim for correctly rounded results", except functions specified by IEEE 754 operations (sqrt, fma, rint). Errors under 9 ulp pass its tests. |
| Martin-Dorel, Melquiond, Muller, "Some issues related to double rounding" [P], citing Figueroa 1995 (not fetched) | Double rounding through a wider format of p + p′ bits is innocuous for addition if p′ ≥ p + 1, for × and ÷ if p′ ≥ p, for sqrt if p′ ≥ p + 2. |

### 3.1 Application to the JKA code [A]

- `SURFACE_CLIP_EPSILON` is `inline constexpr double ... = 0.125` (src/shared/qcommon/q_collision.h), as the original `#define` with a double literal.
  - `f = d1 - SURFACE_CLIP_EPSILON` is one double subtraction then a store to float. By the rule above (binary32 inside binary64: p′ = 29), this equals the float subtraction.
  - `idist = 1.0 / (t1 - t2)` (cm_trace.cpp) is a double division then a store to float. This also equals the float division.
  - `frac2 = (t1 + offset + SURFACE_CLIP_EPSILON) * idist` is a float addition, then a double addition and a double multiplication, then one rounding to float. That chain is **not** equivalent to the same expression evaluated in float.
  - So a reimplementation must keep the exact types and literals, not "clean them up" to float.
- JKA's narrow phase differs from id's Quake 3 in its arithmetic (OpenJK upstream and ModernJK, both trees). These differences are part of the reference:
  - Raven compares `f > tw->enterFrac * (d1 - d2)` and divides only on update; id computes `(d1-eps)/(d1-d2)` and compares.
  - The leave test is likewise `f < (d1 - d2)`.
  - JKA's `allsolid` path does not set `trace.contents` (id sets `brush->contents`).
- Per-lane SIMD results equal scalar results for the same operation and order, because each IEEE operation is correctly rounded (Ize section 3 restates this). `DotProduct` is `(x0*y0 + x1*y1) + x2*y2`. A horizontal SIMD sum in another order changes results; GCC needs `-fassociative-math` to reorder it on its own.
- **Which reference?**
  - Quake3e's commit "Fixed precision in collision detection module" (182e2166c, 2017-11-22) [P] says 64-bit builds differ from 1.32b ("ramp jumps"). It explains that x87 fast-math builds kept intermediates in 80-bit registers, so they were "more precise (but not *expected*)".
  - Later Quake3e commits compute collision in double (`USE_FIXED_PRECISION`):
    - 447cf6dff, 2018-02-02: patch generation.
    - 3e4c1fb5b, 2026-08-23: forces the x87 precision control to double.
    - 6efde1756, 2026-08-24: "mispredictions on round corners on red base of q3wc1".
    - aa66449de, 2026-08-24: `endpos` with a double factor, "fix ledge at {463, -1067, -39} on q3dm12".
  - ModernJK's src/codemp/netcodec/test/pmove/pmove_det.cpp records that the 1.01 game code built as 32-bit x87 "gave states up to 2.7 units apart between a GCC server and an MSVC client".
  - So "bit-identical" can mean the current ModernJK SSE build, which is achievable. Bit-identical to 1.01 binaries is not achievable without emulating x87 behaviour, which itself varied with register allocation.

---

## 4. Known defects of Quake 3 style collision

Each entry gives the mechanism, what a player sees, and the source. "JKA" means checked in ModernJK/OpenJK code.

- **D1. Missing edge bevels.** The rules in 2.1 (short edges, snapped edges, the 0.1 tolerance) leave some edge axes out. A player or a box-traced missile stops in empty space near sharp, angled brush edges and corners, and can feel stuck or bumped there. Sources: q3map/q3map2 code [P], van Waveren [P], Gregorius [P]. Which JKA maps have such brushes: not verified.
- **D2. `-snap N` in q3map2** moves axial bevels inward by up to N. Players and shots go into the drawn brush by up to N units. This only applies to maps compiled with that option. Source: q3map2 code [P].
- **D3. Rotated brush models** trace the box unrotated. Players sink into rotating doors and platforms, or stop short of them. Sources: ioq3 comment in `CM_TransformedBoxTrace` [P]; OpenJK #515 "rotating brushes breaks collision ... allowing you to sink into the brush" (2014-03-18, open; answer: "Not likely to be fixed or changed. g_mover.c") [C]. ioq3 #387 (2018-10-13, open) reports prediction errors on a rotating platform [C].
- **D4. Movers push by teleport.** `G_TryPushingEntity` (JKA g_mover.cpp) moves the entity by the mover's translation and rotation, then does a position test, not a sweep. If blocked, it puts the entity back ("Sliding trapdoors can cause this") or the mover is blocked. Players get stuck in or crushed by doors and lifts, and pushes can pass through thin geometry. Source: game code [P]. In-game rate not verified.
- **D5. Patch (curve) collision:**
  - (a) Holes from bad facet borders: players fall or escape through curves. Daemon PR #2051, 2026-11-28 [P/C].
  - (b) Precision-dependent plane merging: maps fail with `MAX_PATCH_PLANES` on SSE builds, or windings are lost. ioq3 #186 (2016-04-17; wangctf1 still fails in ioq3 in 2025, works in Quake3e) [C]; ioq3 PR #822 (2025-10-29, open): "players falling through the ground" [C]; OpenJK 60072ca (2015-01-24) widened the epsilons [P].
  - (c) "fall through curved corner floors (q3dm17)", fixed by MrElusive, Loki ChangeLog 2001-02-02 [P].
  - (d) [A] A facet only hits when some plane is entered (`enterFrac >= 0`, starting at −1). A trace starting inside a facet's expanded volume passes through it, and patches never set `startsolid`. A player pushed slightly into a curve falls or walks through it.
  - (e) Client/server precision mismatch on curves causes mispredictions (Quake3e 6efde1756) [P].
- **D6. `cm_playerCurveClip`** (CVAR_ARCHIVE | CVAR_CHEAT, default 1) [P code, A]. In ioq3, Quake3e and JKA multiplayer, `if (!cm_playerCurveClip->integer || !tw->isPoint) return;` sits in the point path, so 0 makes point traces (hitscan, sight) pass through curves. JKA single player has `&&` and calls that path only for point traces, so the cvar does nothing there.
- **D7. Precision-dependent movement.** "Ramp jumps" differ between 64-bit and 1.32b builds, and a ledge on q3dm12 catches players depending on `endpos` rounding. Sources: Quake3e 182e2166c, aa66449de [P]. In JKA the same float expressions run in SSE, so movement differs from 1.01 near ledges and ramps: ModernJK pmove_det.cpp [P].
- **D8. `SURFACE_CLIP_EPSILON` = 0.125** (behaviour to keep, not a bug) [A from code]:
  - Every hit is pulled back 0.125 along the face normal. In fraction terms that is `0.125/(d1 − d2)`, which grows without bound for grazing moves, so a grazing trace stops well before contact along its path.
  - A trace that starts within 0.125 of a face and moves into it returns fraction 0. Sliding works through `PM_ClipVelocity` with `OVERCLIP = 1.001`.
  - The ground check traces 0.25 down (`PM_GroundTrace`). On the steepest walkable slope (`MIN_WALK_NORMAL = 0.7`) the vertical gap is 0.125/0.7 ≈ 0.179 < 0.25, so the ground is found.
  - `STEPSIZE = 18`.
- **D9. `offset = 2048` for non-axial node planes** with box traces ("this is silly"). Both children are visited for nearly every slanted node, so the cost is CPU only. The dead code beside it says an exact offset let "an axial brush right behind a slanted bsp plane ... poke through when expanded". The original Enemy Territory used `tw->maxOffset` (sum of half extents) under `MRE_OPTIMIZE`, "enable to make the collision detection a bunch faster"; RTCW-MP and Quake 3 kept 2048. Sources: id ET, RTCW-MP, Quake 3 code [P].
- **D10. JKA brush culling without epsilon** [P code, A]. `CM_TraceThroughBrush` skips brushes whose box only comes within 0.125 of the swept box without overlapping. The trace can then end less than 0.125 from such a face, which Quake 3 never allows. ioq3 added the same culling in 2007 (6423903, from Xreal) and then padded it by `SURFACE_CLIP_EPSILON` ("Bug fix to collision optimisation (arQon)", da8f451). Visible effect in JKA: none known.
- **D11. Facet bevel overflow** [P code, A]. `CM_AddFacetBevels` in ModernJK (both trees) prints "too many bevels" when `numBorders > 26` but still writes `borderPlanes[numBorders]`. It also adds the opposite plane with no check. `borderPlanes` has 4 + 6 + 16 = 26 entries. ioq3 fixed this in 2015 (ee2541e: `>=` and `continue`/`return`). The result is a memory overwrite while loading a map whose facet needs that many borders. Reachability with shipped maps: not verified.
- **D12. Capsule epsilon mismatch** [A]. In `CM_TraceThroughSphere` and the cylinder code, `startsolid` uses `radius` while the hit uses `radius + RADIUS_EPSILON` (1.0). A trace starting in the 1-unit shell gets `fraction = 0` unless the early reject applies. This only affects capsule models. Gameplay effect not verified.
- **D13. Ghoul2 segment-triangle test not watertight** (1.4) [P + A]. Rare saber or bullet misses on shared edges of models. Not verified in game.
- **D14. Large coordinates.** Granularity is 0.0078 near ±65535, and view or weapon jitter appears on huge maps. Quake3e #124 [C].
- **D15. Order-dependent `startsolid`/`allsolid`** [A]. `CM_TraceThroughLeaf` returns at `trace.fraction == 0`. A trace can return fraction 0 without `allsolid` even though a brush visited later contains both start and end. `PM_GroundTrace` relies on `allsolid` to call `PM_CorrectAllSolid`. Effect not verified.
- **D16. Tree differences** [P code]:
  - JKA multiplayer takes the position-test path only when `start == end` **and** the box has zero size. Single player and Quake 3 take it for any box with `start == end`.
  - Single player has no patch bounds culling.
  - The `cm_playerCurveClip` meaning differs (D6).
  - Each must be kept per tree.
- Searched without result:
  - Quake Live: no public source.
  - CPMA notes: none found.
  - Quake3World "Quake3 Mapping Bugs" thread: HTTP 403, not verified. A search snippet blamed walking into walls on off-grid vertices.

---

## 5. Speed techniques for shape casts in a BVH

- **Wide nodes:**
  - Embree 2014 [P]: "a BVH branching factor of 4 is efficient for both packet and single-ray SIMD operations"; the 4 child boxes are tested at once.
  - Jolt [P]: the broad phase is a quad tree "because modern CPUs support doing 4 math operations in a single instruction".
  - Ylitie, Karras, Laine, HPG 2017 [P]: 8-wide compressed nodes, 1.9–2.1× faster incoherent traversal on GPUs, memory 35–60% of an uncompressed BVH.
- **Quantized nodes, always rounded outward:**
  - Bullet `btQuantizedBvh` (16-byte nodes, 16-bit coordinates) [P]: max coordinates are rounded up and made odd, min rounded down and made even, with a debug check "unconservative".
  - Jolt `NodeCodecQuadTreeHalfFloat` [P]: half floats, `ROUND_TO_NEG_INF` for min and `ROUND_TO_POS_INF` for max.
  - Ylitie [P]: 8 bits per plane cost +3.4% operations (+6.1% at 7 bits, +11.1% at 6).
  - PhysX `PxBVH34MidphaseDesc` [P]: quantized trees save memory, and dequantization "might have a measurable performance cost ... In most cases the cost is too small to matter".
- **Front-to-back order and early termination:**
  - pbrt-v3 section 4.3 [S]: visits the child on the ray's side of the split axis first (`dirIsNeg`). It shrinks `tMax` at each hit to "discard any remaining nodes that are farther away".
  - Box2D v3 `b2DynamicTree_RayCast` (main a394b5b6) [P]: orders the two children by the squared distance from the ray origin to their centres, and shrinks the segment's box to `maxFraction` on each hit (`0 < value <= maxFraction`).
  - Ylitie [P]: uses a fixed octant order, because sorting 8 children costs 19 compare-and-swaps.
- **Stackless traversal:**
  - Hapala et al., SCCG 2011 [P]: parent pointers, "exactly the same ray-box tests ... in exactly the same order" as a stack traversal, but the stack version was about 30% faster on their GPUs. "stack-based traversal still performs best" where a stack is cheap.
  - Bullet [P]: a 16-byte "stackless 'skipindex' node tree".
- **Fixed stacks:** DarkPlaces' BIH traversal uses a 1024-entry stack and does `continue` when it is full ("Out of stack"), silently dropping nodes [P]. Box2D only asserts [P]. A replacement must bound the depth or fall back.
- **Leaf size:**
  - PhysX BVH34 `numPrimsPerLeaf` [P]: default 4, range 2–15. "Less primitives per leaf produces larger meshes with better runtime performance".
  - Embree's Morton builder stops below 4 triangles [P].
  - pbrt caps leaves at 255 [S].
- **Layout:**
  - pbrt [S]: depth-first order with only the second child's offset stored, nodes padded to 32 bytes so none straddles a cache line.
  - Aila & Karras, HPG 2010 [P]: "hierarchical treelet subdivision", up to 90% less memory bandwidth in their hardware model.
- **Build quality:** Catto GDC 2019 [P]: the surface area heuristic "correlates well with ray cast performance".
- **Published speedups for collision:**
  - PhysX docs [P]: eBVH34 "can be significantly faster both in terms of cooking performance and runtime performance" than eBVH33. No figures.
  - DarkPlaces [P]: BIH "to improve server performance on Q3BSP maps" (release 2010-04-08). No figures.
  - Enemy Territory [P]: `MRE_OPTIMIZE` "a bunch faster". Per-brush culling against the swept box shrunk to the current fraction plus two planes containing the trace, with ±1 unit margin, `cm_optimize` default 1, CVAR_CHEAT.
  - Rendering comparisons only:
    - Vinkler, Havran, Bittner, SCCG 2014 [P]: on a Kepler GPU, BVHs beat kd-trees on simple and moderate scenes; kd-trees win on large, occluded ones.
    - Ize and Wald, RT08: general BSP for ray tracing; found in search, not fetched.
  - **No collision-specific BVH-against-BSP benchmark found.**
- [A] Quake-specific costs worth measuring before choosing:
  - `offset = 2048` makes box traces visit both sides of every slanted node near the path (D9).
  - Each leaf re-reads `leafbrushes` and `checkcount`.
  - Each brush pays the bounds test, then 6+ plane tests.
  - With exact AABB-overlap culling, comparison-only node tests map directly to SSE2 or NEON compare and mask instructions. Their NaN behaviour should match C's ordered comparisons; vendor docs not checked.

---

## 6. Keeping identical results when the acceleration structure changes

### 6.1 Facts from the code [A]

- **What the traversal decides.** The narrow phase reads `tw->start`, `tw->end` and `tw->offsets` only. The traversal decides which primitives are tested, and in what order.
- **What makes order matter:**
  1. **Ties.** `if (tw->enterFrac < trace.fraction)` is strict, so the first primitive at the winning fraction keeps `plane`, `surfaceFlags` and `contents`. Example: a player box landing on the seam of two coplanar floor brushes with different shaders. Both give the same `enterFrac` because the plane is shared and the arithmetic is the same, and the BSP order picks the footstep sound or slick flag.
  2. **Stop at 0.** `if (!trace.fraction) return;` after each brush and patch means `startsolid`/`allsolid` from brushes visited later are lost.
  3. **Leaf internals.** Brushes come before patches in a leaf; `checkcount` makes the first leaf visited count.
  4. **BSP order.** At each node the near child is the side of `p1` (`t1 < t2` gives the back child first; `t1 == t2` gives the front child first). The far child is skipped when `trace.fraction <= p1f`.
- **Even shrinking the BSP visit set can change ties.** If a brush's first leaf is no longer visited but a later leaf still is, its rank moves.
- **The early-out at `p1f`.** For axial node planes, a far-side brush has an axial bevel that is entered no earlier than `frac2`, so its pulled-back fraction is ≥ `frac2`: that early-out is safe. For non-axial planes with a box, `offset = 2048` makes `frac2 ≤ 0`, so it is harmless. For **point traces** against non-axial node planes, no bevel parallel to the node plane need exist. A grazing entry through a face nearly parallel to the motion can be pulled back below `frac2`. Then a BVH testing that brush returns a smaller fraction than the BSP. Not proven possible or impossible.
- **A lower bound usable for early termination.** Every map brush has its 6 axial sides (`AddBrushBevels`, `CM_BoundBrush`) and `enterFrac` is the maximum over entering planes. Any hit therefore has `f_hit ≥` the entry fraction of the segment into (brush AABB ⊕ box ⊕ 0.125 on each side). A node can be pruned when that entry fraction, computed with distance padding (1.3), is **strictly greater** than `trace.fraction`. Nodes at equality must still be visited for ties.

### 6.2 What other engines do

- **ioq3, 2007** [P]: added AABB culling of brushes and patches, then padded it by `SURFACE_CLIP_EPSILON` after a bug report. This shows the epsilon's reach must be included.
- **Enemy Territory `MRE_OPTIMIZE`** [P]: shrinks the culling box as the fraction drops, with a 1-unit margin, behind a cheat cvar. By the analysis in 6.1 this is not exact in theory for grazing pulled-back hits [A].
- **DarkPlaces** [P]: replaced the BSP with a BIH using its own brush collision and a 1-unit margin. It does not aim at identical results. In 2014 it changed nudges "to prevent getting stuck in many q3bsp maps" and reverted part of it a week later ("problems on terrain maps such as ... ons-reborn").
- **Jolt** [P]: `ClosestHitCollisionCollector` keeps the first hit (`early_out < mHit.GetEarlyOutFraction()`), and the docs warn that narrow-phase result order can change. It also replaces `std::sort`/heap functions because equal elements come out in different orders on different platforms.
- **Bullet** [P]: ray tests and convex sweeps against convex shapes keep the first equal hit (`castResult.m_fraction < resultCallback.m_closestHitFraction`). Convex sweeps against triangle meshes accept equal fractions (`hitFraction <= m_resultCallback->m_closestHitFraction`), so the last equal hit wins (btCollisionWorld.cpp). Tie rules are accidents of each path.
- **Gregorius 2015** [P]: an explicit bias picks among equal penetrations.
- **Hapala 2011** [P]: a different traversal can keep exactly the same test order. Order-preservation is a design property, not luck.

### 6.3 Strategies [A]

- **(a) Keep the BSP order and speed up the work inside it.** SIMD plane tests over several brushes of a leaf with the same per-lane arithmetic, packed per-brush data, a cheaper leaf list. Identical by construction. Gains are limited by the traversal itself, including the 2048 offset.
- **(b) BVH with exact comparison culling plus a reference fallback.** Use the BVH for the candidate set and the minimum. Fall back to the BSP traversal whenever two candidates tie at the minimum, the minimum is 0, or `startsolid` is involved. Identical only if the `p1f` question (6.1) has no counter-example, so it needs a differential replay to show 0 mismatches. Cost: fallback rate times BSP cost; ties on coplanar floors may be frequent and must be measured.
- **(c) BVH that reproduces the BSP rank.** Store, per brush and per leaf, data that rebuilds the BSP's first-visit order for a given direction. This is complex, and nothing published does it.
- **Validation for any of them:**
  - Record every `CM_Trace` and `CM_TransformedBoxTrace` input during bot scenarios and demos, in both trees.
  - Replay them through both implementations and compare every `trace_t` field bitwise.
  - Add a brute-force oracle that tests every brush, to find BSP misses.
  - Box2D's CI hash test and Jolt's "Check Determinism" replay are the published models of such checks [P].

---

## 7. Rules a new implementation must follow

| # | Rule | Source |
|---|---|---|
| R1 | Keep the narrow phase's arithmetic exactly: same operations, same order, same types, including the double `SURFACE_CLIP_EPSILON`, the double `1.0/(t1−t2)`, and Raven's `f > enterFrac*(d1−d2)` form. | ModernJK/OpenJK code [P]; double rounding is innocuous only per single operation (Martin-Dorel et al. citing Figueroa) [P] |
| R2 | No contraction anywhere in collision: `-ffp-contract=off` (GCC's C++ default is `fast`, Clang's is `on`), MSVC `/fp:precise` with Visual Studio 2022 or later, never `/fp:fast` or `-ffast-math`/`-fassociative-math`. | GCC, Clang, MSVC docs [P]; Catto 2024 [P]; Jolt [P]; Dawson [P] |
| R3 | Only IEEE-specified operations (+ − × ÷ sqrt) in the collision path: no `rcpps`/`rsqrtps` estimates, no libm transcendentals. ModernJK's `Q_sqrtf` is `sqrtf`. | Dawson [P]; glibc manual [P]; Catto (sqrtss) [P] |
| R4 | Fixed FP environment on every thread: round to nearest, FTZ/DAZ as the rest of the program, checked. | Jolt [P]; Dawson [P]; MSVC default environment [P] |
| R5 | Cull with the narrow phase's own test: node boxes from exact min/max of `brush->bounds` / `pc->bounds`, tested with `reject if tw.min > node.max \|\| tw.max < node.min` (the reject form, for NaN). No padding needed. | ModernJK code [A]; Ize on NaN and min/max [P] |
| R6 | Any tighter test (segment slab, fraction pruning) must be conservative: pad exit distances (Ize MaxMult `×1.00000024f` or InvUlps, or pbrt `1+2γ(3)`), order min/max arguments for NaN, never FMA in the slab test, and widen boxes by 0.125 plus a few ulps of 2¹⁷ in distance. | Ize [P]; pbrt [S]; Tavian Barnes [blog]; ioq3 da8f451 [P]; analysis [A] |
| R7 | Compressed or quantized node bounds always round outward. | Bullet, Jolt, Ylitie [P] |
| R8 | Reproduce the tie-break of the BSP first-visit order (strict `<`), or detect ties and fall back to the reference traversal. Never use `std::sort`/heaps on candidates with equal keys and expect a stable order across platforms. | ModernJK code [A]; Jolt [P]; Bullet [P] |
| R9 | Reproduce the stop at `fraction == 0` and its effect on `startsolid`/`allsolid`, or fall back when the minimum is 0. | `CM_TraceThroughLeaf` [P code, A] |
| R10 | Within a leaf: brushes before patches; a primitive counts at its first visit (`checkcount`). | ModernJK code [P] |
| R11 | Do not assume the BSP's `trace.fraction <= p1f` early-out loses nothing; measure with a differential replay plus a brute-force oracle before claiming identity. | analysis [A]; Ericson GDC 2007 (segments split at planes can miss leaves) [P] |
| R12 | Early termination: prune a node only when its padded entry fraction into node ⊕ box ⊕ (0.125 + δ) is strictly greater than `trace.fraction`. | analysis using axial bevels (`AddBrushBevels`, `CM_BoundBrush`) [A]; pbrt / Box2D practice [S/P] |
| R13 | No traversal may drop nodes when a fixed stack is full; bound the depth at build time or fall back. | DarkPlaces `bih` traversal, Box2D [P] |
| R14 | Keep each tree's entry semantics: MP position-test condition, SP missing patch culling, `cm_playerCurveClip` meaning, capsule paths. | ModernJK/OpenJK code [P] |
| R15 | Keep the unrotated box against rotated brush models to stay identical; fixing it changes results (D3). | ioq3 comment [P]; OpenJK #515 [C] |
| R16 | Validate on recorded traces: all `trace_t` fields bitwise, both trees, GCC/Clang/MSVC, x64 and arm64. | Box2D CI hash test [P]; Jolt determinism check [P]; ModernJK pmove_det [P] |
| R17 | State the reference: the current SSE build (achievable) or 1.01 x87 (needs Quake3e-style double emulation and still varies). Patch planes already differ from 1.01 (OpenJK 60072ca). | Quake3e commits [P]; OpenJK 60072ca [P]; pmove_det [P] |

---

## 8. Defects a player can see

| Defect | What a player sees | Source |
|---|---|---|
| Missing edge bevels (D1) | Stopped by air near sharp angled brush edges and corners | q3map/q3map2 code [P]; van Waveren [P]; Gregorius [P] |
| q3map2 `-snap` (D2) | Walks or shoots a few units into a brush's drawn face | q3map2 code [P] |
| Rotated brush models (D3) | Sinks into rotating doors and platforms; prediction jitter on them | ioq3 comment [P]; OpenJK #515 [C]; ioq3 #387 [C] |
| Mover push by teleport (D4) | Stuck in or crushed by doors and lifts | g_mover.cpp [P] |
| Patch holes (D5a) | Falls or escapes through curves | Daemon PR #2051 [P/C] |
| Patch precision (D5b) | Map refuses to load (`MAX_PATCH_PLANES`), or the player falls through the ground | ioq3 #186, PR #822 [C]; OpenJK 60072ca [P] |
| Start inside a facet (D5d) | Passes through a curve after being pushed into it | cm_patch.cpp [A] |
| `cm_playerCurveClip 0` in MP (D6) | Shots and sight lines go through curves | cm_patch.cpp [P, A] |
| Precision of movement (D7) | Ramp and ledge behaviour differs between builds | Quake3e 182e2166c, aa66449de [P]; pmove_det [P] |
| Facet bevel overflow (D11) | Possible crash or corruption when loading a crafted map | cm_patch.cpp, ioq3 ee2541e [P, A] |
| Capsule shell (D12) | Possible stick near capsule models | cm_trace.cpp [A] |
| Ghoul2 edges (D13) | Rare saber or shot miss on a model seam | G2_misc.cpp [A]; Woop [P] |
| Large coordinates (D14) | Jitter on huge maps | Quake3e #124 [C] |
| Order-dependent `allsolid` (D15) | Possibly no unstick when embedded | cm_trace.cpp, bg_pmove.cpp [A] |

---

## 9. Sources

### Papers, talks, official documentation [P]

1. T. Ize, "Robust BVH Ray Traversal", JCGT 2(2):12–27, 2013-07-19. https://jcgt.org/published/0002/02/02/ (PDF: paper.pdf)
2. S. Woop, C. Benthin, I. Wald, "Watertight Ray/Triangle Intersection", JCGT 2(1):65–82, 2013-06-28 (updated 2013-07-09). https://jcgt.org/published/0002/01/05/
3. G. van den Bergen, "Ray Casting against General Convex Objects with Application to Continuous Collision Detection", 2004-06-15. http://www.dtecta.com/papers/jgt04raycast.pdf (read via web.archive.org; the site did not answer)
4. E. Coumans, "Continuous Collision Detection and Physics", draft rev. 5, August 2005. https://www.gamedevs.org/uploads/continuous-collision-detection-and-physics.pdf
5. E. Catto, "Computing Distance using GJK", GDC 2010. https://box2d.org/files/ErinCatto_GJK_GDC2010.pdf
6. E. Catto, "Continuous Collision", GDC 2013. https://box2d.org/files/ErinCatto_ContinuousCollision_GDC2013.pdf
7. E. Catto, "Dynamic Bounding Volume Hierarchies", GDC 2019. https://box2d.org/files/ErinCatto_DynamicBVH_Full.pdf
8. E. Catto, "Determinism", 2024-08-27. https://box2d.org/posts/2024/08/determinism/
9. D. Gregorius, "The Separating Axis Test Between Convex Polyhedra", GDC 2013. http://media.steampowered.com/apps/valve/2013/DGregorius_GDC2013.zip
10. D. Gregorius, "Robust Contact Creation for Physics Simulations", GDC 2015. https://media.steampowered.com/apps/valve/2015/DirkGregorius_Contacts.pdf
11. J.M.P. van Waveren, "The Quake III Arena Bot", TU Delft thesis, 2001-06-28, section 6. https://fabiensanglard.net/fd_proxy/quake3/The-Quake-III-Arena-Bot.pdf
12. B. Dawson, "Floating-Point Determinism", 2013-07-16. https://randomascii.wordpress.com/2013/07/16/floating-point-determinism/
13. G. Fiedler, "Floating Point Determinism", 2010-02-24 (collects quotes from other developers). https://gafferongames.com/post/floating_point_determinism/
14. D. Monniaux, "The pitfalls of verifying floating-point computations", arXiv cs/0701192v5, 2008. https://arxiv.org/abs/cs/0701192
15. É. Martin-Dorel, G. Melquiond, J.-M. Muller, "Some issues related to double rounding" (cites S. Figueroa, "When is double rounding innocuous?", SIGNUM 30(3), 1995, not fetched). https://perso.ens-lyon.fr/jean-michel.muller/Version_Finale_DoubleRoundings.pdf
16. GCC manual, Optimize Options (read 2026-11-29). https://gcc.gnu.org/onlinedocs/gcc/Optimize-Options.html
17. Clang Users Manual (read 2026-11-29). https://clang.llvm.org/docs/UsersManual.html
18. Microsoft, "/fp (Specify floating-point behavior)", ms.date 2021-09-29. https://learn.microsoft.com/en-us/cpp/build/reference/fp-specify-floating-point-behavior
19. glibc manual, "Errors in Math Functions". https://sourceware.org/glibc/manual/latest/html_node/Errors-in-Math-Functions.html
20. Jolt Physics, Docs/Architecture.md and Build/CMakeLists.txt, master 7f019b736a52. https://github.com/jrouwe/JoltPhysics
21. I. Wald, S. Woop, C. Benthin, G. Johnson, M. Ernst, "Embree: A Kernel Framework for Efficient CPU Ray Tracing", ACM TOG 33(4), 2014. https://www.sci.utah.edu/~wald/Publications/2014/embree/embree.pdf ; Embree doc/src/api/rtcSetSceneFlags.md, master 9a563eff701c. https://github.com/RenderKit/embree
22. H. Ylitie, T. Karras, S. Laine, "Efficient Incoherent Ray Traversal on GPUs Through Compressed Wide BVHs", HPG 2017. https://research.nvidia.com/publication/2017-07_efficient-incoherent-ray-traversal-gpus-through-compressed-wide-bvhs
23. M. Hapala, T. Davidovič, I. Wald, V. Havran, P. Slusallek, "Efficient Stack-less BVH Traversal for Ray Tracing", SCCG 2011. https://dcgi.fel.cvut.cz/wp-content/wpallimport-dist/publications/pdf/publications-2011-hapala-sccg-esta-paper.pdf
24. T. Aila, T. Karras, "Architecture Considerations for Tracing Incoherent Rays", HPG 2010 (abstract page only). https://research.nvidia.com/publication/2010-06_architecture-considerations-tracing-incoherent-rays
25. M. Vinkler, V. Havran, J. Bittner, "Bounding Volume Hierarchies versus Kd-trees on Contemporary Many-Core Architectures", SCCG 2014. https://dcgi.fel.cvut.cz/home/havran/ARTICLES/sccg2014.pdf
26. C. Ericson, "Physics for Games Programmers: Numerical Robustness", GDC 2007 slides. http://realtimecollisiondetection.net/pubs/GDC07_Ericson_Physics_Tutorial_Numerical_Robustness.ppt
27. NVIDIA PhysX 5.3.1 docs, PxBVH34MidphaseDesc and PxMeshMidPhase. https://nvidia-omniverse.github.io/PhysX/physx/5.3.1/_api_build/struct_px_b_v_h34_midphase_desc.html , https://nvidia-omniverse.github.io/PhysX/physx/5.3.1/_api_build/struct_px_mesh_mid_phase.html
28. DarkPlaces news page (2010-04-08, 2014-05-07, 2014-05-13). https://icculus.org/twilight/darkplaces/

### Books [S]

29. M. Pharr, W. Jakob, G. Humphreys, *Physically Based Rendering*, 3rd ed., sections 3.9 and 4.3 (online). https://pbr-book.org/3ed-2018/Shapes/Managing_Rounding_Error , https://pbr-book.org/3ed-2018/Primitives_and_Intersection_Acceleration/Bounding_Volume_Hierarchies

### Developer blog

30. T. Barnes, "Fast, Branchless Ray/Bounding Box Intersections, Part 3: Boundaries", 2022-07-27, revised to 2023-02-18. https://tavianator.com/2022/ray_box_boundary.html

### Source code [P]

31. ModernJK master, commit "refactor(platform): step 15, the step's end ..." (2026-11-29):
    - src/codemp/qcommon/cm_trace.cpp, cm_patch.cpp, cm_load.cpp
    - src/code/qcommon/cm_trace.cpp, cm_patch.cpp
    - src/shared/qcommon/q_collision.h, q_libm.h
    - src/codemp/qcommon/q_shared.h
    - src/codemp/game/bg_pmove.cpp, bg_local.h, bg_public.h, g_mover.cpp
    - src/codemp/rd-vanilla/G2_misc.cpp
    - src/codemp/netcodec/test/pmove/pmove_det.cpp
    - ProjectOptions.cmake
32. OpenJK master 260c59c2907187af. https://github.com/JACoders/OpenJK
    - codemp/ and code/ qcommon cm_trace.cpp, cm_patch.cpp
    - commit 60072ca08353 "[MP] Fix #589: MAX_PATCH_PLANES error on same maps", 2015-01-24
33. id Software Quake-III-Arena dbe4ddb10315 (q3map/map.c, code/qcommon/cm_trace.c, cm_patch.c, cm_load.c). https://github.com/id-Software/Quake-III-Arena
34. ioquake3 main 52088b9eae24. https://github.com/ioquake/ioq3
    - code/qcommon/cm_trace.c, cm_patch.c, cm_load.c
    - commit 6423903 "Early out AABB collision optimisation from Robert Beckebans (Xreal)", 2007-07-27
    - commit da8f451 "Bug fix to collision optimisation (arQon)", 2007-10-06
    - commit ee2541e "Fix range checks for numBorders in CM_AddFacetBevels", 2015-07-12
35. ioquake3 ChangeLog (Loki era, entries 2001-01-25 to 2001-02-02), mirror ariya/ioquake3 f9db1579. https://github.com/ariya/ioquake3/blob/master/ChangeLog
36. Quake3e master 93a40f91bac2. https://github.com/ec-/Quake3e
    - code/qcommon/cm_local.h, cm_trace.c, cm_patch.c
    - commits 182e2166c (2017-11-22), 447cf6dff (2018-02-02), 3e4c1fb5b (2026-08-23), 6efde1756 (2026-08-24), aa66449de (2026-08-24)
37. GtkRadiant master 270af88f3c24, tools/quake3/q3map2 (map.c, bsp.c, q3map2.h). https://github.com/TTimo/GtkRadiant
38. id Software Enemy-Territory 40342a9e3690 (src/qcommon/cm_trace.c, cm_local.h, cm_load.c). https://github.com/id-Software/Enemy-Territory
39. id Software RTCW-MP 937b209a3c14 (src/qcommon/cm_trace.c). https://github.com/id-Software/RTCW-MP
40. ET: Legacy master 57c4683045da (src/qcommon/cm_trace.c). https://github.com/etlegacy/etlegacy
41. DarkPlaces master 6d754e4372fe (bih.h, model_brush.c, collision.c). https://github.com/DarkPlacesEngine/darkplaces
42. Daemon PR #2051 "Fix holes in collision geometry generated for patches", opened 2026-11-28, open. https://github.com/DaemonEngine/Daemon/pull/2051
43. Bullet3 master d3afe76132fc (btQuantizedBvh.h, btCollisionWorld.h/.cpp). https://github.com/bulletphysics/bullet3
44. Box2D main a394b5b698e4 (src/dynamic_tree.c). https://github.com/erincatto/box2d
45. Jolt Physics master 7f019b736a52 (Jolt/AABBTree/NodeCodec/NodeCodecQuadTreeHalfFloat.h, Jolt/Physics/Collision/CollisionCollectorImpl.h, CastResult.h). https://github.com/jrouwe/JoltPhysics

### Issue threads [C]

46. OpenJK #515 "rotating brushes breaks collision", 2014-03-18, open. https://github.com/JACoders/OpenJK/issues/515
47. OpenJK #1188 (MAX_PATCH_PLANES 2048 → 4096 in MP), closed 2023-11-12. https://github.com/JACoders/OpenJK/pull/1188
48. ioquake3 #186 "Map loading: some maps produce MAX_PATCH_PLANES error", 2016-04-17. https://github.com/ioquake/ioq3/issues/186
49. ioquake3 PR #822 "Fix rare patch collision issue that occurs on modern builds and not original quake3 binaries", 2025-10-29, open. https://github.com/ioquake/ioq3/pull/822
50. ioquake3 #387 "CGame player/entity prediction error on rotating platform", 2018-10-13, open. https://github.com/ioquake/ioq3/issues/387
51. Quake3e #124 "Map/view inprecision.", 2021-10-28. https://github.com/ec-/Quake3e/issues/124
52. ET: Legacy #2098 "Objects clip/sink into terrain on sloped surfaces", 2022-08-07: a map/compiler offset, not an engine collision bug. https://github.com/etlegacy/etlegacy/issues/2098

### Not verified

- Quake Live collision: no public source.
- CPMA collision notes: none found.
- Quake3World thread "Quake3 Mapping Bugs" (viewtopic t=37207): HTTP 403.
- Ize and Wald, "Ray Tracing with the BSP Tree" (RT08): seen in search results only.
- Figueroa 1995: read through the Martin-Dorel et al. citation.
- Gameplay reach of D11, D12, D13 and D15, and whether shipped JKA maps contain brushes or facets that trigger D1 or D11: not tested.
