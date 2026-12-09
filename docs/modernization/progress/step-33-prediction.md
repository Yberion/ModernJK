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
| 4 | the other players: their animations, the legs' and torso's yaw, the saber's blade as drawn against the server's pose; step 24's decisions 115 and 116 | ✅ done (8 December 2026): decisions 21 to 41, the golden written again (section 9.9), the VM validations ALL OK, section 9 |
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
13. **The local player's skeleton posed as the server's with part 4** (the slope's animation, section 8.2), with the other players' poses. Decided again after its measure: decision 36.

Decided at part 1 (8 December 2026), after their paired measures (section 8.3):

14. **The saber lock's view turned as the server turns it** before each predicted move (the view and `delta_angles`), while the lock lasts past the server's logic clock, from the places in the snapshot the prediction starts from.
15. **The movers moved at each 20 Hz instant the prediction passes**, the player standing on one carried by its move, from the trajectories of the snapshot the prediction starts from.
16. **The items touched as the server touches them**: their state in the snapshot the prediction starts from, at the logic clock.

Decided at part 1 (8 December 2026), after section 8.4:

17. **The saber styles by the server's rule** before each predicted move (`BG_SaberStyleForSabers`, the server's own code, now shared), in place of the client's.
18. **A private duel's countdown as the server runs it** in the prediction: no move, no jump, the speed 0 while the duel's start is not past the logic clock.
19. **The saber's spin in the air with the jetpack drawn by the movement code's synchronised draw** (`PM_irand_timesync`), the same on both sides; the server's draws change there.
20. **No skeleton given to the movement code for a model that is not a humanoid**, as the server gives none (`localAnimIndex` above 1): no difference with the game's data (no siege class of the game has a custom skeleton), the same rule on both sides.

Decided at part 4 (8 December 2026), after its starting measure (section 9.1); the rule kept for each difference is the one judged right on the game's data, the movement code's timers, what is drawn and the delay, the server's or the client's:

21. **A change of the drawing measured on a demo played again**: a demo recorded with every snapshot while the server writes its poses, played by each build at a fixed frame time (the same snapshots at the same drawn times, two plays of one build writing the same file byte for byte), then confirmed in live sessions.
22. **A half of the model that starts the animation the other half plays takes up the other half's frame, on the server too**: an animation of the whole body is drawn for both halves on the same frame; the server restarted the torso at its first frame (the run after a swing, the end of a flip played by the torso alone for 400 ms), a pose that exists nowhere in the game's data, on which it traced the hits.
23. **That frame taken up only when the other half already plays the animation and goes on with it**: the client took the legs' frame from the torso's bone while the torso still played its previous animation (the end of a wall run's flip frozen on its last frame for its whole length).
24. **The other players' animations started at the server's tick**: the server time of the snapshot that first shows each change (an animation, a restart, a speed, a saber lock's frame), not the first frame that draws it, which was 0 to 8 ms later at 125 frames per second and 0 to 3 ms at 333.
25. **The other players' legs' yaw and torso's pitch swung at each snapshot's tick** from that snapshot's state, by the server's rule (`BG_G2PlayerSwingTo`), and drawn between the two ticks around the frame: the same at every frame rate.
26. **The movement code's speeds on both sides**: its timers' (`BG_SetAnimFinal`): the torso 1.7 times faster with rage, the legs' runs and walks 1.3 times with rage and 1.7 with force speed, a saber's transitions on both halves; a half re-timed on its frame when only its speed changes. The server played every animation twice as fast with rage, none faster with force speed, the transitions on the torso alone.
27. **One function for the models' animations**, `BG_G2UpdateAnims` (`src/codemp/game/bg_panimate.cpp`), called by the server (`G_UpdateClientAnims`) and the cgame (`CG_PlayerAnimation`) with the change's time.
28. **A broken arm's restart reproduced in a session, then fixed** (the client restarted a humanoid's animations at every frame while an arm was broken, `g_armBreakage 1`: section 9.4).

Decided at part 4 (8 December 2026), after section 9.3:

29. **The legs' and the torso's animation start ticks in the entity state, with plan step 13's format change** (decision 5): a player who comes into the snapshots has its animations' phase from them, where the client starts them at their first frame; they change only with the animations, so about no byte per snapshot.
30. **A broken arm reproduced with a temporary command**, `breakarms` (`TMP33`, removed once measured): no arm broke in the bots' sessions.
31. **The head of a player at a mounted gun turned by its own legs' turn**, none there, on both sides: it turned by the last turn computed, another player's.
32. **One adapted copy of the disabled broken arm's bones** in the shared function, still disabled and compiling once enabled; the two copies of the server and the cgame removed.
33. **`cg_debugAnim`'s labels set right** (it printed the legs' animation as the torso's and the other way).

Decided at part 4 (8 December 2026), after section 9.6:

34. **A blend started from the frame it left**, in the shared skeleton (`EvaluateBone`, `src/shared/ghoul2/skeleton.cpp`): the frame an animation is left at evaluated between its whole frame and the one after by its fraction, as the animation's own frames are, in place of Raven's weights the wrong way round (747.8 evaluated at 747.2, 748.0 at 749); the multiplayer's server and client and the two single players at once; `test/ghoul2` checks a blend's first pose; the golden explained, the balance measured in games of 16 saber bots against the build before.
35. **A saber lock's start dated at the tick that decides it, on the server**: the lock is decided by the saber's traces after the tick's pose; its frame is set on the bones at the next pose from that tick (`saberLockStartTick`, `G_UpdateClientAnims`), as the client draws it from the snapshot of that tick; the server's `G2API_SetBoneAnim` starts at the time it is given, its other calls giving the tick (`level.tickTime`) where some gave the logic clock; `GAME_API_VERSION` 8.
36. **The local player's skeleton for the slope's animation left as it is** (decision 13 decided again after its measure, section 9.6): one tick in 3,821 standing and turning on a slope of 23 degrees, an animation alone, which the next snapshot corrects; posing a skeleton at each predicted tick, its blends included, for it is not done.

Decided at part 4 (8 December 2026), after section 9.8:

37. **The thrown saber sampled where it is at the tick** (step 24's decision 116): its blades evaluated on its trajectory at the tick (`level.tickTime`), where the clients draw it, in place of 50 ms ahead (20 to 25 units along its flight, 40 degrees of its spin); as decision 109 removed the blade's lead.
38. **A look target's place at the frame's time on the client** (finding 15): an entity where this frame draws it, whatever the order the drawing places the entities in; the local player where the server has it at the frame's time (its snapshots), not where its prediction is; `posetruth` and `posedrawn` write the yaw to the target (`l` lines), `pose_cmp.py` compares them.
39. **The NPCs think before the poses** (found with decision 38): a pass of their thinks before the players' and NPCs' models are posed in `G_RunFrame`, so that an NPC is posed, its blade sampled and its body tested where it is at the tick, as the snapshot sends it; their force powers and saber's traces after the poses, as the players'.
40. **Each sub-step of a blade's path tests the bodies as they were at its tick** (step 24's decision 115): the bodies near a blade kept at each tick between two instants (place, angles, pose) and moved there for the sub-steps that may meet them; the damage still applied at the instant; optimized as far as kept exact (section 9.9).
41. **Ghoul2's test skins a surface only when a sweep may reach it**: its bound from its bones before it is skinned (section 9.9); the same contacts.

## 3. The measuring tools (part 0, 8 December 2026)

- **The latency simulator**: `net_delaysim` (milliseconds each loopback packet takes, each way) and `net_jittersim` (up to that many more at random, from a stream of its own so that the engine's draws stay as they are; the order kept), in `src/codemp/qcommon/net_chan.cpp`. A delayed packet is dated when its delay ends, as the receive thread dates a datagram, so the clocks (the input margin, the command clock) see a real latency; the loopback's ring holds 64 packets instead of 16 (the packets in flight). Off by default, and then nothing changes. A listen server only: a datagram over UDP is not delayed (no measure needs it; a real network is the VPS).
- **`predictmiss`** (step 14 part 10) also compares the first prediction of each tick, the one made from the oldest snapshot, which the player saw first: its error is that of the whole horizon of the prediction (6 ticks at 50 ms of round trip), where the last prediction of a tick starts a single tick from the server's state since a snapshot comes at every tick. The position misses of both are sorted by cause as before.
- **`posetruth`** (a server command, `src/codemp/game/w_saber.cpp`) writes at each tick the pose the server gives each player and NPC for its saber's traces (`WP_SaberPose`): its origin, view angles, animations and their frames, the legs' and torso's turns, each blade's sample. **`posedrawn`** (a cgame command, `src/codemp/cgame/cg_players.cpp`) writes the same for every other player and NPC as each frame draws it. [../tools/predict/pose_cmp.py](../tools/predict/pose_cmp.py) compares a drawn frame with the server's two ticks around its time interpolated (the server's own model of the blade between its samples), and finds the shift of the drawn times that fits best (a drawn blade late or ahead).
- **[../tools/predict/prediction_session.sh](../tools/predict/prediction_session.sh)**: a listen server with saber bots (sabers and force jump only, no saber locks, as the bots' games of `gamestats`), the player running, strafing, jumping, turning and attacking among them, the client silent and its window not taking the focus; the three files over the scripted part; the delay, the jitter, the frame rate, the length, the map, the bots and more settings as arguments. 40 s of play take 55 s.
- **The paired A/B** (kept for the step, decision 8): a second prediction of each frame from the same snapshot with the same commands and the candidate rules on (`cg_predictShadow`), its states kept apart and compared with the server's on the same ticks by `predictmiss`. Two sessions in real time do not play the same game: four runs of the same build on `mp/duel1` gave 0 to 45 ticks of contact misses of the first prediction, which hides any small difference; the paired measure has no such noise. Its limits: it does not run while the player is on a vehicle (the vehicle's state, `Vehicle_t`, lives outside the player state and is not put back), and the second prediction touches the triggers again (the jump pads move it as the first; an item the first prediction picked up is not picked up again). Its code and the candidate rules' switches are marked `TMP33` (`src/codemp/cgame/cg_predict.cpp`, `cg_xcvar.h`).
- The sessions' files (`predictmiss.txt`, `posetruth.txt`, `posedrawn.txt`) are not kept: the numbers are in section 4. A session plays in real time, so running it again gives another game, the same within the noise above.
- Added in part 4 (8 December 2026): `posetruth` ends each pose's line with the legs' and the torso's loop lengths, and `pose_cmp.py` compares a looping animation's frames modulo it, across the loop's end between two ticks too (a frame drawn just before the end and the server's just after it counted the loop's whole length: 25.8 frames for a delay of 0.16); [../tools/predict/pose_demo.sh](../tools/predict/pose_demo.sh) plays a demo at a fixed frame time (`fixedtime`) and writes `posedrawn.txt` over it, `CGAME=<dll>` with another build's cgame, `EXTRA` more settings (decision 21); the demo is recorded by `prediction_session.sh` with `SETUP="record <name>"` and `com_demoAllSnapshots 1` (a cheat setting, `TMP33`, `src/codemp/qcommon/demo_record.cpp`): a demo keeps one snapshot in two otherwise (plan step 14, 15 November 2026, for the file's size), which it plays interpolated over 20 ms, an animation's change then shown up to a tick late (98 of 9,132 frames). [../tools/predict/pose_causes.py](../tools/predict/pose_causes.py) sorts the blade's errors by what else differs in the frame and splits the frames by the players' entries into the snapshots; [../tools/predict/pose_halves.py](../tools/predict/pose_halves.py) gives a half's frame errors by animation (the names read from `anims.h`); [../tools/gamestats/scenario_poses.sh](../tools/gamestats/scenario_poses.sh) runs one scenario's server with two game modules writing their poses and prints the first that differ.
- Added in part 4 (8 December 2026, sections 9.6 to 9.8): [../tools/predict/blend_pop.py](../tools/predict/blend_pop.py) gives the blade's jump at each change of a player's torso animation in a `posetruth.txt` or a `posedrawn.txt` (the tip's move across the change against its moves before and after); the session script's `MOVES=slope`; [../tools/predict/contact_move.py](../tools/predict/contact_move.py) how far a body met by a blade had moved between the contact and the instant it is tested at; [../tools/gamestats/free_games.sh](../tools/gamestats/free_games.sh) the free games of 16 saber bots for the balance.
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
| 4 (✅ section 9) | the drawn blades (section 4): the torso's frame in `BOTH_RUN2`, the legs' yaw; findings 10 and 11 (the animations started at the frame's time, the turns advanced by the frame's length); step 24's decisions 115 and 116 | the animation's phase kept from the server's time (Source's cycle, For Honor's proper phase), here from the tick a snapshot gives, no byte more |
| 3 | findings 2, 8 and 9 (the movers drawn between the server's instants, the missiles drawn past their impact); a missing snapshot, measured with loss and jitter | each entity's own time (Source), a new projectile's history (TF2), a bounded extrapolation (Source, Unity) against a larger buffer (Fiedler, Fusion); a higher-order interpolation only if a measure shows a gain at 100 snapshots per second |
| 2 | the vehicle's command (finding 6), the vehicles' blocks (section 5.2), the client's `Vehicle_t` not put back between two predictions, the movers met at the snapshot's instant for every predicted tick | moving platforms predicted on every machine (Fusion) |
| 5 | the clocks; decision 10 | a delay in time, adapted to the measured jitter and loss (Unity, Fusion, Overwatch) |
| 6 | the same tools in the single player | |

Read, not a difference: `cg_saberClientVisualCompensation` (`CG_AddSaberBlade`) traces the drawn blade against the world for its sparks and marks only; it does not move the blade.

## 7. How to resume

Part 0 is done and committed (8 December 2026). Part 1 is done and committed (section 8, decisions 7 and 11 to 20, the VM validations ALL OK). Part 4 is done (section 9, decisions 21 to 41; decision 29 with plan step 13); then parts 3, 2, 5 and 6 (decision 9). The second prediction (`cg_predictShadow 1`) measures each candidate on the same ticks: a candidate rule tests `cg_candidateRules` (set while it runs), its code marked `TMP33` until decided.

- Build: `ninja -C build/windows-clang-release` (the cgame's target is `bin/cgamex86_64.dll`), the scenarios `bash docs/modernization/tools/gamestats/scenarios.sh <prefix> <jampgamex86_64.dll>`.
- A session: `bash docs/modernization/tools/predict/prediction_session.sh <bin folder> <home folder> 25 0 125 40 mp/duel1 4`, with `EXTRA="cg_predictShadow 1"` for the paired measure; then `<home>/base/predictmiss.txt` and `python docs/modernization/tools/predict/pose_cmp.py <home>/base/posetruth.txt <home>/base/posedrawn.txt`.
- The survey: [../surveys/client-prediction.md](../surveys/client-prediction.md), the page the parts use, with its two reports kept as they were written for their sources and quotes (`01-prediction.md`, `02-interpolation.md`); the shared code's blocks: `03-shared-blocks.md`, `04-vehicle-blocks.md` beside them.

Part 4's recipes (section 9; the reference demos and their server poses are not kept in the repository: recorded again when needed):

- a reference demo with the server's poses: `SETUP="record ref" EXTRA="cg_testChase 1;com_demoAllSnapshots 1" bash docs/modernization/tools/predict/prediction_session.sh <bin folder> <home folder> 25 0 125 40 mp/duel1 4`, then `<home>/base/demos/ref.dm_26` and `<home>/base/posetruth.txt` (a server change needs a new recording: the poses are the recording server's);
- a client's play of it: `CGAME=<cgame dll> bash docs/modernization/tools/predict/pose_demo.sh <bin folder> <home folder> <demo> 8 40` (`EXTRA="cg_debugAnim -1"` for the animations set), then `pose_cmp.py`, `pose_causes.py`, `pose_halves.py <truth> <drawn> src/codemp/game/anims.h torso|legs`; each candidate's cgame copied aside, so that the same demo plays the builds one after the other;
- the frame rates: the same demo at 10, 8, 7 and 3 ms a frame;
- the force powers: `EXTRA="...;g_forcePowerDisable 0"` (the bots use speed and rage);
- a golden difference: each change behind a temporary switch, a game module built per switch (`BUILD=<folder>` for a change in the engine: a dedicated server built aside), `scenarios.sh <prefix> <dll>` per module, then `scenario_poses.sh` on a changed scenario (its line of `scenarios.sh`'s cases; `BUILD_A`, `BUILD_B` an engine per run) with the module of the day and the one with the change off.

The findings of section 5.3 at part 4's end:

| finding | state |
|---|---|
| 1 (the other players where the last frame drew them), 2 (the solid list's states) | ✅ decision 7 |
| 3 (the saber lock's view), 4 (the other players' states for the movement code), 5 (the items) | ✅ decisions 14, 12, 16 |
| 6 (the vehicle's command) | part 2 |
| 7 (the server's think before the move) | ✅ the saber styles and a duel's countdown (decisions 17, 18); in space (`inSpaceIndex`, not sent) with decision 5; the use button in a vehicle, part 2 |
| 8 (the movers drawn between the server's instants), 9 (the missiles drawn past their impact) | part 3 |
| 10 (the animations started at the frame's time), 11 (the turns advanced by the frame's length), 15 (a look target's drawn place) | ✅ decisions 24, 25, 38 |
| 12 (the movers at the snapshot's instant for every predicted tick) | ✅ decision 15 |
| 13 (the piloted vehicle drawn without the mover's carry) | part 2 |
| 14 (the movement code's model for a model that is not a humanoid) | ✅ decision 20 |

The shared code's blocks (section 5.2): the movement code's computable defects done (decisions 12, 19); the vehicles' rows (boarding, firing, impacts, the camera of a homing lock, `Vehicle_t` not put back) in part 2; a breakable glass (its material not sent) with decision 5; `g_debugMelee`'s grapple left (a debug setting, off by default). A saber lock's push (`saberLockHits`) with decision 11.

Sessions (`docs/modernization/tools/predict/prediction_session.sh <bin folder> <home folder> <delay each way> <jitter> <frames per second> <seconds> <map> <bots>`, about 15 s more than the play; settings by the environment):

- `EXTRA="<cvar> <value>;..."` set once the map runs (the cheat cvars, the cgame's): `cg_predictShadow 1` (the paired measure), `cg_testChase 1` (the player chases the nearest bot; without it the scripted player swings at the walls and the bots seldom engage);
- saber locks: `EXTRA="g_saberLocking 1;g_debugSaberLocks 1;cg_testChase 1" BOTNAMES="Alora"` on `mp/duel1` with one bot (a lock happens only in a duel or the duel game type; `g_debugSaberLocks 1` locks every clash; Alora fights with a saber in each hand);
- a lift: `SETUP="setviewpos 2400 92 -20 0" MOVES=lift` on `mp/ffa3` without bots (`lift2`; `setviewpos` throws the player at 400 units a second along the yaw, so a small mover needs room);
- a private duel: `MOVES=duel EXTRA="g_privateDuel 1;bot_honorableduelacceptance 1;cg_testChase 1"` (the saber put away, then `engage_duel` at each round; the bot accepts only a player facing it with the saber away: no duel started in the sessions tried);
- a slope: `SETUP="setviewpos -640 -1184 70 180" MOVES=slope EXTRA="cg_showMiss 1"` on `mp/ffa3` without bots (the concrete ramp of 23 degrees, 128 units wide along y; the player stands and turns a quarter of a turn every 1.6 s; `cg_showMiss 1` prints each tick whose predicted animation is not the server's);
- `GAMETYPE` (3: duel), `BOTNAMES` (the bots' names in turn);
- a `wait` counts half frames on a client (the command buffer runs twice per frame): the script counts with it;
- `docs/modernization/tools/predict/ps_fields.sh <predictmiss.txt>` puts the fields' names; `pose_cmp.py <posetruth.txt> <posedrawn.txt>` compares the poses.

Part 3's leads (section 6, decision 9): the other entities as drawn against the server's (their places, angles and trajectories by type): finding 8 (the movers drawn between the server's 20 Hz instants, up to 50 ms of their move from where the server has them for a shot), finding 9 (the missiles drawn past their impact until the explosion's snapshot comes), a missing snapshot measured with loss and jitter (`net_jittersim`; a real network is the VPS); `posetruth` and `posedrawn` cover the players and the NPCs only, so the entities need a tool of the same kind first. Left by part 4 for plan step 13 (decision 5): decision 29 (the animations' start of a player coming into the snapshots, the largest drawn error left on `mp/ffa3`), decision 11 (a saber lock's push, so that the break the local player's prediction gives the opponent is the server's: drawn for 30 to 70 ms otherwise, section 9.7). Measuring aids still marked `TMP33`: the second prediction (`cg_predictShadow`, decision 8) and `com_demoAllSnapshots` (section 3), decided at the audit.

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

## 9. Part 4: the other players' poses ✅ (8 December 2026)

### 9.1 The starting measure, its causes

Live sessions of 40 s, 25 ms each way, 125 frames per second, `cg_testChase 1`, the tool corrected (section 3: a looping animation's frames compared modulo its length; section 4's frame percentiles counted the loop's end):

| quantity | `mp/ffa3`, 8 bots | `mp/duel1`, 4 bots |
|---|---|---|
| blade's tip at 40 units (mean, p95, p99) | 3.89, 11.1, 49.7 | 4.28, 13.8, 53.6 |
| torso's frame (p95, p99) | 3.0, 11.8 | 6.2, 10.8 |
| legs' yaw (p95, p99, degrees) | 1.1, 7.5 | 4.0, 10.0 |
| best shift of the drawn times | -2 ms | -2 ms |

The tip's error sorted by what else differs in the same frame (the first that applies; share of the squared error, `mp/duel1` and `mp/ffa3`; [../tools/predict/pose_causes.py](../tools/predict/pose_causes.py)): the torso's frame more than 0.3 off, 53 and 54 %; the legs' frame, 26 and 0.4 %; the 150 ms after an animation's start (its blend), 9 and 32 %; the legs' yaw, 5.5 and 4.8 %. Their causes, read in the code and seen in the files:

| difference | seen | the rule judged right |
|---|---|---|
| a half that starts the animation the other half plays: the client takes up the other's frame (`CG_SetLerpFrameAnimation`, the "wobbly spine"), the server restarts it at its first frame (`G_UpdateClientAnims`) | `BOTH_RUN2` after a swing: 1,126 of 3,075 frames off, 2.64 frames on average ([../tools/predict/pose_halves.py](../tools/predict/pose_halves.py), `mp/duel1`); a flip's end (`BOTH_FLIP_F`) played by the server's torso alone for 400 ms while its legs had landed | the client's: an animation of the whole body is drawn for both halves on one frame (decision 22) |
| the client's legs take up the torso's frame from a bone still in the torso's previous animation | a wall run's flip (`BOTH_FORCEWALLRUNFLIP_END`) frozen on its last frame: 111 of 128 frames | neither: only from a half that plays the animation and goes on with it (decision 23) |
| the client starts an animation and its blend at the first frame that draws it (`cg.time`), the server at the tick | the change drawn 2 ms later (median, 6 at p95); a run 0.16 frame behind | the tick, which the snapshot gives (decision 24) |
| the legs' yaw and the torso's pitch swung by the frame's length on the client, by a tick on the server (`BG_G2PlayerAngles`) | legs' yaw p99 7.5 to 10 degrees | the tick: the same at every frame rate (decision 25) |
| the speeds: the server twice as fast with rage, not faster with force speed, the transitions on the torso alone; the client and the movement code's timers 1.7 for the torso with rage, 1.3 and 1.7 for the legs' runs and walks, the transitions on both halves; the client re-timing a half whose speed changes | the strong style's transitions on the legs: `BOTH_T3_BL__R` 165 of 173 frames off, `BOTH_T3_BR__L` 97 of 100 (`mp/duel1`) | the movement code's, whose timers decide when an animation ends (decision 26) |

Found on the way: a saber lock's frame set again by the server at every tick with its blend, which cut the 150 ms blend after one tick, and the halves not set again after the lock unless their animation had changed (the client: once per frame change, both halves set again after it); a model without its lumbar bone (`noLumbar`) had its root bone set with the torso's animation on the client; the client's reads of a bone's frame (`G2API_GetBoneFrame`, `G2API_GetBoneAnim`) took Ghoul2's clock, not the time given, where `G2API_SetBoneAnim` takes the time given (`src/codemp/client/cl_cgameapi.cpp`; every cgame caller passed the drawn time); `cg_debugAnim` prints the legs' animation as the torso's and the other way.

### 9.2 Decisions 23 to 25 on the client, paired on demos

Demos recorded with every snapshot, played by each build at 8 ms a frame against the server's poses of the recording (the commit's server; decision 21). The tip's error (mean, p95, p99):

| client | `mp/duel1`, 40 s | `mp/ffa3`, 40 s | `mp/duel1`, 120 s |
|---|---|---|---|
| the commit's | 4.63, 14.9, 67.0 | 3.77, 10.5, 34.8 | 4.44, 14.1, 56.7 |
| decision 23 | the same (no case met) | the same | 4.27, 13.6, 52.4 (the wall run's flip: 110 of 243 frames off, then none) |
| and decision 24 | 4.10, 13.2, 67.9 | 2.96, 6.6, 21.1 | 3.83, 12.7, 53.8 |
| and decision 25 | 4.03, 12.9, 67.9 | 2.91, 6.5, 21.1 | 3.79, 12.6, 53.8 |

With decision 24 the best shift of the drawn times is 0 ms (-2 before); with decision 25 the legs' yaw and the torso's pitch are the server's to the thousandth of a degree (p99 0.001, the files' precision). The demo's play reproduces the live session within its noise (`mp/duel1`: 4.63 and 67.0 played, 4.63 and 67.4 live).

### 9.3 The shared function (decisions 22, 26, 27)

`BG_G2UpdateAnims` (`src/codemp/game/bg_panimate.cpp`) holds the rules for both: a half set when its animation, restart or speed changes, at the change's tick (the server's tick; on the client the snapshot's time kept per entity, `legsAnimTime`, `torsoAnimTime`, `animSpeedTime`, `forceFrameTime`, `cg_snapshot.cpp`); from its first frame, or at the other half's frame (decisions 22, 23), or at its own frame for a speed alone; the movement code's speeds; a saber lock's frame set when it changes, the halves set again after it. `G_UpdateClientAnims` and `CG_PlayerAnimation` call it; the swings' rule (`BG_G2PlayerSwingTo`, its state `bgPlayerSwing_t`) is shared the same way, the server's code moved unchanged (`golden: SAME` with it alone).

Live sessions with the new server and client (new games, not paired with section 9.2):

| quantity | `mp/duel1`, 4 bots, 40 s | `mp/ffa3`, 8 bots, 40 s | `mp/ffa3`, 8 bots, force powers allowed, 60 s |
|---|---|---|---|
| the tip (mean, p95, p99) | 1.72, 4.28, 8.6 | 3.28, 9.06, 55.7 | 3.28, 9.23, 44.1 |
| frames off by more than 0.3, the animation started while the player was drawn | 0 of 18,164 | 67 of 12,659 | 97 of 21,370 |
| the same, the animation started when the player came into the snapshots | 51 of 166 | 1,022 of 1,613 | 2,901 of 3,059 |
| the tip without those entries | 1.59, 4.21, 7.12 | 2.28, 5.61, 16.3 | 2.29, 5.32, 16.8 |

At every frame rate (`mp/duel1`, the demo played at 10, 8, 7 and 3 ms a frame; the commit's client on its demo, the new one on its own): the tip's mean 3.94, 4.63, 4.63 and 4.26 before, 1.71, 1.72, 1.76 and 1.71 after; p99 67 to 68 before, 8.3 to 10.5 after.

What is left is the player who comes into the snapshots (out of the potentially visible set, then in): its animations' start is not sent, so the client starts them at their first frame where the server may be anywhere in them. A candidate that kept the bones of a player back after an absence (the animation going on in step when unchanged) measured mixed on the same demos (`mp/ffa3`: tip p99 55.7 to 44.4, frames off at the entries 1,022 to 1,478; after an absence of 100 ms at most only: worse on all three) and is not kept.

The scenarios: `golden: DIFF` in 7 scenarios, each change turned off alone (a temporary switch, removed): the halves' frame taken up changes `ctf_flag_return_256_pickup64_rep3000` and `cty_flag_return_256_pickup64_rep3000` (the defender moves 8,014 units, 8,016 before), `saber_dual_throw_128` (saber against saber 31, 0 before), `saber_fast_throw_128` (wounds 17, saber against saber 50; 0 and 7 before) and, with the speeds (the reborn's force speed), `npc_reborn_64_rep10000` (wounds 142, 153 before), `saber_medium_idle_64_npcreborn_rep6000` (21, 19) and `force_push_3_128_npcreborn_rep4000` (21, 19); the re-timing and the saber lock's rule alone change none; with the two turned off, `golden: SAME`. The first differences (each scenario's server run alone with `posetruth`, against the build with the change turned off: [../tools/gamestats/scenario_poses.sh](../tools/gamestats/scenario_poses.sh)): the halves' frame at 950 ms of the free play, two bots' torsos starting the run at their legs' frame; the speeds at 30,970 ms, the Reborn NPC's fast transition `BOTH_T1_TR_TL` with its legs 1.5 times faster as its torso ([../tools/gamestats/GOLDEN.md](../tools/gamestats/GOLDEN.md) section 3.16). The golden of the day written again (28 lines; two runs the same file).

### 9.4 A broken arm (decision 28)

Read: the client keeps the broken arms it last applied (`ci->brokenLimbs`) only for a model that is not a humanoid (`localAnimIndex > 0`, against its comment), so that a humanoid with a broken arm differs at every frame and its animations were set again at every frame (`CG_RunLerpFrame`). Three sessions with `g_armBreakage 1` (`mp/ffa3`, 8 and 12 bots, 40, 90 and 180 s) broke no arm (the demos played with `cg_debugAnim -1`: 1,408 and 3,653 animations set, none set again at every frame). Reproduced with a temporary server command that broke an arm of each bot (`breakarms`, decision 30, removed afterwards), on a demo of `mp/duel1` with 4 bots, 40 s, played by the client before the shared function and by the new one: 26,855 animations set, about 4,900 per half for each of the two bots whose arm broke (one at every frame), against 822; the torso's frame off p99 9.2 frames against 0.001 (the legs kept their phase by taking up the torso's frame, the torso restarted at its first frame whenever its animation was not the legs'), the tip's mean 2.88 against 2.18, p99 20.2 against 9.5. With the shared function the bones no longer follow that test (a broken arm changes a saber transition's speed only, which re-times it on its frame), and the test now keeps the humanoids' broken arms.

### 9.5 Decisions 31 to 33

- The head of a player at a mounted gun (`BG_G2PlayerAngles`, a misc emplaced gun) turned by the static `dif`, the last legs' turn computed, another player's since its own is not computed there; now by none, its own (decision 31). The scenarios as before.
- The broken arm's bones, disabled since Raven's code (`#if 0`), one copy in `BG_G2AnimPart` with the shared function's names, compiled once enabled (decision 32); the arm to clear when healed found from the bones that play, without the client's `ci->brokenLimbs`.
- `cg_debugAnim` (decision 33).

### 9.6 Decision 13, the saber locks and Ghoul2's blends measured (8 December 2026)

- **Decision 13 measured**: the local player standing on the concrete ramp of `mp/ffa3` (23 degrees; section 7's slope session), 40 s, no bots: the slope's animations (`LEGS_LEFTUP1`, `LEGS_LEFTUP2`, `LEGS_RIGHTUP1`, `LEGS_RIGHTUP2`) played at 2,900 of 3,821 ticks, 1 tick with another legs animation than the server's (`LEGS_RIGHTUP1` predicted, `BOTH_SABERFAST_STANCE` on the server). The client reads the feet (`PM_FootSlopeTrace`) on its drawn skeleton of the local player, the animations started at the frame that first drew them, at the drawn time (`CL_G2API_GetBoltMatrix` takes Ghoul2's clock, not the time given); the server on the skeleton posed at the tick before (`WP_SaberPose`), at that tick (`sv.time`: a tick's commands run before the server's clock moves on, `SV_Frame`). A slope's animation depends on the feet's heights only, so on the legs' frame: the two differ only when the feet stand near one of the thresholds (4, 8, ... units). The session of saber locks below: none. Part 1's 860 ticks (a lock on a slope) not met again.
- **The saber locks with the new rules** (`mp/duel1`, Alora, `g_debugSaberLocks 1`, `cg_testChase 1`, 60 s): 2,887 ticks in a lock, 4 with the position or an animation off (part 1's end: 3,214 and 4), each at a lock's start, which the server decides. The other player as drawn: the tip mean 0.94, p95 2.6, p99 13.1 units. The torso's yaw written in the files is off by up to 63 degrees during a lock and is not a pose: a lock's angles are given (`BG_G2PlayerAnglesGiven`) and neither side updates the swing it writes. The tip's large errors:
  1. a lock's start: drawn from the snapshot that shows it (decision 24), posed by the server at the next tick: the lock is decided by the saber's traces after the tick's pose (`WP_SaberPose`, then `WP_SaberPositionUpdate`), and the bones set at the next pose with that pose's time (`G_UpdateClientAnims`, `level.tickTime`), so its blend starts a tick later on the server; the server's Ghoul2 sets an animation at its own clock whatever time it is given (`SV_G2API_SetBoneAnim`, `sv.time`);
  2. a lock's break: the local player's prediction gives the opponent the break it predicts (decision 12), not the server's (the push, `saberLockHits`, not sent: decision 11), drawn for 30 to 60 ms (2 in 60 s);
  3. Ghoul2's blends, below.
- **Ghoul2 starts a blend from a frame mirrored within its frame**: when an animation is replaced with a blend, the frame it was left at (`blendFrame`, 747.8) is evaluated between its two frames with the weights the wrong way round: 747.2; a whole frame, 748.0, at 749 (`EvaluateBone`, `src/shared/ghoul2/skeleton.cpp`, calls `AnimationBetween` with the integer frame where the following frame takes the fraction). Raven's code (`G2_TransformBone`, `codemp/renderer/tr_ghoul2.cpp`: `backlerp`, the fraction, weighs `(int)blendFrame` and `frontlerp` the following frame, the opposite of the animation's own frames a few lines below), kept by step 24 as it was. So at every change of animation with a blend the model jumps by up to a frame of the animation it leaves, then blends from there over 150 ms: the blade's tip 100 units in 10 ms when a dual sabers' swing bounces (`BOTH_A6__R__L` to `BOTH_H6_S6_TL`, the reference demo of `mp/duel1`, entity 2 at 50,210 ms: the tip goes from y 138.9 to 39.6 and comes back over the blend). The same code on both sides, so the server traces with the jump the clients draw. Measured with [../tools/predict/blend_pop.py](../tools/predict/blend_pop.py), the weights put right in a renderer built aside (not kept):

  | the blade's jump at a change of the torso's animation (excess: p99, largest, units) | Raven's weights | put right |
  |---|---|---|
  | the drawing, the reference demo of `mp/duel1` played by both (253 changes) | 20.9, 94.3 | 7.3, 7.7 |
  | the server's poses, `mp/duel1`, 4 bots, 40 s (344 changes; two games) | 16.5, 94.6 | 5.3, 10.3 |

  With both sides put right (live, `mp/duel1`, 4 bots, 40 s), the drawn blade against the server's: the tip mean 1.83, p99 7.0 (section 9.3: 1.72, 8.6). A lock's start, put right: 6 to 34 units at its first frame, none 150 ms later (50 to 105 before); the start's tick (item 1) left. The single player's renderers and Jedi Outcast's share the code; `test/ghoul2` checks it against Raven's rule (`G2_TransformBone` written again in the test).

### 9.7 Decisions 34 to 36 written (8 December 2026)

- **Decision 34**: `EvaluateBone` (`src/shared/ghoul2/skeleton.cpp`) evaluates the frame a blend left between its whole frame and the one after by its fraction (`AnimationBetween` called with the following frame first, as for the animation's own frames). `test/ghoul2`: a blend's first pose is the pose of the animation it leaves, between two frames (1.3) and on a whole frame (2) (Raven's weights: 16 and 40 degrees off, the check fails); its copy of Raven's `G2_TransformBone` keeps Raven's weights (a blend's frames compared, not its matrices). 0 failed check.
- **Decision 35**: `WP_SabersCheckLock` notes the tick (`gclient_t::saberLockStartTick`); `G_UpdateClientAnims` gives it as the lock frame's time when a lock was decided since the last pose and the bones play none yet; `SV_G2API_SetBoneAnim` (`src/codemp/server/sv_gameapi.cpp`) takes the time given; the game's other calls give `level.tickTime` (the inverse kinematics' arm, a model's loop at a spawn, the turbolaser; the commented copies too), the tick the server used whatever they gave; `GAME_API_VERSION` 8.
- **Decision 36**: nothing written (section 9.6's measure kept).
- The saber locks again (`mp/duel1`, Alora, `g_debugSaberLocks 1`, 60 s, both decisions): 3,608 ticks in a lock, 5 with the position or an animation off; a lock's start, the other player's tip 0 to 4 units off from its first frame (50 to 105 before decision 34, 6 to 34 with it alone); the tip mean 1.26, p95 3.4, p99 37.4, the frames above 30 units the two breaks the local player's prediction gave the opponent and the server did not (the opponent drawn losing for 70 ms, then winning: decisions 11 and 12).
- The scenarios: 57 lines in 14 scenarios, all from decision 34 (an engine built with Raven's weights and the module of the day: golden: SAME); explained in [../tools/gamestats/GOLDEN.md](../tools/gamestats/GOLDEN.md) section 3.17 (the first difference at 950 ms, a blend in the free play; the idle defender's right arm no longer met at the transitions); the golden written again (clang on Windows; two runs the same bytes). [../tools/gamestats/scenario_poses.sh](../tools/gamestats/scenario_poses.sh) takes an engine per run (`BUILD_A`, `BUILD_B`).
- The balance, the free games of 16 saber bots (3 maps, 10 seeds, 3 minutes each, [../tools/gamestats/free_games.sh](../tools/gamestats/free_games.sh), `gamestats_agg.py`) against the engine before decision 34 with the same module, per minute: swings 271.8 and 271.8 (0.0 %), wounds 268.1 and 270.2 (+0.8 %), damage 4,599 and 4,654 (+1.2 %), blocks 138.7 and 138.1 (-0.4 %), deaths 29.5 and 30.2 (+2.6 %), each within its standard error (2.5 to 4.4 % of the mean): decision 88's scale holds.

### 9.8 Step 24's decisions 115 and 116, finding 15 (8 December 2026)

- **Decision 115** (a body tested where it is at the instant, the blade along its path over the 50 ms before): the first contact of each blade with each body at an instant, against the body's origin at the contact's time (a temporary print and [../tools/predict/contact_move.py](../tools/predict/contact_move.py)), `mp/duel1`, 4 bots, 40 s: 86 contacts, the contact 34 ms before the instant on average (41 median, 50 at most); the body tested 4.4 units on average from where it was at the contact (median 2.8, p90 11.7, the largest 21.8), more than 2 units for 48 of the 86, more than 6 for 26 (the blade's body test is 3 thick, decision 88). The misses the body's place at the contact would have made hits are not counted. The test needs the body's place, angles and pose at the sub-step's tick: the server keeps only the instant's (one skeleton per player, posed at each tick, `WP_SaberPose`); and the damage counts the blade's path after the contact up to the instant (decision 110), so the traces cannot run at each tick without the samples to come.
- **Decision 116** (the thrown saber's lead): while it spins, the thrown saber's blades are sampled 50 ms ahead (`BG_EvaluateTrajectory` at `level.tickTime + 50`, `WP_SaberSampleBlade`), where the client draws it on its trajectory at the drawn time: 20 to 25 units ahead along its flight (a throw flies at 400 to 500 units a second) and 40 degrees ahead in its spin (800 degrees a second about its yaw), about 27 units at the tip of a blade of 40. No other player's throw in a session of 60 s of `mp/duel1` with the force powers allowed (the local player's are not drawn by `posedrawn`).
- **Finding 15** (a look target's drawn place): a player with a saber turns its head to the nearest enemy it sees (`WP_SaberStartMissileBlockCheck`), a humanoid NPC to its own target, a Rancor's victim to the Rancor; the server turns the head to the target's current origin at the pose; the client to its `lerpOrigin`, which the drawing sets in the entities' order (a target of a higher number read at its place of the frame before, by a frame's move: 8 ms at 125 frames per second, 3 at 333), and for the local player its predicted place, ahead of the server's by about a round trip. The head alone; neither `posetruth` nor `posedrawn` wrote the head's angles.

### 9.9 Decisions 37 to 41 written and measured (8 December 2026)

- **Decision 37** (the thrown saber at the tick): 18 lines in 4 scenarios of throws ([../tools/gamestats/GOLDEN.md](../tools/gamestats/GOLDEN.md) section 3.18), the lead put back alone: golden: SAME.
- **Decision 38** (a look target at the frame's time): live, `mp/ffa3`, 4 bots, a Rancor and a Reborn NPC, the rule before and after on the same frames (a temporary second yaw): the yaw to the local player off by 3.9 degrees on average (a bot) and 2.1 (an NPC, p99 21), now 0.000 and 0.06 (p99 1.2); to an NPC 0.03 and 0.34 before, 0.15 and 2.9 after, the server placing the NPCs a tick late (decision 39).
- **Decision 39** (the NPCs think before the poses, `G_RunFrame`): found with decision 38, an NPC was posed before it thought in the tick, a tick behind the snapshot that sends it (the Reborn drawn fitting the server's poses best with the drawn times shifted by +10 ms, p99 1.44 units against 9.4 unshifted); now a pass of the NPCs' thinks before the poses, their force powers and saber's traces after the poses as the players'. 62 lines in 14 scenarios with NPCs or vehicles (a game module with the pass turned off and the module of the day otherwise the same).
- **Decision 40** (each sub-step's traces test the bodies at its tick, step 24's decision 115), behind `g_saberRewind` (`TMP33`) while measured: each body within reach of another's lit blade or thrown saber kept at each tick between two instants (its place, its model's angles, a copy of its Ghoul2 instance with its skeleton, `G2API_CopyGhoul2Pose`, `G2_CopyPose`); at each sub-step the bodies whose box meets the sub-step's sweep, at its tick or at the instant, moved to their place and pose of the tick (one met at the instant without a pose kept then taken out); the Ghoul2 test of a body at the time it was posed at (`SV_G2API_CollisionDetect` takes the time given); the merged sub-steps (decision 111) split back into their ticks only where a body may meet them. Measured:
  - the paired comparison (`g_saberRewind 2`: the game's rule left, both rules traced on the same sub-steps, `mp/ffa3` and `mp/duel1`, 16 bots, 60 s, seed 5): 1,392 and 2,366 bodies met at an instant; 92 and 197 met by the instant's rule alone (the blade where the body would be later), 91 and 184 by the tick's alone (the blade where the body was); a bot running at 258 units a second met 20.5 units from where it was, another at 599 missed where it was;
  - each optimization checked exact: the bodies met by the tick's rule the same, line for line, as the first form's;
  - the server's tick (`tick_windows.sh`, the machine quiet, the lowest of three rounds, against the same code with the switch at 0): the first form +37 to +45 % (one round while a game ran), the bodies moved only where a sweep meets them and the poses kept only near a blade +21 to +28 %, with decision 41 +16 to +21 %, the merged sub-steps split only near a body +11 to +18 %, no copy at an instant's own tick: `mp/ffa3` 101.3 to 117.1 us (+15.6 %), `mp/ctf5` 104.5 to 121.7 (+16.5 %), `mp/ffa2` 101.0 to 109.9 (+8.8 %); against the code before decision 41: +11.2, +10.4 and +4.6 %; what is left (a profile): the Ghoul2 tests of the bodies near a blade at each tick, each pose's trees and surfaces, the copies;
  - the memory: the server's peak working set 45 to 59 MB (16 bots);
  - 166 lines in 52 saber scenarios; the free games of 16 saber bots, per minute: wounds 270.2 and 270.2, damage 4,654 and 4,644 (-0.2 %), deaths 30.2 and 30.2, swings +1.5 %, blocks +4.3 %, each within its standard error.
- **Decision 41** (Ghoul2's test skins a surface only when a sweep may reach it): found while measuring decision 40, 93 % of the surfaces skinned for the traces were never reached by a sweep (`mp/ffa3`, 2 minutes: 400,000 skinned, 27,791 reached). Each surface's vertices boxed by bone in the rest pose when the model is read (`ghoul2::BoxVerticesByBone`); a surface prepared for the traces bounded by its bones' boxes moved by their matrices (`ghoul2::BoundSurfaceByBones`: an affine map takes a box to a box it holds exactly, the weights mix the bones' places), skinned at the first sweep that may reach that bound, its box then its vertices' (`G2_PrepareTraceSurface`, `G2_SweepSurface`, the three games); a surface whose weights are not convex, and the client's gore, skinned at once. The same decisions as before: the scenarios the same bytes with the two engines, `test/ghoul2` checking the bound holds every skinned vertex (6,077 vertices under random matrices); the server's tick -4.0, -4.9 and -4.1 % (the same games).

### 9.10 The part's end (8 December 2026)

- Decision 29 with plan step 13 (listed there).
- Decision 40's switch and its measuring modes removed: the bodies always tested at each sub-step's tick; the copies of the poses freed with the game (`WP_FreeBodyPoses`). The scenarios as the switch's run (the same bytes); the golden written again: decisions 37 (18 lines), 39 (62) and 40 (166), each turned off alone giving the run before it ([../tools/gamestats/GOLDEN.md](../tools/gamestats/GOLDEN.md) sections 3.18 to 3.20); two runs the same bytes.
- The single player: Jedi Academy's and Jedi Outcast's four scripted sessions ([../tools/collision/sp_sessions.sh](../tools/collision/sp_sessions.sh)) with the renderers of the day, with every surface skinned at once and with Raven's weights of a blend: the player's place and the entities' list the same in all four (a coarse check: the list names the entities only); the fuzzers of Ghoul2 (the single player's and Jedi Outcast's calls, the multiplayer's, the skeleton, the mesh, the files), 2 minutes each: no finding.
- The starting measure again (live, 25 ms each way, 125 frames per second, 40 s): `mp/duel1`, 4 bots, the tip mean 1.79, p95 4.36, p99 9.3 units (4.28, 13.8, 53.6 at the part's start), the legs' yaw and the frames p99 0.001; `mp/ffa3`, 8 bots, 2.47, 5.93, 36.5 (3.89, 11.1, 49.7), the players coming into the snapshots (decision 29) left.
- The server's tick (`tick_windows.sh`, 16 bots, the lowest of three rounds, against the part's base commit built in a worktree): `mp/ffa3` 101.8 to 117.4 µs (+15.3 %), `mp/ctf5` 107.3 to 121.3 (+13.0 %), `mp/ffa2` 103.5 to 110.3 (+6.6 %).
- clang-tidy of `modernjk_ghoul2` at zero (two findings fixed: `Q_fabsf` for `std::fabs`, a weight's range refusing a NaN); clang-format 23 on every changed file.
- The VM validations ALL OK (9 December 2026): GCC 15 and Clang 23 on Linux, MSVC on Windows, every preset's build and `ctest` (23 of 23).
- [../CHANGES.md](../CHANGES.md) sections 69 and 70.
