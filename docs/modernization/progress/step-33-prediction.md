# Step 33: the client's prediction and interpolation reviewed again

Plan step 33 ([../PLAN.md](../PLAN.md)): the client's side read again whole, as the server computes it (the local player's prediction, the interpolation and extrapolation of the other players and entities, the client's traces, the clocks, the vehicles), every difference from the server's result listed, measured, shown before and after, and removed where the client has the data. This page holds the step's decisions, its parts, how it is measured and how to resume. The survey and its sources are in [../surveys/client-prediction.md](../surveys/client-prediction.md).

What earlier steps did on the client, not redone here: step 14's part 6 (the other players interpolated only) and part 10 (the review of the prediction: `predictmiss`, the movers at the server's 20 Hz instant, the unsent fields carried over a snapshot, the prediction from the newest snapshot, the commands made at the tick's start; [step-14-fixed-tick.md](step-14-fixed-tick.md) sections 13 and 14), its part 11 (the drawn delay of the other players kept as it is, section 17); step 24's part 6 (the client's clipping of the entities by the server's rules, decisions 77 to 80) and part 7 (the cgame's Ghoul2 test the server's, decision 81; [step-24-collision.md](step-24-collision.md) sections 2.7 and 12).

## 1. Parts

| part | what | state |
|---|---|---|
| 0 | the survey with sources; the inventory (every client function that computes again what the server computes, every `_GAME`/`_CGAME` block of the shared code classed as intended, a difference or a defect); the measuring tools (what the client draws of the others against the server's state, a latency simulator); the starting measure; the decisions | ✅ done (8 December 2026): decisions 7 to 10, the VM validations ALL OK, `golden: SAME` |
| 1 | the local player's prediction: the movement code's inputs, the player state, the predicted events, the animations, the correction of an error (`cg.predictedError`) | ⏳ planned |
| 2 | the movers and the vehicles | ⏳ planned |
| 3 | the other entities: their places, angles, trajectories by type, the missiles, the events' entities, a missing snapshot | ⏳ planned |
| 4 | the other players: their animations, the legs' and torso's yaw, the saber's blade as drawn against the server's pose; step 24's decisions 115 and 116 | ⏳ planned |
| 5 | the clocks and the delays (the decisions of 14 and 15 November 2026 kept unless a new fact is measured: whole milliseconds, the drawn delay not equalised) | ⏳ planned |
| 6 | the single player (Jedi Academy and Jedi Outcast: the same prediction through `Pmove` in the cgame, a server at 20 Hz), with the same tools | ⏳ planned |
| 7 | the audit | ⏳ planned |
| 8 | the step's end | ⏳ planned |

The order of parts 1 to 6 is 1, 4, 3, 2, 5, 6 since part 0's end (decision 9). Each part ends with its checks (the scenarios, the tick, the VM validations) before the next starts.

## 2. The decisions (8 December 2026)

The method, for every part: a difference found is reproduced and measured first, with an example in game before and after; its fix is built behind a switch and measured again; the original is kept until it is decided; nothing is guessed; a change that does not measure better is removed. Precision, reactivity and equality between players first.

1. **A survey with sources** of what recent games do for the prediction, the reconciliation, the interpolation's buffer, the extrapolation, the animations' synchronisation and what the attacker sees, from primary sources only, in its own file ([../surveys/client-prediction.md](../surveys/client-prediction.md)), as step 24's.
2. **The parts of section 1.**
3. **A tool that measures what the client draws of the others**, kept as `predictmiss` is: the server writes at each tick, under a debug setting, the state of each player and entity (origin, angles, animations and their frames, the legs' and torso's yaw, the blade's points); the cgame writes what it would draw at the same server times; a script in [../tools/predict/](../tools/predict/) compares them. Debug code in the game and the cgame, nothing on the network.
4. **A latency simulator in the engine**, beside `net_dropsim`: the packets held a number of milliseconds, with an optional jitter, so that scripted sessions on this machine (a local server, a silent client, bots, movers, vehicles) run at 20, 50 and 100 ms reproducibly; a session played by hand on the VPS at the end (plan step 33's check).
5. **The data the client lacks** (the unsent fields and the force power levels the movement code reads, decided on 14 November 2026 for plan step 13's format change, and those the inventory finds): listed and measured here, added to the format with plan step 13.
6. **The single player a part of its own** (part 6), after part 5, with the same tools.

Decided at part 0's end (8 December 2026), after its measures (sections 4 and 5):

7. **The players and NPCs clipped where the newest snapshot has them** while the movement is predicted (section 4.1), with the entity's box from the same snapshot (finding 2 of section 5.3), in part 1.
8. **The paired A/B kept as a tool** for the step's parts (`cg_predictShadow`: the candidate rules of each part in the second prediction), decided again at the audit (part 7).
9. **The parts in the order 1, 4, 3, 2, 5, 6**: the drawn blades' distance to the server's is the largest difference measured (section 4), so the other players' poses come right after the local player.
10. **The drawn delay of the other players measured again in part 5** with a delay defined in time, as every surveyed engine but VALORANT defines it ([../surveys/client-prediction.md](../surveys/client-prediction.md) section 1), then decided again (it was kept depending on the frame rate on 15 November 2026).

## 3. The measuring tools (part 0, 8 December 2026)

- **The latency simulator**: `net_delaysim` (milliseconds each loopback packet takes, each way) and `net_jittersim` (up to that many more at random, from a stream of its own so that the engine's draws stay as they are; the order kept), in `src/codemp/qcommon/net_chan.cpp`. A delayed packet is dated when its delay ends, as the receive thread dates a datagram, so the clocks (the input margin, the command clock) see a real latency; the loopback's ring holds 64 packets instead of 16 (the packets in flight). Off by default, and then nothing changes. A listen server only: a datagram over UDP is not delayed (no measure needs it; a real network is the VPS).
- **`predictmiss`** (step 14 part 10) also compares the first prediction of each tick, the one made from the oldest snapshot, which the player saw first: its error is that of the whole horizon of the prediction (6 ticks at 50 ms of round trip), where the last prediction of a tick starts a single tick from the server's state since a snapshot comes at every tick. The position misses of both are sorted by cause as before.
- **`posetruth`** (a server command, `src/codemp/game/w_saber.cpp`) writes at each tick the pose the server gives each player and NPC for its saber's traces (`WP_SaberPose`): its origin, view angles, animations and their frames, the legs' and torso's turns, each blade's sample. **`posedrawn`** (a cgame command, `src/codemp/cgame/cg_players.cpp`) writes the same for every other player and NPC as each frame draws it. [../tools/predict/pose_cmp.py](../tools/predict/pose_cmp.py) compares a drawn frame with the server's two ticks around its time interpolated (the server's own model of the blade between its samples), and finds the shift of the drawn times that fits best (a drawn blade late or ahead).
- **[../tools/predict/prediction_session.sh](../tools/predict/prediction_session.sh)**: a listen server with saber bots (sabers and force jump only, no saber locks, as the bots' games of `gamestats`), the player running, strafing, jumping, turning and attacking among them, the client silent and its window not taking the focus; the three files over the scripted part; the delay, the jitter, the frame rate, the length, the map, the bots and more settings as arguments. 40 s of play take 55 s.
- **The paired A/B** (kept for the step, decision 8): a second prediction of each frame from the same snapshot with the same commands and the candidate rules on (`cg_predictShadow`), its states kept apart and compared with the server's on the same ticks by `predictmiss`. Two sessions in real time do not play the same game: four runs of the same build on `mp/duel1` gave 0 to 45 ticks of contact misses of the first prediction, which hides any small difference; the paired measure has no such noise. Its limits: it does not run while the player is on a vehicle (the vehicle's state, `Vehicle_t`, lives outside the player state and is not put back), and the second prediction touches the triggers again (the jump pads move it as the first; an item the first prediction picked up is not picked up again). Its code and the candidate rules' switches are marked `TMP33` (`src/codemp/cgame/cg_predict.cpp`, `cg_xcvar.h`).
- The sessions' files (`predictmiss.txt`, `posetruth.txt`, `posedrawn.txt`) are not kept: the numbers are in section 4. A session plays in real time, so running it again gives another game, the same within the noise above.
- Found on the way: a `wait` of the command buffer counts half frames on a client, which runs the buffer twice per frame (`Com_Frame`, before the server's frame and before the client's), as Quake 3 did; the session script counts with it, the engine is unchanged.

## 4. The starting measure (8 December 2026, clang, this machine)

Sessions of `prediction_session.sh`, 25 ms each way (50 ms of round trip), 125 frames per second unless said:

| session | ticks compared | horizon (ticks) | position misses of the last prediction (ticks, mean, largest, units) | of the first prediction |
|---|---|---|---|---|
| `mp/ffa3`, 8 bots, 20 s | 1,909 | 6.00 | none | none |
| `mp/duel1`, 4 bots, 40 s | 3,816 | 6.00 | 188 in contact with an entity, 0.08, 1.72 | 255 in contact, 0.99, 10.54 |

The poses drawn against the server's (the same two sessions; frames of the other players and their blades):

| quantity | `mp/ffa3` (8,180 frames) | `mp/duel1` (19,060 frames) |
|---|---|---|
| origin | median 0.000, p99 0.001 (largest: a respawn) | the same |
| view angles | median 0.000, p99 0.001 degree | the same |
| legs' yaw | p95 2.2, p99 7.8 degrees | p95 2.6, p99 8.8 |
| torso's yaw, pitch | p99 0.005, 0.38 degree | p99 0.005, 0.56 |
| legs' frame | p95 0.24, p99 1.04 frames | p95 0.24, p99 0.24 |
| torso's frame | p95 5.4, p99 14.8 frames | p95 4.0, p99 16.0 |
| blade's base (10,340 and 22,262 frames) | mean 1.33, p95 3.7, p99 8.3 units | mean 1.21, p95 3.2, p99 7.9 |
| blade's tip at 40 units | mean 3.28, p95 9.9, p99 29.5 units | mean 2.99, p95 7.7, p99 28.0 |
| best shift of the drawn times | -2 ms | -2 ms |

What it says: the other players are drawn where the server has them, to the thousandth of a unit; their blades are not where the server's are, by 8 units at the tip in one frame of twenty and 28 in one of a hundred, and not from a delay (the best shift is 2 ms): the pose differs. The torso's frame differs most in the run with a saber (`BOTH_RUN2`, the legs and the torso in the same animation): 692 of 2,904 frames more than a frame off, 2.83 frames on average. Part 4's subject.

### 4.1 The first finding measured: the other players where the newest snapshot has them

The candidate: while the movement is predicted, the players and NPCs are clipped where the snapshot the prediction starts from has them (`pos.trBase`), the newest known, in place of where the last frame drew them. Paired measure, `mp/duel1`, 4 bots, 40 s, the position misses in contact with an entity, before and after on the same ticks (ticks, mean, largest, units):

| frames per second, delay each way | horizon | last prediction, before | after | first prediction, before | after |
|---|---|---|---|---|---|
| 125, 25 ms (two runs) | 6.0 | 26, 1.07, 2.04; 90, 0.05, 2.30 | 29, 0.24, 0.69; 82, 0.03, 0.86 | 39, 6.12, 11.91; 121, 0.78, 6.07 | 39, 1.62, 3.10; 113, 0.57, 5.29 |
| 100, 25 ms | 5.2 | 185, 0.25, 2.10 | 167, 0.07, 1.02 | 229, 1.24, 10.66 | 220, 0.74, 6.27 |
| 333, 25 ms | 6.0 | 22, 0.27, 1.30 | 22, 0.12, 0.76 | 35, 2.83, 7.17 | 32, 2.11, 5.00 |
| 125, 50 ms | 11.0 | 18, 0.48, 3.18 | 13, 0.24, 0.58 | 53, 2.70, 14.73 | 50, 2.49, 12.82 |

Better in every session, at every frame rate: the largest error of what the player saw falls by 13 to 74 %, its mean by 8 to 74 %. What is left is the others' movement during the horizon, which the client does not know (nothing guessed).

## 5. The inventory (part 0, 8 December 2026)

### 5.1 The client's functions that compute again what the server computes

| part | functions (`src/codemp/`) | read in part 0 |
|---|---|---|
| 1 | `CG_PredictPlayerState`, `CG_PreparePmove`, `CG_CarryUnsentFields`, `CG_InterpolateTicks`, `CG_TouchTriggerPrediction` and `CG_TouchItem`, the traces (`CG_BuildSolidList`, `CG_EntityClipModel`, `CG_ClipMoveToEntities`, `CG_PointContents`), the other players' states given to the movement code (`cgSendPS`) (`cgame/cg_predict.cpp`); the error's decay (`cgame/cg_view.cpp`); the predicted events (`cgame/cg_playerstate.cpp`); the shared movement code's blocks (section 5.2); what the server does around its movement step (`ClientThink_real`, `game/g_active.cpp`) | `cg_predict.cpp` whole; `ClientThink_real` whole |
| 2 | the vehicle's prediction (`CG_PredictPlayerState`, `CG_InterpolateVehiclePlayerState`), the vehicles' shared code (section 5.2), the movers (`CG_MoverTime`, `CG_AdjustPositionForMover`, `CG_CarryWithMover`, `CG_MoverMove`) | the vehicles' blocks; the movers' functions |
| 3 | the snapshots' transition (`cgame/cg_snapshot.cpp`), the entities' places (`CG_CalcEntityLerpPositions`, `CG_InterpolateEntityPosition`), the missiles, movers, items and events' entities as drawn (`cgame/cg_ents.cpp`, `cgame/cg_event.cpp`) | `cg_snapshot.cpp` whole; the places' functions |
| 4 | the other players' animations (`CG_PlayerAnimation`, `CG_RunLerpFrame`, `CG_SetLerpFrameAnimation`), their legs' and torso's turns (`CG_G2PlayerAngles` through `BG_G2PlayerAngles`), the blades (`CG_AddSaberBlade`), the thrown saber (`cgame/cg_players.cpp`), against the server's pose (`WP_SaberPose`, `game/w_saber.cpp`); step 24's decisions 115 and 116 | the animations' start and the turns' call |
| 5 | the clocks (`CL_SetCGameTime`, `CL_AdjustTimeDelta`, `client/cl_cgame.cpp`), the commands (`CL_CreateNewCommands`, `CL_InputTick`, `client/cl_input.cpp`), `cg.time` | not read again (step 14 part 10 read them) |
| 6 | the single player's `cgame/cg_predict.cpp` and its entities' places (`src/code`, `src/codeJK2`) | not read |

### 5.2 The shared code's blocks

The blocks of the shared code that compile differently for the server's game module and the cgame, read and classed one by one: [../surveys/client-prediction/03-shared-blocks.md](../surveys/client-prediction/03-shared-blocks.md) (the movement code, 71 blocks: 37 the same result, 16 with an effect on the server only, 4 on the client only, 14 that can predict another state) and [../surveys/client-prediction/04-vehicle-blocks.md](../surveys/client-prediction/04-vehicle-blocks.md) (the vehicles and the loaders, 110 blocks: 41 the same, 15 on the server only, 1 on the client only, 10 that can predict another state, 43 loading the same data). The macros `CGAME`, `QAGAME`, `_UI`, `_JK2MP` and `VEH_CONTROL_SCHEME_4` are defined nowhere: their blocks compile one branch on both sides.

Those whose data the client has, checked again in the code (8 December 2026):

| where | the server | the client |
|---|---|---|
| `game/bg_saber.cpp`, `PM_SaberLockResultAnim` | the winner's and the loser's animations each on its own player | both on the local player (`PM_SetAnim` on `pm->ps` for the opponent too): at the end of a saber lock where one side has two sabers or a staff, the local player is predicted in the loser's animation |
| `game/bg_saber.cpp`, `PM_SaberLockBreak` | whether the break is a super break, drawn by `Q_irand` from the game's stream | drawn from the cgame's stream: the two can differ whenever the threshold falls within the draw's range |
| `game/bg_pmove.cpp`, the saber spinning in the air with the jetpack | `Q_irand(-100, 100)` added to the horizontal velocity | another draw |
| `game/bg_slidemove.cpp`, `PM_VehicleImpact`, two fighters | turns away from the other fighter's current origin (`r.currentOrigin`) | from `s.origin`, an NPC's spawning place |
| `game/bg_slidemove.cpp`, `PM_VehicleImpact`, two fighters | a push along the bounce, by the two speeds | the push left at 0 (the bounce's direction scaled in its place) |

The rows whose data the client does not have (a vehicle's boarding, damage and timers, a breakable glass, the server's camera for a vehicle's homing lock, ...) are in the two tables; each is measured and decided at its part. The client's `Vehicle_t` is not put back between two predictions of the same commands (`m_iTurboTime`, the slide's braking, `m_iHitDebounce`): a replayed command sees what an earlier replay left.

### 5.3 Found by reading (part 0)

| # | where | the server | the client | measured |
|---|---|---|---|---|
| 1 | `CG_EntityClipModel` (`cg_predict.cpp`), `CG_DrawActiveFrame` (`cg_view.cpp`) | moves a player against the others where they are at the tick: the bots already moved this tick, the players at this tick or the last, in the tick's order (`SV_Frame`, `SV_RunClientCommands`) | against `lerpOrigin`, where the last frame drew them, since the prediction runs before the entities are placed for the frame: 10 ms older than the drawing at 100 frames per second, 3 ms at 333, behind the newest snapshot | yes: section 4.1 |
| 2 | `CG_BuildSolidList` | | lists the solid entities of the next snapshot but clips them with their state of the current one (`currentState`) and their last drawn place: an entity that enters in the next snapshot is clipped with an old box at an old place | no |
| 3 | `CG_PreparePmove`, the saber lock | turns the view to the opponent's current origin while the lock lasts past the logic clock (`level.time`), the view and `delta_angles` (`SetClientViewAngle`) | from the drawn snapshot (not the one the prediction starts from), the opponent's last drawn place, while the lock lasts past the command's time, the view only | no (the sessions have no saber locks) |
| 4 | the other players' states given to the movement code (`cgSendPS`) | their current state | the drawn snapshot's (`currentState`), not the one the prediction starts from | no |
| 5 | `CG_TouchItem` | an item's place at the logic clock | at the drawing time (`cg.time`) for every predicted tick | no |
| 6 | the vehicle's command (`ClientThink_real`, `g_active.cpp`) | the pilot's command without its strafe and its jump, only the attack buttons | the whole command | no |
| 7 | `ClientThink_real` | a use button debounced in a vehicle (`useDelay`); in space the gravity 1 and the velocity × 0.8 at each command; the moves and the jump zeroed during a private duel's countdown; the saber style's base from the siege class, two sabers, a staff | none of these (the saber style's base by a simpler rule, `CG_PreparePmove`) | no |
| 8 | `CG_CalcEntityLerpPositions` (`cg_ents.cpp`), the movers | moves them at the 20 Hz instants only | drawn along their trajectory at the drawing time, so between two instants up to 50 ms of their movement from where the server has them for a shot | no |
| 9 | the missiles | trace their path at the 20 Hz instants and explode where they hit | drawn on their trajectory without a trace, past a wall until the explosion's snapshot comes | no |
| 10 | `CG_SetLerpFrameAnimation` (`cg_players.cpp`) | starts an animation at the tick of the command that changed it | at the frame that first draws the snapshot holding it (`cg.time`), 0 to 10 ms later by the frame's phase | in section 4 (the frames) |
| 11 | `CG_G2PlayerAngles` | the legs' and torso's turns advanced by 10 ms at each tick | advanced by the frame's length (`cg.frametime`), from the client's own last pose | in section 4 (the yaws) |
| 12 | `CG_PredictPlayerState`, `CG_EntityClipModel` (`cg_predict.cpp`) | moves the movers at each 20 Hz instant: a command of a tick past the next instant meets them moved | places them at the instant of the snapshot the prediction starts from (`cg.physicsTime`) for every predicted tick, though their trajectory gives where they are at each later instant | no |
| 13 | `CG_InterpolateVehiclePlayerState` (`cg_predict.cpp`) | | the piloted vehicle drawn without prediction (a demo, a followed player, `cg_noPredict`) is not carried by the mover it stands on, where the player's state is (`CG_InterpolatePlayerState`, `CG_CarryWithMover`) | no |
| 14 | the movement code's model (`ClientThink_real`; `CG_PredictPlayerState`) | none for a model that is not a humanoid (`localAnimIndex` above 1): the feet's slope is not traced | the player's model always | no |
| 15 | `CG_G2PlayerAngles` (`cg_players.cpp`), the head turned to a look target | the target's current place | the target's place as drawn, this frame's or the last's by the order the entities are drawn in | no |

## 6. What each part takes from part 0 (8 December 2026)

The survey is not done again: it is the list of the known ways for each subject, each measured on this engine before it is chosen. The starting measure is done again after each change (the paired A/B) and at each part's end.

| part | from the inventory and the measure | from the survey |
|---|---|---|
| 1 | decision 7; the computable defects of section 5.2 (the saber lock's end, the two random draws, synchronised as the movement code's other draws); findings 3 to 5 and 7 of section 5.3; the 14 rows of the movement code's blocks measured by sessions that reach them (saber locks, private duels, items, the jetpack, a map in space) | the check of every field (done, `predictmiss`), the events played once (done), the time-based correction (done): nothing to take but the measure |
| 4 | the drawn blades (section 4): the torso's frame in `BOTH_RUN2`, the legs' yaw; findings 10 and 11 (the animations started at the frame's time, the turns advanced by the frame's length); step 24's decisions 115 and 116 | the animation's phase kept from the server's time (Source's cycle, For Honor's proper phase), here from the tick a snapshot gives, no byte more |
| 3 | findings 2, 8 and 9 (the movers drawn between the server's instants, the missiles drawn past their impact); a missing snapshot, measured with loss and jitter | each entity's own time (Source), a new projectile's history (TF2), a bounded extrapolation (Source, Unity) against a larger buffer (Fiedler, Fusion); a higher-order interpolation only if a measure shows a gain at 100 snapshots per second |
| 2 | the vehicle's command (finding 6), the vehicles' blocks (section 5.2), the client's `Vehicle_t` not put back between two predictions, the movers met at the snapshot's instant for every predicted tick | moving platforms predicted on every machine (Fusion) |
| 5 | the clocks; decision 10 | a delay in time, adapted to the measured jitter and loss (Unity, Fusion, Overwatch) |
| 6 | the same tools in the single player | |

Read, not a difference: `cg_saberClientVisualCompensation` (`CG_AddSaberBlade`) traces the drawn blade against the world for its sparks and marks only; it does not move the blade.

## 7. How to resume

Part 0 is done (8 December 2026: decisions 1 to 10, `golden: SAME` with clang, the VM validations ALL OK on both machines), to commit. Next, on the word: part 1, the local player's prediction (section 6's first row): decision 7 written in place of its switch (`cg_predictNewestClip`, then removed) with the box from the same snapshot, the five defects of section 5.2's table, findings 3 to 5, 7 and 12 to 14 of section 5.3, each shown and measured before and after with the paired A/B, the sessions that reach the movement code's blocks (saber locks on, a private duel, items, the jetpack, a map in space); then parts 4, 3, 2, 5 and 6 (decision 9).

- Build: `ninja -C build/windows-clang-release` (the cgame's target is `bin/cgamex86_64.dll`), the scenarios `bash docs/modernization/tools/gamestats/scenarios.sh <prefix> <jampgamex86_64.dll>`.
- A session: `bash docs/modernization/tools/predict/prediction_session.sh <bin folder> <home folder> 25 0 125 40 mp/duel1 4`, with `EXTRA="cg_predictShadow 1"` for the paired measure; then `<home>/base/predictmiss.txt` and `python docs/modernization/tools/predict/pose_cmp.py <home>/base/posetruth.txt <home>/base/posedrawn.txt`.
- The survey: [../surveys/client-prediction.md](../surveys/client-prediction.md), the page the parts use, with its two reports kept as they were written for their sources and quotes (`01-prediction.md`, `02-interpolation.md`); the shared code's blocks: `03-shared-blocks.md`, `04-vehicle-blocks.md` beside them.
