# `_GAME` / `_CGAME` blocks in the shared movement code (bg core files)

Part of plan step 33's inventory (part 0, 8 December 2026; [../../progress/step-33-prediction.md](../../progress/step-33-prediction.md) section 5): every block of the shared code that compiles differently for the server's game module and the cgame, read and classed. A class is a reading, not a measure: each `PREDICTION-DIFFERENCE` row is checked again in the code and measured at its part before anything is changed (section 5.2 of the step's page marks those checked so far).

Read-only audit at HEAD of master (the bg files are unmodified in the work tree). Line numbers of the bg files are exact.
`src/codemp/cgame/cg_predict.cpp` was being edited in the work tree during the audit: its line numbers below are the ones
seen at reading time and may have moved; functions are named with them.

Classes: `same-result`, `server-only-effect`, `client-only-effect`, `PREDICTION-DIFFERENCE`, `unclear`.
"vps" = the piloted vehicle's playerState the cgame predicts (`cg.predictedVehicleState`, filled from `snapshot_t::vps`).
The cgame predicts only the local player and, when piloting, its vehicle (cg_predict.cpp, `CG_Piloting` tests); NPCs and other
players are never run through Pmove on the client.

## src/codemp/game/bg_pmove.cpp (31 blocks)

| Line | Function | Server (`_GAME`) | Client (`_CGAME`) | Class | Fields / situation / can the client compute it |
|---|---|---|---|---|---|
| 35 | file scope | includes g_local.h | includes cg_local.h (UI: ui_local.h) | same-result | headers only |
| 45 | file scope | declares G_CheapWeaponFire, TryGrapple | nothing | same-result | declarations only (used at 6540, 6611) |
| 65 | file scope | nothing | defines pm_startPs, pm_startLegsAnim, pm_startTorsoAnim | same-result | bookkeeping for the anim restart rule (bg_panimate.cpp:2480/2543) |
| 620 | file scope | declares G_PlayEffectID | nothing | same-result | declaration only |
| 676 | PM_HoverTrace (628) | G_AddEvent(vehicle, EV_PLAY_EFFECT_ID, iWakeFX) when a hovering vehicle in water splashes | nothing | server-only-effect | writes the vehicle's ps.externalEvent/Parm/Time (g_utils.cpp:1149-1155); external events are server-authored by design, never predicted. Gated by a Q_irand draw (662) on both sides |
| 730 | PM_HoverTrace | G_PlayEffectID wake effect when hovering over water | nothing | server-only-effect | temp entity only. Gated by Q_irand (726) |
| 3079 | PM_WalkMove | Q_Println (red) | Q_Println (green) | same-result | inside a `/* */` comment (3075-3086): not compiled |
| 3289 | PM_CrashLandEffect (3290), whole function | landing dust/mud/snow effect by surface material | (function absent) | server-only-effect | G_PlayEffect temp entity only |
| 3363 | PM_CrashLand (3335) | calls PM_CrashLandEffect | nothing | server-only-effect | see 3289 |
| 3793 | PM_GroundTrace (3702), "just hit the ground" branch | landing on an NPC vehicle (not walker/fighter, empty ps.m_iVehicleNum, team allowed by level.gametype / trEnt->alliedTeam / sessionTeam), not zoomed, not in saber special, no forceHandExtend, weaponTime <= 0: calls the vehicle's Board() (g_vehicles.cpp:263) | nothing | PREDICTION-DIFFERENCE | Board sets ps.m_iVehicleNum (g_vehicles.cpp:318, 392), ps.generic1 (passenger slot, 304); from then on the rider gets no physics (bg_pmove.cpp:9752-9755) and vehicle weapon/anim rules. Situation: jumping onto a swoop/speeder or tauntaun NPC from above. Not computable: alliedTeam (gentity), m_iBoarding, VEH_BUCKING, passenger slots, ValidateBoard are server data not in the snapshot |
| 4007 | PM_CheckDuck (3973) | rider of a speeder/animal that does not fit: client->solidHack = level.time + 200 | nothing | server-only-effect | the server then sets the player's r.contents to 0 for 200 ms (g_active.cpp after Pmove); own movement unaffected (own traces skip self); others see s.solid change through the snapshot. mins/maxs cleared on both sides |
| 4669 | BG_AreRunWalkAnimsFixed (4667) | g_fixRunWalkAnims cvar | bit LEGACYFIX_RUNWALKANIMS of CS_LEGACY_FIXES | same-result | the configstring is written from the cvar at registration and on change (g_cvar.cpp:55-58, 90-98, g_main.cpp:194). Only differs for commands predicted between a cvar change and the configstring's arrival |
| 4873 | PM_Footsteps (4683) | Jawa NPC (clientNum >= MAX_CLIENTS, CLASS_JAWA): BOTH_RUN4, bobmove 0.2 | nothing | server-only-effect | NPC only; the cgame never predicts NPCs other than a piloted vehicle |
| 5092 | PM_WaterEvents (5090) | declares impact_splash | nothing | server-only-effect | see 5119 |
| 5099 | PM_WaterEvents | impact_splash if speed > 200 entering water | nothing | server-only-effect | see 5119 |
| 5111 | PM_WaterEvents | impact_splash if speed > 200 leaving water | nothing | server-only-effect | see 5119 |
| 5119 | PM_WaterEvents | trace down and G_PlayEffect lava/acid/water splash | nothing | server-only-effect | temp entity only; the predicted EV_WATER_* events are outside the blocks |
| 5238 | file scope | declares WP_GetVehicleCamPos | declares CG_GetVehicleCamPos | same-result | declarations only |
| 5251 | BG_VehTraceFromCamPos (5244); called by PM_RocketLock(…, vehicleLock = true) at 5313 | camera = WP_GetVehicleCamPos (g_weapon.cpp:3664): estimated from vehicle camera parameters, hackingTime, the pilot's ps viewangles/origin/viewheight (G_EstimateCamPos) | camera = CG_GetVehicleCamPos (cg_view.cpp:749) = cg.refdef.vieworg, the camera of the last drawn frame (one value for every command replayed that frame) | PREDICTION-DIFFERENCE | vehicle ps rocketLockIndex, rocketLockTime, rocketTargetTime, rocketLastValidTime (5320-5361); the server copies them to the pilot (UpdateRider, g_vehicles.cpp:1463-1466). Situation: piloting a vehicle with a homing weapon (fHoming), fire held (PM_DoChargedWeapons 5371-5379), the 16384-unit trace along the view misses and the camera trace hits something. Computable in principle (vehicle info, pilot's predicted state and the world are on the client), but the client uses its render camera, not the server's estimate |
| 5931 | PM_Weapon (5923) | NPC (clientNum >= MAX_CLIENTS) with no weapon and humanoid skeleton: torso copies legs anim/timer, return | nothing | server-only-effect | NPCs only; vehicles have ps.weapon = WP_BLASTER (g_vehicles.cpp:1041) so a piloted vehicle never takes it |
| 5967 | PM_Weapon | rider of a walker/fighter: clears ATTACK and ALT_ATTACK | same rider: if the vehicle has a homing weapon, vehicleRocketLock = true and clears ATTACK only; else clears both | same-result | the same riders already had both buttons and EF_FIRING/EF_ALT_FIRING cleared earlier in PmoveSingle (9611-9620, cleared at 9617-9618), and vehicleRocketLock is set on both sides for the same condition at 6493-6498 before its first read (6501); nothing reads it in between |
| 6540 | PM_Weapon, "a vehicle NPC that has a pilot" | G_CheapWeaponFire (g_active.cpp:828) → FireWeapon on the vehicle: vehicle weapon ammo (copied into the vehicle's ps.ammo[0..1], g_weapon.cpp:3985-4004), muzzle timers from level.time, clears ps.eFlags EF_INVULNERABLE, a homing shot clears ps.rocketLockIndex/Time (g_weapon.cpp:4021-4022), missiles | nothing (weaponstate/weaponTime are set before the block on both) | PREDICTION-DIFFERENCE | vps ammo[0], ammo[1] (read by PM_DoChargedWeapons 5374, 5376, 5498, 5530), eFlags EF_INVULNERABLE, rocketLockIndex/rocketLockTime. Situation: piloting any armed vehicle and firing; the predicted ammo never drops until the next snapshot. Partly computable: vps.ammo, vehWeaponsLinked and g_vehWeaponInfo are on the client; muzzle wait times and per-weapon Vehicle_t state are not sent |
| 6611 | PM_Weapon, WP_MELEE with g_debugMelee, ATTACK + ALT_ATTACK (nested in the live `#else` of `#if 0` at 6580) | TryGrapple (g_cmds.cpp:3054): if forceHandExtend NONE, grappleState 0, anim set: BOTH_KYLE_GRAB (torso+legs, OVERRIDE/HOLD), torsoTimer += 500, legsTimer, weaponTime = torsoTimer, return; if it fails, falls through to the normal fire code (weaponTime += fireTime, EV_FIRE_WEAPON/EV_ALT_FIRE) | return (no grab, no fire) | PREDICTION-DIFFERENCE | torsoAnim, legsAnim, torsoTimer, legsTimer, weaponTime, events/eventSequence, eFlags. Situation: server with g_debugMelee 1, melee fists, both attack buttons. Mostly computable: every test is on ps fields except client->grappleState (gclient, not sent) |
| 9341 | PmoveSingle (9026) | Q_Println (server) | Q_Println (client) | same-result | inside a `/* */` comment: not compiled |
| 9599 | PmoveSingle, inside `#ifdef _TESTING_VEH_PREDICTION` | nothing (`#ifndef _GAME`) | CG_TestLine debug lines | client-only-effect | drawing only, and only if _TESTING_VEH_PREDICTION is defined |
| 9635 | PmoveSingle, player standing on a non-NPC-bounce entity with a vehicle | standing on an empty vehicle (no m_iVehicleNum) with spawnflags 2 (SUSPENDED), not zoomed: Board() | nothing | PREDICTION-DIFFERENCE | ps.m_iVehicleNum, ps.generic1, then no physics for the rider. Situation: landing on a docked/suspended empty vehicle (siege fighters). Not computable: spawnflags and boarding state are not sent |
| 9660 | PmoveSingle, vehicle with no pilot | vehicle Update() + Animate() | nothing | server-only-effect | an unpiloted vehicle is never predicted by the cgame |
| 9667 | PmoveSingle, piloted vehicle | declares int i | nothing | same-result | declaration only |
| 9681 | PmoveSingle, piloted vehicle (pm->ps is the vehicle) | full vehicle Update() (g_vehicles.cpp:1058; fighters first BG_FighterUpdate with r.mins/maxs, g_gravity.value, G_VehicleTrace, FighterNPC.cpp:121): ammo and turret recharge into ps.ammo, shield recharge into stats[STAT_ARMOR], ps.vehBoarding, death/dying (m_iDieTime, health), suspended pilot timer, boarding timer against level.time, eject of dead riders, weapon link toggle → ps.vehWeaponsLinked, turrets, ProcessOrientCommands/ProcessMoveCommands, moveDir, surface damage → ps.vehSurfaces; Animate(); UpdateRider() for pilot and passengers (exit on USE, rocket lock copy, rider anims) | if !vps.vehBoarding: fighters BG_FighterUpdate with pm->mins/maxs, the pilot's ps.gravity, pm->trace; if m_iBoarding == 0: sets m_pPilot, ProcessOrientCommands, PM_SetPMViewAngle(vehicle), ProcessMoveCommands, pilot's view roll, moveDir; else speed 0 and view angles from m_vOrientation | PREDICTION-DIFFERENCE | vps ammo[], stats[STAT_ARMOR], stats[STAT_HEALTH], vehBoarding, vehWeaponsLinked, vehSurfaces, speed, viewangles/vehOrientation, moveDir; the pilot's ps.m_iVehicleNum (exit/eject), rocketLock* (copied from the vehicle), legs/torso anims (Animate/UpdateRider). Situations: any piloted vehicle: recharging weapons or shields, toggling weapon link (USE_HOLDABLE), getting off (USE), boarding end (level.time vs pm->cmd.serverTime), dying/crashing, turrets. Partly computable: vps carries ammo/armor/vehBoarding/vehWeaponsLinked, but Vehicle_t timers (lastAmmoInc, lastShieldInc, m_iBoarding end time, m_iDieTime, linkWeaponToggleHeld) and passengers' state are not sent |
| 9896 | Pmove (9873) | nothing | records pm_startPs, pm_startLegsAnim, pm_startTorsoAnim | same-result | bookkeeping for bg_panimate.cpp:2480/2543 |
| 9921 | Pmove | nothing | pm_startPs = nullptr | same-result | bookkeeping |

## src/codemp/game/bg_slidemove.cpp (15 blocks)

PM_VehicleImpact (68) is called only from PM_SlideMove (566) at 650, with `&trace`, when pm->ps is a vehicle (clientNum >= MAX_CLIENTS); the cgame runs it for the piloted vehicle (speeder/fighter).

| Line | Function | Server (`_GAME`) | Client (`_CGAME`) | Class | Fields / situation / can the client compute it |
|---|---|---|---|---|---|
| 32 | file scope | includes g_local.h | includes cg_local.h (UI: ui_local.h) | same-result | headers only |
| 50 | file scope | declares G_FlyVehicleSurfaceDestruction, G_CanBeEnemy | nothing | same-result | declarations only |
| 61 | file scope | declares FighterIsLanded | nothing | same-result | declaration only |
| 74 | PM_VehicleImpact, head | returns at once if the hit entity is a missile owned by the pilot; a vehicle with removed surfaces explodes (G_Damage 999999) and returns on hitting another vehicle or a brush head-on; a rotating func_rotating with spawnflags 16 (IMPACT) sets forceSurfDestruction (skips the landing test, the magnitude test and the debounce, no bounce); else the landing test | only the landing test | PREDICTION-DIFFERENCE | vps velocity, speed (speeder bounce `speed *= frametime`, 190), m_vFullAngleVelocity → vehOrientation/viewangles (283, 299). Situations: a speeder/fighter hitting a func_rotating with IMPACT (server: no bounce, surface destruction; client: bounces off the brush); a slide trace hitting a missile its pilot fired (server: no bounce; client: bounce). Not computable: spawnflags, classname and the missile's r.ownerNum (client has s.owner, a different value) are not sent. (The removed-surfaces case gives no bounce on the client either, 179; only health differs) |
| 148 | PM_VehicleImpact | G_PlayEffectID | trap->FX_PlayEffectID | same-result | inside a `/* */` comment (144-154): not compiled |
| 157 | PM_VehicleImpact, landing test passed | a fighter touching a player or NPC slowly does not return ("always smack players") | returns | PREDICTION-DIFFERENCE | server goes on (if magnitude >= 100) to set m_iHitDebounce = serverTime + 200, damage the vehicle (vps stats[STAT_HEALTH], shields), VEH_CRASHING, knock down and damage the player. Movement: the server's debounce then suppresses a wall/fighter bounce for 200 ms that the client performs (velocity, orientation). Situation: a fighter landing or creeping into a player/NPC. Not computable: damage and toughness/health logic are server-side |
| 175 | PM_VehicleImpact | nothing | declares bgEntity_t* hitEnt | same-result | the server has hitEnt from 74 |
| 183 | PM_VehicleImpact | hitEnt = &g_entities[n] (from 74) | hitEnt = PM_BGEntForNum(n) | same-result | same entity; only s.solid is read (186), sent in entityState |
| 206 | PM_VehicleImpact | hitEnt = &g_entities[n] | hitEnt = PM_BGEntForNum(n) | same-result | same entity; s.NPC_class, m_pVehicle->m_pVehicleInfo->type read on both |
| 213 | PM_VehicleImpact, fighter hits another fighter | bounceDir = origin − hitEnt->r.currentOrigin | bounceDir = origin − hitEnt->s.origin | PREDICTION-DIFFERENCE | for NPC vehicles s.origin is the spawn origin (NPC_spawn.cpp:933), not the current position: the turn-away direction (m_vFullAngleVelocity → vehOrientation) and bounceDot differ. Situation: two fighters colliding. Computable: the other fighter's current position is in its entityState (pos.trBase, lerpOrigin), the client reads another field |
| 231 | PM_VehicleImpact, fighter hits another fighter | pushDir = bounceDir × (speed + hitEnt->client->ps.speed (or s.speed)) × 0.5, then scaled: a velocity push | scales bounceDir itself by (speed + s.speed) × 0.5; pushDir stays {0}, so no push; bounceDot computed on the unnormalised bounceDir | PREDICTION-DIFFERENCE | vps velocity (no push on the client), m_vFullAngleVelocity (turn from vectoangles(bounceDir), same direction unless the speed sum is negative). Situation: two fighters colliding. Computable: s.speed is sent (bg_misc.cpp:2678); the client's code differs, not its data |
| 314 | PM_VehicleImpact | turns and pushes the other fighter (hitEnt->client->ps.velocity, m_vFullAngleVelocity) unless landed or suspended | nothing | server-only-effect | the other vehicle's state only |
| 395 | PM_VehicleImpact, impact after the debounce (`#else` at 488) | impact effect event on the vehicle, m_iHitDebounce, G_Damage on the vehicle (unless terrain with spawnflags 1 and not a fighter), G_FlyVehicleSurfaceDestruction, VEH_CRASHING, damage and knockdown of the hit entity | if hitEnt->s.owner != vehicle number: m_iHitDebounce, FX_PlayEffectID, VEH_CRASHING | PREDICTION-DIFFERENCE | vps stats[STAT_HEALTH]/[STAT_ARMOR] (G_Damage), vehSurfaces (surface destruction; removed surfaces then change later impacts: no bounce, 179); m_iHitDebounce not set on the client when the hit entity's s.owner is the vehicle (server sets it). Situation: a speeder/fighter hitting anything at magnitude >= 100. Not computable: damage, toughness, surface destruction are server-side |
| 526 | PM_ClientImpact (528), whole function | definition: Client_CheckImpactBBrush (g_active.cpp:387) if speed >= 100 and lastOnGround + 100 < level.time; returns true if the hit entity no longer has contents in the trace mask | (function absent) | PREDICTION-DIFFERENCE | definition; effect at 653 |
| 653 | PM_SlideMove (566), bump loop, non-vehicle | PM_ClientImpact: breaks glass/grates/thin or weak (health <= 10) breakables the player runs into (DoImpact), and if the entity is gone `continue`s the bump loop without clipping velocity | nothing: always clips against the plane | PREDICTION-DIFFERENCE | ps.origin, ps.velocity (server passes through the broken pane, client stops/slides on it until the snapshot). Situation: running or jumping into a glass window or weak func_breakable at >= 100 u/s after 100 ms off the ground (mixes level.time with lastOnGround = cmd.serverTime). Not computable: material, health, FL_BBRUSH, SVF_GLASS_BRUSH are not sent |

## src/codemp/game/bg_panimate.cpp (4 blocks)

| Line | Function | Server (`_GAME`) | Client (`_CGAME`) | Class | Fields / situation / can the client compute it |
|---|---|---|---|---|---|
| 35 | file scope | includes g_local.h | includes cg_local.h (UI: ui_local.h) | same-result | headers only |
| 1750 | animevents tables, ParseAnimationEvtBlock, BG_ParseAnimationEvtFile (to 2237) | nothing | animevents.cfg parsing (sounds, footsteps, effects of animations) | client-only-effect | drawing/sound only |
| 2480 | BG_StartLegsAnim | restart (BG_FlipPart legs) if the entity state's legs anim (g_entities[clientNum].s, synced after each command, g_active.cpp ClientThink_real `BG_PlayerStateToEntityStateExtraPolate`, and in ClientEndFrame) equals the new anim | restart if ps is the Pmove's ps and the legs anim at the start of the Pmove equals the new anim | same-result | ps.legsFlip. Given the same start state both compare the anim the command started with. The inputs part only if server code changes this player's legs anim outside Pmove between the last sync and its Pmove (e.g. another client's ClientThink in the same tick: a saber lock broken by the opponent, PM_SaberLockLoseAnim → NPC_SetAnim); that change is itself unpredicted |
| 2543 | BG_StartTorsoAnim | same rule on ES_TorsoAnim | same rule on pm_startTorsoAnim | same-result | ps.torsoFlip; as 2480 |

## src/codemp/game/bg_saber.cpp (8 blocks)

| Line | Function | Server (`_GAME`) | Client (`_CGAME`) | Class | Fields / situation / can the client compute it |
|---|---|---|---|---|---|
| 32 | file scope | includes g_local.h | includes cg_local.h | same-result | headers only |
| 500 | BG_FixSaberMoveData (498) | g_fixSaberMoveData cvar | bit LEGACYFIX_SABERMOVEDATA of CS_LEGACY_FIXES | same-result | configstring written from the cvar (g_cvar.cpp:49-53); the cgame re-runs it on CS change (cg_servercmds.cpp:874-877) and at init (cg_main.cpp:2465). Transient only |
| 1028 | file scope | includes g_local.h, declares NPC_SetAnim, g_entities | includes cg_local.h | same-result | declarations only |
| 1134 | PM_SaberLockLoseAnim (1036) | NPC_SetAnim on the opponent (genemy) with the lose anim, genemy->weaponTime = torsoTimer | nothing (genemy is the client's partial copy, cgSendPS) | server-only-effect | the opponent's state only. (When the local player is the loser, the change happens in the opponent's Pmove, which the local client never runs) |
| 1186 | PM_SaberLockResultAnim (1145) | duelist == me: PM_SetAnim on pm->ps; else NPC_SetAnim on the opponent | PM_SetAnim on pm->ps whoever the duelist is | PREDICTION-DIFFERENCE | PM_SaberLockBreak (1245) calls it for me (won) at 1257, then for genemy (lost) at 1259 when PM_SaberLockWinAnim returns nothing (new BOTH_LK_* locks). The client's second call puts the opponent's lose anim (from genemy->torsoAnim) on the local ps with OVERRIDE/HOLD: ps.torsoAnim, legsAnim, torsoTimer, legsTimer, torsoFlip/legsFlip end as the loser's anim instead of the winner's. Situation: the end of a saber lock processed in the local player's Pmove (won, super break, or broken by distance/"something broke us out") when at least one side uses dual or staff (w_saber.cpp:1109-1111 old locks only for two single sabers, else "the new system"). Computable: yes, the client has all it needs (its own torsoAnim); the branch applies the wrong duelist's anim |
| 1211 | PM_SaberLockResultAnim, super break lost | applies saberMove = LS_NONE, torsoTimer += 250 to any duelist (`if (1)`) | only if duelist is the local player | server-only-effect | differs only for the opponent's ps |
| 1224 | PM_SaberLockResultAnim | weaponTime = torsoTimer, saberBlocked = NONE for any duelist | only if duelist is the local player | server-only-effect | differs only for the opponent's ps |
| 3624 | BG_MySaber (3621) | g_entities[n].client->saber[k] (nullptr if no model) | cgs.clientinfo[n].saber[k] (NPCs: cent->npcClient), nullptr if !infoValid or no model | same-result | same saber data: the client parses the "st"/"st2" names the server puts in CS_PLAYERS from pers.saber1/2 (g_client.cpp:2201-2202, set by G_SetSaber, g_cmds.cpp:1274-1282). Differs only until a changed configstring arrives, or while the local clientinfo is not valid. Read by the movement code for saberFlags (18 SFL_ reads in bg_pmove/bg_saber/bg_panimate, e.g. SFL_NO_ROLLS at bg_pmove.cpp:3243-3250) |

## src/codemp/game/bg_misc.cpp (9 blocks)

| Line | Function | Server (`_GAME`) | Client (`_CGAME`) | Class | Fields / situation / can the client compute it |
|---|---|---|---|---|---|
| 33 | file scope | includes g_local.h | includes cg_local.h (UI: ui_local.h) | same-result | headers only |
| 251 | BG_FixWeaponAttackAnim | g_fixWeaponAttackAnim cvar | bit LEGACYFIX_WEAPONATTACKANIM of CS_LEGACY_FIXES (UI: always fixed) | same-result | as bg_saber.cpp:500 (g_cvar.cpp:60-64, cg_servercmds.cpp:877, cg_main.cpp:2466). Transient only |
| 2117 | BG_EvaluateTrajectory | ERR_DROP text "[ GAME]" | ERR_DROP text "[CGAME]" | same-result | error text only |
| 2173 | BG_EvaluateTrajectoryDelta | ERR_DROP text "[ GAME]" | ERR_DROP text "[CGAME]" | same-result | error text only |
| 2440 | BG_AddPredictableEventToPlayerstate, inside `#ifdef _DEBUG` | prints " game event" | prints "Cgame event" | same-result | debug print only |
| 2945 | BG_ModelCache | precache: R_RegisterSkin, init and free a Ghoul2 model, return 0 | R_RegisterSkin, return R_RegisterModel | same-result | only caller bg_saga.cpp:1205 ignores the result; no movement state |
| 2960 | BG_ModelCache (nested in `!_GAME`) | (not compiled) | R_RegisterSkin (UI: the same call) | same-result | both branches identical |
| 2966 | BG_ModelCache (nested in `!_GAME`) | (not compiled) | return R_RegisterModel (UI: the same call) | same-result | both branches identical |
| 2974 | file scope | MAX_POOL_SIZE 3,000,000 | 2,048,000 (UI 512,000) | same-result | BG_Alloc pool size; exhaustion is an ERR_DROP, not a different state |

## src/codemp/game/bg_g2_utils.cpp (1 block)

| Line | Function | Server (`_GAME`) | Client (`_CGAME`) | Class | Fields / situation / can the client compute it |
|---|---|---|---|---|---|
| 31 | file scope | includes g_local.h | includes cg_local.h | same-result | headers only (BG_AttachToRancor is called from g_active.cpp:1452 and cg_players.cpp, never from Pmove) |

## src/codemp/game/bg_public.h (2 blocks) and bg_local.h (1 block)

| Line | Function | Server (`_GAME`) | Client (`_CGAME`) | Class | Fields / situation / can the client compute it |
|---|---|---|---|---|---|
| bg_public.h:403 | declarations | nothing (`#ifndef _GAME`) | declares bgAllEvents, bgNumAnimEvents (cgame and UI) | client-only-effect | animation event (sound) data |
| bg_public.h:1832 | declarations | nothing | declares BG_ParseAnimationEvtFile | client-only-effect | animation events |
| bg_local.h:60 | declarations | nothing | declares pm_startPs, pm_startLegsAnim, pm_startTorsoAnim | same-result | see bg_panimate.cpp:2480 |

(bg_public.h:483 is a compiler test and bg_public.h:1396 tests LS_NONE: not game/cgame conditions. The `#if 0`, METROID_JUMP,
VEH_CONTROL_SCHEME_4, BONE_BASED_LEG_ANGLES, `_DEBUG`, FINAL_BUILD regions hold no game/cgame condition, except bg_pmove.cpp:6580
whose live `#else` holds 6611, and bg_pmove.cpp:9598 which holds 9599.)

## Run-time differences outside the preprocessor blocks

1. **pm->trace / pm->pointcontents** (callbacks, bg_public.h:551-552). Server: SV_PMTrace → trap->Trace and trap->PointContents
   (g_active.cpp:638-642, 2502-2503): the server's world, other entities at r.currentOrigin with r.contents, at the server's
   time. Client: CG_Trace / CG_PointContents (cg_predict.cpp, set in CG_PreparePmove): entities from the snapshot
   (currentState), boxes at lerpOrigin (interpolated/extrapolated render position), brush models at cg.physicsTime, own
   missiles skipped by genericenemyindex/owner. Every collision, ground, wall and step test against other players, NPCs, movers,
   breakables and missiles can differ: 33 calls in bg_pmove.cpp (e.g. PM_GroundTrace, PM_CheckDuck 4003, wall run 2241, wall
   grab 2334, PM_RocketLock 5307), 5 in bg_slidemove.cpp (e.g. 624), 7 in bg_saber.cpp (e.g. stab-down 772, back attack 1594,
   1751, lunge 1980); pointcontents at bg_pmove.cpp:2469, 2475, 3846, 3855, 3859 (water level, water jump).
2. **PM_BGEntForNum / pm->baseEnt** (bg_pmove.cpp:192). Server: g_entities; client: cg_entities. Reads of other entities'
   entityState (`s`) read the same fields, but the client's copy is the snapshot's (older by the latency) and the server's the
   last synced one: ES_LegsAnim(ent->s) for the stab-down choice (bg_saber.cpp:779), s.solid (bg_pmove.cpp:2246, 2341), s.eType
   (bg_saber.cpp:1599, 1756, 1985), s.powerups cloak test (bg_pmove.cpp:5323), the NPC-head bounce (bg_pmove.cpp:9626-9633).
   Reads of other entities' **playerState**: the server reads the real one; the client reads cgSendPS, which the cgame fills
   only with origin (pos.trBase), velocity (pos.trDelta), saberLockFrame (forceFrame), legs/torso anim and flips, clientNum
   and saberMove (cg_predict.cpp, loop "cgSendPS[i]->…" in CG_PredictPlayerState); all other fields are zero or what bg code
   last wrote there. Consequence: the saber lock (PM_SaberLocked bg_saber.cpp:1391-1528, 2627; PM_SaberLockBreak 1245) runs on
   partial opponent data: genemy->origin for the distance break (1424) and the push directions (1269, 1302, 1308), saberLockFrame,
   torsoAnim; and bg code writes the opponent's fields (velocity, forceHandExtend, events, saberLock*) into the client copy. A
   passenger's pm_entVeh->playerState is a cgSendPS too (only a pilot gets &cg.predictedVehicleState).
3. **pm->ghoul2 / g2Bolts** (bg_pmove.cpp:4234, 4239, 4347-4353). PM_FootSlopeTrace takes the foot bolts from each side's own
   Ghoul2 instance at pm->cmd.serverTime (server ent->ghoul2, null if localAnimIndex > 1, g_active.cpp:2510-2524; client
   cent->ghoul2, null when following or spectating, CG_PreparePmove). PM_AdjustStandAnimForSlope (4339, called at 4764, 4770)
   picks LEGS_LEFTUP*/RIGHTUP* stand anims and slopeRecalcTime from it: ps.legsAnim when standing on slopes or stairs.
   Whether the two instances give the same bone pose at that time depends on the animation start times each side gave its
   instance: unclear, not verified.
4. **Random draws.**
   - PM_irand_timesync (bg_saber.cpp:44-50) draws from pml.rand, reset and seeded per PmoveSingle with the command's time
     rounded up to TICK_MSEC (bg_pmove.cpp:9323-9327): synchronized between the server and the prediction as long as both take
     the same path in the step (same number and order of draws); no use outside the bg files. Sites: bg_pmove.cpp:5765;
     bg_saber.cpp:894, 898, 931, 935, 1331, 1332, 1502, 1510, 1521, 2908, 3596, 3597 (1685 and 1838 are in comments).
   - Q_irand (q_rand.cpp:121: the module's own stream; the game and the cgame each have one, never synchronized):
     - bg_pmove.cpp:662 and 726 (PM_HoverTrace splash): gate only the server's effects (676, 730); no state effect.
     - **bg_pmove.cpp:9524-9525**: PM_JETPACK with a saber in a spinning saber anim: velocity[0] and [1] += Q_irand(-100, 100)
       → PREDICTION-DIFFERENCE on velocity and origin, every step in that state.
     - **bg_saber.cpp:1249**: superBreak = strength + saberLockHits > Q_irand(2, 4) at every saber lock break → which win/lose
       anims (super-break anims or not: torsoAnim/legsAnim/timers, saberMove), and whether the loser is knocked down
       (forceHandExtend, velocity), checkDuelLoss and SEF_LOCK_WON (1263-1288 depend on !superBreak).
     - bg_panimate.cpp:770 (BG_BrokenParryForParry) and 2785 (BG_PickAnim): only server callers (w_saber.cpp:3585, 3775;
       g_combat.cpp:1521; NPC_reactions.cpp:285-298), never in Pmove.
5. **Configuration read through different sources** (equal except while a change propagates): pm->debugMelee, stepSlideFix,
   noSpecMove, gametype (g_active.cpp:2550-2553 cvars vs cgs.* in CG_PreparePmove); bg_fighterAltControl (bg_pmove.cpp:6876-6879,
   CVAR_SYSTEMINFO, the server's value replicated); the legacy-fix tables (blocks above).
6. **Vehicle_t state is not rolled back on the client.** The cgame re-runs the commands from the last snapshot every frame but
   restores only m_vOrientation (pointer into vps), m_iRemovedSurfaces and m_iBoarding before each vehicle command
   (cg_predict.cpp, vehicle part of CG_PredictPlayerState). m_iHitDebounce is set by a client impact (bg_slidemove.cpp:494) and
   tested at 171: a replay of the same command finds the debounce set by the earlier replay and skips the bounce the server
   (which runs each command once) applied. m_ulFlags, m_vFullAngleVelocity (bg_slidemove.cpp:283, 299), m_vPrevOrientation
   and m_pPilot (bg_pmove.cpp:9707) are not restored either (consequences not traced).
