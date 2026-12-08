# Step 33: the client's prediction and interpolation reviewed again

Plan step 33 ([../PLAN.md](../PLAN.md)): the client's side read again whole, as the server computes it (the local player's prediction, the interpolation and extrapolation of the other players and entities, the client's traces, the clocks, the vehicles), every difference from the server's result listed, measured, shown before and after, and removed where the client has the data. This page holds the step's decisions, its parts, how it is measured and how to resume. The survey and its sources are in [../surveys/client-prediction.md](../surveys/client-prediction.md).

What earlier steps did on the client, not redone here: step 14's part 6 (the other players interpolated only) and part 10 (the review of the prediction: `predictmiss`, the movers at the server's 20 Hz instant, the unsent fields carried over a snapshot, the prediction from the newest snapshot, the commands made at the tick's start; [step-14-fixed-tick.md](step-14-fixed-tick.md) sections 13 and 14), its part 11 (the drawn delay of the other players kept as it is, section 17); step 24's part 6 (the client's clipping of the entities by the server's rules, decisions 77 to 80) and part 7 (the cgame's Ghoul2 test the server's, decision 81; [step-24-collision.md](step-24-collision.md) sections 2.7 and 12).

## 1. Parts

| part | what | state |
|---|---|---|
| 0 | the survey with sources; the inventory (every client function that computes again what the server computes, every `_GAME`/`_CGAME` block of the shared code classed as intended, a difference or a defect); the measuring tools (what the client draws of the others against the server's state, a latency simulator); the starting measure; the decisions | ✅ done (8 December 2026): decisions 7 to 10, the VM validations ALL OK, `golden: SAME` |
| 1 | the local player's prediction: the movement code's inputs, the player state, the predicted events, the animations, the correction of an error (`cg.predictedError`) | ✅ done (8 December 2026): decisions 7 and 11 to 20, `golden: SAME`, the VM validations ALL OK: section 8 |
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

Decided at part 1 (8 December 2026), after the saber locks' measure (section 8.2):

11. **A saber lock's push with decision 5**: `saberLockHits` added to the format with plan step 13, the random draws of the lock (the push's, the super break's) synchronised then.
12. **The opponent's lock pose kept predicted** (it follows from the local player's own commands), the break's animation given to each duelist as the server gives it, and the other players' states the movement code reads taken at each frame from the snapshot the prediction starts from, not from the drawn states the last frame's prediction wrote into; measured again.
13. **The local player's skeleton posed as the server's with part 4** (the slope's animation, section 8.2), with the other players' poses.

Decided at part 1 (8 December 2026), after their paired measures (section 8.3):

14. **The saber lock's view turned as the server turns it** before each predicted move (the view and `delta_angles`), while the lock lasts past the server's logic clock, from the places in the snapshot the prediction starts from.
15. **The movers moved at each 20 Hz instant the prediction passes**, the player standing on one carried by its move, from the trajectories of the snapshot the prediction starts from.
16. **The items touched as the server touches them**: their state in the snapshot the prediction starts from, at the logic clock.

Decided at part 1 (8 December 2026), after section 8.4:

17. **The saber styles by the server's rule** before each predicted move (`BG_SaberStyleForSabers`, the server's own code, now shared), in place of the client's.
18. **A private duel's countdown as the server runs it** in the prediction: no move, no jump, the speed 0 while the duel's start is not past the logic clock.
19. **The saber's spin in the air with the jetpack drawn by the movement code's synchronised draw** (`PM_irand_timesync`), the same on both sides; the server's draws change there.
20. **No skeleton given to the movement code for a model that is not a humanoid**, as the server gives none (`localAnimIndex` above 1): no difference with the game's data (no siege class of the game has a custom skeleton), the same rule on both sides.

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
| 1 (✅ section 8) | decision 7; the computable defects of section 5.2 (the saber lock's end, the two random draws, synchronised as the movement code's other draws); findings 3 to 5 and 7 of section 5.3; the 14 rows of the movement code's blocks measured by sessions that reach them (saber locks, private duels, items, the jetpack, a map in space) | the check of every field (done, `predictmiss`), the events played once (done), the time-based correction (done): nothing to take but the measure |
| 4 | the drawn blades (section 4): the torso's frame in `BOTH_RUN2`, the legs' yaw; findings 10 and 11 (the animations started at the frame's time, the turns advanced by the frame's length); step 24's decisions 115 and 116 | the animation's phase kept from the server's time (Source's cycle, For Honor's proper phase), here from the tick a snapshot gives, no byte more |
| 3 | findings 2, 8 and 9 (the movers drawn between the server's instants, the missiles drawn past their impact); a missing snapshot, measured with loss and jitter | each entity's own time (Source), a new projectile's history (TF2), a bounded extrapolation (Source, Unity) against a larger buffer (Fiedler, Fusion); a higher-order interpolation only if a measure shows a gain at 100 snapshots per second |
| 2 | the vehicle's command (finding 6), the vehicles' blocks (section 5.2), the client's `Vehicle_t` not put back between two predictions, the movers met at the snapshot's instant for every predicted tick | moving platforms predicted on every machine (Fusion) |
| 5 | the clocks; decision 10 | a delay in time, adapted to the measured jitter and loss (Unity, Fusion, Overwatch) |
| 6 | the same tools in the single player | |

Read, not a difference: `cg_saberClientVisualCompensation` (`CG_AddSaberBlade`) traces the drawn blade against the world for its sparks and marks only; it does not move the blade.

## 7. How to resume

Part 0 is done and committed (8 December 2026). Part 1 is done and committed (section 8, decisions 7 and 11 to 20, the VM validations ALL OK). Next, on the word: part 4, the other players' poses (section 6's second row), with the local player's skeleton (decision 13); then parts 3, 2, 5 and 6 (decision 9). The second prediction (`cg_predictShadow 1`) measures each candidate on the same ticks: a candidate rule tests `cg_candidateRules` (set while it runs), its code marked `TMP33` until decided.

- Build: `ninja -C build/windows-clang-release` (the cgame's target is `bin/cgamex86_64.dll`), the scenarios `bash docs/modernization/tools/gamestats/scenarios.sh <prefix> <jampgamex86_64.dll>`.
- A session: `bash docs/modernization/tools/predict/prediction_session.sh <bin folder> <home folder> 25 0 125 40 mp/duel1 4`, with `EXTRA="cg_predictShadow 1"` for the paired measure; then `<home>/base/predictmiss.txt` and `python docs/modernization/tools/predict/pose_cmp.py <home>/base/posetruth.txt <home>/base/posedrawn.txt`.
- The survey: [../surveys/client-prediction.md](../surveys/client-prediction.md), the page the parts use, with its two reports kept as they were written for their sources and quotes (`01-prediction.md`, `02-interpolation.md`); the shared code's blocks: `03-shared-blocks.md`, `04-vehicle-blocks.md` beside them.

The findings of section 5.3 at part 1's end:

| finding | state |
|---|---|
| 1 (the other players where the last frame drew them), 2 (the solid list's states) | ✅ decision 7 |
| 3 (the saber lock's view), 4 (the other players' states for the movement code), 5 (the items) | ✅ decisions 14, 12, 16 |
| 6 (the vehicle's command) | part 2 |
| 7 (the server's think before the move) | ✅ the saber styles and a duel's countdown (decisions 17, 18); in space (`inSpaceIndex`, not sent) with decision 5; the use button in a vehicle, part 2 |
| 8 (the movers drawn between the server's instants), 9 (the missiles drawn past their impact) | part 3 |
| 10 (the animations started at the frame's time), 11 (the turns advanced by the frame's length), 15 (a look target's drawn place) | part 4 |
| 12 (the movers at the snapshot's instant for every predicted tick) | ✅ decision 15 |
| 13 (the piloted vehicle drawn without the mover's carry) | part 2 |
| 14 (the movement code's model for a model that is not a humanoid) | ✅ decision 20 |

The shared code's blocks (section 5.2): the movement code's computable defects done (decisions 12, 19); the vehicles' rows (boarding, firing, impacts, the camera of a homing lock, `Vehicle_t` not put back) in part 2; a breakable glass (its material not sent) with decision 5; `g_debugMelee`'s grapple left (a debug setting, off by default). A saber lock's push (`saberLockHits`) with decision 11.

Sessions (`docs/modernization/tools/predict/prediction_session.sh <bin folder> <home folder> <delay each way> <jitter> <frames per second> <seconds> <map> <bots>`, about 15 s more than the play; settings by the environment):

- `EXTRA="<cvar> <value>;..."` set once the map runs (the cheat cvars, the cgame's): `cg_predictShadow 1` (the paired measure), `cg_testChase 1` (the player chases the nearest bot; without it the scripted player swings at the walls and the bots seldom engage);
- saber locks: `EXTRA="g_saberLocking 1;g_debugSaberLocks 1;cg_testChase 1" BOTNAMES="Alora"` on `mp/duel1` with one bot (a lock happens only in a duel or the duel game type; `g_debugSaberLocks 1` locks every clash; Alora fights with a saber in each hand);
- a lift: `SETUP="setviewpos 2400 92 -20 0" MOVES=lift` on `mp/ffa3` without bots (`lift2`; `setviewpos` throws the player at 400 units a second along the yaw, so a small mover needs room);
- a private duel: `MOVES=duel EXTRA="g_privateDuel 1;bot_honorableduelacceptance 1;cg_testChase 1"` (the saber put away, then `engage_duel` at each round; the bot accepts only a player facing it with the saber away: no duel started in the sessions tried);
- `GAMETYPE` (3: duel), `BOTNAMES` (the bots' names in turn);
- a `wait` counts half frames on a client (the command buffer runs twice per frame): the script counts with it;
- `docs/modernization/tools/predict/ps_fields.sh <predictmiss.txt>` puts the fields' names; `pose_cmp.py <posetruth.txt> <posedrawn.txt>` compares the poses.

Part 4's first leads (section 4, section 8.2): the torso's frame in the run with a saber (`BOTH_RUN2`, the legs and the torso in the same animation: 692 of 2,904 frames more than a frame off), against the client's rule that takes the legs' frame for the torso (`CG_SetLerpFrameAnimation`, the "wobbly spine" comment, `src/codemp/cgame/cg_players.cpp`) and the server's start of the torso (`G_UpdateClientAnims`, `WP_SaberPose`); the animations started at the frame's time (`cg.time`) where the server starts them at the command's tick; the legs' and torso's turns advanced by `cg.frametime` (`CG_G2PlayerAngles`, `BG_G2PlayerAngles`) where the server advances them by a tick; the local player's skeleton for the slope's animation (decision 13: `PM_FootSlopeTrace` reads the client's own instance, posed at the frame's time); measured by `posetruth`, `posedrawn` and `pose_cmp.py` on `mp/ffa3` or `mp/duel1` with bots (the blade's tip 3 units off on average, 28 at the 99th percentile before part 4).

## 8. Part 1: the local player's prediction ✅ (8 December 2026)

### 8.1 Written so far

- **Decision 7**: while the movement is predicted (the player's and the vehicle's, every command of the frame), the traces clip the entities of the snapshot the prediction starts from, each by its state there (its box, its brush model's trajectory, its owner), a player or an NPC at its place there (`pos.trBase`), another box where its trajectory is at the server's last instant (`cg.physicsTime`); the local player with the box of its last predicted move and the map's permanent entities as before (`CG_BuildPredictSolids`, `CG_EntityClipModel`, `src/codemp/cgame/cg_predict.cpp`). The other traces (the camera, the effects, the crosshair) keep the drawn world. Finding 2 of section 5.3 goes with it: an entity is clipped by its state in that snapshot, not by the drawn one's. Checked: with no candidate rule, the second prediction's misses are those of the first, tick for tick (`mp/duel1`, 40 s: 13 and 28 ticks in contact, the largest 0.46 and 2.53 units).
- Tools: `cg_testChase` (cheat), an aid of the sessions: the view turned at each frame to the nearest other living player or NPC, so that the scripted player meets the bots (without it the player swings at the walls and the bots seldom come); `predictmiss` counts the ticks in a saber lock and those that differ, and the second prediction's animations; the session script takes the game type (`GAMETYPE`) and the bots' names (`BOTNAMES`); `ps_fields.sh` compiles again (the field names: `q_shared.h` includes {fmt} since plan step 22, whose headers it lacked).

### 8.2 The saber locks measured

A saber lock happens only in a duel or the duel game type (`WP_SabersCheckLock`); `g_debugSaberLocks 1` locks every clash. Sessions of 60 s on `mp/duel1` against one bot (Alora, two sabers), `cg_testChase 1`, 25 ms each way: 3,209 to 4,448 ticks in a lock.

- `delta_angles[1]` differs at every tick of a lock (2,428 ticks in one session): not a difference, the two values equal on 16 bits (-15439 and 50097), as the field is used and sent.
- A lock's start is decided by the server (the sabers' clash at its 20 Hz instants): the client learns it a round trip later, as a hit (the position 12.6 units off at one start, the server placing the two players).
- A lock's course and end: the push (`saberLockHits`, not sent, raised by the server outside the movement code with a random part, `g_saberLockRandomNess`) and the super break (a `Q_irand` of each side's own stream, and `saberLockHits`) are the server's: the frames of the lock (`saberLockFrame`) and the break differ at some ticks (10 to 20 a minute in most sessions; 856 in one, below).
- The defect of section 5.2 seen in game: at a break the local player, with one saber, is predicted in its opponent's animation (`BOTH_LK_DL_S_S_B_1_L`, the two sabers' losing break). The candidate (each duelist its own animation, as the server sets them; in the second prediction only) gave no gain in two sessions: 860 and 867 ticks with another animation than the server's, 22 and 32. Not decided: the client copies the other players' states the movement code changed back into their drawn states (the end of `CG_PredictPlayerState`), so that the opponent's predicted animation stays until the next snapshot, in the next frames and in the second prediction; to read before a decision.
- Found with it: in one session 860 ticks of another legs animation than the server's, the player standing on a slope (`LEGS_LEFTUP2` predicted, `LEGS_LEFTUP1` on the server): the slope's animation is chosen from the feet's heights (`PM_AdjustStandAnimForSlope`, `PM_FootSlopeTrace`), which the client reads on its own skeleton of the local player, posed at the frame's time with its own animations' starts, and the server on its skeleton posed at the tick: section 4's pose difference, for the local player. With part 4.

### 8.3 Decision 12 written, the server's logic clock measured (8 December 2026)

- **Decision 12**: the other players' and NPCs' states the movement code reads (`cgSendPS`: place, velocity, animations, lock frame, saber move) are taken at each frame from the snapshot the prediction starts from (finding 4), and only what the prediction changes in them is written into their drawn states, which the next frame no longer reads back; the second prediction starts from the same states and leaves the first's. The break's animation is each duelist's own (`PM_SaberLockResultAnim`, `src/codemp/game/bg_saber.cpp`: the opponent's into the cgame's copy of its state, with its own animations). Measured, two sessions of 60 s in a lock: 5 and 4 ticks of the lock with the position or an animation that differs (10 to 20 a minute before, 856 in one session); the break's animation alone, paired: 9 and 9, 8 and 8 ticks (no lock break mispredicted in those sessions).
- The server runs a tick's commands on its logic clock (`level.time`), the last 20 Hz instant before the tick, and moves its movers after them (`G_RunFrame`). Three candidates on that clock, in the second prediction (`TMP33`):
  - the saber lock's view (finding 3): turned to the opponent before the move as the server turns it (`SetClientViewAngle`, the view and `delta_angles`, so that the movement code's view update keeps it), while the lock lasts past the logic clock, from the player's place and the opponent's in the snapshot the prediction starts from; the client set the view only, which the movement code then replaced by the command's: the view followed the mouse until the next snapshot. A session of 60 s in locks: the view's yaw off at 29 ticks, 8 with the candidate;
  - the movers (finding 12): after a command whose tick is a 20 Hz instant, the movers moved to it and the player standing on one carried by its move as the server's push carries it (`G_MoverPush`), the move from the mover's trajectory in the snapshot the prediction starts from (a first form took the drawn state's trajectory, which differs when a lift starts or stops: errors of a lift's step, 25 units). The lift of `mp/ffa3` (`func_door *4`, `lift2`, 500 units a second), ridden by `setviewpos 2400 92 -20 0` (the session script's `SETUP` and `MOVES=lift`), 40 s: 99 ticks on the lift, the first prediction off at 5 of them (5 units), none with the candidate, nothing else changed;
  - the items (finding 5): an item's state in the snapshot the prediction starts from, touched at the logic clock (`G_TouchTriggers`); the same for an item that does not move, exact for one that falls; not met in the sessions (sabers only).
- `setviewpos` (`TeleportPlayer`) throws the player at 400 units a second along the yaw given: a place on a small mover must leave room for it.

### 8.4 Decisions 14 to 16 written; the server's think before the move (8 December 2026)

- **Decisions 14 to 16** in the prediction itself (`CG_PreparePmove`, `CG_TouchItem`, `CG_PredictMoverInstant`, `src/codemp/cgame/cg_predict.cpp`). A predicted state of a tick is now where the server's state of that tick is, its movers at `cg.physicsTime`; two places of the drawing follow: the local player drawn between its last two ticks brings the earlier to the newer's mover instant before interpolating (else a rider would step back by part of a lift's move when an instant falls between them), and a predicted position goes to the drawn mover by the trajectory it was predicted against at `cg.physicsTime` and the drawn one at the frame's time (`CG_PredictedToDrawn`, in place of `CG_AdjustPositionForMover` with the drawn trajectory twice, which put the player off the lift for a frame when it starts or stops). `predictmiss` compares the predicted states as they are (the mover's carry it added is gone) and `delta_angles` on its 16 bits. Checked: the lift of `mp/ffa3`, 40 s, 78 ticks on it, none off; a minute in saber locks, the view's yaw off at 7 ticks (29 before); `golden: SAME`.
- What the server's think does before the move (`ClientThink_real`), against the client's prediction:
  - the saber styles (finding 7): the server's rule (a siege class's stances, two sabers, a staff, a blade switched off) is now one function of the shared code, `BG_SaberStyleForSabers` (`src/codemp/game/bg_saberLoad.cpp`), which the server calls as before (`golden: SAME`) and the client calls before each predicted move in the second prediction (`TMP33`), in place of its own rule, which gave a staff's base to any saber half switched off (`numBlades > 0`), two sabers too. The movement code reads the base in `BG_SabersOff` and `PM_InSecondaryStyle`;
  - a private duel's countdown (finding 7): the server zeroes the moves and the jump and the speed while the duel's start is not past its logic clock (`ps.duelTime`, sent); the same in the second prediction (`TMP33`). Not met: a scripted private duel did not start (the bot accepts only a player whose saber is away, `bot_honorableduelacceptance 1`, and facing it: the session script's `MOVES=duel` puts the saber away and challenges at each round; no challenge was seen);
  - in space (`inSpaceIndex`: the gravity 1 and the velocity × 0.8 at each command): not sent; with decision 5;
  - the use button debounced in a vehicle: with part 2.
- The saber spinning in the air with the jetpack (section 5.2): `Q_irand` on each side's stream; the movement code's synchronised draw (`PM_irand_timesync`, seeded by the command's time) would give both sides the same, the server's draws then changing. Not written.
- The movement code's model for a model that is not a humanoid (finding 14): the server gives none (`localAnimIndex` above 1); the players' models are humanoids (0), so no difference for a player.

### 8.5 Decisions 17 to 20 written; the part's end (8 December 2026)

- Decisions 17 to 20 in the prediction (`CG_PreparePmove`, `src/codemp/cgame/cg_predict.cpp`; the spin's draw in `src/codemp/game/bg_pmove.cpp`). `golden: SAME` with clang (the server's saber styles' rule moved into the shared code unchanged; no scenario spins in the air with a jetpack).
- The second prediction keeps no candidate rule now (its flag `cg_candidateRules` stays for the next parts' candidates, decision 8); the misses of the two predictions are again the same, tick for tick.
- The sessions at the part's end (25 ms each way; no regression against the paired measures):

| session | ticks | position misses in contact, the last prediction (ticks, mean, largest) | the first prediction |
|---|---|---|---|
| `mp/duel1`, 4 bots, 40 s, 100 frames per second | 3,839 | 77, 0.02, 0.54 | 87, 0.17, 2.69 |
| the same, 125 | 3,810 | 72, 0.03, 0.97 | 90, 0.71, 6.22 |
| the same, 333 | 3,828 | none | none (6 ticks of another kind, 0.01 at most) |
| `mp/duel1`, Alora, saber locks (`g_debugSaberLocks 1`, `cg_testChase 1`), 60 s | 5,713 (3,214 in a lock, 4 with the position or an animation off) | 66, 0.48, 6.73 | 165, 4.32, 13.81 |
| the lift of `mp/ffa3`, 40 s | 3,816 | none | none |
| `mp/ffa3`, 8 bots, 40 s | 3,808 | none | none |

  The contact misses left are the other players' moves over the horizon of the prediction (6 ticks), which the client does not know.
- Not measured: the server's tick (its only changes, the saber styles' rule called as a function once per command and one draw in a rare state); the saber styles' rule and the duel's countdown on the client (no session reaches them: section 8.4).
- [../CHANGES.md](../CHANGES.md) section 68.
- The VM validations ALL OK on both machines (8 December 2026).
