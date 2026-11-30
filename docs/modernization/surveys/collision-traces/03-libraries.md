# 03 - Libraries for the collision rewrite: acceleration structures and query libraries

Survey date: 2026-11-29. Every repository fact (licence file, latest tag and its date, last commit, issue count, size) was read on that date from the project's own repository: GitHub's REST API for licence/size/issues, the `releases.atom`, `tags.atom` and `commits/<branch>.atom` feeds for dates, and `raw.githubusercontent.com` / `codeload.github.com` for files. Source labels: **[P]** primary (the project's own repository or documentation), **[S]** secondary (another organisation's documentation, Wikipedia, licence bodies' pages about third parties), **[C]** community (forums, blogs, third-party sites, search-engine summaries).

How candidates were found (no list from memory): GitHub search results for BVH libraries; the curated lists zalo/awesome-collision-detection, brandonhimpfen/awesome-game-physics, Caerind/AwesomeCppGameDev, wghou/awesome-physics-engine, Gforcex/OpenGraphic Physics.md, tapirgames' list [C]; vcpkg port pages [S]; Wikipedia's BIH article and its links [S]; engines' code (Godot, jMonkeyEngine, DarkPlaces) [P]; NVIDIA Warp's issue on cuBQL [S]. Two candidates came from these searches rather than from the brief: **Box3D** (Erin Catto, first release 2026-06-30) and **DarkPlaces' BIH** (a Bounding Interval Hierarchy over Quake 3 brushes and patch triangles, in a GPL engine, public-domain core).

---

## 1. Rules applied

### 1.1 Licence compatibility with GPL version 2 only

From the FSF's list (https://www.gnu.org/licenses/license-list.en.html) [P for the licence verdicts]:

| licence | FSF verdict (quoted or condensed) | GPL v2-only project |
|---|---|---|
| Expat ("MIT") | "lax, permissive non-copyleft free software license, compatible with the GNU GPL" | yes |
| Modified BSD (3-clause), FreeBSD (2-clause) | "compatible with the GNU GPL" | yes |
| zlib | "a free software license, and compatible with the GPL" | yes |
| Boost Software License 1.0 | "compatible with the GNU GPL" | yes |
| Apache 2.0 | "compatible with version 3 of the GNU GPL. Please note that this license is not compatible with GPL version 2, because it has some requirements that are not in that GPL version. These include certain patent termination and indemnification provisions." | **no** |
| MPL 2.0 | "Section 3.3 provides indirect compatibility between this license and the GNU GPL version 2.0, the GNU LGPL version 2.1, the GNU AGPL version 3, and all later versions"; the MPL files must stay available under the MPL too; void if a file carries the "Incompatible With Secondary Licenses" notice | yes, with that condition |
| GPL v3 or later | needs GPL v3 | **no** |
| Public domain dedication | no licence conditions | yes |

The Apache Software Foundation agrees: "the FSF has never considered the Apache License to be compatible with GPL version 2" (https://www.apache.org/licenses/GPL-compatibility.html) [S].

### 1.2 Floating point

The project compiles with `-ffp-contract=off` and `/fp:precise`. Three ways a vendored library can still produce fused multiply-adds, all found in candidates below:

1. **A pragma inside the library.** Clang's manual: "pragmas will be ignored with `-ffp-contract=fast`" and `on` fuses "unless dictated by pragmas"; it does not say `off` overrides a pragma, so a `#pragma STDC FP_CONTRACT ON` inside a library function is expected to re-enable fusion in that function (https://clang.llvm.org/docs/UsersManual.html, https://clang.llvm.org/docs/LanguageExtensions.html) [S]. To confirm by disassembly in the proof of concept. MSVC: since Visual Studio 2022 17.0, `/fp:precise` makes no contractions by default, and `#pragma fp_contract(on)` turns them back on (https://learn.microsoft.com/en-us/cpp/preprocessor/fp-contract, https://devblogs.microsoft.com/cppblog/the-fpcontract-flag-and-changes-to-fp-modes-in-vs2022/) [S].
2. **`fmaf`/`std::fma` selected by `FP_FAST_FMAF`.** That macro reports a fast hardware fused `fmaf`; it is expected on arm64 (glibc derives it from the compiler's `__FP_FAST_FMAF`) and absent on an x86-64 SSE2 build. To verify per compiler.
3. **Intrinsics** (`vfmaq_f32` on NEON, `_mm_fmadd_ps` on AVX2/FMA3).

On the project's x86-64 baseline (SSE2, no `-mfma`, no `/arch:AVX2`) no FMA instruction can be emitted, so all three only bite on arm64, or on x86-64 if a higher ISA is ever enabled.

### 1.3 What "a BVH that does not change results" requires

A hierarchy used only for culling leaves the exact brush/patch narrow phase's results identical if, and only if:

- **Culling is conservative**: a node test may accept extra candidates but must never reject one the narrow phase would hit. Node bounds must be expanded by the trace's box extents plus the narrow phase's own epsilons (the Quake 3 code backs off by `SURFACE_CLIP_EPSILON`), and node tests must not use fused arithmetic that could round a borderline node out on one platform only.
- **Merging is order-independent.** It is not, today: `CM_TraceThroughBrush` keeps a new hit only when `enterFrac < trace.fraction` (strict), so at equal fractions the brush tested first supplies `plane`, `surfaceFlags` and `contents` (`src/codemp/qcommon/cm_trace.cpp:578`, `src/codemp/qcommon/cm_patch.cpp:1511`; the same in `src/code/qcommon/cm_trace.cpp:463`). The BSP walk order decides today; a BVH walks in another order. A tie-break key (for example the brush number, or a key that reproduces the BSP leaf order) is needed whatever library is chosen, or reported planes on exact ties will differ from 1.01.

### 1.4 Skinned characters: what already exists

The engine already skins Ghoul2 meshes on the CPU for traces: `G2_TransformModel` (`src/codemp/rd-vanilla/G2_misc.cpp:476`, `src/codemp/rd-dedicated/G2_misc.cpp:476`, `src/code/rd-vanilla/G2_misc.cpp:502`), then tests every triangle of each surface in turn (`G2_TracePolys`, `G2_misc.cpp:938` in both MP renderers). A hierarchy over the skinned triangles would replace that loop; the skinning itself does not need a library (section 5).

---

## 2. Part A: hierarchy libraries (our own exact narrow phase stays)

### 2.1 madmann91/bvh (v2)

- Repository: https://github.com/madmann91/bvh [P]. Licence: MIT, `LICENSE.txt`, "Copyright 2022 Arsène Pérard-Gayot". GPL v2-only: yes.
- Version: "2nd version of this library" (README), CMake `project(bvh VERSION 2.0)`; **no GitHub releases or tags**, so pin a commit. Last commit 2026-10-16 ("Allow customizing the installation directory"); 7 open issues; 1,181 stars.
- Size: `src/bvh/v2` is 3,188 lines, 114 KB (counted from the master tarball).
- Language: C++20 (`std::span`), header-only, depends only on the standard library (its own `std::thread` pool); optional C API (`-DBVH_BUILD_C_API=ON`); CMake ≥ 3.21.
- Builders (README): sweeping SAH (high quality, single-threaded), binned SAH after Wald, mini-tree builder (multithreaded, after Ganestam et al.), parallel reinsertion optimizer (Meister and Bittner). Builds from arrays of bounding boxes and centres (`DefaultBuilder<Node>::build(thread_pool, bboxes, centers, config)`, `test/simple_example.cpp:52`), so a leaf can be a brush, a patch facet or an entity.
- Layout: binary nodes holding `std::array<T, Dim*2> bounds` and an index (`node.h`). No wide or quantized nodes. Any dimension and scalar type (2D, 3D, float, double).
- Queries: `intersect<IsAnyHit, IsRobust>(ray, ...)` (robust variant after Ize), and the generic `traverse_top_down<IsAnyHit>(start, stack, leaf_fn, inner_fn)` (`bvh.h:64`): the caller supplies the inner-node test and the leaf callback, so a swept box, swept capsule or overlap test is ours, written with plain arithmetic. Ray-sphere and ray-triangle helpers. Serialization.
- Refit: `refit(leaf_fn)`, bottom-up (`bvh.h:212`).
- SIMD: none, portable code (works the same on SSE2 x86-64 and arm64).
- FMA: `fast_mul_add` (`utils.h`) returns `std::fma` when `FP_FAST_FMAF` is defined, otherwise enables contraction with a clang pragma, and on MSVC wraps itself in `float_control(precise, off)` + `fp_contract(on)`. It is used by `Node::intersect_fast` only (`node.h:85-86`). Our own `inner_fn` avoids it.
- Determinism: not documented. The mini-tree builder is multithreaded; whether its tree is the same from run to run was not checked. Use the single-threaded sweep or binned builder, or build at map load with a fixed configuration and test tree equality across platforms.
- Benchmarks: README chart against Embree, Fast-BVH and nanort (no table).

### 2.2 Box3D's dynamic tree (`b3DynamicTree`)

- Repository: https://github.com/erincatto/box3d [P]. Licence: MIT, "Copyright (c) 2026 Erin Catto". GPL v2-only: yes.
- Version: v0.1.0, "Initial Release", 2026-06-30 (tag `v0.1.0`). Last commit 2026-11-25; 22 open issues; 6,823 stars. Announced on box2d.org on 2026-06-29 per Wikipedia [S].
- Size (v0.1.0): `src/` 57,624 lines (1.72 MB), `include/` 7,142 lines; `src/dynamic_tree.c` 2,189 lines; it includes `aabb.h`, `core.h`, `simd.h`, `joint.h` and the public `collision.h`, `constants.h`, `math_functions.h`, so extracting the tree alone means a small fork of those headers.
- Language: portable C17 (samples C++20); "Box3D only supports 64-bit desktop platforms"; no dependency beyond the C runtime and `libm`.
- Tree (docs/collision.md): binary tree of AABBs with a 64-bit `userData` per leaf; insertion by a greedy SAH sibling choice (`dynamic_tree.c:151`); `b3DynamicTree_Rebuild` with a binned SAH partition after Wald (`dynamic_tree.c:1643`); `CreateProxy`, `MoveProxy`, `EnlargeProxy`, `DestroyProxy`; save/load.
- Queries with a callback per leaf: `b3DynamicTree_Query` (AABB overlap), `QueryClosest` (point), `RayCast` (callback returns the new max fraction, 0 stops), and **`BoxCast`**: "The tree sweeps the AABB in `boxCastInput`; the caller folds the cast shape's radius (and any world origin) into that box. The callback then does the precise narrow-phase cast against each leaf" (docs/collision.md; code at `dynamic_tree.c:1363`). This is exactly the swept-box culling a Quake 3 trace needs, for static brushes and for moving entities in the same API. Category bits filter per node.
- SIMD: v0.1.0 selects SSE2, NEON (aarch64) or none, width 4 (`src/core.h:51-71`). Current main adds an 8-wide AVX2 path compiled per file (`wide8.c` with `/arch:AVX2` on MSVC, target attributes on clang/GCC) with `BOX3D_DISABLE_AVX2`; `BOX3D_DISABLE_SIMD` turns all SIMD off.
- FMA and determinism: the top CMake file adds `-ffp-contract=off` (and `/clang:-ffp-contract=off` for clang-cl) under the comment "Deterministic math", citing https://box2d.org/posts/2024/08/determinism/. FAQ: "Box3D is also deterministic under multithreading", "Box3D inherits cross-platform determinism from its design: floating-point contraction is disabled (`-ffp-contract=off`) and IEEE 754 arithmetic is relied upon consistently"; no rollback determinism. The Box2D post explains the method (FMA disabled, no fast-math, own `sin`/`cos`/`atan2`, tested on x64 and ARM with MSVC, GCC, clang) [P].
- Benchmarks: none published for the tree.

### 2.3 tinybvh

- Repository: https://github.com/jbikker/tinybvh [P]. Licence: MIT, "Copyright (c) 2024 Jacco Bikker". GPL v2-only: yes.
- Version: 1.9.2 (README; `TINY_BVH_VERSION_MAJOR/MINOR/SUB` 1/9/2 in `tiny_bvh.h`); **no GitHub releases or tags**. Last commit 2026-11-20; 12 open issues; repository 670 MB (images and models), library ≈ 778 KB of headers: `tiny_bvh.h` 15.9 KB, `tiny_bvh_base.h` 535 KB, `tiny_bvh_x86_float.h` 148 KB, `tiny_bvh_arm_float.h` 40 KB, two double-precision kernels 17 and 22 KB.
- Language: "C++14 / Sane C++", C++17 for threading; C99 API (`tiny_bvh_c.h`); no dependencies.
- Builders: Bonsai mini-trees (default), Bonsai HQ with spatial splits, binned SAH (AVX on x86, NEON on ARM), SBVH, a scalar reference binned SAH (`useSIMDifavailable = false`), pre-splitting, full-sweep SAH, H-PLOC. `BuildAABB(aabbs, primCount)` builds over arbitrary boxes.
- Layouts: `BVH` (32-byte nodes: `aabbMin, leftFirst, aabbMax, triCount`, `tiny_bvh_base.h:919`), `BVH_Verbose`, `MBVH<M>`, `BVH4_CPU` (AVX2/NEON, "the fastest option on CPU"), `BVH8_CPU`, GPU and AMD hardware formats, double precision.
- Queries: closest-hit ray, occlusion ray, ray bundles, `IntersectSphere(pos, r)` (a boolean sphere overlap), custom geometry through an AABB callback plus `customIntersect`/`customIsOccluded` (rays only). **No swept box, capsule or AABB-overlap API**: we would walk `bvhNode[]`/`primIdx[]` ourselves.
- Refit: `Refit()`, "much faster than a rebuild"; not for trees with spatial splits (`isRefittable()`); `Optimize()` reinsertion.
- SIMD: on x86-64 the full SIMD path needs `__AVX2__` and FMA; without them the header defines `TINYBVH_NO_SIMD` and uses scalar code ("SSE / AVX subsets above still apply"); on MSVC `BVH_USESSE` is defined on every x64 build (`tiny_bvh.h:319`). Whether those SSE paths use instructions beyond SSE2 was not checked. NEON kernels on aarch64.
- FMA: `tinybvh_fma` (`tiny_bvh_base.h:237`) calls `fmaf` when `FP_FAST_FMAF` is defined, else turns on `STDC FP_CONTRACT ON` under clang; NEON kernels call `vfmaq_f32` (e.g. `tiny_bvh_arm_float.h:551-556`, ray/box slabs and triangle tests); AVX2 kernels call `_mm_fmadd_ps` (24 uses in `tiny_bvh_x86_float.h`). On the SSE2 baseline the x86-64 build runs scalar code while arm64 runs fused NEON code: not bit-identical traversal, and the SIMD and scalar builders may not give the same tree.
- Determinism: not documented.
- Benchmarks: README charts against Embree and madmann91 ("cautiously presented as 'preliminary'", from `tiny_bvh_benchmark.cpp`); no table. Users listed: Remedy Northlight, SideFX Houdini, TrenchBroomBFG.

### 2.4 DarkPlaces' BIH (Bounding Interval Hierarchy over Quake 3 brushes)

- Code: https://github.com/DarkPlacesEngine/darkplaces, `bih.h`, `bih.c` [P]. Last commit 2026-11-05.
- Licence: `bih.h`/`bih.c`: "This code written in 2010 by Ashley Rose Hale (LadyHavoc) ... and placed into public domain", "Based on ... vrst02_boxtree.pdf" (Zachmann, VRST 2002). The trace code that uses it, `model_brush.c`, is "GPL ... either version 2 of the License, or (at your option) any later version" (the repository's `COPYING` is GPL v2). Both usable in a GPL v2-only project.
- Size: `bih.c` 6.5 KB, `bih.h` 2.6 KB. C.
- Design: leaves are typed `BIH_BRUSH`, `BIH_COLLISIONTRIANGLE`, `BIH_RENDERTRIANGLE` and carry their AABB plus brush/triangle/surface indices; nodes are split X/Y/Z (BIH style, with `frontmin`/`backmax` intervals) or `BIH_UNORDERED` groups of up to 8 leaves; `BIH_Build(...)` and `BIH_GetTriangleListForBox(...)`.
- Use: `Mod_MakeCollisionBIH`, `Mod_CollisionBIH_TraceLine`, `..._TraceBrush`, `..._TraceBox`, `..._TracePoint` (`model_brush.c:6791-7412`) replace the BSP walk for Quake 3 maps' brushes and curve facets. A forum post on the 2010-04-08 release: "a new Bounding Interval Hierarchy collision culling system to improve server performance on Q3BSP maps (mod_collision_bih cvar is on by default)" [C, via search summary]; the cvar text in `model_brush.c`: "enables use of generated Bounding Interval Hierarchy tree instead of compiled bsp tree in collision code" [P].
- No refit, no SIMD, no FMA. Builder: split by axis (no SAH). Determinism: not documented; plain C on floats.
- Why it matters: a working precedent of this exact replacement (Q3 brushes and patch facets, server-side box traces), small enough to read in an hour; not a maintained library.

### 2.5 Bullet's hierarchies (btQuantizedBvh, btOptimizedBvh, btDbvt, btGImpactBvh)

- Repository: https://github.com/bulletphysics/bullet3 [P]. Licence (`LICENSE.txt`): "zlib license, except for the files under 'Extras' and examples/ThirdPartyLibs". GPL v2-only: yes for `src/`.
- Version: last tag 3.24 (2022-04-26) and PyBullet 3.2.5 (2023-01-27); the source says `BT_BULLET_VERSION 326`. Last commit 2026-10-09 (README, pyproject); 444 open issues; repository 297 MB.
- `btQuantizedBvh` (`src/BulletCollision/BroadphaseCollision/btQuantizedBvh.h`): 16-byte quantized nodes (44 bytes unquantized); `reportAabbOverlappingNodex`, `reportRayOverlappingNodex` and **`reportBoxCastOverlappingNodex(callback, raySource, rayTarget, aabbMin, aabbMax)`**, each calling a `btNodeOverlapCallback` per leaf.
- `btOptimizedBvh::refit` / `refitPartial` (triangle meshes whose vertices moved).
- `btDbvt` (dynamic tree): `collideTV`, `collideTT`, `rayTest`/`rayTestInternal`, `update(leaf, volume, velocity, margin)`, `optimizeIncremental`, `optimizeTopDown`.
- `btGImpactBvh`: "stackless refit", `update()`, `boxQuery`, `rayQuery` (for deforming meshes).
- SIMD (`LinearMath/btScalar.h`): SSE only on MSVC x86/x64 without clang, and on Apple x86; NEON only on Apple clang when `__ARM_NEON__` is defined; everything else scalar.
- Determinism: no cross-platform statement found.
- Tied to `btVector3`/`btAlignedObjectArray`; extracting means taking LinearMath too.

### 2.6 PhysX 5 `PxBVH` (only version 5.10.0 and earlier)

- Repository: https://github.com/NVIDIA-Omniverse/PhysX [P].
- **Licence trap**: `physx/CHANGELOG.md`, v5.11.0, "Changed": "PhysX SDK public source code is now licensed under the Apache License 2.0." Current main is 5.13.0 (`physx/version.txt` 5.13.0.ae352bf5) with `physx/LICENSE.md` = Apache 2.0, while the repository root `LICENSE.md` still shows BSD 3-Clause (which is what GitHub's licence badge reports). At tags `ovphysx-0.5.11` (PhysX 5.10.0) and `110.1-omni-and-physx-5.9.0` (5.9.0) `physx/README.md` carries the BSD 3-clause text. So: **5.10.0 and earlier BSD-3 (compatible); 5.11.0 and later Apache 2.0 (not compatible)**. Pinning 5.10.0 freezes the library: no later fix can be taken.
- Platforms (5.10.0 CHANGELOG and Linux readme): Windows 10+ 64-bit; Linux x86-64 (Clang, GCC); Linux aarch64 (GCC only); **no macOS**. GPU binaries are downloaded by packman; CPU-only presets exist.
- `PxBVH` (`physx/include/geometry/PxBVH.h` at 5.10.0): `raycast`, `sweep(geometry, pose, dir, maxDist, cb)`, `overlap(geometry or bounds, cb)`, `cull(planes)`, a `TraversalCallback` with `visitNode(bounds)` and `reportLeaf(nbPrims, prims)`, `refit()`, `partialRefit()`; `PxTriangleMesh::getVerticesForModification()` + `refitBVH()`.
- Determinism: `PxSceneFlag::eENABLE_ENHANCED_DETERMINISM` (simulation, same platform); no cross-platform statement found.

### 2.7 Smaller or narrower hierarchy candidates

| candidate | facts [P] | verdict |
|---|---|---|
| nanort, https://github.com/lighttransport/nanort | MIT; single header 82 KB; C++03 (C++11 threads optional); no tags; last commit 2024-11-10; binned SAH, robust traversal (Ize), watertight triangles, custom geometry and intersector, double precision; rays only; no refit; no SIMD | rays only, stale |
| lohedges/aabbcc, https://github.com/lohedges/aabbcc | zlib, "Copyright (c) 2009 Erin Catto ... 2016 Lester Hedges"; dynamic AABB tree, periodic boxes; last commit 2021-01-02 | superseded by Box3D's tree |
| Godot `core/math/bvh.h` (lawnjelly) and `core/math/dynamic_bvh.h` (Bullet-derived), https://github.com/godotengine/godot | MIT (with Bullet's zlib notice in `dynamic_bvh.h`); 4.7.2-stable 2026-08-22 | engine-internal, needs Godot's core types |
| Geometric Tools `BVTree`, `AlignedBoxTreeOfTriangles`, https://github.com/davideberly/GeometricTools | BSL-1.0; GTE-version-8.4 2026-11-14; header-only; median split into a balanced tree; line, ray and segment queries only | reference, no box sweep |
| OPCODE 1.3 (Pierre Terdiman), mirrors e.g. https://github.com/nitrocaster/OPCODE (2014, no licence file), copy in ODE | manual (http://www.codercorner.com/OpcodeUserManual.pdf) FAQ: "The library is free. No GPL or LGPL, you can do whatever you want with the code."; quantized AABB trees, refit, sphere/AABB/OBB/LSS queries | no formal licence text, unmaintained |
| brandonpelfrey/Fast-BVH | MIT; last commit 2020-04-07; "requires SSE" | stale |
| IngInx747/NBVH | MIT; header-only N-d BVH; 1 star; 2026-10-24 | immature |
| jMonkeyEngine `com.jme3.collision.bih` | BSD-3; Java; BIH after Wächter and Keller | reference only |

### 2.8 Excluded from part A

| candidate | reason [P unless noted] |
|---|---|
| Intel Embree 4.5.0 (2026-11-19), https://github.com/RenderKit/embree | Apache 2.0 (`LICENSE.txt`). Technically strong: SSE2 to AVX-512, ARM on Linux/macOS (Windows ARM experimental), user geometry, `rtcPointQuery`, `rtcCollide` |
| PhysX ≥ 5.11.0 | Apache 2.0 (above) |
| CGAL AABB_tree | `AABB_tree/package_info/AABB_tree/license.txt`: "GPL (v3 or later)" |
| NVIDIA cuBQL | Apache 2.0, CUDA; Warp's integration says "cuBQL is not available on CPU" [S] |
| AMD HIPRT | GPU only (HIP); licence file not found at the root, GitHub reports NOASSERTION; not pursued |
| libigl `AABB` | core MPL-2.0 (compatible through section 3.3) but the repository also holds a GPL-3 part and needs Eigen; geometry-processing tool, no sweeps checked |

---

## 3. Part B: full collision/physics libraries with a query layer

### 3.1 Jolt Physics

- Repository: https://github.com/jrouwe/JoltPhysics [P]. Licence: MIT, "Copyright 2021 Jorrit Rouwe". GPL v2-only: yes.
- Version: 5.7.0 (2026-11-14); previous 5.6.0 (2026-07-11), 5.5.0 (2025-12-28). Last commit 2026-11-29; 12 open issues; 12,558 stars. Repository 32 MB; `Jolt/` 114,508 lines (4.3 MB), of which `Physics/Collision` 26,896, `Geometry` 7,503, `AABBTree` 1,537 (5.7.0 tarball). vcpkg port `joltphysics` exists; a third party notes the port builds without cross-platform determinism [C].
- Language and build: C++17; Visual Studio 2022+, Clang 16+, GCC 12+; STL only; no RTTI, no exceptions; CMake.
- CPU: "On x86/x64 the minimal requirements are SSE2", optional SSE4.1/4.2/AVX/AVX2/AVX-512; NEON on ARM64. Platforms include Windows x64/ARM64, Linux x64/ARM64, macOS x64/ARM64.
- **Determinism (Architecture.md, "Deterministic Simulation")**: same binary gives the same simulation; with the CMake option `CROSS_PLATFORM_DETERMINISTIC` ("approximately 8% slower") the result is the same regardless of compiler (MSVC, clang, gcc, emscripten), configuration, OS, architecture (x86, ARM, RISC-V, PowerPC, LoongArch) and word size. Verified with every build on, among others, "Windows MSVC x86 64-bit with AVX2", "Windows MSVC x86 32-bit with SSE2", "macOS clang ARM 64-bit with NEON", "Linux clang ARM 64-bit with NEON", "Linux gcc x86 64-bit with AVX2", "Linux gcc ARM 64-bit with NEON". Caveats: same source and same defines everywhere; "Broadphase queries (BroadPhaseQuery) are NOT deterministic" (fattened bounds updated from several threads; the doc gives a workaround); "Narrowphase queries (NarrowPhaseQuery) will return consistent results, but the order in which the results are received can change".
- FMA: `Jolt/Core/Core.h` turns `JPH_USE_FMADD` on with `__FMA__`, `__AVX2__` or `__ARM_FEATURE_FMA` only when `JPH_CROSS_PLATFORM_DETERMINISTIC` is not defined ("FMA is not compatible with cross platform determinism"); `Build/CMakeLists.txt` uses `/fp:precise` on MSVC when deterministic (`/fp:fast` otherwise) and `-ffp-contract=off` on GCC/clang when deterministic.
- Queries: "Casting a ray: BroadPhaseQuery::CastRay, NarrowPhaseQuery::CastRay, TransformedShape::CastRay, Shape::CastRay"; "Colliding a shape ... NarrowPhaseQuery::CollideShape"; "Casting a shape (sweeping it from a start to an end position ...): NarrowPhaseQuery::CastShape"; "Checking if a shape contains a point: ... CollidePoint". Doc warning: "Ray casts against triangle meshes can miss when a ray passes exactly along an edge shared by two triangles because of floating-point rounding."
- Shapes: `ConvexHullShape` ("defined by a set of points"), box, capsule, sphere, triangle, `MeshShape` ("mostly used for static geometry"), height field, compounds, custom shapes registered in `CollisionDispatch`. Convex shapes use a convex radius (0 allowed). Active-edge tracking against ghost collisions in meshes.
- Structures: broad phase = "quad tree" per broad-phase layer; `MeshShape` = `AABBTreeBuilder` (SAH cost, default 16 triangles per leaf) encoded as `NodeCodecQuadTreeHalfFloat` (4-wide nodes, half-float bounds) and `TriangleCodecIndexed8BitPackSOA4Flags`. No refit API in the headers (grep for "refit" in `Jolt/**/*.h`: none), so a skinned mesh would be rebuilt as a new `MeshShape`, or handled by a custom shape.
- Benchmarks: GDC 2022 talk on Horizon Forbidden West (slides linked from the README); no query benchmarks against the Quake 3 style workload.

### 3.2 Box3D (full engine)

Facts as in 2.2. Queries and shapes (docs/collision.md) [P]:

- Shapes: spheres, capsules, convex hulls (`b3CreateHull(points, count, maxVertexCount)` or `b3MakeBoxHull`), triangle meshes and height fields ("only valid on static bodies"), static compounds.
- `b3CreateHull` "returns `NULL` on degenerate input": "a hull that is too thin, meaning thinner than the larger of the linear slop (5 mm by default)", or more than `B3_MAX_HULL_VERTICES`/`FACES`/`EDGES`. The tolerances assume metres; Quake units would need scaling or retuned constants.
- Per-shape `b3RayCast*`, `b3ShapeCast*` (a proxy of points plus a radius: "a sphere is a single point with a non-zero radius; a capsule is two points with a radius; a box is eight points with zero radius"), `b3Overlap*`, `b3ShapeDistance` (GJK), `b3TimeOfImpact`; world queries `b3World_CastRay`, `b3World_CastRayClosest`, `b3World_OverlapAABB`, `b3World_OverlapShape`; character mover. Caution in the doc: "No hit will register if the ray starts inside a convex shape".
- Determinism and FMA: 2.2.
- Maturity: first release five months old (v0.1.0); API stability not promised.

### 3.3 Bullet 3

Facts as in 2.5, plus: `btCollisionWorld::rayTest`, `convexSweepTest` (box, capsule, convex hull), `contactTest`; `btConvexHullShape` from points; `btGeometryUtil::getVerticesFromPlaneEquations` (plane set to vertices, `LinearMath/btGeometryUtil.h:27`), useful whatever library takes brushes as point hulls. No documented cross-platform determinism; release cadence stopped in 2022.

### 3.4 PhysX 5.10.0 (BSD) as a full library

Facts as in 2.6. `PxBVH::sweep` and `overlap` take any `PxGeometry` (the list of geometry types was not re-read in this pass). Against it: frozen at 5.10.0 by the licence change, no macOS, Linux aarch64 tested with GCC only, large SDK with a packman-driven build, no cross-platform determinism statement.

### 3.5 Other full libraries

| library | facts [P] | fit |
|---|---|---|
| ReactPhysics3D, https://github.com/DanielChappuis/reactphysics3d | zlib; v0.10.2 (2024-10-11); last commit 2025-01-09; 93 open issues; C++, "No external libraries (do not use STL containers)"; shapes sphere, box, capsule, convex mesh, static concave mesh, height field; dynamic AABB tree; SAT/GJK; **ray casting only** in the feature list (no shape cast) | no box/capsule sweep |
| Newton Dynamics, https://github.com/JulioJerez/newton-dynamics (the MADEAPPS repository says it "has been discontinued") | zlib (`LICENSE`: "Newton zlib license"); tag "v4,03" 2026-01-13; last commit 2026-11-27; repository 2.4 GB; "Newton Core does not have any third party dependencies"; queries and determinism not verified in this pass | possible, unverified |
| ODE, https://github.com/odedevs/ode (Bitbucket README: "The project has moved to odedevs/ode at GitHub") | "EITHER: The GNU Lesser General Public License version 2.1 or any later. The BSD-style License" (the BSD option suffices); 0.16.6 (2025-01-16); last commit 2026-11-23; trimeshes through bundled OPCODE or GIMPACT; sweep queries not verified | old design |
| qu3e, https://github.com/RandyGaul/qu3e | zlib; **archived** (last commit 2021-05-09); "only box collision is supported"; ray cast, AABB and point queries; dynamic AABB tree | no |
| FCL, https://github.com/flexible-collision-library/fcl | BSD (Willow Garage 3-clause text); 0.7.0 (2021-09-10); last commit 2026-10-21; 248 open issues; needs Eigen3 and libccd, octomap optional; `FCL_USE_X64_SSE`; `BVHModel` with `beginUpdateModel`/`updateVertex`/`endUpdateModel(refit, bottomup)`; continuous collision with motions `CCDM_TRANS`, `CCDM_LINEAR`, `CCDM_SCREW`, `CCDM_SPLINE` and solvers naive, conservative advancement, ray shooting, polynomial | robotics, heavy dependencies |
| coal (formerly HPP-FCL), https://github.com/coal-library/coal | BSD (same text, CNRS/INRIA added); v3.0.4 (2026-06-29); last commit 2026-11-27; C++17; requires Eigen3, Boost (serialization, filesystem) and assimp; own GJK/EPA; capsules, height fields; contact patches | robotics, heavier still |
| libccd, https://github.com/danfis/libccd | BSD-3; v2.1 (2018-12-22), last code commit the same day; C; GJK, EPA, MPR between two convex shapes; no hierarchy, no sweep | narrow-phase helper only |
| Geometric Tools (GTE) | BSL-1.0 (CMake files MIT); 8.4 (2026-11-14); header-only `GTMathematics`, C++14; hundreds of `Intr*`/`Dist*` queries (segment/ray vs aligned box, capsule vs capsule, halfspace vs capsule...), `ConvexHull3`, exact arithmetic `BSNumber`/`BSRational` | reference and exact-arithmetic test oracle, not a query layer |
| Godot Physics 3D, `modules/godot_physics_3d` | MIT; Jolt is the default 3D engine for new projects since Godot 4.6 (https://godotengine.org/releases/4.6) [P]; `cast_motion` finds the contact by 8 bisection steps ("steps should be customizable..", `godot_space_3d.cpp`) | approximate sweeps, not worth borrowing |
| Project Chrono, https://github.com/projectchrono/chrono | BSD-3; 11.0.0-beta.2 (2026-11-25); multiphysics, 1 GB repository | out of scope |
| DirectXMath `DirectXCollision.h`, https://github.com/microsoft/DirectXMath | MIT; 3.22 (`DIRECTX_MATH_VERSION 322`), "June 2026" release 2026-07-15; bounding sphere/box/oriented box/frustum tests (ray, triangle, volumes); no hierarchy, no sweep; SSE2 or NEON; FMA3 turned on automatically with `__AVX2__`; `XMVectorMultiplyAdd` is `vfmaq_f32` on ARM64 (fused) | primitives only, fused on ARM64 |
| Box2D v3, https://github.com/erincatto/box2d | MIT; v3.2.0 (2026-10-19); 2D only; its 3D counterpart is Box3D (3.2) | n/a |

### 3.6 Rust and C# references only

| project | licence [P] | note |
|---|---|---|
| parry (dimforge), v0.31.1 | Apache 2.0 (`LICENSE`) | not compatible; reference only |
| rapier (dimforge), v0.36.1 | Apache 2.0 | `enhanced-determinism` feature: cross-platform determinism on IEEE 754-2008 targets, not combinable with `simd8` (https://rapier.rs/docs/user_guides/rust/getting_started/) [P]; a Godot-Rapier PR title says it "does not guarantee cross-platform determinism for 3D" [C] |
| obvhs (DGriffin91) | MIT OR Apache 2.0 | PLOC BVH2 builder with reinsertion and pre-splits; MIT option compatible (Rust) |
| svenstaro/bvh | MIT | SAH BVH in Rust |
| ploc-bvh, rtbvh | MIT OR Apache 2.0; Apache 2.0 | |
| BEPUphysics v2, v2.5.0-beta.33 | Apache 2.0, C# | reference only |

Not found: "bounce" (irlanrobson/bounce) returns 404 on GitHub.

---

## 4. Comparison table

Sizes: lines counted by me where a tarball was downloaded, else the repository size from GitHub's API (which includes assets and history).

| library | licence | GPL v2-only? | queries | SIMD / arm64 | determinism | build / refit | maintenance | size |
|---|---|---|---|---|---|---|---|---|
| madmann91/bvh v2 | MIT | yes | ray; generic top-down traversal with user node and leaf callbacks (any sweep/overlap) | none (portable) | not documented; avoid threaded builder and `intersect_fast` (contraction) | sweep SAH, binned SAH, mini-tree (threads), reinsertion / `refit()` | no tags; last commit 2026-10-16 | 3.2 k lines, 114 KB |
| Box3D `b3DynamicTree` | MIT | yes | AABB overlap, closest point, ray, **box cast**, callbacks per leaf | SSE2/NEON (v0.1.0); AVX2 per file on main | built with `-ffp-contract=off`; FAQ claims cross-platform | SAH insertion, binned SAH rebuild / move per proxy | v0.1.0 2026-06-30; active | tree 2.2 k lines; engine 65 k |
| tinybvh 1.9.2 | MIT | yes | ray, occlusion, sphere overlap, custom ray callbacks | AVX2+FMA or scalar on x86-64; NEON with `vfmaq_f32` | not documented; fused paths on arm64 | many (Bonsai, SBVH, H-PLOC...) / `Refit()` | no tags; last commit 2026-11-20 | ≈ 778 KB headers |
| DarkPlaces BIH | public domain (+ GPL v2+ trace code) | yes | box → leaf list; line, box, brush traces in `model_brush.c` | none | not documented | axis split, unordered groups / no refit | engine active (2026-11-05), BIH unchanged | 9 KB |
| Bullet BVHs | zlib | yes | AABB, ray, **box cast** callbacks; dynamic tree | SSE on MSVC and Apple only; NEON Apple only | none documented | quantized 16-byte nodes / `refit`, `refitPartial`, GImpact refit | last tag 3.24 (2022) | 297 MB repository |
| PhysX `PxBVH` 5.10.0 | BSD-3 (≥ 5.11.0: Apache 2.0) | 5.10.0 only | ray, sweep, overlap, cull, custom traversal | not checked; Linux aarch64 tested with GCC | same-platform only | `refit`, `partialRefit`, mesh `refitBVH` | frozen at 5.10.0 | 195 MB repository |
| nanort | MIT | yes | ray, custom intersector | none | not documented | binned SAH / none | last commit 2024-11-10 | 82 KB |
| Jolt 5.7.0 | MIT | yes | CastRay, CastShape (box, capsule, hull), CollideShape, CollidePoint | SSE2 min; NEON | **documented and CI-tested** with `CROSS_PLATFORM_DETERMINISTIC` (narrow phase; broad-phase order not) | SAH, half-float 4-wide mesh tree / no refit (rebuild) | very active | 114.5 k lines |
| Box3D 0.1.0 | MIT | yes | ray, shape cast (point cloud + radius), overlap, distance, TOI, mover | SSE2/NEON (+AVX2 on main) | FAQ: cross-platform by design | dynamic tree; static meshes | young, active | 65 k lines |
| Bullet 3 | zlib | yes | rayTest, convexSweepTest, contactTest | as above | none documented | btDbvt, quantized BVH, GImpact refit | stalled releases | 297 MB repository |
| PhysX 5.10.0 | BSD-3 | yes (frozen) | raycast, sweep, overlap | not checked; no macOS | same-platform | mesh BVH, `refitBVH` | frozen | 195 MB repository |
| ReactPhysics3D 0.10.2 | zlib | yes | ray, overlap (no shape cast) | not checked | none documented | dynamic AABB tree | last commit 2025-01 | 56 MB repository |
| Newton 4.03 | zlib | yes | not verified | not checked | not verified | not verified | active, moved repository | 2.4 GB repository |
| ODE 0.16.6 | BSD-3 or LGPL-2.1+ | yes | collide, ray; sweeps not verified | not checked | none documented | OPCODE/GIMPACT trimesh | slow | 32 MB repository |
| qu3e 1.01 | zlib | yes | ray, AABB, point; boxes only | none | none | dynamic tree | archived 2021 | 3.7 MB repository |
| FCL 0.7.0 | BSD-3 | yes | collide, distance, continuous collision | Eigen, optional SSE | none | BVHModel refit | last release 2021 | 12 MB repository |
| coal 3.0.4 | BSD-3 | yes | collide, distance, contact patches | Eigen | none | BVHModel | active | 23 MB repository (+ Eigen, Boost, assimp) |
| libccd 2.1 | BSD-3 | yes | GJK/EPA/MPR pairs | none | none | n/a | 2018 | 0.5 MB repository |
| GTE 8.4 | BSL-1.0 | yes | many primitive tests; BVTree line/ray/segment | none | exact arithmetic available | median split / none | active | 58 MB repository |
| DirectXMath 3.22 | MIT | yes | bounding-volume tests | SSE2; NEON fused | fused on ARM64 | n/a | active | 2.7 MB repository |
| Embree 4.5.0 | Apache 2.0 | **no** | ray, point query, collide, user geometry | SSE2-AVX-512, NEON | none | many | active | 281 MB repository |
| parry / rapier | Apache 2.0 | **no** | full | Rust | rapier: opt-in | | active | |

---

## 5. Skinning for collision

- ozz-animation, https://github.com/guillaumeblanc/ozz-animation [P]: MIT ("distributed under the MIT License (MIT)"); 0.17.0 (2026-08-01); runtime needs only C++17. `ozz::geometry::SkinningJob` takes `joint_matrices`, per-vertex joint indices and weights (`influences_count`) and input/output position spans (`skinning_job.h`). SIMD (`simd_math_config.h`): SSE2 up to AVX2, FMA only with `__FMA__`; the NEON block is commented out (`// #define OZZ_SIMD_ARM_NEON`), so arm64 runs the scalar reference code while x86-64 runs SSE: two code paths to keep equal.
- ACL (Animation Compression Library), MIT, 2.1.0 (2023-12-07), and RTM (Realtime Math), MIT, 2.4.0 (2026-11-01), https://github.com/nfrechette/acl, https://github.com/nfrechette/rtm [P]: animation compression and math; no skinning job.
- Conclusion: the engine already computes skinned vertices for traces (`G2_TransformModel`, 1.4). ozz could only replace that inner loop and would bring its own matrix format; it does not help the expensive part (per-triangle brute force in `G2_TracePolys`), which a refit or rebuilt hierarchy addresses.

---

## 6. Ranked shortlist for a proof of concept

### A. Hierarchy only, our exact brush/patch narrow phase

1. **madmann91/bvh**. Smallest complete option: 3.2 k lines, MIT, header-only C++20, no intrinsics; builds from boxes and centres (brushes, facets, entities alike); `traverse_top_down` takes our own node test, so the swept-box and swept-capsule slab tests stay ours and FMA-free; `refit()` for skinned triangles. Risks: no tags (pin a commit); contraction pragmas in its `fast_mul_add` (keep out of our path, or patch); the multithreaded builder's determinism is unknown (use the single-threaded sweep/binned builder and compare trees across platforms); binary nodes only.
2. **Box3D's `b3DynamicTree`**. The only candidate whose tree API already has a swept AABB query with a leaf callback (`b3DynamicTree_BoxCast`), plus AABB and ray queries, insert/move/remove for entities moving every 10 ms, and a binned-SAH rebuild; compiled under `-ffp-contract=off` by design and MIT. Risks: v0.1.0 (June 2026), the tree must be lifted with parts of `core.h`/`aabb.h`/`simd.h`/math, or Box3D vendored whole (65 k lines) for one file.
3. **DarkPlaces' BIH**, as reference or as a starting point to write our own: public domain, 9 KB, already used since 2010 for Quake 3 brushes and patch facets with box traces; its GPL v2+ trace functions show the integration. Risks: 2010 code, axis split without SAH, no refit, no tests.
4. **tinybvh**, if build speed or refit speed dominates: best builders and refit, but traversal is ray-only, fused on arm64 (`vfmaq_f32`, `fmaf`, clang contraction pragma) and scalar on the SSE2 x86-64 baseline; we would write traversal over its `BVH` node array, so it becomes a builder only. Large (≈ 778 KB) and fast-moving.
5. **Bullet's `btQuantizedBvh`/`btDbvt`/`btGImpactBvh`**: box cast with leaf callback, 16-byte quantized nodes, refit; legacy code bound to Bullet's math types and stalled releases.

Not shortlisted for A: PhysX `PxBVH` (good API, but BSD only up to the frozen 5.10.0, no macOS, heavy SDK), Embree (Apache 2.0), nanort (rays only, stale).

### B. Full query library

1. **Jolt Physics** with `CROSS_PLATFORM_DETERMINISTIC`: MIT, SSE2 minimum, NEON, the only candidate with documented and CI-checked cross-platform determinism including Windows MSVC SSE2 and ARM64 clang/GCC; ray cast, box/capsule/hull shape casts, overlaps, point tests; brushes as `ConvexHullShape` from vertices (planes to vertices first, e.g. like Bullet's `getVerticesFromPlaneEquations`). Risks: results are not the Quake 3 plane test (GJK/EPA tolerances, convex radius, and possibly the hull builder's tolerance on near-coplanar faces, to check), tolerances tuned for metres, `MeshShape` cannot be refit (skinned characters rebuilt every step or a custom shape), broad-phase result order not deterministic (documented workaround), 114.5 k lines.
2. **Box3D**: MIT, C17, contraction off by design, ray/shape cast/overlap, character mover, dynamic tree. Risks: five months old, hulls only from point clouds with a 5 mm minimum thickness (metres), meshes static only, no published query benchmarks.
3. **Bullet 3**: complete and zlib, `convexSweepTest` with box/capsule/hull and GImpact refit; no determinism guarantee, SIMD on MSVC/Apple only, releases stopped in 2022.

Not shortlisted for B: PhysX (licence change at 5.11.0, no macOS), ReactPhysics3D (no shape cast), qu3e (boxes only, archived), FCL/coal (robotics focus, Eigen/Boost/assimp), ODE (old design, sweeps not verified), Newton (queries and determinism not verified in this pass), Godot Physics (bisection sweeps).

### Risks common to every option

- **Tie order**: 1.3. Without a tie-break key the reported plane/surface on exact ties changes as soon as the BSP walk is replaced, with any library.
- **Conservative culling**: expand node bounds by the trace extents and the narrow phase's epsilon; write node tests without fused arithmetic; test against the BSP walk on every map (same `trace_t` field by field, as the bit-identical rule requires).
- **FMA hidden in libraries**: pragmas (`STDC FP_CONTRACT ON`, MSVC `fp_contract(on)`), `fmaf` under `FP_FAST_FMAF`, NEON `vfmaq_f32` (tinybvh, DirectXMath, Jolt when not deterministic). Check arm64 disassembly of the traversal in the PoC.
- **B libraries change semantics**: none of them reproduces Quake 3's `startsolid`/`allsolid`, `SURFACE_CLIP_EPSILON` back-off or plane selection; switching to B is a gameplay change, not a refactor.
- **Build and refit cost**: no library publishes numbers for 5 k to 50 k boxes or for a few-thousand-triangle refit at 20 to 100 Hz. The PoC should time: build over the largest map's brushes and facets (single-threaded); refit versus rebuild of one skinned Ghoul2 model per 10 ms step; box-trace time against the current BSP walk on recorded traces.

---

## 7. Sources

### Licence rules
- FSF, Various Licenses and Comments about Them: https://www.gnu.org/licenses/license-list.en.html [P for licence policy]
- Apache Software Foundation, Apache License v2.0 and GPL Compatibility: https://www.apache.org/licenses/GPL-compatibility.html [S]

### Compilers and floating point
- Clang User's Manual, `-ffp-contract`: https://clang.llvm.org/docs/UsersManual.html [S]
- Clang Language Extensions, `#pragma clang fp contract`: https://clang.llvm.org/docs/LanguageExtensions.html [S]
- Microsoft Learn, `fp_contract` pragma: https://learn.microsoft.com/en-us/cpp/preprocessor/fp-contract?view=msvc-170 [S]
- Microsoft Learn, `/fp`: https://learn.microsoft.com/en-us/cpp/build/reference/fp-specify-floating-point-behavior?view=msvc-170 [S]
- C++ Team Blog, The /fp:contract flag and changes to FP modes in VS2022: https://devblogs.microsoft.com/cppblog/the-fpcontract-flag-and-changes-to-fp-modes-in-vs2022/ [S]
- Erin Catto, Determinism (Box2D blog): https://box2d.org/posts/2024/08/determinism/ [P for Box2D/Box3D]

### Part A
- madmann91/bvh: https://github.com/madmann91/bvh (README, LICENSE.txt, CMakeLists.txt, src/bvh/v2/bvh.h, node.h, utils.h, default_builder.h, test/simple_example.cpp; master at commit of 2026-10-16) [P]
- Box3D: https://github.com/erincatto/box3d (README, LICENSE, CMakeLists.txt, src/CMakeLists.txt, src/core.h, src/dynamic_tree.c at v0.1.0 and main, docs/collision.md, docs/faq.md, docs/known_limitations.md); release https://github.com/erincatto/box3d/releases/tag/v0.1.0 [P]; Wikipedia, Box2D: https://en.wikipedia.org/wiki/Box2D [S]
- tinybvh: https://github.com/jbikker/tinybvh (README, LICENSE, tiny_bvh.h, tiny_bvh_base.h, tiny_bvh_x86_float.h, tiny_bvh_arm_float.h; main at 2026-11-20) [P]; manual pages https://jacco.ompf2.com/2025/01/24/tinybvh-manual-basic-use/ and https://jacco.ompf2.com/2025/01/25/tinybvh-manual-advanced/ (not readable during this survey) [P]
- DarkPlaces: https://github.com/DarkPlacesEngine/darkplaces (bih.h, bih.c, model_brush.c, COPYING; master at 2026-11-05) [P]; bih.c history https://gitlab.com/xonotic/darkplaces/blob/713eeec7506784f206266b1f2953212474150f8b/bih.c [P]; release announcement summary via QuakeOne forum http://quakeone.com/forum/quake-help/quake-clients/5528-new-darkplaces-release [C]; DarkPlaces material system https://quake.zone/docs/darkplaces_material_system.pdf [C]
- Bounding interval hierarchy: https://en.wikipedia.org/wiki/Bounding_interval_hierarchy [S]; jMonkeyEngine BIH javadoc https://javadoc.jmonkeyengine.org/v3.6.0-alpha2/com/jme3/collision/bih/package-summary.html [P]; https://github.com/jMonkeyEngine/jmonkeyengine [P]
- Bullet: https://github.com/bulletphysics/bullet3 (LICENSE.txt, README.md, src/LinearMath/btScalar.h, btGeometryUtil.h, src/BulletCollision/BroadphaseCollision/btQuantizedBvh.h, btDbvt.h, CollisionShapes/btOptimizedBvh.h, Gimpact/btGImpactBvh.h; master at 2026-10-09; tag 3.24) [P]
- PhysX: https://github.com/NVIDIA-Omniverse/PhysX (README.md, LICENSE.md, physx/README.md, physx/LICENSE.md, physx/CHANGELOG.md, physx/version.txt on main = 5.13.0; tags ovphysx-0.5.11 = 5.10.0, ovphysx-0.6.4 = 5.11.0, 110.1-omni-and-physx-5.9.0; physx/include/geometry/PxBVH.h and PxTriangleMesh.h and documentation/platformreadme/linux/README_LINUX.md at ovphysx-0.5.11) [P]
- nanort: https://github.com/lighttransport/nanort (README.md, nanort.h on branch release) [P]
- aabbcc: https://github.com/lohedges/aabbcc (LICENSE) [P]
- Godot: https://github.com/godotengine/godot (core/math/bvh.h, core/math/dynamic_bvh.h, modules/godot_physics_3d/godot_space_3d.cpp); commit 3877ed7 https://github.com/godotengine/godot/commit/3877ed73d01bbbf764d0a2756fe6b310ba9dc6f4; Godot 4.6 release https://godotengine.org/releases/4.6/ [P]
- Geometric Tools: https://github.com/davideberly/GeometricTools (README.md, GTE/Mathematics/BVTree.h, AlignedBoxTreeOfTriangles.h; tag GTE-version-8.4) [P]
- OPCODE: http://www.codercorner.com/OpcodeUserManual.pdf, http://www.codercorner.com/Opcode.pdf [P]; mirror https://github.com/nitrocaster/OPCODE [C]
- Fast-BVH: https://github.com/brandonpelfrey/Fast-BVH [P]; NBVH: https://github.com/IngInx747/NBVH [P]
- Embree: https://github.com/RenderKit/embree (README.md, LICENSE.txt; v4.5.0) [P]
- CGAL: https://github.com/CGAL/cgal (AABB_tree/package_info/AABB_tree/license.txt, LICENSE.md) [P]
- cuBQL: https://github.com/NVIDIA/cuBQL [P]; NVIDIA Warp issue 1286 https://github.com/NVIDIA/warp/issues/1286 [S]
- HIPRT: https://github.com/GPUOpen-LibrariesAndSDKs/HIPRT [P]
- libigl: https://github.com/libigl/libigl (LICENSE.MPL2, LICENSE.GPL) [P]

### Part B
- Jolt Physics: https://github.com/jrouwe/JoltPhysics (README.md, LICENSE, Docs/Architecture.md, Build/CMakeLists.txt; v5.7.0 tarball: Jolt/Core/Core.h, Jolt/AABBTree/*) [P]; docs https://jrouwe.github.io/JoltPhysics/ [P]; vcpkg port https://vcpkg.io/en/package/joltphysics.html [S]; KUGE PR noting the vcpkg port's determinism setting https://github.com/kronkorp/KUGE/pull/45 [C]
- ReactPhysics3D: https://github.com/DanielChappuis/reactphysics3d (README.md, LICENSE) [P]
- Newton Dynamics: https://github.com/MADEAPPS/newton-dynamics (README.md, LICENSE) and https://github.com/JulioJerez/newton-dynamics (README.md, "Newton Game Dynamics.md") [P]
- ODE: https://bitbucket.org/odedevs/ode (README.md, tags) and https://github.com/odedevs/ode [P]; https://en.wikipedia.org/wiki/Open_Dynamics_Engine [S]
- qu3e: https://github.com/RandyGaul/qu3e (README.md) [P]
- FCL: https://github.com/flexible-collision-library/fcl (LICENSE, README.md, CMakeLists.txt, include/fcl/geometry/bvh/BVH_model.h, include/fcl/narrowphase/continuous_collision_request.h, include/fcl/common/types.h) [P]
- coal: https://github.com/coal-library/coal (LICENSE, README.md, CMakeLists.txt on devel) [P]
- libccd: https://github.com/danfis/libccd (BSD-LICENSE) [P]
- Project Chrono: https://github.com/projectchrono/chrono [P]
- DirectXMath: https://github.com/microsoft/DirectXMath (Inc/DirectXMath.h, Inc/DirectXCollision.h, Inc/DirectXMathVector.inl) [P]
- Box2D: https://github.com/erincatto/box2d [P]
- parry: https://github.com/dimforge/parry; rapier: https://github.com/dimforge/rapier; rapier docs https://rapier.rs/docs/user_guides/rust/getting_started/ [P]; Godot Rapier blog https://godot.rapier.rs/blog/ [C]; netfox-net issue https://github.com/matelq/netfox-net/issues/54 [C]
- obvhs: https://github.com/DGriffin91/obvhs; svenstaro/bvh: https://github.com/svenstaro/bvh; ploc-bvh: https://github.com/NiseVoid/ploc-bvh; rtbvh: https://github.com/meirbon/rtbvh [P]
- BEPUphysics v2: https://github.com/bepu/bepuphysics2 [P]

### Skinning
- ozz-animation: https://github.com/guillaumeblanc/ozz-animation (README.md, LICENSE.md, include/ozz/base/maths/internal/simd_math_config.h, include/ozz/geometry/runtime/skinning_job.h; release 0.17.0) [P]
- ACL: https://github.com/nfrechette/acl; RTM: https://github.com/nfrechette/rtm [P]

### Candidate discovery
- https://github.com/zalo/awesome-collision-detection, https://github.com/brandonhimpfen/awesome-game-physics, https://github.com/Caerind/AwesomeCppGameDev, https://github.com/wghou/awesome-physics-engine, https://github.com/Gforcex/OpenGraphic/blob/master/Physics.md, https://www.tapirgames.com/blog/open-source-physics-engines [C]
- vcpkg issue for ReactPhysics3D (never added): https://github.com/microsoft/vcpkg/issues/19309 [S]

### Project code read (read-only)
- `src/codemp/qcommon/cm_trace.cpp:578`, `src/codemp/qcommon/cm_patch.cpp:1511`, `src/code/qcommon/cm_trace.cpp:463`, `src/code/qcommon/cm_patch.cpp:1634` (strict `<` tie rule)
- `src/codemp/rd-vanilla/G2_misc.cpp:476,938`, `src/codemp/rd-dedicated/G2_misc.cpp:476,938`, `src/code/rd-vanilla/G2_misc.cpp:502,988` (CPU skinning and brute-force triangle traces)

Not checked in this pass: Newton's and ODE's query lists, Bullet's line count, whether tinybvh's MSVC `BVH_USESSE` paths need more than SSE2, whether madmann91's threaded builder is deterministic, clang's handling of `STDC FP_CONTRACT ON` under `-ffp-contract=off` (to confirm by disassembly), and every build/refit timing (none published for this workload).
