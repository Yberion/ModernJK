# Vehicle code: blocks compiled differently for `_GAME` and `_CGAME`

Part of plan step 33's inventory (part 0, 8 December 2026; [../../progress/step-33-prediction.md](../../progress/step-33-prediction.md) section 5): every block of the shared code that compiles differently for the server's game module and the cgame, read and classed. A class is a reading, not a measure: each `PREDICTION-DIFFERENCE` row is checked again in the code and measured at its part before anything is changed (section 5.2 of the step's page marks those checked so far).

Read-only audit at HEAD (master), 2026-12-08. Paths relative to `src/codemp/` unless absolute. The audited files (the four NPC files, bg_vehicleLoad, bg_vehicles.h, bg_saga, bg_saberLoad, g_vehicles, bg_pmove, bg_slidemove, g_active) have no working-tree changes; cgame/cg_predict.cpp and cgame/cg_players.cpp were being edited during the audit (uncommitted, +62 and +49 lines above the cited code): their line numbers are those of the working tree at the end of the audit.

## Facts used by several rows

- Build macros: game `_GAME` (game/CMakeLists.txt:111), cgame `_CGAME` (cgame/CMakeLists.txt:76), ui `UI_BUILD` (ui/CMakeLists.txt:37). `CGAME`, `QAGAME`, `_UI`, `_JK2MP` and `VEH_CONTROL_SCHEME_4` are defined nowhere (no `#define`, no CMake definition): every `VEH_CONTROL_SCHEME_4` block compiles its `#else` side on both modules.
- The four NPC files are in the cgame (cgame/CMakeLists.txt:62-65), not in the ui; bg_vehicleLoad, bg_saga, bg_saberLoad are in all three (ui/CMakeLists.txt:29-32).
- Server clock: `level.time` is the last multiple of 50 ms (game/g_main.cpp:2822, `levelTime / 50 * 50`); the command's time follows the 10 ms tick (`TICK_MSEC` = 10, qcommon/q_shared.h:747). So a server `curTime = level.time` trails the client's `curTime = pm->cmd.serverTime` by 0 to about 50 ms, varying with the tick's place in the 50 ms frame. Server timers compared here are set from `level.time`: `electrifyTime` (g_combat.cpp:3908 DEMP2 on speeders/walkers, g_vehicles.cpp:2082 fighter surface destroyed), `hyperSpaceTime` (g_trigger.cpp:1518).
- Server vehicle think when driven: per-type `Update` from bg_pmove.cpp:9682 (inside the vehicle's Pmove), then `Animate` (9683) and `UpdateRider` (9685). Client: bg_pmove.cpp:9697-9746 calls `BG_FighterUpdate` (fighters), `ProcessOrientCommands`, `ProcessMoveCommands` directly, only when `vps.vehBoarding` is false; while boarding it sets speed 0 and the angles (9740-9745). `AttachRiders` runs on both at bg_pmove.cpp:9857. The client's vehicle Pmove never animates (`noAnimate = true`, bg_pmove.cpp:9749).
- The vehicle snapshot table (netcodec/src/generated/jka_schema.inc:557-690) carries, among others: speed, gravity, velocity, origin, viewangles, delta_angles, moveDir, vehOrientation[3], legsAnim, legsTimer, eFlags, eFlags2, electrifyTime, hyperSpaceTime, hackingTime, brokenLimbs, vehBoarding (bool), vehSurfaces, vehWeaponsLinked, vehTurnaround*, stats, ammo. It does not carry torsoAnim/torsoTimer. Vehicle_t fields (m_iTurboTime, m_iDropTime, m_ulFlags, m_vFullAngleVelocity, m_LandTrace, m_iBoarding as a time, m_iDieTime) are not sent at all.
- The client replays commands from the snapshot every frame (cg_predict.cpp:1596-1609, loop 1650) and resets only the ps/vps; the client's Vehicle_t is never restored (only m_vOrientation pointer, m_iRemovedSurfaces = vehSurfaces, m_ucmd, m_iBoarding = vehBoarding are refreshed per command, cg_predict.cpp:1800-1862).

Classes: same-result, server-only-effect, client-only-effect, PREDICTION-DIFFERENCE, loading-only, unclear.

## 1. Blocks

### game/FighterNPC.cpp (31 blocks)

| # | line | function | server (`_GAME`) | client (`_CGAME`) | class | fields / situation / computable by client |
|---|---|---|---|---|---|---|
| F1 | 27 | file scope | includes g_local.h | includes cg_local.h | same-result | |
| F2 | 34 | file scope | extern declarations (G_VehicleTrace, ChangeWeapon...) | nothing | same-result | declarations only |
| F3 | 56 | BG_FighterUpdate | Ghost(pilot, passengers) every update: pilot ps.eFlags EF_NODRAW, SVF_NOCLIENT, contents 0 (g_vehicles.cpp:1700-1717) | nothing | server-only-effect | EF_NODRAW lands in the pilot's ps but is set every server update (and by Board for hideRider vehicles, g_vehicles.cpp:405-406), carried by each snapshot and never cleared by the client, so the predicted eFlags match |
| F4 | 115 | Update / Board / Eject | Update: BG_FighterUpdate with r.mins/r.maxs, g_gravity.value, G_VehicleTrace (FighterNPC.cpp:121-122), then base Update; Board: m_iBoarding = level.time + 1500 (140); Eject: base Eject | nothing (client calls BG_FighterUpdate itself at bg_pmove.cpp:9700 with pm->mins/maxs decoded from s.solid (cg_predict.cpp:1838), the pilot's ps.gravity, CG_Trace, and only when !vps.vehBoarding) | PREDICTION-DIFFERENCE | m_LandTrace differs when the box is not representable in s.solid (shared/qcommon/q_solid.h:33-46: x/y symmetric, whole numbers, half width and depth <= 255, height <= 223) or when CG_Trace's entities (snapshot, interpolated) differ from the server's; m_LandTrace drives landing/launch/strafe/idle-speed logic → speed, velocity[2], hackingTime, vehOrientation (pitch), gravity (server). Situation: a fighter landing or taking off near players/vehicles. Boarding: the 1.5 s end is server-only; the client sees only the vehBoarding bool, so after the server ends boarding the client keeps speed 0 until the next snapshot (speed, origin, vehOrientation, moveDir). Gravity arg only used without pilot (L77-83), not when predicted. World part computable; entity part and boarding end not (m_iBoarding time not sent). |
| F5 | 190 | FighterIsInSpace | defined (reads gclient_t::inSpaceIndex) | not defined | same-result | definition; uses are in F14, F25 |
| F6 | 224 | FighterIsLanding | also requires Inhabited(pVeh) | no Inhabited test | same-result | server Inhabited = m_pPilot or passengers (g_vehicles.cpp:2178-2181): true whenever the local client pilots |
| F7 | 239 | FighterIsLaunching | also requires Inhabited | no test | same-result | as F6 |
| F8 | 252 | FighterSuspended | true if no pilot, stopped, forwardmove <= 0, spawnflags & 2 | returns false | same-result | needs !m_pPilot: false on the server too while piloted (also its call at L758) |
| F9 | 301 | ProcessMoveCommands (hyperspace start) | nothing (sound commented out) | CG_StartSound(soundHyper) | client-only-effect | replayed each frame while the snapshot's speed < HYPERSPACE_SPEED, so it can start the sound on several frames (comment at L299-300) |
| F10 | 340 | ProcessMoveCommands (take-off) | G_EntitySound(soundTakeOff) | nothing | server-only-effect | |
| F11 | 379 | ProcessMoveCommands (turbo) | G_EntitySound(soundTurbo) | nothing | server-only-effect | |
| F12 | 430 | ProcessMoveCommands | else-if FighterSuspended → speed 0; else-if !Inhabited && speed > 0 → forwardmove 127 | branches absent | same-result | both server branches need no pilot; false while the local client pilots |
| F13 | 546 | ProcessMoveCommands (strafe) | strafe also requires Inhabited | no test | same-result | as F6 (nested in `#if 1` at 543, not counted) |
| F14 | 614 | ProcessMoveCommands (end) | pitch > 100 on a planet → speed decreased; gravity by state: surfaces removed or electrified → gravity 500/-500/0 and velocity[2] = ±80 (space: by s.number & 3) or 500 and -80 (planet); suspended → 0; speed < speedIdle and upmove <= 0 → gravity (speedIdle - speed)/4 (planet, or space over a landing surface); else 0 | gravity = 0 | PREDICTION-DIFFERENCE | gravity, velocity[2], origin (PM_FlyVehicleMove → PM_StepSlideMove(1) applies ps.gravity, bg_slidemove.cpp:589-590), speed. Situations: a fighter on a planet flying slower than its idle speed (braking to land, just after take-off, hovering); a fighter with a destroyed wing or electrified, spiralling down; a nose-down fighter past 100° on a planet. Computable except FighterIsInSpace: gclient_t::inSpaceIndex (g_local.h:823) is not sent |
| F15 | 780 | FighterDamageRoutine | landing with removed surfaces → G_Damage 99999 (killer from otherKiller/level.time) | nothing | server-only-effect | damage/death |
| F16 | 841 | FighterRollAdjust/YawAdjust/PitchAdjust | `#else` versions (scheme 4 undefined) | same | same-result | |
| F17 | 1085 | ProcessOrientCommands | groundFraction = 0.1 | absent | same-result | used only in F25 |
| F18 | 1091 | ProcessOrientCommands | curTime = level.time | curTime = pm->cmd.serverTime | PREDICTION-DIFFERENCE | vehOrientation (all three), vehicle viewangles, m_ucmd.upmove (zeroed by FighterDamageRoutine, read by ProcessMove → velocity[2]). Uses: hyperspace window L1133-1137 (copies the rider's viewangles, skips the rest), electrifyTime >= curTime at L1151 (damage-routine path), 1205, 1227, 1328, 1385, 1400, m_iDropTime L1140. Situations: the last ticks of the hyperspace window (client leaves up to ~50 ms earlier; on the server ProcessMove's window at L290 uses cmd.serverTime, so the server's two windows disagree); the end of a fighter's electrifyTime (10 s after a surface is destroyed). Computable only approximately: the client knows its command's tick, not the server's `level.time` for the tick that runs it |
| F19 | 1111 | ProcessOrientCommands | `#else`: hyperspace copy of rider viewangles (L1133) | same | same-result | scheme 4 undefined |
| F20 | 1142 | ProcessOrientCommands | nothing (scheme 4 off) | same | same-result | |
| F21 | 1220 | ProcessOrientCommands | nothing | same | same-result | |
| F22 | 1233 | ProcessOrientCommands | `if (BG_UnrestrainedPitchRoll(...))` | same | same-result | |
| F23 | 1281 | ProcessOrientCommands | nothing | same | same-result | |
| F24 | 1301 | ProcessOrientCommands | `#else` roll clamp | same | same-result | |
| F25 | 1367 | ProcessOrientCommands | uninhabited, airborne, not in space, not suspended → upmove 0, pitch += timeMod | nothing | same-result | needs !Inhabited: false while piloted |
| F26 | 1421 | AnimateVehicle / AnimateRiders | AnimateVehicle: m_ulFlags VEH_WINGSOPEN/GEARSOPEN, BG_SetAnim on the vehicle ps (wings/gears open/close), landing sound; AnimateRiders empty | nothing (and no PM_Animate for the vehicle) | PREDICTION-DIFFERENCE | vehicle legsAnim/legsTimer (and torsoAnim/torsoTimer, not sent): the predicted vps keeps the snapshot's animation; it is drawn through BG_PlayerStateToEntityState(&cg.predictedVehicleState) (cg_ents.cpp:3183), so wings/gears animations start one snapshot late. Visual only. Computable: inputs are ps fields, m_LandTrace, m_ulFlags; the hyperspace test uses level.time |
| F27 | 1492 | file scope | nothing | declares AttachRidersGeneric | same-result | |
| F28 | 1498 | G_SetFighterVehicleFunctions | installs AnimateVehicle, AnimateRiders, Board, Eject, Update | nothing (pointers stay null) | server-only-effect | installs the functions of F4 and F26 |
| F29 | 1519 | G_SetFighterVehicleFunctions | nothing: AttachRiders stays g_vehicles.cpp AttachRiders (2204) | AttachRiders = AttachRidersGeneric | server-only-effect | the server's version calls AttachRidersGeneric then G_SetOrigin/link of pilot and old pilot, passengers' and droid's ps.origin (g_vehicles.cpp:1610-1697): nothing extra in the local pilot's ps. Shared part's time difference: section 2, R9 |
| F30 | 1529 | file scope | extern G_AllocateVehicleObject | nothing | same-result | |
| F31 | 1537 | G_CreateFighterNPC | G_AllocateVehicleObject | BG_Alloc if null | same-result | both memset the Vehicle_t (L1547) |

### game/SpeederNPC.cpp (12 blocks)

| # | line | function | server | client | class | fields / situation / computable |
|---|---|---|---|---|---|---|
| S1 | 24 | file scope | includes g_local.h | nothing | same-result | |
| S2 | 32 | file scope | externs | nothing | same-result | |
| S3 | 52 | Update | base Update, then DeathUpdate if m_iDieTime != 0 | nothing | server-only-effect | DeathUpdate here only runs if m_iDieTime became non-zero during a base Update that returned true (base returns false when m_iDieTime != 0 on entry, g_vehicles.cpp:1139-1173); base Update's effects: section 3 |
| S4 | 108 | ProcessMoveCommands | curTime = level.time | curTime = pm->cmd.serverTime | PREDICTION-DIFFERENCE | speed, eFlags EF_JETPACK_ACTIVE, Vehicle_t m_iTurboTime and m_ulFlags VEH_SLIDEBREAKING (→ speed 0, L157), hence velocity/origin. Uses: electrifyTime > curTime (L121 turbo gate, L220-221 speed *= timeMod/60), turbo recharge and start (L124-125), slide-brake start needs curTime > m_iTurboTime (L159), turbo speedMax (L164). Situations: swoop turbo (alt attack with melee or saber off) start, end and recharge; a swoop hit by DEMP2 (electrifyTime = level.time + 3-4 s, g_combat.cpp:3908) at the start/end of the effect; slide-braking right after a turbo. Not computable: m_iTurboTime is not sent, `level.time` of the running tick is not known exactly |
| S5 | 129 | ProcessMoveCommands (turbo start) | G2 bolt of each exhaust at level.time + G_PlayEffectID(iTurboStartFX) | nothing | server-only-effect | the speed jump at L147 is outside the block |
| S6 | 285 | AnimateVehicle | defined, empty | absent | same-result | does nothing |
| S7 | 349 | AnimateRiders | curTime = level.time | curTime = pm->cmd.serverTime | same-result | unreachable (`if (1) return;` at L344) and AnimateRiders is never installed on the client (S9) |
| S8 | 592 | file scope (`#ifndef _GAME`) | nothing | declares AttachRidersGeneric | same-result | |
| S9 | 598 | G_SetSpeederVehicleFunctions | installs AnimateVehicle, AnimateRiders, Update | nothing | PREDICTION-DIFFERENCE | AnimateRiders' body (L300-590) is shared code installed only here: at boarding start it sets the pilot's mount animation (legsAnim/torsoAnim/timers, BG_SetAnim L338) and turns m_iBoarding into BG_GetTime() + 40 % of the animation (L332-333, level.time on the server). The mount animation is set in the same server frame as Board, before any snapshot shows the client piloting, so no difference there; the boarding end is server-only: the client keeps speed 0 (bg_pmove.cpp:9741) until a snapshot clears vehBoarding (speed, origin, vehOrientation, moveDir). Not computable: m_iBoarding's time is not sent |
| S10 | 621 | G_SetSpeederVehicleFunctions (`#ifndef _GAME`) | nothing (shared AttachRiders) | AttachRiders = AttachRidersGeneric | server-only-effect | as F29 |
| S11 | 632 | file scope | extern | nothing | same-result | |
| S12 | 639 | G_CreateSpeederNPC | G_AllocateVehicleObject | BG_Alloc if null | same-result | as F31 |

### game/WalkerNPC.cpp (8 blocks)

| # | line | function | server | client | class | fields / situation / computable |
|---|---|---|---|---|---|---|
| W1 | 24 | file scope | includes g_local.h | nothing | same-result | |
| W2 | 31 | RegisterAssets / Board | RegisterItem(turret); Board: base Board then m_iBoarding = level.time + 1500 (L66) | nothing | PREDICTION-DIFFERENCE | boarding end server-only, as F4: client keeps speed 0 until vehBoarding clears in a snapshot (speed, origin, vehOrientation, moveDir). Situation: the first moves of an AT-ST 1.5 s after boarding. Not computable (time not sent) |
| W3 | 289 | AnimateVehicle | Vehicle_SetAnim(legs: walk/run/stand/walkback by speed and BUTTON_WALKING) | nothing | PREDICTION-DIFFERENCE | vehicle legsAnim/legsTimer, drawn from the predicted vps (cg_ents.cpp:3183): the AT-ST's walk/run/stand animation changes one snapshot late. Visual only. Computable from vps (speed, stats[STAT_HEALTH], m_iVehicleNum) and m_ucmd |
| W4 | 407 | file scope | nothing | declares AttachRidersGeneric | same-result | |
| W5 | 414 | G_SetWalkerVehicleFunctions | installs AnimateVehicle, Board, RegisterAssets | nothing | server-only-effect | installs the functions of W2, W3; Update is the shared base one (g_vehicles.cpp:2200) |
| W6 | 435 | G_SetWalkerVehicleFunctions | nothing | AttachRiders = AttachRidersGeneric | server-only-effect | as F29 |
| W7 | 446 | file scope | extern | nothing | same-result | |
| W8 | 455 | G_CreateWalkerNPC | G_AllocateVehicleObject | BG_Alloc if null | same-result | |

### game/AnimalNPC.cpp (9 blocks)

| # | line | function | server | client | class | fields / situation / computable |
|---|---|---|---|---|---|---|
| A1 | 24 | file scope | includes g_local.h | nothing | same-result | |
| A2 | 30 | DeathUpdate / Update | DeathUpdate: EjectAll at level.time >= m_iDieTime; Update: base Update | nothing | server-only-effect | base Update: section 3 |
| A3 | 122 | ProcessMoveCommands | curTime = level.time | curTime = pm->cmd.serverTime | PREDICTION-DIFFERENCE | speed; m_iTurboTime. Uses: turbo recharge/start (L138-140), turbo speedMax (L144), walk clamp only after turbo (L205). Situation: tauntaun turbo (alt attack) start, end, recharge; walking button at the end of a turbo. Not computable: m_iTurboTime not sent, level.time of the tick not known exactly |
| A4 | 318 | AnimateVehicle / AnimateRiders | AnimateVehicle: vehicle legs (buck, mount, walk/run/turbo/idle), VEH_BUCKING, m_iBoarding = level.time + 70 % of the mount animation, cleared at <= level.time; AnimateRiders: every think, Vehicle_SetAnim(pilot, BOTH, ...) by weapon, attack, turbo (level.time < m_iTurboTime), walk/run, VEH_SABERINLEFTHAND | nothing | PREDICTION-DIFFERENCE | pilot legsAnim, torsoAnim, legsTimer, torsoTimer (overriding what the pilot's own Pmove set, PM_VehicleWeaponAnimate bg_pmove.cpp:9862); vehicle legsAnim/legsTimer; boarding end (speed, origin, vehOrientation, moveDir until vehBoarding clears). Situation: riding a tauntaun while attacking, turboing, walking/running; the first moves after mounting. Animations computable from ps + m_ucmd except the turbo window (level.time, m_iTurboTime); boarding end not (time not sent) |
| A5 | 598 | file scope | nothing | declares AttachRidersGeneric | same-result | |
| A6 | 605 | G_SetAnimalVehicleFunctions | installs AnimateVehicle, AnimateRiders, DeathUpdate, Update | nothing | server-only-effect | installs the functions of A2, A4 |
| A7 | 626 | G_SetAnimalVehicleFunctions | nothing | AttachRiders = AttachRidersGeneric | server-only-effect | as F29 |
| A8 | 635 | file scope | extern | nothing | same-result | |
| A9 | 644 | G_CreateAnimalNPC | G_AllocateVehicleObject | BG_Alloc if null | same-result | |

### game/bg_vehicleLoad.cpp (28 blocks; ui = `UI_BUILD`)

| # | line | function | server | client (cgame; ui) | class | notes |
|---|---|---|---|---|---|---|
| L1 | 31 | file scope | g_local.h | cg_local.h; ui_local.h | same-result | |
| L2 | 54 | file scope | extern G_Set*VehicleFunctions | same; ui none | same-result | |
| L3 | 191 | BG_ParseVehWeaponParm VF_MODEL | G_ModelIndex | R_RegisterModel | loading-only | |
| L4 | 198 | VF_MODEL_CLIENT | G_ModelIndex | R_RegisterModel | loading-only | iModel |
| L5 | 205 | VF_EFFECT | nothing (commented) | FX_RegisterEffect; ui nothing | loading-only | |
| L6 | 212 | VF_EFFECT_CLIENT | nothing | FX_RegisterEffect; ui nothing | loading-only | iMuzzleFX, iShotFX, iImpactFX |
| L7 | 219 | VF_SHADER | nothing | `#elif CGAME`: CGAME is never defined, so nothing; ui R_RegisterShaderNoMip | loading-only | latent bug: the cgame never registers a vehicle weapon's g2MarkShader, so cg_event.cpp:1038-1039 always falls back to the default mark (drawing only) |
| L8 | 226 | VF_SHADER_NOMIP | nothing | R_RegisterShaderNoMip | loading-only | |
| L9 | 231 | VF_SOUND | G_SoundIndex | sound->Register | loading-only | |
| L10 | 238 | VF_SOUND_CLIENT | nothing | sound->Register | loading-only | iLoopSound |
| L11 | 318 | VEH_LoadVehWeapon | nothing | registers 5 lock sounds | loading-only | |
| L12 | 593 | BG_SetSharedVehicleFunctions | G_SetSharedVehicleFunctions: Update, Board, Eject, EjectAll, Animate, UpdateRider, AttachRiders, Ghost, UnGhost, Inhabited, DeathUpdate, ... (g_vehicles.cpp:2184-2208) | nothing | server-only-effect | what makes the server run the functions of section 3; on the client every pointer but ProcessMove/ProcessOrient/AttachRiders stays null (vehicleInfo zeroed at L618-620, L919) and shared code only calls Inhabited inside `_GAME` blocks |
| L13 | 598 | BG_SetSharedVehicleFunctions | per-type setter | same; ui none | same-result | |
| L14 | 800 | BG_ParseVehicleParm VF_MODEL | G_ModelIndex | R_RegisterModel | loading-only | |
| L15 | 807 | VF_MODEL_CLIENT | nothing | R_RegisterModel | loading-only | |
| L16 | 814 | VF_EFFECT | G_EffectIndex | FX_RegisterEffect; ui nothing | loading-only | iTurboStartFX, iExplodeFX: both non-zero when set; S5's loop only gates server FX |
| L17 | 821 | VF_EFFECT_CLIENT | nothing (commented) | FX_RegisterEffect | loading-only | the server's iWakeFX and iImpactFX stay 0, so the `_GAME` effect calls gated on them (bg_pmove.cpp:677-681, 731-733, bg_slidemove.cpp:401-404) never fire on the server; no ps effect |
| L18 | 828 | VF_SHADER | nothing | cgame R_RegisterShader; ui R_RegisterShaderNoMip | loading-only | shieldShaderHandle |
| L19 | 835 | VF_SHADER_NOMIP | nothing | R_RegisterShaderNoMip | loading-only | HUD icons |
| L20 | 840 | VF_SOUND | G_SoundIndex | sound->Register | loading-only | sound* fields (index on the server, handle on the client); only used for sounds |
| L21 | 847 | VF_SOUND_CLIENT | nothing | sound->Register | loading-only | soundHyper (used by F9) |
| L22 | 1094 | VEH_LoadVehicle | modelIndex = G_ModelIndex | R_RegisterModel | loading-only | not read by predicted code |
| L23 | 1101 | VEH_LoadVehicle | nothing | R_RegisterSkin | loading-only | |
| L24 | 1112 | VEH_LoadVehicle | G_EffectIndex(explosion mark) | FX_RegisterEffect; ui nothing | loading-only | |
| L25 | 1119 | VEH_LoadVehicle | G_SoundIndex(fire) | sound->Register | loading-only | |
| L26 | 1127 | VEH_LoadVehicle | G_EffectIndex(swoop dust) | FX_RegisterEffect; ui nothing | loading-only | |
| L27 | 1134 | VEH_LoadVehicle | precache 2 effects, 1 sound | precache radar shaders, sounds, effects; ui nothing | loading-only | |
| L28 | 1359 | AttachRidersGeneric | defined | same code; ui absent | same-result | identical code; its BG_GetTime() differs: R9 |

### game/bg_vehicles.h

No block in scope: the only conditionals are `__GNUC__` (485, 634) around the Vehicle_s struct/typedef.

### game/bg_saga.cpp (6 blocks)

| # | line | function | server | client (cgame; ui) | class | notes |
|---|---|---|---|---|---|---|
| G1 | 38 | file scope | g_local.h | cg_local.h; ui_local.h | same-result | |
| G2 | 827 | BG_SiegeParseClassFile (uishader) | uiPortraitShader 0, portrait cleared | same; ui registers and copies | loading-only | |
| G3 | 844 | BG_SiegeParseClassFile (class_shader) | classShader 0, always derives playerClass from the shader name | registers the shader; derives playerClass only if it registered | loading-only | a missing shader leaves playerClass unset on the cgame/ui; playerClass is only read by siege class lookups (bg_saga.cpp:926-995, g_saga.cpp:689), not by movement |
| G4 | 847 | (nested in G3) | n/a | cgame and ui both R_RegisterShaderNoMip | loading-only | |
| G5 | 1088 | BG_SiegeParseTeamFile | friendlyShader 0 | cgame registers FriendlyShader; ui 0 | loading-only | |
| G6 | 1168 | BG_PrecacheSabersForSiegeTeam | defined | defined; ui absent | loading-only | precache |

### game/bg_saberLoad.cpp (16 blocks)

| # | line | function | server | client (cgame; ui) | class | notes |
|---|---|---|---|---|---|---|
| B1 | 32 | file scope | g_local.h | cg_local.h; ui_local.h | same-result | |
| B2 | 42 | BG_SoundIndex | G_SoundIndex | sound->Register | loading-only | |
| B3-B14 | 1402, 1415, 1584, 1595, 1606, 1617, 1679, 1692, 1861, 1872, 1883, 1894 | Saber_Parse{G2MarksShader, G2WeaponMarkShader, BlockEffect, HitPersonEffect, HitOtherEffect, BladeEffect} and their "2" forms | SkipRestOfLine | cgame registers the shader/effect (no SkipRestOfLine); ui SkipRestOfLine | loading-only | the cgame does not skip the rest of the line after the value: identical data unless a .sab line carries extra tokens |
| B15 | 2388 | WP_SaberLoadParms | ERR_DROP | cgame ERR_DROP; ui ERR_FATAL | loading-only | error level only |
| B16 | 2413 | WP_IsSaberTwoHanded ... hilt lists | absent | cgame absent; ui defined | loading-only | |

### Counts

| file | same-result | server-only-effect | client-only-effect | PREDICTION-DIFFERENCE | loading-only | unclear | total |
|---|---|---|---|---|---|---|---|
| FighterNPC.cpp | 20 | 6 | 1 | 4 | 0 | 0 | 31 |
| SpeederNPC.cpp | 7 | 3 | 0 | 2 | 0 | 0 | 12 |
| WalkerNPC.cpp | 4 | 2 | 0 | 2 | 0 | 0 | 8 |
| AnimalNPC.cpp | 4 | 3 | 0 | 2 | 0 | 0 | 9 |
| bg_vehicleLoad.cpp | 4 | 1 | 0 | 0 | 23 | 0 | 28 |
| bg_vehicles.h | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| bg_saga.cpp | 1 | 0 | 0 | 0 | 5 | 0 | 6 |
| bg_saberLoad.cpp | 1 | 0 | 0 | 0 | 15 | 0 | 16 |

## 2. Run-time differences outside the blocks (these files)

| # | where | difference | consequence for prediction |
|---|---|---|---|
| R1 | FighterNPC.cpp:49-113 (BG_FighterUpdate), trace at L109 | arguments per caller: server FighterNPC.cpp:121-122 (r.mins/maxs, g_gravity.value, G_VehicleTrace = trap->Trace, g_vehicles.cpp:49-53); client bg_pmove.cpp:9700 (pm->mins/maxs = DecodeSolidBox(s.solid), cg_predict.cpp:1838; pilot ps.gravity; CG_Trace over the snapshot's entities, cg_predict.cpp:338-341, 1843); client skips it while vps.vehBoarding (bg_pmove.cpp:9697) | m_LandTrace (fraction, plane normal) differs near entities or with a box s.solid cannot carry → speed, velocity[2], vehOrientation pitch, hackingTime (see F4) |
| R2 | FighterNPC.cpp:322, 1140 (m_iDropTime) | set only by the server's Board when a pilot boards a SUSPENDED fighter (g_vehicles.cpp:332-334, level.time + fly_sound_debounce_time); the client's copy stays 0 (memset L1547) | while the server drops the fighter (speed 0, gravity 800, yaw only), the client predicts normal flight: speed, gravity, velocity, origin, vehOrientation. Not sent |
| R3 | m_iTurboTime: FighterNPC.cpp:376-377, 388; SpeederNPC.cpp:124-125, 159, 164; AnimalNPC.cpp:138-139, 144, 205 | not sent; the client's copy is written by its own prediction and not restored when the commands are replayed from a new snapshot | the instant jump to turboSpeed (SpeederNPC.cpp:147, AnimalNPC.cpp:140) happens only the first time the command is predicted: a replay from a snapshot taken before the server ran that command finds m_iTurboTime already set (recharge test false) and only accelerates, so the predicted speed is too low until the snapshot after the turbo; a turbo predicted but not run by the server (or the reverse) is never corrected. The HUD reads it against cg.time (cg_draw.cpp:1941, 2037) |
| R4 | m_ulFlags: VEH_SLIDEBREAKING SpeederNPC.cpp:153-162; VEH_FLYING bg_pmove.cpp:745-752; VEH_SABERINLEFTHAND | not sent, not restored on replay (same mechanism as R3) | a slide-brake flag set by a later command stays set when earlier commands are replayed → speed 0 (SpeederNPC.cpp:157) too early. Situation: hard braking while leaning more than 25° on a swoop. Fighter VEH_WINGSOPEN/GEARSOPEN are set only by the server (F26) and are not read by shared code (bg_slidemove.cpp:137-141 is commented out) |
| R5 | m_vFullAngleVelocity: FighterNPC.cpp:1173-1198 | written by impacts in bg_slidemove.cpp:283-299 (own, both sides) and 359-375 (when another vehicle's Pmove hits this one: server only, the client runs only its own Pmoves); not sent, not restored on replay | vehOrientation after collisions (fighter knocked by another ship) |
| R6 | m_iBoarding: SpeederNPC.cpp:308-341 | server: negative codes, then a time (level.time / BG_GetTime based); client: vps.vehBoarding bool each command (cg_predict.cpp:1862) | boarding end (F4, W2, S9, A4) |
| R7 | m_ucmd (read at SpeederNPC.cpp:115-116, AnimalNPC.cpp:137, 205, WalkerNPC.cpp:155, FighterNPC.cpp:681-708 and forward/right/upmove everywhere) | server: pilot's pers.cmd with the TALK forcing (g_active.cpp:1718-1724), BUTTON_TALK stripped (g_vehicles.cpp:1276), zeroed during boarding (1339-1342), serverTime rewritten when > 2 s stale (g_active.cpp:2659-2660); client: GetUserCmd + same TALK forcing (cg_predict.cpp:1805-1812) | same values in these files' reads (none reads BUTTON_TALK; boarding is not predicted). Related, outside these files: the server's vehicle Pmove command has rightmove = upmove = 0 and only ATTACK/ALT_ATTACK buttons (g_active.cpp:2665-2675); the client's has the full command (cg_predict.cpp:1816, zeroing commented out at 1817-1820) |
| R8 | rider lookup FighterNPC.cpp:1099-1100, WalkerNPC.cpp:240-241, AnimalNPC.cpp:236-237 (parent->s.owner); pilot SpeederNPC.cpp:90, 122-123 (m_pPilot) | server: s.owner synced from r.ownerNum (g_vehicles.cpp:1126-1128), m_pPilot from Board; client: the vehicle entity's snapshot owner, m_pPilot = cg_entities[owner] (cg_players.cpp:7601) and = self (bg_pmove.cpp:9707), the pilot's playerState = &cg.predictedPlayerState (cg_predict.cpp:1858) | same pilot and same ps order (pilot Pmove then vehicle Pmove on both, cg_predict.cpp:1789/1864 vs g_active.cpp:3094) |
| R9 | bg_vehicleLoad.cpp:1371-1380 (AttachRidersGeneric) | bolt matrix at BG_GetTime(): server level.time (g_main.cpp:2700-2703), client cg.time (cg_main.cpp:402-405), the same cg.time for every replayed command; each side evaluates its own Ghoul2 instance, animated differently (server: Vehicle_SetAnim/BG_SetAnim; client: cgame's animation of the vehicle entity) | the pilot's ps.origin (the *driver bolt) differs when the bolt moves with the vehicle's animation: tauntaun running or bucking, AT-ST walking. Not computable: needs the tick's level.time and the server's Ghoul2 animation start times |
| R10 | m_vOrientation pointer | client: cg.predictedVehicleState.vehOrientation during prediction (cg_predict.cpp:1800), cgSendPS otherwise (cg_predict.cpp:1952, cg_players.cpp:6322), lerpAngles briefly (cg_predict.cpp:226-229, cg_players.cpp:6749-6753); server: the vehicle's ps.vehOrientation (NPC_spawn.cpp:1341) | none: vehOrientation is in the snapshot and the replay starts from it |
| R11 | m_pParentEntity / bgEntity_t | server gentity_t (NPC_spawn.cpp:1344), client centity_t (cg_players.cpp:6324, 7602); parent->playerState = client->ps vs &cg.predictedVehicleState (cg_predict.cpp:1859); gentity_t casts only inside `_GAME` blocks | none outside the blocks |
| R12 | random draws | none live in these files (FighterNPC.cpp:1346-1354, WalkerNPC.cpp:386, AnimalNPC.cpp:573 are comments); server-only Q_irand in g_vehicles.cpp:1380-1397 (shift sound debounce) | none on ps; it consumes the server's random sequence only |
| R13 | time reads | cmd.serverTime on both: FighterNPC.cpp:286 (ProcessMove), SpeederNPC.cpp:275-276, WalkerNPC.cpp:150, m_ucmd.serverTime FighterNPC.cpp:681-708; level.time vs cmd.serverTime: FighterNPC.cpp:1092/1095, SpeederNPC.cpp:109/112, AnimalNPC.cpp:123/126; level.time in server-only code: FighterNPC.cpp:140, 784, 1430, WalkerNPC.cpp:66, AnimalNPC.cpp:46, 381, 394, 409, 464, SpeederNPC.cpp:139; BG_GetTime: SpeederNPC.cpp:333 (server only, S9), bg_vehicleLoad.cpp:1378 (both, R9) | see F18, S4, A3, R9 |

## 3. Server-only vehicle functions run per think, and the predicted fields they change

| function | where | changes in predicted pilot/vehicle ps (client lacks it) |
|---|---|---|
| base Update | g_vehicles.cpp:1058-1449 (all types: Fighter L118 via BG_FighterUpdate, Speeder L54, Animal L96 wrap it; walkers use it directly) | yes: (a) boarding (1230-1244, 1337-1343): ProcessOrient/ProcessMove still run with a zeroed command and the pilot's viewangles = m_vOrientation, while the client sets speed 0 and does not run them (bg_pmove.cpp:9740-9745); boarding ends at a server time the client does not have (vehBoarding bool only) → vehicle speed, origin, vehOrientation, moveDir; (b) dying (m_iDieTime != 0, 1139-1173): SetClientViewAngle(pilot, full m_vOrientation) → pilot viewangles/delta_angles take the vehicle's pitch and roll, the client keeps the pilot's own angles; then DeathUpdate; (c) after ProcessOrient (1351-1359): vehicle viewangles via SetClientViewAngle (delta from pers.cmd = m_ucmd), pilot viewangles (pilot pitch/yaw, vehicle roll) only when !BG_UnrestrainedPitchRoll; the client sets the pilot's always (bg_pmove.cpp:9716-9719) — unclear whether PM_VehicleViewAngles (bg_pmove.cpp:9678) makes these equal with bg_fighterAltControl on; decided by comparing the pilot's viewangles/delta_angles in a fighter with bg_fighterAltControl 1; (d) ammo recharge (1081-1111) → vehicle ammo[]; shield recharge (1113-1124) → stats[STAT_ARMOR], activeForcePass: HUD values (cg_draw.cpp:1730, 1785) one snapshot late; (e) weapon link toggle (1294-1327) → vehWeaponsLinked; (f) surfDestruction (1412-1438): G_VehicleDamageBoxSizing (r.mins/maxs, reaches the client through s.solid), G_Damage every think → stats[STAT_HEALTH], vehSurfaces; (g) ejects dead/disconnected riders; VEH_TurretThink |
| BG_FighterUpdate (server call) | FighterNPC.cpp:121-122 | m_LandTrace from other inputs (R1); Ghost → pilot ps.eFlags EF_NODRAW (carried by snapshots, F3) |
| Animate → AnimateVehicle | g_vehicles.cpp:142-153; FighterNPC.cpp:1424, WalkerNPC.cpp:291, AnimalNPC.cpp:319 (Speeder empty) | vehicle legsAnim/legsTimer (and torso), m_ulFlags, m_iBoarding end (animal): F26, W3, A4 |
| Animate → AnimateRiders | AnimalNPC.cpp:434 (every think), SpeederNPC.cpp:300 (boarding start only), Fighter empty | animal: pilot legsAnim/torsoAnim/timers every think (A4); speeder: mount animation and boarding end (S9) |
| UpdateRider | g_vehicles.cpp:1452-1604, per rider each think | pilot rocketLockIndex/Time/TargetTime copied from the vehicle (1463-1467); exits the client does not predict: USE on non-speeders, roll-off (upmove < 0), jump-off (upmove > 0 on speeders/animals) → Eject, pilot velocity, weaponTime, forceJumpZStart, anims, EV_ROLL/EV_JUMP, m_iBoarding = level.time + dismount anim; the client keeps predicting the pilot on the vehicle until a snapshot shows m_iVehicleNum 0 |
| AttachRiders (server version) | g_vehicles.cpp:1610-1697 | pilot ps.origin through the shared AttachRidersGeneric (R9); the rest (G_SetOrigin, passengers, droid) outside the local pilot's ps |
| Ghost / UnGhost | g_vehicles.cpp:1700-1737 | rider ps.eFlags EF_NODRAW (snapshot-carried) |
| Board / Eject / EjectAll | g_vehicles.cpp:263-425, 548-797, 799; Fighter/Walker Board wrappers | transitions, not predicted: pilot m_iVehicleNum, generic1, viewangles (SetClientViewAngle without roll, 420-422), origin/velocity on eject, vehicle speed 0 and loopSound, m_iBoarding timers, m_iDropTime (R2) |
| StartDeathDelay / DeathUpdate | g_vehicles.cpp:865-955, AnimalNPC.cpp:44 | m_iDieTime (drives (b) above), loopSound, eject, damage, explosion |
| G_FlyVehicleDestroySurface / G_SetVehDamageFlags / G_VehUpdateShields | g_vehicles.cpp:2004-2085, 1885-1950, 2148-2157 | m_iRemovedSurfaces (client takes vehSurfaces from the snapshot, cg_predict.cpp:1803), electrifyTime = level.time + 10000 (2082), brokenLimbs (read by FighterNPC.cpp:418-423, 680-708), activeForcePass: all snapshot-carried, applied by the client only from the next snapshot |
