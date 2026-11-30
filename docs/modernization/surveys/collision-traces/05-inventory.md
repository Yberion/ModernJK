# 05. Inventory: BSP collision, traces, Ghoul2 collision, PVS (ModernJK)

Read-only inventory of the current HEAD (the step 15 end commit, 2026-11-29). Every claim cites `file:line`. Paths are relative to `src/`. "MP" = `codemp`, "SP" = `code` (Jedi Academy single player engine, also used by the Jedi Outcast game module `codeJK2/game` through `JK2_MODE`). Items in section 6 are marked "suspected"; those checked again in the code on 30 November 2026 (6.1, 6.2, 6.3, 6.5, 6.6, 6.7, 6.8, 6.14, 6.20) are in section 7 of [../collision-traces.md](../collision-traces.md), 6.20 measured there (section 5.5).

Contents: 1. collision module, 2. entity clipping, 3. Ghoul2 collision, 4. callers, 5. PVS and areas, 6. suspected issues, 7. constraints for a rewrite with identical results, Appendix A (all 477 live call-site lines in the MP game and cgame, generated).

---

## 1. The collision module (`qcommon/cm_*`)

### 1.1 Files

| File | MP lines | SP lines | Content |
|---|---|---|---|
| `cm_local.h` | 231 | 233 | internal structs (`cNode_t`, `cLeaf_t`, `cmodel_t`, `cbrush_t`, `cPatch_t`, `clipMap_t`, `traceWork_t`, `leafList_t`, `sphere_t`) |
| `cm_public.h` | 82 | 81 | public API |
| `cm_load.cpp` | 1056 | 1178 | BSP lump loading, box hull, clip handles, sub-BSPs (misc_bsp) |
| `cm_test.cpp` | 464 | 661 | point leaf, box leaf list, point contents, PVS, area portals |
| `cm_trace.cpp` | 1555 | 1000 | box/point traces, position tests, MP capsules, transformed traces, frustum cull |
| `cm_patch.cpp` / `.h` | 1810 / 99 | 1748 / 97 | curved-patch collision (facets), generation and tests |
| `cm_polylib.cpp` / `.h` | 270 / 56 | 270 / 56 | windings: the patches' generation (`CM_ValidateFacet`, `CM_AddFacetBevels` in both trees) and MP's `CM_DrawDebugSurface` (corrected on 30 November 2026: an earlier version said only the debug drawing) |
| `shared/qcommon/q_collision.h` | 41 | (shared) | constants: `SURFACE_CLIP_EPSILON = 0.125` (a `double`, :32), `MAX_FACETS 1024` (:34), `MAX_PATCH_PLANES 4096` (:35), `SUBDIVIDE_DISTANCE 16` (:36), `PLANE_TRI_EPSILON 0.1`, `WRAP_POINT_EPSILON 0.1`, `MAX_POINTS_ON_WINDING 64`, `MAX_MAP_BOUNDS 65535` |

No terrain/landscape/RMG collision code remains: only `// rwwRMG` comments (35 in codemp) and `CONTENTS_TERRAIN` in the masks (`codemp/game/bg_public.h:1330-1340`). `CM_LerpTag` and `CM_MarkFragments` are declared in `codemp/qcommon/cm_public.h:72,75` but no `cm_tag`/`cm_marks` file exists in `codemp/qcommon` (marks are done by the renderer).

Compiled with `/fp:precise` (MSVC) and `-ffp-contract=off` (GCC/Clang) (`ProjectOptions.cmake:88,92`), so expression order fixes the bits.

### 1.2 Data structures and sizes (64-bit, computed by hand from the declarations)

| Type | Declaration | Fields | Size |
|---|---|---|---|
| `cplane_t` | `shared/qcommon/q_math.h:162-169` | `normal[3]`, `dist`, `planeType_t type` (uint8, :147), `signbits`, `pad[2]` | 20 (static_assert :169) |
| `cNode_t` | MP `cm_local.h:39-42` | `cplane_t* plane`, `int children[2]` (negative = `-1-leaf`) | 16 |
| `cLeaf_t` | MP `cm_local.h:44-53` | `cluster`, `area`, `ptrdiff_t firstLeafBrush`, `numLeafBrushes`, `ptrdiff_t firstLeafSurface`, `numLeafSurfaces` | 40 |
| `cmodel_t` | MP `cm_local.h:55-59` | `mins`, `maxs`, `cLeaf_t leaf`, `int firstNode` (MP only: 0 for the world, -1 for submodels/box) | MP 72, SP 64 |
| `cbrushside_t` | `cm_local.h:61-64` | `cplane_t* plane`, `shaderNum` | 16 |
| `cbrush_t` | `cm_local.h:66-73` | `shaderNum`, `contentsFlags_t contents` (uint32), `bounds[2]`, `sides*`, `unsigned short numsides`, **`unsigned short checkcount`** | 48 |
| `cPatch_t` | `cm_local.h:88-93` | `int checkcount`, `surfaceFlags`, `contents`, `patchCollide_s* pc` | 24 |
| `cArea_t` | `cm_local.h:95-98` | `floodnum`, `floodvalid` | 8 |
| `clipMap_t` | MP `cm_local.h:100-147` | arrays + counts, `visibility`, `vised`, `areas`, `areaPortals[numAreas²]`, `surfaces` (cPatch_t* per surface, null for non-patches), `floodvalid`, **`int checkcount`** | ~300 |
| `patchPlane_t` | MP `cm_patch.h:68-71` | `float plane[4]`, `int signbits` | 20 |
| `facet_t` | MP `cm_patch.h:73-79` | `surfacePlane`, `numBorders`, `borderPlanes[26]`, `borderInward[26]` (int), `borderNoAdjust[26]` (bool) | 244 |
| `patchCollide_t` | MP `cm_patch.h:81-87` | `bounds[2]` (+1 unit each side, `cm_patch.cpp:1221-1228`), `numPlanes`, `planes*`, `numFacets`, `facets*` | 56 |
| `cGrid_t` | MP `cm_patch.h:91-97` | 129×129 points | ~200 KB, on the stack in `CM_GeneratePatchCollide` (MP `cm_patch.cpp:1168`), plus `gridPlanes[129][129][2]` (133 KB) in `CM_PatchCollideFromGrid` (:986) |
| `traceWork_t` | MP `cm_local.h:171-197` | start/end, size[2], `offsets[8]` (corner per signbits), maxOffset, extents, modelOrigin, contents, isPoint, `sphere_t`, bounds, localBounds, base/enter/leave fracs, leadside, clipplane, startout, getout | MP ~296; SP ~1.3 KB because it embeds a `trace_t` (SP `cm_local.h:197`) |
| `trace_t` MP | `codemp/qcommon/q_shared.h:669-685` | `byte allsolid, startsolid`, `short entityNum`, `fraction`, `endpos`, `plane`, `surfaceFlags`, `contents` | 48 |
| `trace_t` SP | `code/qcommon/q_shared.h:378-416` | same + `CCollisionRecord G2CollisionMap[16]` (64 bytes each, `code/game/ghoul2_shared.h:666-681`) | ~1072: every SP trace copies ~1 KB |
| `CollisionRecord_t` MP | `codemp/qcommon/q_shared.h:648-661` | distance, entity, model, poly, surface, position, normal, flags, material, location, barycentric I/J | 64; `G2Trace_t` = 16 of them (`MAX_G2_COLLISIONS = 16`, `shared/qcommon/q_limits.h:53`) |

Load layout (MP `cm_load.cpp`): all lumps on the hunk (`ha_pref::h_high`); SP uses `Z_Malloc(TAG_BSP)`. Extra slots for the box hull: 1 brush, 6 sides, 2 leafs, 12 planes, 1 leafbrush (`cm_load.cpp:31-34`, used in `CMod_LoadBrushes:234`, `CMod_LoadBrushSides:407`, `CMod_LoadLeafs:273`, `CMod_LoadPlanes:315`, `CMod_LoadLeafBrushes:351`). Submodel bounds are spread by 1 unit (`cm_load.cpp:130-133`). Brush bounds come from sides 0..5, assumed axial in order -x,+x,-y,+y,-z,+z (`CM_BoundBrush`, `cm_load.cpp:204-214`). Plane type/signbits computed at load (`cm_load.cpp:320-331`). Patches: only `MST_PATCH` surfaces get a `cPatch_t` (`cm_load.cpp:513-542`).

### 1.3 Public API and how each piece is reached

MP `cm_public.h`: `CM_LoadMap:30`, `CM_ClearMap:32`, `CM_InlineModel:33`, `CM_TempBoxModel(mins,maxs,capsule):34`, `CM_ModelBounds:36`, `CM_PointContents:42`, `CM_TransformedPointContents:43`, `CM_BoxTrace(...,capsule):45`, `CM_TransformedBoxTrace(...,capsule):47`, `CM_ClusterPVS:50`, `CM_PointLeafnum:52`, `CM_BoxLeafnums:56`, `CM_LeafCluster:59`, `CM_LeafArea:60`, `CM_AdjustAreaPortalState:62`, `CM_AreasConnected:63`, `CM_WriteAreaBits:65`, `CM_GenericBoxCollide:68`, `CM_CalcExtents:69`, `CM_DrawDebugSurface:79`, `CM_CullWorldBox:82`. Also `CM_ModelContents`, `CM_LoadSubBSP`, `CM_FindSubBSP` (`cm_load.cpp:1049,971,995`).

SP `cm_public.h` differs: no capsule args, `CM_LoadMap(..., bool subBSP)`, `CM_TotalMapContents`, `CM_ModelContents(model, subBSPIndex)`, `CM_WritePortalState`/`CM_ReadPortalState` (savegames), `CM_DeleteCachedMap`.

Who calls the CM API in MP (outside `qcommon/cm_*`):
- Server: `SV_Trace`/`SV_ClipToEntity`/`SV_ClipMoveToEntities`/`SV_PointContents`/`SV_LinkEntity` (`server/sv_world.cpp:302,507,610,807,866,879`), `SV_EntityContact` (`server/sv_gameapi.cpp:389`), `SV_inPVS` (`server/sv_game.cpp:96-106`), `SV_inPVSIgnorePortals` (`server/sv_gameapi.cpp:444-450`), `SV_AdjustAreaPortalState` (`sv_gameapi.cpp:476`), `gi.AreasConnected = CM_AreasConnected` (`sv_gameapi.cpp:1989`), snapshots (`server/sv_snapshot.cpp:388-395,458,461`), bots (`server/sv_bot.cpp:64,277,303,327,337,362`), the engine NPC navigator (`server/NPCNav/navigator.cpp:732,916,947,975,1028,1086,1978,1982`).
- Client: cgame imports `CM_PointContents`, `CM_TempModel = CM_TempBoxModel`, `CM_Trace = CM_BoxTrace`, `CM_TransformedPointContents`, `CM_TransformedTrace = CM_TransformedBoxTrace` (`client/cl_cgameapi.cpp:951-956`).
- Renderer imports (`client/cl_main.cpp:2395-2402`, server side `server/sv_init.cpp:862-872`): `CM_BoxTrace` used by the Ghoul2 ragdoll `Rag_Trace` (world only, `rd-dedicated/G2_bones.cpp:2274-2285`, `rd-vanilla/G2_bones.cpp:2383`) and by `R_CullSurface` roof cull (`rd-vanilla/tr_world.cpp:171,187,206`, including a point position test at :187 in a loop); `CM_PointLeafnum/LeafCluster/ClusterPVS` for `R_inPVS` (`rd-vanilla/tr_world.cpp:1478-1490`); `CM_PointContents` for weather (`rd-vanilla/tr_WorldEffects.cpp:509,547`). `CM_CullWorldBox` is exported but no renderer calls it (MP `cl_main.cpp:2397`, SP `code/client/cl_main.cpp:1202`).
- On a listen server the client and the server share the one global `cmg` (the client's `CM_LoadMap(clientload=true)` returns early when the name matches, `cm_load.cpp:605-609`).

### 1.4 How an MP trace runs (`codemp/qcommon/cm_trace.cpp`)

`CM_BoxTrace` (:1405) = `CM_Trace(..., origin = vec3_origin, capsule, sphere = nullptr)` (:1408).

`CM_Trace` (:1179-1398):
1. `cmod = CM_ClipHandleToModel(model, &local)` (:1188); `local->checkcount++` (:1190); `c_traces++` (:1192).
2. `memset(&tw)`, `memset(trace)`, `fraction = 1` (:1195-1197). The memset leaves `trace->entityNum = 0` (relevant in 2.3).
3. Return if `!local->numNodes` (:1200).
4. Symmetric box: `offset = (mins+maxs)*0.5` (double), `size[0/1] = mins/maxs - offset`, start/end shifted by offset (:1218-1224).
5. Sphere from caller or from the box (:1227-1235); `maxOffset` (:1237); `offsets[8]` corner table by plane signbits (:1240-1270).
6. `tw.bounds` = swept AABB (box :1288-1297, capsule :1276-1285).
7. Position test special case only when `start == end` AND the box is a point (`size[0] == 0`) (:1303). Then: inline/box model (`firstNode == -1`) → `CM_TestInLeaf`/capsule tests (:1304-1327); `else if (firstNode == -1)` → `CM_PositionTest` (:1329-1330); else `CM_TraceThroughTree` (:1333). The world has `firstNode = 0` (`cm_load.cpp:139-141`), so **world position tests never reach `CM_PositionTest`**: they run `CM_TraceThroughTree` with `isPoint = false` and zero extents (the memset), so non-axial nodes use the 2048 offset (below). A box with `start == end` also takes the sweep branch.
8. Sweep: `isPoint` and `extents` (:1340-1349); model with `firstNode == -1` → `CM_TraceThroughLeaf` on the model's pseudo-leaf (or capsule paths, :1354-1378); world → `CM_TraceThroughTree(local, cmod->firstNode, 0, 1, start, end)` (:1380).
9. `endpos = start + fraction*(end-start)` from the unshifted start/end, or `end` exactly when fraction == 1 (:1385-1392). Assert on normal length (:1397).

`CM_TraceThroughTree` (:1037-1154), recursive:
- returns if `trace.fraction <= p1f` (:1048); leaf → `CM_TraceThroughLeaf` (:1053-1056).
- axial plane: `t1/t2 = p[axis] - dist`, `offset = extents[axis]` (:1066-1070). Non-axial: dot products; `offset = 0` for points, **`offset = 2048` for every box** (:1074-1091, the computed offset is inside `#if 0`).
- one side if both `>= offset+1` or both `< -offset-1` (:1095-1102); otherwise split with `idist = 1.0/(t1-t2)` (double literal), `frac/frac2 = (t1 ∓ offset + SURFACE_CLIP_EPSILON)*idist` (double), clamped to [0,1], near child first then far child (:1105-1153).

`CM_TraceThroughLeaf` (:619-673): for each leaf brush: skip if `b->checkcount == local->checkcount`, set it, skip if `!(b->contents & tw->contents)`, `CM_TraceThroughBrush(tw, trace, b, false)`, **return as soon as `trace.fraction == 0`** (:642-644). Then patches (unless `cm_noCurves`): same checkcount/content filter, `CM_TraceThroughPatch`, return on fraction 0 (:653-671). `CM_TraceToLeaf` (:972-1025) is an identical copy with no caller.

`CM_TraceThroughBrush` (:522-590): reset enter/leave (:527-529), `numsides == 0` → return, AABB reject against `tw->bounds` (:538-541), then `CM_PlaneCollision` for every side (:552-558); start inside (`!startout`) → `startsolid`, and `allsolid + fraction 0` if `!getout` (:564-575); else if `enterFrac < leaveFrac` and `-1 < enterFrac < trace.fraction` → clamp to ≥ 0, set fraction, `plane = *clipplane` (model-space plane), `surfaceFlags = cmg.shaders[leadside->shaderNum].surfaceFlags` (always `cmg`, even for a sub-BSP brush), `contents = brush->contents` (:577-589).

`CM_PlaneCollision` (:454-515): `dist = plane->dist - DotProduct(offsets[signbits], normal)`; d1, d2; `getout/startout`; early out `d1 > 0 && (d2 >= SURFACE_CLIP_EPSILON || d2 >= d1)`; plane irrelevant if both ≤ 0; enter: `f = d1 - eps`, `f < 0` → 0, else **compares `f > enterFrac*(d1-d2)` before dividing** (:496-500); leave: `f = d1 + eps`, `f < d1-d2` → 1, else `f > leaveFrac*(d1-d2)` (:503-512). SP divides first (1.5).

`CM_TraceThroughPatch` (:430-444) → `CM_TraceThroughPatchCollide` (`cm_patch.cpp:1399-1528`): AABB cull with `pc->bounds` (:1415-1419); point → `CM_TracePointThroughPatchCollide` (:1422-1425); box: per facet, surface plane pushed out by `DotProduct(offsets[signbits], plane)`, border planes (flipped by `borderInward`) pushed by `Q_fabs(offset)` (double `Q_fabs`, `shared/qcommon/q_libm.h:131`), `CM_CheckFacetPlane` (:1351-1393, `f = (d1 - SURFACE_CLIP_EPSILON)/(d1-d2)` in double), skip if the last border (back side) was the hit (:1506-1508), keep `enterFrac < trace.fraction` (:1510-1527). The caller copies `surfaceFlags/contents` of the patch when the fraction dropped (:440-443).

`CM_TracePointThroughPatchCollide` (`cm_patch.cpp:1248-1345`): `frontFacing[4096]` + `intersection[4096]` on the stack (20 KB); early return `if (!cm_playerCurveClip->integer || !tw->isPoint)` (:1263); then the Q3 point-vs-facet test; fraction `(d1 - eps)/(d1-d2)` (:1334).

`CM_TransformedBoxTrace` MP (:1419-1505): symmetric box (:1443-1449), subtract origin (:1452-1453), rotate only if `model != BOX_MODEL_HANDLE` and angles non-zero (:1456-1461); rotation via `CreateRotationMatrix` (AngleVectors, right negated, :77-81) applied to start/end only, the box is not rotated (comment :1472-1477); capsule offset rotated (:1482-1484); `CM_Trace(..., origin, ..., &sphere)` (:1491); normal rotated back by the transpose (:1494-1498); `plane.dist`, `type`, `signbits` are not transformed; endpos recomputed from world start/end (:1502-1504).

Capsules MP (all dead in practice, see 6.13): `CM_TestCapsuleInCapsule` (:272), `CM_TestBoundingBoxInCapsule` (:341), `CM_TraceThroughSphere` (:684), `CM_TraceThroughVerticalCylinder` (:773), `CM_TraceCapsuleThroughCapsule` (:875), `CM_TraceBoundingBoxThroughCapsule` (:933), `RADIUS_EPSILON = 1` (:675). Capsule hits set `contents = CONTENTS_BODY` and a plane through `tw->modelOrigin` (:753-755, :855-857).

`CM_PointContents` MP (`cm_test.cpp:208-261`): model with `firstNode != -1` → tree from node 0; inline model → its pseudo-leaf; world → `CM_PointLeafnum_r`. ORs `b->contents` of every leaf brush whose every side has `DotProduct(p, normal) <= dist` (`d > dist` breaks, :250). No mask, no patches, no checkcount. `CM_TransformedPointContents` (:271-291): origin subtract + same rotation as traces.

`CM_PointLeafnum_r` (:33-56) and `CM_BoxLeafnums_r` (:143-171, uses `BoxOnPlaneSide`, `shared/qcommon/q_math.cpp:723-753`) with `CM_StoreLeafs` (:74-90; `lastLeaf` = last leaf with cluster != -1, kept on overflow). `CM_BoxLeafnums` (:178-198) increments `cmg.checkcount`.

Box hull: `CM_InitBoxHull` (`cm_load.cpp:874-917`): brush index `numBrushes`, 6 sides on planes `numPlanes + i*2 + (i&1)` (+x, -x, +y, -y, +z, -z; the negative planes typed `PLANE_NON_AXIAL`), `contents = CONTENTS_BODY`, shader `numShaders` (the extra zeroed shader). `CM_TempBoxModel` (:928-955) writes the 12 plane dists and the brush bounds into globals and returns `BOX_MODEL_HANDLE = 511`, or `CAPSULE_MODEL_HANDLE = 510` if `capsule` (`cm_local.h:31-33`). `CM_ClipHandleToModel` (:780-818): `handle < cmg.numSubModels` → cmodels; `== BOX_MODEL_HANDLE` → `box_model`; then sub-BSP ranges; **no case for `CAPSULE_MODEL_HANDLE`** (ERR_DROP).

Sub-BSPs (`misc_bsp`, `#name` brush models, `server/sv_gameapi.cpp:418-431`): each is a separate `clipMap_t` in `SubBSP[MAX_SUB_BSP]` (`cm_load.cpp:59`), all its cmodels including model 0 get a pseudo-leaf with `firstNode = -1` (`cm_load.cpp:139-160`), so tracing one tests all its brushes linearly (AABB cull per brush), with that clip map's own checkcount.

### 1.5 Function-by-function diff, MP vs SP

`cm_trace.cpp`:

| Function | MP | SP | Status |
|---|---|---|---|
| `RotatePoint`, `TransposeMatrix`, `CreateRotationMatrix`, `CM_ProjectPointOntoVector`, `CM_DistanceFromLineSquared` | :47, :62, :77, :88, :102 | absent | MP only (capsule and rotation support) |
| `CM_TestBoxInBrush` | :135-202, `(tw, trace&, brush)`, sphere branch :155-178 | :40-79, `(tw, brush)`, writes `tw->trace` | same box math; MP adds capsule |
| `CM_TestInLeaf` | :209-263 | :224-279 | same logic, MP passes `trace&` |
| `CM_TestCapsuleInCapsule`, `CM_TestBoundingBoxInCapsule` | :272, :341 | absent | MP only |
| `CM_PositionTest` | :379-414 (unreachable for the world, 1.4 step 7) | :287-322 (used for every `start==end` world trace) | same body |
| `CM_TraceThroughPatch` | :430-444 | :338-352 | same |
| `CM_PlaneCollision` | :454-515 | :89-149 | same text (SP's copy only feeds the dead overload below) |
| `CM_TraceThroughBrush` | :522-590 `(tw, trace&, brush, infoOnly)`, uses `CM_PlaneCollision` | two overloads: :156-217 (same as MP, **no AABB cull**, no caller) and :359-473 `(tw, brush)` the live one | live SP version differs: per plane `f = (d1-eps)/(d1-d2)` then compare (:427-445) instead of MP's multiply-compare; `c_brush_traces++` (:386); on start inside it also does **`trace.contents |= brush->contents`** (:454), MP does not touch contents there |
| `CM_GenericBoxCollide` | :598 | :481 | identical, no caller in either tree |
| `CM_TraceThroughLeaf` | :619-673 | absent (named `CM_TraceToLeaf` :502-557) | same logic; SP has a commented PLAYERCLIP skip (:523) |
| `CM_TraceToLeaf` | :972-1025 (dead copy) | :502-557 (live) | |
| sphere/cylinder/capsule traces | :684, :773, :875, :933 | absent | MP only |
| `CM_TraceThroughTree` | :1037-1154 | :571-695 | same result: SP computes `offset = 2*Σ|extent·normal|` then overwrites with `maxOffset` then `2048` (:622-631) |
| `CM_CalcExtents` | :1156 | :697 | identical, no caller |
| `CM_Trace` / `CM_BoxTrace` | `CM_Trace` :1179-1398, `CM_BoxTrace` wrapper :1405-1409 | `CM_BoxTrace` :720-863 | SP: position test whenever `start == end` regardless of size (:818); model ≠ 0 → `CM_TestInLeaf`/`CM_TraceToLeaf` (no `firstNode`); world → tree from node 0 (:848); result copied out of `tw.trace` (~1 KB copy, :862); memset excludes `G2CollisionMap` (:736). MP: position test only for points, `firstNode` dispatch, capsule dispatch, assert |
| `CM_TransformedBoxTrace` | :1419-1505, transpose for the normal | :873-949 | SP rotates the normal back with `AngleVectors(-angles)` (:933-942, "FIXME"), no capsule |
| `CM_CullBox` | :1515 | :959 | identical |
| `CM_CullWorldBox` | :1543, returns `CM_CullBox(...)` | :987, returns **`!CM_CullBox(...)`** (:999, "rwwFIXMEFIXME") | inverted; unused by both renderers |

`cm_test.cpp`: `CM_PointLeafnum_r`, `CM_PointLeafnum`, `CM_StoreLeafs`, `CM_StoreBrushes` (no caller in either tree), `CM_BoxLeafnums_r`, `CM_BoxLeafnums`, `CM_ClusterPVS`, `CM_AdjustAreaPortalState`, `CM_AreasConnected`, `CM_WriteAreaBits` identical (MP :33-198, :300-464; SP :89-253, :479-644). Differences:
- `CM_PointContents`: MP :208-261 walks the tree for models with `firstNode != -1`; SP :266-372 always uses the model pseudo-leaf for models, and for the world keeps a **16-entry static exact-float point→leaf cache** (`pointToLeaf[16]`, `oldestPointToLeaf`, `sizePointToLeaf`, :56-59, :305-325; cleared by `CM_CleanLeafCache` :64 from `CM_LoadMap_Actual`, SP `cm_load.cpp:804`). An `#else` STL variant is dead (:374-440).
- `CM_FloodArea_r`/`CM_FloodAreaConnections`: MP uses the `cm` parameter (:316-364); SP ignores it and uses `cmg` (:496-544). Same result (always called with `cmg` in SP).
- SP only: `CM_CleanLeafCache` (:64), `CM_SnapPVS` (:646-661, cgame `cgi_CM_SnapPVS`, `code/client/cl_cgame.cpp:865`).

`cm_load.cpp`: lump loaders identical in logic except allocators (hunk vs `Z_Malloc(TAG_BSP)`), messages, and:
- SP `CMod_LoadBrushes` (`code/qcommon/cm_load.cpp:266-273`): `JK2_MODE` hack, brushes whose shader has `SURF_SLICK` lose `CONTENTS_SOLID` (yavin swamp water); `CM_OrOfAllContentsFlagsInMap` accumulates brush and patch contents (:272, :565) for `CM_TotalMapContents` (:866).
- MP `CMod_LoadSubmodels` sets `firstNode` (:139-145); SP has no `firstNode`.
- `CM_LoadMap_Actual`: SP keeps the clip map when the same map reloads on the server (respawn) and only `cm.checkcount++`, clears areas and portals (`code/qcommon/cm_load.cpp:670-681`, comment: brush checkcounts are cached); MP always reloads. MP registers `cm_extraVerbose` (:601).
- MP `CM_TempBoxModel(mins, maxs, capsule)` (:928); SP `CM_TempBoxModel(mins, maxs)` (:1022). MP `CM_ModelBounds(model, ...)` (:962), SP `CM_ModelBounds(cm, model, ...)` (:1051).
- SP only: `CM_SameMap` (:832), `CM_TotalMapContents` (:866), `CM_WritePortalState`/`CM_ReadPortalState` (:1156-1177), `CM_FreeMap` under `BSPC` (:584).

`cm_patch.cpp`: generation identical (`CM_SignbitsForNormal` .. `CM_GeneratePatchCollide`, MP :100-1236, SP :128-1290) except `static inline` in MP, error texts, `cm_extraVerbose` gating of the "CM_GridPlane unresolvable" warning (MP :592, SP always warns :621), `noAdjust` int vs bool (:989 / :1017), Z_Malloc alignment arg. SP has unused `CM_PreparePatchCollide`, `CM_GridAlloc`, `CM_GridDealloc` (:1184-1202, no caller) and an `ADDBEVELS` switch (on, :108). Collision differences:
- `CM_TracePointThroughPatchCollide`: MP `if (!cm_playerCurveClip->integer || !tw->isPoint) return;` (:1263) vs SP `if (!cm_playerCurveClip->integer && !tw->isPoint) return;` (:1404); SP also returns when `!pc->numFacets` (:1409); 99999 vs `WORLD_SIZE` for "no intersection" (MP :1281,1286; SP :1425,1430); MP writes debug-draw statics (:1319-1327).
- `CM_TraceThroughPatchCollide`: MP culls with the patch AABB first (:1415-1419), SP does not (:1534-1650). Same facet math otherwise (MP `Q_fabs` double, SP `Q_fabsf`).
- `CM_PositionTestInPatchCollide`: MP (:1548-1631) returns false for points and runs the per-facet plane test with capsule support and no epsilon; SP (:1668-1728) uses the Q3 "cross" classification (`boxSide_t cross[4096]` on the stack, AABB cull first, `offset = |offsets·plane|`). They can disagree for boxes.
- `CM_DrawDebugSurface`: MP full debug drawing (:1652-1810, also calls `BotDrawDebugPolygons`); SP empty (:1748).

`cm_polylib.cpp`: same functions; MP `MAX_MAP_BOUNDS` vs SP `WORLD_SIZE` in `WindingBounds` (:80-81).

`cm_local.h`: SP declares `SubBSP`/`NumSubBSP` extern (:158-160), `CM_CleanLeafCache`, `CM_ModelBounds(cm, ...)`, `CM_CalcExtents`, `CM_GenericBoxCollide` (:217-231); MP declares cm_shader functions (`CM_SetupShaderProperties` etc., :223-228) that have no definition in `codemp/qcommon`.

### 1.6 checkcount and reentrancy

Mechanism: every `CM_Trace` does `local->checkcount++` (`cm_trace.cpp:1190`); `CM_PositionTest` does `cmg.checkcount++` twice (:401, :405); `CM_BoxLeafnums` once (`cm_test.cpp:183`). A brush or patch is skipped when its `checkcount` equals the clip map's, and is then stamped (`cm_trace.cpp:220-223, 246-249, 631-634, 658-661`). Note `cbrush_t::checkcount` is `unsigned short` (`cm_local.h:72`) while `clipMap_t::checkcount` is `int` (`cm_local.h:146`): see 6.1. `cPatch_t::checkcount` is `int` (`cm_local.h:89`).

State written during a query (blocks running traces on several threads; all single-threaded today):
- `clipMap_t::checkcount` and the per-brush/per-patch `checkcount` stamps (per clip map: `cmg`, each `SubBSP[i]`).
- The box hull globals `box_model`, `box_planes`, `box_brush` written by `CM_TempBoxModel` (`cm_load.cpp:51-53, 931-952`) and read by the following trace; `SV_ClipMoveToEntities`, `SV_ClipToEntity`, `SV_PointContents`, `SV_EntityContact`, cgame `CG_ClipMoveToEntities` all build then trace.
- Counters `c_traces`, `c_brush_traces`, `c_patch_traces`, `c_pointcontents` (`cm_load.cpp:39-40`), `c_totalPatchBlocks`.
- MP patch debug statics `debugPatchCollide`, `debugFacet`, `static cvar_t* cv` (`cm_patch.cpp:70-71, 1259, 1408`).
- SP `pointToLeaf` cache (`code/qcommon/cm_test.cpp:58-59`).
- Engine side: `static int touchlist[MAX_GENTITIES]` and `static G2Trace_t G2Trace` in `SV_ClipMoveToEntities` (`server/sv_world.cpp:532, 694`); the sector tree; G2 globals (section 3).
- Game side: `CheckSaberDamage` statics (`game/w_saber.cpp:3281-3287`), `G_SaberCollide` statics (:2271), `G_BuildSaberFaces` `static saberFace_t faces[12]` (:2046).

Large stack frames: `CM_PositionTest` `int leafs[1024]` (`cm_trace.cpp:381`), `CM_TracePointThroughPatchCollide` 20 KB, SP `CM_PositionTestInPatchCollide` 16 KB, MP `SV_PointContents` `int touch[1024]` (`sv_world.cpp:859`), SP `SV_ClipMoveToEntities` `gentity_t* touchlist[1024]` 8 KB (`code/server/sv_world.cpp:588`).

---

## 2. Entity clipping (engine)

### 2.1 MP sector tree (`server/sv_world.cpp`)

- `worldSector_t {axis, dist, children[2], entities}` (:68-73); `AREA_DEPTH = 4`, `AREA_NODES = 64` (:75-76) → 31 nodes used, 16 leaves; splits only X or Y, the longer side (:126-131), at the middle (:133). Built from `CM_ModelBounds(0)` (world bounds +1) in `SV_ClearWorld` (:153-165).
- `SV_LinkEntity` (:211-366): encodes `s.solid` from the bbox (x = maxs[0], zd = -mins[2], zu = maxs[2]+32, each clamped 1..255, :233-260); abs box = origin + mins/maxs, or origin ± `RadiusFromBounds` for a rotated bmodel (:270-284), then ±1 (:288-293); `CM_BoxLeafnums` into `leafs[128]` (:302); areas (two allowed, :311-326), up to `MAX_ENT_CLUSTERS = 16` clusters (`shared/qcommon/q_limits.h:77`) plus `lastCluster` on overflow (:329-343); linked at the first sector node its abs box crosses (:348-363).
- `SV_AreaEntities_r` (:391-426): AABB overlap per entity in the node chain, then recurse `maxs > dist` → child 0, `mins < dist` → child 1. Returns entity numbers.

### 2.2 MP `SV_Trace` (`server/sv_world.cpp:788-850`)

Signature `(results, start, mins, maxs, end, passEntityNum, contentmask, capsule, g2TraceFlags, useLod)`; the game's `trap->Trace` is this function (`gi.Trace = SV_Trace`, `server/sv_gameapi.cpp:1995`).
1. null mins/maxs → origin; `memset(&clip)` (:797-804).
2. World: `CM_BoxTrace(&clip.trace, start, end, mins, maxs, 0, mask, capsule)` (:807); `entityNum = WORLD` if fraction != 1 else `NONE` (:808); return if fraction == 0 (:809-812).
3. `clip.end = end` (not the world endpos, :824-825, although the comment at :831-834 says the box is limited); `boxmins/boxmaxs` = swept box ±1 (:835-844).
4. `SV_ClipMoveToEntities` (:530-775): `SV_AreaEntities` into a static list (:541); for each: stop if `clip->trace.allsolid` (:558); skip the pass entity, entities owned by it (unless `SVF_OWNERNOTSHARED` and the mask is exactly `MASK_SHOT` or `MASK_SHOT|CONTENTS_LIGHTSABER`), siblings of the same owner, missiles of the owner (:564-587); skip if `!(mask & r.contents)` (:591); skip `CONTENTS_NOSHOT` without `CONTENTS_TRANSLUCENT` for the two shot masks (:595-598); `clipHandle = SV_ClipHandleForEntity` (bmodel → `CM_InlineModel(s.modelindex)`, `SVF_CAPSULE` → capsule, else temp box from `r.mins/r.maxs`, :40-53); angles = `r.currentAngles` for bmodels else origin (:603-608); `CM_TransformedBoxTrace` (:610).
5. Merge (:613-639): `oldTrace = clip->trace` if a G2 trace was asked; allsolid → `clip.allsolid`; startsolid → `clip.startsolid`, `clip.entityNum = touch` (:622-628); `fraction < clip.fraction` → replace whole trace keeping an earlier startsolid (:630-639).
6. Ghoul2 hook (:690-769), when `G2TRFLAG_DOGHOULTRACE` and `trace.entityNum == touch->s.number` and `touch->ghoul2` and (`G2TRFLAG_HITCORPSES` or not `EF_DEAD`):
   - radius `fRadius = (clip->maxs[0] - clip->mins[0])/2` if the box is not a point (:700-702), at least 1 with `G2TRFLAG_THICK` (:704-708);
   - fresh `G2Trace` with `mEntityNum = -1` (:710-714);
   - angles: `s.apos.trBase` for clients (< MAX_CLIENTS), else `r.currentAngles`; pitch and roll zeroed (:716-722); origin `r.currentOrigin`; time `sv.time`; scale `touch->modelScale`; heap `G2VertSpaceServer`; trace type `0` (= `G2_NOCOLLIDE`, which still collects hits); LOD `clip->useLod` (the caller's `useLod`) (:733-741);
   - `G2API_CollisionDetectCache` instead when `com_optvehtrace` and the entity is a vehicle NPC (:733-736);
   - first record of this entity → `endpos = mCollisionPosition`, `plane.normal = mCollisionNormal`; `fraction`, `plane.dist`, `entityNum` unchanged; `G2TRFLAG_GETSURFINDEX` → `surfaceFlags = mSurfaceIndex` (`Trace_SetG2SurfaceIndex`, `codemp/qcommon/q_shared.h:692-695`) (:743-768); no record → `clip->trace = oldTrace` (:755-757).
   - The old per-record design is kept under `#if 0` (:643-686).
7. `*results = clip.trace` (:849).

`SV_ClipToEntity` (:479-512): one entity, used by botlib (`server/sv_bot.cpp:303`); sets `entityNum` when fraction < 1.
`SV_PointContents` (:857-885): world `CM_PointContents` then every entity in `SV_AreaEntities(p, p)` except `passEntityNum`, `CM_TransformedPointContents` with `r.currentOrigin/r.currentAngles`; no contents mask filter (`gi.PointContents`, `sv_gameapi.cpp:2005`).
`SV_EntityContact` (`server/sv_gameapi.cpp:378-391`): zero-length `CM_TransformedBoxTrace` against one entity, returns `startsolid` (`gi.EntityContact`, :1994).

### 2.3 SP differences (`code/server/sv_world.cpp`)

- Sector tree `AREA_DEPTH 8`, `AREA_NODES 1024` (:93-94); `SV_AreaEntities` returns `gentity_t*` (:434). `SV_LinkEntity` ignores freed entities (:226-228), no `SOLID_BMODEL` clash fix.
- `SV_ClipHandleForEntity` has no capsule (:64-73).
- `SV_Trace` (:806-918): **shortens the entity pass to the world endpos** (`clip.end = clip.trace.endpos`, :859), resets fraction to 1 (:863), and multiplies the entity result by `world_frac` at the end (:907-908). Uses `EG2_Collision eG2TraceType` instead of flags; NaN assert in debug (:813).
- `SV_ClipMoveToEntities` (:585-797): ownership through `gentity_t::owner` pointers (:612-625); the merge also sets `clip.entityNum` on the first allsolid/startsolid (:670-685). G2: when `trace.entityNum == touch` and `eG2TraceType != G2_NOCOLLIDE` and the entity has ghoul2 and is not `CONTENTS_LIGHTSABER` (:713-715): radius `(maxs[0]-mins[0])/2` always (:741); clients use `world_angles = (0, client->legsYaw, 0)` and `client->origin` (:744-754), others `currentAngles/currentOrigin` (:756-760); records accumulate in `clip->trace.G2CollisionMap` across entities; a new record copies only the normal into `plane.normal` (endpos stays the bbox hit) (:774-787).
- `SV_PointContents` (:924-951) uses `hit->s.origin/s.angles` (:945), MP uses `r.currentOrigin/currentAngles`.

### 2.4 Client-side clipping (`codemp/cgame/cg_predict.cpp`)

- `CG_BuildSolidList` (:66-158): snapshot entities with `nextState.solid` + a forced entry for the local player with a hard-coded 15/`DEFAULT_MINS_2`/`DEFAULT_MAXS_2` box (:101-136) + permanent entities within 5500 units (:138-157).
- `CG_Trace` (:345-355) / `CG_G2Trace` (:362-372): `trap->CM_Trace` against the world (model 0), then `CG_ClipMoveToEntities` (:217-339) over **all** solid entities linearly (no sector tree, no `mask & contents` test): bmodels via `CM_InlineModel` with `BG_EvaluateTrajectory(pos, cg.physicsTime)` and `lerpAngles` (:248-252); others via the box decoded from `s.solid` (integers, :259-266; vehicles resized by `BG_VehicleAdjustBBoxForOrientation`, :268-274) at `lerpOrigin`. Merge: `allsolid || fraction < tr.fraction` → replace (:285-288), startsolid flag (:289-294), vehicle/rider exceptions (`CG_VehicleClipCheck` :160-212), G2 refinement via `CG_G2TraceCollide` (:313-321).
- `CG_PointContents` (:379-412): world + bmodels only.
- `CG_TouchTriggerPrediction` traces against trigger bmodels with `start == end` (:680-685).
- Pmove in the cgame uses `cg_pmove.trace = CG_Trace`, `pointcontents = CG_PointContents` (:1491-1492, vehicles :1816-1817).

---

## 3. Ghoul2 collision

### 3.1 Where

| Piece | MP client renderer | MP dedicated | SP |
|---|---|---|---|
| `G2API_CollisionDetect` | `rd-vanilla/G2_API.cpp:2096-2145` | `rd-dedicated/G2_API.cpp:1856-1905` | `code/rd-vanilla/G2_API.cpp:1699-1741` |
| `G2API_CollisionDetectCache` | `rd-vanilla/G2_API.cpp:2008-2094` | `rd-dedicated/G2_API.cpp` (same) | absent |
| `G2_NeedRetransform` | `rd-vanilla/G2_API.cpp:1981` | `rd-dedicated/G2_API.cpp:1741` | absent |
| `G2_DecideTraceLod`, `R_TransformEachSurface`, `G2_TransformSurfaces`, `G2_TransformModel`, `G2_SegmentTriangleTest`, `G2_TracePolys`, `G2_RadiusTracePolys`, `G2_TraceSurfaces`, `G2_TraceModels`, `TransformPoint`, `TransformAndTranslatePoint`, `Create_Matrix`, `Inverse_Matrix`, `G2_GenerateWorldMatrix` | `rd-vanilla/G2_misc.cpp:311, 333, 437, 476, 604, 938, 1061, 1243, 1315, 1407, 1414, 1423, 1447, 1465` | `rd-dedicated/G2_misc.cpp` (same lines; the file differs from rd-vanilla only at :842, :1552, :1623, none in collision) | `code/rd-vanilla/G2_misc.cpp:336, 358, 463, 502, ..., 988, 1111, 1304, 1376` |
| `G2_ConstructGhoulSkeleton` | `rd-vanilla/tr_ghoul2.cpp:3025` | `rd-dedicated/tr_ghoul2.cpp:2567` | SP renderer |
| `worldMatrix`, `worldMatrixInv` globals | `rd-vanilla/tr_ghoul2.cpp:126-127` | `rd-dedicated/tr_ghoul2.cpp:124-125` | |
| vertex heap | client `G2VertSpaceClient` 256 KB (`client/cl_main.cpp:2513, 2728`), listen-server `G2VertSpaceServer` 256 KB (`client/cl_main.cpp:2309-2311, 2427`) | `G2VertSpaceServer` 256 KB (`server/sv_init.cpp:769-771, 893`) | `code/server/sv_init.cpp:37, 407` |

The dedicated server links `rd-dedicated/*` (`src/codemp/CMakeLists.txt:136-153`). Entry from the game: `trap->G2API_CollisionDetect(Cache)` → `SV_G2API_CollisionDetect(Cache)` (`server/sv_gameapi.cpp:1631-1648`, bound :2251-2252) with `G2VertSpaceServer`; from the cgame: `CL_G2API_CollisionDetect(Cache)` (`client/cl_cgameapi.cpp:501-516`) with `G2VertSpaceClient`.

### 3.2 What one MP call computes (`G2API_CollisionDetect`, `rd-dedicated/G2_API.cpp:1856-1905`)

1. `G2_SetupModelPointers(ghoul2)` (:1868).
2. `G2_ConstructGhoulSkeleton(ghoul2, frameNumber, true, scale)` (:1872): root matrix, model sort, `G2_TransformGhoulBones` per model (`rd-dedicated/tr_ghoul2.cpp:2567-2614`). `G2_TransformGhoulBones` (:1601-) sets up the `CBoneCache` and increments `mCurrentTouch` (:1712), so every bone is re-evaluated lazily on the next `EvalBoneCache`: **nothing is cached between two traces of the same model in the same frame** (`_G2_LISTEN_SERVER_OPT`, which would skip by `mSkelFrameNum`, is not defined).
3. `G2_GenerateWorldMatrix(angles, position)` into the globals (:1875; `G2_misc.cpp:1465-1474`).
4. `G2VertSpace->ResetHeap()` then `G2_TransformModel(ghoul2, frameNumber, scale, heap, useLod, false)` (:1877-1884; `G2_misc.cpp:476-563`): for each valid model, LOD = `G2_DecideTraceLod` = max(`useLod`, `mLodBias`) clamped to `numLODs-1` (`G2_misc.cpp:311-331`); allocates `numSurfaces` pointers; recursive `G2_TransformSurfaces` over the surface hierarchy honouring off flags and overrides (:437-473); `R_TransformEachSurface` (:333-435) **skins every vertex** of every visible surface: per weight `EvalBoneCache` + 3 dot products for the position and 3 for the normal (the normal is computed and thrown away, :379-381, :419-421), output 5 floats per vertex (xyz scaled + st) into the 256 KB heap (ERR_DROP when full, :345-348).
5. Ray into model space with `worldMatrixInv` (:1888-1889).
6. `G2_TraceModels` (`G2_misc.cpp:1315-1405`): per model, skip `mModelindex == -1`, invalid, `GHOUL2_NOCOLLIDE`; `CTraceSurface` and recursive `G2_TraceSurfaces` (:1243-1312), stopping all models once `hitOne`.
   - `fRadius < 0.1` → `G2_TracePolys` (:938-1059): every triangle through `G2_SegmentTriangleTest` (:604-667: normal = (B-A)×(C-A), parallel if `|denom| < 1e-10` unnormalized, t in [0,1], three edge tests ≥ 0, both faces accepted); a hit fills the next free record (poly, entity, surface, model, front/back flag, distance from the model-space start, world position and normalized world normal, barycentrics and st via `G2_BuildHitPointST` :578-602); stops at the first record if `G2_RETURNONHIT`; when the 16 records are full it stops everything (:1046-1053).
   - `fRadius >= 0.1` → `G2_RadiusTracePolys` (:1061-1240): builds a square prism of half-width `fRadius` around the segment (basis from ray × Z, :1069-1100); classifies **every vertex** with 6 flags (s,t in (0,1), u in (0,1)) into the static `GoreVerts[3000]` (:1104-1145; per-surface vertices ≤ `SHADER_MAX_VERTEXES = 1000`, `shared/qcommon/q_fileformats.h:60`, so no overflow); a triangle is a "hit" when its three vertices are not all outside the same slab (conservative, :1153-1160); the normal is the unnormalized face normal transformed; the hit point is the ray-plane intersection `dist = side / side2` (:1213-1219) with no parallel guard; `mFlags` always `G2_FRONTFACE`; barycentrics 0.
7. Records sorted by `mDistance` with `qsort` over the valid count (:1898-1903).

`G2API_CollisionDetectCache` (`rd-vanilla/G2_API.cpp:2008-2094`) skips steps 2-4 when `!G2_NeedRetransform(&ghoul2[0], G2API_GetTime(frameNumber))` and a zone-allocated vertex array exists; used only for vehicles with `com_optvehtrace` (game cvar default "0", `game/g_xcvar.h:40`).

Cost drivers per call: bone evaluation for the whole skeleton, skinning of all vertices of the chosen LOD (with unused normals), a full triangle pass (point) or vertex+triangle pass (radius) for every visible surface, plus the world matrix setup. Default LODs: server `g_g2TraceLod = 3` (`game/g_xcvar.h:108`), client `cg_g2TraceLod = 2` (`cgame/cg_xcvar.h:95`); both clamp to the model's last LOD when it has ≤ 3 LODs. Pmove and bot traces pass `useLod = 10` without the G2 flag (no G2 work).

### 3.3 Global and static state

`worldMatrix`/`worldMatrixInv` (written per call), the vertex heap (reset per call), `GoreVerts` (static scratch, `G2_misc.cpp:933-934`), `CBoneCache` and `mTransformedVertsArray` on each `CGhoul2Info` (mutated per call), `cg_g2MarksAllModels` static cvar pointer (:45), the gore maps. Non-reentrant.

### 3.4 Differences between the trees

- SP `G2API_CollisionDetect` calls `G2API_GetTime(AframeNumber)` first (`code/rd-vanilla/G2_API.cpp:1705`), ignores the heap argument and uses `ri.GetG2VertSpaceServer()`, resets the heap again after, and `qsort`s all 16 records (:1715-1738). MP uses the passed time and heap and sorts the valid count only.
- SP `G2_RadiusTracePolys` guards the parallel case `|side2| < 1E-8f` (`code/rd-vanilla/G2_misc.cpp:1268-1277`); MP does not (`rd-vanilla/G2_misc.cpp:1218`, `rd-dedicated/G2_misc.cpp:1218`). SP adds NaN asserts on `mDistance`.
- SP `G2_TraceModels` supports `gore->firstModel` and `JK2_MODE` paths; MP has the `mCustomShader == -20` server-instance hack (`rd-vanilla/G2_misc.cpp:1357`).

### 3.5 G2 entry points in the MP game and cgame

| Caller | Path | Box / radius | Angles, origin | LOD |
|---|---|---|---|---|
| `SV_ClipMoveToEntities` G2 hook | `trap->Trace(..., G2TRFLAG_DOGHOULTRACE ...)` | `(maxs-mins)/2`, ≥1 with THICK | `s.apos.trBase` (clients) / `r.currentAngles`, pitch/roll 0; `r.currentOrigin` | caller's `useLod` |
| `G_RunMissile` `game/g_missile.cpp:746` | DOGHOUL+GETSURFINDEX+THICK+HITCORPSES, `ent->clipmask`, missile box | radius ≥ 1 | as above | `g_g2TraceLod` |
| `WP_DisruptorMainFire` `game/g_weapon.cpp:524`, `WP_DisruptorAltFire` :701 | same flags, point, `MASK_SHOT` | radius 1 (THICK) | as above | `g_g2TraceLod` |
| `WP_FireConcussionAlt` `game/g_weapon.cpp:2810` | DOGHOUL+GETSURFINDEX+HITCORPSES, `shot_mins/maxs`, `MASK_SHOT` | box radius | as above | `g_g2TraceLod` |
| `WP_AimPoint` `game/g_weapon.cpp:3289` | DOGHOUL only, point, `SOLID|BODY` | exact segment test | as above | `g_g2TraceLod` |
| `G_KickTrace` `game/w_saber.cpp:6490`, `G_GrabSomeMofos` :6865 | DOGHOUL+GETSURFINDEX+THICK+HITCORPSES, `MASK_SHOT`, kick/grab box | box radius | as above | `g_g2TraceLod` |
| `G_G2TraceCollide` `game/w_saber.cpp:1944-2018` (saber) | direct `trap->G2API_CollisionDetect(Cache)` (:1989, :1993) after a non-G2 `trap->Trace` | `(traceMaxs-traceMins)/2` if the box is non-zero | clients: `ps.viewangles[YAW]`, `ps.origin`; others `r.currentAngles[YAW]`, `r.currentOrigin` | `g_g2TraceLod` |
| `CG_G2TraceCollide` `cgame/cg_players.cpp:5047-5096` | direct, from `CG_G2Trace` and saber effects (:5119, :5227) | `(maxs-mins)/2` | `lerpAngles[YAW]`, `lerpOrigin`, `cg.time` | `cg_g2TraceLod` |

Saber specifics (`game/w_saber.cpp`): `CheckSaberDamage` (:3278-3470) picks the box: point when not attacking (:3312-3315); with `d_saberGhoul2Collision` (default 1, `g_xcvar.h:58`) and `d_saberSPStyleDamage` (default 1, :61) a ±2 box (:3318-3319), else ±3×`saberBoxSize` (:3322-3323); without G2 collision: ±`saberBoxSize` or ±0.4×blade radius (:3326-3338). `saberBoxSize = d_saberBoxTraceSize (default 0) + 0.5 × blade radius` (:3290, :3310). It traces with `G2TRFLAG_NONE` (:3370, :3411, :3441) and calls `G_G2TraceCollide` when the hit is a client or a ghoul2 entity (:3374-3383, :3415-3424, :3455-3464); a G2 miss resets the trace to fraction 1, entity NONE. Saber-vs-saber uses `G_SaberCollide` with `G_BuildSaberFaces` (8 triangles around the blade, radius ×3) (:2269-2335, :2041-) when `g_saberBladeFaces` (default 1, :131). Masks come from the callers at :4468-4553 (`G_SPSaberDamageTraceLerped`, `clipmask` argument) and :7667-7807 (`MASK_PLAYERSOLID|CONTENTS_LIGHTSABER|MASK_SHOT`, or `CONTENTS_LIGHTSABER|CONTENTS_BODY` with the defender's `CONTENTS_BODY` removed around the saber-first trace, :7671-7777). Saber entities carry `CONTENTS_LIGHTSABER` and clipmask `MASK_PLAYERSOLID|CONTENTS_LIGHTSABER` (:311-317, :533-534) with a ±16 box (`SABER_BOX_SIZE`, :30, :411-412).

---

## 4. Callers

### 4.1 Dispatch

- Game: `trap->Trace` = `SV_Trace`; `trap->PointContents` = `SV_PointContents`; `trap->InPVS` = `SV_inPVS`; `trap->InPVSIgnorePortals` = `SV_inPVSIgnorePortals`; `trap->EntitiesInBox` = `SV_AreaEntities`; `trap->EntityContact` = `SV_EntityContact`; `trap->AreasConnected` = `CM_AreasConnected`; `trap->AdjustAreaPortalState` = `SV_AdjustAreaPortalState` (`server/sv_gameapi.cpp:1988-2005`).
- Server Pmove: `pmove.trace = SV_PMTrace` → `trap->Trace(..., capsule false, G2TRFLAG_NONE, useLod 10)` (`game/g_active.cpp:638-642, 673, 2503`), `pmove.pointcontents = trap->PointContents` (:674, :2504); masks `MASK_PLAYERSOLID`, `& ~CONTENTS_BODY` for spectators/dead, `| CONTENTS_MONSTERCLIP` for NPCs (:2495-2501).
- cgame Pmove: `CG_Trace` / `CG_PointContents` (`cgame/cg_predict.cpp:1491-1492, 1515-1521`).
- Bots: `BotImport_Trace` → `SV_Trace(..., MASK as given, useLod 10)` (`server/sv_bot.cpp:273-292`), `BotImport_EntityTrace` → `SV_ClipToEntity` (:299-318), `BotImport_PointContents` → `SV_PointContents(p, -1)` (:325-328), `BotImport_inPVS` → `SV_inPVS` (:335-338); botlib's `AAS_Trace`/`AAS_EntityCollision`/`AAS_PointContents`/`AAS_inPVS` use them (`botlib/be_aas_bspq3.cpp:141-184`); the AAS movement code mostly uses its own area trace `AAS_TraceClientBBox`. The MP game bots (`ai_*.cpp`) use waypoints and `trap->Trace` directly.
- Engine NPC navigator: `server/NPCNav/navigator.cpp:732` (box, `MASK_SOLID`), :1028 and :1086 (waypoint box, `MASK_SOLID|MONSTERCLIP|BOTCLIP`), :1982 (`clipmask|MONSTERCLIP|BOTCLIP`), PVS checks against entity 0 (:916, :947, :975) and :1325, :1399, :1978.
- No caller in MP passes `capsule != 0` (all `trap->Trace` calls pass `false`/`0`; `CM_TempModel(..., 0)` and `CM_Trace(..., 0)` in the cgame; `SVF_CAPSULE` is declared at `game/g_public.h:69` and never set). `trap->EntityContact` passes `false` (`game/g_active.cpp:545, 625`).

### 4.2 Live call sites per file (generated; includes the `CG_Trace`/`CG_G2Trace` wrapper definitions and callback wrappers in `cg_main.cpp`)

Traces (trap->Trace, pm->trace, localTrace, CG_Trace, CG_G2Trace, trap->CM_Trace, trap->CM_TransformedTrace). "point" = mins and maxs are `nullptr`/`vec3_origin`; "start==end" = zero-length (position) test; "G2" = asks for Ghoul2.

| File | traces | point | box | start==end | G2 |
|---|---|---|---|---|---|
| game/ai_main.cpp | 33 | 12 | 21 | 0 | 0 |
| game/bg_pmove.cpp | 33 | 4 | 29 | 3 | 0 |
| game/w_saber.cpp | 21 | 5 | 16 | 4 | 2 (+2 direct G2API) |
| game/g_weapon.cpp | 20 | 10 | 10 | 0 | 4 |
| game/NPC_AI_Jedi.cpp | 18 | 2 | 16 | 0 | 0 |
| game/ai_wpnav.cpp | 17 | 8 | 9 | 0 | 0 |
| game/g_items.cpp | 16 | 6 | 10 | 2 | 0 |
| game/g_nav.cpp | 13 | 0 | 13 | 4 | 0 |
| cgame/cg_players.cpp | 12 | 8 | 4 | 0 | 1 (+2 direct G2API) |
| game/w_force.cpp | 12 | 12 | 0 | 0 | 0 |
| cgame/cg_view.cpp | 10 | 2 | 8 | 0 | 0 |
| game/NPC_combat.cpp | 10 | 7 | 3 | 1 | 0 |
| game/g_scenario.cpp | 9 | 1 | 8 | 2 | 0 |
| cgame/cg_draw.cpp | 7 | 7 | 0 | 0 | 3 |
| game/NPC_senses.cpp | 7 | 7 | 0 | 0 | 0 |
| game/bg_saber.cpp | 7 | 0 | 7 | 0 | 0 |
| game/g_navnew.cpp | 7 | 0 | 7 | 0 | 0 |
| game/g_utils.cpp | 7 | 3 | 4 | 1 | 0 |
| cgame/cg_predict.cpp | 6 | 0 | 6 | 1 | 1 |
| game/NPC.cpp | 6 | 1 | 5 | 4 | 0 |
| game/g_misc.cpp | 6 | 2 | 4 | 0 | 0 |
| game/g_saga.cpp | 6 | 0 | 6 | 6 | 0 |
| cgame/cg_event.cpp | 5 | 2 | 3 | 0 | 2 |
| game/g_combat.cpp | 5 | 5 | 0 | 0 | 0 |
| game/g_vehicles.cpp | 5 | 0 | 5 | 1 | 0 |
| cgame/cg_main.cpp | 4 | 1 | 3 | 0 | 2 |
| game/bg_slidemove.cpp | 4 | 0 | 4 | 0 | 0 |
| game/g_cmds.cpp | 4 | 1 | 3 | 0 | 0 |
| game/g_exphysics.cpp | 4 | 0 | 4 | 1 | 0 |
| game/g_missile.cpp | 4 | 0 | 4 | 1 | 1 |
| 3 each: NPC_AI_GalakMech, NPC_AI_ImperialProbe, NPC_AI_Sniper, NPC_spawn, g_active, g_mover | 18 | 8 | 10 | 5 | 0 |
| 2 each: NPC_AI_Seeker, NPC_AI_Stormtrooper, NPC_behavior, g_turret, g_turret_G2, g_vehicleTurret | 12 | 11 | 1 | 0 | 0 |
| 1 each: cg_localents, NPC_AI_Grenadier, NPC_AI_Howler, NPC_AI_Interrogator, NPC_AI_MineMonster, NPC_AI_Rancor, NPC_AI_Remote, NPC_AI_Sentry, NPC_utils, g_object, g_target, g_trigger | 12 | 8 | 4 | 0 | 0 |
| **Total** | **360** | **133** | **227** | **36** | **16** |

Masks over all live traces: `MASK_SOLID` 83, `MASK_SHOT` 57, `MASK_PLAYERSOLID` 45, an entity `clipmask` (ent/NPC/self/saberent/veh/blocker) about 60, `pm->tracemask` 16, `CONTENTS_SOLID(|BODY)` ~21, `MASK_CAMERACLIP` 9, others (`MASK_OPAQUE`, `MASK_NPCSOLID`, `MASK_WATER`, `MASK_SOLID|CONTENTS_SHOTCLIP`, `CONTENTS_ALL`...) the rest.

Other queries (live): `trap->InPVS` 51 lines (about 53 calls) over 23 files (top: `w_force` 6, `NPC_combat` 6, `g_team` 5 calls on 4 lines, `NPC_AI_Jedi` 4, `NPC_behavior` 3 live of 6); `trap->PointContents` 9 (`NPC_AI_Stormtrooper` 2, `g_turret_G2`, `g_turret`, `g_saga`, `g_items`, `g_client`, `g_active`, `NPC` 1 each); `trap->EntitiesInBox` 29 in 16 files (`w_force` 4, then 2 each in `w_saber`, `g_utils`, `g_trigger`, `g_team`, `g_items`, `g_combat`, `g_client`, `g_active`, `NPC_utils`, `NPC_AI_Utils`); `trap->EntityContact` 2 (`g_active.cpp:545, 625`); `trap->InPVSIgnorePortals` 0 live (`NPC_behavior.cpp:441` commented); `trap->AdjustAreaPortalState` 7 (`g_mover.cpp:704, 743, 2375, 3046, 3055`, `g_spawn.cpp:875`, `g_main.cpp:2943`); `trap->AreasConnected` 0.

SP modules for scale (`gi.trace` text matches): `code/game` 250, `codeJK2/game` 195, `code/cgame` 6 + `CG_Trace` 20, `codeJK2/cgame` 5 + 17; `gi.inPVS` 59 / 54; `G2_COLLIDE|G2_RETURNONHIT` 32 / 20.

### 4.3 By system (details in Appendix A)

- **Pmove** (`game/bg_pmove.cpp`, `bg_slidemove.cpp`, `bg_saber.cpp`; runs on the server and in the cgame prediction): all with `pm->mins/maxs` or a derived box except 4 point traces (`PM_pitch_roll_for_slope` :350 `MASK_SOLID`, `PM_WaterEvents` :5130 `MASK_WATER`, `BG_VehTraceFromCamPos` :5262, `PM_RocketLock` :5305). Core movement: `PM_SlideMove` (`bg_slidemove.cpp:625`, up to 4 bumps, :584), `PM_StepSlideMove` (:820, :853, :871: down, up, down), `PM_GroundTrace` (`bg_pmove.cpp:3718`, 0.25 units down), `PM_GroundTraceMissed` (:3651, :3676), `PM_CorrectAllSolid` (:3590 zero-length, :3596), `PM_CheckDuck`/`PM_CanStand`/`PM_CheckFixMins` (:4001 zero-length, :3953, :3893, :3904), `PM_FootSlopeTrace` (:4256, :4260), `PM_SetWaterLevel` point contents (:3844, :3853, :3857), `PM_CheckWaterJump` (:2467, :2473), wall runs/jumps (:1226-1488), special jumps in `PM_CheckJump` (:1855-2332), `PM_TryRoll` (:3278), `PM_ItemUsable` (:5644-5668), `BG_VehicleAdjustBBoxForOrientation` zero-length (:8900), saber moves in `bg_saber.cpp` (:772, :1594, :1751, :1898, :1914, :1980, :2766). Masks: `pm->tracemask` (core), `MASK_PLAYERSOLID`, `MASK_SOLID`, `CONTENTS_SOLID|BODY`. Count: 33 + 4 + 7 live.
- **Weapons** (`g_weapon.cpp` 20, `g_missile.cpp` 4): hitscan point traces with `MASK_SHOT` (disruptor with G2 radius 1, :524/:701; non-G2 retries :530/:707; DEMP2 alt :1303; laser trap :2201; vehicle weapon :3947), muzzle validation box traces `MASK_SOLID|CONTENTS_SHOTCLIP` (`W_TraceSetStart` :189, `WP_TraceSetStart` :1444, `WP_AimFromMuzzle` :3320), melee/stun box `MASK_SHOT` (:3076, :3153), lob prediction (:1999), camera estimate `MASK_CAMERACLIP` (:3636, :3644), `G_RunMissile` (missile box, `ent->clipmask`, G2 first then retries, `g_missile.cpp:746, 766, 771, 792`).
- **Saber** (`w_saber.cpp`, 21 traces + 2 G2API + 3 InPVS + 2 EntitiesInBox): listed in Appendix A; G2 use in 3.5.
- **Force** (`w_force.cpp` 12): all point traces (`MASK_SHOT`/`MASK_SOLID`/`MASK_PLAYERSOLID`), plus 6 InPVS and 4 EntitiesInBox (lightning, drain, throw, telepathy).
- **NPC AI** (`NPC_*.cpp`): 100 lines in the appendix; mostly point LOS (`MASK_SHOT`, `MASK_OPAQUE`, `NPC->clipmask`) and box movement probes (`NPC->r.mins/maxs`, `clipmask|CONTENTS_BOTCLIP`), many InPVS.
- **Bot AI** (`ai_main.cpp` 33, `ai_wpnav.cpp` 17): LOS point traces `MASK_SOLID`, strafe/jump/duck probes with player boxes `MASK_PLAYERSOLID`, waypoint connection traces at map load.
- **Navigation** (`g_nav.cpp` 13, `g_navnew.cpp` 7): NPC box traces including zero-length tests.
- **Vehicles and turrets**: `G_VehicleTrace` (`g_vehicles.cpp:52`, box adjusted), impact probes (:1780, :1815-1839), turret LOS points (`g_turret*.cpp`, `g_vehicleTurret.cpp`).
- **Other game code**: `CanDamage` 5 point traces `MASK_SOLID` (`g_combat.cpp:4833-4863`), `G_RadiusDamage` area box (:4918), triggers (`G_TouchTriggers` EntitiesInBox + EntityContact, `g_active.cpp:511, 545`), mover push (`g_mover.cpp:338`), `G_TestEntityPosition` zero-length (:120, :123), `G_ExpandPointToBBox` (`g_utils.cpp:1822-1840`), `G_ClearTrace` (:1668), `TryUse` (:1446, :1602), items (`g_items.cpp`, 16), scenario harness (`g_scenario.cpp`, 9).
- **cgame**: camera (`cg_view.cpp`, `MASK_CAMERACLIP` boxes), crosshair (`cg_draw.cpp`, G2 point traces), saber marks and effects (`cg_players.cpp`), footsteps/shadows/splash (`trap->CM_Trace` world only), events (`cg_event.cpp`), fx callbacks for the client FX system (`C_Trace`, `C_G2Trace`, `C_G2Mark`, `C_PointContents`, `cgame/cg_main.cpp:93-154`), ragdoll callback (`CG_RagCallback` :271, `CG_Rag_Trace` `cg_players.cpp:3048`).

---

## 5. PVS and areas

- `CM_ClusterPVS(cluster)` (`cm_test.cpp:300-307`): returns `visibility + cluster*clusterBytes`, or `visibility` itself (the first row, or the all-ones row of an unvised map) when `cluster < 0`, `>= numClusters` or `!vised`. Visibility is stored uncompressed (`CMod_LoadVisibility`, `cm_load.cpp:460-479`; header numClusters/clusterBytes trusted from the file).
- `CM_PointLeafnum` (`cm_test.cpp:58-64`): returns 0 if no map.
- `CM_LeafCluster` / `CM_LeafArea` (`cm_load.cpp:848-862`): ERR_DROP on a bad leaf number.
- Areas: `areaPortals[numAreas²]` reference counts; `CM_AdjustAreaPortalState` (`cm_test.cpp:372-395`) ±1 both ways then re-floods all areas (`CM_FloodAreaConnections` :346-364, recursive `CM_FloodArea_r` :316-338, O(numAreas²)); `CM_AreasConnected` (:403-423) compares flood numbers, true with `cm_noAreas`; `CM_WriteAreaBits` (:439-464) ORs the bits of the areas in the same flood, all ones for `cm_noAreas` or area -1. Game side: `SV_AdjustAreaPortalState` uses the entity's `areanum/areanum2` and does nothing if `areanum2 == -1` (`server/sv_gameapi.cpp:468-477`); callers in 4.2.
- `SV_inPVS` (`server/sv_game.cpp:89-109`): cluster/area of both points, PVS bit test, then `CM_AreasConnected`. Callers: the game (`trap->InPVS`, 51 lines), bots (`sv_bot.cpp:337`), the navigator (`NPCNav/navigator.cpp`).
- `SV_inPVSIgnorePortals` (`server/sv_gameapi.cpp:438-456`): PVS bit only; no live caller.
- Snapshot selection, `SV_AddEntitiesVisibleFromPoint` (`server/sv_snapshot.cpp:368-541`), called from `SV_BuildClientSnapshot` with `ps->origin + viewheight` (:618-623): leaf/area/cluster of the eye (:388-390), `CM_WriteAreaBits` into `frame->areabits` (:393), PVS row (:395); per entity: linked, not `EF_PERMANENT`, flags `SVF_NOCLIENT`, `SVF_SINGLECLIENT`, `SVF_NOTSINGLECLIENT`, snapshot counter, `SVF_BROADCASTCLIENTS`, broadcast/own/portal entities always sent (:398-454); area test with `areanum` then `areanum2` (:456-464); cluster bits for the stored clusters, then the overflow range `l..lastCluster` (:466-498); optional distance cull `g_svCullDist` (:500-512); `SVF_PORTAL` recursion from `s.origin2` within `s.generic1` (:517-526). Area bits are inverted into a mask at the end (:633-635).
- Client renderer `R_inPVS` (`rd-vanilla/tr_world.cpp:1478`), used by `trap->R_InPVS` in `CG_DrawMiscStaticModels` (`cgame/cg_draw.cpp:7469`).

---

## 6. Suspected precision and correctness problems (all to re-verify)

6.1 **Brush de-duplication stops working after 65 535 queries (both trees).** `cbrush_t::checkcount` is `unsigned short` (`qcommon/cm_local.h:72`, same in `code`) and `clipMap_t::checkcount` is `int` (:146). The test `b->checkcount == local->checkcount` (`cm_trace.cpp:220, 631, 984`; `cm_test.cpp:107`) compares the promoted 16-bit stamp with the full int: once the counter passes 65 535 (each `CM_Trace`, i.e. every world trace and every entity clip, bumps it, `cm_trace.cpp:1190`) the stamp never matches again, so every brush that lies in several leaves is re-tested in each leaf for the rest of the map. Results stay the same because a re-test is idempotent (strict `<` against the current fraction, same flags), only CPU is lost; the int itself is a signed overflow after 2³¹ queries. Patches use an `int` stamp and are not affected. SP even keeps the counter across a respawn (`code/qcommon/cm_load.cpp:678`).

6.2 **`cm_playerCurveClip` inverted in MP.** `if (!cm_playerCurveClip->integer || !tw->isPoint) return;` (`codemp/qcommon/cm_patch.cpp:1263`) sits in a function called only for point traces (:1422-1425), so `cm_playerCurveClip 0` makes point traces (shots, LOS, saber point traces) pass through curves while player boxes still collide: the opposite of the name. SP's `&&` (`code/qcommon/cm_patch.cpp:1404`) is never true there, so SP ignores the cvar. Default 1 (`cm_load.cpp:600`, `CVAR_ARCHIVE_ND|CVAR_CHEAT`): no effect unless changed.

6.3 **Spurious Ghoul2 test of entity 0 in MP `SV_ClipMoveToEntities`.** `CM_Trace` memsets the result, so `trace.entityNum` is 0 after a box miss (`cm_trace.cpp:1196`); it is only set for allsolid/startsolid/closer hits (`server/sv_world.cpp:618-639`). The G2 condition `trace.entityNum == touch->s.number` (:690) is therefore true for client 0 whenever its abs box overlaps the move box, even when its bbox was missed: a full G2 collision runs, and if the mesh is hit (mesh outside the bbox, or the conservative radius test 6.5) `clip->trace.endpos` and `plane.normal` are replaced (:759-760) while `fraction` and `entityNum` stay those of the world/other entity/none. Before: a disruptor shot passing just beside client 0's box can report its end position on client 0's model with `fraction = 1`. SP has the same pattern (`code/server/sv_world.cpp:713`), where a new record overwrites only `plane.normal` (:776-785).

6.4 **G2 result mixes two hits.** After a G2 hit, `endpos`/`normal` come from the mesh but `fraction` and `plane.dist` stay the bbox entry (`server/sv_world.cpp:758-760`); callers using `fraction` and `endpos` together see inconsistent values. Design, but it must be kept for identical results.

6.5 **MP radius G2 test: division by zero and approximate hits.** `dist = side / side2` (`rd-vanilla/G2_misc.cpp:1218`, `rd-dedicated/G2_misc.cpp:1218`) has no guard when the ray is parallel to the triangle plane (SP guards with `1E-8f`, `code/rd-vanilla/G2_misc.cpp:1268`): inf/NaN position copied into `trace.endpos` by `SV_ClipMoveToEntities`. The triangle acceptance is a vertex slab test (a triangle whose vertices straddle the prism diagonally is accepted, :1153-1160) and the hit point is the infinite-plane intersection, which can lie outside the triangle or the segment; `mDistance` is a length, so a point behind the start sorts as near. Used by every THICK or box G2 trace (disruptor, missiles, kicks, grabs, concussion alt).

6.6 **16-record cap drops nearer hits.** `G2_TracePolys` and `G2_RadiusTracePolys` stop everything when the 16 records are full (`G2_misc.cpp:1046-1053, 1231-1235`) in surface-traversal order, before the distance sort; with overlapping surfaces the nearest hit can be lost (both trees).

6.7 **PVS with a point in solid.** `SV_inPVS` and `SV_inPVSIgnorePortals` read `mask[cluster >> 3]` with `cluster = -1` for the second point (`server/sv_game.cpp:104`, `server/sv_gameapi.cpp:453`): one byte before the visibility buffer. When the first point is in solid, `CM_ClusterPVS(-1)` returns row 0 (`cm_test.cpp:302-304`) and the test runs against cluster 0's visibility. Same in `SV_AddEntitiesVisibleFromPoint` for an eye in solid (`sv_snapshot.cpp:390-395`).

6.8 **Snapshot overflow-cluster test inverted.** For entities touching more than 16 clusters: `for (; l <= lastCluster; l++) if visible break; if (l == lastCluster) continue;` (`server/sv_snapshot.cpp:483-491`): if only `lastCluster` itself is visible the entity is culled; if none of the range is visible `l` ends at `lastCluster + 1` and the entity is sent. Also `if (svEnt->lastCluster)` (:483) treats cluster 0 as "no overflow" and culls. The range scans cluster numbers, not the entity's clusters (conservative).

6.9 **Entity hit planes stay in model space.** `CM_TransformedBoxTrace` rotates the normal back but leaves `plane.dist`, `type`, `signbits` in the entity's local frame (`cm_trace.cpp:1494-1498`, SP :933-942). No MP game/cgame code reads them (no `plane.dist`/`type`/`signbits` use in `codemp/game`, `codemp/cgame`); botlib copies them (`server/sv_bot.cpp:283-286`).

6.10 **Rotated brush models use an unrotated box** (documented, `cm_trace.cpp:1472-1477`): rotating doors and movers collide approximately with player boxes.

6.11 **SP back-rotation of the normal is not the inverse** for rotations on more than one axis: `AngleVectors(-angles)` (`code/qcommon/cm_trace.cpp:934-941`) instead of the transpose used by MP.

6.12 **Submodel handles 510/511 collide with real submodels.** `MAX_SUBMODELS = 512`, `CAPSULE = 510`, `BOX = 511` (`cm_local.h:31-33`); the load check allows up to 512 (`cm_load.cpp:123`) and `CM_ClipHandleToModel` tests `handle < numSubModels` first (:788), so on a map with ≥ 512 submodels the box handle returns submodel 511 and every entity box clip uses it; with sub-BSPs the total can reach 511 and the sub-BSP model at index 511 is unreachable (box intercepts). SP notes it (`code/qcommon/cm_load.cpp:140`).

6.13 **Capsules cannot work in MP.** `CM_ClipHandleToModel` has no `CAPSULE_MODEL_HANDLE` case (`cm_load.cpp:780-818`): `SV_ClipHandleForEntity` with `SVF_CAPSULE` (`server/sv_world.cpp:46-48`) followed by any trace or `CM_ModelBounds` would ERR_DROP. Dead in practice (4.1).

6.14 **World position tests differ between trees.** MP sends every world `start == end` query through `CM_TraceThroughTree` with `isPoint = false` (1.4 step 7): non-axial nodes use offset 2048 even for points (slow, e.g. the renderer roof cull loop `rd-vanilla/tr_world.cpp:187`), and a box inside a patch is never `startsolid` (the box facet test needs `d1 > d2`, `cm_patch.cpp:1371`). SP uses `CM_PositionTest` + `CM_PositionTestInPatchCollide` (cross test), which can report startsolid against patches. MP's `CM_PositionTest` and `CM_TestBoxInBrush` are reachable only for inline models.

6.15 **Order-dependent flags.** `CM_TraceThroughLeaf` returns at the first `fraction == 0` (`cm_trace.cpp:642-644, 668-670`), `CM_TraceThroughTree` prunes on `fraction <= p1f` (:1048), and `SV_ClipMoveToEntities` stops at allsolid (`sv_world.cpp:558`): `startsolid`, `allsolid`, `contents` and, for equal fractions, `plane/surfaceFlags/contents` depend on the visiting order (tree order, leaf brush order, entity sector order).

6.16 **Mixed double/float arithmetic.** `SURFACE_CLIP_EPSILON` is a `double` (`shared/qcommon/q_collision.h:32`): `(d1 - SURFACE_CLIP_EPSILON) / (d1 - d2)` (`cm_patch.cpp:1334, 1372, 1383`), the tree split fractions with `idist = 1.0/(t1-t2)` (`cm_trace.cpp:1106-1115`) and `(mins+maxs)*0.5` (:1219) are evaluated in double and rounded once to float; `Q_fabs` is double (`q_libm.h:131`). A float-only rewrite would not be bit-identical. MP's multiply-compare in `CM_PlaneCollision` (:496, :510) and SP's divide-compare (:427-445) can also pick different planes on near-equal fractions.

6.17 **Client prediction clips differently from the server.** The cgame uses the integer box decoded from `s.solid` (`cg_predict.cpp:259-266`) instead of `r.mins/r.maxs`, ignores entity contents against the mask (every solid entity is hit), merges with `allsolid || fraction <` and drops an earlier startsolid (:285-294; server keeps it, `sv_world.cpp:630-639`), places bmodels at `BG_EvaluateTrajectory(pos, cg.physicsTime)` (:252) and players at `lerpOrigin`.

6.18 **SP trace pipeline precision.** `SV_Trace` traces entities over the shortened segment and multiplies the fraction by `world_frac` (`code/server/sv_world.cpp:859-863, 907-908`); `SV_PointContents` uses `s.origin/s.angles` (:945), possibly stale for movers.

6.19 **BSP loader trusts the file.** No bounds checks on `planeNum` (`cm_load.cpp:190, 413-414`), `firstSide/numSides` (:240-241), node children, leafbrush/leafsurface indices, patch `shaderNum` (:536-538, brushes and sides do check, :244, :416), patch `firstVert + width*height` against the vertex lump (:529), the visibility header against the lump size (:476-478), or `numAreas` against `MAX_MAP_AREA_BYTES*8 = 256` (`CM_WriteAreaBits` writes `(numAreas+7)>>3` bytes into the 32-byte `frame->areabits`, `cm_test.cpp:445-461`, `sv_snapshot.cpp:393`). A malformed map reads or writes out of bounds. `CMod_LoadSubmodels` increments an uninitialized `out` (:127).

6.20 **G2 root yaw may not match the skeleton.** The server builds the player skeleton around the legs yaw from `BG_G2PlayerAngles` (`game/w_saber.cpp:7340`, `properAngles` becomes the legs angles), but G2 traces orient the model with `s.apos.trBase` (`server/sv_world.cpp:716-718`) or `ps.viewangles[YAW]` (`game/w_saber.cpp:1979-1986`), the cgame with `lerpAngles[YAW]`. When the legs lag the view (turning in place) the traced mesh may be rotated relative to the rendered one; the three paths also use different origins (`r.currentOrigin`, `ps.origin`, `lerpOrigin`). Low confidence: needs a check of how the root yaw enters `G2_ConstructGhoulSkeleton`.

6.21 **Wasted work (not bugs):** unused vertex normals in skinning (`G2_misc.cpp:379-381, 419-421`); full re-skin and bone re-evaluation per G2 call (3.2); MP entity pass not limited to the world hit (`sv_world.cpp:825`); non-axial offset 2048 (`cm_trace.cpp:1090`); sub-BSP models tested brute force (1.4); dead code: `CM_TraceToLeaf` (MP), `CM_GenericBoxCollide`, `CM_CalcExtents`, `CM_StoreBrushes`, SP `CM_TraceThroughBrush(tw, trace, brush, infoOnly)` and `CM_PlaneCollision`, SP `CM_PreparePatchCollide/CM_GridAlloc/CM_GridDealloc`, `CM_CullWorldBox` (both), MP capsule code.

---

## 7. Constraints for a faster hierarchy with identical results

- The exact brush/patch tests (`CM_PlaneCollision`, `CM_TraceThroughBrush`, `CM_CheckFacetPlane`, `CM_TracePointThroughPatchCollide`) must keep their expression shapes and double promotions (6.16) and `-ffp-contract=off`/`/fp:precise`.
- Fractions are order-independent (minimum with strict `<`), but `startsolid/allsolid/contents` and tie-breaking are not (6.15). Identical results need the same first-encounter order: BSP near-side-first traversal with the same split fractions (the 2048 offset decides which subtrees are visited and in what order, :1095-1153), leaf brush order, then patches after brushes per leaf, early exit at fraction 0, and the `fraction <= p1f` prune. A hierarchy that visits a different set or order can change `startsolid`/`allsolid` when the result reaches fraction 0, and the reported plane/surface for exact ties.
- The current de-duplication is effectively off after 65 535 queries (6.1); re-tests do not change results, so a working de-duplication is result-neutral.
- Entity clipping order is the sector tree order (`SV_AreaEntities_r`), with stop at allsolid; G2 refinement rewrites `endpos/normal` only (6.3, 6.4).
- The MP world position test path is the sweep path with `isPoint = false` (6.14).
- Shared mutable state (1.6) is the obstacle to parallel traces: per-query visited marks, no global temp box, no global G2 matrices/heap would be needed.

## Appendix A. Every call site (multiplayer game and cgame)

Generated from the sources: file:line, enclosing function, call text (`contentsFlags_t::` and `g2TraceFlags_t::` prefixes removed, continuation lines joined, cut at 230 characters). Patterns: trap->Trace, trap->PointContents, trap->InPVS, trap->InPVSIgnorePortals, trap->EntityContact, trap->EntitiesInBox, trap->G2API_CollisionDetect(Cache), pm->trace, pm->pointcontents, localTrace, CG_Trace, CG_G2Trace, CG_PointContents, trap->CM_*, trap->R_InPVS. The trap->Trace argument order is (results, start, mins, maxs, end, passEnt, mask, capsule, g2TraceFlags, useLod); pm->trace and CG_Trace are (results, start, mins, maxs, end, passEnt, mask); trap->CM_Trace is (results, start, end, mins, maxs, model, mask, capsule).

### Pmove and shared bg code (src/codemp/game/bg_*.cpp, run by game and cgame): 49 lines

```text
game/bg_pmove.cpp:350  PM_pitch_roll_for_slope  pm->trace(&trace, pm->ps->origin, vec3_origin, vec3_origin, endspot, forwhom->s.number, MASK_SOLID);
game/bg_pmove.cpp:702  PM_HoverTrace  pm->trace(trace, pm->ps->origin, pm->mins, pm->maxs, point, pm->ps->clientNum, traceContents);
game/bg_pmove.cpp:1226  PM_AdjustAngleForWallRun  pm->trace(&trace, ps->origin, mins, maxs, traceTo, ps->clientNum, MASK_PLAYERSOLID);
game/bg_pmove.cpp:1239  PM_AdjustAngleForWallRun  pm->trace(&trace2, pm->ps->origin, mins, maxs, traceTo2, pm->ps->clientNum, MASK_PLAYERSOLID);
game/bg_pmove.cpp:1318  PM_AdjustAngleForWallRunUp  pm->trace(&trace, ps->origin, mins, maxs, traceTo, ps->clientNum, MASK_PLAYERSOLID);
game/bg_pmove.cpp:1327  PM_AdjustAngleForWallRunUp  pm->trace(&trace2, top, pm->mins, pm->maxs, bottom, ps->clientNum, MASK_PLAYERSOLID);
game/bg_pmove.cpp:1351  PM_AdjustAngleForWallRunUp  pm->trace(&trace2, ps->origin, mins, maxs, traceTo, ps->clientNum, MASK_PLAYERSOLID);
game/bg_pmove.cpp:1488  PM_AdjustAngleForWallJump  pm->trace(&trace, ps->origin, mins, maxs, traceTo, ps->clientNum, MASK_PLAYERSOLID);
game/bg_pmove.cpp:1855  PM_CheckJump  pm->trace(&trace, pm->ps->origin, pm->mins, pm->maxs, back, pm->ps->clientNum, pm->tracemask);
game/bg_pmove.cpp:1982  PM_CheckJump  pm->trace(&trace, pm->ps->origin, mins, maxs, traceto, pm->ps->clientNum, contents);
game/bg_pmove.cpp:2080  PM_CheckJump  pm->trace(&trace, pm->ps->origin, mins, maxs, traceto, pm->ps->clientNum, CONTENTS_SOLID | CONTENTS_BODY);
game/bg_pmove.cpp:2126  PM_CheckJump  pm->trace(&trace, pm->ps->origin, mins, maxs, traceto, pm->ps->clientNum, CONTENTS_SOLID | CONTENTS_BODY);
game/bg_pmove.cpp:2239  PM_CheckJump  pm->trace(&trace, pm->ps->origin, mins, maxs, traceto, pm->ps->clientNum, contents); // FIXME: clip brushes too?
game/bg_pmove.cpp:2332  PM_CheckJump  pm->trace(&trace, pm->ps->origin, mins, maxs, traceto, pm->ps->clientNum, CONTENTS_SOLID); // FIXME: clip brushes too?
game/bg_pmove.cpp:2467  PM_CheckWaterJump  cont = pm->pointcontents(spot, pm->ps->clientNum);
game/bg_pmove.cpp:2473  PM_CheckWaterJump  cont = pm->pointcontents(spot, pm->ps->clientNum);
game/bg_pmove.cpp:3278  PM_TryRoll  pm->trace(&trace, pm->ps->origin, mins, maxs, traceto, pm->ps->clientNum, CONTENTS_SOLID);
game/bg_pmove.cpp:3590  PM_CorrectAllSolid  pm->trace(trace, point, pm->mins, pm->maxs, point, pm->ps->clientNum, pm->tracemask);
game/bg_pmove.cpp:3596  PM_CorrectAllSolid  pm->trace(trace, pm->ps->origin, pm->mins, pm->maxs, point, pm->ps->clientNum, pm->tracemask);
game/bg_pmove.cpp:3651  PM_GroundTraceMissed  pm->trace(&trace, pm->ps->origin, pm->mins, pm->maxs, point, pm->ps->clientNum, pm->tracemask);
game/bg_pmove.cpp:3676  PM_GroundTraceMissed  pm->trace(&trace, pm->ps->origin, pm->mins, pm->maxs, point, pm->ps->clientNum, pm->tracemask);
game/bg_pmove.cpp:3718  PM_GroundTrace  pm->trace(&trace, pm->ps->origin, pm->mins, pm->maxs, point, pm->ps->clientNum, pm->tracemask);
game/bg_pmove.cpp:3844  PM_SetWaterLevel  cont = pm->pointcontents(point, pm->ps->clientNum);
game/bg_pmove.cpp:3853  PM_SetWaterLevel  cont = pm->pointcontents(point, pm->ps->clientNum);
game/bg_pmove.cpp:3857  PM_SetWaterLevel  cont = pm->pointcontents(point, pm->ps->clientNum);
game/bg_pmove.cpp:3893  PM_CheckFixMins  pm->trace(&trace, pm->ps->origin, curMins, curMaxs, end, pm->ps->clientNum, pm->tracemask);
game/bg_pmove.cpp:3904  PM_CheckFixMins  pm->trace(&trace, pm->ps->origin, curMins, curMaxs, end, pm->ps->clientNum, pm->tracemask);
game/bg_pmove.cpp:3953  PM_CanStand  pm->trace(&trace, start, lineMins, lineMaxs, end, pm->ps->clientNum, pm->tracemask);
game/bg_pmove.cpp:4001  PM_CheckDuck  pm->trace(&solidTr, pm->ps->origin, pm->mins, pm->maxs, pm->ps->origin, pm->ps->m_iVehicleNum, pm->tracemask);
game/bg_pmove.cpp:4256  PM_FootSlopeTrace  pm->trace(&trace, footLOrg, footMins, footMaxs, footLBot, pm->ps->clientNum, pm->tracemask);
game/bg_pmove.cpp:4260  PM_FootSlopeTrace  pm->trace(&trace, footROrg, footMins, footMaxs, footRBot, pm->ps->clientNum, pm->tracemask);
game/bg_pmove.cpp:5130  PM_WaterEvents  pm->trace(&tr, start, vec3_origin, vec3_origin, end, pm->ps->clientNum, MASK_WATER);
game/bg_pmove.cpp:5262  BG_VehTraceFromCamPos  pm->trace(camTrace, camPos, vec3_origin, vec3_origin, extraEnd, bgEnt->s.number, CONTENTS_SOLID | CONTENTS_BODY);
game/bg_pmove.cpp:5305  PM_RocketLock  pm->trace(&tr, muzzlePoint, nullptr, nullptr, ang, pm->ps->clientNum, MASK_PLAYERSOLID);
game/bg_pmove.cpp:5644  PM_ItemUsable  pm->trace(&tr, ps->origin, mins, maxs, trtest, ps->clientNum, MASK_PLAYERSOLID);
game/bg_pmove.cpp:5664  PM_ItemUsable  pm->trace(&tr, ps->origin, mins, maxs, dest, ps->clientNum, MASK_SHOT);
game/bg_pmove.cpp:5668  PM_ItemUsable  pm->trace(&tr, pos, mins, maxs, dest, ps->clientNum, MASK_SOLID);
game/bg_pmove.cpp:8900  BG_VehicleAdjustBBoxForOrientation  localTrace(&trace, origin, newMins, newMaxs, origin, clientNum, tracemask);
game/bg_saber.cpp:772  PM_CheckStabDown  pm->trace(&tr, pm->ps->origin, trmins, trmaxs, fwd, pm->ps->clientNum, MASK_PLAYERSOLID);
game/bg_saber.cpp:1594  PM_CanBackstab  pm->trace(&tr, pm->ps->origin, trmins, trmaxs, back, pm->ps->clientNum, MASK_PLAYERSOLID);
game/bg_saber.cpp:1751  PM_SomeoneInFront  pm->trace(tr, pm->ps->origin, trmins, trmaxs, back, pm->ps->clientNum, MASK_PLAYERSOLID);
game/bg_saber.cpp:1898  PM_GroundDistance  pm->trace(&tr, pm->ps->origin, pm->mins, pm->maxs, down, pm->ps->clientNum, MASK_SOLID);
game/bg_saber.cpp:1914  PM_WalkableGroundDistance  pm->trace(&tr, pm->ps->origin, pm->mins, pm->maxs, down, pm->ps->clientNum, MASK_SOLID);
game/bg_saber.cpp:1980  PM_CheckEnemyPresence  pm->trace(&tr, pm->ps->origin, tMins, tMaxs, tTo, pm->ps->clientNum, MASK_PLAYERSOLID);
game/bg_saber.cpp:2766  PM_WeaponLightsaber  pm->trace(&sabTr, pm->ps->origin, sabMins, sabMaxs, minFwd, pm->ps->clientNum, MASK_PLAYERSOLID);
game/bg_slidemove.cpp:625  PM_SlideMove  pm->trace(&trace, pm->ps->origin, pm->mins, pm->maxs, end, pm->ps->clientNum, pm->tracemask);
game/bg_slidemove.cpp:820  PM_StepSlideMove  pm->trace(&trace, start_o, pm->mins, pm->maxs, down, pm->ps->clientNum, pm->tracemask);
game/bg_slidemove.cpp:853  PM_StepSlideMove  pm->trace(&trace, start_o, pm->mins, pm->maxs, up, pm->ps->clientNum, pm->tracemask);
game/bg_slidemove.cpp:871  PM_StepSlideMove  pm->trace(&trace, pm->ps->origin, pm->mins, pm->maxs, down, pm->ps->clientNum, pm->tracemask);
```

### Weapons and missiles (g_weapon.cpp, g_missile.cpp): 25 lines

```text
game/g_missile.cpp:746  G_RunMissile  trap->Trace(&tr, ent->r.currentOrigin, ent->r.mins, ent->r.maxs, origin, passent, ent->clipmask, false, G2TRFLAG_DOGHOULTRACE | G2TRFLAG_GETSURFINDEX | G2TRFLAG_THICK | G2TRFLAG_HITCORPSES, g_g2TraceLod.integer);
game/g_missile.cpp:766  G_RunMissile  trap->Trace(&tr, ent->r.currentOrigin, ent->r.mins, ent->r.maxs, origin, passent, ent->clipmask, false, G2TRFLAG_NONE, 0);
game/g_missile.cpp:771  G_RunMissile  trap->Trace(&tr, ent->r.currentOrigin, ent->r.mins, ent->r.maxs, ent->r.currentOrigin, passent, ent->clipmask, false, G2TRFLAG_NONE, 0);
game/g_missile.cpp:792  G_RunMissile  trap->Trace(&trG, ent->r.currentOrigin, ent->r.mins, ent->r.maxs, lowerOrg, passent, ent->clipmask, false, G2TRFLAG_NONE, 0);
game/g_weapon.cpp:189  W_TraceSetStart  trap->Trace(&tr, eyePoint, mins, maxs, start, ent->s.number, MASK_SOLID | CONTENTS_SHOTCLIP, false, G2TRFLAG_NONE, 0);
game/g_weapon.cpp:524  WP_DisruptorMainFire  trap->Trace(&tr, start, nullptr, nullptr, end, ignore, MASK_SHOT, false, G2TRFLAG_DOGHOULTRACE | G2TRFLAG_GETSURFINDEX | G2TRFLAG_THICK | G2TRFLAG_HITCORPSES, g_g2TraceLod.integer);
game/g_weapon.cpp:530  WP_DisruptorMainFire  trap->Trace(&tr, start, nullptr, nullptr, end, ignore, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/g_weapon.cpp:701  WP_DisruptorAltFire  trap->Trace(&tr, start, nullptr, nullptr, end, skip, MASK_SHOT, false, G2TRFLAG_DOGHOULTRACE | G2TRFLAG_GETSURFINDEX | G2TRFLAG_THICK | G2TRFLAG_HITCORPSES, g_g2TraceLod.integer);
game/g_weapon.cpp:707  WP_DisruptorAltFire  trap->Trace(&tr, start, nullptr, nullptr, end, skip, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/g_weapon.cpp:1157  DEMP2_AltRadiusDamage  numListedEntities = trap->EntitiesInBox(mins, maxs, iEntityList, MAX_GENTITIES);
game/g_weapon.cpp:1303  WP_DEMP2_AltFire  trap->Trace(&tr, start, nullptr, nullptr, end, ent->s.number, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/g_weapon.cpp:1444  WP_TraceSetStart  trap->Trace(&tr, ent->client->ps.origin, mins, maxs, start, ent->s.number, MASK_SOLID | CONTENTS_SHOTCLIP, false, G2TRFLAG_NONE, 0);
game/g_weapon.cpp:1999  WP_LobFire  trap->Trace(&trace, lastPos, mins, maxs, testPos, ignoreEntNum, clipmask, false, G2TRFLAG_NONE, 0);
game/g_weapon.cpp:2201  laserTrapThink  trap->Trace(&tr, ent->r.currentOrigin, nullptr, nullptr, end, ent->s.number, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/g_weapon.cpp:2810  WP_FireConcussionAlt  trap->Trace(&tr, start, shot_mins, shot_maxs, end, skip, MASK_SHOT, false, G2TRFLAG_DOGHOULTRACE | G2TRFLAG_GETSURFINDEX | G2TRFLAG_HITCORPSES, g_g2TraceLod.integer);
game/g_weapon.cpp:2815  WP_FireConcussionAlt  trap->Trace(&tr, start, shot_mins, shot_maxs, end, skip, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/g_weapon.cpp:3076  WP_FireStunBaton  trap->Trace(&tr, muzzleStun, mins, maxs, end, ent->s.number, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/g_weapon.cpp:3153  WP_FireMelee  trap->Trace(&tr, muzzlePunch, mins, maxs, end, ent->s.number, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/g_weapon.cpp:3289  WP_AimPoint  trap->Trace(&tr, from, nullptr, nullptr, end, passEntityNum, CONTENTS_SOLID | CONTENTS_BODY, false, G2TRFLAG_DOGHOULTRACE, g_g2TraceLod.integer);
game/g_weapon.cpp:3320  WP_AimFromMuzzle  trap->Trace(&tr, eyes, nullptr, nullptr, muzzle, ent->s.number, MASK_SOLID | CONTENTS_SHOTCLIP, false, G2TRFLAG_NONE, 0);
game/g_weapon.cpp:3636  G_EstimateCamPos  trap->Trace(&trace, cameraFocusLoc, cameramins, cameramaxs, cameraCurTarget, ignoreEntNum, MASK_CAMERACLIP, false, G2TRFLAG_NONE, 0);
game/g_weapon.cpp:3644  G_EstimateCamPos  trap->Trace(&trace, cameraCurTarget, cameramins, cameramaxs, cameraCurLoc, ignoreEntNum, MASK_CAMERACLIP, false, G2TRFLAG_NONE, 0);
game/g_weapon.cpp:3764  WP_VehCheckTraceFromCamPos  trap->Trace(&trace, start, vec3_origin, vec3_origin, end, ent->s.number, CONTENTS_SOLID | CONTENTS_BODY, false, G2TRFLAG_NONE, 0);
game/g_weapon.cpp:3947  FireVehicleWeapon  trap->Trace(&trace, ent->r.currentOrigin, vec3_origin, vec3_origin, end, ent->s.number, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/g_weapon.cpp:4530  SP_emplaced_gun  trap->Trace(&tr, ent->s.origin, ent->r.mins, ent->r.maxs, down, ent->s.number, MASK_SOLID, false, G2TRFLAG_NONE, 0);
```

### Saber (w_saber.cpp): 28 lines

```text
game/w_saber.cpp:791  G_G2PlayerAngles  if (clEnt && clEnt->inuse && clEnt->client && trap->InPVS(clEnt->client->ps.origin, ent->client->ps.origin)) { // this client can see him
game/w_saber.cpp:1244  WP_SabersCheckLock2  trap->Trace(&trace, attacker->r.currentOrigin, attacker->r.mins, attacker->r.maxs, newOrg, attacker->s.number, attacker->clipmask, false, G2TRFLAG_NONE, 0);
game/w_saber.cpp:1258  WP_SabersCheckLock2  trap->Trace(&trace, defender->r.currentOrigin, defender->r.mins, defender->r.maxs, newOrg, defender->s.number, defender->clipmask, false, G2TRFLAG_NONE, 0);
game/w_saber.cpp:1989  G_G2TraceCollide  trap->G2API_CollisionDetectCache(G2Trace, g2Hit->ghoul2, angles, g2HitOrigin, level.time, g2Hit->s.number, lastValidStart, lastValidEnd, g2Hit->modelScale, 0, g_g2TraceLod.integer, fRadius);
game/w_saber.cpp:1993  G_G2TraceCollide  trap->G2API_CollisionDetect(G2Trace, g2Hit->ghoul2, angles, g2HitOrigin, level.time, g2Hit->s.number, lastValidStart, lastValidEnd, g2Hit->modelScale, 0, g_g2TraceLod.integer, fRadius);
game/w_saber.cpp:3173  WP_SaberRadiusDamage  numEnts = trap->EntitiesInBox(mins, maxs, radiusEnts, 128);
game/w_saber.cpp:3370  CheckSaberDamage  trap->Trace(&tr, saberEnd, saberTrMins, saberTrMaxs, saberStart, self->s.number, trMask, false, G2TRFLAG_NONE, 0);
game/w_saber.cpp:3411  CheckSaberDamage  trap->Trace(&tr, saberEnd, saberTrMins, saberTrMaxs, saberStart, self->s.number, trMask, false, G2TRFLAG_NONE, 0);
game/w_saber.cpp:3441  CheckSaberDamage  trap->Trace(&tr, saberStart, saberTrMins, saberTrMaxs, saberEndExtrapolated, self->s.number, trMask, false, G2TRFLAG_NONE, 0);
game/w_saber.cpp:4708  WP_SaberStartMissileBlockCheck  numListedEntities = trap->EntitiesInBox(mins, maxs, entityList, MAX_GENTITIES);
game/w_saber.cpp:4736  WP_SaberStartMissileBlockCheck  trap->Trace(&tr, myEyes, nullptr, nullptr, ent->client->ps.origin, self->s.number, MASK_PLAYERSOLID, false, G2TRFLAG_NONE, 0);
game/w_saber.cpp:4873  WP_SaberStartMissileBlockCheck  trap->Trace(&trace, ent->r.currentOrigin, ent->r.mins, ent->r.maxs, traceTo, ent->s.number, ent->clipmask, false, G2TRFLAG_NONE, 0);
game/w_saber.cpp:4879  WP_SaberStartMissileBlockCheck  trap->Trace(&trace, ent->r.currentOrigin, ent->r.mins, ent->r.maxs, traceTo, ent->s.number, ent->clipmask, false, G2TRFLAG_NONE, 0);
game/w_saber.cpp:4983  CheckThrownSaberDamaged  trap->InPVS(ent->client->ps.origin, saberent->r.currentOrigin) && ent->client->sess.sessionTeam != team_t::TEAM_SPECTATOR &&
game/w_saber.cpp:4999  CheckThrownSaberDamaged  trap->Trace(&tr, saberent->r.currentOrigin, nullptr, nullptr, ent->client->ps.origin, saberent->s.number, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/w_saber.cpp:5077  CheckThrownSaberDamaged  ent->s.number != saberent->s.number && (noDCheck || trap->InPVS(ent->r.currentOrigin, saberent->r.currentOrigin))) { // hit a non-client
game/w_saber.cpp:5101  CheckThrownSaberDamaged  trap->Trace(&tr, saberent->r.currentOrigin, nullptr, nullptr, entOrigin, saberent->s.number, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/w_saber.cpp:5233  saberMoveBack  trap->Trace(&tr, oldOrg, mins, maxs, compensatedOrigin, ent->r.ownerNum, MASK_PLAYERSOLID, false, G2TRFLAG_NONE, 0);
game/w_saber.cpp:5320  MakeDeadSaber  trap->Trace(&tr, startorg, saberent->r.mins, saberent->r.maxs, startorg, saberent->s.number, saberent->clipmask, false, G2TRFLAG_NONE, 0);
game/w_saber.cpp:5323  MakeDeadSaber  trap->Trace(&tr, startorg, saberent->r.mins, saberent->r.maxs, startorg, saberent->s.number, saberent->clipmask, false, G2TRFLAG_NONE, 0);
game/w_saber.cpp:5563  saberKnockDown  trap->Trace(&tr, saberent->r.currentOrigin, saberent->r.mins, saberent->r.maxs, saberent->r.currentOrigin, saberent->s.number, saberent->clipmask, false, G2TRFLAG_NONE, 0);
game/w_saber.cpp:5568  saberKnockDown  trap->Trace(&tr, saberent->r.currentOrigin, saberent->r.mins, saberent->r.maxs, saberent->r.currentOrigin, saberent->s.number, saberent->clipmask, false, G2TRFLAG_NONE, 0);
game/w_saber.cpp:6196  saberFirstThrown  trap->Trace(&tr, traceFrom, nullptr, nullptr, traceTo, saberOwn->s.number, MASK_PLAYERSOLID, false, G2TRFLAG_NONE, 0);
game/w_saber.cpp:6199  saberFirstThrown  trap->Trace(&tr, traceFrom, nullptr, nullptr, traceTo, saberOwn->s.number, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/w_saber.cpp:6490  G_KickTrace  trap->Trace(&trace, traceOrg, kickMins, kickMaxs, traceEnd, ent->s.number, MASK_SHOT, false, G2TRFLAG_DOGHOULTRACE | G2TRFLAG_GETSURFINDEX | G2TRFLAG_THICK | G2TRFLAG_HITCORPSES, g_g2TraceLod.integer);
game/w_saber.cpp:6496  G_KickTrace  trap->Trace(&trace, traceOrg, kickMins, kickMaxs, traceEnd, ent->s.number, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/w_saber.cpp:6865  G_GrabSomeMofos  trap->Trace(&trace, self->client->ps.origin, grabMins, grabMaxs, pos, self->s.number, MASK_SHOT, false, G2TRFLAG_DOGHOULTRACE | G2TRFLAG_GETSURFINDEX | G2TRFLAG_THICK | G2TRFLAG_HITCORPSES, g_g2TraceLod.integer);
game/w_saber.cpp:7060  WP_SaberPositionUpdate  trap->Trace(&trace, self->client->ps.origin, self->r.mins, self->r.maxs, idealSpot, self->s.number, self->clipmask, false, G2TRFLAG_NONE, 0);
```

### Force powers (w_force.cpp): 22 lines

```text
game/w_force.cpp:1010  ForceTeamHeal  trap->InPVS(self->client->ps.origin, ent->client->ps.origin)) {
game/w_force.cpp:1099  ForceTeamForceReplenish  ForcePowerUsableOn(self, ent, forcePowers_t::FP_TEAM_FORCE) && trap->InPVS(self->client->ps.origin, ent->client->ps.origin)) {
game/w_force.cpp:1182  ForceGrip  trap->Trace(&tr, tfrom, nullptr, nullptr, tto, self->s.number, MASK_PLAYERSOLID, false, G2TRFLAG_NONE, 0);
game/w_force.cpp:1494  ForceShootLightning  numListedEntities = trap->EntitiesInBox(mins, maxs, iEntityList, MAX_GENTITIES);
game/w_force.cpp:1551  ForceShootLightning  if (!traceEnt->r.bmodel && !trap->InPVS(ent_org, self->client->ps.origin)) { // must be in PVS
game/w_force.cpp:1556  ForceShootLightning  trap->Trace(&tr, self->client->ps.origin, vec3_origin, vec3_origin, ent_org, self->s.number, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/w_force.cpp:1568  ForceShootLightning  trap->Trace(&tr, self->client->ps.origin, vec3_origin, vec3_origin, end, self->s.number, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/w_force.cpp:1745  ForceShootDrain  numListedEntities = trap->EntitiesInBox(mins, maxs, iEntityList, MAX_GENTITIES);
game/w_force.cpp:1804  ForceShootDrain  if (!traceEnt->r.bmodel && !trap->InPVS(ent_org, self->client->ps.origin)) { // must be in PVS
game/w_force.cpp:1809  ForceShootDrain  trap->Trace(&tr, self->client->ps.origin, vec3_origin, vec3_origin, ent_org, self->s.number, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/w_force.cpp:1822  ForceShootDrain  trap->Trace(&tr, self->client->ps.origin, vec3_origin, vec3_origin, end, self->s.number, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/w_force.cpp:2041  ForceTelepathyCheckDirectNPCTarget  trap->Trace(tr, tfrom, nullptr, nullptr, tto, self->s.number, MASK_PLAYERSOLID, false, G2TRFLAG_NONE, 0);
game/w_force.cpp:2288  ForceTelepathy  numListedEntities = trap->EntitiesInBox(mins, maxs, entityList, MAX_GENTITIES);
game/w_force.cpp:2622  ForceThrow  trap->Trace(&tr, tfrom, nullptr, nullptr, tto, self->s.number, MASK_PLAYERSOLID, false, G2TRFLAG_NONE, 0);
game/w_force.cpp:2652  ForceThrow  numListedEntities = trap->EntitiesInBox(mins, maxs, entityList, MAX_GENTITIES);
game/w_force.cpp:2794  ForceThrow  if (!ent->r.bmodel && !trap->InPVS(ent_org, self->client->ps.origin)) { // must be in PVS
game/w_force.cpp:2799  ForceThrow  trap->Trace(&tr, self->client->ps.origin, vec3_origin, vec3_origin, ent_org, self->s.number, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/w_force.cpp:2805  ForceThrow  trap->Trace(&tr, eyePoint, vec3_origin, vec3_origin, ent_org, self->s.number, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/w_force.cpp:3036  ForceThrow  trap->Trace(&tr, trFrom, vec3_origin, vec3_origin, end, self->s.number, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/w_force.cpp:3244  DoGripAction  trap->Trace(&tr, self->client->ps.origin, nullptr, nullptr, gripEnt->client->ps.origin, self->s.number, MASK_PLAYERSOLID, false, G2TRFLAG_NONE, 0);
game/w_force.cpp:3477  WP_UpdateMindtrickEnts  if (trap->InPVS(ent->client->ps.origin, self->client->ps.origin) && OrgVisible(ent->client->ps.origin, self->client->ps.origin, ent->s.number)) {
game/w_force.cpp:4014  SeekerDroneUpdate  trap->Trace(&tr, org, nullptr, nullptr, en->client->ps.origin, -1, MASK_SOLID, false, G2TRFLAG_NONE, 0);
```

### NPC AI (NPC_*.cpp): 100 lines

```text
game/NPC.cpp:328  pitch_roll_for_slope  trap->Trace(&trace, forwhom->r.currentOrigin, vec3_origin, vec3_origin, endspot, forwhom->s.number, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/NPC.cpp:402  DeadThink  trap->Trace(&trace, NPCS.NPC->r.currentOrigin, NPCS.NPC->r.mins, NPCS.NPC->r.maxs, NPCS.NPC->r.currentOrigin, NPCS.NPC->s.number, NPCS.NPC->clipmask, false, G2TRFLAG_NONE, 0);
game/NPC.cpp:410  DeadThink  trap->Trace(&trace, NPCS.NPC->r.currentOrigin, NPCS.NPC->r.mins, NPCS.NPC->r.maxs, NPCS.NPC->r.currentOrigin, NPCS.NPC->s.number, NPCS.NPC->clipmask, false, G2TRFLAG_NONE, 0);
game/NPC.cpp:418  DeadThink  trap->Trace(&trace, NPCS.NPC->r.currentOrigin, NPCS.NPC->r.mins, NPCS.NPC->r.maxs, NPCS.NPC->r.currentOrigin, NPCS.NPC->s.number, NPCS.NPC->clipmask, false, G2TRFLAG_NONE, 0);
game/NPC.cpp:426  DeadThink  trap->Trace(&trace, NPCS.NPC->r.currentOrigin, NPCS.NPC->r.mins, NPCS.NPC->r.maxs, NPCS.NPC->r.currentOrigin, NPCS.NPC->s.number, NPCS.NPC->clipmask, false, G2TRFLAG_NONE, 0);
game/NPC.cpp:499  DeadThink  const contentsFlags_t contents = trap->PointContents(NPCS.NPC->r.currentOrigin, -1);
game/NPC.cpp:562  NPC_ShowDebugInfo  if (trap->InPVS(found->r.currentOrigin, g_entities[0].r.currentOrigin)) {
game/NPC.cpp:1579  NPC_CheckInSolid  trap->Trace(&trace, NPCS.NPC->r.currentOrigin, NPCS.NPC->r.mins, NPCS.NPC->r.maxs, point, NPCS.NPC->s.number, NPCS.NPC->clipmask, false, G2TRFLAG_NONE, 0);
game/NPC_AI_GalakMech.cpp:481  GM_CheckFireState  trap->Trace(&tr, muzzle, vec3_origin, vec3_origin, end, NPCS.NPC->s.number, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/NPC_AI_GalakMech.cpp:739  NPC_BSGM_Attack  trap->Trace(&trace, NPCS.NPC->client->renderInfo.muzzlePoint, mins, maxs, end, NPCS.NPC->s.number, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/NPC_AI_GalakMech.cpp:880  NPC_BSGM_Attack  else if (trap->InPVS(NPCS.NPC->enemy->r.currentOrigin, NPCS.NPC->r.currentOrigin)) {
game/NPC_AI_GalakMech.cpp:1162  NPC_BSGM_Default  trap->Trace(&tr, NPCS.NPC->r.currentOrigin, shieldMins, shieldMaxs, NPCS.NPC->r.currentOrigin, NPCS.NPC->s.number, NPCS.NPC->clipmask, false, G2TRFLAG_NONE, 0);
game/NPC_AI_Grenadier.cpp:466  NPC_BSGrenadier_Attack  trap->Trace(&trace, NPCS.NPC->r.currentOrigin, NPCS.NPC->enemy->r.mins, NPCS.NPC->enemy->r.maxs, NPCS.NPC->enemy->r.currentOrigin, NPCS.NPC->s.number, NPCS.NPC->enemy->clipmask, false, G2TRFLAG_NONE, 0);
game/NPC_AI_Howler.cpp:110  Howler_TryDamage  trap->Trace(&tr, NPCS.NPC->r.currentOrigin, vec3_origin, vec3_origin, end, NPCS.NPC->s.number, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/NPC_AI_ImperialProbe.cpp:186  ImperialProbe_Strafe  trap->Trace(&tr, NPCS.NPC->r.currentOrigin, nullptr, nullptr, end, NPCS.NPC->s.number, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/NPC_AI_ImperialProbe.cpp:412  NPC_Probe_Pain  trap->Trace(&trace, self->r.currentOrigin, nullptr, nullptr, endPos, self->s.number, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/NPC_AI_ImperialProbe.cpp:532  ImperialProbe_Wait  trap->Trace(&trace, NPCS.NPC->r.currentOrigin, nullptr, nullptr, endPos, NPCS.NPC->s.number, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/NPC_AI_Interrogator.cpp:255  Interrogator_Strafe  trap->Trace(&tr, NPCS.NPC->r.currentOrigin, nullptr, nullptr, end, NPCS.NPC->s.number, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/NPC_AI_Jedi.cpp:367  Boba_FireFlameThrower  trap->Trace(&tr, start, traceMins, traceMaxs, end, self->s.number, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/NPC_AI_Jedi.cpp:566  Boba_FireDecide  else if (trap->InPVS(NPCS.NPC->enemy->r.currentOrigin, NPCS.NPC->r.currentOrigin)) {
game/NPC_AI_Jedi.cpp:604  Boba_FireDecide  trap->Trace(&tr, muzzle, vec3_origin, vec3_origin, end, NPCS.NPC->s.number, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/NPC_AI_Jedi.cpp:905  Jedi_ClearPathToSpot  trap->Trace(&trace, NPCS.NPC->r.currentOrigin, mins, NPCS.NPC->r.maxs, dest, NPCS.NPC->s.number, NPCS.NPC->clipmask, false, G2TRFLAG_NONE, 0);
game/NPC_AI_Jedi.cpp:937  Jedi_ClearPathToSpot  trap->Trace(&trace, start, mins, NPCS.NPC->r.maxs, end, NPCS.NPC->s.number, NPCS.NPC->clipmask, false, G2TRFLAG_NONE, 0); // NPC->r.mins?
game/NPC_AI_Jedi.cpp:995  NPC_MoveDirClear  trap->Trace(&trace, NPCS.NPC->r.currentOrigin, mins, NPCS.NPC->r.maxs, testPos, NPCS.NPC->s.number, NPCS.NPC->clipmask | CONTENTS_BOTCLIP, false, G2TRFLAG_NONE, 0);
game/NPC_AI_Jedi.cpp:1029  NPC_MoveDirClear  trap->Trace(&trace, trace.endpos, mins, NPCS.NPC->r.maxs, testPos, NPCS.NPC->s.number, NPCS.NPC->clipmask, false, G2TRFLAG_NONE, 0);
game/NPC_AI_Jedi.cpp:1813  Jedi_CheckFlipEvasions  trap->Trace(&trace, self->r.currentOrigin, mins, maxs, traceto, self->s.number, CONTENTS_SOLID | CONTENTS_MONSTERCLIP | CONTENTS_BOTCLIP, false, G2TRFLAG_NONE, 0);
game/NPC_AI_Jedi.cpp:1860  Jedi_CheckFlipEvasions  trap->Trace(&trace, self->r.currentOrigin, mins, maxs, traceto, self->s.number, CONTENTS_SOLID | CONTENTS_MONSTERCLIP | CONTENTS_BOTCLIP, false, G2TRFLAG_NONE, 0);
game/NPC_AI_Jedi.cpp:1908  Jedi_CheckFlipEvasions  trap->Trace(&trace, self->r.currentOrigin, mins, maxs, traceto, self->s.number, CONTENTS_SOLID | CONTENTS_MONSTERCLIP | CONTENTS_BOTCLIP, false, G2TRFLAG_NONE, 0);
game/NPC_AI_Jedi.cpp:2735  Jedi_SaberBlock  trap->Trace(&tr, saberPoint, saberMins, saberMaxs, hitloc, NPCS.NPC->enemy->s.number, CONTENTS_BODY, false, G2TRFLAG_NONE, 0); //, EG2_Collision::G2_RETURNONHIT, 10 );
game/NPC_AI_Jedi.cpp:3095  Jedi_FindEnemyInCone  numListedEntities = trap->EntitiesInBox(mins, maxs, entityList, MAX_GENTITIES);
game/NPC_AI_Jedi.cpp:3115  Jedi_FindEnemyInCone  if (!trap->InPVS(check->r.currentOrigin, self->r.currentOrigin)) { // can't potentially see them
game/NPC_AI_Jedi.cpp:3127  Jedi_FindEnemyInCone  trap->Trace(&tr, self->r.currentOrigin, vec3_origin, vec3_origin, check->r.currentOrigin, self->s.number, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/NPC_AI_Jedi.cpp:3814  Jedi_Jump  trap->Trace(&trace, lastPos, NPCS.NPC->r.mins, NPCS.NPC->r.maxs, testPos, NPCS.NPC->s.number, NPCS.NPC->clipmask, false, G2TRFLAG_NONE, 0);
game/NPC_AI_Jedi.cpp:3818  Jedi_Jump  trap->Trace(&trace, lastPos, NPCS.NPC->r.mins, NPCS.NPC->r.maxs, testPos, NPCS.NPC->s.number, NPCS.NPC->clipmask | CONTENTS_BOTCLIP, false, G2TRFLAG_NONE, 0);
game/NPC_AI_Jedi.cpp:3856  Jedi_Jump  trap->Trace(&trace, trace.endpos, NPCS.NPC->r.mins, NPCS.NPC->r.maxs, bottom, NPCS.NPC->s.number, NPCS.NPC->clipmask, false, G2TRFLAG_NONE, 0);
game/NPC_AI_Jedi.cpp:4034  Jedi_TryJump  trap->Trace(&trace, dest, NPCS.NPC->r.mins, NPCS.NPC->r.maxs, bottom, goal->s.number, NPCS.NPC->clipmask, false, G2TRFLAG_NONE, 0);
game/NPC_AI_Jedi.cpp:4307  Jedi_CheckJumps  trap->Trace(&trace, lastPos, NPCS.NPC->r.mins, NPCS.NPC->r.maxs, testPos, NPCS.NPC->s.number, NPCS.NPC->clipmask, false, G2TRFLAG_NONE, 0); // FIXME: include CONTENTS_BOTCLIP?
game/NPC_AI_Jedi.cpp:4311  Jedi_CheckJumps  trap->Trace(&trace, lastPos, NPCS.NPC->r.mins, NPCS.NPC->r.maxs, testPos, NPCS.NPC->s.number, NPCS.NPC->clipmask | CONTENTS_BOTCLIP, false, G2TRFLAG_NONE, 0);
game/NPC_AI_Jedi.cpp:4337  Jedi_CheckJumps  trap->Trace(&trace, trace.endpos, NPCS.NPC->r.mins, NPCS.NPC->r.maxs, bottom, NPCS.NPC->s.number, NPCS.NPC->clipmask, false, G2TRFLAG_NONE, 0);
game/NPC_AI_Jedi.cpp:4660  Jedi_CheckAmbushPlayer  if (!trap->InPVS(player->r.currentOrigin, NPCS.NPC->r.currentOrigin)) { // must be in same room
game/NPC_AI_Jedi.cpp:4757  Jedi_Patrol  if (trap->InPVS(NPCS.NPC->r.currentOrigin, enemy->r.currentOrigin)) { // we could potentially see him
game/NPC_AI_MineMonster.cpp:124  MineMonster_TryDamage  trap->Trace(&tr, NPCS.NPC->r.currentOrigin, vec3_origin, vec3_origin, end, NPCS.NPC->s.number, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/NPC_AI_Rancor.cpp:720  Rancor_CheckDropVictim  trap->Trace(&trace, start, mins, maxs, end, NPCS.NPC->activator->s.number, NPCS.NPC->activator->clipmask, false, G2TRFLAG_NONE, 0);
game/NPC_AI_Remote.cpp:154  Remote_Strafe  trap->Trace(&tr, NPCS.NPC->r.currentOrigin, nullptr, nullptr, end, NPCS.NPC->s.number, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/NPC_AI_Seeker.cpp:168  Seeker_Strafe  trap->Trace(&tr, NPCS.NPC->r.currentOrigin, nullptr, nullptr, end, NPCS.NPC->s.number, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/NPC_AI_Seeker.cpp:205  Seeker_Strafe  trap->Trace(&tr, NPCS.NPC->r.currentOrigin, nullptr, nullptr, end, NPCS.NPC->s.number, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/NPC_AI_Seeker.cpp:373  Seeker_FindEnemy  numFound = trap->EntitiesInBox(mins, maxs, entityList, MAX_GENTITIES);
game/NPC_AI_Sentry.cpp:343  Sentry_Strafe  trap->Trace(&tr, NPCS.NPC->r.currentOrigin, nullptr, nullptr, end, NPCS.NPC->s.number, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/NPC_AI_Sniper.cpp:520  Sniper_FaceEnemy  trap->Trace(&trace, muzzle, vec3_origin, vec3_origin, target, NPCS.NPC->s.number, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/NPC_AI_Sniper.cpp:626  NPC_BSSniper_Attack  trap->Trace(&trace, NPCS.NPC->enemy->r.currentOrigin, NPCS.NPC->enemy->r.mins, NPCS.NPC->enemy->r.maxs, NPCS.NPC->r.currentOrigin, NPCS.NPC->enemy->s.number, NPCS.NPC->enemy->clipmask, false, G2TRFLAG_NONE, 0);
game/NPC_AI_Sniper.cpp:670  NPC_BSSniper_Attack  trap->Trace(&tr, muzzle, nullptr, nullptr, end, NPCS.NPC->s.number, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/NPC_AI_Stormtrooper.cpp:581  NPC_CheckEnemyStealth  contents = trap->PointContents(targ_org, target->s.number);
game/NPC_AI_Stormtrooper.cpp:583  NPC_CheckEnemyStealth  contentsFlags_t myContents = trap->PointContents(NPCS.NPC->client->renderInfo.eyePoint, NPCS.NPC->s.number);
game/NPC_AI_Stormtrooper.cpp:774  NPC_ST_InvestigateEvent  trap->Trace(&trace, NPCS.NPCInfo->investigateGoal, NPCS.NPC->r.mins, NPCS.NPC->r.maxs, end, ENTITYNUM_NONE, ((NPCS.NPC->clipmask & ~CONTENTS_BODY) | CONTENTS_BOTCLIP), false, G2TRFLAG_NONE, 0);
game/NPC_AI_Stormtrooper.cpp:1323  ST_CheckFireState  trap->Trace(&tr, muzzle, vec3_origin, vec3_origin, end, NPCS.NPC->s.number, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/NPC_AI_Stormtrooper.cpp:1748  ST_Commander  !trap->InPVS(group->enemy->r.currentOrigin, NPCS.NPC->r.currentOrigin)) { // cant even see enemy
game/NPC_AI_Stormtrooper.cpp:1778  ST_Commander  if (trap->InPVS(NPCS.NPC->r.currentOrigin, group->enemy->r.currentOrigin)) { // in the same room as enemy
game/NPC_AI_Stormtrooper.cpp:2304  NPC_BSST_Attack  else if (trap->InPVS(NPCS.NPC->enemy->r.currentOrigin, NPCS.NPC->r.currentOrigin)) {
game/NPC_AI_Utils.cpp:61  AI_GetGroupSize  numEnts = trap->EntitiesInBox(mins, maxs, radiusEnts, MAX_RADIUS_ENTS);
game/NPC_AI_Utils.cpp:284  AI_ValidateNoEnemyGroupMember  if (!trap->InPVS(member->r.currentOrigin, center)) { // not within PVS of the group enemy
game/NPC_AI_Utils.cpp:358  AI_ValidateGroupMember  if (!trap->InPVS(member->r.currentOrigin, group->enemy->r.currentOrigin)) { // not within PVS of the group enemy
game/NPC_AI_Utils.cpp:965  AI_DistributeAttack  numEnts = trap->EntitiesInBox(mins, maxs, radiusEnts, MAX_RADIUS_ENTS);
game/NPC_behavior.cpp:113  NPC_BSAdvanceFight  trap->Trace(&tr, muzzle, nullptr, nullptr, enemy_org, NPCS.NPC->s.number, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/NPC_behavior.cpp:118  NPC_BSAdvanceFight  trap->Trace(&tr, muzzle, nullptr, nullptr, enemy_head, NPCS.NPC->s.number, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/NPC_behavior.cpp:442  NPC_CheckInvestigate  if (!trap->InPVS(soundPos, NPCS.NPC->r.currentOrigin)) { // can hear through doors?
game/NPC_behavior.cpp:875  NPC_BSRemove  if (!trap->InPVS(NPCS.NPC->r.currentOrigin, g_entities[0].r.currentOrigin)) // FIXME: use cg.vieworg?
game/NPC_behavior.cpp:1274  NPC_CheckSurrender  else if (!trap->InPVS(NPCS.NPC->r.currentOrigin, NPCS.NPC->enemy->r.currentOrigin)) { // they're not in the same room
game/NPC_combat.cpp:1011  ShotThroughGlass  trap->Trace(tr, muzzle, nullptr, nullptr, spot, skip, mask, false, G2TRFLAG_NONE, 0);
game/NPC_combat.cpp:1036  CanShoot  trap->Trace(&tr, muzzle, nullptr, nullptr, spot, shooter->s.number, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/NPC_combat.cpp:1055  CanShoot  trap->Trace(&tr, muzzle, nullptr, nullptr, spot, shooter->s.number, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/NPC_combat.cpp:1368  NPC_PickEnemy  if (trap->InPVS(newenemy->r.currentOrigin, NPCS.NPC->r.currentOrigin)) {
game/NPC_combat.cpp:1484  NPC_PickEnemy  if (!trap->InPVS(newenemy->r.currentOrigin, NPCS.NPC->r.currentOrigin)) {
game/NPC_combat.cpp:1612  NPC_PickAlly  if (!trap->InPVS(ally->r.currentOrigin, NPCS.NPC->r.currentOrigin)) {
game/NPC_combat.cpp:1721  NPC_CheckEnemy  else if (!trap->InPVS(NPCS.NPC->r.currentOrigin, NPCS.NPC->enemy->r.currentOrigin)) { // FIXME: should this be a line-of site check?
game/NPC_combat.cpp:1864  NPC_ClearShot  trap->Trace(&tr, muzzle, mins, maxs, ent->r.currentOrigin, NPCS.NPC->s.number, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/NPC_combat.cpp:1867  NPC_ClearShot  trap->Trace(&tr, muzzle, nullptr, nullptr, ent->r.currentOrigin, NPCS.NPC->s.number, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/NPC_combat.cpp:1904  NPC_ShotEntity  trap->Trace(&tr, muzzle, vec3_origin, vec3_origin, end, NPCS.NPC->s.number, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/NPC_combat.cpp:1920  NPC_ShotEntity  trap->Trace(&tr, muzzle, mins, maxs, targ, NPCS.NPC->s.number, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/NPC_combat.cpp:1923  NPC_ShotEntity  trap->Trace(&tr, muzzle, nullptr, nullptr, targ, NPCS.NPC->s.number, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/NPC_combat.cpp:2072  NPC_CheckCanAttack  trap->Trace(&tr, muzzle, nullptr, nullptr, hitspot, NPCS.NPC->s.number, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/NPC_combat.cpp:2309  NPC_CollectCombatPoints  if (trap->InPVS(origin, level.combatPoints[i].origin)) {
game/NPC_combat.cpp:2496  NPC_FindCombatPoint  trap->Trace(&tr, level.combatPoints[i].origin, NPCS.NPC->r.mins, NPCS.NPC->r.maxs, level.combatPoints[i].origin, NPCS.NPC->s.number, NPCS.NPC->clipmask, false, G2TRFLAG_NONE, 0);
game/NPC_combat.cpp:2676  NPC_SearchForWeapons  if (trap->InPVS(found->r.currentOrigin, NPCS.NPC->r.currentOrigin)) {
game/NPC_senses.cpp:39  G_ClearLineOfSight  trap->Trace(&tr, point1, nullptr, nullptr, point2, ignore, clipmask, false, G2TRFLAG_NONE, 0);
game/NPC_senses.cpp:48  G_ClearLineOfSight  trap->Trace(&tr, newpoint1, nullptr, nullptr, point2, hit->s.number, clipmask, false, G2TRFLAG_NONE, 0);
game/NPC_senses.cpp:75  CanSee  trap->Trace(&tr, eyes, nullptr, nullptr, spot, NPCS.NPC->s.number, MASK_OPAQUE, false, G2TRFLAG_NONE, 0);
game/NPC_senses.cpp:82  CanSee  trap->Trace(&tr, eyes, nullptr, nullptr, spot, NPCS.NPC->s.number, MASK_OPAQUE, false, G2TRFLAG_NONE, 0);
game/NPC_senses.cpp:89  CanSee  trap->Trace(&tr, eyes, nullptr, nullptr, spot, NPCS.NPC->s.number, MASK_OPAQUE, false, G2TRFLAG_NONE, 0);
game/NPC_senses.cpp:271  NPC_CheckVisibility  if (!trap->InPVS(ent->r.currentOrigin, NPCS.NPC->r.currentOrigin)) {
game/NPC_senses.cpp:708  G_ClearLOS  trap->Trace( &tr, start, nullptr, nullptr, end, ENTITYNUM_NONE, CONTENTS_OPAQUE /*CONTENTS_SOLID*/ /*(CONTENTS_SOLID|CONTENTS_MONSTERCLIP)*/, false, G2TRFLAG_NONE, 0);
game/NPC_senses.cpp:715  G_ClearLOS  trap->Trace(&tr, tr.endpos, nullptr, nullptr, end, tr.entityNum, MASK_OPAQUE, false, G2TRFLAG_NONE, 0);
game/NPC_senses.cpp:843  G_FindLocalInterestPoint  if (trap->InPVS(level.interestPoints[i].origin, eyes)) {
game/NPC_spawn.cpp:744  NPC_SpotWouldTelefrag  num = trap->EntitiesInBox(mins, maxs, touch, MAX_GENTITIES);
game/NPC_spawn.cpp:1215  NPC_Spawn_Do  trap->Trace(&tr, ent->r.currentOrigin, ent->r.mins, ent->r.maxs, bottom, ent->s.number, MASK_NPCSOLID, false, G2TRFLAG_NONE, 0);
game/NPC_spawn.cpp:3606  NPC_SpawnType  trap->Trace(&trace, ent->r.currentOrigin, nullptr, nullptr, end, 0, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/NPC_spawn.cpp:3609  NPC_SpawnType  trap->Trace(&trace, trace.endpos, nullptr, nullptr, end, 0, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/NPC_utils.cpp:162  CalcEntitySpot  trap->Trace(&tr, start, ent->r.mins, ent->r.maxs, end, ent->s.number, MASK_PLAYERSOLID, false, G2TRFLAG_NONE, 0);
game/NPC_utils.cpp:958  NPC_SomeoneLookingAtMe  if (trap->InPVS(ent->r.currentOrigin, pEnt->r.currentOrigin)) {
game/NPC_utils.cpp:1162  NPC_FindNearestEnemy  numEnts = trap->EntitiesInBox(mins, maxs, iradiusEnts, MAX_RADIUS_ENTS);
game/NPC_utils.cpp:1646  NPC_GetEntsNearBolt  return (trap->EntitiesInBox(mins, maxs, radiusEnts, 128));
```

### Bot AI (ai_*.cpp): 52 lines

```text
game/ai_main.cpp:1001  OrgVisible  trap->Trace(&tr, org1, nullptr, nullptr, org2, ignore, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/ai_main.cpp:1016  WPOrgVisible  trap->Trace(&tr, org1, nullptr, nullptr, org2, ignore, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/ai_main.cpp:1019  WPOrgVisible  trap->Trace(&tr, org1, nullptr, nullptr, org2, ignore, MASK_PLAYERSOLID, false, G2TRFLAG_NONE, 0);
game/ai_main.cpp:1044  OrgVisibleBox  trap->Trace(&tr, org1, nullptr, nullptr, org2, ignore, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/ai_main.cpp:1047  OrgVisibleBox  trap->Trace(&tr, org1, mins, maxs, org2, ignore, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/ai_main.cpp:1070  CheckForFunc  trap->Trace(&tr, org, nullptr, nullptr, under, ignore, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/ai_main.cpp:1102  BotPVSCheck  return trap->InPVS(p1, p2);
game/ai_main.cpp:1535  BotTrace_Strafe  trap->Trace(&tr, from, playerMins, playerMaxs, to, bs->client, MASK_PLAYERSOLID, false, G2TRFLAG_NONE, 0);
game/ai_main.cpp:1551  BotTrace_Strafe  trap->Trace(&tr, from, playerMins, playerMaxs, to, bs->client, MASK_PLAYERSOLID, false, G2TRFLAG_NONE, 0);
game/ai_main.cpp:1565  BotTrace_Strafe  trap->Trace(&tr, from, playerMins, playerMaxs, to, bs->client, MASK_PLAYERSOLID, false, G2TRFLAG_NONE, 0);
game/ai_main.cpp:1599  BotTrace_Jump  trap->Trace(&tr, bs->origin, mins, maxs, traceto_mod, bs->client, MASK_PLAYERSOLID, false, G2TRFLAG_NONE, 0);
game/ai_main.cpp:1619  BotTrace_Jump  trap->Trace(&tr, tracefrom_mod, mins, maxs, traceto_mod, bs->client, MASK_PLAYERSOLID, false, G2TRFLAG_NONE, 0);
game/ai_main.cpp:1659  BotTrace_Duck  trap->Trace(&tr, bs->origin, mins, maxs, traceto_mod, bs->client, MASK_PLAYERSOLID, false, G2TRFLAG_NONE, 0);
game/ai_main.cpp:1677  BotTrace_Duck  trap->Trace(&tr, tracefrom_mod, mins, maxs, traceto_mod, bs->client, MASK_PLAYERSOLID, false, G2TRFLAG_NONE, 0);
game/ai_main.cpp:2299  GetNearestBadThing  trap->Trace(&tr, bs->origin, nullptr, nullptr, ent->s.pos.trBase, bs->client, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/ai_main.cpp:2562  GetNewFlagPoint  trap->Trace(&tr, wp->origin, mins, maxs, flagEnt->s.pos.trBase, flagEnt->s.number, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/ai_main.cpp:2574  GetNewFlagPoint  trap->Trace(&tr, gWPArray[i]->origin, mins, maxs, flagEnt->s.pos.trBase, flagEnt->s.number, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/ai_main.cpp:2781  EntityVisibleBox  trap->Trace(&tr, org1, mins, maxs, org2, ignore, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/ai_main.cpp:3051  SiegeTakesPriority  trap->Trace(&tr, bs->origin, nullptr, nullptr, dif, bs->client, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/ai_main.cpp:3071  SiegeTakesPriority  trap->Trace(&tr, bs->origin, nullptr, nullptr, dif, bs->client, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/ai_main.cpp:3090  SiegeTakesPriority  trap->Trace(&tr, bs->origin, nullptr, nullptr, dif, bs->client, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/ai_main.cpp:3843  MeleeCombatHandling  trap->Trace(&tr, usethisvec, mins, maxs, downvec, -1, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/ai_main.cpp:3850  MeleeCombatHandling  trap->Trace(&tr, bs->origin, mins, maxs, downvec, -1, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/ai_main.cpp:3865  MeleeCombatHandling  trap->Trace(&tr, midorg, mins, maxs, downvec, -1, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/ai_main.cpp:3920  SaberCombatHandling  trap->Trace(&tr, usethisvec, mins, maxs, downvec, -1, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/ai_main.cpp:3932  SaberCombatHandling  trap->Trace(&tr, bs->origin, mins, maxs, downvec, -1, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/ai_main.cpp:3953  SaberCombatHandling  trap->Trace(&tr, midorg, mins, maxs, downvec, -1, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/ai_main.cpp:4027  SaberCombatHandling  trap->Trace(&tr, bs->goalPosition, nullptr, nullptr, groundcheck, bs->client, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/ai_main.cpp:4451  BotFallbackNavigation  trap->Trace(&tr, bs->origin, mins, maxs, trto, ENTITYNUM_NONE, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/ai_main.cpp:4781  StrafeTracing  trap->Trace(&tr, bs->origin, mins, maxs, rorg, bs->client, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/ai_main.cpp:4791  StrafeTracing  trap->Trace(&tr, rorg, nullptr, nullptr, drorg, bs->client, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/ai_main.cpp:4879  CheckForFriendInLOF  trap->Trace(&tr, trfrom, mins, maxs, trto, bs->client, MASK_PLAYERSOLID, false, G2TRFLAG_NONE, 0);
game/ai_main.cpp:5001  CTFFlagMovement  trap->Trace(&tr, bs->origin, mins, maxs, desiredDrop->s.pos.trBase, bs->client, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/ai_main.cpp:5118  BotSurfaceNear  trap->Trace(&tr, bs->origin, nullptr, nullptr, fwd, bs->client, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/ai_wpnav.cpp:744  CanGetToVector  trap->Trace(&tr, org1, mins, maxs, org2, ENTITYNUM_NONE, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/ai_wpnav.cpp:845  CanGetToVectorTravel  trap->Trace(&tr, workingOrg, mins, maxs, stepGoal, ENTITYNUM_NONE, traceMask, false, G2TRFLAG_NONE, 0);
game/ai_wpnav.cpp:878  CanGetToVectorTravel  trap->Trace(&tr, trFrom, mins, maxs, trTo, ENTITYNUM_NONE, traceMask, false, G2TRFLAG_NONE, 0);
game/ai_wpnav.cpp:887  CanGetToVectorTravel  trap->Trace(&tr, trFrom, mins, maxs, trTo, ENTITYNUM_NONE, traceMask, false, G2TRFLAG_NONE, 0);
game/ai_wpnav.cpp:1001  ConnectTrail  trap->Trace(&tr, startplace, nullptr, nullptr, starttrace, ENTITYNUM_NONE, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/ai_wpnav.cpp:1064  ConnectTrail  trap->Trace(&tr, testspot, nullptr, nullptr, starttrace, ENTITYNUM_NONE, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/ai_wpnav.cpp:1093  ConnectTrail  trap->Trace(&tr, testspot, nullptr, nullptr, starttrace, ENTITYNUM_NONE, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/ai_wpnav.cpp:1122  ConnectTrail  trap->Trace(&tr, testspot, nullptr, nullptr, starttrace, ENTITYNUM_NONE, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/ai_wpnav.cpp:1151  ConnectTrail  trap->Trace(&tr, testspot, nullptr, nullptr, starttrace, ENTITYNUM_NONE, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/ai_wpnav.cpp:1309  DoorBlockingSection  trap->Trace(&tr, gWPArray[start]->origin, nullptr, nullptr, gWPArray[end]->origin, ENTITYNUM_NONE, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/ai_wpnav.cpp:1327  DoorBlockingSection  trap->Trace(&tr, gWPArray[end]->origin, nullptr, nullptr, gWPArray[start]->origin, ENTITYNUM_NONE, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/ai_wpnav.cpp:1400  OrgVisibleCurve  trap->Trace(&tr, evenorg1, mins, maxs, org2, ignore, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/ai_wpnav.cpp:1403  OrgVisibleCurve  trap->Trace(&tr, evenorg1, mins, maxs, org1, ignore, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/ai_wpnav.cpp:1668  GetNearestVisibleWPToItem  if (flLen < bestdist && trap->InPVS(org, gWPArray[i]->origin) && OrgVisibleBox(org, mins, maxs, gWPArray[i]->origin, ignore)) {
game/ai_wpnav.cpp:2075  FlagObjects  trap->Trace(&tr, flag_red->s.pos.trBase, mins, maxs, gWPArray[i]->origin, flag_red->s.number, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/ai_wpnav.cpp:2107  FlagObjects  trap->Trace(&tr, flag_blue->s.pos.trBase, mins, maxs, gWPArray[i]->origin, flag_blue->s.number, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/ai_wpnav.cpp:2389  G_RecursiveConnection  trap->Trace(&tr, nodetable[start].origin, nullptr, nullptr, nodetable[indexDirections[i]].origin, ENTITYNUM_NONE, CONTENTS_SOLID, false, G2TRFLAG_NONE, 0);
game/ai_wpnav.cpp:2788  G_RMGPathing  trap->Trace(&tr, nodetable[nodenum].origin, trMins, trMaxs, downVec, ENTITYNUM_NONE, MASK_SOLID, false, G2TRFLAG_NONE, 0);
```

### Navigation (g_nav.cpp, g_navnew.cpp): 22 lines

```text
game/g_nav.cpp:217  NAV_ClearPathToPoint  if (!trap->InPVS(self->r.currentOrigin, point))
game/g_nav.cpp:246  NAV_ClearPathToPoint  trap->Trace(&trace, point, mins, maxs, self->r.currentOrigin, self->parent->s.number, (clipmask | CONTENTS_MONSTERCLIP | CONTENTS_BOTCLIP) & ~CONTENTS_BODY, false, G2TRFLAG_NONE, 0);
game/g_nav.cpp:251  NAV_ClearPathToPoint  trap->Trace(&trace, point, mins, maxs, self->r.currentOrigin, self->parent->s.number, (clipmask | CONTENTS_MONSTERCLIP) & ~CONTENTS_BODY, false, G2TRFLAG_NONE, 0);
game/g_nav.cpp:287  NAV_ClearPathToPoint  trap->Trace(&trace, self->r.currentOrigin, mins, maxs, point, self->s.number, clipmask | CONTENTS_MONSTERCLIP | CONTENTS_BOTCLIP, false, G2TRFLAG_NONE, 0);
game/g_nav.cpp:291  NAV_ClearPathToPoint  trap->Trace(&trace, self->r.currentOrigin, mins, maxs, point, self->s.number, clipmask | CONTENTS_MONSTERCLIP, false, G2TRFLAG_NONE, 0);
game/g_nav.cpp:473  NAV_CheckAhead  trap->Trace(trace, self->r.currentOrigin, mins, self->r.maxs, end, self->s.number, clipmask, false, G2TRFLAG_NONE, 0);
game/g_nav.cpp:477  NAV_CheckAhead  trap->Trace(trace, self->r.currentOrigin, mins, self->r.maxs, end, self->s.number, clipmask, false, G2TRFLAG_NONE, 0);
game/g_nav.cpp:732  NAV_StackedCanyon  trap->Trace(&tr, test, self->r.mins, self->r.maxs, test, self->s.number, self->clipmask | extraClip, false, G2TRFLAG_NONE, 0);
game/g_nav.cpp:735  NAV_StackedCanyon  trap->Trace(&tr, test, self->r.mins, self->r.maxs, test, self->s.number, self->clipmask | extraClip, false, G2TRFLAG_NONE, 0);
game/g_nav.cpp:752  NAV_StackedCanyon  trap->Trace(&tr, test, self->r.mins, self->r.maxs, test, self->s.number, self->clipmask | extraClip, false, G2TRFLAG_NONE, 0);
game/g_nav.cpp:755  NAV_StackedCanyon  trap->Trace(&tr, test, self->r.mins, self->r.maxs, test, self->s.number, self->clipmask | extraClip, false, G2TRFLAG_NONE, 0);
game/g_nav.cpp:931  NAV_TestBestNode  trap->Trace(&trace, self->r.currentOrigin, mins, self->r.maxs, end, self->s.number, clipmask, false, G2TRFLAG_NONE, 0);
game/g_nav.cpp:935  NAV_TestBestNode  trap->Trace(&trace, self->r.currentOrigin, mins, self->r.maxs, end, self->s.number, clipmask, false, G2TRFLAG_NONE, 0);
game/g_nav.cpp:1162  waypoint_testDirection  trap->Trace(&tr, origin, mins, maxs, test_pos, ENTITYNUM_NONE, (CONTENTS_SOLID | CONTENTS_MONSTERCLIP | CONTENTS_BOTCLIP), false, G2TRFLAG_NONE, 0);
game/g_navnew.cpp:85  NAVNEW_ClearPathBetweenPoints  if (!trap->InPVS(start, end)) {
game/g_navnew.cpp:89  NAVNEW_ClearPathBetweenPoints  trap->Trace(&trace, start, mins, maxs, end, ignore, clipmask, false, G2TRFLAG_NONE, 0);
game/g_navnew.cpp:129  NAVNEW_PushBlocker  trap->Trace(&tr, blocker->r.currentOrigin, mins, blocker->r.maxs, end, blocker->s.number, blocker->clipmask | CONTENTS_BOTCLIP, false, G2TRFLAG_NONE, 0);
game/g_navnew.cpp:144  NAVNEW_PushBlocker  trap->Trace(&tr, blocker->r.currentOrigin, mins, blocker->r.maxs, end, blocker->s.number, blocker->clipmask | CONTENTS_BOTCLIP, false, G2TRFLAG_NONE, 0);
game/g_navnew.cpp:266  NAVNEW_SidestepBlocker  trap->Trace(&tr, self->r.currentOrigin, mins, self->r.maxs, block_pos, self->s.number, self->clipmask | CONTENTS_BOTCLIP, false, G2TRFLAG_NONE, 0);
game/g_navnew.cpp:277  NAVNEW_SidestepBlocker  trap->Trace(&tr, self->r.currentOrigin, mins, self->r.maxs, block_pos, self->s.number, self->clipmask | CONTENTS_BOTCLIP, false, G2TRFLAG_NONE, 0);
game/g_navnew.cpp:301  NAVNEW_SidestepBlocker  trap->Trace(&tr, self->r.currentOrigin, mins, self->r.maxs, block_pos, self->s.number, self->clipmask | CONTENTS_BOTCLIP, false, G2TRFLAG_NONE, 0);
game/g_navnew.cpp:543  NAVNEW_TestNodeConnectionBlocked  trap->Trace(&trace, pos1, mins, maxs, pos2, ignoreEntNum, clipmask, false, G2TRFLAG_NONE, 0);
```

### Vehicles and turrets: 19 lines

```text
game/g_turret.cpp:137  turret_fire  if (Any(trap->PointContents(start, ent->s.number) & MASK_SHOT)) {
game/g_turret.cpp:428  turret_find_enemies  if (!trap->InPVS(org2, target->r.currentOrigin)) {
game/g_turret.cpp:435  turret_find_enemies  trap->Trace(&tr, org2, nullptr, nullptr, org, self->s.number, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/g_turret.cpp:514  turret_base_think  if (trap->InPVS(self->r.currentOrigin, self->enemy->r.currentOrigin)) {
game/g_turret.cpp:531  turret_base_think  trap->Trace(&tr, org2, nullptr, nullptr, org, self->s.number, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/g_turret_G2.cpp:302  turretG2_fire  if (Any(trap->PointContents(start, ent->s.number) & MASK_SHOT)) {
game/g_turret_G2.cpp:643  turretG2_find_enemies  if (!trap->InPVS(org2, target->r.currentOrigin)) {
game/g_turret_G2.cpp:661  turretG2_find_enemies  trap->Trace(&tr, org2, nullptr, nullptr, org, self->s.number, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/g_turret_G2.cpp:770  turretG2_base_think  if (trap->InPVS(self->r.currentOrigin, self->enemy->r.currentOrigin)) {
game/g_turret_G2.cpp:787  turretG2_base_think  trap->Trace(&tr, org2, nullptr, nullptr, org, self->s.number, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/g_vehicleTurret.cpp:245  VEH_TurretFindEnemies  if (!trap->InPVS(org2, target->r.currentOrigin)) {
game/g_vehicleTurret.cpp:251  VEH_TurretFindEnemies  trap->Trace(&tr, org2, nullptr, nullptr, org, parent->s.number, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/g_vehicleTurret.cpp:362  VEH_TurretThink  if (trap->InPVS(pVeh->m_vMuzzlePos[curMuzzle], turretEnemy->r.currentOrigin)) {
game/g_vehicleTurret.cpp:369  VEH_TurretThink  trap->Trace(&tr, start, nullptr, nullptr, end, parent->s.number, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/g_vehicles.cpp:52  G_VehicleTrace  trap->Trace(results, start, tMins, tMaxs, end, passEntityNum, contentmask, false, G2TRFLAG_NONE, 0);
game/g_vehicles.cpp:1780  G_VehicleDamageBoxSizing  trap->Trace(&trace, parent->client->ps.origin, back, nose, parent->client->ps.origin, parent->s.number, parent->clipmask, false, G2TRFLAG_NONE, 0);
game/g_vehicles.cpp:1815  G_FlyVehicleImpactDir  trap->Trace(&localTrace, veh->client->ps.origin, testMins, testMaxs, fPos, veh->s.number, veh->clipmask, false, G2TRFLAG_NONE, 0);
game/g_vehicles.cpp:1830  G_FlyVehicleImpactDir  trap->Trace(&localTrace, rWing, testMins, testMaxs, fPos, veh->s.number, veh->clipmask, false, G2TRFLAG_NONE, 0);
game/g_vehicles.cpp:1839  G_FlyVehicleImpactDir  trap->Trace(&localTrace, lWing, testMins, testMaxs, fPos, veh->s.number, veh->clipmask, false, G2TRFLAG_NONE, 0);
```

### Other game code (g_*.cpp): 96 lines

```text
game/g_active.cpp:296  DoImpact  cont = trap->PointContents(other->r.absmax, other->s.number);
game/g_active.cpp:511  G_TouchTriggers  num = trap->EntitiesInBox(mins, maxs, touch, MAX_GENTITIES);
game/g_active.cpp:545  G_TouchTriggers  if (!trap->EntityContact(mins, maxs, (sharedEntity_t*)hit, false)) {
game/g_active.cpp:604  G_MoverTouchPushTriggers  num = trap->EntitiesInBox(mins, maxs, touch, MAX_GENTITIES);
game/g_active.cpp:625  G_MoverTouchPushTriggers  if (!trap->EntityContact(mins, maxs, (sharedEntity_t*)hit, false)) {
game/g_active.cpp:641  SV_PMTrace  trap->Trace(results, start, mins, maxs, end, passEntityNum, contentMask, false, G2TRFLAG_NONE, 10);
game/g_active.cpp:2375  ClientThink_real  trap->Trace(&tr, intendedOrigin, ent->r.mins, ent->r.maxs, intendedOrigin, ent->s.number, ent->clipmask, false, G2TRFLAG_NONE, 0);
game/g_active.cpp:2377  ClientThink_real  trap->Trace(&tr2, ent->client->ps.origin, ent->r.mins, ent->r.maxs, intendedOrigin, ent->s.number, CONTENTS_SOLID, false, G2TRFLAG_NONE, 0);
game/g_client.cpp:539  SpotWouldTelefrag  num = trap->EntitiesInBox(mins, maxs, touch, MAX_GENTITIES);
game/g_client.cpp:561  SpotWouldTelefrag2  num = trap->EntitiesInBox(mins, maxs, touch, MAX_GENTITIES);
game/g_client.cpp:1020  CopyToBodyQue  contents = trap->PointContents(ent->s.origin, -1);
game/g_cmds.cpp:2534  G_ItemUsable  trap->Trace(&tr, ps->origin, mins, maxs, trtest, ps->clientNum, MASK_PLAYERSOLID, false, G2TRFLAG_NONE, 0);
game/g_cmds.cpp:2554  G_ItemUsable  trap->Trace(&tr, ps->origin, mins, maxs, dest, ps->clientNum, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/g_cmds.cpp:2558  G_ItemUsable  trap->Trace(&tr, pos, mins, maxs, dest, ps->clientNum, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/g_cmds.cpp:2903  Cmd_EngageDuel_f  trap->Trace(&tr, ent->client->ps.origin, nullptr, nullptr, fwdOrg, ent->s.number, MASK_PLAYERSOLID, false, G2TRFLAG_NONE, 0);
game/g_combat.cpp:1570  G_AlertTeam  numEnts = trap->EntitiesInBox(mins, maxs, radiusEnts, 128);
game/g_combat.cpp:1618  G_AlertTeam  if (distSq > 16384 /*128 squared*/ && !trap->InPVS(victim->r.currentOrigin, check->r.currentOrigin)) { // not even potentially visible/hearable
game/g_combat.cpp:4833  CanDamage  trap->Trace(&tr, origin, vec3_origin, vec3_origin, dest, ENTITYNUM_NONE, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/g_combat.cpp:4842  CanDamage  trap->Trace(&tr, origin, vec3_origin, vec3_origin, dest, ENTITYNUM_NONE, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/g_combat.cpp:4849  CanDamage  trap->Trace(&tr, origin, vec3_origin, vec3_origin, dest, ENTITYNUM_NONE, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/g_combat.cpp:4856  CanDamage  trap->Trace(&tr, origin, vec3_origin, vec3_origin, dest, ENTITYNUM_NONE, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/g_combat.cpp:4863  CanDamage  trap->Trace(&tr, origin, vec3_origin, vec3_origin, dest, ENTITYNUM_NONE, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/g_combat.cpp:4918  G_RadiusDamage  numListedEntities = trap->EntitiesInBox(mins, maxs, entityList, MAX_GENTITIES);
game/g_exphysics.cpp:55  G_RunExPhys  trap->Trace(&tr, ent->r.currentOrigin, ent->r.mins, ent->r.maxs, ground, ent->s.number, ent->clipmask, false, G2TRFLAG_NONE, 0);
game/g_exphysics.cpp:80  G_RunExPhys  trap->Trace(&tr, ent->r.currentOrigin, ent->r.mins, ent->r.maxs, ent->r.currentOrigin, ent->s.number, ent->clipmask, false, G2TRFLAG_NONE, 0);
game/g_exphysics.cpp:135  G_RunExPhys  trap->Trace(&tr, boneOrg, tMins, tMaxs, projectedBoneOrg, ent->s.number, ent->clipmask, false, G2TRFLAG_NONE, 0);
game/g_exphysics.cpp:177  G_RunExPhys  trap->Trace(&tr, ent->r.currentOrigin, ent->r.mins, ent->r.maxs, projectedOrigin, ent->s.number, ent->clipmask, false, G2TRFLAG_NONE, 0);
game/g_items.cpp:179  ShieldGoSolid  trap->Trace(&tr, self->r.currentOrigin, self->r.mins, self->r.maxs, self->r.currentOrigin, self->s.number, CONTENTS_BODY, false, G2TRFLAG_NONE, 0);
game/g_items.cpp:253  CreateShield  trap->Trace(&tr, ent->r.currentOrigin, nullptr, nullptr, end, ent->s.number, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/g_items.cpp:279  CreateShield  trap->Trace(&tr, start, nullptr, nullptr, posTraceEnd, ent->s.number, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/g_items.cpp:282  CreateShield  trap->Trace(&tr, start, nullptr, nullptr, negTraceEnd, ent->s.number, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/g_items.cpp:329  CreateShield  trap->Trace(&tr, ent->r.currentOrigin, ent->r.mins, ent->r.maxs, ent->r.currentOrigin, ent->s.number, CONTENTS_BODY, false, G2TRFLAG_NONE, 0);
game/g_items.cpp:384  PlaceShield  trap->Trace(&tr, playerent->client->ps.origin, mins, maxs, dest, playerent->s.number, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/g_items.cpp:389  PlaceShield  trap->Trace(&tr, pos, mins, maxs, dest, playerent->s.number, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/g_items.cpp:556  pas_find_enemies  if (!trap->InPVS(org2, target->r.currentOrigin)) {
game/g_items.cpp:571  pas_find_enemies  trap->Trace(&tr, org2, nullptr, nullptr, org, self->s.number, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/g_items.cpp:621  pas_adjust_enemy  trap->Trace(&tr, org2, nullptr, nullptr, org, ent->s.number, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/g_items.cpp:680  pas_think  numListedEntities = trap->EntitiesInBox(testMins, testMaxs, iEntityList, MAX_GENTITIES);
game/g_items.cpp:686  pas_think  numListedEntities = trap->EntitiesInBox(g_entities[clNum].r.absmin, g_entities[clNum].r.absmax, iEntityList, MAX_GENTITIES);
game/g_items.cpp:1531  EWebPositionUser  trap->Trace(&tr, owner->client->ps.origin, owner->r.mins, owner->r.maxs, p, owner->s.number, MASK_PLAYERSOLID, false, G2TRFLAG_NONE, 0);
game/g_items.cpp:1538  EWebPositionUser  trap->Trace(&tr, p, owner->r.mins, owner->r.maxs, pDown, owner->s.number, MASK_PLAYERSOLID, false, G2TRFLAG_NONE, 0);
game/g_items.cpp:1704  EWeb_Create  trap->Trace(&tr, s, mins, maxs, pos, spawner->s.number, MASK_PLAYERSOLID, false, G2TRFLAG_NONE, 0);
game/g_items.cpp:1723  EWeb_Create  trap->Trace(&tr, pos, mins, maxs, downPos, spawner->s.number, MASK_PLAYERSOLID, false, G2TRFLAG_NONE, 0);
game/g_items.cpp:1903  Pickup_Powerup  trap->Trace(&tr, client->ps.origin, nullptr, nullptr, ent->s.pos.trBase, ENTITYNUM_NONE, CONTENTS_SOLID, false, G2TRFLAG_NONE, 0);
game/g_items.cpp:2671  FinishSpawningItem  trap->Trace(&tr, ent->s.origin, ent->r.mins, ent->r.maxs, dest, ent->s.number, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/g_items.cpp:2953  G_RunItem  trap->Trace(&tr, ent->r.currentOrigin, ent->r.mins, ent->r.maxs, origin, ent->r.ownerNum, mask, false, G2TRFLAG_NONE, 0);
game/g_items.cpp:2972  G_RunItem  contents = trap->PointContents(ent->r.currentOrigin, -1);
game/g_misc.cpp:400  misc_model_breakable_gravity_init  trap->Trace(&tr, top, ent->r.mins, ent->r.maxs, bottom, ent->s.number, MASK_NPCSOLID, false, G2TRFLAG_NONE, 0);
game/g_misc.cpp:678  G_PortalifyEntities  if (scan && scan->inuse && scan->s.number != ent->s.number && trap->InPVS(ent->s.origin, scan->r.currentOrigin)) {
game/g_misc.cpp:681  G_PortalifyEntities  trap->Trace(&tr, ent->s.origin, vec3_origin, vec3_origin, scan->r.currentOrigin, ent->s.number, CONTENTS_SOLID, false, G2TRFLAG_NONE, 0);
game/g_misc.cpp:1032  SP_misc_holocron  trap->Trace(&tr, ent->s.origin, ent->r.mins, ent->r.maxs, dest, ent->s.number, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/g_misc.cpp:1484  SP_misc_ammo_floor_unit  trap->Trace(&tr, ent->s.origin, ent->r.mins, ent->r.maxs, dest, ent->s.number, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/g_misc.cpp:1571  SP_misc_shield_floor_unit  trap->Trace(&tr, ent->s.origin, ent->r.mins, ent->r.maxs, dest, ent->s.number, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/g_misc.cpp:2646  maglock_link  trap->Trace(&trace, start, vec3_origin, vec3_origin, end, self->s.number, MASK_SHOT, false, G2TRFLAG_NONE, 0);
game/g_mover.cpp:120  G_TestEntityPosition  trap->Trace(&tr, ent->client->ps.origin, ent->r.mins, vMax, ent->client->ps.origin, ent->s.number, mask, false, G2TRFLAG_NONE, 0);
game/g_mover.cpp:123  G_TestEntityPosition  trap->Trace(&tr, ent->s.pos.trBase, ent->r.mins, ent->r.maxs, ent->s.pos.trBase, ent->s.number, mask, false, G2TRFLAG_NONE, 0);
game/g_mover.cpp:338  G_MoverPush  listedEntities = trap->EntitiesInBox(totalMins, totalMaxs, entityList, MAX_GENTITIES);
game/g_mover.cpp:1046  Touch_DoorTriggerSpectator  trap->Trace(&tr, origin, pMins, pMaxs, origin, other->s.number, other->clipmask, false, G2TRFLAG_NONE, 0);
game/g_object.cpp:124  G_RunObject  trap->Trace(&tr, ent->r.currentOrigin, ent->r.mins, ent->r.maxs, origin, ent->parent ? ent->parent->s.number : ent->s.number, ent->clipmask, false, G2TRFLAG_NONE, 0);
game/g_saga.cpp:1265  SiegeItemThink  if (Any(trap->PointContents(carrier->client->ps.origin, carrier->s.number) & CONTENTS_NODROP)) { // In nodrop land, go back to the original spot.
game/g_saga.cpp:1273  SiegeItemThink  trap->Trace(&tr, carrier->client->ps.origin, ent->r.mins, ent->r.maxs, carrier->client->ps.origin, ent->s.number, ent->clipmask, false, G2TRFLAG_NONE, 0);
game/g_saga.cpp:1280  SiegeItemThink  trap->Trace(&tr, TracePoint, ent->r.mins, ent->r.maxs, TracePoint, ent->s.number, ent->clipmask, false, G2TRFLAG_NONE, 0);
game/g_saga.cpp:1288  SiegeItemThink  trap->Trace(&tr, TracePoint, ent->r.mins, ent->r.maxs, TracePoint, ent->s.number, ent->clipmask, false, G2TRFLAG_NONE, 0);
game/g_saga.cpp:1457  SiegeItemUse  trap->Trace(&tr, targ->r.currentOrigin, ent->r.mins, ent->r.maxs, targ->r.currentOrigin, targ->s.number, ent->clipmask, false, G2TRFLAG_NONE, 0);
game/g_saga.cpp:1462  SiegeItemUse  trap->Trace(&tr, TracePoint, ent->r.mins, ent->r.maxs, TracePoint, ent->s.number, ent->clipmask, false, G2TRFLAG_NONE, 0);
game/g_saga.cpp:1475  SiegeItemUse  trap->Trace(&tr, TracePoint, ent->r.mins, ent->r.maxs, TracePoint, ent->s.number, ent->clipmask, false, G2TRFLAG_NONE, 0);
game/g_saga.cpp:1703  G_SiegeClientExData  trap->InPVS(msgTarg->client->ps.origin, ent->client->ps.origin)) { // another client in the same pvs, send his jive
game/g_scenario.cpp:330  G_ScenarioOpenFloor  trap->Trace(&tr, start, mins, maxs, place, ENTITYNUM_NONE, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/g_scenario.cpp:336  G_ScenarioOpenFloor  trap->Trace(&tr, place, mins, maxs, below, ENTITYNUM_NONE, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/g_scenario.cpp:373  G_ScenarioFindPlace  trap->Trace(&tr, start, mins, maxs, front, ENTITYNUM_NONE, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/g_scenario.cpp:380  G_ScenarioFindPlace  trap->Trace(&tr, front, mins, maxs, below, ENTITYNUM_NONE, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/g_scenario.cpp:1174  G_ScenarioSpawnVehicle  trap->Trace(&tr, top, veh->r.mins, veh->r.maxs, bottom, veh->s.number, MASK_NPCSOLID, false, G2TRFLAG_NONE, 0);
game/g_scenario.cpp:1245  G_ScenarioVehicleFits  trap->Trace(&tr, top, mins, maxs, top, ENTITYNUM_NONE, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/g_scenario.cpp:1326  G_ScenarioNPCFits  trap->Trace(&tr, front, mins, maxs, front, ENTITYNUM_NONE, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/g_scenario.cpp:1361  G_ScenarioFlagSpot  trap->Trace(&tr, at, flag->r.mins, flag->r.maxs, below, flag->s.number, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/g_scenario.cpp:2555  Svcmd_Scenario_f  trap->Trace(&tr, at, vec3_origin, vec3_origin, below, ENTITYNUM_NONE, MASK_SOLID, false, G2TRFLAG_NONE, 0);
game/g_target.cpp:373  target_laser_think  trap->Trace(&tr, self->s.origin, nullptr, nullptr, end, self->s.number, CONTENTS_SOLID | CONTENTS_BODY | CONTENTS_CORPSE, false, G2TRFLAG_NONE, 0);
game/g_team.cpp:448  Team_FragBonuses  if (((VectorLength(v1) < CTF_TARGET_PROTECT_RADIUS && trap->InPVS(flag->r.currentOrigin, targ->r.currentOrigin)) || (VectorLength(v2) < CTF_TARGET_PROTECT_RADIUS && trap->InPVS(flag->r.currentOrigin, attacker->r.currentOrigin))...
game/g_team.cpp:449  Team_FragBonuses  (VectorLength(v2) < CTF_TARGET_PROTECT_RADIUS && trap->InPVS(flag->r.currentOrigin, attacker->r.currentOrigin))) &&
game/g_team.cpp:466  Team_FragBonuses  if (((VectorLength(v1) < CTF_ATTACKER_PROTECT_RADIUS && trap->InPVS(carrier->r.currentOrigin, targ->r.currentOrigin)) || (VectorLength(v2) < CTF_ATTACKER_PROTECT_RADIUS && trap->InPVS(carrier->r.currentOrigin, attacker->r.curre...
game/g_team.cpp:467  Team_FragBonuses  (VectorLength(v2) < CTF_ATTACKER_PROTECT_RADIUS && trap->InPVS(carrier->r.currentOrigin, attacker->r.currentOrigin))) &&
game/g_team.cpp:744  Team_TouchOurFlag  num = trap->EntitiesInBox(mins, maxs, touch, MAX_GENTITIES);
game/g_team.cpp:853  Team_TouchEnemyFlag  num = trap->EntitiesInBox(mins, maxs, touch, MAX_GENTITIES);
game/g_team.cpp:965  Team_GetLocation  if (!trap->InPVS(origin, loc->origin)) {
game/g_trigger.cpp:220  multi_trigger  numEnts = trap->EntitiesInBox(ent->r.absmin, ent->r.absmax, entityList, MAX_GENTITIES);
game/g_trigger.cpp:674  Do_Strike  trap->Trace(&localTrace, strikeFrom, nullptr, nullptr, strikePoint, ent->s.number, MASK_PLAYERSOLID, false, G2TRFLAG_NONE, 0);
game/g_trigger.cpp:1406  shipboundary_think  numListedEntities = trap->EntitiesInBox(ent->r.absmin, ent->r.absmax, iEntityList, MAX_GENTITIES);
game/g_utils.cpp:294  G_RadiusList  numListedEntities = trap->EntitiesInBox(mins, maxs, entityList, MAX_GENTITIES);
game/g_utils.cpp:1088  G_KillBox  num = trap->EntitiesInBox(mins, maxs, touch, MAX_GENTITIES);
game/g_utils.cpp:1446  TryUse  trap->Trace(&trace, src, vec3_origin, vec3_origin, dest, ent->s.number, MASK_OPAQUE | CONTENTS_SOLID | CONTENTS_BODY | CONTENTS_ITEM | CONTENTS_CORPSE, false, G2TRFLAG_NONE, 0);
game/g_utils.cpp:1602  TryUse  trap->Trace(&trToss, ent->client->ps.origin, playerMins, playerMaxs, fwd, ent->s.number, ent->clipmask, false, G2TRFLAG_NONE, 0);
game/g_utils.cpp:1668  G_ClearTrace  trap->Trace(&tr, start, mins, maxs, end, ignore, clipmask, false, G2TRFLAG_NONE, 0);
game/g_utils.cpp:1711  G_CheckInSolid  trap->Trace(&trace, self->r.currentOrigin, mins, self->r.maxs, end, self->s.number, self->clipmask, false, G2TRFLAG_NONE, 0);
game/g_utils.cpp:1822  G_ExpandPointToBBox  trap->Trace(&tr, start, vec3_origin, vec3_origin, end, ignore, clipmask, false, G2TRFLAG_NONE, 0);
game/g_utils.cpp:1829  G_ExpandPointToBBox  trap->Trace(&tr, start, vec3_origin, vec3_origin, end, ignore, clipmask, false, G2TRFLAG_NONE, 0);
game/g_utils.cpp:1840  G_ExpandPointToBBox  trap->Trace(&tr, start, mins, maxs, start, ignore, clipmask, false, G2TRFLAG_NONE, 0);
```

### cgame (src/codemp/cgame): 64 lines

```text
cgame/cg_draw.cpp:4774  CG_SaberClashFlare  CG_Trace(&tr, cg.refdef.vieworg, nullptr, nullptr, cg_saberFlashPos, -1, CONTENTS_SOLID);
cgame/cg_draw.cpp:4852  CG_BracketEntity  CG_Trace(&tr, cg.refdef.vieworg, nullptr, nullptr, cent->lerpOrigin, -1, CONTENTS_OPAQUE);
cgame/cg_draw.cpp:5495  CG_ScanForCrosshairEntity  CG_G2Trace(&trace, start, vec3_origin, vec3_origin, end, ignore, CONTENTS_SOLID | CONTENTS_BODY);
cgame/cg_draw.cpp:5498  CG_ScanForCrosshairEntity  CG_Trace(&trace, start, vec3_origin, vec3_origin, end, ignore, CONTENTS_SOLID | CONTENTS_BODY);
cgame/cg_draw.cpp:5510  CG_ScanForCrosshairEntity  CG_G2Trace(&extraTrace, cg.refdef.vieworg, vec3_origin, vec3_origin, extraEnd, ignore, CONTENTS_SOLID | CONTENTS_BODY);
cgame/cg_draw.cpp:5529  CG_ScanForCrosshairEntity  CG_Trace(&muzzleTrace, start, vec3_origin, vec3_origin, muzzle, cg.predictedPlayerState.clientNum, MASK_SOLID | CONTENTS_SHOTCLIP);
cgame/cg_draw.cpp:5541  CG_ScanForCrosshairEntity  CG_G2Trace(&muzzleTrace, muzzle, vec3_origin, vec3_origin, shotEnd, ignore, CONTENTS_SOLID | CONTENTS_BODY);
cgame/cg_draw.cpp:5588  CG_ScanForCrosshairEntity  content = CG_PointContents(trace.endpos, 0);
cgame/cg_draw.cpp:7469  CG_DrawMiscStaticModels  if (!trap->R_InPVS(cg.refdef.vieworg, cullorg, cg.refdef.areamask)) {
cgame/cg_event.cpp:993  CG_G2MarkEvent  CG_G2Trace(&tr, es->origin, nullptr, nullptr, es->origin2, ignore, MASK_PLAYERSOLID);
cgame/cg_event.cpp:999  CG_G2MarkEvent  CG_G2Trace(&tr, es->origin, nullptr, nullptr, es->origin2, ignore, MASK_PLAYERSOLID);
cgame/cg_event.cpp:2241  CG_EntityEvent  CG_Trace(&tr, position, playerMins, playerMaxs, dpos, es->number, MASK_SOLID);
cgame/cg_event.cpp:2504  CG_EntityEvent  CG_Trace(&tr, position, playerMins, playerMaxs, dpos, es->number, MASK_SOLID);
cgame/cg_event.cpp:2530  CG_EntityEvent  CG_Trace(&tr, position, playerMins, playerMaxs, dpos, es->number, MASK_SOLID);
cgame/cg_localents.cpp:295  CG_AddFragment  CG_Trace(&trace, le->refEntity.origin, nullptr, nullptr, newOrigin, -1, CONTENTS_SOLID);
cgame/cg_localents.cpp:321  CG_AddFragment  if (Any(CG_PointContents(trace.endpos, 0) & CONTENTS_NODROP)) {
cgame/cg_main.cpp:93  C_PointContents  return CG_PointContents(data->mPoint, data->mPassEntityNum);
cgame/cg_main.cpp:138  C_Trace  CG_Trace(&td->mResult, td->mStart, td->mMins, td->mMaxs, td->mEnd, td->mSkipNumber, td->mMask);
cgame/cg_main.cpp:144  C_G2Trace  CG_G2Trace(&td->mResult, td->mStart, td->mMins, td->mMaxs, td->mEnd, td->mSkipNumber, td->mMask);
cgame/cg_main.cpp:154  C_G2Mark  CG_G2Trace(&tr, td->start, nullptr, nullptr, end, ENTITYNUM_NONE, MASK_PLAYERSOLID);
cgame/cg_main.cpp:271  CG_RagCallback  CG_Trace(&callData->tr, callData->start, callData->mins, callData->maxs, callData->end, callData->ignore, callData->mask);
cgame/cg_main.cpp:1307  CG_RegisterGraphics  breakPoint = cgs.numInlineModels = trap->CM_NumInlineModels();
cgame/cg_main.cpp:1370  CG_RegisterGraphics  trap->CM_LoadMap(bspName, true);
cgame/cg_main.cpp:2410  CG_Init  trap->CM_LoadMap(cgs.mapname, false);
cgame/cg_players.cpp:1766  _PlayerFootStep  trap->CM_Trace(&trace, origin, end, mins, maxs, 0, MASK_PLAYERSOLID, 0);
cgame/cg_players.cpp:3048  CG_Rag_Trace  trap->CM_Trace(result, start, end, mins, maxs, 0, mask, 0);
cgame/cg_players.cpp:4167  CG_PlayerShadow  trap->CM_Trace(&trace, cent->lerpOrigin, end, mins, maxs, 0, MASK_PLAYERSOLID, 0);
cgame/cg_players.cpp:4176  CG_PlayerShadow  trap->CM_Trace(&trace, cent->lerpOrigin, end, mins, maxs, 0, MASK_PLAYERSOLID, 0);
cgame/cg_players.cpp:4234  CG_PlayerSplash  contents = CG_PointContents(end, 0);
cgame/cg_players.cpp:4243  CG_PlayerSplash  contents = CG_PointContents(start, 0);
cgame/cg_players.cpp:4250  CG_PlayerSplash  trap->CM_Trace(&trace, start, end, nullptr, nullptr, 0, (CONTENTS_WATER | CONTENTS_SLIME | CONTENTS_LAVA), 0);
cgame/cg_players.cpp:5073  CG_G2TraceCollide  trap->G2API_CollisionDetectCache(G2Trace, g2Hit->ghoul2, angles, g2Hit->lerpOrigin, cg.time, g2Hit->currentState.number, (float*)lastValidStart, (float*)lastValidEnd, g2Hit->modelScale, 0, cg_g2TraceLod.integer, fRadius);
cgame/cg_players.cpp:5077  CG_G2TraceCollide  trap->G2API_CollisionDetect(G2Trace, g2Hit->ghoul2, angles, g2Hit->lerpOrigin, cg.time, g2Hit->currentState.number, (float*)lastValidStart, (float*)lastValidEnd, g2Hit->modelScale, 0, cg_g2TraceLod.integer, fRadius);
cgame/cg_players.cpp:5116  CG_G2SaberEffects  CG_Trace(&trace, startTr, nullptr, nullptr, endTr, owner->currentState.number, MASK_PLAYERSOLID);
cgame/cg_players.cpp:5223  CG_SaberCompWork  CG_Trace(&trace, startTr, nullptr, nullptr, endTr, owner->currentState.number, MASK_PLAYERSOLID);
cgame/cg_players.cpp:5464  CG_AddSaberBlade  CG_Trace(&trace, org_, nullptr, nullptr, end, ENTITYNUM_NONE, MASK_SOLID);
cgame/cg_players.cpp:5491  CG_AddSaberBlade  CG_Trace(&trace, end, nullptr, nullptr, org_, ENTITYNUM_NONE, MASK_SOLID);
cgame/cg_players.cpp:5494  CG_AddSaberBlade  CG_Trace(&trace, org_, nullptr, nullptr, end, ENTITYNUM_NONE, MASK_SOLID);
cgame/cg_players.cpp:7005  CG_ForceElectrocution  CG_Trace(&tr, fxOrg, nullptr, nullptr, fxOrg2, -1, CONTENTS_SOLID);
cgame/cg_players.cpp:7457  CG_CheckThirdPersonAlpha  CG_G2Trace(&trace, cameraCurLoc, vec3_origin, vec3_origin, end, ENTITYNUM_NONE, CONTENTS_BODY);
cgame/cg_predict.cpp:250  CG_ClipMoveToEntities  cmodel = trap->CM_InlineModel(ent->modelindex);
cgame/cg_predict.cpp:273  CG_ClipMoveToEntities  cmodel = trap->CM_TempModel(bmins, bmaxs, 0);
cgame/cg_predict.cpp:279  CG_ClipMoveToEntities  trap->CM_TransformedTrace(&trace, start, end, mins, maxs, cmodel, mask, origin, angles, 0);
cgame/cg_predict.cpp:345  CG_Trace  void CG_Trace(trace_t* result, const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, int skipNumber, contentsFlags_t mask)
cgame/cg_predict.cpp:349  CG_Trace  trap->CM_Trace(&t, start, end, mins, maxs, 0, mask, 0);
cgame/cg_predict.cpp:362  CG_G2Trace  void CG_G2Trace(trace_t* result, const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, int skipNumber, contentsFlags_t mask)
cgame/cg_predict.cpp:366  CG_G2Trace  trap->CM_Trace(&t, start, end, mins, maxs, 0, mask, 0);
cgame/cg_predict.cpp:379  CG_PointContents  contentsFlags_t CG_PointContents(const vec3_t point, int passEntityNum)
cgame/cg_predict.cpp:387  CG_PointContents  contents = trap->CM_PointContents(point, 0);
cgame/cg_predict.cpp:402  CG_PointContents  cmodel = trap->CM_InlineModel(ent->modelindex);
cgame/cg_predict.cpp:407  CG_PointContents  contents |= trap->CM_TransformedPointContents(point, cmodel, cent->lerpOrigin, cent->lerpAngles);
cgame/cg_predict.cpp:680  CG_TouchTriggerPrediction  cmodel = trap->CM_InlineModel(ent->modelindex);
cgame/cg_predict.cpp:685  CG_TouchTriggerPrediction  trap->CM_Trace(&trace, cg.predictedPlayerState.origin, cg.predictedPlayerState.origin, cg_pmove.mins, cg_pmove.maxs, cmodel, CONTENTS_ALL, 0);
cgame/cg_view.cpp:391  CG_ResetThirdPersonViewDamp  CG_Trace(&trace, cameraFocusLoc, cameramins, cameramaxs, cameraCurTarget, cg.snap->ps.clientNum, MASK_CAMERACLIP);
cgame/cg_view.cpp:397  CG_ResetThirdPersonViewDamp  CG_Trace(&trace, cameraCurTarget, cameramins, cameramaxs, cameraCurLoc, cg.snap->ps.clientNum, MASK_CAMERACLIP);
cgame/cg_view.cpp:447  CG_UpdateThirdPersonTargetDamp  CG_Trace(&trace, cameraFocusLoc, cameramins, cameramaxs, cameraCurTarget, cg.snap->ps.clientNum, MASK_CAMERACLIP);
cgame/cg_view.cpp:525  CG_UpdateThirdPersonCameraDamp  CG_Trace(&trace, cameraCurTarget, cameramins, cameramaxs, cameraCurLoc, cg.snap->ps.clientNum, MASK_CAMERACLIP);
cgame/cg_view.cpp:550  CG_UpdateThirdPersonCameraDamp  CG_Trace(&trace, cameraCurTarget, cameramins, cameramaxs, cameraCurLoc, cg.snap->ps.clientNum, MASK_CAMERACLIP);
cgame/cg_view.cpp:1026  CG_OffsetFighterView  CG_Trace(&trace, cg.refdef.vieworg, cameramins, cameramaxs, camOrg, cg.snap->ps.clientNum, MASK_CAMERACLIP);
cgame/cg_view.cpp:1042  CG_OffsetFighterView  CG_Trace(&trace, camOrg, cameramins, cameramaxs, camBackOrg, cg.snap->ps.clientNum, MASK_CAMERACLIP);
cgame/cg_view.cpp:1164  CG_CalcFov  cg.refdef.viewContents = CG_PointContents(cg.refdef.vieworg, -1);
cgame/cg_view.cpp:1286  CG_ThirdPersonActionCam  CG_Trace(&tr, cent->lerpOrigin, nullptr, nullptr, desiredPos, cent->currentState.number, MASK_SOLID);
cgame/cg_view.cpp:1311  CG_ThirdPersonActionCam  CG_Trace(&tr, cent->lerpOrigin, nullptr, nullptr, cg.refdef.vieworg, cent->currentState.number, MASK_SOLID);
cgame/cg_view.cpp:2161  CG_DrawAutoMap  CG_Trace(&tr, cg.predictedPlayerState.origin, playerMins, playerMaxs, fwd, cg.predictedPlayerState.clientNum, MASK_SOLID);
```

### Dead call sites (inside `#if 0`, `/* */` or `//`): 22

```text
cgame/cg_ents.cpp:2899  CG_CalcEntityLerpPositions  [dead] CG_Trace(&tr, cent->lerpOrigin, playerMins, playerMaxs, addedOffset, cent->currentState.number, MASK_PLAYERSOLID);
cgame/cg_event.cpp:1008  CG_G2MarkEvent  [dead] CG_G2Trace(&tr, es->origin, nullptr, nullptr, es->origin2, ignore, MASK_PLAYERSOLID);
cgame/cg_view.cpp:806  CG_GetVehicleCamPos  [dead] CG_Trace( &trace, cg.refdef.vieworg, mins, maxs, view, cg.predictedPlayerState.clientNum, MASK_CAMERACLIP);
cgame/cg_view.cpp:814  CG_GetVehicleCamPos  [dead] CG_Trace( &trace, cg.refdef.vieworg, mins, maxs, view, cg.predictedPlayerState.clientNum, MASK_CAMERACLIP);
cgame/cg_weapons.cpp:333  CG_LightningBolt  [dead] CG_Trace( &trace, muzzlePoint, vec3_origin, vec3_origin, endPoint, cent->currentState.number, MASK_SHOT );
game/NPC_AI_Grenadier.cpp:525  NPC_BSGrenadier_Attack  [dead] else if ( trap->InPVS( NPC->enemy->r.currentOrigin, NPC->r.currentOrigin ) )
game/NPC_AI_ImperialProbe.cpp:116  ImperialProbe_MaintainHeight  [dead] trap->Trace( &trace, NPC->r.currentOrigin, nullptr, nullptr, endPos, NPC->s.number, MASK_SOLID );
game/NPC_AI_Jedi.cpp:2665  Jedi_SaberBlock  [dead] trap->Trace( &tr, saberPoint, vec3_origin, vec3_origin, axisPoint, NPC->enemy->s.number, MASK_SHOT, EG2_Collision::G2_RETURNONHIT, 10 );
game/NPC_AI_Jedi.cpp:4383  Jedi_Combat  [dead] trap->Trace( &trace, NPC->r.currentOrigin, NPC->r.mins, NPC->r.maxs, end, NPC->s.number, NPC->clipmask|CONTENTS_BOTCLIP );
game/NPC_AI_Jedi.cpp:4391  Jedi_Combat  [dead] trap->Trace( &trace, NPC->r.currentOrigin, NPC->r.mins, NPC->r.maxs, end, NPC->s.number, NPC->clipmask|CONTENTS_BOTCLIP );
game/NPC_AI_Utils.cpp:462  AI_GetGroup  [dead] if ( trap->InPVS( waiter->r.currentOrigin, member->r.currentOrigin ) )
game/NPC_behavior.cpp:441  NPC_CheckInvestigate  [dead] // if(!trap->InPVSIgnorePortals(ent->r.currentOrigin, NPC->r.currentOrigin))//should we be able to hear through areaportals?
game/NPC_behavior.cpp:1304  NPC_CheckSurrender  [dead] if ( trap->InPVS( NPC->r.currentOrigin, NPC->enemy->r.currentOrigin ) )
game/NPC_behavior.cpp:1321  NPC_CheckSurrender  [dead] if ( trap->InPVS( NPC->r.currentOrigin, NPC->enemy->r.currentOrigin ) )
game/NPC_behavior.cpp:1571  NPC_BSEmplaced  [dead] else if ( trap->InPVS( NPC->enemy->r.currentOrigin, NPC->r.currentOrigin ) )
game/NPC_spawn.cpp:1164  New_NPC_t  [dead] trap->Trace( &tr, ent->r.currentOrigin, ent->r.mins, ent->r.maxs, ent->r.currentOrigin, ent->s.number, MASK_NPCSOLID );
game/NPC_stats.cpp:2052  NPC_ParseParms  [dead] trap->Trace( &tr, NPC->s.origin, NPC->r.mins, NPC->r.maxs, bottom, NPC->s.number, MASK_NPCSOLID );
game/ai_wpnav.cpp:764  CanGetToVector  [dead] trap->Trace(&tr, org1, mins, maxs, org2, ENTITYNUM_NONE, MASK_SOLID, false, 0, 0);
game/ai_wpnav.cpp:786  CanGetToVector  [dead] trap->Trace(&tr, midpos, nullptr, nullptr, dmid, ENTITYNUM_NONE, MASK_SOLID, false, 0, 0);
game/ai_wpnav.cpp:793  CanGetToVector  [dead] trap->Trace(&tr, midpos, nullptr, nullptr, dmid, ENTITYNUM_NONE, MASK_SOLID, false, 0, 0);
game/bg_pmove.cpp:2168  PM_CheckJump  [dead] pm->trace( &trace, pm->ps->origin, mins, maxs, traceto, pm->ps->clientNum, MASK_PLAYERSOLID );//FIXME: clip brushes too?
game/bg_slidemove.cpp:939  PM_StepSlideMove  [dead] pm->trace( &trace, pm->ps->origin, pm->mins, pm->maxs, start_o, pm->ps->clientNum, pm->tracemask);
```
