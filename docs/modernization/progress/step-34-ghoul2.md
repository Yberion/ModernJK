# Step 34: the renderers' Ghoul2 and models' code written once

Plan step 34 ([../PLAN.md](../PLAN.md)): the renderers' Ghoul2 and models' code, held three times (the multiplayer client's renderer `src/codemp/rd-vanilla`, its dedicated server's `src/codemp/rd-dedicated`, the single player's `src/code/rd-vanilla`, which also builds Jedi Outcast's with `JK2_MODE`), written once in `src/shared/ghoul2/engine`, so that a fix is made once for the three games; the differences between the copies listed first, each shown and decided; the drawing (`R_AddGhoulSurfaces`, `RB_SurfaceGhoul`) left to step 25. With it, step 24's decisions 172 and 173 ([step-24-collision.md](step-24-collision.md) section 2.10): the MD3 files checked where the one loader reads them, with a fuzzer, and a fuzzer of the multiplayer client's Ghoul2 calls.

What step 24 already wrote once for the three renderers, not redone here (`src/shared/ghoul2/engine`, [../../../src/shared/ghoul2/README.md](../../../src/shared/ghoul2/README.md)): the models' files' check (`G2_file`), the skeleton's evaluation and the overrides' list (`G2_skeleton`, `G2_bone_list.h`), the traces' test (`G2_trace`, `G2_skin_cache`, `G2_triangle_trees`), the calls' values' checks (`G2_calls.h`).

## 1. Parts

| part | what | state |
|---|---|---|
| 0 | the inventory: every top-level function of the seven files in the three copies, its differences classed (section 3); the decisions | ✅ done (12 December 2026): the inventory (section 3), decisions 1 to 21 (section 2) |
| 1 | the checks first (decision 1): the Ghoul2 digest in the three copies as they are, the references recorded on the code before the step | ✅ done (12 December 2026): the digest and its references (section 4), the defects its checks found fixed first (decisions 22 to 27) |
| 2 | one set of types for the three games, the limits (decision 4), the code no game reaches left out (decision 16) | ✅ done (13 December 2026): the records and the instance written once (`src/shared/ghoul2/engine/G2_types.h`), 1,024 instances and 8 models an instance in the three games, the code no game reaches removed (section 5), decisions 28 to 30 |
| 3 | `G2_bolts.cpp`, `G2_surfaces.cpp`, `G2_misc.cpp` and the gore (decisions 5, 6, 7, 14, 15) | ✅ done (13 December 2026): the surfaces, the bolts, the traces' walk and the gore written once (`src/shared/ghoul2/engine`), the root surface's lost override fixed, the generated surfaces removed (section 6), decisions 31 to 38 |
| 4 | `G2_bones.cpp`: the animations, the ragdoll, the inverse kinematics (decisions 8, 9, 10, 21) | ✅ done (13 December 2026): the bones' overrides, the ragdoll and the inverse kinematics written once (`src/shared/ghoul2/engine/G2_bones.cpp`), the ragdoll's calls to the game one way, a body's fall sound at a joint's snap in Jedi Academy, the bones' list trimmed, the frames bounded by the animation's file (section 7), decisions 39 to 43 |
| 5 | `G2_API.cpp`: the interface's form, the time, the single players' game calls, the bolts (decisions 2, 3, 11) | ✅ done (13 December 2026): the Ghoul2 calls written once (`src/shared/ghoul2/engine/G2_API.cpp`), every call naming a model by the instance and its index and giving its time, the multiplayer's two clocks removed, the bolts' axes chosen by each call, an instance freed with its last model (section 8), decisions 44 to 51 |
| 6 | `tr_model.cpp` and `tr_ghoul2.cpp` but the drawing, the MD3 files' check (decisions 12, 13, 17) | ✅ done (13 December 2026): the models' code written once (`src/shared/rd-common/tr_model.cpp`, `src/shared/ghoul2/engine/G2_load.cpp`, the skeleton in `G2_skeleton.cpp`), one registration for the client and the server's game, the single player's bolts at the exact pose, the multiplayer's client counting its levels, the MD3 files checked, a model that did not load no longer crashing the multiplayer (section 9), decisions 52 to 59 |
| 7 | the multiplayer client's calls' fuzzer (decision 18) | ✅ done (14 December 2026): `ghoul2_fuzz_calls_cl`, the cgame's and the UI's calls and the drawing on the client's renderer, the listen server's game, the cgame and the UI sharing the cache; an entity's surfaces drawn once it has added them all in the single player's fuzzer too; the defects found fixed: a bolt read through a moved model's freed bone list, a model bolted to a bone a frame late in the drawing, a bolt read after a drawing at the same time smoothed (section 10), decisions 60 to 68 |
| 8 | the audit | ✅ done (14 December 2026): ten readers' points verified at the step's last commit, those that need no decision fixed: a dedicated server stopping at its first map with `sv_pure` 1, Jedi Outcast's player losing its surfaces' state at a load, the gore sets' tags and copies, the instances' ids, a skin's index, the files' checks, the drawing's overflow check (section 11, decisions 69 to 79); eight decisions asked (section 11.4), all taken the same day (decisions 80 to 85: an attached model's bone exact, a damaged saved game's numbers refused, a refused mesh out of the cache, the ragdoll's collision a `bool`, the interfaces' unused entries and six settings removed, the fuzzers' skins), a bone cache of another skeleton made again (decision 86, the fuzzers'); one code for the two multiplayer renderers and a player's box's heights (decision 87), the saved games' bytes of what no game has removed (decision 88: version 5, the saved games of before refused); the scenarios, the demo and the sessions the same as part 7's |
| 9 | the step's end | ✅ done (14 December 2026): the server's tick against the code before the step the same within the measure's noise (Windows with clang -0.1 to +0.4 %, the VPS with GCC 15 -2.9 to -0.3 %, the same games played), the scenarios `golden: SAME` and the Ghoul2 digests the same with clang, MSVC and GCC 15 (section 12) |

The parts in that order (decision 19), each ending with its checks (decision 1's digests, the scenarios, the single player's sessions, the fuzzers, the tick when the server's code changes) and the VM validations before the next starts.

## 2. The decisions

The rule of the step (12 December 2026): of two behaviours, the most correct, reactive, precise and smooth is kept, whichever game it comes from; a game's own values (its feel, its tuning) stay its own where they differ on purpose (the single player keeps its identity).

Decided at part 0 (12 December 2026), the options of section 3.12:

1. **A Ghoul2 digest, bit for bit.** A debug setting folds every call's results (the returns, the bolts' matrices, the frames given back to the game, the traces' records, the lists' state) into a 64-bit hash, added first to the three copies as they are and recorded on the code before the step, then compared at each part: one line per scenario of the multiplayer's golden (302 lines of about 50 bytes, 15 KB more on its 845 KB), one per session of the single players, a multiplayer demo played back at a fixed frame time (the cgame, the gore, the drawing), and the calls' fuzzers' inputs replayed one by one through the reference build and the step's (the corpora stay in `build/`: 14,344, 8,988 and 8,154 inputs, nothing versioned). Each difference tied to its decision, as [../tools/gamestats/GOLDEN.md](../tools/gamestats/GOLDEN.md) does for the statistics: an improvement is a difference explained.
2. **The instance and the model's index in every call that names a model** (the multiplayer's form): the single players' game calls rewritten (about 280 in Jedi Academy, 200 in Jedi Outcast), their `game_import_t` changed, the index checked once in the shared code for the three games; the multiplayer's instances created and deleted by its engine's wrappers (the `CGhoul2Info_v**` calls).
3. **The time given by each call** (the single player's form): the multiplayer's two clocks (`G2API_SetTime`, `G2API_GetTime` and their 200 ms rule) removed, its engine's wrappers giving the server's tick or the client's frame time, so that no call takes another clock's time when one of them lags; the times the multiplayer's calls received measured first against those their callers give, on a listen server with bots.
4. **One limit for the three**: 1,024 instances, 8 models an instance; the single player's handles on 10 bits (its saved games of before checked, no compatibility kept).
5. **Every check of section 3.6 for the three games**, each defect reproduced first (a fuzzer or a session), shown before and after.
6. **The multiplayer's pruning of a root surface for the three**, the override's loss reproduced first and fixed if real.
7. **The lists trimmed and an instance without a model freed** (the multiplayer's), no entry added by a read (the single player's), `G2API_HaveWeGhoul2Models` true only while a model is held; the single players' callers of it read again.
8. **The frames out of an animation counted first** in the scenarios and the sessions; if no call reaches them, the file's bounds: a start outside it 0, an end past it the file's last frame; no write into a `const` parameter.
9. **`keepsBlend` for the three**; `r_ghoul2blendmultiplier` removed, its default kept (no scale).
10. **The ragdoll and the inverse kinematics written once**, each game's values from its tree's header (32 or 16 passes in a wall, the falling bodies' iterations doubled or not), the calls to each game's module by decision 21; the multiplayer's guards on the bones the solvers own for the three, checked on the single player's session of the inverse kinematics.
11. **The bolts' axes chosen by each call** (an enumeration), the global flags `gG2_GBMUseSPMethod` and `gG2_GBMNoReconstruct` removed (with them the flag a failed call left set); `G2API_GetGLAName`'s rule decided once both games' files are read (the single player's when the two names are the same everywhere).
12. **The skeleton outside the drawing exact for the three**, the distance of the single player's bolts between its smoothed and exact poses measured first; the drawing's smoothing unchanged.
13. **The models' cache's level counted by the multiplayer's client too**, the lightmaps deleted at every level for the three; the memory and the load's time measured over several maps.
14. **One gore structure** with the single player's fields, the multiplayer's cgame filling them for the marks it draws now; `_G2_GORE` removed (Jedi Outcast compiles the gore and asks for none).
15. **Jedi Outcast's skins' surfaces applied as Jedi Academy's**, its `.skin` files read first.
16. **The code of section 3.8 not carried.**
17. **The MD3 files checked in the library** (`CheckMd3File`, `src/shared/ghoul2/file.h`), from the one loader: a refused file named with why and the game's fallback model, the limits (1,000 vertices, 2,000 triangles) and the missing levels of detail refused there, no `ERR_DROP`; `ghoul2_fuzz_load` reading MD3 files too.
18. **The multiplayer client's calls' fuzzer a target of `fuzz_calls.cpp`** on the client's build, the cgame's and the UI's calls with it (the gore, `G2API_AttachEnt`, `R_AddGhoulSurfaces`), after part 5; the three fuzzers of the calls and the files' fuzzer drive the shared code once the parts move it.
19. **The parts of section 1, in that order.**
20. **The shared code in the engine's style** for now, as GUIDELINES.md section 5 has Ghoul2's engine side (`src/shared/ghoul2/engine`, not run through clang-tidy); the new code the step writes in the library (`src/shared/ghoul2`: the MD3 files' check, decision 17) follows the C++ Core Guidelines as the library does. A rewrite of the shared code to the guidelines, its digest the same to the bit, may be decided later.
21. **The ragdoll's calls to the game one way for the three**: the update parameters' virtual functions (`CRagDollUpdateParams`: the traces, a bone snapping past its limit, a bone in a wall, the debug lines), which the multiplayer's engine forwards to the cgame in place of `ri.CGVM_RagCallback` and its shared memory. A body's fall sound at a snap in the three games (the single player's `G2_BoneSnap`, empty with Raven's "fixme: add params callback", played by its game, where its ragdoll runs; the sounds are its own, `bg_pmove.cpp:3767`). The single player's push of a body off a wall kept (its ragdoll runs in the game: the push moves the entity the traces hit). None in the multiplayer: its ragdoll is drawn by each client only (`broadsword 0` by default), its server's body an entity whose box the traces hit, so that a push would draw the body away from where it is hit; the drawn body stays at the server's place.

Part 0 done (12 December 2026): the inventory (section 3), decisions 1 to 21.

Decided at part 1 (12 December 2026), each on a defect the digest's checks found (section 4.3):

22. **The multiplayer's saber knows a body's instance again by its handle**, no longer by its address: `w_saber.cpp` kept a body's past poses (`g_bodyPoses`, up to 50 ms) while `g_bodyPoseSource` held the same address, which the heap gives to the next instance once one is freed (a model or a team changed), so that a blow could be tested on the old model's pose. A call `G2API_InstanceHandle` (the list's handle, `CGhoul2Info_v::Handle`, given to each list allocated and never again) through the renderers, `refexport_t` (`REF_API_VERSION` 17) and the game's imports (`GAME_API_VERSION` 10); not in the digest (an identity, not a result).
23. **The evaluation made deterministic**: every read of memory nothing wrote, found by the fuzzers' builds with the locals at zero and at a pattern (`-ftrivial-auto-var-init`) and the heap filled at 0 and 255, fixed: an orientation of the angles not one of the six axes (`ORIGIN`, or any value a call gives) refused, its matrix's angles never set (`G2_Generate_Matrix`; `G2_IsAxis`, `src/shared/ghoul2/engine/G2_calls.h`); every field of `boneInfo_t` given a value (about 60 of the ragdoll's and the inverse kinematics', `newMatrix`: `G2_Add_Bone` copied a bone of the stack); and decisions 24 to 27. The skeleton's construction cache is not in question (a test of it cut was a chance result, 2 runs of 8); the flag `gG2_GBMUseSPMethod` a failed call leaves set is decision 11's (part 5).
24. **The single player's `trace_t` gives its collision part zero** (its constructor initializes `traceResult_t`, as the multiplayer's `trace_t{}`, an aggregate, does): `trace_t{}` left `allsolid`, `startsolid`, `entityNum`, the plane and the flags to the memory, which a writer setting some fields (the fuzzers' world, the collision's trace with no map loaded, `cm_engine.cpp`) gave on; the ragdoll read `startsolid` from it. 48 bytes more on the 1,088 the constructor writes; the multiplayer unchanged (a shared initializer would cost its server's every trace and hide a writer that forgets a field).
25. **A bolted model follows its parent's change**: `G2API_GetBoltMatrix` constructed the skeleton again only when the model asked had changed since its last construction at that time (`G2_NeedsRecalc`), while a call changing a model marks that model only: a saber bolted to a hand, read after the hand's bones changed at the same time, gave the hand of before. The chain of models the one asked is bolted to is read (`G2_NeedsRecalcBolted`, `G2_calls.h`, a test in `test/ghoul2`), in the three copies.
26. **A call sets only its own family of a bone's flags**: an animation call cleared the animation flags then added every flag it was given, so that it could set `BONE_ANGLES_RAGDOLL` or an angles' flag without what they need; now an animation call keeps `BONE_ANIM_TOTAL`'s flags only and an angles call `BONE_ANGLES_TOTAL`'s (26 places in the three `G2_bones.cpp`). No game passes a flag of the other family; the four calls that give back the flags a bone has (`G2API_GetBoneAnim` then `G2API_SetBoneAnim`, `bg_pangles.cpp`, `bg_pmove.cpp`, `cg_players.cpp`, `g_main.cpp`) set the same bones' angles just before, and the multiplayer's `BONE_NEED_TRANSFORM` is set by the animation call itself.
27. **Every field of `CRagDollUpdateParams` starts known** (zero, `groundEnt` `ENTITYNUM_NONE`, in both trees): the single player's inverse kinematics (`bg_pangles.cpp`) left `settleFrame` and `groundEnt` to the memory, which the ragdoll reads when no bone is under the inverse kinematics.

Decided at part 2 (13 December 2026):

28. **`BONE_ANIM_NO_LERP` removed**: the single player's bone flag that no call set, read only by a debug report (`G2API_DEBUG`); `BONE_ANIM_TOTAL` the multiplayer's in the three games.
29. **The code no game reaches found beyond section 3.8 removed too**: the cgames' `CG_RESIZE_G2*` exports (no engine calls them; the multiplayer's already in a comment), which held `mdxaBone_v`; the multiplayer's `G2API_LoadSaveCodeDestructGhoul2Info` (no caller, a companion of the saved instances of section 3.8); the `_SOF2`, `VV_GHOUL_HACKS` and `_RAG_PRINT_TEST` blocks (defined nowhere); the multiplayer's `CGhoul2Info_v` constructor and assignment from an int and its public handle (unused).
30. **The instances' array (`Ghoul2InfoArray`) written once at part 5**, with `G2_API.cpp`: its limits shared now (`G2_types.h`); its three copies differ by part 5's code (the vid_restart's keeping of the instances, absent from the dedicated server; the single player's skinned models forgotten with an instance).

Decided at part 3 (13 December 2026):

31. **The code no game reaches found in part 3 removed**: the generated surfaces and the bolts on a surface's number (`G2API_AddSurface`, `G2API_RemoveSurface`, `G2API_AddBoltSurfNum`, `G2_AddSurface`, `G2_Add_Bolt_Surf_Num`, `G2_Find_Bolt_Surface_Num`, the surface 10000, the generated surfaces' branch of a bolt's matrix, `G_SetBoltSurfaceRemoval` and `removeBoltSurface`, whose think stays reserved for the saved games of before): no game adds a surface or a bolt on a surface's number, and `removeBoltSurface` is set only by `G_SetBoltSurfaceRemoval`, which nothing calls; the fields `gen*` out of `surfaceInfo_t` (16 bytes an override), the single player's saved games keeping their bytes (zeros written, read and dropped); the multiplayer's traces' exception of the custom shader -20 (the multiplayer's server's game gives it to its models, `g_client.cpp`, but the traces never read the shader they looked up).
32. **A surface's override found by a linear search in the three games** (the multiplayer's): no state between the calls and no bound, where the single player's cache of 512 surfaces, reset before each walk, is written past by a mesh of more; the single player's drawing measured on a session.
33. **A skin's surfaces applied as the single player applies them, in the three games**: an override for each `*off` surface the file has on, none for the other surfaces the skin names (the multiplayer's override of no flags clears only `G2SURFACEFLAG_NODESCENDANTS`, which Carcass never writes).
34. **A gore mark's time given by its caller in part 3**: the multiplayer's renderer's clock until part 5 removes it (decision 3), the single player's `gore.currentTime`.
35. **Decision 7 applied by the parts of its files**: the bolts' and the surfaces' lists trimmed in part 3; the bones' list trimmed and no entry added by a read in part 4 (`G2_bones.cpp`); an instance without a model freed and `G2API_HaveWeGhoul2Models` in part 5 (`G2_API.cpp`), its single players' callers read there.
36. **`G2API_RemoveBolt` and `G2API_GetParentSurface` removed** from the renderers' interfaces and the single players' games' imports: no game calls them (`G2API_RemoveBolt`'s one caller was `removeBoltSurface`, decision 31's); `G2_Remove_Bolt` stays, the root surface's pruning's.
37. **The multiplayer's gore mark on a scaled body made at its scale**, reproduced first: `CG_AddGhoul2Mark` (`cg_players.cpp`) copied the scale the wrong way (`VectorCopy(goreSkin.scale, scale)`), so that the renderer made the mark on the body at scale 1 and the entity's scale was zeroed until its next drawing.
38. **The multiplayer's muzzle effects the single player has, an idea for later** ([../PLAN.md](../PLAN.md) step 37, outside this step): the rocket launcher's flames and steam thrown backwards (`rocket/muzzle_flash2`, which Raven took out of the multiplayer because an effect bolted to the weapon was drawn wrong there: fixed then if it still is), the bowcaster's alternate shot's sound, the thrown and placed weapons' gamepad rumble.

Decided at part 4 (13 December 2026):

39. **The ragdoll's traces each renderer's own** (decision 21 for its other calls): the single player's the server's trace, as before; the multiplayer client's the cgame's, called through the renderer's import `CGVM_RagTrace` with its arguments (`ri.CGVM_RagCallback` and its shared memory removed); the dedicated server's the world alone. The first settling runs inside `G2API_SetRagDoll`, before any update parameters of the game's; a bone snapping and a bone in a wall go through the update parameters' virtual functions (`BoneSnap`, `EffectorCollision`).
40. **The ragdoll's debug drawings and the virtual functions with no effect removed**: the multiplayer's box and line on a bone stuck more than 64 passes, sent to the cgame in its debug builds (the single player's in comments), with the cgame's `CG_DebugBoxLines`; `RagDollBegin` and `Collision` (never called), `RagDollSettled` (called, every override empty), `DebugLine` (called only in comments); the parameters' `groundEnt` (read only in a comment); `RAG_CALLBACK_BONEIMPACT` (never sent), with the callbacks' types and their shared buffer.
41. **The single players' inverse kinematics no game reaches removed**: Jedi Academy's game's `PM_IKUpdate` and `BG_IK_MoveLimb`, whose only call Raven put under `#if 0` ("rww 12/23/02 - I'm disabling this for now"); the games' imports no game calls, `G2API_SetBoneIKState` and `G2API_IKMove` (Jedi Academy, Jedi Outcast), `G2API_SetRagDoll` and `G2API_AnimateG2Models` (Jedi Outcast, which has no ragdoll), with the single player's renderer's two entries. The renderer's inverse kinematics stays: the multiplayer's throw uses it.
42. **An ended animation unpaused, the single player's rule in the three games**: the unpause fails (false), the bone left paused as it is. Its only caller is the single player's emplaced gun, which pauses `model_root` and unpauses it at each frame it does not fire (`cg_ents.cpp:433`); the multiplayer stopped the animation and cleared the pause.
43. **The stops and the removal say whether they did what they ask**: a stop true once its flags are cleared, the override freed or kept for its other flags (the multiplayer's false when kept); `G2API_RemoveBone` true only when the override is freed (the single player's true whenever found). No game reads them.

Decided at part 5 (13 December 2026):

44. **Part 5 one part**: `G2_API.cpp` written once with decisions 2, 3, 7, 11 and 30, the interfaces changed once (their versions raised once), the reference patched in stages as at parts 3 and 4.
45. **The code no game reaches found in part 5 removed** with its interfaces' entries (the renderers', the games' imports, the engines' wrappers), the fuzzers reading their inputs as before: 13 calls the engines pass on and no game makes (`G2API_DetachG2Model`, `G2API_GetAnimFileName`, `G2API_GetGhoul2ModelFlags`, `G2API_SetGhoul2ModelFlags`, `G2API_GetSurfaceIndex`, `G2API_SetLodBias`, `G2API_SetShader`, `G2API_IsPaused`, `G2API_StopBoneAngles`, `G2API_StopBoneAnglesIndex`, `G2API_SetBoneAnglesMatrix`, `G2API_SetBoneAnglesMatrixIndex`, `G2API_GetRagBonePos`, which always returned false) with their functions (`G2_IsPaused`, `G2_GetSurfaceIndex`, `G2_GetAnimFileName`, `G2_Stop_Bone_Angles`, `G2_Stop_Bone_Angles_Index`, `G2_Set_Bone_Angles_Matrix`, `G2_Set_Bone_Angles_Matrix_Index`); Jedi Outcast's game's six other imports of the ragdoll (it calls none); the multiplayer's modules' imports `G2API_SetGhoul2ModelIndexes`, `G2API_ListModelSurfaces` and `G2API_ListModelBones` and its renderer's entries no multiplayer module calls, the single player's calls (`G2API_GetAnimRange`, `G2API_GetBoneIndex`, `G2API_PauseBoneAnim`, `G2API_SetBoneAnimIndex`, `G2API_SetBoneAnglesIndex`, `G2API_StopBoneAnim`, `G2API_StopBoneAnimIndex`, `G2API_GiveMeVectorFromMatrix`, `G2API_GetAnimFileNameIndex`, `G2API_SetGhoul2ModelIndexes`, `G2API_ListSurfaces`, `G2API_ListBones`), which stay in the shared code and the single player's interface; the single player's cgame's listings' system calls (no cgame makes them, their numbers kept); the single player's `r_ghoul2timebase` (read nowhere); the multiplayer's cgame's and UI's `G2API_SetTime` and `G2API_GetTime` (decision 3); the multiplayer client's vertex heap, given only to `G2API_CollisionDetect`, which never read it (256 KB).
46. **The single player's debug reporter removed** (`G2API_DEBUG`: `ErrorReporter`, `G2ERROR`, `G2WARNING`, `G2NOTE`, `G2ANIM`, `TestAllGhoul2Anims`, about 250 lines): it printed the failed calls and checked the animations in debug builds only, the multiplayer's macros empty; the calls return false or -1, the digest and the fuzzers check them.
47. **A model that does not load in `G2API_InitGhoul2Model` tested before an entry is added** (the single player's rule): nothing added, the instance left as it was; the multiplayer's game keeps a pointer to an instance without a model, as before (the multiplayer left a free entry at the list's end).
48. **A mesh whose animation is not one: the model invalid** (the multiplayer's rule), its calls refused and the game going on; the single player's `ERR_DROP` ended the game (a broken mod's model).
49. **The collisions in the trace's stable order** (the single player's): the multiplayer's `qsort` after the trace's `std::stable_sort` (`G2_trace.cpp`) removed, whose comparison never returned 0 (equal distances in any order, a comparison `qsort` does not allow).
50. **The animation's name `G2API_GetGLAName`, the mesh's** (the multiplayer's `mdxm->animName`) in the three games (decision 11's rule): both games' files read, every mesh's animation name is its animation's internal name (Jedi Academy's 86 meshes, Jedi Outcast's 48; the weapons' `*default` have no animation file), so that the two rules differ only while the single player plays a level's copy of the humanoid's animation (`_humanoid_kor1`...), where its internal name made `G_RagWantsHumanoidsOnly` (`g_main.cpp`), which compares the humanoid's name exactly, miss the humanoid (read).
51. **Each module gives its time** (decision 3): the cgame its `cg.time` (added to its import `G2API_SetRagDoll`, already given to `G2API_AnimateG2Models` and to a gore mark), the UI its own (already given), the server's game `sv.time` (already), the effects bolted to a model their frame's time (`mTime`, where the engine gave `mOldTime`, which the renderer ignored), the drawing `tr.refdef.time`; the times the multiplayer's calls received measured first (section 8.2).

Decided at part 6 (13 December 2026):

52. **Part 6 one part**: `tr_model.cpp` and `tr_ghoul2.cpp` but the drawing written once with decisions 12, 13 and 17, the reference patched in stages as at parts 3 to 5.
53. **The models' code where it belongs**: the skeleton's construction and the bone cache's readings in `src/shared/ghoul2/engine/G2_skeleton.cpp`, the Ghoul2 files' loaders in `src/shared/ghoul2/engine/G2_load.cpp`, the models of every type (their registration, their files' cache, the MD3 meshes, their tags and bounds) in `src/shared/rd-common/tr_model.cpp` (not Ghoul2's own); each tree's own part in its `tr_model.cpp` and `tr_ghoul2.cpp`, the shared code calling it by name (the engine's memory, the multiplayer's pure servers, the single player's screen's dissolve and reloads on demand, Jedi Academy's levels' own humanoid animation, the humanoid skeleton of the tree's games). The two engines' memory managers written once: an idea of its own, plan step 38.
54. **One registration of a model for the client and the server's game** (`modelRegistration_t`): the server's (the multiplayer's listen server's game and its dedicated server) looks no shader up and loads Ghoul2's files only; its copies removed (`RE_RegisterServerModel`, `ServerLoadMDXA`, `ServerLoadMDXM`, `RE_RegisterServerModels_Malloc`, about 380 lines, and the dedicated server's copy of the client's registration, which nothing reached), with the renderer's entry no engine called (`refexport_t::RegisterServerModel`, `REF_API_VERSION` 22). The server's registration takes the client's checks (decision 5: a model that did not load gives 0 again; decision 56).
55. **An instance's models listed in G2_MAX_INSTANCE_MODELS entries for the skeleton's construction and the drawing** (`G2_Sort_Models`; 256 in the multiplayer, 32 in the single player, on the stack): no instance holds more (decision 4); the single player's saved game naming more refused as a damaged one (section 3.6's last row, which neither copy checked: a damaged file of more than 32 models wrote past the list).
56. **A model name starting with `*` that names nothing gives 0 without a model** (the multiplayer's rule): the single player and the multiplayer's server's registration allocated a bad model for each such name (`MAX_MOD_KNOWN`).
57. **The registration's flag put back as it was after an animation registered alone** (the multiplayer's rule): the single player left it set until the next model, so that meanwhile a level's end freed no model and an allocation failing could not free the cache.
58. **A mesh's surfaces' shaders**: each name looked up by the client's registration and kept for the cache's next levels (the multiplayer's rule: with the single player's, kept only when found, a mesh the listen server's game registered first, without shaders, would never get them); `[nomaterial]` not looked up (the single player's: the default shader at once, no shader nor image searched for that name, Jedi Academy's 175 surfaces, Jedi Outcast's 571); a missing shader index 0, the default shader (the multiplayer's; every mesh of both games has 0 there, counted: the same drawing).
59. **The multiplayer server's meshes' surfaces named as the client's**, lowercased and without their `_off` (Jedi Academy's 1,308 surfaces in 60 meshes, `torso_cap_head_off`...): found by the fuzzers once the registration was one (decision 54). The server's copy kept the names as the file wrote them, so that the server could not turn on an NPC's stump's cap by its name (`G_Dismember`, `g_combat.cpp:3122`: the cap off on the server, the client drawing it, the server's traces not hitting it), and on a listen server whichever loaded a mesh first named its surfaces for the other through the shared cache (read); the multiplayer's fuzzer's 2,333 inputs of 15,387 and 52 of the scenarios' 424 lines other (the weapons' free plays, the Reborn NPC's two scenarios), their calls the same, the golden statistics the same.

Decided at part 7 (13 and 14 December 2026):

60. **The multiplayer client's calls' fuzzer `ghoul2_fuzz_calls_cl`** (decision 18): a target of `fuzz_calls.cpp` built without `DEDICATED` on the client renderer's Ghoul2 files and models' cache (`rd-vanilla/tr_ghoul2.cpp`, `rd-vanilla/tr_model.cpp`, the shared files), the rest of the renderer (the shaders, the skins, the lighting, the back end) given by the target, as the single player's fuzzer has it; its corpus in `build/ghoul2/fuzz/calls_cl`. The client's `tr_init.cpp` holds the whole renderer (OpenGL), which the dedicated server's target's way (its `GetRefAPI`) would bring in.
61. **The client's target makes the server's target's calls and those only the cgame and the UI make**: the gore marks (`G2API_AddSkinGore`, `G2API_ClearSkinGore`, `G2API_GetNumGoreMarks`), an entity bolted to a model (`G2API_AttachEnt`, the effects'), the skinless models (`G2API_SkinlessModel`), a model bolted to another instance's bolt (the UI's `G2API_AttachG2Model`) and the instances drawn (`R_AddGhoulSurfaces`, then the back end). The module making a model's creation, and the calls after it, chosen by the input: the listen server's game before the client loads its media (the server's registration), the cgame or the UI (the client's), the cache shared as on a listen server, so that decision 59's case is fuzzed. The ragdoll on (`broadsword 1`, as a player sets it; the dedicated server registers `broadsword 0`, which leaves its target's ragdoll unstarted: no multiplayer server's game starts one).
62. **An entity's surfaces drawn once it has added them all, in the order added, in the client's and the single player's targets**: each body's surface before the gore marks chained to it, as the back end draws them. The single player's target drew each surface at once (`R_AddDrawSurf`), before `RenderSurfaces` chained its marks to it, so that the copy of a body's skinned vertices into its marks (`RB_SurfaceGhoul`'s gore chain) never ran; the client's renderer frees each body's surface it draws, whose chain, drawn at once, would be written in freed memory.
63. **`G2API_CopyGhoul2Pose` in the multiplayer's two targets**: the one call of the server's game no fuzzer made (the saber's past poses, `w_saber.cpp`), where the server's target read the call no game made (`G2API_GetRagBonePos`, decision 45), the inputs read as before.
64. **The client's corpus started from the server's**: libFuzzer's merge (`-merge=1`) kept the 2,387 of its inputs that add to the client's target's coverage, then fuzzed as the others.
65. **The client's target's digest the single player's**: every call's results and the vertices drawn; `digest_fuzz.sh` replays its corpus with the three others, a fuzzer one build lacks told and not compared.
66. **A bolt read after its model's record moved sets the skeleton up again**: a model added to an instance grows its vector of records, which move, while each model's bone cache keeps the address of its model's bone list of before (`CBoneCache::rootBoneList`), freed; a bolt read at the time of the bolt before it, the skeleton not set up again (`G2_NeedsRecalc`), evaluated its bones on demand through the freed list (AddressSanitizer's heap use after free, the shared code of the three games). Found by the single player's fuzzer's input `8fce4ce1…` run alone (in its corpus, the vectors' capacities the inputs before left avoided the move). `G2_NeedsRecalc` now asks for a construction when the cache's list is not its model's, as it did for a cache of another model's file: a comparison a bolt read, a construction only after a model was added. Counted first (`bolt_probe.py`): no game reaches it in the scenarios (up to 1,180,000 reads a server), the demo (260,000) or the single player's sessions (about 400,000).
67. **A model bolted to a bone follows the bone as drawn**: the back end skins the models once every model of the instance is set up, so that a model bolted to a bone took its parent's bone smoothed at the parent's last drawing (a frame late), or exact at its first drawing (`CBoneCache::EvalUnsmooth`), while the parent is drawn smoothed now; `EvalUnsmooth` now smooths the bone at this drawing when it is not yet (the computation the parent's drawing makes then, made once), so that the drawing's order changes nothing (the single player's fuzzer's corpus the same drawn at once or deferred). Jedi Outcast's drawing skins its models with the exact bones: its skeletons are no longer smoothed (`G2_DRAWING_SMOOTHS`, each tree's Ghoul2 header), so that its bolted models stay on the exact bones, as before. No game bolts a model to a bone in the drawing (their attachments are on surface tags, `*r_hand`, which read the bones not smoothed): counted 0 in the demo and the single player's sessions; a mod's would be.
68. **A bolt read outside the drawing is on the exact bone, whatever a drawing at the same time left** (`G2_GetBoltMatrixLow`: the bone not smoothed outside the drawing): decision 12 left a hole, a bolt the game read at the time of a drawing that followed its skeleton's construction at that time (the drawing sets its own up, smoothed, without the time `G2_NeedsRecalc` notes, and the game's next read sets nothing up again) taking the drawing's smoothed bones. Counted on part 6's code: `ja_ragdoll` 434 such reads, 402 off the exact bone, 1.07 units on average, 23.9 at most (the bodies falling: section 9.2's maximum, which decision 12 did not reach), `ja_t2_rancor` 66, each the exact bone's, the multiplayer's demo none.

Decided at part 8 (14 December 2026), each on a point of the audit's readers verified at the step's last commit (section 11):

69. **The models' cache guarded before it exists**: since part 6 the dedicated server stopped at its first map when `sv_pure` is set (`RE_RegisterModels_DumpNonPure`) or under `devmapmdl` and `devmapall` (`RE_RegisterModels_DeleteAll`), its cache made only after the level's start (`SV_SpawnServer` registers the media before `SVModelInit`): the copies' guards against a null cache were lost when the registration was written once (decision 54). The guards back in the three, and the server's `r_modelpoolmegs`, which its renderer never registers, read only where it is (an allocation's failure frees every model not of the level).
70. **Jedi Outcast's player keeps its surfaces at a load**: decision 15 applied Jedi Outcast's skins as Jedi Academy's, so that `G_SetSkin`, which only a saved game's load calls (for the player), cleared the player's model's overrides with the skin's: the AT-ST the player drives, its side guns lost (`AI_Atst.cpp`), drawn and firing again after a load (`g_weapon.cpp` reads their state). None of Jedi Outcast's skins turns a surface off (section 6.1): its call asks for no skin's surfaces (`renderSkin` 0), the overrides kept, Jedi Outcast's rule before the step; Jedi Academy's load keeps Raven's rule (its skins turn surfaces off).
71. **A gore set's tag only while its set exists**: the gore sets live in the renderer, neither saved nor kept over its restart, which numbers its new sets from 1 again, while the single player's saved game and the instances kept over a renderer's restart kept their models' tags: a body out of view would take the next marks' set, drawing another body's marks with that body's vertices' numbers (read past its own) and freeing them with itself. The tags dropped at the load and at the restart. The sets given back where a model's tag was overwritten without (an instance copied over one that holds models, `G2API_CopySpecificG2Model` over a model, a pose copied over a model), which kept their reference counts up for ever; an instance or a model copied onto itself left as it is (the instance was emptied).
72. **The instances' ids wrap within an int**: the slot's rollover test (`(id >> 10) > 1 << 21`) could never be true, so that the 2,097,151st free of one slot overflowed a signed int (undefined behaviour: the handle negative, the instance refused by every call, the slot lost); now the slot's first id again when the next would pass `INT_MAX` (a handle may then be given again, after about 2,100,000 frees of its slot).
73. **A module's index into its skins' list checked**: `G2API_SetGhoul2ModelIndexes` read `skinList[mCustomSkin]` with the single player's sabers' -1 (`wp_saber.cpp:349`, `508`, `wp_saberLoad.cpp:2125`), at every frame (`cg_ents.cpp`), before the cgame's list (`cgs.skins[-1]`, the last of its sounds' handles: a level of 380 sounds would draw a thrown saber with a sound's handle as its skin). An index out of `G2_GAME_SKINS` (each tree's Ghoul2 header: the single player's `MAX_CHARSKINS`, 64; none in the multiplayer, whose skins are the renderer's handles) gives no skin.
74. **The model files' checks** (GUIDELINES.md section 6): an `.md3` name holding another type refused (an MD3's levels of detail are read by their names, `_1.md3`, into one model: a Ghoul2 file there left its levels unset, a null drawn at a distance); an MD3's levels of detail of its first's frames (the drawing bounds an entity's frame by the first's, then reads the level it draws); an MD3's offsets multiples of 4 bytes and its frames' and tags' floats finite (a frame's radius is turned into a level of detail, an int); a mesh's surfaces fewer than 1,000 vertices and 2,000 triangles, as an MD3's (the drawing stops the game at either), its levels of detail at most 8 (`ghoul2::MAX_LEVELS_OF_DETAIL`: the gore marks' table of `MAX_LODS`); an animation's bones named (an empty name made the ragdoll write before the model's bone list) and its frames fewer than 100,000 (`FRAMES_LIMIT`, the library's evaluation's bound, which the engines' bound by the file no longer kept since decision 8). None of the games' files refused (`model_files.py`: Jedi Academy's 595 MD3, 127 meshes and 66 animations, Jedi Outcast's 276, 71 and 21; their most: 4 levels of detail, 781 vertices and 918 triangles a surface, 24,788 frames). Corrected on 28 December 2026: the mods' files had not been tried, and two checks refused sound ones, which OpenJK reads: an MD3's own name without an end within its 64 bytes (nothing reads it; an exporter wrote its whole path there: 13 models of Atlantica and Expedition, and Atlantica did not start), and a skeleton's compressed bones right after the frames instead of at the next multiple of 4 bytes (japro's `_humanoid.gla`; they are read byte by byte). The first is no longer checked, the second takes the header's place for them, after the frames and within the file. Of 1,012 distinct models of 96 pk3 files, the games' among them, one is refused, for a surface of 1,084 vertices (`modernjk_test_ghoul2 --check <files>`); of 144 maps, one, for its 257 areas or more (step 24, part 5).
75. **A surface bolt on fewer than three vertices gives none** (its triangle read past the surface's vertices, its bones' indexes then any, a write past the bone cache; a mod's file: the games' surfaces have 3 vertices or more); **a tag's frame below 0 the first** (`R_GetTag` bounded it from above only).
76. **The drawing's overflow check given a Ghoul2 surface's indexes**: `RB_SurfaceGhoul` gave `RB_CheckOverflow` its triangles, a third of its indexes, so that a surface batched after others of its shader and entity wrote past the indexes. array of 6,000 (the multiplayer and the single player, Raven's); now three a triangle, as the MD3 drawing gives them.
77. **The registration's flag put back after an error** (a drop thrown during a registration, an exception, left it set: no level's end freed a model, an allocation's failure could no longer free the cache; now restored as the registration ends, whichever way); **a free bone entry refuses a pause**, as every call by an index (`G2_Pause_Bone_Anim_Index` accepted one kept in the list's middle); **the multiplayer's inverse kinematics' update parameters known** (`bg_pmove.cpp`'s `settleFrame`, which the engine copies: decision 27's case in the multiplayer).
78. **The rules and the documents**: the includes (GUIDELINES.md section 4: the renderer's `tr_local.h` in angles from the code the renderers share, whose targets declare the renderer's folder a root, written into the rule; the same folder's headers in quotes); `g2_game_instances.h`'s notice ModernJK's; the orphans the step left (`r_ghoul2timebase` still registered by the single player, `NUM_G2T_TIME`, the multiplayer's `R_GetRNumEntities` and `R_SetRNumEntities`, `VectorAdvance`, `G2_GetGoreRecord`, `G2API_GetRagBonePos`'s and eight other declarations of the single player's `tr_init.cpp`, the ragdoll's `math.h` and `float.h` and the dedicated server's drawing's includes); the declarations written twice (`R_ModelGeneration`, `G2_ConstructGhoulSkeleton` and the single player's three of `G2_skeleton.cpp`'s functions) once in the shared headers; the dedicated server's sub-BSP its own part (`RE_LoadWorldMap_Actual`, empty: no `#ifndef DEDICATED` in the shared models' code); `modelcacheinfo`'s line one call (in a release build every model and the total were printed on one line); `sharedEIKMoveState`'s values unwritten (Enum.8 of the C++ Core Guidelines); the fuzzers' digest file through `q_fmt.h` (GUIDELINES.md section 13); the comments (the limits, the functions that were each renderer's, a removed function's or field's name, history, an attribution); the library's initialised MD3 records; the documents (section 11.2).
79. **The tools**: `digest_fuzz.sh` gives Jedi Outcast's fuzzer its own game's models (both builds read Jedi Academy's since part 1: its corpus was replayed on Jedi Academy's files); `model_files.py` counts what the files' checks could refuse; `bolt_probe.py` and `smoothing_probe.py` name the part's code they patch.

Decided at part 8 (14 December 2026), the questions of section 11.4, option a for questions 1 to 5 and 7:

80. **The bone a model is attached to read exact in the drawing too**, as a surface tag's (decision 67 revised): the attached model's own smoothing then follows its parent's drawn bone on a living body (one factor, one filter: the same matrix to the first order), where decision 67 smoothed it twice (a third of a frame behind), and its bones are exact outside the drawing (decision 68's hole for an attached model closed, the double smoothing of an instance drawn twice in a frame gone); `CBoneCache::EvalUnsmooth` and `G2_DRAWING_SMOOTHS` removed (Jedi Outcast's drawing, which skins with the exact bones, reads no smoothed bone again). No game attaches a model to a bone (decision 67's count).
81. **A single player's saved game's numbers checked against its models**: each override's surface and bone, each bolt's bone and surface and the root surface within the model the load sets up (-1 where a free entry has it), the lists' counts within 65,536; a saved game otherwise refused as damaged (`throw_error`, decision 55's way). A model not set up (its file missing) is checked against no count: every call refuses it, the drawing skips it.
82. **A mesh refused at its first registration leaves the models' cache** (`RE_RegisterModels_Forget`): kept, it was taken as it was when asked again once its animation loads (a pk3's order, a download), without its processing (its surfaces' names not lowercased, `_off` kept, no triangle trees, no renaming of the other game's humanoid).
83. **The ragdoll's collision a `bool`** (`CRagDollParams::fromFall`, the single player's game's interface: `GAME_API_VERSION` 20 in Jedi Academy and Jedi Outcast, whose engine is built from the same sources); the multiplayer's modules' structure keeps its int, converted at the engine's copy.
84. **The interfaces' entries and the settings no module reads removed**: the multiplayer renderer's `G2API_ListBones` and `G2API_ListSurfaces` (`REF_API_VERSION` 23), `G2API_GetBoltMatrix_NoReconstruct` in the multiplayer's game, cgame and UI (`GAME_API_VERSION` 13, `CGAME_API_VERSION` 21, `UI_API_VERSION` 15), `G2API_InitGhoul2Model`'s `customShader` with `CGhoul2Info::mCustomShader` in the three games (its 90 calls of the games and 3 of the menus; the single player's `REF_API_VERSION` 27; the saved games' bytes kept as zeros until decision 8's question), six settings no code read (`broadsword_kickbones`, `broadsword_playflop`, `broadsword_effcorr`, `broadsword_extra1`, `broadsword_extra2`, `broadsword_smallbbox`: no behaviour of their defaults lost).
85. **The calls' fuzzers' skins** (`src/shared/ghoul2/engine/G2_fuzz_skins.h`): the client's and the single player's targets give their models 15 skins made of the surfaces' names they know (each surface named by some, turned off by some, drawn with the default shader by others), chosen by the bits a byte they already read leaves unused (the corpora's inputs read as before), so that decision 33's `*off` surfaces, a skin naming a surface the model lacks, and the client's drawing's match of a surface's name in its skin are fuzzed. Made from the fuzzers' names rather than parsed from the game's `.skin` files: none is extracted with the models, and the inputs choose among more cases.
86. **A bone cache of another skeleton made again** (found by the calls' fuzzers after decisions 80 to 85: AddressSanitizer's heap overflow in the multiplayer server's target, part 7's code too): `G2_CopyPose` copying a model without a bone cache onto another model left that model's own cache, its tables the old skeleton's, which the next construction took for the new skeleton's bones (read and written past them). The game copies a pose between instances of the same models only (`w_saber.cpp`), the fuzzer between any. The construction now makes a cache of another size again; the corpora's results the same.
87. **One code** (question 6): the multiplayer's two renderers' identical functions (`G2_RegisterModel`, `G2_RegisterLevelAnimations`, `G2_PersistentMalloc`, `G2_PersistentFree`, `G2_GoreMarksAllModels`, `R_ModelPakChecksum`, `R_ModelFileStillPure`, `RE_HunkClearCrap`, `R_SVModelInit`) in `src/codemp/rd-common/tr_ghoul2_common.cpp`, which both compile with their own `tr_local.h`; each renderer's own whether a model goes through the server's registration (`G2_RegistersOnServer`: the dedicated server's `dedicated` 2, the listen server's game's calls). A player's box's heights (`DEFAULT_MINS_2`, `DEFAULT_MAXS_2`, `CROUCH_MAXS_2`, the same in the three games) once in `src/shared/qcommon/q_playerbox.h`, which the three `bg_public.h` and the ragdoll include (its copy `RAG_DEFAULT_MINS_2` removed). The multiplayer modules' ragdoll's structures left (their interface's boundary).
88. **The saved games' bytes of what no game has removed** (question 8): the generated surfaces' place and a bolt's surface type (decision 31), the custom shader (decision 84), the reserved think `removeBoltSurface`; the saved games' version 5 (`iSAVEGAME_VERSION`), a saved game of before refused with its version's message. The reference of the saved games' check is now one made by part 8's build.

## 3. Part 0: the inventory (12 December 2026)

### 3.1 The method

- Each copy of the seven files (`G2_API.cpp`, `G2_bolts.cpp`, `G2_bones.cpp`, `G2_misc.cpp`, `G2_surfaces.cpp`, `tr_model.cpp`, `tr_ghoul2.cpp`) split into its top-level functions and compared, the spaces normalised ([../tools/ghoul2/split.py](../tools/ghoul2/split.py), one function's difference [../tools/ghoul2/fdiff.py](../tools/ghoul2/fdiff.py)); the renderers' interfaces compared call by call ([../tools/ghoul2/apisig.py](../tools/ghoul2/apisig.py)).
- The multiplayer client's copy against the dedicated server's read whole here; the multiplayer's against the single player's read by four readers in parallel (one per file or pair of files), each difference classed: form (the same result for every input), type (it follows a difference of the types or of the interface, section 3.3), behaviour, a check one copy has, one tree only, Jedi Outcast, the gore, the drawing.
- Every point a decision rests on verified in the code at HEAD (the files and lines cited); the points read but not yet reproduced in a game are marked "read".

### 3.2 The files

| file | lines (mp / ded / sp) | functions the same in the three | differing mp/sp | mp only | sp only | mp and ded differing |
|---|---|---|---|---|---|---|
| `G2_API.cpp` | 2532 / 2292 / 2075 | 20 | 54 | 27 | 14 | 4 |
| `G2_bolts.cpp` | 295 / 295 / 239 | 1 | 5 | 1 | 0 | 0 |
| `G2_bones.cpp` | 4274 / 4086 / 4212 | 14 | 43 | 3 | 3 | 12 |
| `G2_misc.cpp` | 1202 / 1202 / 1234 | 15 | 12 | 4 | 2 | 3 |
| `G2_surfaces.cpp` | 612 / 612 / 394 | 0 | 11 | 3 | 0 | 0 |
| `tr_model.cpp` | 1782 / 1521 / 1143 | 4 | 20 | 7 | 0 | 10 |
| `tr_ghoul2.cpp` | 2980 / 2039 / 2208 | 13 | 18 | 14 | 1 | 4 |

The splitter's limits: a signature ending with `{ //` is not seen (`G2API_RemoveGhoul2Models`, mp only; `G2API_GetRagBonePos`, the same in both), nor a function defined in both branches of an `#if` (the live `G2_RagDollSettlePositionNumeroTrois` is the second, `_OLD_STYLE_SETTLE` being defined nowhere; `G2_SetRagDoll`'s middle); mp's `G2_Animate_Bone_List` with three arguments is dead, its four-argument one the same as sp's.

### 3.3 The types and the interfaces

- **The instance.** Both trees' `CGhoul2Info_v` is a handle into one array of the renderer (`IGhoul2InfoArray`, `TheGhoul2InfoArray`): 1,024 instances in the multiplayer (`MAX_G2_MODELS`, 10 bits of the handle), 512 in the single player (9 bits), past which both stop the game (`ERR_FATAL`). The models an instance holds at most (`G2_MAX_INSTANCE_MODELS`): 5 in the multiplayer, 8 in the single player.
- **The records.** The multiplayer's `src/codemp/ghoul2/ghoul2_shared.h`, `g2_local.h` and `G2.h`; the single player's `src/code/game/ghoul2_shared.h` and `src/code/ghoul2/G2.h`. The same records but: the single player's saved-game members (`sg_export`, `sg_import` in every record); its `CGhoul2Info::animModelIndexOffset` (Jedi Academy's single player picks the humanoid's animation per level, `G2API_SetAnimIndex`); the multiplayer's `boneInfo_t::lastTime` (written, read nowhere) and `boltInfo_t::position` (read only by the dead `G2API_GetBoltMatrix_SPMethod`); the bones' flags `BONE_NEED_TRANSFORM` (multiplayer, set in `G2_Set_Bone_Anim_Index` and read nowhere: a bone once animated keeps a flag, so that `G2_Remove_Bone_Index` never frees its entry) and `BONE_ANIM_NO_LERP` (single player, read by a debug report only); `GHOUL2_CRAZY_SMOOTH` (multiplayer, `G2API_AbsurdSmoothing`, the cgame's `cg_players.cpp:7530`); `mdxaBone_v` (used only by dead multiplayer functions); `mTransformedVertsArray` `size_t*` or `intptr_t*`; `mModelGeneration` or `mSetupGeneration` (the same test).
- **The gore.** The multiplayer's `SSkinGoreData` (`src/codemp/qcommon/q_shared.h`, the game's interface) lacks the single player's `uaxis`, `depthStart`, `depthEnd`, `useTheta`, `firstModel` and `currentTime` (`src/code/ghoul2/ghoul2_gore.h`); Jedi Outcast has no gore (`_G2_GORE` defined only without `JK2_MODE`, `src/code/qcommon/q_shared.h:38`), which also takes `mGoreSetTag` out of its records and saved games.
- **The renderers' interfaces** (`refexport_t`): 39 Ghoul2 calls of the same signature in both, 26 of different signatures, 21 of the multiplayer only, 8 of the single player only. The 26: the single player takes the model by its address (`CGhoul2Info*`) where the multiplayer takes the instance and the model's index (`G2API_AddBolt`, `SetBoneAnim`, `SetBoneAngles`, `GetBoneAnim`, `SetSkin`, `SetSurfaceOnOff`, `GetSurfaceRenderStatus`, `GetSurfaceName`, `GetGLAName`, `RemoveBone`, `AttachEnt`, `AttachG2Model`, `SetNewOrigin`); the multiplayer's game holds a pointer to an instance the renderer allocates (`G2API_InitGhoul2Model`, `RemoveGhoul2Model`, `CleanGhoul2Models` take `CGhoul2Info_v**`), the single player's game holds the instance itself; `G2API_SetRagDoll` takes the time in the single player; the single player's `G2API_GetBoneIndex` adds the bone when asked; the traces' heap (`IHeapAllocator*` or `CMiniHeap*`); the saved games.
- **The callers.** Both engines wrap the game's calls (`src/codemp/server/sv_gameapi.cpp`, `client/cl_cgameapi.cpp`, `client/cl_uiapi.cpp`; `src/code/server/sv_game.cpp`). The calls of the 26 whose form differs: about 280 in Jedi Academy's game and cgame, 200 in Jedi Outcast's, most as `gi.G2API_AddBolt(&ent->ghoul2[ent->playerModel], …)`: the single player's game indexes the instance itself, checked by an `assert` only (no check in a release build).
- **The clocks.** The multiplayer's renderer serves a listen server's game and the client: two clocks (`G2API_SetTime`, `G2API_GetTime`: the client's unless it is more than 200 ms ahead of the server's), read by the ragdoll's start, the gore's times and the drawing; the single player's calls take the time.
- **The calls only the multiplayer's cgame and UI make** (step 24's decision 173): `G2API_AddSkinGore`, `ClearSkinGore`, `GetNumGoreMarks`, `AttachEnt`, `SetTime`, `GetTime`, `SkinlessModel`.

### 3.4 The multiplayer client's copy against the dedicated server's

| what | client (`rd-vanilla`) | dedicated server (`rd-dedicated`) |
|---|---|---|
| the ragdoll's calls to the cgame (`ri.CGVM_RagCallback`: its traces, a bone snapping, a bone in a wall, the debug lines) | made when the cgame is loaded | none (no cgame): its ragdoll's trace meets nothing |
| `G2_SetRagDoll`'s switch on the phase (`RP_START_DEATH_ANIM`, `RP_CORPSE_SHOT`, the pelvis's offsets) | there | absent; no server game calls `G2API_SetRagDoll` |
| the models' registration | the client's (`RE_RegisterModel`) and the listen server's (`RE_RegisterServerModel`, `ServerLoadMDXA`, `ServerLoadMDXM`: no shaders, no world) | the server's only, the shaders not looked up |
| the vid_restart's keeping of the instances (`SaveGhoul2InfoArray`, `RestoreGhoul2InfoArray`, `SerializeGhoul2Info`) | there | none |
| the drawing (`R_AddGhoulSurfaces`, `RB_SurfaceGhoul`, `RenderSurfaces`, the LOD and fog) | there | none |
| `G2_Dedicated`'s default of `dedicated` | `"0"` | `"2"` |
| the big-endian code (`Q3_BIG_ENDIAN`) | there, never compiled | none |
| `R_LoadMD3`'s limits | `>=` (1,000 vertices, 2,000 triangles refused) | `>` |

The rest the same text (the debug prints' form aside).

### 3.5 The behaviours that differ between the multiplayer and the single player

Each verified in the code; "read" for those not yet reproduced in a game.

| subject | multiplayer | single player | where |
|---|---|---|---|
| a root surface set (a limb cut off) | the overrides of the surfaces and bones no longer under the root, the bolts on them and the models bolted to those bolts removed; nothing when the root does not change (read: an override turning off a surface under the root removed too, the surface then drawn again) | the root set only; the game removes the limb's weapons itself (`g_combat.cpp:1686`) | `G2_SetRootSurface`, `G2_RemoveRedundant*`, `G2_ConstructUsedBoneList` |
| a bolt, a surface, a bone override or a model removed | the free entries at the list's end removed; an instance left without a model freed and the game's pointer cleared | the entries kept free; the instance kept | `G2_Remove_Bolt`, `G2_RemoveSurface`, `G2_Remove_Bone_Index`, `G2API_RemoveGhoul2Model` |
| `G2API_HaveWeGhoul2Models` | a model is held | the handle is allocated (true after the only model is removed: `g_client.cpp:1666`, then `bg_panimate.cpp:4220`) | `G2_API.cpp` |
| a bone's animation read for a bone not in the list | an empty entry added (the list grows) | false, nothing added | `G2_Get_Bone_Anim` |
| an animation's frames out of range | bounded to [0, 100000) whatever the file, a frame past the file evaluated as frame 0 | bounded to the animation file's frames (a start outside 0, an end past the file 1), through writes into `const` parameters | `G2API_SetBoneAnim`, `G2API_SetBoneAnimIndex` |
| an animation set again without a blend during a blend into it | the blend cut (the bones jump) | the blend kept (`keepsBlend`) | `G2_Set_Bone_Anim_Index` |
| `r_ghoul2blendmultiplier` (default 1, not a cheat) | none | the blends' times scaled; 0 or below: no blend | `G2_Set_Bone_Anim_Index` |
| an animation or angles set on a bone of the ragdoll or the inverse kinematics | refused (true returned) | applied | `G2_Set_Bone_*` |
| the ragdoll's joints freed from their limits | after 32 passes in a wall | after 16 | `G2_RagDollSolve` |
| a body falling more than 100 units | twice the iterations | the same | `G2_RagDoll` |
| a ragdoll's bone snapping past its limit | the cgame told (`RAG_CALLBACK_BONESNAP`): a body's fall sound | nothing | `G2_BoneSnap` |
| a ragdoll's bone in a near-vertical wall | nothing (the code under `#if 0`) | the game told (`EffectorCollision`), which pushes the body off the wall (`g_main.cpp:1140`) | `G2_RagDollSettlePositionNumeroTrois` |
| the inverse kinematics on a bone already in the ragdoll | refused; the animation left when its frames are the same | set again; the animation always set again (its blend cut) | `G2_SetBoneIKState` |
| a bolt's matrix | its axes turned 90° about Z unless the game asks for the single player's (`_NoRecNoRot`), through a global flag that a failed call leaves set for the next | never turned | `G2API_GetBoltMatrix` |
| the skeleton built outside the drawing (a bolt asked) | not smoothed: the pose at the time asked | smoothed (`r_Ghoul2AnimSmooth` 0.25): the bolts at the last drawn smoothed bones | `G2_BoneSmoothing` |
| the animation's name | the name the mesh gives (`mdxm->animName`) | the internal name of the animation in use, after the level's offset | `G2API_GetGLAName` |
| a negative new origin's bolt | `ERR_DROP` (the cgame gives `G2API_AddBolt`'s -1, `cg_ents.cpp:1158`) | ignored | `G2API_SetNewOrigin` |
| the skins' indexes | `mCustomSkin` a renderer's handle; `G2API_SetGhoul2ModelIndexes` does nothing | `mCustomSkin` the game's index into its list, `G2API_SetGhoul2ModelIndexes` setting `mSkin` | `G2_API.cpp` |
| a model's surface override lookup | a linear search | a cache of 512 surfaces built at each walk (a mesh of more than 512 surfaces writes past it: the files' check bounds only their count's lower end) | `G2_FindOverrideSurface` |
| a trace through a server's instance (custom shader -20) | the shader skipped | looked up (an out-of-range warning) | `G2_TraceModels` |
| a trace's records | the nearest contact | the nearest and the farthest (`G2_COLLIDE`) | `G2_TraceModels` |
| the gore marks | oriented by the angle; every triangle under the mark; the renderer's clock | along the saber's swing when asked; between the depths asked; from the model asked; the caller's time | `G2_GorePolys`, `G2API_AddSkinGore` |
| a model whose registration failed, asked again | its handle (a bad model): a second mesh naming the same missing or refused animation reads a null animation (a crash) | 0 every time | `RE_RegisterModel_Actual`, `R_LoadMDXM` |
| a model name starting with `*` unknown | 0, nothing allocated | a bad model allocated and hashed | `RE_RegisterModel_Actual` |
| an MD3 missing a level of detail between two present | the gap kept (a null drawn: a crash) | `ERR_DROP` | `RE_RegisterModel_Actual` |
| the registration's flag after a top-level `.gla` | restored | left set until the next model: no model freed meanwhile | `RE_RegisterModel` |
| the lightmaps at a level's start | deleted at every level | at `devmapbsp` and `devmapall` only (the collision map too) | `RE_RegisterMedia_LevelLoadBegin` |
| the models' cache's level | counted by the server's load only: a client on a remote server never frees its models (`r_modelpoolmegs`) | counted at every map | `sv_init.cpp:458` |
| a mesh's surface whose shader is missing | the default shader | the file's shader index kept (another shader drawn) | `R_LoadMDXM` |
| an unpaused animation that has ended | stopped, the pause cleared | false, the pause kept (read) | `G2_Pause_Bone_Anim` |

### 3.6 The checks one copy has

Each a value a game's call or a file gives, checked in one copy and followed in the other.

| check | in | the other copy, on that input |
|---|---|---|
| a bolt's or a surface's index in the list (`G2_Remove_Bolt`, `G2_RemoveSurface`) | single player | written out of the list (only -1 refused); the single player's game gives any int (`g_utils.cpp:1655`, `1658`) |
| a bone's index below 0 (`G2_Set_Bone_Anim_Index`, `_Angles_Index`, `_Angles_Matrix_Index`, `G2_Stop_Bone_Anim_Index`) | single player | `blist[-1]` read and written |
| a surface's index (`G2API_GetParentSurface`) | single player | read past the table |
| a model handle that is not a mesh (`G2API_GetAnimFileNameIndex`) | single player | a null read |
| an empty instance or a free first model (`G2API_AddSkinGore`); a gore set the tag no longer names (`G2API_CopyGhoul2Instance`) | single player | a null read |
| no records' map (`G2API_CollisionDetect`); both models set up (`G2API_AttachG2Model`) | single player | the gore's branch without gore; a link written on a free model |
| the outputs a caller leaves null (`G2_Get_Bone_Anim_Index`) | single player | written through null |
| the angles' matrix's cache forgotten after a renderer's restart (`DeserializeGhoul2Info`) | single player | kept |
| a model whose registration failed returns 0 | single player | see section 3.5 (a crash) |
| an MD3's levels of detail without a gap | single player | a crash |
| an MD3's surface at 1,000 vertices or 2,000 triangles | multiplayer client | accepted, then the drawing drops the game (`RB_CheckOverflow`) |
| the models' hash defined for bytes from 0x80 | multiplayer | `tolower` of a negative `char` (undefined) |
| the frames of every caller bounded (`ghoul2::BoundFrames`) and a blend from an animation ended below frame 1 | multiplayer | the blend from frame -1 or -2, evaluated as frame 0 |
| a skin naming a surface the model lacks (`G2API_SetSurfaceOnOffFromSkin`) | multiplayer | flags read uninitialised (no effect) |
| the models a saved game holds, against the skeleton's list of 32 (`G2_Sort_Models`) | neither | the single player's load takes any count |

### 3.7 Jedi Outcast's own

- the humanoids of the other game converted into its own skeleton (`R_LoadMDXM`: a Jedi Academy humanoid of 53 bones renamed by `NewToOldRemapTable`; Jedi Academy converts Jedi Outcast's 72 by `OldToNewRemapTable`), the converted meshes' surfaces' names lowercased and their `_off` removed;
- no gore (section 3.3);
- a skin's surfaces not applied (`G2API_SetSkin`);
- its saved games' chunk (`GL2S` with its size, Jedi Academy's `GHL2`), and a model count read only when the chunk has data;
- its drawing evaluates the bones without the smoothing (`RB_SurfaceGhoul`), left to step 25.

### 3.8 The code no game reaches

Not carried into the one code unless decided otherwise: `G2API_GetBoltMatrix_SPMethod`, `G2_LerpAngles`, `G2_Animate_Bone_List` (three arguments), `G2_CreateQuaterion`, `G2_CreateMatrixFromQuaterion`, `G2_SetUpBolts`, `G2_ProcessSurfaceBolt`, `G2_ProcessGeneratedSurfaceBolts`, `ProcessModelBoltSurfaces`, `G2_Find_Bone_ByNum`, the `CREATE_LIMB_HIERARCHY` functions (`BoneIsRootParent`, `BoneIsOtherParent`, `BoneIsBottom`, `ShiftMemoryDown`, `BoneParentChildIndex`), `G2_RagPrintMatrix`, `G2_FreeRag`, `R_ModelFree`, `Ghoul2InfoArray_Free`, `G2API_DoesBoneExist` (reads the mesh's absent `mdxa`: always false), `G2API_GetSurfaceOnOff` and `G2_IsSurfaceOff`, `G2API_DetachEnt`, `G2API_FreeSaveBuffer`, the multiplayer's saved instances (`G2API_SaveGhoul2Models`, `G2API_LoadGhoul2Models`, no caller), `G2_Find_Bolt_Bone_Num`, the members `lastTime`, `position`, `BONE_NEED_TRANSFORM`, `mdxaBone_v`, the leak tracker (`_FULL_G2_LEAK_CHECKING`), the timers (`G2_PERFORMANCE_ANALYSIS`), the `#if 0` and `Q3_BIG_ENDIAN` blocks; `G2_RemoveRedundantBolts`' block for the generated surfaces (without its `else`, it reads past the list after a removal; no game makes such a bolt).

### 3.9 What stays each tree's own

The drawing (step 25); the engines' wrappers of the game's calls; the single player's saved games (its archivers); the multiplayer's listen server's registration and its vid_restart's keeping of the instances; what each game's module does with the ragdoll's calls (question 21); the dedicated server without shaders, cgame or drawing; Jedi Outcast's parts (section 3.7).

### 3.10 The detail the parts need, file by file

The form's differences are not listed: the prints and their wording, the casts, `const`, the asserts and the debug-only code (`G2API_DEBUG`, defined in the single player's debug builds only, its `G2ERROR`, `G2WARNING`, `G2NOTE`, `G2ANIM` and `ErrorReporter`; the multiplayer's `_DEBUG` clamps), the names, the order of equivalent tests, `Q_floor` against `Q_floorf` or `Q_sqrt` against `Q_sqrtf` where the result is the same float; either copy gives the same result for every input, and `fdiff.py` shows them. A null name the single player refuses before a search, the multiplayer's search finds nothing with it (`Q_stricmp(x, nullptr)` is -1): the same result. "Read" marks a place a reader's report gives and that is verified when its part uses it.

**`G2_API.cpp`, the calls of one tree only** (every call a game makes is kept for the three, decision 2; those no game makes are section 3.8's):

| call | tree | what it does | callers |
|---|---|---|---|
| `G2API_SetTime`, `G2API_GetTime` | multiplayer | the two clocks (decision 3 removes them) | `cl_cgame.cpp:588`, `590`, `sv_init.cpp:578`, `622`, the cgame's and UI's wrappers (`cl_cgameapi.cpp:721`, `cl_uiapi.cpp:518`); read by `G2_SetRagDoll`, `G2_GorePolys`, `RenderSurfaces`, `R_AddGhoulSurfaces` |
| `G2API_HasGhoul2ModelOnIndex` | multiplayer | whether an index holds a model | 23 calls: `cg_ents.cpp`, `cg_event.cpp`, `cg_players.cpp`, `cg_servercmds.cpp`, `cg_weapons.cpp`, `ui_saber.cpp` |
| `G2API_RemoveGhoul2Models` | multiplayer | every model removed, the instance deleted | `w_saber.cpp` |
| `G2API_ResetRagDoll` | multiplayer | the ragdoll's end | the wrappers of `G2API_SetRagDoll` given no parameters (`cl_cgameapi.cpp:741`, `cl_uiapi.cpp:532`, `sv_gameapi.cpp:1836`) |
| `G2API_AnimateG2ModelsRag` | multiplayer | the single player's `G2API_AnimateG2Models` under another name, the same body | the cgame's `cg_players.cpp:3046`, the movement code's inverse kinematics `bg_pmove.cpp:7703`; the single player's `bg_pangles.cpp:188`, `g_main.cpp:1495` |
| `G2API_AbsurdSmoothing` | multiplayer | `GHOUL2_CRAZY_SMOOTH`: the smoothing's factor 0.9 | `cg_players.cpp:7530`, `7534` |
| `G2API_SetBoltInfo` | multiplayer | a model's bolt link written | 8 calls: `cg_players.cpp`, `cg_weapons.cpp`, `g_client.cpp`, `g_spawn.cpp` |
| `G2API_CopySpecificG2Model` | multiplayer | one model copied into another instance (the games' `CopySpecificGhoul2Model`) | 9 calls through `cl_cgameapi.cpp:585`, `cl_uiapi.cpp:432`, `sv_gameapi.cpp:1721` |
| `G2API_CopyGhoul2Pose` | multiplayer | the server's pose of a past tick copied | `w_saber.cpp` |
| `G2API_DuplicateGhoul2Instance` | multiplayer | an instance allocated and copied (the single player copies into an instance it holds, `G2API_CopyGhoul2Instance`) | 17 calls: `cg_ents.cpp`, `cg_players.cpp`, `cg_servercmds.cpp`, `cg_snapshot.cpp`, `g_client.cpp`, `w_saber.cpp` |
| `G2API_SkinlessModel` | multiplayer | whether the skeleton is smoothed over the frames | `cg_ents.cpp` |
| `G2API_Ghoul2Size` | multiplayer | the instance's model count | the wrappers `cl_cgameapi.cpp:654`, `sv_gameapi.cpp:1766` (the single player reads `size()`) |
| `G2API_GetNumGoreMarks` | multiplayer | the marks a model holds | `cg_players.cpp:4904` |
| `G2API_IsGhoul2InfovValid` | multiplayer | whether an instance is allocated | the client's effects, `FxPrimitives.cpp` |
| `G2API_GetModelName` | multiplayer | a model's file name | `sv_world.cpp` |
| `G2API_BoltMatrixReconstruction`, `G2API_BoltMatrixSPMethod` | multiplayer | the global flags of `G2API_GetBoltMatrix` (decision 11 removes them) | the wrappers of `G2API_GetBoltMatrix_NoRecNoRot` (`cl_cgameapi.cpp:481`, `sv_gameapi.cpp:1631`) |
| `G2API_GetAnimIndex`, `G2API_SetAnimIndex` | single player | `animModelIndexOffset`, the level's humanoid animation (`SetAnimIndex` refuses an animation without the mesh's bones) | `cg_players.cpp`, `bg_panimate.cpp` |
| `G2API_GetBoneAnimIndex` | single player | a bone's animation by its index; on failure writes defaults through its five outputs without a null check | 13 calls: `AI_Tusken.cpp`, `AnimalNPC.cpp`, `SpeederNPC.cpp`, `bg_panimate.cpp`, `bg_pmove.cpp`, `cg_players.cpp`, `cg_weapons.cpp`, `g_main.cpp` |
| `G2API_GetAnimRangeIndex` | single player | an animation's frames by the bone's index | `cg_players.cpp:2315`, Jedi Outcast's `1860` |
| `G2API_PauseBoneAnimIndex` | single player | a pause by the bone's index | `g_combat.cpp:3855` to `3857`, Jedi Outcast's `3445` to `3447` |
| `G2API_GetAnimFileInternalNameIndex` | single player | the animation file's internal name | `NPC_stats.cpp` |
| `G2API_GetBoneIndex`'s `bAddIfNotFound` | single player | the bone added when absent | the single player's game (read: `g_client.cpp:1218`, true); the multiplayer's finds only and has no caller |

**`G2_API.cpp`, the types' differences the one code resolves** (section 3.3): `G2API_CleanGhoul2Models` deletes the multiplayer's instance and clears the game's pointer, destroys the single player's in place; `G2API_InitGhoul2Model` allocates the multiplayer's instance when the game's pointer is null, and on a model that fails to load the multiplayer leaves a free slot at the end where the single player tests a temporary first; `G2API_PrecacheGhoul2Model`, `G2_SetupModelPointers` and `G2_TestModelPointers` register through the listen server's registration in the multiplayer (`G2_ShouldRegisterServer`, `G2_Dedicated`) and add the level's offset in the single player (`animIndex + animModelIndexOffset`); the multiplayer's `G2API_SetSurfaceOnOff` and `G2API_SetNewOrigin` act on the instance's first model; the multiplayer's `G2API_AttachG2Model` sets up the instances (true when any of their models is set up: a link written on a free model), the single player's both models; the multiplayer's `G2API_CollisionDetect` sorts the records again (`qsort`, `QsortDistance`) after the trace's stable sort (equal distances then in the compiler's order); its `G2API_GetSurfaceName` prints an invalid surface's number in every build (`Q_Error` in a debug build), the single player only in a debug build; a `.gla` without its animation stops the single player's game (`ERR_DROP`), makes the multiplayer's model invalid; the multiplayer's `G2API_CopyGhoul2Instance` returns -1 (ignored).

**`G2_bones.cpp`**, beyond sections 3.5 and 3.6: the multiplayer looks the animation up by the model's file name (`R_GetModelByHandle(RE_RegisterModel(fileName))->mdxm->animIndex`) in `G2_IsPaused`, `G2_Stop_Bone_Anim`, `G2_Stop_Bone_Angles`, `G2_Set_Bone_Angles_Matrix` and `G2_Get_Bone_Index`, a hash lookup at each call and wrong with the single player's level offset: the one code takes `ghlInfo->animModel` and `aHeader` (read); `G2_Remove_Bone_Index` returns false in the multiplayer and true in the single player when the bone keeps flags (the game sees it through the `Stop` calls); `G2_Set_Bone_Angles_Index` with the premultiplied or postmultiplied angles refuses in the multiplayer (no model given), uses the model's animation in the single player (no multiplayer caller); the ragdoll's list (`rag`) a static vector in the multiplayer, a heap allocation never freed in the single player; `Rag_Trace` the cgame's `CG_Trace` in the multiplayer (the world alone, its entity faked, without a cgame), `ri.SV_Trace` in the single player (decision 21); `G2_SetRagDoll`'s time the clock in the multiplayer, a parameter in the single player (decision 3); the single player's `CRagDollInitialUpdateParams` for the first settling, its base class's virtual functions asserting where the multiplayer's do nothing, and its `groundEnt`; every other constant of the live ragdoll and inverse kinematics the same in both (0.75, 0.40, 1.5, 0.85; 0.6 above 32, 0.5 above 10; 0.25, 0.20; the iterations 4, 2, 12; 1,000 ms; 15.0; the gravity 3, the mass 0.09, ×60; 0.2, 16, ×8; -23; 40; the inverse kinematics' speed 0.4, its blend 150 ms; the 20 settling passes).

**`G2_misc.cpp`, `G2_surfaces.cpp`, `G2_bolts.cpp`**, beyond sections 3.5 and 3.6: the skins' surfaces (`G2_SetSurfaceOnOffFromSkin` in the multiplayer's `G2_surfaces.cpp`, `G2API_SetSurfaceOnOffFromSkin` in the single player's `tr_ghoul2.cpp:924`): the multiplayer also turns on, with an override of no flags, the other surfaces the skin names (which clears a file's flag such as `G2SURFACEFLAG_NODESCENDANTS`), the single player has that call commented out; both turn the `*off` surfaces off. The saved instances: the single player's through `ojk::SavedGameHelper` (`g_savegame.cpp:810`, `1003`; Jedi Outcast's `631`, `792`), its load forgetting the angles' matrices' cache; the multiplayer's by `memcpy` into a buffer (`BOLT_SAVE_BLOCK_SIZE` without the bolt's `position`), called by nothing. `r_verbose` read as an integer (multiplayer) or a float (single player) by the models' listings (`G2API_ListSurfaces`, `G2API_ListBones`). `G2_FindRecursiveSurface` has no caller in the single player. The gore's marks (section 3.5): the multiplayer's `CG_AddGhoul2Mark` (`cg_players.cpp:4895`, at most `cg_ghoul2Marks` 16 marks a model; called by `cg_event.cpp:1057`, `1068`, `1073`, `cg_main.cpp:164`, `cg_players.cpp:5029`, `5036`) fills the structure; the single player's saber marks use `uaxis`, the depths (-10 to 15 for a saber, ±1000 otherwise, `cg_players.cpp:93` to `104`) and `firstModel` (`saberNum + 1`, `cg_players.cpp:4968`); the marks' storage `Z_Malloc` with `TAG_GHOUL2_GORE` (multiplayer) or `R_Malloc` with `TAG_GHOUL2` (single player).

**`tr_model.cpp`**, each tree's own and the cache:

- The models' memory, each engine's contract: the multiplayer's `Hunk_Alloc` (`h_low`, a `Z_Malloc` of the hunk's tag) freed by the engine's `Hunk_Clear`, which then calls `re->HunkClearCrap` (`RE_HunkClearCrap`: the generation changed, the shaders' hash killed, `tr.numModels`, the models' hash, `numShaders` and `numSkins` cleared); the single player's `R_Hunk_Alloc` (`ri.Malloc` of `TAG_HUNKALLOC`) freed by `ri.Hunk_ClearToMark` at `RE_BeginRegistration`, then `R_Init` and `R_ModelInit` build them again.
- The multiplayer's own: `sv_pure`'s `RE_RegisterModels_DumpNonPure` (at a level's start, the cached models not in an allowed pure pak, or whose pak's checksum changed, freed; `iPAKFileCheckSum` recorded at each model's load by `FS_FileIsInPAK`); `R_SVModelInit` (the dedicated server's, and the fuzzer's); `R_LerpTag` returning whether both tags were found (the cgame tests it, `cg_players.cpp:930`; the single player's returns nothing).
- The single player's own: `RE_AnimationCFGs_DeleteAll` (the renderer's cache of the `animation.cfg` files) at `devmapmdl` and `devmapall`; the screen's dissolve (`RE_InitDissolve`, `bAllowScreenDissolve` given to `RE_RegisterMedia_LevelLoadBegin`) and the client's loading flag (`gbAlreadyDoingLoad`) at `RE_RegisterMedia_LevelLoadEnd`; the BSP loaded again at `devmapbsp`.
- The cache, the same code in both: the level counted up at `RE_RegisterMedia_LevelLoadBegin` when the map's name changes; each model's last level set at its load or registration; `RE_RegisterModels_LevelLoadEnd(false)` (from `CL_FirstSnapshot`) frees the models of earlier levels only while the models' memory is above `r_modelpoolmegs` (20 MB), in the names' order; `true` (after a failed `Z_Malloc`) frees every model not of this level; `RE_RegisterModels_DeleteAll` at `devmapmdl` and `devmapall`; nothing freed while `gbInsideRegisterModel` is set. The generation (`R_ModelGeneration`) changed more often in the multiplayer (each level's start, the pure dump, `RE_HunkClearCrap`): no visible effect.

**`tr_ghoul2.cpp`**, beyond sections 3.5 and 3.6:

- The single player's `R_LoadMDXM` registers, at every mesh's registration and when `sv_mapname` is not `nomap`, the level's humanoid animation (`models/players/<name>_<map>/<name>_<map>.gla`), which the instance reaches as `animIndex + animModelIndexOffset`: it relies on the registration's order (read; Jedi Outcast too).
- `G2_BoneSmoothing`: the multiplayer's smoothing on the client only (`HackadelicOnClient`, `dedicated` 0), 0.9 under `GHOUL2_CRAZY_SMOOTH`; the single player's whenever `r_Ghoul2AnimSmooth` is between 0 and 1 (decision 12); `r_Ghoul2AnimSmooth`'s default 0.3 in the multiplayer, 0.25 in the single player (read).
- `G2_Sort_Models`' list: 256 entries in the multiplayer, 32 in the single player.
- The drawing's differences, for step 25 (read): the fog (`R_GComputeFogNum`: the multiplayer's first fog the entity's cube touches; the single player's a fog that contains it, else the view's or a matching one, else the first); the level of detail (`G2_ComputeLOD`: the multiplayer's `r_autolodscalevalue`); a surface the skin does not name (`RenderSurfaces`: the default shader in the multiplayer, the model's own in the single player, which also skips the shadow's surface under `RF_NOSHADOW`); `R_AddGhoulSurfaces` (the multiplayer prefers the model's `mCustomSkin`, returns on `r_noServerGhoul2`; the single player's `RF_G2MINLOD` and `r_noGhoul2`); the drawn surfaces allocated one by one (multiplayer) or from a ring of 2,048 (single player); Jedi Outcast's bones evaluated without the smoothing; the gore's time (decision 3).

**The files the parts touch besides the seven**: the types' headers (`src/codemp/ghoul2/ghoul2_shared.h`, `g2_local.h`, `G2.h`, `G2_gore.h` with `G2_gore.cpp`, `G2_skeleton.h`, `G2_trace.h`; `src/code/game/ghoul2_shared.h`, `src/code/ghoul2/G2.h`, `ghoul2_gore.h`, `G2_skeleton.h`, `G2_trace.h`; the gore's headers hold the ragdoll's parameters too, `CRagDollParams`, `CRagDollUpdateParams`); `SSkinGoreData` in `src/codemp/qcommon/q_shared.h`; each renderer's `tr_local.h` (`model_t` the same but `numLods`, an `int` in the multiplayer client's, an `unsigned char` elsewhere) and `tr_init.cpp` (the `refexport_t` filled); the interfaces (`src/codemp/rd-common/tr_public.h`, `src/code/rd-common/tr_public.h`, the games' `g_public.h` and `cg_public.h`); the engines' wrappers (`src/codemp/server/sv_gameapi.cpp`, `src/codemp/client/cl_cgameapi.cpp`, `cl_uiapi.cpp`, `src/code/server/sv_game.cpp`); the dedicated server's other renderer files (`tr_init`, `tr_main`, `tr_shader`, `tr_skin`, `tr_mesh`, `tr_backend`), which give the shared code what it calls without drawing; the build lists (`src/codemp/rd-vanilla/CMakeLists.txt`, `src/code/rd-vanilla/CMakeLists.txt`, `src/codemp/CMakeLists.txt` for `modernjkded` and `ghoul2_fuzz_calls`, `src/code/CMakeLists.txt` for `ghoul2_fuzz_calls_sp` and `_jo`); the fuzzers (`src/codemp/ghoul2/fuzz/fuzz_calls.cpp`, `src/code/ghoul2/fuzz/fuzz_calls_sp.cpp`); the multiplayer's cgame's ragdoll's calls (`CG_RagCallback`, `cg_main.cpp:230`, whose bone snap's case falls into the next, harmless, `break` only there).

### 3.11 What each part finds out first

Known at part 0's end, found out by the part that needs it: the digest's values and where it is taken (part 1); the single player's calls that do not have the form `&x[i]` (part 5); whether the single player's saved games of before still load with 10-bit handles (part 2); where the multiplayer's client counts a level (part 6); whether the meshes' named animation and the animations' internal names are the same in both games' files (`G2API_GetGLAName`, part 5); whether Jedi Outcast's `.skin` files name `*off` surfaces (part 3); the points marked "read" above and in section 3.5.

### 3.12 The questions

Decisions 1 to 21 taken on 12 December 2026 (section 2): option a for questions 1 to 20, option b for question 21 (one way, the fall sound in the three games, no push in the multiplayer).

1. The step's checks: a digest of the Ghoul2 calls' results, bit for bit, recorded on the code before the step and compared at each part (the multiplayer's scenarios, the single player's sessions, a multiplayer demo, the calls' fuzzers' inputs), each difference tied to its decision; or the checks of before.
2. The interface for a model: the instance and the model's index in every call (the multiplayer's form, the single player's game calls rewritten), the model's address (the multiplayer's engine wrappers indexing), or both kept.
3. The time: given by each call (the single player's form), or the multiplayer's two clocks kept as its own part.
4. The limits: one value for the three (1,024 instances, 8 models an instance), or each game's.
5. The checks of section 3.6: every one kept for the three games.
6. A root surface: the multiplayer's pruning for the three (the lost override reproduced first), or the single player's root only with the multiplayer's cgame removing the limb's models.
7. The lists and instances: the multiplayer's trimming and freeing, no entry added by a read, `G2API_HaveWeGhoul2Models` true only with a model; or the single player's free entries.
8. The frames out of range: counted first in the scenarios and sessions, then one rule.
9. The blends: `keepsBlend` for the three; `r_ghoul2blendmultiplier` removed or kept.
10. The ragdoll and the inverse kinematics: one code with each game's values (32 or 16 passes, the falling bodies' iterations) and each game's calls to its module; the multiplayer's guards on the bones the solvers own for the three.
11. The bolts' axes: the multiplayer's turn chosen by each call (an enumeration), the global flags removed; the animation's name (`G2API_GetGLAName`): one rule after the games' files are read.
12. The skeleton outside the drawing: exact for the three (measured first in the single player), or the single player's smoothing kept.
13. The models' cache: the level counted by the multiplayer's client too; the lightmaps deleted at every level or at `devmapbsp`.
14. The gore: one structure for the three (the single player's fields, the multiplayer's marks as now), `_G2_GORE` removed (Jedi Outcast compiles it and asks for none); or the multiplayer's cgame given the single player's marks along the swing at once.
15. Jedi Outcast's skins' surfaces: applied as Jedi Academy's (its skins read first), or not.
16. The code of section 3.8 not carried.
17. The MD3 files' check (step 24's decision 172): in the library's `file.h` with its fuzzer `ghoul2_fuzz_load`, or a file and a fuzzer of their own.
18. The multiplayer client's calls' fuzzer (step 24's decision 173): a target of `fuzz_calls.cpp` on the client's build, or a source of its own.
19. The parts and their order.
20. The shared code and the C++ Core Guidelines: the engine's style, as GUIDELINES.md section 5 has Ghoul2's engine side since 5 December 2026; the guidelines while each part writes its files once; or the engine's style while the parts write the code once, then a part of its own rewriting the shared code to the guidelines, the digest the same to the bit.
21. The ragdoll's calls to the game (its traces, a bone snapping past its limit, a bone in a wall, the debug lines): the multiplayer's through the engine to the cgame (`ri.CGVM_RagCallback`, its shared memory), the single player's through the update parameters' virtual functions (`CRagDollUpdateParams`). The multiplayer's cgame plays a body's fall sound at a snap (`cg_main.cpp:243`) and its push off a wall is under `#if 0` (`cg_main.cpp:252`, and the renderer's call to it in `G2_RagDollSettlePositionNumeroTrois`); the single player's game pushes a body off a wall (`g_main.cpp:1140`) and plays nothing at a snap (`G2_BoneSnap` empty), its game having the fall sounds (`bg_pmove.cpp:3767`). One way for the three (the update parameters' virtual functions, the multiplayer's engine forwarding them to the cgame) and the fall sound in the three games, with a push of the multiplayer's drawn body off a wall measured then decided again, or without a push in the multiplayer.

## 4. Part 1: the digest and the references (12 December 2026)

### 4.1 The digest

`src/shared/ghoul2/engine/G2_digest.h`: a 64-bit FNV-1a hash of every Ghoul2 call's results, bit for bit: its return, then what it writes through its parameters (the integers, a float, the enumerations, a matrix, a name, the traces' records), only when it succeeded for a call that says so; and the vertices the drawing skins (`RB_SurfaceGhoul`, the multiplayer client's and the single player's). Each renderer's calls (86 in the multiplayer's, the single player's through `G2EX`) are wrappers (`G2Digested<...>::Entry<F>()`) only when `r_ghoul2Digest 1` (a cheat) is set before the renderer loads: otherwise the entries are the functions themselves, nothing more is run. `g2digest` prints `ghoul2 digest <hash> calls <count>` and starts a new one (the dedicated server registers it in `GetRefAPI`, its `R_Init` never called). The fuzzers: `GHOUL2_FUZZ_DIGEST=<file>` writes a line per input run (`G2_digest_fuzz.h`). `G2API_InstanceHandle` is not wrapped (decision 22).

### 4.2 Where it is taken, and the references

| check | how | reference |
|---|---|---|
| the scenarios | `scenarios.sh` (`DIGEST=1` by default): `g2digest` after each server's free play and after each scenario's waits (`gamestats_cfg.sh`), `gamestats_scn.py --digest` | `docs/modernization/tools/gamestats/scenarios_ghoul2.txt`: 424 lines, one per scenario (302) and per free play (122); [../tools/gamestats/GOLDEN.md](../tools/gamestats/GOLDEN.md) section 7 |
| the single player's sessions | `DIGEST=1 sp_sessions.sh <bin> <out> <tag>` | `ja_t2_rancor` 2535a994c3b5bf97 (302,162 calls), `ja_kor1` abe7e9b1a50dce71 (267,354), `jo_artus_detention` e994d52ce86da954 (305,739), `jo_yavin_swamp` a834fde8f6b44036 (395,017) |
| a multiplayer demo | `DIGEST=1 EXTRA="broadsword 1" pose_demo.sh <bin> <home> build/ghoul2/digest/mp.dm_26 8 30` (`com_debugSeed 7`: the cgame's effects draw random numbers) | 14589090317b4d50 (673,402 calls; part 2's e01578f4cbd7ead0, section 5.2): `mp/duel1`, 8 bots with weapons, `g_dismember 100`, every snapshot (`com_demoAllSnapshots 1`), recorded with `prediction_session.sh` |
| the calls' fuzzers | `digest_fuzz.sh <bin A> <bin B>`: the three corpora (`build/ghoul2/fuzz/calls`, `calls_sp`, `calls_jo`) run once in their order (`-runs=0 -shuffle=0`) by two builds, compared line by line | part 1's commit built in a worktree |

Each reference stable: two runs the same, and the same with the locals at zero and at a pattern (section 4.3). The references are part 1's code, its fixes included (decisions 22 to 27): the code before the step read memory nothing wrote, so that its digests changed with the build (section 4.3); the parts compare with part 1.

### 4.3 The defects the checks found

The digest of the code before the step was not stable: 18 of the scenarios' 424 lines changed between two runs (decision 22's address), and the fuzzers' inputs gave other digests with the locals at zero and at a pattern (`-ftrivial-auto-var-init=zero` or `pattern`, the fuzzers' preset): the multiplayer's because of `G2_Generate_Matrix` (decision 23), the single player's (82 inputs) and Jedi Outcast's (14) because of `trace_t{}` (decision 24). How the last was found, for the next one: a source then a variable (`-ftrivial-auto-var-init-stop-after=N`, the IR of N - 1 and N compared) pointed at a local that only moved the stack's leftovers; the bones' state dumped at each step of `G2_SetRagDoll` gave the first settle's pass, and the free stack filled with a chosen byte at points ever later gave the read (the digest followed the byte, zero against not zero, until the trace's call). Each fixed, then checked:

| check | result |
|---|---|
| the fuzzers, the locals at zero against a pattern | SAME on the three corpora |
| the fuzzers, the heap filled at 0 against 255 (the harnesses' `R_Malloc` and `operator new`) | SAME on the three corpora |
| the release build, the locals at zero against a pattern: the scenarios, the single player's sessions, the demo | the same digests, and the same as the build of the day |
| `cppcoreguidelines-pro-type-member-init` over the Ghoul2 code | 23 constructors that leave fields: `trace_t` and `CRagDollUpdateParams` fixed (decisions 24, 27), `CBoneCache`'s fields written by `G2_TransformGhoulBones` before any read, the others not read before written on the paths the fuzzers and the games run |

The server's tick against the code before the step (`tick_windows.sh`, 13 December 2026, clang, 16 bots, the same games played): `mp/ffa3` 118.1 to 119.0 µs, `mp/ctf5` 125.8 to 125.6, `mp/ffa2` 113.4 to 113.2, the same within the measure's noise.

The tools' fixes: the scenarios `ctf_return` and `cty_return` crashed since they were written (`G_ScenarioDroppedFlag`, `g_scenario.cpp`: no flag left once the scenario returned it); Jedi Outcast's fuzzer read a vector it never set. The VM validations (13 December 2026): a run is checked to have tested one state of the sources by a last build of each preset that has nothing left to do (ninja: a source, a header or a CMake file changed during the run builds again, FAIL), in place of the hash of the sources' contents at the start and the end (`source_hash.ps1` removed), which took 5 min 49 s each time over the Windows VM's shared folder; `validate.bat` names what it does before its first step. libFuzzer runs some inputs a second time (the same in both builds: 12 of 14,344 for the multiplayer's corpus, 360 of 8,988 for the single player's), the second run starting from the first's state.

## 5. Part 2: one set of types, the limits, the code no game reaches (13 December 2026)

### 5.1 What changed

- **One set of types**, `src/shared/ghoul2/engine/G2_types.h`: the records (`surfaceInfo_t`, `boneInfo_t`, `boltInfo_t`, `CGhoul2Info`), the instance (`IGhoul2InfoArray`, `CGhoul2Info_v`), `EG2_Collision` and the limits; the flags of a bone's override and of an instance's model (`boneFlags_t`, `ghoul2Flags_t`) in `src/shared/qcommon/q_ghoul2flags.h`, which every game already includes. Each tree's `ghoul2_shared.h` includes it, with its own part: the multiplayer's gore and clocks' count, the single player's `BONE_INDEX_INVALID` (its game's). The differences resolved: the single player's `animModelIndexOffset` in the three games (0 in the multiplayer); `mSetupGeneration` the one name of the setup's generation (the multiplayer's `mModelGeneration`, the same test); `mTransformedVertsArray` an `intptr_t*`, the type of a pointer held as an integer (the multiplayer's `size_t*`); `GHOUL2_CRAZY_SMOOTH`, the multiplayer's, in the three games' flags; `IGhoul2InfoArray`'s virtual destructor, the multiplayer's.
- **The instance reached by each module under its own name**, as the single player had it: the renderer's `TheGhoul2InfoArray` (`RENDERER`, now defined by the multiplayer's renderer, its dedicated server and its calls' fuzzer too), the single player's engine's `_TheGhoul2InfoArray`, its game's `TheGameGhoul2InfoArray`. One name in every module would let a Linux engine's definition take the place of the renderer's, which would then call itself back through the engine.
- **The single player's saved games of the records**: their `sg_export` and `sg_import` now `SavedGameClassArchiver` specializations in `src/code/qcommon/ojk_saved_game_class_archivers.h`, as `CollisionRecord_t`'s, the same bytes; an entity's instance handle written as before and read without being kept (the loading code cleared it, the loaded entity's instance made again from its models by `G2API_LoadGhoul2Models`).
- **The limits** (decision 4): 1,024 instances and 10 bits of a handle in the three games (the single player's 512 and 9), 8 models an instance (the multiplayer's 5). The single player's saved games of before load: a saved handle is never used (section 5.2). Memory: the single player's array 14 KB more (512 slots of a 24-byte list and an int).
- **The code no game reaches removed** (decisions 16 and 29), about 6,300 lines: every function of section 3.8 in the three copies; their interfaces' entries and the engines' wrappers (the multiplayer's renderer's `G2API_DoesBoneExist`, `G2API_FreeSaveBuffer`, `G2API_GetSurfaceOnOff`, `G2API_SaveGhoul2Models`, `G2API_LoadGhoul2Models`, `G2API_LoadSaveCodeDestructGhoul2Info`: `REF_API_VERSION` 18; its game's and cgame's `G2API_DoesBoneExist`: `GAME_API_VERSION` 11, `CGAME_API_VERSION` 17; the single player's renderer's `G2API_DetachEnt` and its timers' `G2Time_ResetTimers` and `G2Time_ReportTimers`: `REF_API_VERSION` 23; Jedi Academy's and Jedi Outcast's games' `G2API_DetachEnt`: `GAME_API_VERSION` 16); the members `lastTime` (4 bytes a bone override), `position` (48 bytes a bolt), `BONE_NEED_TRANSFORM` and `mdxaBone_v`; `G2_RemoveRedundantBolts`' block for the generated surfaces (the multiplayer's engine never calls `G2API_AddBoltSurfNum`, the only call that makes such a bolt); the `#if 0` and `Q3_BIG_ENDIAN` blocks of the seven files and of the shared skeleton's header; the leak tracker (`_FULL_G2_LEAK_CHECKING`, in the multiplayer's engine too); the timers (`G2_PERFORMANCE_ANALYSIS`, compiled in the single player's Windows builds: a timer around each Ghoul2 surface drawn and the report of `com_G2Report`, a setting removed, its default printing nothing).

### 5.2 The checks

The reference: part 1's commit in a worktree, patched with the part's changes of a result (`BONE_NEED_TRANSFORM` never set, decision 16; `BONE_ANIM_NO_LERP` out of `BONE_ANIM_TOTAL`, decision 28; the limits, decision 4; the fuzzers without the two calls removed, `G2API_DoesBoneExist` and `G2API_DetachEnt`, the single player's fuzzer clearing its bolt as the game would); part 1 against the patched reference gives the effect of each change (each patch built alone), the patched reference against part 2 shows the rest the same:

| check | part 1 against the patched reference | the patched reference against part 2 |
|---|---|---|
| the scenarios (424 lines) | 345 lines, `BONE_NEED_TRANSFORM` alone (the limits none); the golden SAME | SAME; the golden SAME |
| the single player's sessions | the same | the same, section 4.2's four digests |
| the multiplayer demo | 14589090317b4d50 to e01578f4cbd7ead0, `BONE_NEED_TRANSFORM` alone (673,402 calls) | SAME |
| the calls' fuzzers (14,691, 9,760 and 8,703 inputs) | 5,735, 401 and 549 inputs: the calls removed 2,168, 327 and 549; `BONE_NEED_TRANSFORM` 264 more in the multiplayer's; the limits and `BONE_ANIM_NO_LERP` 3,303, 74 and 0 more | SAME |

`BONE_NEED_TRANSFORM`'s effect: `G2API_GetBoneAnim` gave its bit back with a bone's flags (the multiplayer's saber reads them at every tick, `w_saber.cpp:7800`), and an animated bone's entry, once its animation has ended, is now freed by the next stop or removal, as in the single player, where the flag left kept it; the games' statistics the same (the golden SAME). The limits' effect: the fuzzers' inputs giving a multiplayer's instance a sixth to an eighth model, and the single player's whose animation flags hold `0x1000`.

A single player's saved game of part 0's build (the handles on 9 bits, the records' saved games of before) loaded by part 2's and by the patched reference ([../tools/ghoul2/sp_save_load.sh](../tools/ghoul2/sp_save_load.sh)): Jedi Academy's `t2_rancor`, saved once the NPCs are spawned, 499 entities, and Jedi Outcast's `yavin_swamp`, its autosave (the level's opening camera refuses a save), 292 entities, the same entities in both loads, the same Ghoul2 calls over the 3 seconds after (47,196 and 46,030), no error. A load is not replayed bit for bit (two loads of one build give other digests: the game resumes at the real time), so its digest is not compared.

| check | result |
|---|---|
| the calls' fuzzers, 2 minutes each | no error (48,916, 68,735 and 87,300 runs) |
| the release and debug builds (clang) | 0 warnings |
| ctest (release) | 23 of 23 passed |
| clang-tidy, the Ghoul2 and collision libraries | 0 warnings |
| clang-format | every file changed |

The server's tick against the code before the step (`tick_windows.sh`, 13 December 2026, clang, 16 bots, the same games played): `mp/ffa3` 117.9 to 117.7 µs, `mp/ctf5` 125.0 to 124.9, `mp/ffa2` 112.4 to 113.3, the same within the measure's noise.

The references re-recorded with part 2's code: `scenarios_ghoul2.txt` (345 lines) and the demo's e01578f4cbd7ead0; the single player's sessions the same. The tools: `digest_fuzz.sh` gives both builds this tree's models (`GHOUL2_FUZZ_MODELS`: a worktree's build found none of its own, every input then different), `sp_save_load.sh` new.

## 6. Part 3: the surfaces, the bolts, the traces' walk and the gore written once (13 December 2026)

### 6.1 What changed

- **Written once** (`src/shared/ghoul2/engine`): `G2_surfaces.cpp` (a model's surfaces and their overrides, a skin's surfaces, the root surface and its pruning, with the bone list it needs, until now the multiplayer's `tr_ghoul2.cpp`'s, and the bone overrides' removal, its `G2_bones.cpp`'s), `G2_bolts.cpp`, `G2_misc.cpp` (the models' listings, the traces' walk through a model's surfaces, the gore marks), `G2_gore.h` and `.cpp` (the gore marks' records), declared by `G2_model.h`, which each tree's Ghoul2 header includes. Each renderer, the dedicated server and the calls' fuzzers compile them with the renderer's folder on their include path, for its `tr_local.h` (the models', skins' and shaders' types, which differ between the multiplayer's client, its dedicated server and the single player). Each tree's own part, a function of the same name in each: `G2_Remove_Bone_Index` (`G2_bones.cpp`), `G2_RemoveInstanceModel`, `G2_GoreMarkTime`, `G2_GoreMarksAllModels` (`G2_API.cpp`). The single player's saved instances in its own `G2_save.cpp`. The nine copies and the multiplayer's `G2_gore.cpp` removed: about 4,900 lines fewer in all, with the code of decision 31; `split.py` names a file written once.
- **The gore** (decisions 14, 34): `SSkinGoreData` one definition (`src/shared/qcommon/q_ghoul2gore.h`) with the single player's fields; the multiplayer's cgame's marks oriented by their angle (`useTheta`) and made between the depths ±1000 along the shot, every triangle under the mark as before (the shot's direction a unit vector, a model well within 1,000 units); its fields no code read removed (`baseModelOnly`, `shrinkOutTime`, `alphaModulate`, `tint`, `impactStrength`): `CGAME_API_VERSION` 18. `_G2_GORE` removed: Jedi Outcast compiles the gore and asks for none, its saved games without a model's gore set tag as before (the archiver's `JK2_MODE`). The marks' memory in the engine's zone with the Ghoul2 tag in the three games (the multiplayer's `TAG_GHOUL2_GORE` removed). A mark's time given by its caller (`G2_GoreMarkTime`): the multiplayer's renderer's clock until part 5 removes it (decision 3), the single player's `gore.currentTime`. The multiplayer's `G2API_AddSkinGore` refuses an instance without a first model and turns a mark's direction along a swing into the model's space, and its `G2API_CopyGhoul2Instance` counts a gore set only when its tag still names one (decision 5, the single player's checks). The multiplayer's cgame gives a mark the body's scale (decision 37: it copied the scale the wrong way, the mark made on the body at scale 1, the entity's scale zeroed until its next drawing).
- **The root surface** (decision 6): the multiplayer's pruning in the three games, fixed. The surfaces it kept were those drawn: an override turning off a surface under the root was removed with the surfaces outside the limb, so that the surface was drawn again on the limb, and a bone only such a surface refers to lost its override, a bolt on them its model. Now every surface of the root's subtree and every bone they refer to are kept, drawn or not (section 6.2).
- **The lists** (decisions 7, 35): a bolt or a surface override freed, the free entries at the list's end removed (the multiplayer's); a bolt's index checked against its list (decision 5, the single player's). The bones' list at part 4, the instances at part 5.
- **A surface's override** found by a search of the model's list in the three games (decision 32): no state between two calls (the single player's cache of 512 surfaces, reset before each walk, written past by a mesh of more).
- **The skins** (decisions 15, 33): an override for each `*off` surface the skin names that the model's file has on, none for the others (the multiplayer's override of no flags cleared only `G2SURFACEFLAG_NODESCENDANTS`, which Carcass never writes); a surface the skin names that the model lacks skipped before its flags are read (decision 5, the multiplayer's check); Jedi Outcast's skins applied as Jedi Academy's: none of its 105 `.skin` files names an `*off` surface.
- **The code no game reaches** (decision 31): the generated surfaces and the bolts on a surface's number (`G2API_AddSurface`, `G2API_RemoveSurface`, `G2API_AddBoltSurfNum`, `G2_AddSurface`, `G2_Add_Bolt_Surf_Num`, `G2_Find_Bolt_Surface_Num`, the surface 10000, the generated surfaces' branch of a bolt's matrix, the single players' `G_SetBoltSurfaceRemoval` and `removeBoltSurface`, whose think stays as `thinkF_removeBoltSurface_reserved`): `REF_API_VERSION` 19 in the multiplayer, 24 in the single player, `GAME_API_VERSION` 17 in Jedi Academy and Jedi Outcast; `surfaceInfo_t`'s `gen*` (16 bytes an override) and `boltInfo_t`'s `surfaceType` removed, the single player's saved games keeping their bytes (zeros written, read and dropped); `G2SURFACEFLAG_GENERATED`; the traces' custom shader and skin, looked up and never read, with the multiplayer's exception of the custom shader -20 (nothing sets it); Jedi Outcast's commented-out entrance wounds, which called them. `G2API_RemoveBolt` and `G2API_GetParentSurface`, which no game calls (decision 36).
- **Form**: a trace's farthest contact asked by `G2_COLLIDE` in the three games (the single player's rule; no multiplayer game asks it, its fuzzer the same); `r_verbose` read as an integer by the models' listings; the transform space's error printed without a file's name (the two trees name it differently).

### 6.2 The checks

**The root surface's lost override, reproduced** (decision 6) with the multiplayer's calls' fuzzer: an input making Kyle's model, turning `r_hand` off, setting the root at `r_arm` and reading `r_hand`'s state (`G2API_GetSurfaceRenderStatus`): before, 2 (`G2SURFACEFLAG_OFF`) without the root and 0 (drawn) once the root is set; now 2 both times, and 0 when it was never turned off. In the games: 140 of Jedi Academy's 305 skins turn surfaces off, many under a limb (`jedi_hf`'s `torso_a1` turns the second left hand, `l_handb`, off), which a limb cut off from such a model drew again (read); the multiplayer demo's digest the same.

**The gore mark on a scaled body, reproduced** (decision 37) in a listen server's session on `mp/duel1`: Desann (scale 1.35) frozen, a rocket fired at him; the scale the renderer's `G2API_AddSkinGore` received (a print added for the run): 0 0 0 before (the mark made on the body at scale 1, 26 % smaller than drawn), 1.35 1.35 1.35 now. The screenshots alone do not show it clearly (Desann's pain animation differs from one run to the next); the multiplayer demo's digest the same (none of its scaled bodies marked).

The reference: part 2's commit in a worktree, patched in stages with the part's changes of a result, each stage's effect on the calls' fuzzers against the stage before (the corpora of 14,801, 9,942 and 8,907 inputs):

| stage | change | multiplayer | single player | Jedi Outcast |
|---|---|---|---|---|
| 1 | the fuzzers without the calls decision 31 removes (their input read as before) | the same | 860 inputs | 623 |
| 2 | the farthest contact for `G2_COLLIDE` in the multiplayer | the same | the same | the same |
| 3 | the multiplayer's skins as the single player's (decision 33) | the same | the same | the same |
| 4 | Jedi Outcast's skins applied (decision 15) | the same | the same | the same |
| 5 | the multiplayer's gore angle in floats | the same | the same | the same |
| 6 | the single player's lists trimmed (decision 7) | the same | 18 | 17 |
| 7 | the root's surfaces and bones drawn or not, the multiplayer (decision 6's fix) | the same (no input of the corpus; the reproduction above) | the same | the same |
| 8 | the single player's root pruned as the multiplayer's, fixed (decision 6) | the same | 76 | 4 |
| 9 | Jedi Outcast compiles the gore, its marks made as Jedi Academy's (decision 14) | the same | the same | 9 (its fuzzer's gore calls, no longer empty) |
| 10 | the single player's fuzzer without `G2API_RemoveBolt` and `G2API_GetParentSurface` (decision 36) | the same | 528 of 10,162 | 478 of 9,192 |

| check | result |
|---|---|
| the scenarios (424 lines) | the same as part 2's (`scenarios_ghoul2.txt`); the golden SAME |
| the single player's sessions | the same as part 2's (section 4.2's four digests) |
| the multiplayer demo | the same as part 2's, e01578f4cbd7ead0 (673,402 calls) |
| the calls' fuzzers against the patched reference | SAME, the three (14,923, 10,162 and 9,192 inputs) |
| a single player's saved game of part 0's build loaded by part 3's and by part 2's | the same: Jedi Academy's `t2_rancor` 47,196 calls, 499 entities, the same list; Jedi Outcast's `yavin_swamp` 46,030 calls, 292 entities; no error (`sp_save_load.sh`) |
| the calls' fuzzers, 2 minutes each | no error (50,011, 68,223 and 75,721 runs, after decision 36) |
| the release and debug builds (clang) | 0 warnings |
| ctest (release) | 23 of 23 passed |
| clang-tidy, the Ghoul2 and collision libraries | 0 warnings |
| clang-format | every file changed |

The server's tick against the code before the step (`tick_windows.sh`, 13 December 2026, clang, 16 bots, the same games played): `mp/ffa3` 118.8 to 119.2 µs, `mp/ctf5` 125.1 to 125.1, `mp/ffa2` 113.1 to 112.7, the same within the measure's noise.

A surface's override found by a search (decision 32), the single player's drawing measured with samply over the session `ja_t2_rancor` (sp_sessions.sh's script, two runs of each build alternated, the reference part 2's code with its cache of 512 surfaces): the walk of the Ghoul2 surfaces drawn (`RenderSurfaces`, where the search is inlined) 7 and 10 samples of about 10,200 under `Com_Frame` with the cache, 7 and 12 with the search, 0.07 to 0.12 % of the frame; a run of one build moves it more than the change: no cost measured.

The tools: `digest_fuzz.sh` tells a run that stopped before its corpus' end (a crash, a sanitizer's report) in place of comparing the inputs before it, which it took for the same; a reference of Jedi Outcast's gore half patched (its `#ifndef JK2_MODE` blocks left) stopped there, the step's code not. libFuzzer runs some inputs a second time according to the coverage it finds, which a change of the code changes: a later input's results then differ, its state left by another sequence of inputs (each input alone the same in both builds).

## 7. Part 4: the bones, the ragdoll and the inverse kinematics written once (13 December 2026)

### 7.1 What changed

- **Written once** (`src/shared/ghoul2/engine/G2_bones.cpp`, declared by `G2_model.h`): a model's bone overrides (their animations, their angles, their pauses), the ragdoll and the inverse kinematics; the ragdoll's parameters one definition (`G2_ragdoll.h`), the inverse kinematics' too (`src/shared/qcommon/q_ghoul2ik.h`, with the multiplayer's `forceAnimOnBone`). Each game's tuning of the ragdoll in its tree's Ghoul2 header (decision 10): the passes a body spends in a wall before its joints move freely (`G2_RAG_SOLID_PASSES`, 32 or 16), its iterations doubled when it falls more than 100 units in the multiplayer (`G2_RAG_FALL_DOUBLES_ITERATIONS`), a bone in a near vertical wall pushing the body off it in the single player (`G2_RAG_PUSHED_OFF_WALLS`, its trace made only there). Each tree's own part: the ragdoll's traces (`Rag_Trace`, decision 39). The three copies (11,288 lines) removed: about 8,900 lines fewer in all.
- **A bone found by the instance's skeleton**: the multiplayer registered the model by its file name at each call to find its animation (`G2_IsPaused`, the stops, `G2_Set_Bone_Angles_Matrix`, `G2_Get_Bone_Index`), the instance's animation (`aHeader`) now in the three games, the same file.
- **The lists** (decision 35): a bone override freed, the free entries at the list's end removed, in the three games; a read of a bone's animation adds no entry (the multiplayer's `G2_Get_Bone_Anim` added one). The single player's game keeps bones' indexes (`hipsBone`, `craniumBone`): a freed entry, kept or trimmed, refuses every call by its index, and a bone added takes the same index either way.
- **The checks** (decision 5): an index below 0 refused by the four multiplayer functions of section 3.6 and by `G2_Stop_Bone_Angles_Index`, which neither copy checked; the outputs a caller leaves null (the single player's); a blend from an animation ended at or below frame 0 never from frame -1 (the multiplayer's).
- **The blends** (decision 9): `keepsBlend` in the three games; `r_ghoul2blendmultiplier` removed, its default kept (no scale).
- **The frames** (decision 8): counted first (section 7.2), no call of a game out of its animation's file; then bounded by the file for every caller, in `G2_Set_Bone_Anim_Index` and the ragdoll's and the inverse kinematics' sets: a start out of it 0, an end past it the file's end (its last frame then the last shown), an end below the lowest 1, a frame to start at out of it 0 (`ghoul2::BoundFramesToFile`, `src/shared/ghoul2/skeleton.h`, a test in `test/ghoul2`); the APIs' bounds removed, with the single player's writes into its `const` parameters. A bone's animation set by its name goes through the index's set in the three games (the single player's had a copy of it for a bone added).
- **The guards** (decision 10): a call setting the animation or the angles of a bone the ragdoll or the inverse kinematics own refused (true returned) in the three games, the multiplayer's; the inverse kinematics on a bone already in the ragdoll refused, and the bone's animation left when its frames are the same (a smooth start into the inverse kinematics), the multiplayer's. The single player's angles by an index with the model's matrices (`BONE_ANGLES_PREMULT`, `BONE_ANGLES_POSTMULT`) in the three games, which the multiplayer refused for want of the model.
- **A pause and the returns** (decisions 42, 43).
- **The ragdoll's calls to the game** (decisions 21, 39, 40): a bone snapping past its limit, or back within it, tells the game through the update parameters (`CRagDollUpdateParams::BoneSnap`): Jedi Academy's game plays a body's fall sound (`bodyfall_human`, in its sounds' class for a body), the multiplayer's engine tells its cgame (`RagBoneSnap`), which plays it as before; the multiplayer's traces through the cgame by `CGVM_RagTrace`, `ri.CGVM_RagCallback`, `ri.GetSharedMemory`, the callbacks' types and their shared buffer removed (`REF_API_VERSION` 20, `CGAME_API_VERSION` 19); the first settling's parameters the base class, whose functions do nothing (the single player's shell removed). Jedi Outcast has no ragdoll.
- **The code no game reaches** (decisions 40, 41, 16): the debug drawings and the functions of decision 40; the ragdoll's `_OLD_STYLE_SETTLE` versions, the dead `#if 1` / `#else` variants, the debug blocks (`DEBUG_G2_TIMING`, `DEBUG_G2_BONES`, `DEBUG_PCJ`, `_DEBUG_BONE_NAMES`), the traces' debug counters, the unused `G2_Stop_Bone_Index`; Jedi Academy's game's inverse kinematics and the games' imports of decision 41 (`REF_API_VERSION` 25 in the single player, `GAME_API_VERSION` 18 in Jedi Academy and Jedi Outcast; Jedi Outcast's engine, built from the same sources with `JK2_MODE`, fills its imports without the ragdoll's two).

### 7.2 The checks

**The calls counted first**, on part 3's code (a print at each call of a game giving frames out of its file: the APIs' sets by a name and by an index, the ragdoll's, the inverse kinematics'; and at each ragdoll's start, inverse kinematics' call and bone's snap):

| run | frames out of the file | ragdolls started | bones snapping | inverse kinematics' calls |
|---|---|---|---|---|
| the scenarios (424 lines) | 0 | 0 | 0 | 0 (the scenario `weapon_2_debugmelee`'s grabs throw no one) |
| the single player's four sessions | 0 | 0 (no NPC dies) | 0 | 0 |
| the multiplayer demo (`broadsword 1`) | 0 | 1 | 0 | 0 |
| the multiplayer demo with `broadsword 2` (a body in the ragdoll at its death) | 0 | 5 | 23 | 0 |
| the single player's `ja_ragdoll` (new: `sp_sessions.sh`, the NPCs killed at once with `broadsword 2`, the same digest on two runs) | 0 | 3 | 10 | 0 |

The single player's inverse kinematics can be reached by no session (decision 41); decision 10's guards are checked on the sessions' ragdolls and the fuzzers.

The reference: part 3's commit in a worktree, patched in stages with the part's changes of a result, each stage's effect on the calls' fuzzers against the stage before (the inputs whose digest differs; the corpora of 15,032, 10,330 and 9,450 inputs):

| stage | change | multiplayer | single player | Jedi Outcast |
|---|---|---|---|---|
| 1 | the single players' fuzzer without the inverse kinematics' calls (decision 41, their input read as before) | the same | 1,990 inputs | 1,672 |
| 2 | the lists (decision 35) | 199 | 5 | the same |
| 3 | the checks (decision 5) | the same | the same | the same |
| 4 | `keepsBlend` in the multiplayer (decision 9) | the same | the same | the same |
| 5 | the frames bounded by the file, the single player's set by a name through the index's (decision 8) | 83 | 67 | 1 |
| 6 | an ended animation unpaused, the stops' and the removal's returns (decisions 42, 43) | 57 | 76 | the same |
| 7 | the single player's guards, the multiplayer's angles by an index with the model's matrices (decision 10) | the same | the same | 1 |
| 8 | a bone's snap told to Jedi Academy's game (decision 21) | the same | the same | the same |

| check | result |
|---|---|
| the scenarios (424 lines) | the same as part 3's (`scenarios_ghoul2.txt`) and as the patched reference's; the golden SAME |
| the single player's four sessions | the same as part 3's (section 4.2's digests) |
| `ja_ragdoll` | 74ec286687fdf1fd (157,494 calls), the patched reference's; part 3's 1821713ff4594736 (157,409 calls) up to stage 7: the fall sound's random draw in the game (decision 21) |
| the multiplayer demo | e01578f4cbd7ead0 (673,402 calls), part 3's; with `broadsword 2` dd666c7bd2a4511a (723,384 calls), part 3's |
| the snaps told (a print added for the run) | the multiplayer's cgame 23 (the 23 of part 3's renderer), Jedi Academy's game 10 |
| the calls' fuzzers against the patched reference | SAME, the three (one input run a second time by libFuzzer in one run only, the single player's and Jedi Outcast's: the same digest) |
| a single player's saved game of part 0's build loaded by part 4's and by the patched reference | the same entities: Jedi Academy's `t2_rancor` 499, Jedi Outcast's `yavin_swamp` 292; no error (`sp_save_load.sh`) |
| the calls' fuzzers, 2 minutes each | no error (61,168, 81,804 and 92,821 runs) |
| the release and debug builds (clang) | 0 warnings |
| ctest (release) | 23 of 23 passed |
| clang-tidy, the Ghoul2 and collision libraries | 0 warnings |
| clang-format | every file changed |

The server's tick against the code before the step (`tick_windows.sh`, 13 December 2026, clang, 16 bots, the same games played, the least of three runs, another program running on the machine): `mp/ffa3` 118.8 to 119.8 µs, `mp/ctf5` 126.4 to 126.6, `mp/ffa2` 112.7 to 113.6, the same within the measure's noise (a run of one build moved by up to 4 % either way).

`keepsBlend` changed nothing the scenarios, the demo and the fuzzers reach in the multiplayer. The tools: `sp_sessions.sh`'s session `ja_ragdoll`, run when named.

## 8. Part 5: the calls written once (13 December 2026)

### 8.1 What changed

- **Written once** (`src/shared/ghoul2/engine/G2_API.cpp`, declared by `G2_API.h`, which `G2_model.h` includes): the calls the engines make for their games and the instances' array (`Ghoul2InfoArray`, decision 30), each renderer, the dedicated server and the calls' fuzzers compiling them with their own `tr_local.h`. Each tree's own part in its `tr_ghoul2.cpp`: a model's registration (`G2_RegisterModel`: the multiplayer's listen server's for its game, `G2_ShouldRegisterServer`), the instances' memory over a renderer's restart (`G2_PersistentMalloc`, `G2_PersistentFree`: `Z_Malloc` or `R_Malloc`, the engine's), `Rag_Trace`, `G2_GoreMarksAllModels`; `G2_RemoveInstanceModel` and `G2_GoreMarkTime` removed (the removal the shared call, a mark's time its caller's `currentTime`). The single player's saved instances' calls in its `G2_save.cpp`. The three copies (5,858 lines) removed: about 4,600 lines fewer in all.
- **A model in a call** (decision 2): every call naming a model takes the instance and the model's index, checked there (`G2_ModelOf`: a game's call may give any int). The single players' imports changed and their games' 596 calls rewritten (268 in Jedi Academy, 328 in Jedi Outcast, by a script, their commented-out calls with them), with the engine's wrappers (`sv_game.cpp`), the single player's menus (`UI_G2SetAnim`, `g2_SetSkin`, `g2_AddBolt`) and `G_RagWantsHumanoidsOnly`. The multiplayer's renderer takes the instance (`CGhoul2Info_v&`) where it took the game's pointer to it (`CGhoul2Info_v**`): its engine allocates and frees its games' instances (`src/codemp/qcommon/g2_game_instances.h`: an instance allocated for its first model, none for a name the renderer refuses, freed with its last model or at a clean, a null pointer refused), the renderer's array reached by `TheGhoul2InfoArray` (the engine's `TheGameGhoul2InfoArray`), `G2API_DuplicateGhoul2Instance` an allocation and a copy. The calls only one game makes stay in the shared code, each renderer's interface holding the calls its games make.
- **The time** (decisions 3, 51): the multiplayer's renderer's two clocks removed (`G2API_SetTime`, `G2API_GetTime`, the client's unless more than 200 ms ahead of the server's, set by the client's frame, the server's tick and the UI's frame at its real time); each call takes its caller's time: the cgame's `cg.time` (`G2API_SetRagDoll`'s new argument), the UI's, the server's `sv.time`, the effects' bolts their frame's (`mTime`), the drawing `tr.refdef.time`, a gore mark its `currentTime`. The single player's calls took their time already; its `r_ghoul2timebase` was read nowhere.
- **The bolts** (decisions 11, 50): `G2API_GetBoltMatrix` given the axes by each call (`g2BoltAxes_t`: `MODEL`, or `TURNED_90_Z` for the multiplayer's games' calls, its X the model's -Y), the multiplayer's engine choosing them (its games' `G2API_GetBoltMatrix` and `_NoReconstruct` turned, `_NoRecNoRot` the model's), the single player's the model's; the global flags `gG2_GBMUseSPMethod` and `gG2_GBMNoReconstruct` removed, with the flag a failed call left set for the next. `G2API_GetGLAName` the mesh's animation name in the three games.
- **The lists** (decisions 7, 35, 47): a removed model's entry reset whole (the multiplayer kept its file's name and handle), the free entries at the list's end removed and the list freed once it holds no model, in the three games (the single player kept every entry and the instance); `G2API_HaveWeGhoul2Models` true only while a model is held (the single player's was true while the handle was allocated). The single players' callers read again (Jedi Academy's 3, Jedi Outcast's 6): without a model they skip their Ghoul2 calls, which the renderer refuses on an instance without a model as before. A model that does not load tested before an entry is added (the multiplayer left a free entry at the list's end).
- **The checks** (decision 5): `G2API_SetNewOrigin` on a bolt of the model's list only (the multiplayer's `ERR_DROP` for a negative bolt, the single player's true when it set nothing), `G2API_AttachG2Model` with both models set up (the multiplayer's any model of each instance), `G2API_GetAnimFileNameIndex` on a mesh only, `G2API_GetBoneAnimIndex`'s defaults written only through the outputs given, the angles' matrices forgotten when the instances are kept over a renderer's restart, a bone's or a bolt's name given; a model whose animation is not one invalid (decision 48: the single player's `ERR_DROP`); the collisions in the trace's stable order (decision 49: the multiplayer's `qsort` with a comparison that never returned 0).
- **The code no game reaches** (decisions 45, 46): the 13 calls no game makes, Jedi Outcast's six imports of the ragdoll, the multiplayer's imports and entries no multiplayer module calls, the single player's cgame's listings' system calls, the single player's debug reporter, the multiplayer client's vertex heap (256 KB, only given to `G2API_CollisionDetect`, which never read it); `REF_API_VERSION` 21 (multiplayer) and 26 (single player), `CGAME_API_VERSION` 20, `UI_API_VERSION` 14, `GAME_API_VERSION` 12 (multiplayer) and 19 (Jedi Academy, Jedi Outcast).
- **Form**: `G2API_AnimateG2ModelsRag` the single player's `G2API_AnimateG2Models`; `G2API_CopyGhoul2Instance` returning nothing (the multiplayer's -1); the multiplayer's frames bounded in debug builds only (`G2API_GetBoneAnim`, `G2API_GetAnimRange`) removed; a gore mark's trace's radius (1 in the single player, 0 in the multiplayer, read by no mark); a bolt's matrix's scale an input (`const`) in the three games, so that the digest no longer folds the multiplayer's first value; `G2API_CollisionDetect` without the vertex heap neither copy read.

### 8.2 The checks

**The times the multiplayer's calls received, measured first** (decision 3), on part 4's code: a print at each reading of the renderer's clocks, against the time its caller gives; a listen server on `mp/ffa3` with 8 saber bots (`prediction_session.sh`, 25 ms each way, `broadsword 2`), 40 seconds of play (the counts printed every 500 calls):

| reading | calls | another time than its caller's |
|---|---|---|
| the drawing (`R_AddGhoulSurfaces`, against `tr.refdef.time`) | about 37,500 | 48, the first frames after the map loads, posed 365 to 366 ms behind (the client more than 200 ms ahead of the server: the server's clock) |
| the gore marks drawn (`RenderSurfaces`) | about 33,000 | none |
| the cgame's ragdoll's start (`G2API_SetRagDoll`, against `cl.serverTime`) | about 10,500 | none |
| the cgame's ragdoll's updates (`G2API_AnimateG2Models`, against the cgame's time) | about 10,500 | none; the cgame's `cg.time` always `cl.serverTime` |
| a gore mark made (`G2_GoreMarkTime`) | 10 to 99 | none |
| the effects bolted to a model, the UI's calls | none in the session | |

**The single players' indexes, counted first** (decision 2): a print at each index out of an instance (`CGhoul2Info_v::operator[]`, part 4's code): none in the five sessions (`ja_t2_rancor`, `ja_kor1`, `jo_artus_detention`, `jo_yavin_swamp`, `ja_ragdoll`).

The reference: part 4's commit in a worktree, patched in stages with the part's changes of a result, each stage's effect on the calls' fuzzers against the stage before (the inputs whose digest differs, libFuzzer's second runs aside; the corpora of 15,196, 10,630 and 9,857 inputs):

| stage | change | multiplayer | single player | Jedi Outcast |
|---|---|---|---|---|
| 1 | the fuzzers as the part's interface has them: the calls no game makes out (their inputs read as before), the bolts' flags set out of the digest, a copy's return no longer folded, a model's name the renderer refuses no call, the single player's attachment onto the model its index names (decisions 2, 45) | 4,561 inputs | 3,732 | 2,121 |
| 2 | the digest alone: the clocks' and the bolts' flags' calls out of the multiplayer's interface, its engine's cleans of no instance, copies onto an instance and refused names no renderer's calls, a bolt's scale an input (decisions 2, 3, 11) | 435 | the same | the same |
| 3 | the lists: a removed model's entry reset, the list trimmed and freed with its last model, `G2API_HaveWeGhoul2Models`, a model tested before an entry is added (decisions 7, 47) | 246 | 463 | 365 |
| 4 | the checks: `G2API_SetNewOrigin`'s bolt, `G2API_AttachG2Model`'s two models (decision 5) | 745 | 375 | 703 |
| 5 | a mesh whose animation is not one (decision 48) | the same | the same | the same |
| 6 | the collisions in the trace's order (decision 49) | the same | the same | the same |
| 7 | the mesh's animation name (decision 50) | the same | the same | the same |
| 8 | each call's time (decision 51) | the same | the same | the same |
| 9 | each call's bolts' axes: the flag a failed call left set no more (decision 11) | 181 | the same | the same |

| check | result |
|---|---|
| the scenarios (424 lines) | the same as the patched reference's at stages 2 and 9; the golden SAME; against part 4's `scenarios_ghoul2.txt`, every line's count lower and its hash other, stage 2's (the digest alone): re-recorded |
| the single player's five sessions | the same as part 4's (section 4.2's four digests, section 7.2's `ja_ragdoll`) |
| the multiplayer demo | bd34cf76efcbe988 (647,341 calls), with `broadsword 2` f21cb299273e82f8 (689,568), the patched reference's at stages 2 and 9 (part 4's e01578f4cbd7ead0 and dd666c7bd2a4511a counted the clocks' calls) |
| the calls' fuzzers against the patched reference | SAME, the three (one input run a second time by libFuzzer in one run only) |
| a single player's saved game of part 0's build loaded by part 5's and by the patched reference | the same: Jedi Academy's `t2_rancor` 47,196 calls, 499 entities, the same list; Jedi Outcast's `yavin_swamp` 46,030 calls, 292 entities; no error (`sp_save_load.sh`) |
| the calls' fuzzers, 2 minutes each | no error (61,322, 75,598 and 200,330 runs) |
| the release and debug builds (clang) | 0 warnings |
| ctest (release) | 23 of 23 passed |
| clang-tidy, the Ghoul2 and collision libraries | 0 warnings |
| clang-format | every file changed |

The server's tick against the code before the step (`tick_windows.sh`, 13 December 2026, clang, 16 bots, the same games played, the least of three runs, the machine quiet): `mp/ffa3` 118.3 to 118.1 µs, `mp/ctf5` 125.2 to 125.2, `mp/ffa2` 112.9 to 112.8, the same within the measure's noise.

The references re-recorded with part 5's code: `scenarios_ghoul2.txt` and the demo's two digests above; the single player's sessions the same.

## 9. Part 6: the models' code written once (13 December 2026)

### 9.1 What changed

- **Written once** (decision 53): the skeleton's construction and its readings (`G2_ConstructGhoulSkeleton`, `G2_GetBoltMatrixLow`, `G2_Sort_Models`, `RootMatrix`, `G2_BoneSmoothing`, the bones' matrices the ragdoll reads) in `src/shared/ghoul2/engine/G2_skeleton.cpp`; the Ghoul2 files' loaders (`R_LoadMDXM`, `R_LoadMDXA`) in `src/shared/ghoul2/engine/G2_load.cpp`; the models of every type (their registration, their files' cache, the MD3 meshes, their tags and bounds, the listings) in `src/shared/rd-common/tr_model.cpp`, declared by `tr_model.h`, which each renderer's `tr_local.h` includes. Each tree's own part: its `tr_model.cpp` (a level's start and end; the multiplayer's pure servers' check of the cache, `R_ModelPakChecksum`, `R_ModelFileStillPure`, its hunk cleared, `RE_HunkClearCrap`; the single player's screen's dissolve and reloads on demand; the registration's start) and its `tr_ghoul2.cpp` (the drawing, step 25's; `G2_RegisterLevelAnimations`, Jedi Academy's levels' own humanoid animation, empty in the multiplayer); the multiplayer renderers' memory under the single player's names (`R_Malloc`, `R_Free`, `R_MemSize`, `R_MorphMallocTag`, `R_Hunk_Alloc`, `codemp/rd-common/tr_common.h`); the humanoid skeleton of a tree's games (`G2_GAME_HUMANOID_BONES`: 53, Jedi Outcast's 72, whose own meshes keep their surfaces' names as written). About 4,200 lines fewer.
- **One registration of a model** (decisions 54, 59, `modelRegistration_t`): the client's looks the surfaces' shaders up and loads every type of model, the server's game's (the multiplayer's listen server's and dedicated server's) Ghoul2's files only, without shaders; the server's registration names a mesh's surfaces as the client's does, lowercased and without their `_off` (its copy kept them as the file wrote them, so that the multiplayer's server could not turn on an NPC's stump's cap by its name, `G_Dismember`, `g_combat.cpp:3122`, and on a listen server whichever loaded a mesh first named its surfaces for the other through the shared cache: read). The copies removed with the renderer's entry no engine called (`RegisterServerModel`, `REF_API_VERSION` 22 in the multiplayer).
- **The skeleton outside the drawing exact in the three games** (decision 12): the smoothing (`r_Ghoul2AnimSmooth`) set by the drawing only (`HackadelicOnClient`, the multiplayer's rule); the single player smoothed every skeleton constructed for a bolt, whose matrix then gave the bones last drawn smoothed, for a model not drawn since its last drawing. The drawing's smoothing unchanged; each game's setting kept (0.3, 0.25).
- **A level counted by the multiplayer's client** (decision 13): at its own map's load, before its renderer, its UI and its cgame register the level's media (`CL_DownloadsComplete`; counted at the cgame's start, the UI's fonts and menus, registered before it, were freed at the level's end, drawn white: seen in game), once on a listen server (the same map's name); a client of a remote server, which never counted one, frees at a level's end the images and the models' files of the levels before, and checks its cache against a pure server's pk3s. The lightmaps deleted at every level's start in the single player too (each level's are named by its map and made again with it).
- **The MD3 files checked** (decision 17): `ghoul2::CheckMd3File` (`src/shared/ghoul2/file.h`) from the files' check (`G2_CheckFile`); a model missing a level of detail under one it loaded refused with why; the loader's `ERR_DROP`s removed; `ghoul2_fuzz_load` reads the MD3 files too, `test/ghoul2`'s `TestTheMd3FilesAreChecked` checks each refusal, `modernjk_test_ghoul2 --check` takes MD3 files.
- **The checks** (decisions 5, 55, 56, 57): a model that did not load gives 0 when asked again (the multiplayer gave its bad model's handle: a second mesh naming the same missing animation read a null animation, the client crashed); the models' hash defined for the bytes from 0x80 (the multiplayer's); an instance's models listed in `G2_MAX_INSTANCE_MODELS` entries, the single player's saved game naming more refused (`throw_error`); an unknown `*` name gives 0 without a model; the registration's flag put back after an animation registered alone.
- **A mesh's shaders** (decision 58): every name looked up by the client and kept for the cache's next levels, `[nomaterial]` given the default shader at once, a missing shader index 0.
- **Form**: `G2_BoneSmoothing` without the `dedicated` cvar's lookup by name at every drawn skeleton (the setting read by the drawing only: a renderer that never draws registers none); `G2_FindSurface_BC` the shared `G2_FindSurface`; `G2EVALRENDER`, the debug `r_noPrecacheGLA`, the lazy registration of `r_noServerGhoul2` and the `!sh` test (`R_FindShader` never returns null) removed; a mesh of a wrong version printed (the single player's debug `ERR_DROP`); `R_LerpTag` says whether the tags were found in the three (the single player's interface unchanged); `R_Modellist_f` the single player's listing; the models' generation changed at every change of the cache; an unknown file's buffer freed before the model's refusal (it leaked); the dedicated server's drawing structures it never used (`CRenderSurface`, `AllocRS`) removed.

### 9.2 The checks

**The single player's bolts against the exact pose, measured first** (decision 12), on part 5's code: each bolt's matrix read outside the drawing compared with the matrix of the bones not smoothed, over the sessions (`smoothing_probe.py`):

| session | bolts read smoothed | another matrix than the exact pose's | distance on average | 10 units or more | at most |
|---|---|---|---|---|---|
| `ja_t2_rancor` | 19,000 | 11,476 | 1.70 units | 1,566 | 34.3 |
| `ja_kor1` | 19,000 | 9,414 | 0.30 | 73 | 15.8 |
| `ja_ragdoll` | 8,594 | 5,362 | 0.14 | 38 | 23.9 |
| `jo_artus_detention`, `jo_yavin_swamp` | 51,000 | 0 (Jedi Outcast's drawing does not smooth) | | | |

On `t2_rancor` and `kor1` every read of 10 units or more was of a model last drawn more than 200 ms before (out of the view); on `ja_ragdoll` of bodies falling, drawn the frame before.

**A model that did not load, asked again** (decision 5), on part 5's code: a listen server, the player taking two models whose meshes name the same missing animation (`missing_animation.sh`): the client crashed at the second (a segmentation fault); now both refused with their warning, the game going on.

**A client's caches over eight maps** (decision 13; `model_cache_levels.sh`, a client on a dedicated server, 6 bots, `mp/ffa1` to `ffa5`, `duel1`, then `ffa1` and `ffa2` again):

| | before | now |
|---|---|---|
| its images (`imagecacheinfo`) | 70.6 MB of texels growing to 197.1 MB, never freed | 47.7 to 75.4 MB, the map's own |
| its models' files, `r_modelpoolmegs` 20 | 14.2 MB growing to 16.3 MB | the same (under the pool: none to free) |
| its models' files, `r_modelpoolmegs` 10 | 16.3 MB, none freed | 15.6 to 16.3 MB |
| the cgame's load of a map seen before (`CL_InitCGame`) | 0.05 s | 0.26 to 0.31 s (its images read again) |
| the cgame's load of a map the first time | 0.11 to 0.42 s | 0.11 to 0.40 s |

**The game's files** (decision 17, `model_files.py`, `modernjk_test_ghoul2 --check`): Jedi Academy's 595 MD3 files (565 models) and Jedi Outcast's 276 (245) all accepted, as their 193 and 92 Ghoul2 files; no model missing a level of detail between two (the 9 `models/chunks/*_1.md3` and `_2.md3` are variants registered by their names, `cg_main.cpp:1196`), no surface at 1,000 vertices or 2,000 triangles; every mesh of both games has 0 as its surfaces' shader index, Jedi Academy's 175 surfaces and Jedi Outcast's 571 the shader `[nomaterial]`.

The reference: part 5's commit in a worktree, patched in stages with the part's changes of a result, each stage's effect on the calls' fuzzers against the stage before (the corpora of 15,387, 10,913 and 11,354 inputs; no input run a second time):

| stage | change | multiplayer | single player | Jedi Outcast |
|---|---|---|---|---|
| 1 | a model that did not load gives 0 again, an unknown `*` name no model (decisions 5, 56) | the same | the same | the same |
| 2 | the skeleton outside the drawing not smoothed (decision 12; the single player's fuzzer draws) | the same | 32 inputs, the same calls | the same |
| 3 | the multiplayer server's meshes' surfaces named as the client's (decision 59) | 2,333 inputs, the same calls | the same | the same |

| check | result |
|---|---|
| the calls' fuzzers against the patched reference | SAME, the three |
| the scenarios (424 lines) | the same as the patched reference's at stage 3, stage 2's the same as part 5's: 52 lines' hashes other (the weapons' free plays, the Reborn NPC's two scenarios), their counts the same (decision 59): re-recorded; the golden SAME |
| the single player's five sessions | the same as the patched reference's; Jedi Academy's three other, their counts the same (decision 12): `ja_t2_rancor` 2402352d9d9bf885 (302,162 calls), `ja_kor1` 26992bf38c0ce45d (267,354), `ja_ragdoll` 15c0fdc80a99baef (157,494); Jedi Outcast's the same (e994d52ce86da954, a834fde8f6b44036) |
| the multiplayer demo | the same as part 5's (bd34cf76efcbe988, 647,341 calls; with `broadsword 2` f21cb299273e82f8, 689,568) |
| a single player's saved game of part 0's build loaded by part 6's and by the patched reference | the same: Jedi Academy's `t2_rancor` 47,196 calls, 499 entities, the same list; Jedi Outcast's `yavin_swamp` 46,030 calls, 292 entities; no error |
| the calls' fuzzers and the files' fuzzer, 2 minutes each | no error (59,716, 66,953 and 163,134 runs; the files' fuzzer seeded with the games' 666 MD3 files under 100 KB, 714,253 runs, once a count of tags overflowing the check's product was refused first, found by its first run) |
| the release and debug builds (clang) | 0 warnings |
| ctest (release) | 23 of 23 passed |
| clang-tidy, the Ghoul2 and collision libraries, the files' fuzzer, `test/ghoul2` | no new finding |
| clang-format | every file changed |

The server's tick against the code before the step (`tick_windows.sh`, 13 December 2026, clang, 16 bots, the same games played, the least of three runs, the machine quiet, two rounds): `mp/ffa3` 117.8 to 118.5 and 118.8 µs, `mp/ctf5` 125.2 to 125.3 and 125.7 to 125.5, `mp/ffa2` 112.9 to 113.3 and 113.0 to 113.8; against part 5's code patched with stages 1 and 2 (the worktree), `mp/ffa3` 117.4 to 117.7 µs, `mp/ctf5` 125.1 to 124.8, `mp/ffa2` 112.5 to 112.9: the same within the measure's noise.

## 10. Part 7: the multiplayer client's calls' fuzzer (13 and 14 December 2026)

### 10.1 What changed

- **The client's target** (decisions 60, 61, 64, 65): `ghoul2_fuzz_calls_cl` (`src/codemp/CMakeLists.txt`, the two multiplayer targets from one list of the shared files), `fuzz_calls.cpp`'s client part (`#ifndef DEDICATED`): the engine's import table as the server's target gives it, plus the cgame's ragdoll's traces in a world without walls; the renderer's cvars at the client's defaults, `broadsword 1`; one default shader, no skin, no culling, no light; the surfaces an entity adds kept, then drawn by `RB_SurfaceGhoul` in their order. Five calls more (31 in all, the server's 26 read as before): the gore marks, the marks counted with the skinless models, an entity bolted, a model bolted by the UI, an instance drawn; a model's creation reads the module making it. Its corpus: the server's merged (2,387 inputs), 4,024 after two runs of two minutes.
- **The single player's target** (decision 62): an entity's surfaces kept, then drawn in their order, each body's before its marks.
- **The server's target** (decision 63): `G2API_CopyGhoul2Pose` where the call no game made was read.
- **`digest_fuzz.sh`**: the client's corpus with the three others; a fuzzer one build lacks told (`ABSENT`), not compared.
- **The defects found** (decisions 66, 67, 68): `G2_NeedsRecalc` sets the skeleton up again when the bone cache's list is not its model's; `CBoneCache::EvalUnsmooth` smooths a bone at this drawing when it is not yet; `G2_GetBoltMatrixLow` reads the bone not smoothed outside the drawing; Jedi Outcast's skeletons not smoothed (`G2_DRAWING_SMOOTHS`: true in the multiplayer's `g2_local.h` and Jedi Academy's `G2.h`, false in Jedi Outcast's).
- **The tool** [../tools/ghoul2/bolt_probe.py](../tools/ghoul2/bolt_probe.py): in a worktree's shared code at part 6's code, the bone reads through a moved model's list and, in the drawing, the bolts of a bone against the bone smoothed at this drawing, printed to the console.

### 10.2 The checks

**How the defects were found.** The single player's target drawn deferred gave, against part 6's, 232 inputs other (of 10,696; the corpora at part 6's end); a reference stage of part 6's commit with the part's fuzzers, but the copy into the gore marks cut and `G2_CopyGhoul2Pose` not called, gave 11 of them still: the copy explains 221. Of the 11, run alone, one read freed memory (decision 66: AddressSanitizer, the same in part 6's build); with `EvalUnsmooth` smoothing on demand, the single player's corpus drawn at once and drawn deferred gave the same digests (decision 67). The single player's sessions with decision 67 alone gave Jedi Academy's three other digests: a probe at each bolt read (part 6's code, its digests unchanged) put every one outside the drawing, a cache left in the drawing's state (decision 68).

**The counts in the games** (`bolt_probe.py` and the probe of decision 68 in part 6's code, the digests unchanged by them):

| check | a bone read through a moved model's list (decision 66) | a bolt on a bone in the drawing (decision 67) | a bolt outside the drawing in the drawing's smoothed state (decision 68) |
|---|---|---|---|
| the scenarios (424 lines) | 0, up to 1,180,000 reads a server | none drawn | |
| the multiplayer's demo (`broadsword 1`, `broadsword 2`) | 0 of 260,000 reads | 0 | 0 |
| the single player's sessions | 0 of about 400,000 reads | 0 | `ja_ragdoll` 434 (402 off the exact bone, 1.07 units on average, 23.9 at most), `ja_t2_rancor` 66 (the exact bone's) |

The reference: part 6's commit in a worktree, patched in stages, each stage's effect on the calls' fuzzers against the stage before (the corpora of 15,652, 3,458, 10,823 and 12,292 inputs; no input run a second time but one of the single player's and one of Jedi Outcast's in one run):

| stage | change | multiplayer | client | single player | Jedi Outcast |
|---|---|---|---|---|---|
| 1 | the part's fuzzers (decisions 61 to 63) | 257 inputs, each with more calls (`G2API_CopyGhoul2Pose`) | new | 238, the same calls (the marks' copy, decision 62; the bolted models drawn deferred, decision 67) | 114, the same calls (the marks' copy) |
| 2 | a moved model's skeleton set up again (decision 66) | the same | the same | the same | the same |
| 3 | a bone bolted to smoothed at this drawing, Jedi Outcast's skeletons not smoothed (decision 67) | the same | 3, the same calls | 17, the same calls | the same |
| 4 | a bolt outside the drawing on the exact bone (decision 68) | the same | 1, the same calls | 3, the same calls | the same |

| check | result |
|---|---|
| the calls' fuzzers against the patched reference | SAME, the four |
| the fuzzers' stability: the locals at zero against a pattern, the heap filled at 0 against 255 | SAME, the four corpora |
| the input of decision 66 run alone | AddressSanitizer's heap use after free in part 6's build, none now |
| the scenarios (424 lines) | the golden SAME, `scenarios_ghoul2.txt` SAME |
| the multiplayer's demo | the same as part 6's (bd34cf76efcbe988, 647,341 calls; with `broadsword 2` f21cb299273e82f8, 689,568) |
| the single player's five sessions | the same as part 6's but `ja_ragdoll`: a9991c69289cdd77 (157,494 calls; its bolts outside the drawing on the exact bone, decision 68) |
| a single player's saved game of part 0's build loaded by part 7's and by part 6's | the same: Jedi Academy's `t2_rancor` 47,196 calls, 499 entities, the same list; Jedi Outcast's `yavin_swamp` 46,030 calls, 292 entities; no error |
| the calls' fuzzers, 2 minutes each (twice, before and after the fixes) | no error (40,752, 42,713, 41,538 and 123,275 runs the second time) |
| the fuzzers' build (clang) | 0 warnings |
| clang-tidy, the Ghoul2 and collision libraries, the files' fuzzer, `test/ghoul2`, the calls' fuzzers | no new finding |
| clang-format | every file changed |

The server's tick not measured (decided 14 December 2026): the server's code changes by a comparison a bolt read (decision 66), a few hundred reads a tick, under the measure's noise.

The references re-recorded with part 7's code: the single player's session `ja_ragdoll`'s digest above; the scenarios, the demo and the other sessions the same.

## 11. Part 8: the audit (14 December 2026)

Ten readers went through the step without changing a file, in parallel: decisions 1 to 30, 31 to 43, 44 to 51, 52 to 59, and 60 to 68 with the six points part 7 left (where each decision is made, the defects of the code it wrote, each shared function against its three copies before the step); the documents against each other and against the code; two sweeps of the step's lines against GUIDELINES.md (the includes, the enumerations, the math, the printing, the copyright, the settings, the markers; the comments, the orphans, one definition and one code for the trees); and two hunters of defects in the shared code, who read it before the documents. Every point was verified at the step's last commit, and reproduced where a game reaches it; those that need no decision were fixed (decisions 69 to 79), the others asked (section 11.4). The reference: part 7's code in the worktree `ModernJK_ref34`.

### 11.1 The defects, before and now

| decision | before | now | shown |
|---|---|---|---|
| 69 | `modernjkded +set sv_pure 1 +map mp/ffa3`, or a game folder whose configuration sets `sv_pure`, or `devmapmdl` / `devmapall` at the first map: the dedicated server stopped (a null cache read in `RE_RegisterModels_DumpNonPure`, `RE_RegisterModels_DeleteAll`); part 0's build loaded the map | the map loaded, the server quitting at its command | three runs under lldb each way |
| 70 | Jedi Outcast's player driving the AT-ST, a side gun lost, then a save and its load: the gun drawn and firing again (every surface override of the player's model cleared by the skin's) | the overrides kept | read in the code and in Jedi Outcast's pk3 (`models/players/atst/model_default.skin` found, so that the skin applied); not played |
| 71 | Jedi Academy's body out of view at a load or a renderer's restart keeping its gore set's tag; the copies over a model leaking its gore set | no tag kept where its set is not; the sets given back | read; the fuzzers' gore calls the same (section 11.3) |
| 72 | a slot freed 2,097,151 times: a negative handle (undefined behaviour), the instance refused | the slot's first id again | computed |
| 73 | a thrown saber of the single player: its skin read at `cgs.skins[-1]` at every frame | no skin (as when that memory held 0) | read |
| 74 | a mod's file of each shape: a crash or a read past the arrays in the drawing, the ragdoll or the evaluation's debug assert | refused with why | `test/ghoul2` (25 malformed animations, 22 meshes and 23 MD3 refused with their messages); none of the games' files refused |
| 75 | a mod's bolt surface of 2 vertices: a write past the bone cache | no bolt (the identity) | read |
| 76 | a Ghoul2 surface batched after others of its shader: its indexes written past the array | the batch drawn first | read |
| 77 | a drop thrown during a registration: the registration's flag left set for the session | put back | read |

### 11.2 The rules and the documents

Decisions 78 and 79. The documents made true: this page (decisions 1, 31, the counts of section 3.3, part 1's tool, part 2's effect of `BONE_NEED_TRANSFORM`, part 3's lines fewer, the tools of part 7, section 13), [../CHANGES.md](../CHANGES.md) (its header, sections 75 to 81: section 75's technical details, the decisions of section 78, a model attached to a bone in section 81, the saved games of section 80; section 82 new; the delays of sections 79 and 80; the sections' heading), [../PLAN.md](../PLAN.md) (steps 25, 34, 37), [README.md](README.md), [../../../src/shared/ghoul2/README.md](../../../src/shared/ghoul2/README.md) (the functions written once, the files' check, the fuzzers, the tests), [GUIDELINES.md](../../../GUIDELINES.md) sections 4 and 5 (the renderer's folder a root of the code the renderers share; the models' code in the engine's style).

Checked and left: the weapons attached to a surface tag follow the hand's bones not smoothed and are smoothed by their own model at their own factor, the same as the hand's on a living body (the same matrix to the first order), but a ragdoll's body is smoothed at 0.8 to 0.9 while the weapon keeps its 0.3 or 0.25, so that a falling body's hilt leads its drawn hand (Raven's, the drawing: plan step 25); `CBoneCache::WasRendered` depends on the order the bones are evaluated in (`RAG_WAS_NOT_RENDERED` read nowhere, the ragdoll's settling loop stopping at the first bone drawn; part 7's experiment changed no input); the server's fuzzer's ragdoll never starting (`broadsword 0`, as the dedicated server registers it; the client's target fuzzes the ragdoll); the fuzzers' comments of the bytes read "as before" (the reason the corpora keep their meaning); Raven's commented-out code the step moved (the step's own lines follow the types); the files' formats' names no code reads (`G2SURFACEFLAG_ISBOLT`, `mdxaIndex_t`); an instance deleted without its clean (a module's end, a saved game's load) leaving its gore sets to the marks' eviction.

### 11.3 The checks

The fuzzers' inputs against the reference patched in stages (the inputs whose results differ, libFuzzer's second runs apart; the corpora of 15,741, 4,111, 11,407 and 12,918 inputs, Jedi Outcast's on its own models):

| stage | change | multiplayer | client | single player | Jedi Outcast |
|---|---|---|---|---|---|
| 1 | a pose copied onto a model (decision 71) | the same | the same | the same | the same |
| 2 | an instance copied over another (decision 71) | 1,086 inputs, the same calls | 528 | the same (71 inputs run a second time by libFuzzer in one run only) | 63 |
| 3 | a model copied over another (decision 71) | the same | the same | the same | the same |
| 4 | the drawing's overflow check (decision 76) | the same | the same | the same | the same |
| 5 | the other changes | the same | the same | the same | 1 |

Stage 2 split by a build of the part's code but an instance copied onto itself emptied as before, against part 7's: the instance copied onto itself, now left as it is, gives the multiplayer's 1,086 inputs and 463 of the client's (the server's target makes no gore mark); the destination's gore sets given back give the client's 65 others and Jedi Outcast's 63 (read: a leaked set kept its marks' records, which the 500 records' eviction counts, so that later marks evicted others). Stage 5's input of Jedi Outcast: a free bone entry's pause refused (decision 77), by a build of the part's code but that change.

| check | result |
|---|---|
| the calls' fuzzers against the patched reference | SAME, the four |
| the dedicated server under lldb (`sv_pure` 1, `devmapmdl`) | the map loaded, exit 0 (part 7's build stopped) |
| the scenarios (424 lines) | the golden SAME, `scenarios_ghoul2.txt` SAME (22 s) |
| the multiplayer's demo | the same as part 7's (bd34cf76efcbe988, 647,341 calls; with `broadsword 2` f21cb299273e82f8, 689,568) |
| the single player's five sessions | the same as part 7's (`ja_t2_rancor` 2402352d9d9bf885, `ja_kor1` 26992bf38c0ce45d, `jo_artus_detention` e994d52ce86da954, `jo_yavin_swamp` a834fde8f6b44036, `ja_ragdoll` a9991c69289cdd77) |
| a single player's saved game of part 0's build loaded by part 8's and by part 7's | the same: Jedi Academy's `t2_rancor` 47,196 calls, 499 entities, the same list; Jedi Outcast's `yavin_swamp` 46,030 calls, 292 entities; no error |
| the drawing's overflow of decision 76, counted (a probe in the reference) | none in the demo (`broadsword 1` and 2) and the five sessions: a mod's models |
| the calls' fuzzers and the files' fuzzer, 2 minutes each | no error (41,601, 44,477, 48,073 and 42,089 runs; the files' 459,579) |
| the debug build (clang) | 0 warnings |
| the release and fuzzers' builds (clang) | 0 warnings |
| ctest (release) | 23 of 23 passed |
| clang-tidy, the Ghoul2 and collision libraries, the files' fuzzer, `test/ghoul2`, the calls' fuzzers | no new finding (the library's at zero but `q_enum.h:130`, known; the calls' fuzzers' files unchanged) |
| clang-format | every file changed |

The server's tick not measured: its code changes by a test at a level's start and at an instance's free.

Decisions 80 to 85, against the audit's fixes (stage 5 above) in stages:

| stage | change | multiplayer | client | single player | Jedi Outcast |
|---|---|---|---|---|---|
| 6 | an attached model's bone exact in the drawing (decision 80) | the same | 5 inputs, the same calls | 17 | the same |
| 7 | a refused mesh out of the cache (decision 82) | the same | the same | the same | the same |
| 8 | the other decisions: the fuzzers' skins (decision 85; decisions 81, 83 and 84 change no fuzzer's result) | the same | 84 | 9 | 7 |

| check | result |
|---|---|
| the scenarios (424 lines) | the golden SAME, `scenarios_ghoul2.txt` SAME |
| the multiplayer's demo, the single player's five sessions | the same as part 7's |
| a single player's saved game of part 0's build loaded with decision 81's checks | the same: 47,196 calls, 499 entities, the same list; 46,030, 292; no error |
| `missing_animation.sh` (decision 82) | both models refused with their warning, the game going on |
| the calls' fuzzers, 2 minutes each | the multiplayer server's target stopped at a heap overflow (decision 86), part 7's build too; fixed: the input passes, the corpora's results the same (the four SAME) |
| the calls' fuzzers and the files' fuzzer, 5 minutes each | no error (92,024, 88,253, 110,275 and 102,234 runs; the files' 1,165,930); the input of decision 86 added to the multiplayer's corpus |
| the release, debug and fuzzers' builds (clang) | 0 warnings; ctest 23 of 23 |

Decisions 87 and 88, against the code of decisions 80 to 86 (stage 9):

| check | result |
|---|---|
| the calls' fuzzers against stage 9 | SAME, the four |
| the calls' fuzzers, 2 minutes each | no error (39,911, 33,969, 44,317 and 38,559 runs) |
| the scenarios (424 lines) | the golden SAME, `scenarios_ghoul2.txt` SAME (25 s) |
| the multiplayer's demo, the single player's five sessions | the same as part 7's |
| a single player's saved game of part 0's build loaded by part 8's | refused with its version's message (`File "part2" has version # 4 (expecting 5)`, Jedi Outcast's `auto` the same), the game going on |
| a single player's saved game written and loaded by part 8's build (the check's reference from now on) | Jedi Academy's `t2_rancor` 498 entities, list 108ffac8e307f0ac (48,956 to 49,520 calls over three loads, a load not replayed bit for bit); Jedi Outcast's `yavin_swamp` 46,030 calls, 292 entities, the same list as part 0's; no error |
| the same written and loaded by stage 9's build (version 4) | the same entities and lists; its files 127 and 12 bytes larger (393,025 and 67,674 bytes, part 8's 392,898 and 67,662) |
| the release, debug and fuzzers' builds (clang) | 0 warnings; ctest 23 of 23 |
| clang-tidy, clang-format | no new finding; every file changed |

Jedi Academy's 498 entities, where part 0's saved game holds 499: the play before the save differs from part 0's build's (an `NPC_goal` and a lightsaber fewer, a limb more), the same with stage 9's build, which saves with version 4.

### 11.4 The decisions asked

Asked on 14 December 2026, each with its options (the recommended first); option a taken the same day for every question (decisions 80 to 85, 87, 88):

1. **A model attached to a bone, in the drawing** (a mod's; decisions 67 and 68). The audit found that the attached model is smoothed again by its own model on its parent's bone smoothed at this drawing, a third of a frame behind the drawn bone (0.43 of a frame's motion in the multiplayer, 0.33 in Jedi Academy: worked out and simulated), where decision 67 meant it on the drawn bone; that a bolt the game reads on such a model after a drawing at the same time stays on its smoothed root (decision 68's hole for an attached model); and that an instance drawn twice in a frame (the multiplayer's power-up shells) smooths the attached bone twice. No game attaches a model to a bone (decision 67's count).
   - a. (recommended) the bone a model is attached to read exact in the drawing too, as a surface tag's (`Eval`): the attached model's own smoothing then follows its parent's drawn bone on a living body (the same factor, the same matrix to the first order), and its bones are exact outside the drawing; `EvalUnsmooth` and `G2_DRAWING_SMOOTHS` removed; part 7's fuzzers' 3 and 17 inputs of decision 67 back to part 6's results.
   - b. the attached models constructed without their own smoothing on the drawn bone: exact for any factor, a ragdoll's body too, their own animation drawn not smoothed; decision 68's hole fixed apart (a construction after a drawing's).
   - c. left as it is, the documents saying a third of a frame.
2. **A damaged single player's saved game**: its models' overrides' bone, bolt and surface numbers and its root surface are followed unchecked (a write past the bone cache, an allocation as large as a number), where only the models' count is checked (decision 55).
   - a. (recommended) the saved game refused at its load (`throw_error`) when a number is out of its model's skeleton, surfaces or lists.
   - b. left.
3. **A mesh that fails its checks after the models' cache took its file** (its animation missing or not matching it, a pk3's order or a download): asked again once its animation loads, it is used without its processing (its surfaces' names not lowercased, `_off` kept, no triangle trees, no renaming of the other game's humanoid).
   - a. (recommended) the mesh's file dropped from the cache when its first registration fails.
   - b. left.
4. **The ragdoll's `collisionType`**: an `int` the update parameters hold ("1 = from a fall, 0 from effectors, this will be going away soon, hence no enum"), read as a flag.
   - a. (recommended) a `bool` in the shared `CRagDollUpdateParams`, the multiplayer's modules' structure converted at the engine's copy (their interface unchanged; Jedi Academy's `GAME_API_VERSION` raised).
   - b. left.
5. **The interfaces' entries and the settings no module reads**: the multiplayer renderer's `G2API_ListBones` and `G2API_ListSurfaces` (their wrappers removed at part 5), `G2API_GetBoltMatrix_NoReconstruct` in the multiplayer's game, cgame and UI (called by none, the same as `G2API_GetBoltMatrix` since decision 11), `CGhoul2Info::mCustomShader` with `G2API_InitGhoul2Model`'s `customShader` (written, read by nothing since part 3; the single player's saved bytes kept as zeros), six settings no code reads (`broadsword_kickbones`, `broadsword_playflop`, `broadsword_effcorr`, `broadsword_extra1`, `broadsword_extra2`, `broadsword_smallbbox`, already before the step).
   - a. (recommended) all removed, the interfaces' versions raised.
   - b. the renderer's entries and the settings only.
   - c. left.
6. **One code**: the multiplayer's two renderers' identical functions (`G2_RegisterModel`, `G2_PersistentMalloc`, `G2_PersistentFree`, `G2_GoreMarksAllModels`, `R_ModelPakChecksum`, `R_ModelFileStillPure`, `RE_HunkClearCrap`, `R_SVModelInit`), the ragdoll's parameters' second definition in the multiplayer's `q_shared.h` (`sharedRagDollParams_t`, copied field by field by its engine), `RAG_DEFAULT_MINS_2`, a fourth copy of `DEFAULT_MINS_2`.
   - a. (recommended) the renderers' identical functions in one file of `src/codemp/rd-common` and `DEFAULT_MINS_2` once in `src/shared/qcommon`; the modules' ragdoll's structures left (their interface's boundary).
   - b. the three.
   - c. left.
7. **The calls' fuzzers' skins**: none applies a skin (`R_GetSkinByHandle` gives none), so that decision 33's `*off` surfaces and the drawing's skins' names are fuzzed by none.
   - a. (recommended) a skin parsed from the game's files given to the client's and the single player's targets.
   - b. left.
8. **The saved games' placeholders** (decision 31): the removed generated surfaces' and a bolt's surface type's bytes written as zeros, `thinkF_removeBoltSurface_reserved` kept, so that part 0's saved game loads.
   - a. (recommended) removed at part 9, the step's end (the saved games of before then refused).
   - b. kept.

   Taken at part 8's end, the same day, not at part 9 (decision 88).

## 12. Part 9: the step's end (14 December 2026)

No code changed: the step's whole measured and checked against the code before it, with the three compilers.

The server's tick, the step's whole: the step's base (the worktree `ModernJK_pre34` at part 0's commit, the same sources as step 33's end) against the step's end (part 8's commit), each build with its own game module, 16 saber bots, fast mode, 3 minutes, seed 5 ([../tools/gamestats/tick_windows.sh](../tools/gamestats/tick_windows.sh), [../tools/gamestats/tick_vps.sh](../tools/gamestats/tick_vps.sh)). On Windows with clang, one server at a time on logical core 20, the virtual machines off, the lowest of three rounds; on the VPS with GCC 15 (`linux-gcc-server`, built on the Linux virtual machine), one server at a time, the lowest of four rounds (two runs of two rounds: the first run gave `mp/ffa2` 6.5 % slower at the end, the second 1.6 % faster):

| map | Windows, base | Windows, end | change | VPS, base | VPS, end | change |
|---|---|---|---|---|---|---|
| `mp/ffa3` | 117.3 µs | 117.8 µs | +0.4 % | 201.2 µs | 200.6 µs | -0.3 % |
| `mp/ctf5` | 124.5 µs | 125.0 µs | +0.4 % | 223.4 µs | 216.9 µs | -2.9 % |
| `mp/ffa2` | 112.9 µs | 112.8 µs | -0.1 % | 189.7 µs | 186.7 µs | -1.6 % |

The two builds play the same games at each round and on the two systems, those of step 33's end (the hashes of the game's statistics `f5e81fbd`, `00216bee`, `fe2aad72`): the step changes no game the bots play. The base's ticks are close to step 33's end's (Windows 118.1, 124.9, 112.7 µs; the VPS 199.8, 220.7, 192.4 µs); the rounds of one build 0.2 to 0.7 µs apart on Windows, up to 21.1 µs on the VPS (the time its host steals). The tick is the same within the measure's noise: `mp/ctf5` 0.5 µs slower on Windows at each of the three rounds (+0.4 %), faster on the VPS.

| check | result |
|---|---|
| the scenarios (424 lines) | the golden SAME and `scenarios_ghoul2.txt` SAME with clang (part 8, 25 s), MSVC's release build of the Windows virtual machine (25 s) and GCC 15's `linux-gcc-server` on the VPS (2 min 9 s): the Ghoul2 digests the same to the bit with the three compilers |

Left open: decision 20's rewrite of the shared code to the C++ Core Guidelines (its digest the same to the bit), to be decided later; plan step 37 (an idea in no order) and plan step 38 (its place decided at its start). Next in the plan's order: step 25, the Vulkan renderer ([../PLAN.md](../PLAN.md)), which takes the Ghoul2 drawing this step left in each renderer.

The documents: the step's rows and headings ✅ in [../PLAN.md](../PLAN.md), [README.md](README.md) and this page.

## 13. How to resume

1. Read section 2 for the decisions taken and section 1 for the parts' state; the inventory is section 3 (what each part finds out first, section 3.11), its tools [../tools/ghoul2/](../tools/ghoul2/) (`python -I split.py E:/Git/jka/ModernJK <out folder>` gives section 3.2's table again for the files not yet written once, after part 6 each tree's own part of `tr_model.cpp` and `tr_ghoul2.cpp` (the drawing, a level's start and end, the pure servers' check, the memory); `fdiff.py <out folder> <file> mp sp <function>` one function's difference). The readers' reports are not kept: what they found is section 3, every point a part uses verified there first.
2. The reference of decision 1: the last part's commit, its digests recorded (section 4.2, part 2's in section 5.2, part 3's in section 6.2, part 4's in section 7.2, part 5's in section 8.2, part 6's in section 9.2, part 7's in section 10.2, part 8's in section 11.3); for the fuzzers, built in a worktree (`git worktree add --detach E:/Git/jka/<name> <commit>`, `cmake --preset windows-clang-fuzz`, `ninja ghoul2_fuzz_calls ghoul2_fuzz_calls_cl ghoul2_fuzz_calls_sp ghoul2_fuzz_calls_jo`) and replayed with the step's build (`digest_fuzz.sh`, both builds reading this tree's models); a change of a result tied to its decision by the reference patched with it alone (section 5.2). The tick's reference: the code before the step (part 0's commit, the same sources as the step 33's last).
3. Each part ends with its checks (decision 1's, the scenarios golden: SAME or every difference explained, the single player's sessions, the calls' fuzzers two minutes each, the tick when the server's code changes, clang-tidy on the Ghoul2 library, clang-format), then the VM validations.
