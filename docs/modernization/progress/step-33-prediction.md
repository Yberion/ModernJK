# Step 33: the client's prediction and interpolation reviewed again

Plan step 33 ([../PLAN.md](../PLAN.md)): the client's side read again whole, as the server computes it (the local player's prediction, the interpolation and extrapolation of the other players and entities, the client's traces, the clocks, the vehicles), every difference from the server's result listed, measured, shown before and after, and removed where the client has the data. This page holds the step's decisions, its parts, how it is measured and how to resume. The survey and its sources are in [../surveys/client-prediction.md](../surveys/client-prediction.md).

What earlier steps did on the client, not redone here: step 14's part 6 (the other players interpolated only) and part 10 (the review of the prediction: `predictmiss`, the movers at the server's 20 Hz instant, the unsent fields carried over a snapshot, the prediction from the newest snapshot, the commands made at the tick's start; [step-14-fixed-tick.md](step-14-fixed-tick.md) sections 13 and 14), its part 11 (the drawn delay of the other players kept as it is, section 17); step 24's part 6 (the client's clipping of the entities by the server's rules, decisions 77 to 80) and part 7 (the cgame's Ghoul2 test the server's, decision 81; [step-24-collision.md](step-24-collision.md) sections 2.7 and 12).

## 1. Parts

| part | what | state |
|---|---|---|
| 0 | the survey with sources; the inventory (every client function that computes again what the server computes, every `_GAME`/`_CGAME` block of the shared code classed as intended, a difference or a defect); the measuring tools (what the client draws of the others against the server's state, a latency simulator); the starting measure; the decisions | ✅ done (8 December 2026): decisions 7 to 10, the VM validations ALL OK, `golden: SAME` |
| 1 | the local player's prediction: the movement code's inputs, the player state, the predicted events, the animations, the correction of an error (`cg.predictedError`) | ✅ done (8 December 2026): decisions 7 and 11 to 20, `golden: SAME`, the VM validations ALL OK: section 8 |
| 2 | the movers and the vehicles | ✅ done (9 December 2026): decisions 51 to 61, the golden written again (section 12.4), the VM validations ALL OK, section 12 |
| 3 | the other entities: their places, angles, trajectories by type, the missiles, the events' entities, a missing snapshot | ✅ done (9 December 2026): decisions 42 to 48, the golden written again (section 10.3), the VM validations ALL OK, section 10 |
| 4 | the other players: their animations, the legs' and torso's yaw, the saber's blade as drawn against the server's pose; step 24's decisions 115 and 116 | ✅ done (8 December 2026): decisions 21 to 41, the golden written again (section 9.9), the VM validations ALL OK, section 9 |
| 5 | the clocks and the delays (the decisions of 14 and 15 November 2026 kept unless a new fact is measured: whole milliseconds, the drawn delay not equalised) | ✅ done (9 December 2026): decisions 63 to 69 (the drawn delay and the whole milliseconds kept, measuring tools on a dedicated server, the command clock's breathing measured), `golden: SAME`, no VM validation (measuring tools only), section 14 |
| 5b | the input read and the commands sent outside the frames' loop (decision 69): a survey with sources, a prototype measured | ✅ done (9 December 2026): the survey, the breathing measured on a player's machine and kept, no code changed (decisions 70 and 71), section 15 |
| 6 | the single player (Jedi Academy and Jedi Outcast, a server at 20 Hz in the same process; read in part 6: no prediction, the local player interpolated between snapshots and smoothed), with the same tools | ✅ done (11 December 2026): decisions 73 to 108, decisions 73, 74, 77 to 80, 91, 101 and 102 written, decision 75 written but its second step (step 36): the turns, the blades and the muzzles, the body's points, the blade's length and the water, the Ghoul2 test of the hits on the pose, the tick and the saber's hits measured, section 17 |
| 7 | the audit | ✅ done (12 December 2026): decisions 109 to 133, the VM validations ALL OK, section 18 |
| 8 | the step's end | ✅ done (12 December 2026): decisions 134 to 152, the single player tried by hand, every weapon gone through, the defects found fixed, the scenarios `golden: SAME` with clang, MSVC and GCC 15, the step's tick on Windows and the VPS, the VM validations ALL OK, section 19 |

The order of parts 1 to 6 is 1, 4, 3, 2, 5, 6 since part 0's end (decision 9), part 5b between 5 and 6 (decision 69). Each part ends with its checks (the scenarios, the tick, the VM validations) before the next starts.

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

Decided at part 3 (9 December 2026), after its starting measure (section 10.1); each built behind a switch and measured before it is kept:

42. **The movers moved at each tick on the server**: their place at the tick's time and their push at each tick; their thinks, the end of a move (`reached`) and a blocked mover's effect (`blocked`) on the 20 Hz instants as before; the prediction moves them at each tick (decision 15 at each tick); the client still draws them on their trajectory, then at most a tick from the server's place (finding 8).
43. **A missile drawn stopped at the first wall or mover its path meets** since the server's last instant, until the snapshot that holds its explosion or its new trajectory: the client traces the path with the server's collision code against the world and the movers, not the players (finding 9).
44. **The missiles and the items moved at each tick on the server**, their traces over each tick against the targets of that tick, if it is not too costly: its tick, the golden and the balance measured before it is kept.
45. **The local player's missiles left drawn from the server's snapshots** (finding 17): not predicted.
46. **A lost snapshot: the other players' swings take a step for each tick of the gap** from the next snapshot's state, as the server takes one at each tick (finding 18); kept only if measured better at `net_losssim 5`. The change a lost snapshot held still starts at the next snapshot's tick (decision 29 gives its tick with plan step 13).

Decided at part 3 (9 December 2026), after section 10.2:

47. **A missile's trace that starts in the box of an entity whose model it tests is judged by the model**: `G_RunMissile` takes its contact with the model on its path, as for a trace that enters the box, in place of a contact with the box at its start (`startsolid`) without the model's test; on the 20 Hz instants too (a missile starting in a box: a shot at point blank, a slow missile's step ending in a box); then decision 44 measured again.
48. **A missile's box in the entity state, with plan step 13's format change** (decision 5): the client traces the drawn missile's stop (decision 43) with the server's box, for every missile (the weapons', the NPCs', the vehicles'), sent once when the missile appears; a point until then.

Decided after part 3 (9 December 2026), after a dying player's blade's measure (section 11):

49. **A dying player's blade drawn off from the snapshot that shows the death**, as the server has none from that tick (no trace, no sample, the saber's box empty): its length 0 at once (`CG_Player`), in place of a retraction begun in the death's first pose that the next snapshot cuts.
50. **The frame drawn on the tick of an animation the traces set** (a death, a bounce, a parry) left counted by `pose_cmp.py` and `big_tips.py` (a script not kept: decision 126), written in section 7: `posetruth` writes a tick's pose before the tick's traces, the frame drawn at that tick shows the snapshot built after them.

Decided at part 2 (9 December 2026), after its starting measure (section 12.1):

51. **The vehicle's fields the client keeps to itself put back between two predictions** (`Vehicle_t`: the impacts' debounce `m_iHitDebounce`, the turbo's `m_iTurboTime`, the flags `m_ulFlags`, the others the reading finds): saved at each predicted tick and those of the snapshot's tick restored at the start of each prediction, no byte; then sent in the vehicle's state with plan step 13's format change (decision 5), exact whatever the client predicted before.
52. **The turbo timed by the command's time on both sides** (`ProcessMoveCommands`, `ProcessOrientCommands`: the server's `level.time` where the client has `cmd.serverTime`, the speeders, the fighters and the animals): each pilot's turbo by its own commands; the vehicles' scenarios measured for the golden.
53. **The vehicle's command (finding 6) measured on a fighter first**, then decided: the server's has neither the strafe nor the jump, the client's has them; no effect on a swoop.
54. **The other vehicles measured before the corrections are written**: a walker (the AT-ST), an animal (the tauntaun), a fighter, and a vehicle on a mover in a demo (finding 13).
55. **`posetruth` writes a vehicle's orientation** (`vehOrientation`, the angles the server collides with) in place of its view angles, which the client does not draw.
56. **A player's wall flip drawn 5 units off in height** (seen in part 2's scenario, `BOTH_WALL_FLIP_LEFT`) looked at after part 2's decisions.

Decided at part 2 (9 December 2026), after the other vehicles' measure (section 12.2):

57. **The rider's place from the vehicle's pose at the tick** (row R9): the vehicles' animations through the shared function of part 4 (`BG_G2UpdateAnims`), the driver bolt evaluated at the tick's time on both sides, in place of `level.time` and `cg.time`.
58. **The vehicle's animation run in the prediction of the piloted vehicle** (`AnimateVehicle`, rows A4 and W3), which the rider's place follows (decision 57).
59. **A fighter's gravity by the server's rule in the shared code** (row F14), measured once a fighter flies in a session.
60. **A fighter's session on `mp/siege_korriban` in siege**, as the golden's scenario where the bots' X-wing flies, the player in a team; before decision 53.

Decided at part 2 (9 December 2026), after the fighter's flight (section 12.2):

61. **The vehicle's command given to the movement code the same on both sides** (finding 6): the client's without the strafe and the jump, the attack buttons only, as the server's (`ClientThink_real`); no difference measured on a swoop or a fighter, the same rule on both sides (as decision 20).

Decided after part 2 (9 December 2026), after decision 56's measure (section 13):

62. **The movers moved before the poses**: a pass of the movers after the NPCs' thinks and before the players' and NPCs' poses (as the NPCs' thinks, decision 39), so that a player or an NPC a mover pushes is posed, its blade sampled and its body tested where the snapshot sends it, and every trace of the tick meets the mover at its place of the tick, whatever the entities' numbers.

Decided at part 5 (9 December 2026), after its starting measure (section 14.1):

63. **The drawn delay of the other players kept as it is** (decision 10 decided again): each frame rate at its smallest delay that never passes the newest snapshot, as VALORANT's ("directly dependent on simulation tick rate (and render framerate on clients)", [../surveys/client-prediction/02-interpolation.md](../surveys/client-prediction/02-interpolation.md) section 1), adaptive to the jitter and the loss as Overwatch's, Unity's and Fusion's; not a delay in time, which would cost 8.5 ms at 100 frames per second, 3.5 at 125 and 2 at 144 for the same instant at every frame rate.
64. **The clocks kept in whole milliseconds** (the decision of 14 November 2026): no new fact.
65. **The measuring tools of part 5 kept**: the latency simulator on the datagrams, the session script's `DEDICATED=1`, `clock_stats.py` (section 3).
66. **The command after its tick at 100 frames per second looked at**: its cause, then a before and after.

Decided at part 5 (9 December 2026), after section 14.2's first measures:

67. **A command's input read late by a frame's work left as it is**: fewer than 1 % of the commands, 2 to 5 ms, covered by the input margin.
68. **The client's stalls of 24 to 31 ms measured in a session alone** before their cause is looked for (section 14.2: the deferred players' models loaded at the first scoreboard, kept).

Decided at part 5's end (9 December 2026), after the command clock's breathing was measured (section 14.2):

69. **The input read and the commands sent outside the frames' loop studied, in a part of its own (5b) right after part 5**, so that a frame's work never delays a command: first a survey with sources of what other engines do (a thread or a timer for the input, what SDL allows on the window's thread), then a prototype measured against the command clock's breathing (the lagometer's cyan) and the commands made late, at 100, 125, 144 and 333 frames per second.

Decided at part 5b (9 December 2026), after its survey (section 15.1):

70. **The command clock's breathing measured on a player's machine first**, before a prototype: the three designs the survey leaves (the frames placed around the commands' instants, a commands' thread, the renderer on a thread of its own) were not kept: the first delays the frame, the third may show the image a frame later (Unreal's `r.OneFrameThreadLag`), the second is a large change for a gain to be sized.
71. **The breathing kept as it is**, after that measure (section 15.2): 0.8 ms above the clock's target on average, no command after its tick.

Decided after part 5b (9 December 2026), after the extrapolation's review (section 16):

72. **The other players' extrapolation made right and kept off**: every defect the reading and the measures found corrected, precision and reactivity first, the drawing unchanged (a player held at its last place while no later snapshot is there).

Decided at part 6 (10 December 2026), after its starting measure (section 17.2):

73. **The single player's local player drawn as the game holds it**, the cgame and the game being one module: the player state after the newest command the server ran, in place of the interpolation between two snapshots and the smoothing at each frame (`cg_smoothPlayerPos`, `cg_smoothPlayerPlat`, `cg_smoothPlayerPlatAccel` removed, their purpose gone); on a moving mover, moved as far as the drawn mover is from the server's; its events and view changes issued from that state at each frame, no longer when a snapshot comes.
74. **The command made at the frame's clock and run by the server before the frame is drawn** (`CL_Frame`), the player's animations started at its command's time.
75. **The blades, the muzzles and the poses taken by the server from its own pose at its tick**, as the multiplayer does (`WP_SaberPose`), the animations started at the tick, the cgame drawing the poses and the places at the same time and no longer writing into the server's state.
76. **The single player's world kept at 20 Hz in this step**, a plan step proposed for the single player's server at the multiplayer's tick, to study with a survey with sources and measures (the AI, ICARUS, the processor).
77. **The single player's dead prediction removed** with decision 73: the `Pmove` loop behind `if (1)`, the triggers' and items' prediction, the prediction error's decay (`cg_errorDecay`), the predicted teleport (`cg.hyperspace`).
78. **Jedi Outcast's `CG_SetClientViewAngles` written as Jedi Academy's**, in one function the two games share.
79. **The measuring tools kept**, written once for the two games: the blades and the poses in the multiplayer's format (`posetruth`, `posedrawn`, read by `pose_cmp.py` as it is), the local player's delay and the other entities in lines of their own, the session script and its analysis in [../tools/predict/](../tools/predict/).

Decided at part 6 (10 December 2026), after decisions 73, 74, 77 and 78 were written:

80. **The code the two single players alone share in their tree, `src/code`**, which Jedi Outcast already builds from (its engine, `qcommon/q_shared.cpp`, `Rufl/hstring.cpp`, `ui/gameinfo.cpp`), compiled by each game module against its own headers; `src/shared` keeps only what the three games share (GUIDELINES section 6). The same for decision 75's pose and decision 79's tools.

Decided at part 6 (10 December 2026), before decision 75's first step, after the turns were measured (section 17.4):

81. **The single player's turns made time-based at the look they had at 85 frames per second**, Raven's default frame cap (`com_maxfps 85` in the original source): each rule (the legs, the look at a target, a talking head's bob, a droid's head, the AT-ST's legs) keeps its form, its constants by time taken from its constants by frame at 85 frames per second; the multiplayer's legs swing (1,300 degrees a second) not taken, the single player keeping its own look.

Decided at part 6 (10 December 2026), at decision 75's second step (section 17.4):

82. **The single player's animations kept on Raven's clock in this step** (started at the last drawn frame's time, `CG_AnimationStartTime`), a plan step added to start them at the server's tick (step 36): the game and the drawing share one Ghoul2 instance, and an animation the server starts at its tick would be drawn up to 56 ms before its start, which Ghoul2 shows as the new animation's first frame without its blend (a jump at each change); the ways out (the animation before kept until the new one starts, in the renderers' Ghoul2 code; a second instance for the drawing, as the multiplayer's client has) wait for the renderers' Ghoul2 code written once (step 34) and the single player's tick (step 35, which would bring the lead from about 56 ms to about 10). Decision 75's other steps go on with the server posing at its tick on that clock: the blades, muzzles and points from the server's pose (the bodies where the server has them, whatever the frame rate and the view), the Ghoul2 test of the hits at the same time.

Decided at part 6 (10 December 2026), before decision 75's third step (section 17.4):

83. **The player's eye computed by the server in the first person view, its muzzle the drawn barrel**: the eye (the force powers, the lines of sight, the NPCs' aim at the player) the server's place and view height, not the camera the cgame smooths (its bob, about 1.5 units at 300 u/s; a step it climbs over 200 ms, up to 18 units under the eye; a crouch over 100 ms; a landing's dip over 150 ms); the muzzle in the first person view still the drawn weapon's barrel, which the cgame writes (the one exception), as the game's own rule from the eye (`CalcMuzzlePoint`'s offsets by weapon) starts a shot 13.5 to 35.9 units from the drawn barrel (the median; the pistol, the blaster, the bowcaster).
84. **The AT-ST's guns alternated at each shot**, switched by the shot itself (`WP_ATSTMainFire`, as the saboteur's pistols in `WP_FireBryarPistol`; `CalcMuzzlePoint`, which switched them at each call, also gives the AI's aim: written so on 11 December 2026), in place of the cgame's alternation at each drawn frame (`cent->gent->count`), which made the gun that fires depend on the frame's parity.
85. **The blade's length grown by the server at each pose** (each tick, each of the player's commands) at the cgame's rate (a tenth of its length every 100 ms), kept with the pose and drawn between two poses, the traces taking the tick's length.

Decided at part 6 (11 December 2026), at decision 75's third step (section 17.5):

86. **A body posed again after its move, before its events** (`G_PoseMoved` in `ClientThink_real`, before `ClientEvents`): its shots and its saber's trace leave the muzzle and the blades of the same instant (0 ms; 50 ms for an NPC posed at the tick's end only, one command for the player posed after it); the poses at the tick's end and after the player's command kept, made again at the same time for what happens after the events. Two poses for each body that moves, at each tick or command.

Decided at part 6 (11 December 2026), at decision 75's fourth step (section 17.8):

87. **The Ghoul2 test of the hits on the body's newest pose**: the server's test (`SV_ClipMoveToEntities`) takes the body from the game (`game_export_t::PoseForHitTest`, `G_PoseForHitTest`): the newest pose's bones set on its model, its animations at the pose's time on Raven's clock (`poseRecord_t::animTime`), its angles (their pitch and roll too) and its place raised by its scale as the drawing raises it; in place of the bones last set on the model (the drawing's at the last frame or a pose's), the animations at the last frame's time (`Com_Ghoul2Time()`), the legs' yaw alone and the place not raised. A body not posed yet (a level's first frames, a body new at its number: its newest pose more than 200 ms from the tick) is tested as before; the entities that are not bodies too.
88. **A test while a frame is drawn gives the drawn bones back**: a body a test poses while a frame is drawn (the force speed's slow motion runs the saber trace of a body with the force speed in the drawing, `CG_Player`) has its drawn bones set again before the scene is rendered, which reads them (`G_PoseFrameStart` at the frame's start, `G_PoseFrameRender` before `cgi_R_RenderScene`).

Decided at part 6 (11 December 2026), at decision 75's fifth step (section 17.9), the multiplayer's sources unchanged since the part's base (`golden: SAME`):

89. **The poses' cost on the single player's tick profiled, then cut where it is not needed**: the tick measured against the part's base, +100 to +143 µs with seven bodies; a profile first (samply), the cuts decided on it (decisions 91 and 92), then one run with every build.
90. **The saber's hits counted in an arena**: Jedi Academy's `mp/duel1` and Jedi Outcast's `duel_pit` loaded in the single player, three reborns against Kyle and Luke, the player still, ten seeds a game and a build, each game replayed by its seed (`fixedtime`, `com_debugSeed` on the command line); the two builds' games part at their first different trace, so their counts compare as samples.
91. **A Ghoul2 model's pointers kept while the renderer's models stay the same**: `G2_SetupModelPointers` (the single player's renderer) returns at once for a model set up under the renderer's current models (`R_ModelGeneration()`, which `R_ModelInit` and the freeing of models change; `CGhoul2Info::mSetupGeneration`, outside the saved fields), in place of looking the model up by its name at each Ghoul2 call (`RE_RegisterModel`: a hash of the name in lower case and a comparison of the strings, twice for each bolt's matrix). A model's file is set only on a model not set up since (`G2API_InitGhoul2Model`, the load).
92. **The pose at the tick's end kept for a body posed after its move**: it takes what the events and the AI changed after the move (an animation an event or the AI starts), which the AI's reads of the next tick and the drawing take.
93. **A fixed frame scaled by the timescale** (`Com_ModifyMsec`, `fixedtime` times `timescale`), so that a fast session ends an opening cinematic's skip: written, measured, withdrawn by decision 96.
94. **The saber's hits' change since the part's base searched before it is judged**: the locks, their wins, the stab downs and the hits by animation counted in the arenas, the commit found by halves, the element of decision 87 by a temporary switch.
95. **The scaled model's raise kept in the test of the hits** (decision 87): the body tested where it is drawn; a stab down on a reborn (scale 0.94, 1.44 units lower than its model unraised) lands about 4 times instead of 7 to 8.
96. **Decision 93 withdrawn**: the skip of Jedi Outcast's `yavin_swamp` opening cinematic never ends in a fast session with it either (its camera is never turned off, 1,648 s of game passed in one session); `fixedtime` takes the place of the timescale as before; the fast sessions on levels without an opening cinematic.
97. **Jedi Outcast's fight measured on ten seeds a build**: its three games' difference was the games' spread.

Decided at part 6 (11 December 2026), at decision 79 (section 17.10):

98. **The single player's lasting logs, decision 79's list alone**: `posetruth` (the game's command: each body at each of its poses, the multiplayer's `p` and `b` lines) and `posedrawn` (the cgame's command: each body as drawn at `cg.time`, the player too, drawn at its pose; the frame's local player, `f`, and the NPCs and movers, `e`, in lines of their own), written once for the two games (`src/code/game/g_pose.cpp`); `pose_cmp.py` given `--tick` (the server's two poses around a drawn frame at most that far apart: 50 for the single player, 10 the multiplayer's default, its results unchanged). The temporary log's other lines removed (the animations' starts, the shots' muzzles, the traces' blades and lengths, the points at the tick, the test of the hits, the bones set back), their checks done and their numbers in this document.
99. **Every analysis that fed a number of the part kept** in `docs/modernization/tools/predict/` (`sp_*.py`, `find_ents.py`): those of the kept lines on the new logs, the others with the log and the commit they read named in their header, and the two measuring patches (`sp_tick_patch.py`, `sp_saber_patch.py`) as files.
100. **The single player's session script kept**: `docs/modernization/tools/predict/sp_session.sh` (its moves, `FAST=1`, `PREFIX` for a profiler, `NOLOG`), the two logs open over its measure, its limits written in its header.

Decided at part 6's end (11 December 2026, section 17.11):

101. **A rider's and a rancor's or wampa's victim's place no longer written by the drawing**: the server's own (`AttachRiders`, `G_HeldByMonster`), the body drawn at the drawn bolt.
102. **The sand creature's victim placed by the server** (`G_HeldBySandCreature`, `g_active.cpp`): at the bolt of the creature's mouth where the server has the creature, its yaw the bolt's, after the victim's move and before its pose; the drawing no longer writes its place nor its yaw.
103. **The weapon key's saber left** (`CG_Weapon_f` turns the player's saber on or off in the game's state when its console command runs, at most a frame before the command would): the player's own action.
104. **The emplaced guns and the E-Web left**: their aim and muzzle set by the drawing (`cg_ents.cpp`, the chair in `CG_Player`), a few levels, a frame.
105. **The bodies without Ghoul2 left**: the mouse droid and the training remote (`mouse`, `remote`, `remote_sp`: md3 models, the only ones of the two games, no saber) keep their points computed by the drawing and written into the game's state, as before part 6.
106. **The slow motion's saber trace left run by the drawing** (the force speed: `WP_SabersDamageTrace` in `CG_Player`, for each drawn body with a saber and the force speed), the blades it traces the server's poses.
107. **Jedi Outcast's `yavin_swamp` opening cinematic in a fast session left** (the measuring tool only; the arenas instead).
108. **Decisions 101 and 102 measured on grabs**: the sand creatures of `t1_danger` woken by their targets (`t435` to `t437`) with the player on the sand, the rancor of the multiplayer's `mp/siege_desert` loaded in the single player, the player facing it (the level `t2_rancor`'s rancor waits for its script, a spawned monster does nothing).

Decided at part 7 (12 December 2026), after the audit's findings (section 18), each verified in the code and, where it shows in a game, reproduced before it was fixed:

109. **Decision 91's cache set up again when a model's animation file changes**: `G2API_SetAnimIndex` (each animation's start in Jedi Academy, the level's cinematic file `_humanoid_<map>.gla` of 32 levels for the cinematics' animations) changed the file's offset while `G2_SetupModelPointers` returned the pointers of the file before, until the next level; the offset's change now sets the model up again.
110. **The piloted vehicle's effects debounced by the drawing's own timer**: the vehicle's state put back at each prediction (decision 51) restored `m_iLastFXTime`, which only the drawing writes; it is now kept across the putting back.
111. **The piloted vehicle's animation changes dated by the snapshots when nothing predicts it**: in a demo, following a player or with `cg_noPredict 1`, as the other entities' (decision 57 dated them by the prediction alone).
112. **The drawing's traces meet a brush model where the frame draws it** (`cg.time`); the prediction's where the server has it (`cg.physicsTime`), which the prediction left at its newest command.
113. **The damage a mover's push deals on the 20 Hz instants**: a crusher's, a rotating mover's impact, a body crushed, as its `blocked` function; the push at each tick (decision 42).
114. **A door turned back from its place at that place's time**: `Use_BinaryMover_Go` turned a moving door back from the logic clock's time, up to 40 ms before the place it holds since the movers move at each tick (decision 42); it turns back at the time of its place (`moverTime`, its last move).
115. **A bounce's time from the time the tick's trace started at**: a missile's or an item's first tick after its launch on the logic clock (`CreateMissile`, `LaunchItem`) starts at its launch, not at the previous tick (decision 44).
116. **A lock's break that the prediction makes, with plan step 13's `saberLockHits` (decision 11)**: the opponent's break copied without its time (a dual or staff lock) and the loser's animation never given by the client (`PM_SaberLockLoseAnim`, two single sabers), written and measured once the breaks are predicted; not reproduced now (none predicted in a session of three breaks); with `fd.saberAnimLevelBase`, which decision 17's rule reads and the server does not send.
117. **The single player's ridden vehicle and held body measured first**: the camera at the player's server place while the vehicle or the monster is drawn between two ticks.
118. **A rotating mover checked in the levels first**: the player is not carried by one in the levels' data (section 18); the translation's correction alone (decision 73) left.
119. **The single player's turns that Raven moved at each drawn frame by the real time under a timescale** (the force speed's slow motion: the legs, the look, a droid's head, the AT-ST's legs), as they turned at 85 frames a second (decision 81); a talking head's bob and the blades' lengths, which Raven moved by the frame's game time, by the game's time.
120. **Jedi Outcast's player's events during the force speed kept** (decision 78's shared file issues them as Jedi Academy does; Jedi Outcast skipped them while the timescale was under 1).
121. **The single player's last animations on Raven's clock**: Jedi Outcast's starts without a blend and both games' `PM_SetAnimFrame` (a saber lock's frame) at `CG_AnimationStartTime`, the spine's correction at the pose's animations' time.
122. **The single player's pose independent of the view**: its turns' state reset by the server's pose (a body new at its number, a teleport), no longer by the cgame's snapshot (a body coming back into the PVS); a look at the player taken at the server's eye (decision 83), not at the drawn camera.
123. **Decision 16 whole**: the items the prediction touches are those of the snapshot it starts from, each by its state there.
124. **The multiplayer's small differences**: the predicted vehicle blended as the server blends it whatever `cg_animBlend`; the turbo's shift sound on the command clock; the loopback's ring keeping the newest 16 packets when nothing is delayed, as before the latency simulator.
125. **The measuring aids decided**: the second prediction (`cg_predictShadow`) removed; `com_demoAllSnapshots`, `cg_testOrbit` and `probeopen` kept as measuring tools, through the project's scanning and math (GUIDELINES section 7).
126. **`big_tips.py` and `fg_cmp.py`, never committed, named as such**: the counts of the first from `pose_cmp.py`'s runs, the free games compared by `gamestats_agg.py`.
127. **The rules' fixes**: the orphans (`CG_AdjustPositionForMover`, `lastForcedFrame`, the swing's `torsoYawing`, the single player's `thisFrameTeleport` and predicted teleport's view), the includes (GUIDELINES section 4), `CG_PoseBody`, `CG_PoseDrawn` and `CG_BodyPoints` written once (`src/code/cgame/cg_pose.cpp`), the comments, a commented call, a declaration written twice, a precondition asserted, `fabsf` through `q_libm.h`.
128. **The single player's small defects**: the drawing no longer lets a rancor's or a wampa's victim go (the server does); a body new at its number has its drawn blades' lengths cleared (the turn on's sound); the poses' logs closed and the poses forgotten at the game's shutdown.
129. **Explicit state where a value also meant none** (GUIDELINES section 6): an animation part set on its bone, a swing done, an entity's animation changes dated, an extrapolation state received, the piloted vehicle of the last snapshot read, the time of the pose being made.
130. **The latency simulator's streams as every stream** (GUIDELINES section 7): an enumerator each in `randStream_t`, seeded from `com_debugSeed` at each level's start when it is set, else from the clock.
131. **The documents corrected**: this page, the plan, the progress page and the tools' headers.
132. **CHANGES.md's sections 68 to 72 and the sections before them made true** at this part's commit; the single player's section at part 8.

Decided at part 7 (12 December 2026), after decision 117's measure (section 18.1):

133. **The single player's view on the carrier as the frame draws it**: the player carried by the vehicle it rides or the monster that holds it moved as far as the drawn carrier is from the server's (`CG_PlayerCarrierOffset`, each game's own part of `CG_PredictPlayerState`), as decision 73 moves it with a mover; the vehicle, which the server moves at its ticks alone, not drawn at the game's state (it would step at 20 Hz).

Decided at part 8, the step's end (12 December 2026):

134. **The single player's two sections of [../CHANGES.md](../CHANGES.md)** (decision 132), in its group R as the multiplayer's: section 73, the local player drawn when its command runs (decisions 73, 74, 77, 78, 117 and 133), and section 74, the bodies posed by the server (decisions 75, 80 to 108, 109, 119 to 122 and 128), each with its table before and now; two items of the summary, two rows of the delays (the player's command to the screen, the age of the blade a tick traces), the header.
135. **CHANGES.md's section 65 and the summary's item 33 made true**: a blow meets the body as the server poses it (decision 87), no longer as the last frame drew it; the section's title and the links to it with them.
136. **Plan step 35 an idea in no order**, taken only if decided, as step 32.
137. **The session tried by hand: the single player's two games**; the multiplayer was tried by hand on the VPS, nothing found.
138. **The step's server tick against its base, `f120648ad`**, on Windows (clang) and on the VPS (GCC 15), as at step 24's end: each part was measured against its own base on its own day, the whole step never, Linux never.
139. **The scenarios with MSVC and GCC 15**, as at step 24's end: each part ran them with clang alone.
140. **`mp/siege_desert`'s crash in the single player traced to its origin**: OpenJK's own build, then the step's base, then the commits between where it starts; this branch's fixed, OpenJK's noted in plan step 16.
141. **Jedi Academy's `glGetError() = 0x501` at a saved game's load traced the same way**, fixed if it can be, whichever its origin.
142. **Decision 133 measured with a rancor that moves while it holds the player**.
143. **The clang-tidy target `ghoul2_fuzz_calls` repaired in this part** (section 18.2).

Decided at part 8 (12 December 2026), after Jedi Outcast's session tried by hand (`kejim_post`):

144. **Jedi Outcast's player's events played once, by Jedi Academy's rule**: the game copies the player's newest event into its entity after each command (`ClientThink_real`, Raven's code), so that the cgame played each a second time when the snapshot came (Raven's comment in `CG_TransitionSnapshot`: "double events for the player"); Jedi Academy's `CG_TransitionEntity` leaves entity 0's events out, Jedi Outcast's did not (Raven's source, OpenJK). Before decision 73 the two came in the same frame and the second sound replaced the first in its slot: one shot heard; since it, the first at the command and the second with the next snapshot, 86 and 89 ms later (measured): a shot's sound cut and played again as its bolt appears. Now one `EV_FIRE_WEAPON` a shot (measured).
145. **Jedi Outcast's saber set up before its model is attached at a weapon change** (`PM_FinishWeaponChange`): a saber the player never held, given by `give`, was attached before `WP_SaberInitBladeData` chose its model, so that the first switch to it showed neither hilt nor blade until the second (Raven's code, OpenJK's too; a picked up or scripted saber is set up first). Now drawn at the first switch (`kejim_post`, a screenshot).
146. **The single player's shot heard before its missile is seen: a prototype measured first**, then decided: the player's missile drawn from the game's state from its launch, at the player's time, to its impact (the cgame shares the game module, as decision 73 draws the player). Measured (the shot's `EV_FIRE_WEAPON` played against its missile's first drawn frame, the blaster, 125 frames per second): before decision 73 both in the same frame, the whole 59 to 66 ms after the command; since it the sound at the command and the missile with the world, at 20 Hz between two snapshots: 64 ms later in Jedi Outcast (`kejim_post`, 62 to 65 ms of game), 64 to 80 in Jedi Academy (`t2_trip`), 248 to 400 real ms under Jedi Outcast's force speed at its level 3 (`timescale` 0.25: 62 to 100 ms of game). The multiplayer's own missiles drawn from the snapshots (decision 45: 72 to 77 ms after the predicted shot at 25 ms each way) looked at after the single player's prototype, taken if their risk is low.
150. **The single player's player's missile launched at its command's time** (decision 146's measure): the server ran the player's command 5 to 41 ms before its own clock (`level.time`, the last 20 Hz frame's time: 12 shots of Jedi Outcast's `kejim_post`), and dated the missile it made from that clock (`CreateMissile`), so that the shot flew from 5 to 41 ms after its command; now its trajectory starts at the command's time and its first trace from there (the bounces' and impacts' time from the launch, not from the previous frame, as the multiplayer's decision 115), in the two games; the cgame draws the player's missiles from the game's state as soon as they exist, at the drawn world's time, a missile not yet launched at that time at its start: the bolt leaves the muzzle with its sound, on the trajectory its snapshot then brings, without a jump. The launch's mark lives until the missile's first run and is not saved.
151. **The single players' missile stopped or turned when the drawn world reaches the place**: the game stops a missile at an impact (`G_MissileImpact`: stationary at the impact's place) or turns it at a bounce at its frame, some 35 ms ahead of the drawn world, and the drawing, which reads the game's flight, jumped 78 to 91 units in a frame to the wall (Raven's code; the step's base too), then waited for the explosion; now drawn along the flight the drawn snapshot holds up to the place of the change (`CG_MissileFlightBeforeChange`), the player's missile stopped before any snapshot held it too: every step of a flight at its speed (24 shots, 0 faster than 2,300 units a second, the step's base 78 to 91 units in one frame).
152. **`mp/siege_desert`'s crash in the single player looked into** (decision 140 found it OpenJK's: OpenJK's build, the step's base and its end crash the same, in a release build only, the debug build playing the same session through): its stack taken in a release build with its symbols, lldb attached to the game started without it (so that the system's heap is a plain start's), then decided: a defect a level of the games can reach fixed here, one this map alone reaches noted in plan step 16.
147. **A missile's effect cut at the shot's start**: the cgame gives the effects system the missile's start (its trajectory's base), and every line of the effect that would reach behind it is shortened there; the missile drawn as soon as its snapshot comes, its trail over the path it flew alone, every missile at once (one parameter more in the cgame's effect call, its interface's version raised); the same cut in the two single players' effects systems once decision 146's prototype draws a missile from its launch.
149. **A window opened without the focus knows it**: `com_unfocused` takes the window's real focus when the window is made, in place of 0 until a first loss of the focus, which a window shown without being activated (the scripted sessions') never gets; found by a gamepad shaking at the shots of a scripted session in the background (`MotorsFrame` stills the motors only while `com_unfocused` is 1); the view turned by the mouse (`engine.cpp`, the relative mouse while `com_unfocused` is 0) and the unfocused frame rate follow the same state. Measured before its fix (the cvar's value in a window opened in the background), then after.
148. **Every weapon gone through by scripted sessions, the multiplayer first, then the two single players**: each weapon's primary and alternate fire, in the first and the third person view; screenshots of the shot's first frames, its start against the drawn barrel, its events (one each), each missile effect's length behind the missile against the distance flown at its first drawn frame (the effects' files); each defect reproduced and shown before and after, then a session by hand. Asked after the multiplayer's blaster was seen shooting from the body: its effect (`effects/blaster/shot.efx`) a line from 16 units ahead of the bolt to 90 behind it; before the step the bolt first drawn after 50 to 56 ms of flight (115 units and more), the line always ahead of the muzzle (0 shots of 20); since the step after 10 to 54 ms, the line reaching behind the shot's start, past the camera, in 12 shots of 20 (`mp/duel1`, a listen server, 125 frames per second).

## 3. The measuring tools (part 0, 8 December 2026)

- **The latency simulator**: `net_delaysim` (milliseconds each loopback packet takes, each way) and `net_jittersim` (up to that many more at random, from a stream of its own so that the engine's draws stay as they are, seeded from `com_debugSeed` at each level's start when it is set since decision 130; the order kept), in `src/codemp/qcommon/net_chan.cpp`. A delayed packet is dated when its delay ends, as the receive thread dates a datagram, so the clocks (the input margin, the command clock) see a real latency; the loopback's ring holds 64 packets instead of 16 (the packets in flight). Off by default, and then the same packets: the ring keeps the newest 16 as before (decision 124; its 64 slots take 134 KB more). A listen server only: a datagram over UDP is not delayed (no measure needs it; a real network is the VPS).
- **`predictmiss`** (step 14 part 10) also compares the first prediction of each tick, the one made from the oldest snapshot, which the player saw first: its error is that of the whole horizon of the prediction (6 ticks at 50 ms of round trip), where the last prediction of a tick starts a single tick from the server's state since a snapshot comes at every tick. The position misses of both are sorted by cause as before.
- **`posetruth`** (a server command, `src/codemp/game/w_saber.cpp`) writes at each tick the pose the server gives each player and NPC for its saber's traces (`WP_SaberPose`): its origin, view angles, animations and their frames, the legs' and torso's turns, each blade's sample. **`posedrawn`** (a cgame command, `src/codemp/cgame/cg_players.cpp`) writes the same for every other player and NPC as each frame draws it. [../tools/predict/pose_cmp.py](../tools/predict/pose_cmp.py) compares a drawn frame with the server's two ticks around its time interpolated (the server's own model of the blade between its samples), and finds the shift of the drawn times that fits best (a drawn blade late or ahead).
- **[../tools/predict/prediction_session.sh](../tools/predict/prediction_session.sh)**: a listen server with saber bots (sabers and force jump only, no saber locks, as the bots' games of `gamestats`), the player running, strafing, jumping, turning and attacking among them, the client silent and its window not taking the focus; the three files over the scripted part; the delay, the jitter, the frame rate, the length, the map, the bots and more settings as arguments. 40 s of play take 55 s.
- **The paired A/B** (kept for the step, decision 8): a second prediction of each frame from the same snapshot with the same commands and the candidate rules on (`cg_predictShadow`), its states kept apart and compared with the server's on the same ticks by `predictmiss`; removed at the audit (decision 125), `predictmiss` keeping its counts of the animations, the view, the movers and a duel's countdown. Two sessions in real time do not play the same game: four runs of the same build on `mp/duel1` gave 0 to 45 ticks of contact misses of the first prediction, which hides any small difference; the paired measure has no such noise. Its limits: it does not run while the player is on a vehicle (the vehicle's state, `Vehicle_t`, lives outside the player state and is not put back), and the second prediction touches the triggers again (the jump pads move it as the first; an item the first prediction picked up is not picked up again). Its code and the candidate rules' switches are marked `TMP33` (`src/codemp/cgame/cg_predict.cpp`, `cg_xcvar.h`).
- The sessions' files (`predictmiss.txt`, `posetruth.txt`, `posedrawn.txt`) are not kept: the numbers are in section 4. A session plays in real time, so running it again gives another game, the same within the noise above.
- Added in part 4 (8 December 2026): `posetruth` ends each pose's line with the legs' and the torso's loop lengths, and `pose_cmp.py` compares a looping animation's frames modulo it, across the loop's end between two ticks too (a frame drawn just before the end and the server's just after it counted the loop's whole length: 25.8 frames for a delay of 0.16); [../tools/predict/pose_demo.sh](../tools/predict/pose_demo.sh) plays a demo at a fixed frame time (`fixedtime`) and writes `posedrawn.txt` over it, `CGAME=<dll>` with another build's cgame, `EXTRA` more settings (decision 21); the demo is recorded by `prediction_session.sh` with `SETUP="record <name>"` and `com_demoAllSnapshots 1` (a cheat setting, `TMP33`, `src/codemp/qcommon/demo_record.cpp`): a demo keeps one snapshot in two otherwise (plan step 14, 15 November 2026, for the file's size), which it plays interpolated over 20 ms, an animation's change then shown up to a tick late (98 of 9,132 frames). [../tools/predict/pose_causes.py](../tools/predict/pose_causes.py) sorts the blade's errors by what else differs in the frame and splits the frames by the players' entries into the snapshots; [../tools/predict/pose_halves.py](../tools/predict/pose_halves.py) gives a half's frame errors by animation (the names read from `anims.h`); [../tools/gamestats/scenario_poses.sh](../tools/gamestats/scenario_poses.sh) runs one scenario's server with two game modules writing their poses and prints the first that differ.
- Added in part 4 (8 December 2026, sections 9.6 to 9.8): [../tools/predict/blend_pop.py](../tools/predict/blend_pop.py) gives the blade's jump at each change of a player's torso animation in a `posetruth.txt` or a `posedrawn.txt` (the tip's move across the change against its moves before and after); the session script's `MOVES=slope`; [../tools/predict/contact_move.py](../tools/predict/contact_move.py) how far a body met by a blade had moved between the contact and the instant it is tested at; [../tools/gamestats/free_games.sh](../tools/gamestats/free_games.sh) the free games of 16 saber bots for the balance.
- Found on the way: a `wait` of the command buffer counts half frames on a client, which runs the buffer twice per frame (`Com_Frame`, before the server's frame and before the client's), as Quake 3 did; the session script counts with it, the engine is unchanged.
- Added in part 3 (9 December 2026, section 10): **`enttruth`** (a server command, `src/codemp/game/g_main.cpp`) writes at the end of each tick, when the snapshot is built, every entity sent to the clients that is neither a player nor an NPC and that moves or carries an event: its place and angles for the hits (`r.currentOrigin`, `r.currentAngles`), its owner, weapon, trajectory's type and start time, its event; **`entdrawn`** (a cgame command, `src/codemp/cgame/cg_ents.cpp`) writes the same entities as each frame draws them and every event the cgame plays, the local player's predicted ones included; [../tools/predict/ent_cmp.py](../tools/predict/ent_cmp.py) compares a drawn frame with the server's state at the last tick before it, by type (the movers' angles too), measures how far and how long a missile is drawn past its impact and past each change of its trajectory, the explosion's place and time, and when a new missile is first drawn (the local player's from its predicted shot); a saber in flight is left to `pose_cmp.py` (its hits are its blades'). **`net_losssim`** (`src/codemp/qcommon/net_chan.cpp`, beside `net_delaysim`): the percentage of the loopback's packets lost, each way, from a stream of its own (`net_dropsim` acts on UDP datagrams only). The session script's `WEAPONS=1` (every weapon and force power), `MOVES=shoot` (a weapon given by `SETUP`, the attack held while strafing) and `MOVES=watch` (no move, for a spectator following a scenario's bot).
- Added in part 5 (9 December 2026, section 14): the latency simulator on the datagrams too (`NET_SimulatedArrival`, `src/codemp/qcommon/net_chan.cpp`; `NET_Receive`, `net_ip.cpp`): a datagram kept until its simulated arrival when it is received, dated with it, in its order, lost by `net_losssim`, from streams of their own; off by default, and then nothing changes. The session script's `DEDICATED=1`: a dedicated server on the machine (under lldb, as `gamestats_windows.sh` runs it) and the client connected to it over UDP, each delaying what it receives, so that the server's ticks keep their own timing (on a listen server they run in the client's frames, so the arrivals follow the frames); the server's commands by `rcon`. The session prints the client's `netstats` and the server's `svnetstats` over the scripted part; [../tools/predict/clock_stats.py](../tools/predict/clock_stats.py) puts each session's clocks on a line.
- Added after part 5b (9 December 2026, section 16): **`extrapmiss`** (a cgame command, `src/codemp/cgame/cg_ents.cpp`): at each snapshot, every other player's and NPC's extrapolation from the state received 10 to 250 ms earlier against the snapshot's place and angles (the extrapolation, the trajectory as sent, the place held), written to `extrapmiss.txt` by horizon, on the ground and in the air; the session script runs it beside `predictmiss`.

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
| 6 | the single player's `cgame/cg_predict.cpp` and its entities' places (`src/code`, `src/codeJK2`) | read in part 6 (section 17.1) |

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

Part 0 is done and committed (8 December 2026). Part 1 is done and committed (section 8, decisions 7 and 11 to 20, the VM validations ALL OK). Part 4 is done and committed (section 9, decisions 21 to 41, the VM validations ALL OK; decision 29 with plan step 13). Part 3 is done and committed (section 10, decisions 42 to 48, the VM validations ALL OK; decision 48 with plan step 13). A dying player's blade is measured and decided (section 11, decisions 49 and 50). Part 2 is done and committed (section 12, decisions 51 to 61, the VM validations ALL OK; a game import added, `GAME_API_VERSION` 9). A player a mover pushes is measured and decided (section 13, decisions 56 and 62, the VM validations ALL OK). Part 5 is measured and decided (section 14, decisions 63 to 69; no VM validation, the engine's change a measuring tool off by default, decided 9 December 2026). Part 5b is done (section 15, decisions 70 and 71, no code changed). The other players' extrapolation reviewed, made right and kept off (section 16, decision 72). Part 6 is done and committed (section 17, decisions 73 to 108): decisions 73, 74, 77, 78 and 80 written and committed, decision 75's first step written (the turns by time, section 17.4) and its third step (the blades and the muzzles, section 17.5; the body's points, section 17.6; the blade's length and the water, section 17.7) its fourth step (the Ghoul2 test of the hits on the body's newest pose, section 17.8) and its fifth (the server's tick and the saber's hits, decision 91 written, section 17.9), decision 79 (the measuring tools, section 17.10) and the part's end (decisions 101 to 108, section 17.11); next part 7, the audit; left at its end: the weapon key's saber, the emplaced guns, the bodies without Ghoul2, the slow motion's saber trace (decisions 103 to 107); the single player's measuring tools since decision 79: the commands `posetruth` and `posedrawn`, `sp_session.sh`, `pose_cmp.py --tick 50` and `sp_cmp.py` (section 17.10, recipes below). Part 7, the audit, is done (section 18, decisions 109 to 133). Part 8, the step's end, is done (section 19, decisions 134 to 152): the step is done (12 December 2026). The second prediction (`cg_predictShadow`) was removed at the audit (decision 125): a candidate rule is measured behind a temporary switch, by two builds or two sessions.

- Build: `ninja -C build/windows-clang-release` (the cgame's target is `bin/cgamex86_64.dll`), the scenarios `bash docs/modernization/tools/gamestats/scenarios.sh <prefix> <jampgamex86_64.dll>`.
- A session: `bash docs/modernization/tools/predict/prediction_session.sh <bin folder> <home folder> 25 0 125 40 mp/duel1 4`; then `<home>/base/predictmiss.txt` and `python docs/modernization/tools/predict/pose_cmp.py <home>/base/posetruth.txt <home>/base/posedrawn.txt`.
- The survey: [../surveys/client-prediction.md](../surveys/client-prediction.md), the page the parts use, with its two reports kept as they were written for their sources and quotes (`01-prediction.md`, `02-interpolation.md`); the shared code's blocks: `03-shared-blocks.md`, `04-vehicle-blocks.md` beside them.

Part 4's recipes (section 9; the reference demos and their server poses are not kept in the repository: recorded again when needed):

- a reference demo with the server's poses: `SETUP="record ref" EXTRA="cg_testChase 1;com_demoAllSnapshots 1" bash docs/modernization/tools/predict/prediction_session.sh <bin folder> <home folder> 25 0 125 40 mp/duel1 4`, then `<home>/base/demos/ref.dm_26` and `<home>/base/posetruth.txt` (a server change needs a new recording: the poses are the recording server's);
- a client's play of it: `CGAME=<cgame dll> bash docs/modernization/tools/predict/pose_demo.sh <bin folder> <home folder> <demo> 8 40` (`EXTRA="cg_debugAnim -1"` for the animations set), then `pose_cmp.py`, `pose_causes.py`, `pose_halves.py <truth> <drawn> src/codemp/game/anims.h torso|legs`; each candidate's cgame copied aside, so that the same demo plays the builds one after the other;
- the frame rates: the same demo at 10, 8, 7 and 3 ms a frame;
- a frame drawn exactly on the tick of an animation the traces set (a death, a bounce, a parry) counts as off (decision 50): `posetruth` writes the tick's pose before the tick's traces, the frame shows the snapshot built after them; `big_tips.py`'s count (a script not kept, decision 126; `pose_cmp.py` gives the frames off) is the session's total, every run of frames included;
- the deaths: `python docs/modernization/tools/predict/death_cmp.py <truth> <drawn> src/codemp/game/anims.h` (each death of another player: the server's and the drawn blade samples inside it, the body's origin and frame against the server's);
- the force powers: `EXTRA="...;g_forcePowerDisable 0"` (the bots use speed and rage);
- a golden difference: each change behind a temporary switch, a game module built per switch (`BUILD=<folder>` for a change in the engine: a dedicated server built aside), `scenarios.sh <prefix> <dll>` per module, then `scenario_poses.sh` on a changed scenario (its line of `scenarios.sh`'s cases; `BUILD_A`, `BUILD_B` an engine per run) with the module of the day and the one with the change off.

Part 5's recipes (section 14):

- the clocks on a real server's timing: `DEDICATED=1 PORT=<port> bash docs/modernization/tools/predict/prediction_session.sh <bin folder> <home folder> 25 <jitter> <frames per second> 40 mp/duel1 4` (the bin folder with `modernjkded.x86_64.exe`; a port per session run in parallel; the loss by `EXTRA="net_losssim 5"`, set on both sides), then `python -I docs/modernization/tools/predict/clock_stats.py <home folder>...`; the frame rates 100, 125, 144 (`com_maxfps 144`: frames of 6.94 ms, as a vertical sync at 144 Hz) and 333.

Part 2's recipes (section 12):

- the vehicles: the single player's `t2_trip` loaded in the multiplayer (`mp` map argument `t2_trip`, game type 0, no bots), steered by `cg_testOrbit` along a track of two half circles (`"-6848 -20064 -3584 -20064 700"`) or a circle (`"-5000 -20150 600"` for the X-wing), `MOVES=ride` (`RIDE_ALT=0` no alternate attack, `RIDE_STRAFE=1` a strafe, `RIDE_UP=1` the jump held each round's first second); `probeopen` finds room for another track (a top view of where a box stands free, by the game's collision);
- boarding, each vehicle by its `SETUP`: the map's swoop at the start: `sv_saberswitch;+lookdown;-lookdown;+use;-use;+lookup;-lookup` with `cl_pitchspeed 200`; the AT-ST: `setviewpos -6000 -19500 1700 0;echo settle;echo settle;npc spawn vehicle atst_vehicle;setviewpos -5760 -19500 1700 0;echo settle;echo settle;+use;-use` (spawned on the player, it has no contents until the player is moved clear); the tauntaun: `...;sv_saberswitch;npc spawn vehicle tauntaun;setviewpos -5720 -19500.8 1500 0;echo settle;echo settle;+lookdown;-lookdown;+use;-use;+lookup;-lookup` with `cl_pitchspeed 82` (its box 16 units each way, 32 high: used looking down at 70 degrees); the X-wing, spawned at the top of a jump (on the ground it does not take off): `setviewpos -4328 -20576 1600 0;echo settle;echo settle;+moveup!;wait 250;npc spawn vehicle x-wing;-moveup;+back;echo w;-back;+lookdown;-lookdown;+use;-use;+lookup;-lookup;echo board;echo board;echo board` with `cl_pitchspeed 140` (the session script's `SETUP` takes `wait <ms>` and a command ending with `!`, followed by no wait);
- the measures: `predictmiss.txt`'s `vehicle` lines (the vehicle's last and first prediction, its fields, a `vtick` line for each tick its first prediction is off), `python docs/modernization/tools/predict/vehicle_miss_runs.py <predictmiss.txt>` (those ticks by cause), `ent_pose.py <truth> <drawn> <entity>...` (an entity's drawn place and yaw, the other players' vehicles); a pair of sessions in parallel on the same steered path for a switch's A/B (the laps the same); `docs/modernization/tools/collision/big_movers.py` (the movers wide enough to carry a vehicle);
- the other players' vehicles: `BOTNAMES="Jedi Reborn" MOVES=watch SETUP="team spectator;follow 1;scenario vehicle 10 swoop_mp ride rep=4000"` on `mp/ffa3` with 2 bots (the scenario's swoop drives only with `rep=4000`).

Part 6's recipes (section 17, the single player; the scripts in `docs/modernization/tools/predict/`):

- a session: `bash docs/modernization/tools/predict/sp_session.sh <bin folder> <home folder> <ja|jo> [frames per second, 125] [seconds, 30] [level]` (the bin folder a copy of the build's whole `bin`, its renderers included: the game folder's MSVC renderer drops the level's load), Jedi Academy on `t2_rancor`, Jedi Outcast on `yavin_swamp` by default; the settings by the environment: `NPCS`, `SETUP` and `POST` (commands before and after the NPCs), `EXTRA` (cvars), `WEAPON` (1 the saber, 3 the blaster; a weapon in the third person view with `EXTRA="cg_gunAutoFirst 0"`), `THIRD`, `MOVES` (`lift`, `plat`, `turn`, `strafe`, `throw`, `toggle`, `save`, `still`, `speed`); then `python -I docs/modernization/tools/predict/pose_cmp.py --tick 50 <home>/base/posetruth.txt <home>/base/posedrawn.txt` and `sp_cmp.py <home>/base/posedrawn.txt`;
- a fast session, `FAST=1`: the frames back to back, `fixedtime` and `com_debugSeed` (`SEED`, 7 by default) on the command line, a game of 60 s in about 15 s and the same seed replaying the same game; not on a level whose opening cinematic has no skip script (Jedi Outcast's `yavin_swamp`: its skip never ends, nothing drawn); the arenas, Jedi Academy's `mp/duel1` and Jedi Outcast's `duel_pit`, loaded as single player levels (their multiplayer spawn points ignored);
- the tick, the commands and the frames timed, the saber's hits and locks logged: `python -I docs/modernization/tools/predict/sp_tick_patch.py <tree>` then `sp_saber_patch.py <tree>` (never committed), the sessions with `MODERNJK_TICKLOG` and `MODERNJK_DMGLOG`, `FAST=1 NOLOG=1`, the games pinned to logical cores 20 to 23 by a watcher, the virtual machines off; `sp_tick.py <folder>`, `sp_saber.py <folder> <Jedi Academy anims.h> <Jedi Outcast anims.h>`;
- a profile: `PREFIX="<samply.exe> record --save-only --rate 8000 --unstable-presymbolicate -o <file> --"` with the build of `build/collision-prof` (`-g -gdwarf -gcodeview`, PDBs), then `PROF_PROCESS=modernjk_sp PROF_ROOT=SV_Frame python -I docs/modernization/tools/prof/server_report.py <file> <file>.syms.json` (`openjo_sp` for Jedi Outcast);
- the level's entities: `find_ents.py <word> <pk3>...` (the AT-ST that fights: `t2_dpred`, `SETUP="use its_alive;use script_startatst;setviewpos -1500 -1088 60 180" NPCS=" " MOVES=still`).

Part 3's recipes (section 10):

- the entities drawn against the server's: every session also writes `enttruth.txt` and `entdrawn.txt`; `python -I docs/modernization/tools/predict/ent_cmp.py <home>/base/enttruth.txt <home>/base/entdrawn.txt src/codemp/game/bg_public.h` (the places by type, the missiles past what stops them, the explosions, the new missiles);
- the missiles: `WEAPONS=1 MOVES=shoot SETUP="give all;weapon <n>" EXTRA="cg_testChase 1"` on `mp/duel1` with 4 bots (the console's weapon number is the weapon's minus 2: 3 the blaster, 5 the bowcaster, 9 the rocket launcher; 10, the thermal detonator, threw nothing); shots into a body: `WEAPONS=1 MOVES=watch BOTNAMES="Jedi Reborn" SETUP="team spectator;follow 1;scenario weapon 30 5 0 500"` on `mp/ffa3` with 2 bots;
- a lost snapshot: `EXTRA="net_losssim 5"` (the loopback's packets lost, each way); the jitter: the session's fourth argument (`net_jittersim`);
- a server change's tick and golden: a game module built per variant with the default changed (`g_xcvar.h`), `tick_windows.sh` with `REF_BIN` and `NEW_BIN` folders holding `modernjkded.x86_64.exe` and the module, `PREMAP="g_weaponDisable 0;g_forcePowerDisable 0"` for the weapons; the part's base commit built in a worktree (`git worktree add --detach`, `cmake --preset windows-clang-release`, then only `bin/modernjkded.x86_64.exe` and `bin/jampgamex86_64.dll`); the free games with the weapons: `PREMAP=... free_games.sh` and `gamestats_agg.py` (the page named `fg_cmp.py`, never kept: decision 126);
- a defect's cause in the game module: a temporary print, the scenario alone (`BUILD=<bin> GAMESTATS_DIR=<folder> SEED=1 FAST=1 MAP=mp/ffa3 GAMETYPE=0 BOTS="Jedi Reborn" SCENARIO="weapon 48 11 1" PREMAP=... gamestats_windows.sh 1 "<tag>|<dll>"`); the scenarios' hit locations are in their statistics (`hit location statistics`).

The findings of section 5.3 at part 4's end:

| finding | state |
|---|---|
| 1 (the other players where the last frame drew them), 2 (the solid list's states) | ✅ decision 7 |
| 3 (the saber lock's view), 4 (the other players' states for the movement code), 5 (the items) | ✅ decisions 14, 12, 16 |
| 6 (the vehicle's command) | ✅ decision 61 (part 2) |
| 7 (the server's think before the move) | ✅ the saber styles and a duel's countdown (decisions 17, 18); in space (`inSpaceIndex`, not sent) with decision 5; the use button debounced in a vehicle left (not measured in part 2) |
| 8 (the movers drawn between the server's instants), 9 (the missiles drawn past their impact) | ✅ decisions 42, 43 and 44 (part 3) |
| 16 (a missile drawn past a change of its trajectory), 17 (the local player's missiles a round trip late), 18 (a lost snapshot's swings) | ✅ decisions 43 and 44; 45 (left); 46 (part 3) |
| 10 (the animations started at the frame's time), 11 (the turns advanced by the frame's length), 15 (a look target's drawn place) | ✅ decisions 24, 25, 38 |
| 12 (the movers at the snapshot's instant for every predicted tick) | ✅ decision 15 |
| 13 (the piloted vehicle drawn without the mover's carry) | ✅ gone since part 3 (read in part 2, section 12.2) |
| 14 (the movement code's model for a model that is not a humanoid) | ✅ decision 20 |

The shared code's blocks (section 5.2): the movement code's computable defects done (decisions 12, 19); the vehicles' rows (boarding, firing, impacts, the camera of a homing lock, `Vehicle_t` not put back) in part 2; a breakable glass (its material not sent) with decision 5; `g_debugMelee`'s grapple left (a debug setting, off by default). A saber lock's push (`saberLockHits`) with decision 11.

Sessions (`docs/modernization/tools/predict/prediction_session.sh <bin folder> <home folder> <delay each way> <jitter> <frames per second> <seconds> <map> <bots>`, about 15 s more than the play; settings by the environment):

- `EXTRA="<cvar> <value>;..."` set once the map runs (the cheat cvars, the cgame's): `cg_testChase 1` (the player chases the nearest bot; without it the scripted player swings at the walls and the bots seldom engage);
- saber locks: `EXTRA="g_saberLocking 1;g_debugSaberLocks 1;cg_testChase 1" BOTNAMES="Alora"` on `mp/duel1` with one bot (a lock happens only in a duel or the duel game type; `g_debugSaberLocks 1` locks every clash; Alora fights with a saber in each hand);
- a lift: `SETUP="setviewpos 2400 92 -20 0" MOVES=lift` on `mp/ffa3` without bots (`lift2`; `setviewpos` throws the player at 400 units a second along the yaw, so a small mover needs room);
- a private duel: `MOVES=duel EXTRA="g_privateDuel 1;bot_honorableduelacceptance 1;cg_testChase 1"` (the saber put away, then `engage_duel` at each round; the bot accepts only a player facing it with the saber away: no duel started in the sessions tried);
- a slope: `SETUP="setviewpos -640 -1184 70 180" MOVES=slope EXTRA="cg_showMiss 1"` on `mp/ffa3` without bots (the concrete ramp of 23 degrees, 128 units wide along y; the player stands and turns a quarter of a turn every 1.6 s; `cg_showMiss 1` prints each tick whose predicted animation is not the server's);
- `GAMETYPE` (3: duel), `BOTNAMES` (the bots' names in turn);
- a `wait` counts half frames on a client (the command buffer runs twice per frame): the script counts with it;
- `docs/modernization/tools/predict/ps_fields.sh <predictmiss.txt>` puts the fields' names; `pose_cmp.py <posetruth.txt> <posedrawn.txt>` compares the poses.

After part 3's commit and before part 2 (decided 9 December 2026): a dying player's blade, measured on purpose (section 11): the server's hits never use it; drawn off from the death's snapshot since decision 49.

Part 2's leads (section 6, decision 9; the part done, section 12): the vehicle's command (finding 6), the piloted vehicle drawn without the mover's carry (finding 13), the vehicles' rows of section 5.2 (boarding, firing, impacts, the camera of a homing lock, the client's `Vehicle_t` not put back between two predictions, the use button debounced in a vehicle), the survey's moving platforms predicted on every machine (Fusion). Since part 3 the server moves the movers at each tick and the prediction with them (decisions 42 and 15, `CG_PredictMoverTick`); not measured by part 3: a turning mover (none on the maps' paths), a bouncing missile, a game full of shots (the server's tick), a burst of losses. Left for plan step 13 (decision 5): decision 29 (the animations' start of a player coming into the snapshots, the largest drawn error left on `mp/ffa3`), decision 11 (a saber lock's push, so that the break the local player's prediction gives the opponent is the server's: drawn for 30 to 70 ms otherwise, section 9.7), decision 48 (a missile's box). All listed in plan step 13 with what earlier steps left it (the force power levels, a breakable's data, `inSpaceIndex`, the fields the retraining gives tables to). The measuring aids decided at the audit (decision 125): the second prediction (`cg_predictShadow`, decision 8) removed; `com_demoAllSnapshots` (section 3), `cg_testOrbit` and `probeopen` (section 12) kept.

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

## 10. Part 3: the other entities ✅ (9 December 2026)

### 10.1 The starting measure

Sessions of `prediction_session.sh`, 25 ms each way, 125 frames per second, 40 s, clang, this machine; the tools of section 3 (`enttruth`, `entdrawn`, `ent_cmp.py`, `net_losssim`). The missiles come from the scripted player, given a weapon (`WEAPONS=1 MOVES=shoot SETUP="give all;weapon <n>" EXTRA="cg_testChase 1"`, 4 saber bots on `mp/duel1`; the console's `weapon` number is the weapon's minus 2: `weapon 3` the blaster, `weapon 9` the rocket launcher), and from a scenario's attacker shooting its defender (`scenario weapon 30 5 0 500` on `mp/ffa3`, the client a spectator following it, `MOVES=watch`).

The server moves the movers, the missiles and the items on its 20 Hz instants only (`G_RunMover`, `G_RunMissile`, `G_RunItem`); the client draws them on their trajectory at the drawing time (`CG_CalcEntityLerpPositions`). The drawn places against the server's at the last tick before each frame (units):

| entities, session | frames | mean | p95 | p99 | largest | their largest speed (units a second) |
|---|---|---|---|---|---|---|
| the lift of `mp/ffa3` (`MOVES=lift`) | 92 | 11.2 | 23.0 | 24.0 | 24.0 | 500 |
| the movers of `mp/ffa3`, 8 bots | 107 | 3.4 | 14.1 | 17.3 | 18.8 | 392 |
| the movers of `mp/duel1` | 4,793 | 0.64 | 1.67 | 1.92 | 2.0 | 42 |
| blaster bolts | 1,552 | 48.0 | 105.8 | 110.4 | 110.4 | 2,300 |
| bowcaster bolts | 1,004 | 27.5 | 62.6 | 73.4 | 78.6 | 1,637 |
| rockets | 4,750 | 18.7 | 41.4 | 43.2 | 44.2 | 900 |
| items dropped, falling | 62 | 4.6 | 9.6 | 11.4 | 11.4 | 230 |
| bodies | 15,434 | 0.000 | 0.000 | 0.000 | 0.000 | |

The movers' angles: no turning mover met (0.000). The bodies are boxes for the server's traces (no Ghoul2 instance, `CopyToBodyQue`), so their angles are not compared.

The missiles drawn past what stops or turns them, until the snapshot that holds it (finding 9):

| session | impacts | drawn past | the largest distance past each (mean, p95, largest) | for (ms: mean, p95, largest) |
|---|---|---|---|---|
| blaster, the scripted player | 11 | 9 | 83.6, 105.8, 105.8 | 36.1, 45.8, 45.8 |
| blaster, the scenario (bolts into the defender's body) | 58 | 58 | 55.0, 75.5, 75.5 | 23.7, 32.6, 32.6 |
| rockets, the scripted player | 40 | 38 | 21.0, 36.0, 38.3 | 22.8, 39.4, 42.0 |

A bolt deflected by a saber (one seen, free play): drawn on its old path 60.6 units past the saber, then back at the deflection's snapshot. The explosion is drawn at the server's impact point (0.000 units), 3 to 4 ms after the impact's tick on average (the drawn delay), 9 at most.

The new missiles: another player's is first drawn 2 to 4 ms after the tick that launched it on average, 3 to 8 units from the launch point (its trajectory at the drawing time). The local player's own is first drawn 70 to 92 ms after its predicted shot on average (four sessions: 70 over 26 bolts, 92 over 6, 80 over 31 rockets, 72 over 42): a round trip, the input's margin and the drawn delay, while the predicted shot plays its sound and its muzzle flash at once; a bolt then appears about 160 units from the muzzle, a rocket about 65.

A missing snapshot (the players, `pose_cmp.py` and `pose_causes.py`; `mp/duel1`, 4 bots):

| session | origin p99 (units) | the tip (mean, p99) | frames of an animation begun while drawn with a half off by more than 0.3 frame | legs' yaw off by more than 1 degree | torso's pitch off by more than 0.2 degree |
|---|---|---|---|---|---|
| no loss | 0.001 | 1.90, 8.04 | 0 of 18,450 | 2 | 0 |
| `net_losssim 5` | 0.053 | 1.88, 12.15 | 151 of 18,464 | 125 | 661 |
| `net_jittersim 20` | 0.001 | 2.56, 50.1 | 12 of 17,658 | 2 | 2 |

- A lost snapshot: the player is drawn between the two snapshots around it, 20 ms apart, so its place barely moves off the server's (p99 0.05 units); its pose does: a change the lost snapshot held is started at the next one's tick, 10 ms late, and the legs' and torso's swings (decision 25, a step at each snapshot's tick) take one step of 20 ms from the next snapshot's state where the server took two of 10 ms.
- The jitter (up to 20 ms more, the order kept): no change while drawn (the tip p99 7.59 over the frames of an animation begun while drawn); the session's larger p99 comes from players coming into the snapshots after a death (688 frames, decision 29's case).

Not measured: a turning mover (none on these maps' paths), a bouncing missile (the session with the thermal detonator threw none), a burst of losses (`net_losssim` loses each packet independently).

New findings (numbered after section 5.3's):

| # | where | the server | the client | measured |
|---|---|---|---|---|
| 16 | the missiles' trajectories (`CG_CalcEntityLerpPositions`) | changes a missile's trajectory at an instant (a saber's deflection, a bounce, a homing rocket's turn) from its place there | draws the old trajectory until the snapshot that holds the new one, past the turning place, then jumps back | one deflection: 60.6 units |
| 17 | the local player's missiles | creates the missile at the tick of the command that fires | draws it from the snapshot that first holds it, a round trip and the drawn delay after the predicted shot | 70 to 92 ms at 25 ms each way |
| 18 | a lost snapshot (`CG_PlayerAnimation`, `CG_G2PlayerAngles`) | swings the legs and the torso at each tick from its state there | starts a change the lost snapshot held at the next snapshot's tick; swings the legs and the torso in one step of 20 ms from the next snapshot's state (`BG_G2PlayerSwingTo`) | 151, 125 and 661 frames of 18,464 at 5 % loss |

### 10.2 Decisions 42, 43 and 46 written, decision 44 measured (9 December 2026)

- **Decision 42** (`G_MoverTeam`, `G_RunMover`, `src/codemp/game/g_mover.cpp`): the movers move and push at each tick, their place at the tick's time; their thinks, the end of a move (`reached`) and a blocked mover's effect (`blocked`) stay on the 20 Hz instants; a blocked mover backs up by a tick (`level.previousTickTime`). The prediction moves them at each tick (`CG_PredictMoverTick`, `src/codemp/cgame/cg_predict.cpp`); `CG_MoverTime` and `CG_CarryWithMover` removed (an entity standing on a mover is where its snapshot has it). Measured: the lift of `mp/ffa3` drawn 1.8 units from the server's place on average, 4.0 at most (11.2 and 24.0 before); `predictmiss` on it: none; `golden: SAME` (no scenario moves a mover).
- **Decision 43** (`CG_MissileStop`, `src/codemp/cgame/cg_ents.cpp`): a point traced from the server's last place of the missile (its trajectory at the server's last 20 Hz instant before the snapshot) to its drawn place, against the world and the movers (`CONTENTS_SOLID`, `CONTENTS_TERRAIN`). Measured (impacts away from a body, `EV_MISSILE_MISS` and `EV_MISSILE_MISS_METAL`): blaster bolts drawn past them 5 times of 39 (7 of 9 before), the 5 on a bot parrying them (the server's miss on a player, which the client does not test); rockets 4.9 units past a wall on average, 18.7 at most (21.2 and 38.3 before): the point traced against the rocket's box of 3 units, at a grazing angle (a missile's box is not sent).
- **Decision 46** (`CG_SetNextSnap`, `src/codemp/cgame/cg_snapshot.cpp`): measured paired, the cgame swinging both rules in the same session and `posedrawn` writing the other rule's (removed since), two sessions at `net_losssim 5`: the torso's pitch off by more than 0.2 degree at 302 to 239 and 544 to 448 frames (p99 0.48 to 0.29, 1.00 to 0.85 degree), the legs' yaw off by more than 1 degree at 94 to 103 and 65 to 64 frames: better on the torso, the same on the legs; kept. `SWING_RESTART_MSEC` moved to `src/codemp/game/bg_public.h`: the client starts the swings again after a long gap, as the server.
- **Decision 44** built behind `g_tickMissiles` (`TMP33`): the missiles and the items move at each tick (`G_RunMissile`, `G_RunItem`), their trajectories evaluated and started again at the tick's time (`G_ObjectTime`: the bounces, the deflections by a saber, a limb come to rest, an item falling off an edge). Measured with decision 43: blaster bolts drawn 9.3 units from the server's place on average, p99 20.7 (51.6 and 110.4 at 20 Hz), 3.6 units past a body (68); rockets 3.7, p99 8.1 (21.3 and 43.2), 2.4 units past a wall (4.8 at most). The golden: every scenario that fires a missile changes, no other (a dropped saber's or a limb's bounces at a tick: `saber_fast_attack`'s `EV_GRENADE_BOUNCE` 38 to 42). A defect found: a step of 10 ms may end in a player's box short of its model, and the next step's trace starts in the box: `G_RunMissile` takes a trace starting in a box as a contact (`startsolid`) without the model's test. The homing rocket (`weapon_11_1` and its variants) then kills the defender at every repetition (100 damage, 48 deaths) where it took 70 (a leg's hit, no death): 49 traces starting in the defender's box at each tick, none on the instants. The free games of 16 bots with every weapon and power (30 games each): the missiles' hits on a body 258 to 168, their other impacts 555 to 541, the bounces 13,173 to 8,404 (not explained yet), deaths a minute 29.4 to 28.4 (± 0.8). Not kept as it is; the server's tick not measured yet.
- Found on the way, there before: the shooter's own rocket's blast mispredicted, 5 to 15 ticks of the first prediction off by up to 18 to 31 units in the rocket sessions, before and after decision 42.
- **Decision 47** written (`G_RunMissile`, `src/codemp/game/g_missile.cpp`): a trace that touches the model of an entity whose model it tests is a contact with the model, whether it starts in the entity's box or not (the merge keeps the start in the box, `startsolid`, when the model is touched); a start in a box whose model the trace misses was already no contact (`TraceMerge::Restore`). On the 20 Hz instants the scenarios change where a missile started in a box and touched the model on its path (the NPC stormtroopers' bolts, the AT-ST's, `weapon_5_1`, `weapon_8_0`, `weapon_10_1`): the same hits (184), 11 points of 3,207 less damage, the hits' places the model's rather than the box's start. With `g_tickMissiles 1` against the same at 20 Hz: the homing rockets' variants no longer kill (`weapon_11_1_256_*`: the same statistics at both steps); `weapon_11_1`'s rocket meets the right leg at every repetition (the left hand at 20 Hz), its hit at the repetition's end, after the scenario's last count of the health. The free games with every weapon (30 each, 47 written): deaths a minute 29.1 to 29.4 (± 0.8), wounds +2.1 %, within their errors; the missiles too few there to measure them (41 rockets, 10 flechette shots in 30 games). `mp/ffa3`'s crushings by a mover: 73 deaths with the movers on the instants, 71 at each tick (decision 42).

### 10.3 The part's end (9 December 2026)

- Decision 44 kept after the server's tick (below): `g_tickMissiles` removed, the missiles and the items moved at each tick (`G_RunMissile`, `G_RunItem` at the tick's time, `level.previousTickTime` for a bounce's instant); the client's stop (decision 43) traces from the server's place at the snapshot's tick.
- The golden written again: decisions 47 (17 lines in 6 scenarios) and 44 (126 lines in 74 scenarios), each turned off giving the run before it ([../tools/gamestats/GOLDEN.md](../tools/gamestats/GOLDEN.md) sections 3.21 and 3.22); decision 42 `golden: SAME`; two runs the same bytes.
- The starting measure again (section 10.1's sessions, 25 ms each way, 125 frames per second, 40 s):

| entities, session | the drawn place against the server's (mean, p99, units) | before the part |
|---|---|---|
| the lift of `mp/ffa3` (500 units a second) | 1.8, 4.0 | 11.2, 24.0 |
| the movers of `mp/duel1` (42 units a second) | 0.11, 0.33 | 0.64, 1.92 |
| blaster bolts | 9.1, 18.4 | 48.0, 110.4 |
| rockets | 3.6, 7.2 | 18.7, 43.2 |
| items dropped, falling | 0.57, 1.9 | 4.6, 11.4 |
| bodies | 0.000 | 0.000 |

| missiles drawn past what stops them | the largest distance past each (mean, largest, units) | before the part |
|---|---|---|
| rockets at a wall (31 impacts, 11 past) | 2.6, 5.4 | 21.2, 38.3 (35 of 37 past) |
| blaster bolts into a body (the scenario, 58 impacts, 19 past) | 0.8, 0.8 | 55.0, 75.5 (58 of 58) |
| blaster bolts elsewhere (the scripted player, 11 impacts, 2 past: a bot parrying) | 10.8, 18.4 | 79.7, 101.7 (7 of 9) |

  The explosions at the server's impact point, 3 ms after its tick on average (0.7 in the scenario); the local player's own missiles first drawn 72 to 77 ms after the predicted shot (decision 45: not predicted). The other players (`mp/duel1`, 4 bots): the place p99 0.001 units, the legs' yaw and the torso's pitch p99 0.001 degree, the tip 2.05 on average and 7.9 at p99 over the animations begun while drawn (1.91 and 8.1 in section 10.1's reference); at `net_losssim 5` the legs' yaw p99 0.48 and the torso's pitch p99 0.50 degree. Seen there, not of this part: a dying player's blade, drawn in the death animation while the server's pose differs (read then as 307 frames off by more than 50 units at the tip in one death: 307 was `big_tips.py`'s count over the whole session, a death giving one or two of them; measured after this part's commit, section 11); the players coming into the snapshots (decision 29).
- The server's tick (`tick_windows.sh`, 16 saber bots, the lowest of three rounds, against the part's base commit built in a worktree): `mp/ffa3` 116.9 to 119.1 µs (+1.9 %), `mp/ctf5` 121.3 to 124.9 (+3.0 %), `mp/ffa2` 109.7 to 112.7 (+2.7 %). Separately: decision 42 alone and the rest of the part, with the missiles on the instants, `mp/ffa3` +3.2 % (the lift and the doors moved and pushing at each tick), `mp/ctf5` +0.2 %, `mp/ffa2` +0.4 % (the same game); decision 44 alone with every weapon and power, -1.4, -1.3 and -1.7 % (the dropped sabers and limbs come to rest sooner: 492 to 770 bounces a game on the instants, 183 to 281 at each tick); the bots' games hold few missiles (1 to 86 impacts a game), a game full of shots is not measured.
- clang-format 23 on every changed file; no library with clang-tidy as errors touched.
- The VM validations ALL OK (9 December 2026): GCC 15 and Clang 23 on Linux, MSVC on Windows, every preset's build and `ctest` (23 of 23).
- [../CHANGES.md](../CHANGES.md) section 71.

## 11. A dying player's blade ✅ (9 December 2026)

Measured on purpose after part 3 (section 7): four sessions of `prediction_session.sh` on `mp/duel1` with 4 bots, 25 ms each way, 125 frames per second, `cg_testChase 1`: 90 s and 240 s without loss, 40 s and 240 s at `net_losssim 5`; 62 deaths of the other players, compared by `death_cmp.py` (section 7).

| session | deaths | the server's blade samples inside a death | the body drawn against the server's (origin, legs' frame, largest) | the blade drawn inside a death |
|---|---|---|---|---|
| 90 s | 6 | 0 | 0.001, 0.001 | 1 frame each |
| 40 s, `net_losssim 5` | 4 | 0 | 0.000, 0.000 | 1 to 2 frames |
| 240 s | 26 | 0 | 0.001, 0.001 | 1 to 2 frames |
| 240 s, `net_losssim 5` | 26 | 0 | 0.078, 0.4 (a lost snapshot) | 1 to 4 frames |

- **The server's hits never use a dead player's blade**: from the tick of the death (`health < 1`) `WP_SaberBladesActive` is false unless the saber is in flight, so `WP_SaberPose` samples no blade and `WP_SaberPositionUpdate` traces none; `SaberUpdateSelf` empties the saber's box (`CONTENTS_NONE`) and a dead player does not block. A saber in flight at the death (thrown or knocked away) goes back to its owner at its next think (`DownedSaberThink`, `saberInFlight` false); no session had one (the throw is disabled by the sessions' `g_forcePowerDisable`).
- **The body**: posed the same on both sides through the death (above); the death animation starts at the same tick on both, the tick of the snapshot whose traces killed (its frame 0 drawn at that tick, the server's pose of the next tick 0.2 to 0.3 frame further on).
- **The drawn blade**: `player_die` sets `s.weapon` to `WP_NONE`, but `ClientEndFrame` builds the entity state from the player state after the traces, so the death's snapshot holds `EF_DEAD` with the saber; the cgame then drew the blade in the death's first pose, beginning its retraction (`BG_SI_SetDesiredLength` 0), until the next snapshot, after the dead player's next move (`PM_Weapon` sets `WP_NONE` while the health is 0 or less), took the saber away at once. The frame drawn on the death's tick, the only one with a server sample to compare: 27 to 113 units from the blade the server last traced (17 frames); between the death's tick and the next, none (the server has no sample).
- **307 frames in one death** (section 10.3) was a misreading: 307 was `big_tips.py`'s count over the whole session; the other frames off by more than 50 units are players coming into the snapshots (rolls, decision 29).
- **Decision 49 written** (`CG_Player`, `src/codemp/cgame/cg_players.cpp`): the blade's length 0 at once while the snapshot shows the death with the saber. Measured on the 240 s demo without loss, played by the cgame before and after at 8 ms a frame: the blades drawn inside the deaths 37 to 0, every other line of `posedrawn` the same; the blades compared 139,351 to 139,343 frames, the tip's mean 1.994 to 1.990 units, p99 8.45 to 8.43, the largest 100.1 to 90.3. Before, in game: on `mp/duel1` a Reborn killed while walking back crouched (the 240 s session, player 4 at 108,200 ms) has its blade jump for two frames into the first pose of the fall, 80 units from where the server last traced it, then vanish; after: the blade is gone from the fall's first frame, with the saber's off sound the server plays at the death.
- **Decision 50**: the frame on the tick of an animation the traces set is counted by the tools; written in section 7's recipes.
- Not measured: the NPCs' deaths; `broadsword 1` (the client's ragdoll; `posedrawn` writes the animations' frames, not the ragdoll's bones); a death with the saber in flight.
- The cgame alone changed: the scenarios not run (no server code changed). clang-format 23 on the changed file. Built with clang on Windows only: no VM build for a change of two lines (decided 9 December 2026).
- [../CHANGES.md](../CHANGES.md) section 69.

## 12. Part 2: the movers and the vehicles ✅ (9 December 2026)

### 12.1 The starting measure

The tools added: `predictmiss` compares the vehicle the local player pilots, its last prediction (a tick from the server's state) and its first (from the oldest snapshot) against the snapshot's vehicle state (`vps`), word by word, its place and orientation, with a `vtick` line for each tick whose first prediction is off (the tick, the distances, the server's and the predicted speed, the command, the turbo flag); `ps_fields.sh` names the vehicle's fields; the session script's `MOVES=ride` (forward held, a brake every other round, the alternate attack otherwise: a speeder's turbo; `RIDE_ALT=0` none, `RIDE_STRAFE=1` a strafe in its place); `TMP33` aids: `cg_testOrbit` (the view's yaw turned along a circle or a track of two half circles, so that a scripted pilot drives around it) and the server command `probeopen` (a top view of where a box stands free, by the game's collision, to find room for a track).

The sessions: the single player's `t2_trip` loaded in the multiplayer (its `info_player_start` is a deathmatch spawn), the map's swoop at the start boarded (`+lookdown`, `+use` with `cl_pitchspeed 200`), the saber off for the turbo (`sv_saberswitch`), steered along a track of two half circles of 700 units joined by straights (`cg_testOrbit "-6848 -20064 -3584 -20064 700"`, the free area found by `probeopen`), 25 ms each way, 125 frames per second, 40 s. The maps' smaller areas (`mp/ffa3`, `mp/siege_desert`, `mp/siege_hoth`) left the swoop against walls; a swoop spawned by `npc spawn vehicle` was stuck in the geometry at some places.

| the piloted swoop | ticks off | largest (units) |
|---|---|---|
| the last prediction | 21 of 3,840 | 2.2 (a turbo's end) |
| the first prediction (6 ticks from its snapshot) | 192 of 3,840 | 44.9 |
| of which after an impact on a wall | 153 | 35 |
| of which at a turbo's start | 15 | 44.9 |
| of which at a turbo's end | 14 | 15.4 (the last prediction 2.2) |
| of which while braking | 10 | 5.5 |

- The impacts: the server multiplies a speeder's speed by the tick's length (0.01) at each contact with a wall (`PM_VehicleImpact`, `bg_slidemove.cpp`), at most once every 200 ms (`m_iHitDebounce`, not sent, not put back between two predictions): a tick played again skips the impact that an earlier prediction set the debounce for.
- The turbo: its time (`m_iTurboTime`) is neither sent nor put back (the vehicles' inventory, row R3), and the server times it with `level.time` where the client has the command's time (rows S4, F18, A3): the turbo's jump to its speed missed by a tick played again, its end a tick apart.
- The brake: the speed held at -6 at every tick while braking is the slide brake (`VEH_SLIDEBREAKING` in `m_ulFlags`, row R4: the speed set to 0 at each tick, then the idle deceleration), not put back between two predictions either (decision 51); the other brakes drift 0.08 to 0.46 units over 5 ticks.
- The vehicle's command (finding 6, `RIDE_STRAFE=1`): the server's has neither the strafe nor the jump, the client's has them; no effect on a swoop (the last prediction 20 ticks off, 0.25 units at most; the speeder's code does not read the strafe); a fighter reads the jump.
- The other players' vehicles (`scenario vehicle 10 swoop_mp ride rep=4000` on `mp/ffa3`, 2 bots, the player following one): drawn where the server has them (p99 0.001 units). The yaw `posetruth` writes for a vehicle is its view angles, not its orientation, which the client draws (decision 55). The scenario's swoop drives only with `rep=4000`: its drive starts at 2 s, the default repetition's length.
- Seen, not of this part: a bot's wall flip (`BOTH_WALL_FLIP_LEFT`) drawn 5 units off in height for 9 to 28 frames (decision 56; section 13: a lift's push after the server's poses).
- Not measured yet: a walker, an animal, a fighter, a vehicle on a mover (decision 54).

### 12.2 The other vehicles (decision 54, 9 December 2026)

The same track on `t2_trip`, 25 ms each way, 125 frames per second, 40 s. A vehicle spawned by `npc spawn vehicle` 64 units in front of the player overlaps it when its box is wider (the AT-ST's ±80 at its spawn, the X-wing's ±230) and stays without contents until the player leaves it: the player is moved clear (`setviewpos` again, the throw of 400 units a second stopping it on the vehicle's side), then uses it.

| vehicle | the vehicle's last prediction | its first prediction | the pilot's last prediction | the pilot's first |
|---|---|---|---|---|
| AT-ST (walker), `RIDE_ALT=0` | 0 of 3,840 ticks off | 0 | 3,835 ticks, mean 15.8 units, largest 25.2 | 3,835, mean 12.8, largest 22.1 |
| tauntaun (animal), the turbo | 18 ticks, 1.1 at most (a turbo's end) | 33 ticks, 8.3 at most (a turbo's start and end) | 3,830 ticks, mean 2.4, largest 13.1 | 3,830, mean 3.2, largest 14.7 |
| X-wing (fighter), at rest | the gravity at every tick (the client's 0, the server's 200) | | | |
| X-wing in flight, `RIDE_UP=1` | 360 of 484 ticks, 0.09 at most | 389 ticks, mean 0.06, 1.64 at most | | |

- The pilot on a walker or an animal (the vehicles' inventory, row R9): its place is the vehicle's driver bolt (`AttachRidersGeneric`), evaluated on each side's own Ghoul2 animation of the vehicle at its own clock (the server's `level.time`, the client's `cg.time`, the same for every tick played again): the view, which follows the pilot's predicted place, is 16 units from the server's on a walking AT-ST at every tick.
- The tauntaun's animation differs at 11 ticks (row A4: `AnimateVehicle` runs on the server only); its turbo as the swoop's (rows A3, R3).
- The X-wing: spawned on the ground (`npc spawn` 64 units in front, at the player's height, the floor sought 24 units below) it does not take off; spawned at the top of a jump it does (found by hand): the session jumps (`+moveup!;wait 250;npc spawn vehicle x-wing`, the session script's `wait <ms>` and `!`), backs off, stands on it and uses it looking down, then `RIDE_UP=1` holds the jump the first second of each round (the take-off inside the measure). At rest its gravity differs at every tick (row F14: the server sets a fighter's gravity on a planet below its idle speed, the client keeps 0). In flight (484 ticks, up to 3,045 units high and 4,000 units a second, about 5 s before it hits the map): the last prediction 360 ticks off, 0.09 units at most; the first 389 ticks, mean 0.06, largest 1.64; the gravity differs at 95 ticks (the server's 2, the client's 0), the turbo flag at 4.
- The vehicle's command (finding 6, decision 53): the jump held in flight gives no difference beyond the gravity's (the last prediction 0.09 units at most): the server's fighter reads the pilot's command (`m_ucmd`), not the stripped one; no effect on a swoop either (section 12.1).
- A vehicle on a mover (finding 13): since part 3 the player's state and the vehicle's, drawn without prediction (a demo, a followed player), are both interpolated between the two snapshots around the frame (`CG_InterpolatePlayerState`, `CG_InterpolateVehiclePlayerState`), neither carried by a mover: the difference read in part 0 is gone (read, not measured: the only mover of the maps wide enough for a swoop, `mp/ffa5`'s lift (216 by 216 units, a train stopping 3 s at each of its three floors), runs in a closed shaft that a swoop does not fit in).

### 12.3 Decisions 51, 52, 59 and 61 written, decision 57 begun (9 December 2026)

Each behind a `TMP33` switch, measured by two sessions in parallel on the same scripted path (the steering makes the laps the same), 25 ms each way, 125 frames per second, 40 s:

| decision | session | before | after |
|---|---|---|---|
| 51, the vehicle's own state kept at each predicted tick and the snapshot's tick's put back (`cg_predictVehicleKeep`) | the swoop | the first prediction 152 of 3,839 ticks off (the impacts 120, a turbo's start 15, its end 17), 44.9 units at most | 14 of 3,840 (a turbo's end), 15.4 at most |
| 52, the turbo timed by the command's time on the server (`g_vehicleCmdTime`) | the swoop, 20 ms of jitter | the first prediction 15 ticks off, 23.8 at most; the last 4 ticks, 6.5 at most | 0 and 0 |
| 59, a fighter's gravity by the server's rule on both sides (`cg_predictFighterGravity`) | the X-wing's take-off and flight | the last prediction 194 of 309 ticks off, the first 214 (0.50 at most), the gravity at 95 | 1 of 409, 6 (0.43 at most), 1 |
| 61, the vehicle's command the same on both sides (`BG_VehicleMoveCmd`) | | | the server's code moved into the shared function, unchanged |

- Decision 51: the whole `Vehicle_t` is kept (a copy at each predicted tick, `CG_KeepVehicle`), the fields the prediction sets before each move (its orientation's pointer, its removed surfaces, its command, its boarding) set again as before; a kept copy is used only for the same vehicle and the same tick.
- Decision 52: with no jitter the server's logic clock and the commands' times fall the same for the turbo (the swoop's sessions without jitter: 0 tick off either way); two commands run in one server frame share `level.time` and their turbo ends a tick apart from the client's.
- Decision 59: the fighter in space is taken as over a planet by the client (`shortcut` in `FighterNPC.cpp`: `inSpaceIndex` not sent; plan step 13 lists it).
- Decision 57, the driver bolt at the command's time on both sides (`AttachRiders` given the time; `g_riderTick`, `cg_riderTick`): the pilot on the AT-ST 16.3 to 15.8 units on average at the last prediction, 13.4 to 12.8 at the first: the bolt's time is not the cause. The pilot's offset follows the AT-ST's walk (2 to 15 units through a step): the vehicle's animation is set on the server only (`AnimateVehicle`, decision 58) and the client's skeleton is animated by its drawing, not posed at each predicted tick; the rider's place needs both on the client, a pose at each predicted tick before the rider is attached.
- Decision 57, the piloted vehicle's animations dated by the snapshots its prediction starts from (`CG_PilotedVehicleAnimTimes`; the snapshots' transition no longer dates them, `CG_TransitionEntity`): the piloted vehicle is drawn from its predicted state, which starts from the newest snapshot, ahead of the drawn one, so the transition compared two states that already held each change and kept the time of an older one: the AT-ST's walk drawn 4.8 frames ahead of the server's at every frame. With the bolt at the command's time, the pilot on the AT-ST: the last prediction 15.8 to 0.21 units on average (25.2 to 1.1 at most), the first 12.8 to 4.0 (22.1 to 14.6).
- Decision 58, first measured: `AnimateVehicle` run in the prediction of the piloted walker alone improved the pilot's first prediction (3.70 to 0.32 units) and degraded its last (0.31 to 4.13): the skeleton was posed once a frame, for the newest predicted state. Logs of the vehicle's root frame and the pilot's place at each command on both sides (`g_vehPoseLog`, `cg_vehPoseLog`, `TMP33`) then showed the cause: the frames the same, the pilot's place different from one frame to the next for the same tick from the same snapshot: the client's `G2API_GetBoltMatrix` evaluated every bolt at the frame's Ghoul2 clock, whatever time it was given (`CL_G2API_GetBoltMatrix`, `cl_cgameapi.cpp`), as `G2API_GetBoneFrame` before part 4; and the server evaluates its bolts at the tick it runs (`sv.time`), the tick a command is run at, which depends on when it arrives.
- Written: the client's bolts at the time given (the three `CL_G2API_GetBoltMatrix` calls; the cgame's other calls give `cg.time`, the clock's own value: unchanged), which the movement code's feet on a slope also take (the command's time); the server's rider at its command's time (`G2API_GetBoltMatrixAtTime`, a game import, `GAME_API_VERSION` 9); the skeleton of the piloted vehicle posed at each predicted tick from the state before it (`CG_PoseVehicleTick`), from the skeleton the last frame left, its changes started at their ticks (the snapshot's ticks kept apart from the drawing's, which the prediction moves on); the walker's and the animal's animations, and the animal's rider's, shared (`AnimateVehicle`, `AnimateRiders`; the boarding's start left to the server, the animal's turbo by the command's time as decision 52).
- Measured (the same paths, the switches off and on):

| | the pilot's last prediction | its first |
|---|---|---|
| AT-ST, the part's start | 15.8 units on average, 25.2 at most | 12.8, 22.1 |
| AT-ST, decisions 57 and 58 | 0.78, 2.8 | 0.78, 2.8 |
| tauntaun, the part's start | 2.4, 13.1 | 3.2, 14.7 |
| tauntaun, the animations not predicted | 1.36, 10.0 (3,832 ticks) | 1.41, 12.1 |
| tauntaun, decisions 57 and 58 | 0.42, 4.1 (857 ticks) | 0.39, 2.3 (886 ticks) |
| swoop, decisions 51, 52, 57, 58 | 0 tick off | 0 |

  The player on foot on `mp/ffa3`'s slope (the case of decision 36, the client's feet bolts now at the command's time): the ticks with an animation only off 2 to 1 of 3,821.

### 12.4 The golden and the tick (9 December 2026)

- The scenarios (`scenarios.sh`, clang, this machine): 12 lines in 2 scenarios differ from the golden, both the AT-ST's (`vehicle_atst_vehicle_ride`, `vehicle_atst_vehicle_destroy`): the pilot's distance moved aboard (24,453 to 24,690 units over 48 repetitions in the ride, 22,478 to 22,693 in the destroy), its end place, the health its death takes in the destroy (`MOD_SUICIDE` 504,384 to 504,720): the rider attached at its command's time (decision 57). A game module with `g_riderTick` 0 gives the golden, the same bytes; with `g_vehicleCmdTime` 0 as well, the same (no scenario turbos or runs two commands in a frame).
- The server's tick (`tick_windows.sh`, 16 saber bots, the lowest of three rounds, the virtual machines off, against the part's base commit built in a worktree, `E:/Git/jka/ModernJK_p2ref`): `mp/ffa3` 117.5 to 117.8 µs (+0.3 %), `mp/ctf5` 124.5 to 125.3 (+0.6 %), `mp/ffa2` 112.3 to 112.2 (-0.1 %); the same games on both builds (the statistics' hashes); the bots' games hold no vehicle. The three rounds took 111 s.

### 12.5 The part's end (9 December 2026)

- Decisions 51, 52, 57, 58, 59 and 61 kept, their switches removed; `cg_testOrbit` and `probeopen` kept as measuring aids marked `TMP33`, decided at the audit (part 7) with `cg_predictShadow` and `com_demoAllSnapshots`; the vehicles' pose logs used for decision 58 removed.
- The final build's sessions (section 12.1's paths, 25 ms each way, 125 frames per second, 40 s): the swoop with 20 ms of jitter, the vehicle 0 tick off at its last and first prediction, its pilot 0; the AT-ST, the vehicle 0, its pilot 0.77 units on average at both, 2.8 at most; the tauntaun, the vehicle 0, its pilot 0.42 and 0.40 on average (857 and 876 ticks of 3,839), 4.1 and 2.3 at most; the X-wing's flight, the vehicle 0 in 308 ticks.
- The player on foot (`mp/duel1`, 4 bots, three pairs of sessions, the engine before and after the client's bolts at the time given): the first prediction 298 to 397 ticks off before, 251 to 497 after (7.7 to 15.2 units at most before, 12.6 to 17.0 after): within one build's spread between games; the slope's animation-only ticks 2 to 1 of 3,821 (section 12.3).
- Left, not measured or not predicted: a vehicle's boarding and exits (the server's alone: the client keeps predicting the pilot aboard until a snapshot shows the exit, the X-wing's crash in section 12.5's session up to 110 units at its first prediction), its firing and the camera of a homing lock, the use button debounced in a vehicle, a fighter's wings and gears (`AnimateVehicle` of the fighters, visual), the passengers' bolts (the server's tick), a fighter in space (`inSpaceIndex`, plan step 13).
- The golden written again (section 12.4; [../tools/gamestats/GOLDEN.md](../tools/gamestats/GOLDEN.md) section 3.23); the server's tick within its spread (section 12.4).
- clang-format 23 on every changed file; no library with clang-tidy as errors touched.
- The VM validations ALL OK (9 December 2026): GCC 15 and Clang 23 on Linux, MSVC on Windows, every preset's build and `ctest` (23 of 23).
- [../CHANGES.md](../CHANGES.md) section 72.

## 13. A player a mover pushes ✅ (9 December 2026)

Decision 56 measured on purpose after part 2's commit, on part 2's case (`BOTNAMES="Jedi Reborn" MOVES=watch SETUP="team spectator;follow 1;scenario vehicle 10 swoop_mp ride rep=4000"` on `mp/ffa3` with 2 bots, the player following one; 25 ms each way, 125 frames per second, 40 s), compared by `ent_pose.py`.

- **The drawn place**: the defender (entity 2) drawn 5.000 units above the server's pose, in height alone, from the snapshot of the tick 18,640 until the scenario's reset 200 ms later, after a ramp of 0 to 5 over the tick before: the snapshots' places themselves, the other players being drawn between two snapshots (`TR_INTERPOLATE`). In this game the swoop's shots knocked the defender down (`BOTH_KNOCKDOWN1`) onto `mp/ffa3`'s lift (entity 91, 500 units a second); in part 2's session it was a wall flip (`BOTH_WALL_FLIP_LEFT`) on the same lift: 5 units above going up, below going down.
- **The cause**, from a temporary log of the defender's `ps.origin` after its move, at `posetruth` and in `ClientEndFrame`: the same place after the move and at the pose (-13.736), 5 units higher in `ClientEndFrame` (-8.736). `G_RunFrame` posed the players and the NPCs (`WP_SaberPose`, then `posetruth`) before its entities' loop, where `G_RunMover` moved the lift and pushed the player (`G_MoverPush`); `ClientEndFrame` then built the entity state the snapshot sends from the pushed place. So a player a mover carries was posed, its blade sampled and traced and its body tested a tick's push away (the mover's speed × 10 ms) from where the snapshot sends it and every client draws it; the players' saber traces met the mover at its place of the tick before, and a missile met it at the tick before or at this tick by its entity number against the mover's. The client draws what the snapshot holds: nothing to change there.
- **Decision 62 measured** behind a temporary switch, two sessions in parallel for each pair:

| | the movers after the poses | the movers before the poses (decision 62) |
|---|---|---|
| the scenario: the defender's ticks posed away from the place its snapshot sends | 125 (105 at +5.0 units, 20 at -5.0) | 0 |
| the scenario: its frames drawn more than 1 unit from the server's pose | 168 | 5 (the scenario's resets) |
| `mp/ffa3`, 8 bots, 40 s: frames drawn 1 to 100 units from the server's pose (indicative: the bots' games differ between sessions) | 29, 22 of them in height alone (a bot on the lift 73, slowing: 1.1 to 1.9 units) | 3, none in height alone |
| the local player on the lift (`MOVES=lift`): ticks whose position is mispredicted | 0 | 0 |
| the scenarios (`scenarios.sh`) | `golden: SAME` | `golden: SAME` (no scenario has a player pushed by a mover) |

- **Decision 62 written** (`G_RunFrame`, `src/codemp/game/g_main.cpp`): a pass of the movers (`G_RunMover`) after the NPCs' thinks and before the poses; a mover that comes during the frame moves in the entities' loop as before. A mover blocked by a player (`blocked`, on the 20 Hz instants) now acts before the tick's saber traces, no longer after. The local player's prediction is unchanged: the players' commands run before the frame, so the push still follows the move. The final build: the scenario's defender 5 frames off by more than 1 unit (the resets), the scenarios `golden: SAME`.
- Not looked at: the entities a ROFF moves (`trap->ROFF_UpdateEntities`, after the entities' loop); the 3 frames of 1.1 to 3.8 units left in the bots' game (another cause). The single player with part 6.
- The server's tick (`tick_windows.sh`, 16 saber bots, the lowest of three rounds, the virtual machines off, against part 2's commit: its game module, the same server): `mp/ffa3` 120.6 to 120.6 µs (+0.0 %), `mp/ctf5` 127.5 to 128.2 (+0.5 %), `mp/ffa2` 115.4 to 114.5 (-0.8 %), within its spread; the same games on `mp/ctf5` and `mp/ffa2`; on `mp/ffa3` (its doors and lifts) one wound of 3 damage less in 180 s (745 to 744), the same swings and deaths, each build playing its game again the same in the three rounds (the hit not located). The three rounds took 108 s.
- clang-format 23 on the changed file; no library with clang-tidy as errors touched.
- The VM validations ALL OK (9 December 2026): GCC 15 and Clang 23 on Linux, MSVC on Windows, every preset's build and `ctest` (23 of 23).
- [../CHANGES.md](../CHANGES.md) section 71.

## 14. Part 5: the clocks and the delays ✅ (9 December 2026)

### 14.1 The starting measure

Read again: `CL_SetCGameTime`, `CL_AdjustTimeDelta`, `CL_AdjustCmdDelta` (`client/cl_cgame.cpp`), `CL_CreateNewCommands`, `CL_InputTick`, `CL_NextCommandMsec` (`client/cl_input.cpp`) and the frame's wait (`Com_Frame`, `qcommon/common.cpp`): as step 14 left them. The drawn time stays at most at the newest snapshot, its delay the second smallest of the window's samples (one per interval between two arrivals, the value at the last frame before the next one) minus 2 ms; the commands are made when the command clock enters a tick, between the frames.

A listen server first gave another picture than a real server: its ticks run in the client's frames, so the snapshots leave at the frames (at 100 frames per second the ticks fall on the frames). The sessions were made again on a dedicated server on the machine (`DEDICATED=1`, section 3): `mp/duel1`, 4 bots, 25 ms each way, 40 s, `clock_stats.py`; the numbers below are a second run of the whole set on a quiet machine (a game had run on it during some batches of the first, whose numbers were within 0.4 ms of these but for one, said below).

The drawn delay behind the newest snapshot when it arrives, in ms:

| link | 100 frames per second | 125 | 144 | 333 |
|---|---|---|---|---|
| no jitter | 2.0 (ten sessions: 2.0 to 2.5; an eleventh 8.1) | 7.0 | 8.4 | 10.8 |
| jitter 0 to 1 ms | 2.0 | | | |
| jitter 0 to 2 ms | 11.5 (the first run: 6.2) | 7.7 | | 11.5 |
| jitter 0 to 8 ms | 9.4 | 11.8 | 12.4 | 14.3 |
| 5 % lost each way | 12.3 | 16.6 | 17.2 | 20.1 |

- **At 100 frames per second the delay is 2 ms or about one interval more, by the phase** between the frames and the arrivals: a frame lasts an interval, so while the arrivals fall away from the frames' starts each frame sees one new snapshot and the delay is the 2 ms of safety; when they fall about a frame's start (the phase, or a jitter that crosses it), a frame sees none and the next two, and the delay takes an interval more (8.1 ms without jitter in one session of eleven; 6.2 then 11.5 ms with 0 to 2 ms of jitter). On one machine the phase stays as it starts; between two machines the clocks drift, so it moves over a game (step 14 expected 2 to 10 ms, section 17).
- **The age of what is on the screen**, the delay plus half a frame (a frame stays shown until the next): without jitter 7.0 (13.1 in the other phase), 11.0, 11.9 and 12.3 ms at 100, 125, 144 and 333 frames per second; with 0 to 2 ms of jitter 11.2 or 16.5, 11.7 and 13.0 at 100, 125 and 333.
- **The input margin** on the server, the same at every frame rate since step 14 made the commands between the frames: 3.4 to 4.7 ms on average without jitter, 7.8 to 8.0 with 0 to 8 ms, 13.6 to 13.8 with 5 % of loss (a command lost waits for the next packet, a tick later); the commands after their tick: section 14.2; with the loss 10 to 12, as many ticks run without the player's command (0.3 %).
- **The loss**: one interval more of delay at every frame rate, 10 to 15 of about 3,630 intervals extrapolated (0.3 to 0.4 %).
- **The whole milliseconds at 144 frames per second**: the drawn time advances by 7 ms for 17 frames and by 6 for one (306 of 5,494 steps), 0 to 1 ms behind the frame's real time.
- The first prediction's horizon: 5.0 to 7.1 ticks; its position misses as in section 4.

### 14.2 Decision 66: the commands after their tick

Temporary logs (`TMP66`, removed since: the server's late commands in `SV_RunClientCommands`, `sv_client.cpp`; the client's commands made 2 ms or more after their tick began, `CL_MakeAndSend`, `cl_input.cpp`), on a quiet machine:

- **The command after its tick at 100 frames per second** (one in 5 of 6 sessions of the first run) was the session's own: made in the frame after a frame longer than an interval (its input read at that frame's start, 4 to 6 ms after its tick began), at the start of the measure, when the client opens its measure's files, then counted by the server's statistics, reset by `rcon` a round trip later. It came at 125 frames per second too (one session of four). The session script now resets the statistics 200 ms after the files are opened: four sessions without jitter, 0 command after its tick in the two at 100 frames per second.
- **A command's input read late by a frame's work**: when a tick begins while a frame is drawn, its command is made at the frame's end (`CL_InputTick` runs in the wait between frames): over the scripted part, 0 to 39 of about 4,000 commands made 2 to 5 ms after their tick began at 100 frames per second, 5 to 12 at 125, 0 to 6 at 144, 0 to 3 at 333 (the frames' work shorter); covered by the input margin, none of them after its tick without jitter. Step 14 named the way out (the input read and the packet sent on a thread of their own, a large change; [step-14-fixed-tick.md](step-14-fixed-tick.md) section 14).
- **A client that stops for 24 to 31 ms** (decision 68): in the matrix's twenty sessions once, four commands of one tick 31 ms late (at 100 frames per second); in the last four, 3 commands after their tick in each of the two at 125 frames per second, the lowest margins -24 and -30 ms. Measured alone (one session, `com_speeds 1`, `mp/ffa3` with 16 bots, deaths by `kill`): a frame of 63 to 99 ms in the client's part (`cl`) right after the local player's first death, none at the later ones, none when the scoreboard was shown once before (the frame of 99 ms then at the `+scores`): `cg_deferPlayers 1` (Quake 3's default) draws a player whose model is not loaded yet with another one and loads every such model once the scoreboard has been up for 10 frames (`CG_LoadDeferredPlayers`), which a death shows. Without it (`cg_deferPlayers 0`) a frame of 114 ms when a bot joins, in the game. Kept (a load while dead, accepted on 9 December 2026). The burst of late commands it makes is one sample of the command clock's window: the clock moved by 1 ms.
- **The command clock's breathing** (the lagometer's cyan thicker for a few seconds, then back, again and again, without a death or the scoreboard; seen in game on 9 December 2026): a temporary log of its target (`TMP68`, `CL_AdjustCmdDelta`, removed since), `mp/ffa3` with 16 bots alone: two commands a little late in the window's 2 s (margins of -2 to 0 ms) raise the target by 1 to 8 ms, the commands then leave earlier (margins of 7 to 8 ms) until those samples leave the window; the target rose 23 to 36 times a minute, the lead 1.7 to 2.3 ms above its lowest on average. The late samples' likely cause is the frame's work above (the commands made 2 to 6 ms late, their input read right after a frame's end in the `TMP66` logs), not proven for each rise.

### 14.3 The part's end (9 December 2026)

- Decisions 63 to 69 (section 2): the drawn delay and the whole milliseconds kept, the tools kept, the late command explained (the session script's reset moved), the deferred players' load kept, the input outside the frames' loop studied in part 5b.
- The scenarios (`scenarios.sh`, clang, this machine): `golden: SAME`.
- The server's tick (`tick_windows.sh`, 16 saber bots, the lowest of three rounds, against the part's base commit, the same game module): `mp/ffa3` 118.7 to 118.3 µs (-0.3 %), `mp/ctf5` 125.2 to 125.1 (-0.1 %), `mp/ffa2` 113.1 to 112.9 (-0.2 %), the same games; the tick runs without the network (`net_enabled 0`), which the simulator's change does not touch. The three rounds took 101 s.
- clang-format 23 on every changed file; no library with clang-tidy as errors touched.

## 15. Part 5b: the input outside the frames' loop ✅ (9 December 2026)

### 15.1 The survey

[../surveys/client-prediction.md](../surveys/client-prediction.md) section 3, its report [../surveys/client-prediction/05-input-thread.md](../surveys/client-prediction/05-input-thread.md) (85 sources). In short: Counter-Strike 2, VALORANT, Overwatch and Quake III process the input once per drawn frame (Valve: the events "queued up for processing on the next frame" while the game sleeps) and send a command per tick; no shipped engine is documented to make and send the commands on a thread apart from the frames: DOOM 3's optional 60 Hz input thread builds them but its multiplayer client does not use it, and DOOM 3 BFG's authors wrote that "Ideally, the usercmds would be built in another thread". Counter-Strike 2 and Overwatch date the inputs within the tick for the game's results, which is not this part's question (when a command leaves).

Read in this engine: SDL 3.4.20's `SDL_PollEvent` and `SDL_PumpEvents` on the main thread only (`SDL_events.h`), which `Platform_Frame` calls; on Windows the keyboard (`SDL_HINT_WINDOWS_RAW_KEYBOARD`, set by `platform.cpp`) and the relative mouse read raw on SDL's own thread (`WIN_RawInputThread`, its priority time-critical, woken when input comes), which sends their events itself, so that an event watch (`SDL_AddEventWatch`, "at any time from any thread") sees each one as it comes; on Linux and macOS the events come only when the main thread pumps. The keys reach the engine's actions through the binds and the command buffer (`+forward`, `+attack`), on the main thread. A frame's work alone with 16 bots, `com_speeds 1`: 1.2 ms on average, 3 at p99, 6 at most, nearly all of it the renderer's back end (`bk`).

### 15.2 Measured on a player's machine, decided (9 December 2026)

The game installed on the development machine (the MSVC build of 9 December 2026, the clocks' code as at part 5), a local game with 16 bots played by hand for 2 min 13 s, `netstats` at its start and end: 13,373 snapshots, none lost; the drawn delay 7.1 ms behind the newest snapshot, 0 interval extrapolated; the command clock 6 ms ahead of the drawn time, the input margin 3.8 ms on average, 2 at the lowest, 0 of 13,373 commands after their tick. The breathing is there (the lagometer's cyan draws the highest margin of each 50 ms), its cost 0.8 ms above the target of 3 ms on average: kept (decision 71), no code changed in part 5b.

## 16. The other players' extrapolation reviewed ✅ (9 December 2026)

Asked after part 5b (9 December 2026): the extrapolation is off (the other players are drawn between two snapshots only, since step 14's part 6), but its code should be right, precise and reactive for the day it comes back.

### 16.1 The code read

The server sends each player and NPC as `TR_LINEAR_STOP` (`BG_PlayerStateToEntityStateExtraPolate`, `bg_misc.cpp`, called by `ClientThink_real` and `ClientEndFrame`, `g_active.cpp`): its place, its velocity (`ps.velocity`), the command's time (`ps.commandTime`, the snapshot's tick), at most 50 ms; the cgame turns them into `TR_INTERPOLATE` (`CG_CalcEntityLerpPositions`, `cg_ents.cpp`), so that a player is held at its last place when no later snapshot is there, carried by the mover it stands on.

| # | found | if the extrapolation came back |
|---|---|---|
| 1 | the longest extrapolation, `trDuration = 50`, written "1000 / sv_fps (default = 20)": the base game's 20 Hz frame | a bound never chosen for 100 Hz (Source extrapolates up to 0.25 s, Unity up to 20 ticks: [../surveys/client-prediction/02-interpolation.md](../surveys/client-prediction/02-interpolation.md) section 3) |
| 2 | linear, from the velocity at the tick's end: no gravity, friction or collision | in the air ½·g·t² off (0.04 units at 10 ms, 1 at 50 ms); through a wall, a floor or a step until the next snapshot |
| 3 | no angles extrapolated (`apos` always `TR_INTERPOLATE`, no turn rate sent) | the body moves on, its yaw and its blade frozen |
| 4 | no smoothing when the next snapshot comes | a jump from the extrapolated place to the snapshot's |
| 5 | two branches of `CG_CalcEntityLerpPositions` unreachable for the players and the NPCs (the `TR_LINEAR_STOP` interpolation, the vehicles' branch): the trajectory's type is turned into `TR_INTERPOLATE` just before, in the received state itself (`currentState`, `nextState`) | to write again; whatever reads the received type sees the turned one |
| 6 | `BG_EvaluateTrajectory`'s `TR_LINEAR_STOP` right, the same on both sides; the time base (`commandTime`, the snapshot's tick) right; a mover's carry consistent (the velocity holds no push of a mover) | nothing |

### 16.2 Measured, corrected (decision 72)

First measured from a temporary log of every other player's received state at each snapshot, the places at 10 to 50 ms by the sent trajectory against the snapshots that follow: 10 to 20 times closer than held still (on the ground over 10 ms 0.07 units on average against 1.46, in the air 0.11 against 2.52). The bounds were then chosen on the same log, by horizon (in the air the gravity improved the mean, but worsened the p99 when the player lands, the fall going through the floor: the trace below), then measured in the engine by **`extrapmiss`** (a cgame command, `src/codemp/cgame/cg_ents.cpp`; the session script runs it beside `predictmiss`), which at each snapshot puts every other player's extrapolation from the state received h ms earlier against the snapshot's place: the corrected extrapolation (`CG_ExtrapolatePlayer`), the trajectory as sent alone (linear, no gravity, no wall, the angles held: the code before) and the place held (the drawing). `mp/ffa3`, 16 bots, a dedicated server, 25 ms each way, 125 frames per second, 40 s, about 14,000 cases per horizon; units, and degrees for the angles (the largest of the pitch's and the yaw's error); mean, p99:

| horizon | on the ground: corrected | as sent | held | in the air: corrected | as sent | held | angles: corrected | held |
|---|---|---|---|---|---|---|---|---|
| 10 ms | 0.075, 0.53 | 0.078, 0.61 | 1.48, 4.53 | 0.068, 1.67 | 0.096, 2.03 | 2.30, 5.95 | 0.21, 1.76 | 1.03, 3.01 |
| 30 ms | 0.39, 4.56 | 0.40, 5.54 | 4.45, 13.5 | 0.37, 6.12 | 0.67, 8.45 | 6.77, 17.4 | 1.09, 8.26 | 3.02, 9.01 |
| 50 ms | 0.90, 8.69 | 0.93, 9.09 | 7.41, 22.5 | 0.91, 12.8 | 1.73, 17.7 | 11.1, 28.8 | 2.80, 13.7 | 4.89, 15.0 |
| 100 ms | 2.88, 22.0 | 2.98, 23.3 | 14.8, 44.0 | 3.32, 28.9 | 6.38, 45.0 | 21.3, 56.0 | 7.25, 27.2 | 8.97, 30.0 |
| 250 ms | 13.0, 68.4 | 13.9, 72.7 | 36.2, 105 | 17.7, 84.1 | 33.3, 129 | 46.9, 120 | 17.4, 68.4 | 18.8, 75.1 |

Written (the drawing unchanged: the players held at their last place while no later snapshot is there):

| # (16.1) | before | now |
|---|---|---|
| 1 | `trDuration = 50` ("1000 / sv_fps (default = 20)") | 250 ms (`BG_PlayerStateToEntityStateExtraPolate`): at 250 ms still closer than held, on average and at p99; Source's 0.25 s; the message codec predicts the place from the velocity and the trajectory's time, not from this field |
| 2 | linear | in the air the server's gravity (½·g·t², the player state's `gravity`); the move traced with the player's box against the world and the movers, stopped at the first contact, on the ground the box's bottom raised by a step (`STEPSIZE`), which the movement code climbs (a full box made the p99 on the ground worse than the trajectory alone, 1.53 against 1.00 units over 10 ms) |
| 3 | the angles held | at the rate of the last two snapshots, at most 30 ms (`EXTRAP_ANGLES_MSEC`: carried 50 ms the p99 over 50 ms was worse than held, 17.2 against 15.0 degrees; carried 30 ms, 13.7); not across a teleport, nor from snapshots more than 100 ms apart; no cap on the rate (a cap would cut a player's fast turn; the smaller of the last two rates was worse on every horizon) |
| 4 | no smoothing at the next snapshot | none added: the snapshot's place is the server's, and a blend would draw a place that is not, for the precision's sake; the correction is now small (the extrapolation's error, 0.07 to 0.9 units on average up to 50 ms) |
| 5 | the trajectory turned into `TR_INTERPOLATE` at every frame in the drawn states, two branches unreachable | turned once when received (`CG_ReceivePlayerState`, `cg_snapshot.cpp`), the trajectory as sent kept apart with the state before (`playerExtrapState_t`, `extrapNewest`, `extrapPrevious`); the branches removed; what reads the drawn states sees what it saw |
| 6 | | `CG_ExtrapolatePlayer` (`cg_ents.cpp`), what the drawing would call |

- The drawn players unchanged: posetruth against posedrawn on the same session, the places p99 0.001 units (respawns apart); the scenarios `golden: SAME`; `ctest` 23 of 23; clang-format 23 on every changed file.
- The VM validations ALL OK (10 December 2026): GCC 15 and Clang 23 on Linux, MSVC on Windows, every preset's build and `ctest` (23 of 23).
- Measured on bots (they turn at most 300 degrees a second): a player turns faster, its angles' errors larger.

## 17. Part 6: the single player ✅ (10 and 11 December 2026)

### 17.1 The code read

The single player (Jedi Academy `src/code`, Jedi Outcast `src/codeJK2`) runs the server and the client in the same process, the game module and the cgame in one module sharing the game's entities and their Ghoul2 models; the server runs at 20 Hz (`sv_fps 20`); the two games follow the same rules below.

| # | where | found |
|---|---|---|
| 1 | `CG_PredictPlayerState` (`cgame/cg_predict.cpp`) | no prediction: `if (1)` returns into `CG_InterpolatePlayerState` before the `Pmove` loop (Raven's); the local player interpolated between the two snapshots around `cg.time`, then smoothed at each frame (`cg_smoothPlayerPos 0.5`: half way from the last frame's place; on a mover `cg_smoothPlayerPlat 0.75` and a push along the mover's motion), so at a pace that depends on the frame rate |
| 2 | `ClientThink` (`game/g_active.cpp`), `SV_UserMove`, `Com_Frame` | the server moves the player at each command it receives, at the command's time; the client made the command in its frame with the last frame's clock (`CL_SendCmd` before `CL_SetCGameTime`), the server ran it at the next frame's events |
| 3 | `CL_SetCGameTime` (`client/cl_cgame.cpp`) | the drawn time kept just under the newest snapshot (Quake III's drift of +1 or -2 ms at each snapshot); the other entities drawn between two ticks |
| 4 | `CG_AddSaberBlade` (`cgame/cg_players.cpp`), `WP_SaberDamageTrace` (`game/wp_saber.cpp`) | the server traces the blades the cgame drew: the cgame writes each drawn blade into the server's state (`muzzlePoint`, `muzzleDir`; Jedi Outcast's in `renderInfo`), the server's tick traces from the last tick's to the newest |
| 5 | `CalcMuzzlePoint` (`game/g_weapon.cpp`) | a shot leaves the muzzle the drawing wrote if it is less than `FRAMETIME * 2` (200 ms) old, the comment saying "2 frames" |
| 6 | `PM_SetAnimFinal` (`game/bg_panimate.cpp`) | the animations started at the last drawn frame's time (`cg.time`), the player's and the NPCs' |
| 7 | `CG_SetClientViewAngles` (Jedi Outcast's `cgame/cg_predict.cpp`) | `viewangles[PITCH] = angles[i]` for the three axes (Raven's); its writes into the drawn state overwritten right after in `CG_CheckModifyUCmd`, no effect measured |
| 8 | the movers (`CG_CalcEntityLerpPositions`, `cgame/cg_ents.cpp`) | drawn from the server's trajectory at `cg.time`, a stopped or blocked one at the server's place |

Not differences from the server: the third person camera's damping (by time, `Q_powf(dampfactor, dtime)`); the movement code rounds no velocity (`SnapVector` commented out).

### 17.2 The starting measure

A temporary log (`spdrawn`, `TMP73`) writes at each frame the drawn local player against the game's player state, each NPC and mover drawn against the server's place, each drawn blade, each animation's start and each shot's muzzle; a scripted session, 30 s of play in real time, the player running, strafing, jumping, turning and attacking with the saber among three NPCs (an enemy with a saber, a stormtrooper, an ally), Jedi Academy on `t2_rancor` and Jedi Outcast on `yavin_swamp` (on `artus_detention` Kyle has no saber yet and `give all` gives the weapon without its model), the frames held (10.00, 8.00, 6.94 and 3.00 ms on average).

| frames per second | the local player drawn, ms after its command was made (median), Jedi Academy, Jedi Outcast | drawn behind the server's place when running (mean, p99, units) |
|---|---|---|
| 100 | 65.5, 65.7 | 12.5, 20.3; 13.4, 23.4 |
| 125 | 63.9, 64.1 | 12.1, 20.3; 14.3, 26.8 |
| 144 | 62.3, 62.8 | 12.2, 21.2; 13.7, 24.7 |
| 333 | 59.0, 59.3 | 12.2, 20.4; 13.9, 22.8 |

| quantity | measured |
|---|---|
| the server ahead of the drawn time | 26 to 30 ms on average, 47 to 56 at most |
| an NPC drawn behind the server's place, moving | Jedi Academy 5.8 to 7.1 units on average, p99 9.5 to 12.2; Jedi Outcast 3.6 to 5.5, p99 10 to 35, at most 62 |
| the age of the blades a tick traces, at the tick | 56 ms (at most 60), at every frame rate |
| the drawn blade's tip at 40 units between two ticks, from the straight path the server traces | the player's p95 8.2 to 10.8, p99 18 to 26 units; the NPCs' p95 3.6 to 5.5, p99 8.6 to 12.6 |
| an NPC's animation's start against its place's tick | 51 to 60 ms before: its pose drawn about 56 ms ahead of its body |
| the player's animation's start against its command | 6 to 9 ms after |
| the shots' muzzles | 256 of 256 drawn 56 to 59 ms before the tick |
| a mover (`t2_dpred`'s plat) drawn behind the server's place | 12.5 units on average, 30.8 at most (26 frames moving) |

### 17.3 Decisions 73, 74, 77 and 78 written (10 December 2026)

One file for the two games, `src/code/cgame/cg_predict.cpp`, compiled by each game module against its own headers (decision 80, GUIDELINES section 6; Jedi Outcast's `cgame/cg_predict.cpp` removed), each tree's own parts small functions of the same name in its cgame: `CG_AddPermanentSolids` (`cg_ents.cpp`: Jedi Academy's permanent entities in the solid list, none in Jedi Outcast), `CG_VehicleModifyUCmd` (`cg_view.cpp`: each game's vehicle rule for the command's angles):

| | before | now |
|---|---|---|
| the local player drawn | between two snapshots, then smoothed | the game's player state after the newest command (`CG_PredictPlayerState`), the view angles of the newest command |
| on a moving mover | the smoothing and a push along the mover | moved as far as the drawn mover is from the server's place (the server carries the player at its ticks, `G_MoverPush`) |
| its events and view changes | at each snapshot (`CG_TransitionSnapshot`), two events at most between two snapshots (`MAX_PS_EVENTS`) | at each frame from the game's state |
| the command | made with the last frame's clock, run at the next frame | made at the frame's clock, run before the frame is drawn (`CL_Frame`, `Com_RunServerPackets`) |
| the player's animations | started at the last frame's time | at its command's time (`CG_AnimationStartTime`) |
| the dead prediction | the `Pmove` loop behind `if (1)`, `CG_TouchTriggerPrediction`, `CG_TouchItem`, `cg.predictedError` and `cg_errorDecay`, `cg.hyperspace` | removed |
| Jedi Outcast's `CG_SetClientViewAngles` | `viewangles[PITCH] = angles[i]` | the shared function, Jedi Academy's |

Measured on the same sessions (Jedi Academy and Jedi Outcast, 100 to 333 frames per second): the local player drawn at the server's place to the hundredth (0.00 units) at every frame, its command's time the drawn time; drawn 0 ms after its command was made (median; one frame at p95), 59 to 66 before. On `t2_dpred`'s plat (`MOVES=plat`: onto the plat, off it, back onto it as it rises), the player's drawn height above the drawn plat against its standing height, 1,112 and 1,120 frames: before 1.03 units on average, 4.05 at p95, 21.27 at most, its step at each frame -3.34 to +1.80 units from the plat's; now 0.02 (the standing height's rounding) and 0.00. The player's events with `cg_debugevents 1`, 30 s of the same session: `EV_FIRE_WEAPON` 49 and 54, `EV_STEP` 26 and 43, `EV_JUMP` 6 and 9, `EV_FALL_SHORT` 8 and 7 (two games in real time, not the same play). The drawn time's step at each frame against the real time's (whole milliseconds): equal at 64.5 % of the frames at 125 frames per second, 85.7 % at 333, 1 ms more or 1 to 2 ms less otherwise (the drift at each snapshot, the whole millisecond of the real time's log): the whole scene moves with it, the player too since decision 73. `ctest` 23 of 23; clang-format 23 on every changed file.

### 17.4 Decision 75, first step: the turns by time (decision 81, 10 December 2026)

Decision 75 in its order: (1) the bones' turns computed by the server at its tick, by time, drawn by the cgame between two ticks; (2) the animations started at the tick (the player's at its command, done); (3) the points (blades, muzzles, hands, feet, eyes, head, torso) and the blade's length taken from the server's pose, the cgame no longer writing them; (4) the Ghoul2 test of the hits at the server's time; (5) the server's tick, the saber's hits in the sessions, `golden: SAME` for the multiplayer. Read for it: the cgame also writes into the server's state the eyes (`eyePoint`, `eyeAngles`: lines of sight, the AI's aim, the force powers), the hands (`handRPoint`, `handLPoint`: the thrown saber, the grip, the lightning), the head, torso and feet, the legs' yaw (`ps.legsYaw`, the Ghoul2 test's yaw) and the blade's length (grown by `cg.frametime`); the Ghoul2 test of the hits runs at the client's time (`Com_Ghoul2Time()`, `sv_world.cpp`) on the bones the cgame last set.

The turns before, the cgame's at each frame (`CG_G2PlayerAngles`, the two games' `cgame/cg_players.cpp`): the legs moved towards their target by `cg.frameInterpolation` (the frame's part of the way between two snapshots) at each frame, at most 10 degrees a frame standing and 5 moving; the look by `cg.frameInterpolation` times its speed; a droid's head by `cg.frameInterpolation` times 0.25; a talking head's bob by `cg.frametime / 150`; the AT-ST's legs by per-frame clamps and `cg.frameInterpolation` (Raven's "FIXME: framerate dependant!!!"). The player's legs swung by a strafe, from 1 to 54 degrees of the 60 the move asks (`MOVES=strafe`, Jedi Academy, 12 swings or more): 142 ms at 85 frames per second, 37 ms at 333; in a game the legs' turn rate's p95 625 degrees a second at 100 frames per second, 1,667 at 333.

Written (`src/code/game/bg_turn.h`, the two games' one header, decision 80): a rule that moved a part of the way at each frame moves as far over the same time at 85 frames a second (`BG_TurnFraction`), a cap of degrees a frame becomes degrees over the time at 85 frames a second (`BG_TurnLimit`); the legs' rule, `min(|diff| f, cap)` a frame for f even over [0, 1), its mean at each 85th of a second (`BG_TurnCapped`: |diff| / 2 under the cap, cap - cap² / 2 |diff| above). Measured, the strafe's swing from 1 to 54 degrees: Jedi Academy 141 ms at 85 frames per second, 140 at 100, 141 at 333 (142 and 37 before); Jedi Outcast 142 and 141 at 85 and 333; the legs' turn rate's p95 425 degrees a second at every frame rate (5 degrees by 85). The raw curve at 85 frames per second the same as before to a frame (0, 19.4, 38.2, 54.0, 59.6 degrees at 48 ms steps, against 0, 19.4, 35.8, 50.4, 59.7); the return to the view one frame slower (the mean over f, where a fixed frame rate's f follow each other in a fixed order).

The server's pose at its tick (decision 75's first step, written 10 December 2026): every body but the player's posed at the end of each tick (`G_PoseBodies`, after the player's `ClientEndFrame`), the player's at each of its commands (`G_PosePlayer`, after `ClientThink_real`), its turns computed by the game's own rules (`CG_PoseBody`, the turns' code of each game's `cgame/cg_players.cpp` at the pose's time and over its time, from the server's place, angles and entity state, the other entities' places the server's) and the bones' angles they set kept with the pose (`src/code/game/g_pose.cpp`, the two games' one file: the last three poses of each body, `BG_G2SetBoneAngles` written once there); the cgame draws each body between its two poses around `cg.time` (`CG_PoseDrawn`), the player's pose its newest (its command's time, the drawn time). Measured (125 frames per second, 20 s, the NPCs of the two games' sessions): the drawn turns move at each frame, the frames that cross a tick (16 %) holding 12 to 19 % of the turns (26 % for one NPC), where a pose stepping at the ticks would hold all of them; the local player still at the server's place to the hundredth.

Decision 82: the animations' start at the tick (the second step) left to step 36; read for it: Ghoul2 shows an animation evaluated before its start at its first frame without its blend (`TimeAnimation`, `ApplyOverride`, `src/shared/ghoul2/skeleton.cpp`), which Raven's start at the last drawn frame's time never asks for.

Decision 75's third step, as it is written (10 December 2026, decisions 83 to 85): the game reads the bodies' points in `renderInfo` and the blades' in `ps.saber[].blade[]` (220 uses in 33 files of Jedi Academy's game, 223 in 29 of Jedi Outcast's), which the server's pose now writes; the cgame draws its effects (a lightning from a hand, a muzzle's flash, a light from the eyes) from points of its own, at the drawn time and place, in a copy kept in its `centity_t` (144 uses in 9 files of Jedi Academy's cgame, 138 in 8 of Jedi Outcast's). One function per game computes a body's points from a place, angles and a time (the hands, the feet, the eyes, the head, the torso, the crotch, the muzzle, each blade's base and direction); the server's pose calls it at its time on Raven's clock (`CG_AnimationStartTime`) from the server's place and its own pose's angles, the drawing at `cg.time` from the drawn place. The exceptions: the player's eye in the first person view the server's place and view height (decision 83), its muzzle the drawn weapon's barrel, which the cgame still writes; the AT-ST's gun alternated at each shot (decision 84); the blade's length grown at each pose and drawn between two poses (decision 85).

### 17.5 Decision 75, third step, first commit: the blades and the muzzles (11 December 2026)

Written in the two games' `cgame/cg_players.cpp`: one rule for a blade's base and direction (`CG_BladePoint`: its tag, Jedi Academy's `*blade<n>` or `*flash` and the saber types' offsets when the model has a single tag) and one for a weapon's muzzle (`CG_MuzzlePoint`, the gun of the next shot or of the last; Jedi Academy's vehicles `CG_VehicleMuzzles`), each called by the drawing at `cg.time` from the drawn place and by the server's pose (`CG_PosePoints`, called by `G_PoseOne` in `src/code/game/g_pose.cpp`) at the pose's time on Raven's clock (`CG_AnimationStartTime`) from the server's place and the pose's angles; a thrown saber's blades from the saber's own place on the server (`currentOrigin`, `currentAngles`). The pose writes what the game reads: the blades it traces (`ps.saber[].blade[]`, Jedi Outcast's one blade in `renderInfo`), the muzzle its shots leave (`renderInfo.muzzlePoint`, `muzzleDir`, `mPCalcTime` the pose's time), a vehicle's muzzles (`m_Muzzles`). The drawing keeps its own points in its `centity_t` (`drawnInfo`, Jedi Academy's `drawnBladePoint` and `drawnBladeDir`), which its effects take: an effect on the muzzle (`FxPrimitives.cpp`, `FxScheduler.cpp`), the flashes, the saber's light and marks.

| | before | now |
|---|---|---|
| the blades a tick traces | the drawing's (the cgame wrote each drawn blade into the server's state), 56 ms before the trace (at most 60) | the server's pose, at the trace's time: 0 ms, the player and the NPCs, in the two games |
| the muzzle a shot leaves | the drawing's, 56 to 59 ms before the tick | the server's pose, at the shot's time: 0 ms (in the first person view the drawn barrel, decision 83: one frame, 8 ms at 125 frames per second) |
| when a body is posed | the player after each command, the NPCs at the tick's end | also after its move and before its events (decision 86: `G_PoseMoved`, `ClientThink_real` before `ClientEvents`: its shots, its saber's trace); the poses after the command and at the tick's end made again at the same time (their turns over 0 ms), for what happens after the events |
| the AT-ST's main guns | switched at each drawn frame (`cent->gent->count`), the gun that fires the frame's parity | switched at each shot (`WP_ATSTMainFire`), the pose taking the gun of the next shot, the drawing flashing the gun of the last (decision 84); `CalcMuzzlePoint`'s own fallback no longer switches (it also gives the AI's aim: `NPC_utils.cpp`, `AI_Sniper.cpp`) |
| Jedi Outcast's saber in the first person view | the server traced the view model's blade (the view weapon wrote its tag's place into the server's state after the body's) | the body's blade, as the server poses it |
| an NPC outside the drawn view | its blades and muzzle as last drawn (a muzzle over 200 ms old gave way to `CalcMuzzlePoint`'s offsets from the eye) | posed at each tick like the others |

Left to the cgame: the first person barrel (decision 83; `cg.viewWeaponMuzzle` names the body whose muzzle the last frame's view weapon wrote, which the pose leaves), an emplaced gun's and an E-Web's muzzle (their aim set by the drawing: `cg_ents.cpp`, the chair in `CG_Player`), a body without Ghoul2 (no pose: `CG_Player`'s second branch), a cut hand's blade (drawn only: the owner's weapon model is gone with the hand). Read, not changed: in a slow motion with the force speed (`cg_timescale` under 1), the cgame runs the game's saber trace of each drawn body with a saber and the force speed at each frame (`WP_SabersDamageTrace` in `CG_Player`), its blades now the poses' (the player's at each command, an NPC's at each tick).

Measured (125 frames per second, 30 s each, the spdrawn log's new lines: `p` a blade the pose writes, `t` a trace of a body's blades with their time, `S` a shot with its muzzle's time):

| session | the blades traced, trace time - their time | the shots, shot time - their muzzle's time |
|---|---|---|
| Jedi Academy, the saber (third person) | 0 ms (575 player, 575 NPC traces) | 0 ms (45 player, 35 NPC) |
| Jedi Academy, a blaster in the third person view (`cg_gunAutoFirst 0`) | 0 ms (576 NPC traces) | 0 ms (18 player, 58 NPC) |
| Jedi Academy, a blaster in the first person view | 0 ms (576 NPC traces) | player 8 ms (one frame: the drawn barrel), NPC 0 ms (18, 72) |
| Jedi Academy, the saber thrown (`MOVES=throw`) | 0 ms (542 player, 574 NPC), the thrown blade up to 395 units from its owner | 0 ms (20, 3) |
| Jedi Outcast, the saber | 0 ms (575 player, 417 NPC traces) | 0 ms (43, 132) |
| Jedi Outcast, the saber thrown (`MOVES=throw`) | 0 ms (543 player traces, the thrown blade up to 397 units from its owner; 506 of 520 NPC traces, the 14 others a dead NPC's blade, its hand cut) | 0 ms (14, 34) |
| Jedi Outcast, a blaster in the third person view | 0 ms (271 of 375 NPC traces, the 104 others a dead NPC's blade, its body no longer drawn) | 0 ms (18, 123) |

The player's blade as drawn against the pose's at the same time: 0.000 units at every frame, base and tip (3,596 frames in Jedi Academy, 2,781 in Jedi Outcast): the player is drawn at its command's time, its animations on the same clock. An NPC's drawn blade is not the pose's of the same time: its animations run on Raven's clock, about 27 ms ahead of its body on average (decision 82). The other reads of a muzzle (the AI's aim, `CalcEntitySpot`, before its move) take the last tick's pose: 50 ms, the body as it stands before it moves. A save and its load eight times in a session (`MOVES=save`): no error; a session after a save and its load (`SETUP`): the traces and the shots at 0 ms (575 player, 575 NPC traces; 52, 33 shots), the player's drawn blade the pose's to 0.000 units. A dead NPC's blade is traced while its length lasts (`WP_SaberDamageTrace`, Jedi Outcast's over a length of 1), and only the drawing shortens it: a body the frame no longer draws keeps its blade, traced at its last pose for 1.35 s and 10.4 s in these sessions, as it was before at its last drawn place (the blade's length is the third commit's, decision 85). The AT-ST's guns at each shot (decision 84), on `t2_dpred` (the level's AT-ST: `use its_alive`, `use script_startatst`, the player 500 units in front of it): 10 shots at 0 ms, the left gun and the right by turns at every shot (the muzzle 4.4 units to the body's left, then 2.1 to 4.0 to its right); an AT-ST spawned by `npc spawn atst` never moves nor fires, before this commit as after it. `ctest` 23 of 23; clang-format 23 on every changed file; the multiplayer untouched (`src/codemp`, `src/shared`).

### 17.6 Decision 75, third step, second commit: the body's points (11 December 2026)

Written in the two games' `cgame/cg_players.cpp`: one rule for a body's points (`CG_BodyPoints`: its hands and feet, and its eyes, head, torso and crotch from the body when the body's eyes are the ones that count: an NPC, the third person view, a dead player, the first person saber), called by the drawing at `cg.time` from the drawn place (into `drawnInfo`, which the effects take: the lightning and the drain from a hand, the grip's and the push's blur, the spotlight from the eyes, the splash, the camera of the first person saber, the crosshair's trace) and by the server's pose (`CG_PosePoints`, into `renderInfo`, which the game reads: the lines of sight, the AI's aim, the force powers, the thrown saber's return) at the pose's time on Raven's clock from the server's place and the pose's angles; the legs' yaw (`ps.legsYaw`, the Ghoul2 test of the hits' yaw) the pose's (the drawing keeps its own, `drawnInfo.legsYaw`, for the camera's tag, `cg_camera.cpp`). In the first person view the player's eye is the server's place, view height and lean (`AddLeanOfs`, the camera's rule for the lean), its angles the view's, the head 8 units under it (decision 83); the view the cgame smooths (its bob, its steps) stays the drawing's (`drawnInfo`, `cg_view.cpp`). Jedi Outcast's player flying an X-wing (`fly_xwing`, drawn as its vehicle's model) has its eye at its place, as the drawing had it. The muzzle's fallback on the eye (`CG_MuzzlePoint`) takes the eye of the same points (the pose's or the drawing's). Left to the cgame: the bodies without Ghoul2 (`CG_Player`'s second branch, no pose).

The measure: a new log line, `k`, the points of every body at the tick's end against its place (its eye and right hand along its move since the last tick, for a body moving over 100 units a second), the same sessions (125 frames per second, 30 s) before the commit (the first commit's build with the log) and after it:

| quantity (mean, median) | before | now |
|---|---|---|
| an NPC's eye ahead of its body, moving (units): Jedi Academy, the saber; a blaster in the first person view | -3.66, -1.72; -1.82, -1.41 | 7.02, 8.72; 7.15, 8.83 |
| the same, Jedi Outcast | -1.56, 0.04; -4.66, -2.05 | 4.73, 5.79; 5.73, 6.81 |
| an NPC's right hand ahead of its body, moving (units): Jedi Academy; Jedi Outcast (the saber) | -2.63, 0.24; -4.91, -5.86 | 9.55, 11.36; 2.73, 1.53 |
| the player's eye ahead of its body, running in the third person view, for reference (units): Jedi Academy; Jedi Outcast | 5.16, 6.88; 6.04, 6.80 | 4.82, 7.13; 6.30, 6.88 |
| the player's eye in the first person view against its place and view height (units, mean and p95): Jedi Academy; Jedi Outcast | 0.75, 4.65; 0.59, 1.88 | 0.00, 0.00; 0.00, 0.00 |

An NPC's points are now where the server has its body, ahead of it as a running body leans, as the player's are (drawn at the server's place since decision 73); they were computed from the drawn body, 26 to 30 ms behind the server on average (section 17.2). The blades and the shots stay at 0 ms (section 17.5), the player's drawn blade the pose's to 0.000 units. `ctest` 23 of 23; clang-format 23 on every changed file; the multiplayer untouched. Read, left as it is: the drawing still writes the place (`ps.origin`) of a body riding a vehicle or held by a rancor, a wampa or a sand creature (its drawn bolt's place, `CG_Player`), and the sand creature's victim's yaw.

### 17.7 Decision 75, third step, third commit: the blade's length and the water (11 December 2026, decision 85)

Written in the two games' `cgame/cg_players.cpp`, called by the server's pose (`CG_PosePoints`) once over each pose's time (the pose made again at the same time changes no length): the blade's length (`CG_BladeLength`: a tenth of its full length every 100 ms over the pose's time, growing while the blade is on, at once to its full length in a super break's win, shrinking while it is off; the turn on's animation, `WEAPON_RAISING` for 250 ms, when it starts), the blade kept out of the walls from its pose (`CG_BladeClip`: almost none when its base is behind a wall from the body, shortened to the wall it meets, out of water when it meets nothing) and the water (`CG_CheckSaberInWater`, a saber off in water kept off, `SEF_INWATER`; the saber turned off at the next pose). The pose keeps each blade's length (`poseRecord_t::bladeLength`, `G_PoseBlade`) and the drawing draws it between two poses (`G_PoseBladeAt`, `CG_DrawnBladeLength`), its light and its marks too; the turn on's sound plays when the drawn blade starts. The drawing writes no length, no water flag, no weapon state. The blade's trace against the walls no longer meets the bodies (the drawing's `cg_saberEntMarks` made it stop at a body during an attack, a mark's choice).

| | before | now |
|---|---|---|
| the blade's length | grown and shrunk by the drawing at each drawn frame (`cg.frametime`), the server tracing what the last frame wrote | the server's pose, at each tick (each of the player's commands), drawn between two poses |
| the turn on's animation | started by the drawing | the pose |
| a blade meeting a wall | shortened by the drawing at each drawn frame (its rest at a wall depended on the frame rate) | shortened by the pose at each tick (each command) |
| a saber off in water | found by the drawing (`SEF_INWATER`), turned off by it | the pose |

Measured (125 frames per second, 30 s; the log's `u` line, each blade's length at each of the server's traces; the same sessions before, the second commit's build with the log, and after):

| quantity | before | now |
|---|---|---|
| a growing blade's rate between two traces, against a tenth of its length every 100 ms (p5, p50, p95): Jedi Academy, the saber turned off and on (`MOVES=toggle`); Jedi Outcast, the same | 0.920, 1.000, 1.140; 0.980, 1.000, 1.000 | 1.000, 1.000, 1.000; 1.000, 1.000, 1.000 |
| a shrinking blade's rate, the same (p95): Jedi Academy; Jedi Outcast | 3.125; 1.775 | 1.000; 1.640 |
| the length at the first trace after the blade is turned on (mean): Jedi Academy; Jedi Outcast | 0.00 (10 times); 2.99 | 0.78 (the pose grows it from the command); 1.02 |
| Jedi Outcast on `yavin_swamp`, the saber session: the traces with the saber kept off in water, the NPC's turnings on and off | 174, 73 | 216, 53 |

The rates over 1 when shrinking are the walls' (a blade shortened as it goes off), the drawing's at each frame before; the growth slower than the rule in the saber sessions (p5 0.10 to 0.15, before as now) is a blade shortened at a wall while it grows. The blades and the shots stay at 0 ms (section 17.5), the player's drawn blade the pose's to 0.000 units (Jedi Academy 3,000 to 3,596 frames a session, Jedi Outcast 2,931 to 3,206). A trace of a blade off (its length 1 or less, which `WP_SaberDamageTrace` does not trace) keeps its last pose's time in the log's `t` line: a thrown saber off in water, 231 traces in Jedi Outcast's toggle session (47 before), none traced. A body no longer drawn now has its blade shortened at its poses: a dead NPC's blade, traced at its last place for 10.4 s while only the drawing shortened it (section 17.5), now goes off at the rule's rate (read, not measured on a dead NPC). `ctest` 23 of 23; clang-format 23 on every changed file; the multiplayer untouched. Left: the cgame's weapon command turns the player's saber off itself (`CG_Weapon_f`, `cg_weapons.cpp`: the command's effect, read, not changed), Jedi Outcast's bodies without Ghoul2 grow their blade in the drawing (no pose).

### 17.8 Decision 75, fourth step: the Ghoul2 test of the hits on the server's pose (11 December 2026, decisions 87 and 88)

Read: the server's test of a body's model (`SV_ClipMoveToEntities`, `src/code/server/sv_world.cpp`, the two games' engine) gave `G2API_CollisionDetect` the legs' yaw alone (`{0, ps.legsYaw, 0}`), the place (`ps.origin`) and the last drawn frame's time (`Com_Ghoul2Time()`: the client's time when set at the last frame, else the server's); the model's skeleton is built at that time from the bones last set on the instance the game and the drawing share, the drawing's (`CG_PoseDrawn`, between two poses at `cg.time`) or a pose's (`G_PoseOne`); the test skins the bones as evaluated, not as smoothed over the frames (`EvalBoneCache`). The player's saber traces right after a tick, before a frame is drawn, and the player is drawn at its pose: those tests were at the pose already. A body hit before its own think in the tick (a missile's or another NPC's trace) was tested with its drawn bones and its animations at the last frame's time, 46 to 57 ms past its pose's, its place and blades at its pose; a body with a scale (some of Jedi Outcast's NPCs: 0.94, 1.10) at its place not raised, where the drawing and the pose raise it by 24 times the scale over 1; a body tilted (the legs' pitch and roll of a body gripped in the air, a flying Boba Fett or rocket trooper; -8.6 degrees of pitch seen in Jedi Outcast) upright.

Written: the server's test takes the body from the game (`game_export_t::PoseForHitTest`, the two games' `game/g_public.h`, `GAME_API_VERSION` 15; `G_PoseForHitTest` in `src/code/game/g_pose.cpp`): the newest pose's bones set on its model, its angles, its place raised by its scale, its animations' time (`poseRecord_t::animTime`, `CG_AnimationStartTime` at the pose); a body not posed yet as before, or whose newest pose is more than 200 ms from the tick (another body's at its number or another level's: `G_PoseOne`'s gap; in the sessions the player's command 53 ms at most from the tick, a pose hit 60 ms) (decision 87). A body a test poses while a frame is drawn has its drawn bones set again before the scene is rendered (`G_PoseFrameStart` at the start of `CG_DrawActiveFrame`, `G_PoseFrameRender` before `cgi_R_RenderScene` in `CG_DrawActive`; decision 88).

| | before | now |
|---|---|---|
| the bones tested | the last set on the model: the drawing's at the last frame or a pose's | the body's newest pose's |
| the animations' time | the last drawn frame's (`Com_Ghoul2Time()`) | the pose's on Raven's clock (`animTime`: an NPC's the frame's before its pose, the player's its command's) |
| the orientation | the legs' yaw | the pose's angles, their pitch and roll too |
| the place | `ps.origin` | `ps.origin` raised by the scale, as drawn and posed |
| a test while a frame is drawn (the slow motion) | the drawn bones, the frame's time | the pose; the drawn bones set back before the render |

The measure: a new log line, `h`, at each hit of a body's model (the hook of `gi.trace`, `TMP73`), its points (hands, feet, eye, torso, crotch) as the test had them against its newest pose's, the same sessions before (the third commit's build with the log) and after (125 frames per second; the fights: the player still, two reborns, two stormtroopers and allies, 60 s):

| session | hits, before; after | the points' largest distance, tested against the pose (units; mean, p95, max), before | after |
|---|---|---|---|
| Jedi Academy, the saber, 30 s | 37; 52 | 0, 0, 0 | 0, 0, 0 |
| Jedi Academy, a blaster in the third person view, 30 s | 37; 21 | 0, 0, 0 (one NPC hit by another: 0.004) | 0, 0, 0 |
| Jedi Outcast, the saber, 30 s | 23; 50 | the NPCs' hits on NPCs 1.84, 2.40, 2.40; the player's 0.32, 2.40, 2.40 (the scale) | 0, 0, 0 |
| Jedi Outcast, a blaster in the third person view, 30 s | 55; 58 | the NPCs' hits on NPCs 2.09, 9.17, 9.30 | 0, 0, 0 |
| Jedi Academy, the NPCs' fight, 60 s | 140; 236 | the NPCs' hits on NPCs 4.44, 19.0, 36.5 (an attacking NPC's hand, its animations 57 ms past its pose); the player's 1.52, 4.0, 4.0 | 0, 0, 0 |
| Jedi Outcast, the NPCs' fight, 60 s | 73; 52 | the NPCs' hits on NPCs 3.31, 10.7, 10.9; the player's 0.96, 1.44, 1.44 | 0, 0, 0 |

The player hit: 0 before as after (drawn at its pose). After: every hit's test took the body from `PoseForHitTest` (540 hits in the eight sessions, none as before), its points at the pose to 0.000 units. The slow motion (`MOVES=speed`: `setForceAll 3`, the force speed, the saber swung forward): Jedi Academy 29 hits tested in the drawing, at the pose, 35 drawn bodies' bones set back before the render.

Checked besides: the slow motion in Jedi Outcast, whose force speed sets none (`timescale 0.5` set by hand, `MOVES=speed`): 5 drawn bodies' bones set back, its 3 hits at the pose; a session after a save and its load (`SETUP`, the Jedi Academy fight, 60 s): 58 hits, all at the pose; a save and its load eight times in each game (`MOVES=save`): no error (Jedi Academy's renderer prints `glGetError() = 0x501` at each load, the build before as after). `ctest` 23 of 23; clang-format 23 on every changed file; the multiplayer untouched (`src/codemp`, `src/shared`). Left as they were: the entities that are not bodies (a Ghoul2 model without a client), tested at their `currentOrigin` and `currentAngles` at the last frame's time (`Com_Ghoul2Time()`).

### 17.9 Decision 75, fifth step: the server's tick and the saber's hits (11 December 2026, decisions 89 to 97)

The multiplayer: its sources unchanged since the part's base (`src/codemp`, `src/shared`, `test`), the scenarios `golden: SAME`.

The measure: a temporary timing of the single player's tick (`ge->RunFrame`), of the player's command (`ge->ClientThink`) and of the cgame's frame (`CG_DRAW_ACTIVE_FRAME`), and a log of the saber's hits (`G_Damage` with `MOD_SABER`, the attacker's animation and saber move) and of the saber locks' starts, the same in the part's base built in a worktree and in this build. The sessions in a fast mode (the session script's `FAST=1`: `fixedtime 8` and `com_debugSeed` on the command line, where the cheat cvars are taken, `com_maxfps 0`: a game of 60 s in 15 s, the same seed replaying the same game, checked by two runs; the sessions before set `com_debugSeed` in their cfg, which the engine refused), the games pinned to logical cores 20 to 23, the virtual machines off. The arenas' games were played with decision 93's engine change applied by the measuring patch (`sp_saber_patch.py`; withdrawn after, decision 96: without a timescale under 1 it changes no frame). A fast session on a level whose opening cinematic has no skip script is not drawn after the skip, which never ends (Jedi Outcast's `yavin_swamp`, decision 96): Jedi Outcast's fights on `duel_pit`.

The profile (samply through ETW at 8,000 Hz, a fast fight, seed 7): the poses take 34.1 % of Jedi Academy's tick and 66.4 % of Jedi Outcast's; in them the model looked up by its name at each Ghoul2 call (`RE_RegisterModel` in `G2_SetupModelPointers`, twice for each bolt's matrix) 14.0 % and 35.8 %, the pose at the tick's end 14.5 % and 14.8 %, the surface bolts 8.4 % and 14.4 % (decisions 91 and 92).

| µs, mean (seeds 5 to 7; the arenas 1 to 10) | the part's base | before decision 91 | now | now against the base |
|---|---|---|---|---|
| the tick, Jedi Academy's fight (seven bodies) | 250.8 | 414.8 | 319.9 | +69 |
| the tick, Jedi Outcast's fight (`duel_pit`) | 38.9 | 100.4 | 77.8 | +39 |
| the tick, the arenas, Jedi Academy; Jedi Outcast | 64.4; 58.2 | | 90.6; 79.2 | +26; +21 |
| the player's command, Jedi Academy's fight; Jedi Outcast's | 16.8; 8.6 | 36.8; 18.6 | 29.5; 13.7 | +13; +5 |
| the cgame's frame, Jedi Academy's fight; Jedi Outcast's | 311; 81 | 327; 78 | 293; 62 | -18; -18 |
| the cgame's frame, the arenas | 167; 83 | | 133; 63 | -34; -20 |

Decision 91 changes no game (its fights the same as before it, hit for hit) and takes the drawing below the base's: in Jedi Academy's fight at 125 frames per second, +1.4 ms a second for the ticks against -2.25 for the frames. `ghoul2_fuzz_calls_sp` and `ghoul2_fuzz_calls_jo` 2 minutes each (64,330 and 93,336 inputs), no finding.

The saber's hits (the arenas: Jedi Academy's `mp/duel1` and Jedi Outcast's `duel_pit` loaded in the single player, three reborns against Kyle and Luke, the player still, 60 s, seeds 1 to 10; a reborn's team, `TEAM_ENEMY`, fights only `TEAM_PLAYER`):

| | the part's base | now |
|---|---|---|
| Jedi Academy, the hits between NPCs other than the stab downs and the super break wins: a minute, damage a hit | 19.0, 17.5 | 20.6, 18.1 |
| Jedi Academy, the stab downs (`BOTH_STABDOWN`, uncapped): sequences, hits a sequence, damage a sequence | 10, 8.4, 652 | 4, 4.0, 172 |
| Jedi Academy, the super break wins (uncapped); the locks | 6; 3 | 0; 1 |
| Jedi Outcast, the hits between NPCs: a minute, damage a hit; the locks | 25.8, 14.6; 9 | 22.2, 16.5; 11 |
| Jedi Outcast's fight (`duel_pit`, two reborns, two stormtroopers, Jan), the hits between NPCs: a minute (0 to 44 a game), damage a hit; the locks | 11.8, 38.6; 16 | 14.4, 24.1; 8 |

The stab downs searched (decision 94), Jedi Academy's arena: the blades' commit (decision 75's third step's first, section 17.5) 10 sequences, 7.6 hits a sequence, 773 damage; the blade's length's (decision 85's, section 17.7) 6, 7.5, 608; this build with the test of the hits as before decision 87 the same games as the blade's length's; with each element of decision 87 put back as before alone: the legs' yaw alone 4, 4.0, 172 (the same games as now), the last frame's time 7, 4.6, 359, the bones left 4, 4.2, 194, the place not raised 8, 7.4, 641. The cause: a reborn's model (scale 0.94, `reborn.npc`) drawn 1.44 units lower than its place so that its feet stay on the ground, and tested so since decision 87; before, a reborn on the ground was tested 1.44 units above its drawn body, where the blade of a stab down met it longer. Kept (decision 95). The super break wins and the locks are too few to conclude; Jedi Outcast's three games of the fight (base 7 hits, now 75) were the games' spread (decision 97).

`ctest` 23 of 23; clang-format 23 on every changed file; the measuring code removed after the measures (its patches and the session script's fast mode kept for decision 79); the multiplayer untouched.

### 17.10 Decision 79 written: the single player's measuring tools (11 December 2026, decisions 98 to 100)

Written once for the two games, in `src/code/game/g_pose.cpp`: the game's command `posetruth` (`posetruth.txt`: each body at each of its poses, `p` with its animations and their frames at the pose's animations' time and their loops' lengths, its place, view angles, legs' yaw and torso's turn, `b` with each blade the pose traces, `G_PoseTruthBlade` called by `CG_PosePoints`), the cgame's command `posedrawn` (`posedrawn.txt`: each body as drawn at `cg.time`, `CG_PoseDrawnBody` after `CG_PoseDrawn`, the torso's turn drawn between two poses, kept beside the poses only while a log is open, `g_poseTorso`; each drawn blade, `CG_PoseDrawnBlade`; each frame's local player against the game's, `f`, and each NPC and mover drawn against the server's place, `e`, `CG_PoseDrawnFrame`); in the game folder of the home path, a second call closing the file; the logs closed, nothing but a test at each pose and at each drawn body, blade and frame. The temporary log (`spdrawn`, `TMP73`) and its calls removed from the two games (`cg_view.cpp`, `cg_players.cpp`, `cg_consolecmds.cpp`, `cg_local.h`, `g_active.cpp`, `g_weapon.cpp`, `g_main.cpp`, `bg_panimate.cpp`, `g_pose.cpp`: 599 lines). `pose_cmp.py --tick 50` takes the server's two poses around a drawn frame at most 50 ms apart; at its default of 10, the outputs of three multiplayer sessions' logs the same bytes as before. In `docs/modernization/tools/predict/`: the session script (`sp_session.sh`), `sp_cmp.py` (the frames' `f` and `e` lines; the temporary log's blades only when it reads one), the part's other analyses with their log named in their header (`sp_blades.py`, `sp_bladematch.py`, `sp_points.py`, `sp_length.py`, `sp_yaw.py`, `sp_strafe.py`, `sp_catchup.py`, `sp_smooth.py`, `sp_lift.py`, `sp_hits.py`, `sp_tick.py`, `sp_saber.py`), the levels' entities (`find_ents.py`, `sp_movers.py`) and the measuring patches (`sp_tick_patch.py`, `sp_saber_patch.py`).

Measured with them (125 frames per second, 30 s, the saber sessions; `pose_cmp.py --tick 50`): the drawn bodies against the server's poses, the place, the view angles, the legs' yaw and the torso's turn 0.000 to 0.001 on average (18,402 frames in Jedi Academy, 29,121 in Jedi Outcast); the animations' frames 0.71 and 0.53 frames apart on average in Jedi Academy, 0.42 and 0.29 in Jedi Outcast, and an NPC's blades p95 9.4 to 10.1 units at the base, 26.7 to 29.7 at the tip (its animations on Raven's clock, the frame's time before its pose: decision 82); `sp_cmp.py`: the player drawn at the game's place to 0.00 units, the server 27.2 ms ahead of the drawn time on average, an NPC drawn 5.6 (Jedi Academy) and 4.9 (Jedi Outcast) units from the server's current place when it moves. `ctest` 23 of 23; clang-format 23 on every changed file; the multiplayer untouched.

### 17.11 Part 6's end (11 December 2026, decisions 101 to 108)

The drawing wrote into the game's state, read in part 6 and decided at its end: a rider's place (`ps.origin`, the driver bolt's as drawn), a rancor's or wampa's victim's (the monster's drawn bolt) and a sand creature's victim's, with its yaw. The server placed the first two itself at each of their updates (`AttachRiders`; `G_HeldByMonster` in `ClientThink_real`) and never the third, held only by the drawing (out of the drawing, it stayed where it was caught). Written: the drawing no longer writes them (decision 101); the server places the sand creature's victim at the bolt of the creature's mouth where the server has the creature, its yaw the bolt's, after the victim's move and before its pose (`G_HeldBySandCreature`, decision 102); the body still drawn at the drawn bolt.

Measured (a temporary print at each of the server's placements of a held body, never committed: the place it had, which the others read since its last placement, against the place the server gives it; the player held, 45 s of play; the builds of decision 79 and this one):

| | before | now |
|---|---|---|
| the rancor's victim (`mp/siege_desert`), p50, p95, p99, largest (units) | 0.000, 0.000, 10.9, 19.5 (474 placements): the drawn bolt, the server's when the rancor stands still, up to 19.5 units off when it moves (its drawing behind its place on the server) | 0.27, 1.47, 6.3, 7.1 (978): the mouth's own motion from one command to the next, the place always the server's |
| the sand creature's victim (`t1_danger`) | never placed by the server: the drawn bolt only | placed at each command (5,728 placements in 45 s): 89 units at the grab, then 0.05 to 0.17 a command |

The multiplayer's `mp/siege_desert` loaded in the single player crashes after some 20 s of game, with the build before decision 101 as with this one, with or without god mode, the player left at its spawn far from the rancor: a multiplayer siege level in the single player, not looked at further. Left (decisions 103 to 107): the weapon key's saber (`CG_Weapon_f`), the emplaced guns' and the E-Web's aim and muzzle, the bodies without Ghoul2 (the mouse droid and the training remote), the slow motion's saber trace run by the drawing, `yavin_swamp`'s cinematic in a fast session.

The part's checks: the multiplayer's sources untouched over the whole part (`golden: SAME`), the single player's tick measured against the part's base (section 17.9), the VM validations ALL OK at each commit; `ctest` 23 of 23; clang-format 23 on every changed file.

## 18. Part 7: the audit ✅ (11 and 12 December 2026)

Five readers went through the step without changing a file, one each: decisions 1 to 41, 42 to 72, 73 to 82 and 83 to 108 (where each decision is made and what proves it, and the defects of the code they wrote), and CHANGES.md's sections 68 to 72 against this page; beside them, sweeps of the step's added lines against GUIDELINES.md (the includes, the enumerations, the math functions, the printing, the copyright, the comments, the temporary markers, the orphans). Every point was verified at the step's last commit before it was presented; a point that shows in a game was reproduced before its fix; decisions 109 to 133 (section 2). The 108 decisions are made as written, but for the points below.

### 18.1 The defects, before and now

| decision | before | now | measured (125 frames per second) |
|---|---|---|---|
| 109 | Jedi Academy's cinematics evaluated their animations in the file the model was set up with (decision 91's cache), `_humanoid.gla` in place of the level's cinematic file: on `academy1`'s opening cinematic a kneeling student drawn stretched flat on the floor | the file's change sets the model up again | the cinematic's screenshots at 3 to 36 s the same as with the change built apart, the student kneeling as the others |
| 110 | the piloted vehicle's trail and exhaust made at every frame (its debounce put back with the vehicle's state, decision 51) | 20 a second at most, the debounce the drawing's | a swoop's ride on `t2_trip`, 31.4 s: 125.0 effects a second, now 17.9 |
| 111 | in a demo, following a player or with `cg_noPredict 1`, the piloted vehicle's animations never dated: drawn from an old time | dated by the snapshots | an AT-ST's demo played again: its legs' frame 7.263 frames off on average (p95 13.2), now 0.006 (p95 0) |
| 112 | the drawing's traces (a missile's stop, the camera, the marks) met a moving brush model at the newest predicted command's time | at the time the frame draws it | `mp/ffa3`'s lift ridden, 142 frames: 33 units from its drawn place (median; 35 at most), now none |
| 113 | the damage of a mover's push (a crusher, a rotating mover's impact, a body crushed) at each tick: 5 times as much a second | on the 20 Hz instants, as its `blocked` | `mp/ffa5`'s train (`spawnflags` 33, 2 damage a push that cannot move a player): a player it pins lost 200 health a second, now 40, as before the step; the scenarios `golden: SAME` (none has it) |
| 114 | a door turned back by a player's touch jumped at its next tick: its new move dated by the logic clock, up to 40 ms before its place | turned back from its place at that place's time | `mp/ffa5`'s door entered while it closes: the step of the reversal's tick 17.6 to 31.1 units (4.8 usual), now 5.2 to 6.0 |
| 115 | a missile's or an item's bounce in its first tick, launched on the logic clock, timed as if its trace started at the previous tick: a speed off by gravity times up to 40 ms (32 units a second, computed) | from its launch (explicit: `launchedOnLogicClock`) | 54 first-tick bounces of flechette shards in 40 s, their time 2 to 10 ms earlier (their speed, straight, the same); `golden: SAME` |
| 117, 133 | the single player's view at the player's server place while the vehicle it rides or the monster that holds it is drawn between two ticks | the view moved as far as the drawn carrier is from the server's (`CG_PlayerCarrierOffset`, as decision 73 for a mover) | a swoop ridden on `mp/duel1`, 668 units a second on average: the view 15.58 units off the drawn swoop on average (p95 41.79, 45.25 at most), now 0.00; `t1_danger`'s sand creature, 5,676 frames held: 0.02 on average (12.52 at most, at the grab), now 0; the rancor of `mp/siege_desert` grabbed no player in two sessions of 15 s (the level crashes after some 20 s, section 17.11) |
| 119 | under a timescale (the force speed), the turns Raven moved at each drawn frame slowed with the world: the legs, the look | by the real time, as at 85 frames per second | a strafe's swing to 54 degrees at `timescale 0.5`: 264 real ms, now 136 (136 at a timescale of 1, before as now) |
| 120 | Jedi Outcast's player's events skipped during the force speed (its original code) | issued, as Jedi Academy's | a Jedi Outcast session, 2,080 frames of 2,399 in the slow motion: 71 `EV_FIRE_WEAPON`, 7 `EV_FOOTSTEP`, 2 `EV_STEP` of the player issued |
| 121 | Jedi Outcast's starts without a blend and both games' lock frames at the last frame's time; the spine's correction read at the tick | at the pose's animations' time | by construction (the same clock as the pose) |
| 122 | an NPC coming back into the PVS had its pose's legs reset by the cgame; a look at the player in the first person view at the drawn camera | reset by the server's pose alone (a body new at its number, a teleport); the server's eye | the sessions below |
| 123 | an item's flags and list taken from the drawn snapshot | from the snapshot the prediction starts from | the sessions below |
| 124 | the predicted vehicle not blended as the server with `cg_animBlend 0`; the turbo's shift sound against `level.time`; the loopback's ring keeping 64 packets with the simulator off | blended as the server; the command's time; the newest 16 | by construction |
| 128 | the drawing let a rancor's victim go; a new body's first turn on silent at a reused number; the poses' logs left open across a load | the server alone; cleared; closed | a save and its load eight times in each game, no error |

Not reproduced: decision 116 (a session of 40 s against Alora with `g_debugSaberLocks 1`, three breaks, none predicted: the client lacks `saberLockHits`). Checked and left: decision 118 (`t3_hevil`'s four fans turning on the vertical axis: the player placed on each stays on a fixed floor, its yaw 0.35 degree in 5 s; Jedi Outcast's `artus_detention` fan never started; the other rotating movers of the two games turn on a horizontal axis). The bodies without Ghoul2's legs (`mouse`, `remote`: `torsomodel none`, no turn) and a loopback packet dated 0 when `net_delaysim` is set during a session were left as they are.

### 18.2 The rules and the documents

Decisions 125 to 132: the second prediction removed (the counts `predictmiss` kept made at every tick it compares), the three other aids kept through the project's scanning and math; the orphans of the step removed; the eight includes of section 4; `CG_PoseBody`, `CG_PoseDrawn` and `CG_BodyPoints` once in `src/code/cgame/cg_pose.cpp` (each game's own parts `CG_G2PlayerAngles`, `CG_DrawnAnglesFlat`, `CG_EyeForwardAxis`, `CG_PoseNewBody`); the comments; the values that also meant none made explicit; the latency simulator's four streams in `randStream_t`; this page (sections 1 to 3, 7, 10, 14, 17), [../PLAN.md](../PLAN.md) (steps 13 and 33), [README.md](README.md), the tools' headers and [../CHANGES.md](../CHANGES.md) (sections 1, 5, 6, 27, 54, 68 to 72, the summary, the delays, the header). Found besides and left: the preset `windows-clang-tidy`'s target `ghoul2_fuzz_calls` stops on the shared engine files it compiles (`src/shared/ghoul2/engine`, which GUIDELINES section 5 keeps out of clang-tidy), no object of them built in that folder before; Ghoul2's library and its other fuzzers at zero.

### 18.3 The checks

- `ctest` 23 of 23; the scenarios `golden: SAME` (clang, this machine); clang-format 23 on the 60 changed files of code.
- The single player: Jedi Academy's and Jedi Outcast's saber sessions (30 s), the drawn bodies against the server's poses 0.000 to 0.004 on average, the player drawn at the game's place to 0.00; the arenas in the fast mode against the step's last commit, seeds 7 to 9 (the games part at the first pose, decision 122 starting the turns from the server's angles): the blades' tip p95 19.4 to 32.9 units against 24.2 to 30.9, both ways by the seed; a save and its load eight times in each game, no error.
- The multiplayer against the step's last commit: `mp/duel1` with 4 bots chased (`cg_testChase 1`), the contacts' misses 164 ticks (0.10 units on average, 1.71 at most) against 301 (0.17, 2.63), the blades' tip 1.89 against 1.79 on average; `mp/ffa3`, 8 bots, `net_losssim 5`: no position missed but in a contact (0 against 2 ticks).
- The fuzzers of Ghoul2's calls, 2 minutes each: the single player's 108,236 inputs, Jedi Outcast's 147,231, the multiplayer's 90,032, nothing found; clang-tidy at zero on Ghoul2's library and its fuzzers of the skeleton, the meshes and the loads.
- The server's tick (`tick_windows.sh`, 16 saber bots, the lowest of three rounds, against the step's last commit, the machine quiet): `mp/ffa3` 117.8 to 118.1 µs (+0.3 %), `mp/ctf5` 125.0 to 125.1 (+0.1 %), `mp/ffa2` 112.4 to 112.5 (+0.1 %), within the rounds' spread (0.3 to 1.1 µs), the same games.
- The VM validations ALL OK (on Windows MSVC's internal error C1001, an in-page error reading the shared folder, at the release build's link, built again from clean by the script and passed).

## 19. Part 8: the step's end (12 December 2026)

Decisions 134 to 152 (section 2); the VM validations ALL OK (on Windows the release build's link stopped by MSVC's internal error C1001, an in-page error reading the shared folder, then built again alone, its tests 23 of 23), the fixes tried by hand at the part's end (Jedi Outcast's `kejim_post`: one sound a shot, the bolt from the barrel with its sound in and out of the force speed, the saber at the first switch), nothing found. The multiplayer was tried by hand on the VPS before the part, nothing found; the single player's two games were tried by hand on this machine with the MSVC build (decision 137): Jedi Academy's `t2_trip` (a swoop, the saber against reborns, the force speed, a save and its load) and `t1_danger` (held by the sand creature) found nothing; the force speed's mouse sensitivity, asked about then, is Raven's (the field of view widened by the power and the sensitivity scaled by `fov_y / 75`, not slowed by the timescale: `cg_view.cpp`, the same in the original source). Jedi Outcast's `kejim_post` found what follows, each reproduced by a scripted session, compared with the step's base (`f120648ad`) and decided before its fix.

### 19.1 The defects found, before and now

| decision | before | now | measured |
|---|---|---|---|
| 144 | Jedi Outcast played each of the player's events twice: from the game's state and again from its entity, which the game fills with its newest event (Raven's comment: "double events for the player"; Jedi Academy leaves entity 0 out); before decision 73 the two came in one frame and the second sound replaced the first in its slot, since it 86 to 89 ms apart (a shot's sound cut and played again as its bolt appears) | entity 0's events left out, as Jedi Academy's | one `EV_FIRE_WEAPON` a shot, one `EV_CHANGE_WEAPON` a switch; the weapons' sweep below, both games, every weapon |
| 145 | Jedi Outcast's saber given by `give` on a level the player had none: attached before its model was chosen, neither hilt nor blade until a second switch (Raven's, OpenJK's) | set up before it is attached | `kejim_post`: drawn at the first switch (screenshots) |
| 146, 150 | the single player's shot heard at the command and seen 62 to 100 ms later (248 to 400 real ms under Jedi Outcast's force speed at its level 3), its missile launched by the server at its clock (`level.time`, 5 to 41 ms after the command: 12 shots), first drawn 115 to 133 units from the muzzle | launched at the command's time when the command ran in the server's last two frames (a vehicle's rider's command, dated 0 on `t2_trip`, is not), its first trace from the launch; drawn from the game's state from its launch | 24 shots (`mp/duel1`, `duel_pit`, with and without the force speed): drawn in the frame of their sound at the muzzle (0 units), then at 2,300 units a second at every step |
| 147 | the multiplayer's missile effects (a blaster's line from 16 units ahead of the bolt to 90 behind it) drawn wherever they reach: since the missiles move at each tick (decision 42) a bolt is first drawn after 10 to 54 ms of flight (50 to 56 at the step's base), its line behind the shot's start, past the camera, in 12 of 20 shots (0 of 20 at the base; `mp/duel1`, a listen server); a bounced bolt's line into the wall | cut at the missile's start, its trajectory's base (`FX_PlayMissileEffectID`, `CGAME_API_VERSION` 16); the single players' effects systems the same (`CFxMissileStart`) | screenshots before and after, a player's display settings (`cg_fov 100`, `cg_fovViewmodel 80`, 16:9): the first person bolt's line from the barrel to the crosshair, no longer from the screen's corner; in the third person no longer through the body |
| 149 | a window opened behind another program took itself for the focused one (`com_unfocused` 0 until a first loss of the focus): a gamepad shook at a scripted session's shots | `com_unfocused` from the window's focus at its opening (`platform::Window::HasFocus`) | a window opened behind: `com_unfocused` 0 before, 1 now |
| 151 | the single players' missile the game stops (an impact) or turns (a bounce) at its frame, some 35 ms ahead of the drawn world: drawn at the wall at once, a jump of 78 to 91 units in one frame (Raven's; the step's base too) | along its flight as drawn up to the place of the change (`CG_MissileFlightBeforeChange`) | 24 shots: no step faster than 2,300 units a second (a jump at each shot before) |
| 141 | Jedi Academy's `glGetError() = 0x501` at each saved game's load: the sky without a cloud layer drawn through the generic stages with no vertex, its empty arrays locked at every frame (the driver's debug output: `<start> cannot be negative, and <count> must be 1 or greater`, then `Array is locked`); Raven's and OpenJK's (the multiplayer's renderer has the guard) | drawn only when it has clouds | no error in `mp/duel1`, `t1_danger` (its clouds drawn) and `duel_pit` |
| 152 (140) | `mp/siege_desert` loaded in the single player crashed (OpenJK's build, the step's base and its end alike; 3 sessions of 6, in a release build only): a body's impact (`DoImpact`, a swoop hitting a wall or a body) ran another body's move, which left the movement code's `pm` on that move's cleared structure, so that the first move's slide read a null entity (`PM_SlideMove`, the stack taken with lldb attached to a game started without it; `client` at offset 272, the address read) | the first move's `pm` put back after the impact, in the two games | 6 such impacts in 5 sessions, 10 sessions of 10 without a crash |

Checked besides: decision 142, the view in a moving rancor's grip (`mp/siege_desert` with the debug build, which did not crash then): the rancor moved 922 units holding the player for 2,292 frames, the view 0.00 units off the drawn rancor on average, 3.01 at most. Decision 143: Ghoul2's engine files, which GUIDELINES section 5 keeps out of clang-tidy, compiled by the fuzzers of the games' calls (`ghoul2_fuzz_calls`, `_sp`, `_jo`) were checked with the library's rules (`src/shared/ghoul2/.clang-tidy`, every finding an error): `SKIP_LINTING` on them there, the three targets built in the preset `windows-clang-tidy`.

### 19.2 Every weapon (decision 148)

Scripted sessions on a listen server (`mp/duel1`) and the two single players (`mp/duel1`, `duel_pit`), the step's end against its base: every weapon's primary and alternate fire, in the first and the third person views, `god`, `g_knockback 0` and the player placed again before each weapon (the explosives pushed it into a wall and killed it at a first pass), a screenshot 40 ms after each shot, the shots' events, each missile's first drawn frame (its age, its flight, its start against the eye and the drawn barrel), the disruptor's beam. Found: the trail of decision 147 (the multiplayer: the pistols, the blaster, the bowcaster, the concussion rifle, the rocket's alternate; the single players' slow missiles at the base already), the double events of decision 144 (Jedi Outcast's every weapon at the base); the multiplayer's events one a shot at the base as now; the multiplayer's shots from the point near the eyes towards the point aimed at (step 20's choice, CHANGES section 26), the disruptor's beam from the first person barrel; the single players' shots from the drawn barrel (decision 83). Nothing else on the screenshots. The multiplayer's blaster seemingly fired from the body, first after a weapon switch then not, was the trail's age at the first drawn frame (10 to 54 ms of flight), the switch nothing to it (the report of the session by hand).

### 19.3 The checks

- `ctest` 23 of 23; clang-format on every changed file; clang-tidy at zero on the platform layer's library and Ghoul2's.
- The scenarios (decision 139): `golden: SAME` with clang (25 s) and MSVC's release build of the Windows virtual machine (28 s) on this machine, with GCC 15's `linux-gcc-server` on the VPS (2 min 9 s).

The server's tick, the step's whole (decision 138): the step's base (the worktree `ModernJK_pre33` at `f120648ad`, step 24's end) against the step's end, each build with its own game module (the step changes the games: the saber's hits at each tick, the movers and the missiles at each tick), 16 saber bots, fast mode, 3 minutes, seed 5. On Windows with clang, one server at a time on logical core 20, the virtual machines off, the lowest of three rounds (the three rounds 2 minutes in all); on the VPS with GCC 15 (`linux-gcc-server`, built on the Linux virtual machine), one server at a time, the lower of two rounds:

| map | Windows, base | Windows, end | change | VPS, base | VPS, end | change |
|---|---|---|---|---|---|---|
| `mp/ffa3` | 102.2 µs | 118.1 µs | +15.6 % | 170.4 µs | 199.8 µs | +17.3 % |
| `mp/ctf5` | 107.4 µs | 124.9 µs | +16.3 % | 185.9 µs | 220.7 µs | +18.7 % |
| `mp/ffa2` | 103.1 µs | 112.7 µs | +9.3 % | 172.1 µs | 192.4 µs | +11.8 % |

Each build's game the same at each round and on the two systems (the hashes of the game's statistics: the base's `aeb479aa`, `6627bb8d`, `ea38c306`, the end's `f5e81fbd`, `00216bee`, `fe2aad72`); the base's ticks those of step 24's end (Windows 101.9, 108.4, 103.8 µs; the VPS 172.0, 183.6, 173.9 µs); the rounds 0.6 to 0.9 µs apart on Windows, up to 13.2 µs on the VPS (the time its host steals). The increase is the parts' own: part 4's saber hits at each tick and poses (+15.3, +13.0 and +6.6 % against its base), part 3's movers and missiles at each tick (+1.9 to +3.0 %), the other parts within the noise.
