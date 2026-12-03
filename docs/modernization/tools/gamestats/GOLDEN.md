# The scenarios' goldens

The reference counts of the scripted bot scenarios (plan steps 14 and 20; [../../progress/step-20-scenarios.md](../../progress/step-20-scenarios.md)), in one place: what the two files hold, how to run and compare them, and every difference between them with its reason. Any difference not listed here is a bug until it is explained.

State: 20 November 2026, plan step 20 part 10b; the golden of the day since then changed by plan step 24 (sections 3.5 to 3.10, last on 3 December 2026). 302 scenarios, 15 lines each, 4,530 lines per file.

## 1. The two files

| file | what it holds | recorded with |
|---|---|---|
| `scenarios_golden_step14.txt` | the counts of the old commit: plan step 14 part 4b (13 November 2026), with the scenarios written since ported to it | the branch `scenarios-golden`, worktree `E:\Git\jka\ModernJK_golden` (C code); its port of the scenarios is also kept as `scenarios_golden.patch` |
| `scenarios_golden.txt` | the counts of the build of the day, once every difference with the first file is explained | the main branch |

`scenarios.sh` compares a run with `scenarios_golden.txt` by default (`golden: SAME` or `DIFF`); `GOLDEN=scenarios_golden_step14.txt` compares with the other. Both files have LF line endings; a run's output on Windows has CRLF (`diff --strip-trailing-cr`, or `tr -d '\r'` before writing a golden).

## 2. The format

One line per statistics line of a scenario: `<scenario name>: <line>`. The name comes from the scenario's command in the run's `measure.cfg` (`gamestats_scn.py`): outside free for all the game type first, then the type and the arguments after the repetitions, the options' `=` removed (`saber 96 fast idle` is `saber_fast_idle`; `flag 48 capture 128 pickup=64` in CTF is `ctf_flag_capture_128_pickup64`). The scenarios come in the order of the servers in `cases()` of `scenarios.sh`, and in each server in the order of its scenarios.

Each scenario has 15 lines, in this order:

1. the saber line (swings, wounds, damage, blocks, parries, locks, idle touches, missiles blocked, force damage, deaths);
2. `force statistics` (the six powers of step 14);
3. `force statistics of the other powers`;
4. `event statistics` (the events by type, without `EV_BODYFADE`, `EV_ITEM_RESPAWN`, `EV_GLOBAL_SOUND`, `EV_PLAYDOORSOUND` and `EV_DEATH1` to `3`, which the free play leaves or a static counter cycles: `IGNORE` in `gamestats_scn.py`);
5. `damage statistics` (the health taken and the deaths by cause);
6. `shot statistics`;
7. `style statistics`;
8. `saber special move statistics`;
9. `scenario statistics` (by role: health and force gained and lost, instants off the ground, knocked down, mind tricked, in a saber lock, distance moved, end place);
10. `score statistics` (by role: score and captures; the red and blue team scores);
11. `team statistics` (by role, the spectator's included: team changes, instants as a free spectator and distance moved then, instants following each role, distance from the player followed);
12. `item statistics` (the items picked up by item; the health taken from what is not a client by cause, as a shield, a sentry, an E-Web, a corpse or a mine; by role: armour and ammunition gained and lost, instants cloaked, flying a jetpack, zoomed in);
13. `vehicle statistics` (the health taken from the NPCs and vehicles by cause, which the damage line counts too; the vehicle's health and shield lost and its destructions; by role: boardings, exits, instants aboard, distance moved aboard);
14. `npc statistics` (by role: instants held by a monster, as the NPC's enemy, in a pain animation; in an NPC scenario the NPC is the defender);
15. `hit location statistics` (by role: the hits by location that the location-based damage finds, `G_LocationBasedDamageModifier`, the locations' names with their spaces as underscores; the hits it does not see, as the emplaced gun's bolts or a splash, are not counted).

The duration and frame count of the saber line's header are removed (they depend on the rate).

The lines added over the parts, each time with every scenario of before checked unchanged without the new line:

| since | lines per scenario | the change |
|---|---|---|
| plan step 14 (`scenarios40_golden.txt`) | 7 | lines 1, 2 and 4 to 7, and a seventh from a second `gamestats` after the scenario (zeros, or what happened after it) |
| part 1 (19 November 2026) | 8 | the seventh line of step 14 gone; lines 3 and 9 added |
| part 3 (19 November 2026) | 9 | line 8 added; line 9 gained the instants in a saber lock |
| part 4a (20 November 2026) | 10 | line 10 added; the scenarios outside free for all named after their game type |
| part 5 (20 November 2026) | 11 | line 11 added |
| part 6 (20 November 2026) | 12 | line 12 added |
| part 7 (20 November 2026) | 13 | line 13 added |
| part 8 (20 November 2026) | 14 | line 14 added |
| part 10a (20 November 2026) | 15 | line 15 added |

## 3. The differences between the two files

589 lines in 287 scenarios, from these changes: the weapons' charge (section 3.1), the names of the last events (section 3.2), since part 10b the shots towards the point the eyes aim at (section 3.3), which also changes 27 lines of 18 scenarios of the first two, since plan step 24 part 2 the collision's tie rule (section 3.5), since part 3 the collision in double (section 3.6), which changes 4 lines that already differed for the first three, since part 6 the collision's defects (section 3.7), 337 lines in 280 scenarios of the golden of before (278 lines in 85 scenarios differed until then), and the patches as the renderer draws them (section 3.8), 87 lines in 55 scenarios of the golden of before (73 of them already differed, 5 of those now the same as at the old commit), and the entities' clipping made one rule for the client and the server (section 3.9), 80 lines in 21 scenarios of the golden of before (35 of them already differed, 2 of those now the same as at the old commit).

### 3.1 The weapons' charge

61 lines in 20 scenarios at part 10a come from the first fix: the weapons' charge and the rocket's lock counted to the time of the command that releases the button, no longer to the last 20 Hz instant, up to 50 ms earlier (19 November 2026; [../../progress/step-20-scenarios.md](../../progress/step-20-scenarios.md) sections 9 and 12, [../../CHANGES.md](../../CHANGES.md) section 24). For a bot the gap is 50 ms in every case below, each held a multiple of 50 ms: the build of the day counts the charge 50 ms longer than the old commit.

| scenario | lines | why |
|---|---|---|
| `weapon_4_1` | 5 | the bryar's alternate held 1 s: a unit more (88 to 110 damage a shot), every shot kills (the saber line, events, damage, scenario and score lines) |
| `weapon_4_1_256_hold400`, `hold600`, `hold800` | 2 each | the bryar's alternate: a unit more (19 to 44, 44 to 66, 66 to 88 a shot) |
| `weapon_16_1_256_hold1000` | 5 | the old bryar's alternate held 1 s: as `weapon_4_1` |
| `weapon_16_1_256_hold400`, `hold600`, `hold800` | 2 each | the old bryar's alternate: as the bryar's |
| `weapon_7_0` | 4 | the bowcaster held 1 s: 5 bolts instead of 3, the outer ones miss (since part 10a, their hits by location too) |
| `weapon_7_0_256_hold600` | 4 | the bowcaster held 600 ms: 3 bolts instead of 1 (and their hits by location) |
| `weapon_6_1` | 1 | the disruptor's sniper shot held 1 s: 2 damage more, 3 with the head's factor |
| `weapon_6_1_256_hold100`, `hold500` | 2 each | the sniper shot: as `weapon_6_1` |
| `weapon_9_1_256_hold1400_rep3000`, `hold2100_rep4000` | 3 each | the DEMP2's alternate: a unit more (the blast's hits on the back 576 instead of 384, 528 instead of 576) |
| `weapon_12_0_256_hold450` | 2 | the thermal detonator held 450 ms: 0.50 of full speed instead of 0.44, it hits without bouncing first |
| `weapon_12_1_256_hold450` | 4 | its alternate: it hits directly instead of by its splash (on the left leg instead of the left foot) |
| `weapon_11_1_256_hold750_rep3000` | 6 | the rocket's lock held 750 ms: 10 units (the homing threshold) instead of 9; every rocket homes and kills (85 a hit and no kill at the old commit), on the waist instead of the right arm |
| `siege_weapon_6_1_256_hold1700_rep3600` | 1 | the siege's sniper shot held 1.7 s: the charge 68 instead of 66 (179 a shot instead of 176; in free for all the cap of 60 hides it) |
| `siege_weapon_11_1_256_hold1500_rep3000` | 7 | the siege's rocket lock held 1.5 s: 10 units of 150 ms instead of 9, it homes and kills (as `weapon_11_1_256_hold750_rep3000`), on the waist instead of the left arm; its splash then hurts the corpse (the item line) |

The other charges held give the same counts in both: at their minimum or maximum, or on the same side of a threshold either way.

Since part 10b these scenarios' lines also differ by the shots' fix where it changes them (section 3.3): the scenario line of the bryars' charged shots and of the locked rocket held 750 ms (the push follows the shot's direction), the hits of the bowcaster's bolts (on the head) and of the DEMP2's charged blasts (traced from the eyes), and the corpse the siege's locked rocket then hurts.

### 3.2 The names of the last events

The second fix, the names of the last events (17 November 2026, plan step 18 part 4; [../../CHANGES.md](../../CHANGES.md) section 24, the multiplayer logs): the old commit's list of event names (`eventnames`, `bg_misc.c`) stops before the last events, from `EV_ANGER1` to `EV_SIEGESPEC` ("fixme, added a bunch that aren't here!"), so its `event statistics` line prints `(null)` where the build of the day prints these names, with the same counts: 14 lines in 14 scenarios.

| scenario | lines | why |
|---|---|---|
| `siege_vehicle_atst_vehicle_ride_512_rep5000` | 1 | the defender killed by the AT-ST early in each repetition waits for the next wave as a siege spectator (`EV_SIEGESPEC` 48), the only scenario where the event happens |
| the 13 NPC scenarios (part 8: `npc_rancor_180_rep16000`, `weapon_11_0_256_npcrancor_rep3000`, `saber_strong_idle_112_npcrancor_rep3000`, `npc_wampa_128_rep8000`, `saber_strong_idle_64_npcwampa_rep6000`, `force_lightning_3_128_npcwampa_rep6000`, `npc_stormtrooper_128_rep6000`, `weapon_4_0_256_npcstormtrooper_rep6000`, `force_grip_3_128_npcstormtrooper_rep4000`, `force_push_3_128_npcstormtrooper_rep4000`, `npc_reborn_64_rep10000`, `saber_medium_idle_64_npcreborn_rep6000`, `force_push_3_128_npcreborn_rep4000`) | 1 each | the NPCs' voice events (`EV_ANGER1` to `3` at their first sight of the bot, the reborn's `EV_COMBAT1` to `3`, `EV_TAUNT1` to `3` and `EV_GLOAT1`) |

### 3.3 The shots towards the point aimed at (part 10b)

The fix of plan step 20 part 10 ([../../CHANGES.md](../../CHANGES.md) section 26), not ported to the old commit: the projectiles leave the weapon's fixed muzzle point turned towards the point the eyes aim at, the beams are traced from the eyes, the emplaced gun's barrels fire towards its crosshair's point, the NPCs and the bots that shoot aim at the chest of the model they see. 202 lines in 54 scenarios, 50 of which differed in no line before, and 27 lines of 18 scenarios of sections 3.1 and 3.2 changed further. The scenarios' own views changed with it, and were ported (section 3.4). By what the fix does:

| scenarios | lines | why |
|---|---|---|
| `weapon_4_0`, `weapon_4_1`, `weapon_4_1_256_hold100` to `hold1400_rep3000`, `weapon_16_1_256_hold100` to `hold1400_rep3000`, `weapon_11_1`, `weapon_11_1_256_hold750_rep3000`, `hold900_rep3000`, `hold1400_rep3000`, `siege_weapon_11_1_256_hold1500_rep3000`, `weapon_4_0_256_aimeyes`, `weapon_4_0_256_aimmuzzle`, `weapon_11_0_256_aimmuzzle` | 1 each (the scenario line; the siege's rocket also the item line) | the same hits; the defender is thrown elsewhere, since the push follows the shot's direction, now towards the point aimed at (the bryars' charged shots and the locked rockets: the lines of section 3.1 besides; the siege's rocket held 1.5 s: its splash on the corpse in other numbers) |
| `weapon_5_0`, `weapon_5_1`, `weapon_7_0`, `weapon_7_0_256_hold100` to `hold1400_rep3000`, `weapon_7_1`, `weapon_8_0`, `weapon_10_0`, `weapon_15_0`, `weapon_16_0`, `weapon_9_0_256_aimeyes`, `siege_weapon_8_1` | 3 or 4 each | aimed level at the defender 256 units away (or at its head from the eyes), the shots converge on the point the eyes see, the defender's head: the blaster 96 hits on the head (48 on the right arm and 48 on the head before), the bowcaster's bolts all on the head (its alternate too: 94 on the head, the same 46 deaths), the concussion rifle's missile on the head instead of the right arm (4,944 damage instead of 3,024; its splash, 200 units, then reaches the attacker for 6 a shot, as when it hit the head in part 10a's `aim=muzzle` case), both of the DEMP2's bolts on the head; in siege the repeater's alternate on the chest instead of the left arm |
| `weapon_8_1`, `weapon_9_0`, `weapon_9_0_256_aimmuzzle`, `weapon_11_0`, `weapon_11_0_256_aimeyes`, `weapon_11_0_spectator`, `spectatorfollow1`, `spectatorfollow2`, `weapon_15_0_256_aimeyes` | 4 to 7 each | two shots a repetition: the first now hits, and the second, aimed at the same point, passes beside the defender it threw back or killed. The rocket: the first kills (130 on the head) where two arm hits (85 and 85) killed, the same 48 deaths, the second misses; the repeater's alternate, a bolt that falls, turned towards the head falls onto the body (60, the back), no death (48 before: an arm, then the head), the second misses |
| `weapon_11_1_256_hold300`, `hold700_rep3000`, `siege_weapon_11_1_256_hold900_rep3000`, `hold1400_rep3000` | 5 to 7 each | the rocket's alternate unlocked (in siege held under 1.5 s): it hits the head and kills (85 on an arm and no death before) |
| `weapon_9_1`, `weapon_9_1_256_hold300` to `hold2800_rep4500` | 2 or 3 each | the DEMP2's charged blast traced from the eyes, not from the muzzle point: it bursts elsewhere, its splash on the back and the head in other numbers |
| `weapon_10_1` | 6 | the flechette's alternate fire thrown towards the point aimed at: its mines bounce elsewhere (2 deaths before, 1 now) |
| `weapon_17_0`, `weapon_17_1`, `weapon_17_0_aimeyes_atchest` | 3 to 5 each | the emplaced gun's two barrels fire towards the point its crosshair shows: 192 of 432 bolts hit aimed 2 degrees up (144 before), aimed at the chest 240 (216), killing at every repetition (24 before) |
| `weapon_15_0_256_aimmuzzle`, `weapon_15_1_256_aimmuzzle` | 1 and 4 | the view aimed from the muzzle point of before: the concussion rifle's missile now turns towards the point that view's ray hits (its splash on the attacker in other numbers); its beam, traced from the eyes along that view, misses every time (48 deaths by the fall it knocked the defender into, before) |
| `npc_stormtrooper_128_rep6000`, `force_grip_3_128_npcstormtrooper_rep4000`, `force_push_3_128_npcstormtrooper_rep4000` | 1 to 9 each | the trooper aims at the bot's chest and its bolts reach it: standing with its saber the bot blocks 218 and sends them back into the trooper (719 damage, 2 deaths), none touched it before; gripped or pushed, the trooper's few shots too (the event lines of section 3.2 besides) |
| `weapon_4_0_256_npcstormtrooper_rep6000` | 7 | the trooper's bolts on the bot's chest (207) instead of its left arm (209 at the old commit); the bot's bryar, aimed from the eyes at the trooper's middle (section 3.4), turns towards it and hits its waist, as part 10a's aim from the muzzle point did; at the old commit it hits its left leg |
| `ctf_flag_return_256_pickup64_rep3000`, `cty_flag_return_256_pickup64_rep3000` | 7 each | the defender's rocket aimed at the carrier's head from the eyes (section 3.4): it hits the head and kills (130), the flag returned as at part 10a; at the old commit it passes beside the head and hits the left arm (85), the carrier survives and no flag is returned |
| `siege_vehicle_swoop_mp_destroy_384_rep7000`, `siege_vehicle_atst_vehicle_destroy_640_rep6000` | 1 to 4 each | the rocket aimed from the eyes at the vehicle (section 3.4) turns towards that point: as at part 10a it hits the swoop and its rider's left hand; at the old commit it hits the rider's left leg (70) and the swoop is destroyed by its splash; the AT-ST's rider's splash in other numbers |

The concussion rifle's beam aimed level (`weapon_15_1`) hits as before: traced from the eyes or from the muzzle point, it crosses the defender's body, and its damage takes no location.

### 3.4 The scenarios' views from the eyes (part 10b, ported)

Three views of the scenarios aimed from the muzzle point, along which the shots flew until part 10: the defender's rocket at the flag's carrier, the rocket at a vehicle to destroy, the bot's weapon at an NPC (`G_ScenarioAimMuzzle`). Since the fix they aim from the eyes, as a player does (`G_ScenarioLookAt`), and the carrier is aimed at its head (aimed at the middle of its body from the eyes, the rocket hit an arm held before it and the carrier survived, found with the first version of the fix). Ported to the old commit, where they change 28 lines of 5 scenarios of `scenarios_golden_step14.txt`: the carrier hit on the left arm (85) and not killed, so no flag returned (the defender's 1,488 points gone); the swoop's rider hit on the left leg by the rocket and the swoop destroyed by its splash; the AT-ST's rider's splash and the bryar against the trooper (its left leg), in other numbers. The option `aim=muzzle` keeps the muzzle point's view: it shows where a shot aimed that way now goes.


### 3.5 The collision's tie rule (plan step 24 part 2)

One line, `saber_staff_cartwheel`'s scenario statistics: the attacker's distance moved over the 48 repetitions, 12,095 units at the old commit, 12,092 since the world's traces go through the hierarchy with the tie rule (30 November 2026; [../../progress/step-24-collision.md](../../progress/step-24-collision.md) sections 2.2 and 8.3). At each repetition the cartwheeling attacker's box touches, at fraction 0, two brushes at once: a vertical wall (the plane (0, -1, 0) at 800, then (0, 1, 0) at -992) and a slanted face of another brush leaning over it ((0, -0.894, -0.447) at 600.16, then (0, 0.894, -0.447) at -1002.65). The BSP walk kept the slanted face, the brush its leaf listed first; the rule keeps the wall, whose face holds the box's centre there. The movement slides along the plane the trace reports, so the attacker slides along the wall instead of the slanted face, 0.06 units less a repetition.

Found by recording the scenario's server (`saber_staff_moves`) with the old engine (the prototype's recorder, plan step 24 part 0) and replaying it with `collision_replay <map> <recording> --differences`: 1,385,349 calls, 2,193 differences, all explained; during the cartwheel's repetitions only three traces differ at each repetition (the two walls above, and a hit on the wall at -992 whose surface flags come from a brush with `SURF_NOIMPACT | SURF_NOMARKS` covering it, which changes no movement) and one trace all in solid, which no longer reports the plane of a farther hit.

### 3.6 The collision in double (plan step 24 part 3)

Four lines, the same before and after decision 41 (1 December 2026; [../../progress/step-24-collision.md](../../progress/step-24-collision.md) sections 2.3 and 9.4), each a scenario statistics line:

| scenario | part 2 | part 3 | why |
|---|---|---|---|
| `weapon_5_1` | defender: off the ground 370, distance 5,416, end place 4,604 139 -1,952 | 373, 5,421, 4,609 140 -1,952 | the defender, thrown onto the curved slopes near the bots' spawn of `mp/ffa3`, slides on a patch whose planes the generation in double places as the generation in `__float128` does, up to 8 × 10^-4 units from where the floats placed them: (0.2847 0.1356 0.9490) -207.136, (0.2786 0.2453 0.9286) -306.411, (0.2425 0 0.9701) -42.929 |
| `weapon_8_0` | defender: off the ground 368, distance 5,244, end place 4,429 140 -1,907 | 372, 5,287, 4,468 137 -1,921 | the same patch |
| `weapon_9_0` | defender: distance 6,382, end place 5,520 0 -2,208 | 6,180, 5,328 -48 -2,160 | the same patch: the DEMP2's push ends each repetition about 4 units elsewhere |
| `siege_vehicle_atst_vehicle_destroy_640_rep6000` | attacker: distance 37,200 | 37,199 | the AT-ST's walk on `mp/siege_korriban`, its box traces' fractions in double, 1 unit in 48 repetitions |

Found by recording each scenario's server with the original engine (the prototype's recorder) and replaying it with `collision_replay <map> <recording> --differences`: in the three weapons' scenarios 8,196 to 12,304 traces "another face" on that patch, each judged for the doubles by the oracle of precision; in the AT-ST's, 2,306 "another fraction" of its box traces and 51 patch faces, all for the doubles too.

### 3.7 The collision's defects (plan step 24 part 6)

337 lines in 280 scenarios (2 December 2026; [../../progress/step-24-collision.md](../../progress/step-24-collision.md) sections 2.7 and 12), told apart by building each fix with a switch and running the scenarios with one turned off at a time: 336 lines come from the brush's box test padded by the epsilon (decision 14), one from the patches' test of a box at rest (decision 44); the other fixes of the part change none.

- The epsilon, 336 lines. A player placed above the floor fell to a place where its box stood 0.000015 units above the floor instead of 0.125: its last move ended within the epsilon of the floor brush's box without reaching it, and the brush was not tested (on `mp/ffa3`, `saber_fast_idle`'s defender placed at z = 201, 9 units above the floor as a spawn point places a player, came to rest at 192.000015, the floor's top at 168; now 192.125). Each such landing is 0.125 units shorter: the distance moved 6 units lower over 48 repetitions for 457 roles and 12 over 96 for 21 (284 lines of scenario statistics), other amounts for 64 roles that land more or less often (-11 to +1), and the end place of 34 roles changed; the players standing 0.125 higher, as they stand everywhere else, move the sabers', the shots' and the vehicles' paths by that much (52 lines: hit locations, damage, events, the saber lines, vehicles, teams, force, shots, items).
- The patch at rest, 1 line: `weapon_10_0`'s events, `EV_MISSILE_MISS` 3 to 5. Two flechette shards at rest on `mp/ffa3`'s curved slopes, at (-804.6 -735.1 83.95) and (-803.0 -735.5 82.48), their box of ±1 across a facet the sweep had let them settle into (a sweep that starts across a facet does not stop on it): the missile's test at rest (`G_RunMissile`, a trace from its place to the same place) now finds them in the patch, and they explode instead of lying there until they expire, as in the single player and Quake 3.

### 3.8 The patches as the renderer draws them (plan step 24 part 6, decision 73)

87 lines in 55 scenarios (2 December 2026; [../../progress/step-24-collision.md](../../progress/step-24-collision.md) sections 2.7 and 12): a patch's collision is now the triangles the multiplayer's renderer draws, where it was Quake 3's facets, whose chords lie up to 16 units from the curve. No other change since section 3.7 gives another result to a scenario (the point starting exactly on a facet's plane changes no line).

Found by recording the 34 servers that hold these scenarios with a temporary recorder in the engine part (every collision call with its result, in the prototype's format, and the number of calls at each server frame written in the log beside `scenario_trace`'s lines; removed afterwards), then replaying each recording with `collision_replay <map> <recording> --differences`, whose lines `part 6` give each call where the library differs from part 5, its fixes and the patches whose own result differs. A recorded server gives the new lines (the 1,530 lines of its 102 scenarios), and its game is the golden's until the first call a patch changes; every repetition puts the bots back in the same state, so a scenario's first counted repetition shows where each repetition turns. The surfaces, by their draw surface's number, measured with `collision_replay --patch-shot` along a segment (the drawn triangles from the renderer's own code; the facets of the engine's code before the library):

| surface | where | Quake 3's facets | now |
|---|---|---|---|
| `mp/ffa3` patches 206 and 205 (`textures/desert/s_floor1`, each with a patch back to back, 385 and 386) | the curved slope from the floor's edge at x = -944 (z = 160) down to x = -784 (z = 64), beside the defenders' place (-952 -912) | above the drawn surface: 0.17 units at (-943.9 -926.4), where a defender pushed off the floor first lands, 1.42 at (-913.9 -926.4) | the drawn triangles, which a box stands 0.125 above |
| `mp/ffa3` patches 324 to 327 (`textures/mp/h_sandstone`) | the arch above the attackers' place (-1208 -912), its underside from z = 320 to 384 | below the drawn underside: at (-1208 -912), z = 380.3 under 383.3 | the drawn underside |
| `mp/ffa3` patch 381 (`textures/mp/h_sandstone`) | the arch around x = 0 (x from -32 to 128, y from -928 to -840), in the line of the attackers' shots | below the drawn underside: 6.3 units at (46.4 -912), 3.9 at (11.7 -918.3) | the drawn underside |
| `mp/duel1` patches 42 to 45 (`textures/bespin/u_wall10` and the layers above it) | the room's curved wall (x from 1024 to 1472, y from 704 to 1152) | in front of the drawn wall: a box moving along y at (1248 1082 190) stopped at y = 1083.05 | 1091.67, 8.6 units farther |

By scenario; the numbers per repetition are the golden's divided by its 48 repetitions, the first call is the first that differs in the first counted repetition unless said otherwise:

| scenarios | lines | what changes | the first call |
|---|---|---|---|
| `weapon_5_0`, `weapon_5_1`, `weapon_6_0`, `weapon_7_0`, `weapon_7_1`, `weapon_8_0`, `weapon_8_1`, `weapon_9_0`, `weapon_13_1`, `weapon_6_0_256_aimeyes`, `weapon_9_0_256_aimeyes`, the charged shots `weapon_4_1_256_hold400`, `hold600`, `weapon_16_1_256_hold400`, `hold600`, `weapon_7_0_256_hold100` to `hold1400_rep3000`, `weapon_11_1_256_hold750_rep3000`, `hold900_rep3000`, `hold1400_rep3000`, `weapon_12_0_256_hold100`, `hold450`, `weapon_12_1_256_hold450`, `force_push_2`, `turret_hoth` | 1 each (the scenario line) | the defender, pushed back by the shots or the push off the floor's edge (or thrown dead, by the rockets and the turret), lands on the slope and moves down it on the drawn triangles, whose slopes vary (their normals 0.866 to 0.964 in z where the facets it met were 0.901 to 0.995): its instants off the ground, distance moved and end place. `weapon_5_0`: off the ground 6 instants, then 8; 77.8 units moved, then 99.1; its end place from its start (62 1 -30), then (82 3 -38); `weapon_7_0_256_hold100`: 15.2 then 21.2 instants, 269.9 then 374.7 units, its end 208.4 then 271.3 along x and 139.6 then 228.5 lower | `weapon_5_0` at 1,000 ms: the defender's ground trace (its box from z = 192.13 down 64 units at (-928.9 -911.4)) stops on the facet (0.410 0.033 0.911) at z = 183.74, now on the triangle (0.405 0.049 0.913) at 183.57; the others the same patch, from 300 ms (`turret_hoth`) to 2,500 ms (`weapon_11_1_256_hold1400_rep3000`); `weapon_12_0_256_hold100` from the 3rd repetition on. Before it, in `weapon_5_1` a missed bolt passing under the arch of patch 381 at 1,000 ms, in `force_push_2` the line to patch 177 at 500 ms (the reborn's row below), neither changing a line |
| `weapon_9_1_256_hold1400_rep3000`, `hold2100_rep4000`, `hold2800_rep4500` | 3 each (damage, scenario, hit locations) | the DEMP2's charged blast throws the defender onto the slope, which stands elsewhere when the next blast's splash comes: 49 damage, then 45 (hold 1.4 s); 62, then 74 (2.1 and 2.8 s); its hits on the back the same way | at 2,350, 3,000 and 3,700 ms, patch 206 as above |
| `weapon_9_0_256_aimmuzzle` | 4 (events, damage, scenario, hit locations) | the first DEMP2 bolt throws the defender onto the slope, where it is still in the second bolt's path when it comes (x = -866 at 1,150 ms), which now hits its head too: `EV_MISSILE_HIT` 1, then 2, 47 misses over the 48 repetitions, then none, 15 damage, then 30; it ends 126 units along x and 51 lower, then 288 and 210 | patch 206 at 750 ms; the first 49 calls that differ, at 500 ms, only the sign of a plane's 0 on patch 379 |
| `weapon_10_0` | 4 (events, damage, scenario, hit locations) | the flechette's shards push the defender onto the slope at 1,300 ms; the later shards meet it elsewhere: 177 hits and 5 misses over the 48 repetitions, then 176 and 4; 2,333 damage, then 2,315; on the back 5, then 6, on the head 111, then 109 | patch 206 at 1,300 ms |
| `weapon_10_1` | 1 (scenario) | the flechette's mines throw the defender against the curved doorway of patches 420, 376 and 377 (`textures/desert/stucco_grime_top_bottom` and `door_heel`, at (-920 -1064)) and onto the slope; calls differ in 21 of the 48 repetitions | the 2nd repetition at 1,550 ms: its box moving from (-910.8 -1072.2 114.7) stopped by their facets at fraction 0.057, which the drawn doorway lets pass |
| `weapon_11_1` | 1 (scenario) | the rocket's alternate, fired at the end of each repetition, hits the defender at the next one's first instant, which flies down the slope from (-952 -912 201) to (-649 -880 43) in 950 ms: 554.1 units moved, then 519.4; its end 478.4, then 437.6 along x | from the 2nd repetition, at 100 ms: patch 206 |
| `weapon_2_2_40_rep6000` | 2 (damage, scenario) | the melee's throw sends the defender onto the slope: the fall's damage 37.5, then 38.5; knocked down 16 instants, then 15 | patch 206 at 4,600 ms |
| `weapon_17_0`, `weapon_17_1`, `weapon_17_0_aimeyes_atchest` | 2, 2 and 1 | the emplaced gun's line to its crosshair's point (towards which its barrels fire, section 3.3), from (-1156 -912 206.1) aimed 2 degrees up, passed under the arch of patch 381 where Quake 3's facet stopped it at (46.4 -912 248.1), 6.3 units under the drawn underside; it now reaches the wall at x = 1,055.9, so the bolts that miss fly elsewhere: 235 misses over the 48 repetitions instead of 238, the hits the same (192). The defender as in the first row (the scenario line, all three) | at 850 ms that line (1,100 ms aimed at the chest, the slope) |
| `holdable_seeker_256_rep4000`, `holdable_sentry_256_rep4000` | 3 each (damage, scenario, hit locations) | the seeker's and the sentry's bolts push the defender onto the slope: the seeker's damage 2,470 over the 48 repetitions, then 2,475 (on the left leg 5, then 4, the waist 116, then 117); the sentry's 3,648, then 3,792 (on the back 336, then 288, on the head 48 more) | patch 206 at 3,800 and 3,450 ms of the 4 s repetitions |
| `force_push_3_128_npcreborn_rep4000`, `saber_medium_idle_64_npcreborn_rep6000` | 6 and 1 | the reborn pushed onto the slope (the first), or standing at the floor's edge with its feet on it, then moving through the curved passage of patches 340, 419 and 421 (x from -1088 to -896, y from -1248 to -1024; the second): the first's saber wounds 11, then 10 (138 damage, then 121) over the 48 repetitions; the second's scenario line (253.2 units moved, then 253.8) | the first: patch 177 at 500 ms, a line from the attacker (-1208 -912 192.1) to (-344 -528 456.1) that now meets it, then patches 205 and 206; the second at 2,050 ms: the reborn's foot trace for its stand on slopes (`PM_AdjustStandAnimForSlope`, a box of ±3 by 0 to 1) at (-923.6 -906.9) on patch 206, z = 151.37, now 152.34 |
| `force_levitation_1`, `2`, `3` | 1, 2 and 2 (force at levels 2 and 3, scenario) | the attacker's jump touches the arch above it: 273.9 units moved, then 281.0 (level 1); levitation held 950 ms, then 1,000, off the ground 24 instants, then 25 (level 2); held 900 ms, then 850, 23 instants, then 21, 295.6 units, then 414.5, its end 65 back along y, then 81 forward (level 3) | at 850 to 950 ms its saber's traces at (-1197 -970 350) and its box, which at level 1 Quake 3's facet stopped at y = -958.5 (z = 316.6) where the drawn underside lets it go to -964.0 |
| `holdable_jetpack` | 1 (scenario) | the attacker flying the jetpack under the same arch goes 1 unit higher: 193.2 units moved, then 200.6; its end 30, then 40 along y and 127, then 130 up | at 1,050 ms its box rising at (-1208 -912) from z = 335.3, which Quake 3's facet stopped at 336.98, now 337.98 |
| `saber_staff_cartwheel`, `saber_staff_backflip` | 1 each (scenario) | the staff's blade meets the arch: in the cartwheel the drawn underside before the wall at y = -992, the attacker's distance moved 12,090 units over the 48 repetitions, then 12,088; in the backflip no longer the facet below it: off the ground 23 instants, then 24, 301.5 units, then 308.0 | at 950 ms the blade's box of ±2 at (-1205.8 -989.2 320.1) meets patch 327 at fraction 0.057, where the wall stopped it at 0.091; at 850 ms the blade at (-1212.3 -909.6 370.4), stopped by the facet at 0.995, passes |
| `npc_rancor_180_rep16000` | 7 (saber line, events, damage, scenario, score, NPC, hit locations) | the rancor, rising under the arch, then under those of patches 340 and 421, moves otherwise, and its AI with it: 12 deaths of the bot instead of 9 (10 by falling instead of 7), held by it 851 instants instead of 1,050 | at 100 ms its box (120 by 120 by 160) rising at (-1028 -912), which Quake 3's facets of patches 324 to 327 stopped at z = 223.7, now 228.4 |
| `saber_dual_throw_128` | 1 (events) | the thrown saber lands on the slope's patch 205 in 16 of the 48 repetitions, 9 units lower, where the drawn surface is, and bounces once fewer in each of them (a second contact at 1,600 ms that Quake 3's facet gave and the drawn surface does not): `EV_GRENADE_BOUNCE` 32, then 16 | from the 3rd repetition at 1,550 ms: its box (±3 by ±1.5) at (-845.2 -868.3 123.8) stopped at (-838.6 -867.1 117.9) by Quake 3's facet, now at (-828.4 -865.3 108.9) |
| `duel_force_levitation_1`, `2`, `3` | 1 each (scenario) | on `mp/duel1` the attacker's jump along the room's curved wall: 348.5 units moved, then 347.8, its end 24, then 19 back along x and 170, then 172 along y (level 1; levels 2 and 3 alike) | at 1,550 ms its saber's traces at (1245.9 1106) meet the drawn wall 5.4 units farther than Quake 3's facet; at 1,650 ms its box, in the table above |
| `force_lightning_1_128_itemitem_force_enlighten_dark_pickup64` | 1 (events) | no call of the scenario differs: 52 calls of the server's free play before its scenarios do (the first on patch 239, by the spawn point at (1064 1808 240)), so the bots' free play goes otherwise. In the new game bot 0 picks up the det pack and lays it (the free play's shot line `w14 1 0`), and it explodes during this first scenario (the level's time 58.6 s) at (1462.4 1841.6 -93.9): one `EV_PLAY_EFFECT` (`EFFECT_EXPLOSION_DETPACK`), where the golden has none | the free play |

The other scenarios of these servers whose calls differ change no line: 21 of them (the defender's body thrown over the slope, mostly in the air, by the rockets held under 750 ms and the bryars charged 800 ms or more; the push at level 3; the disruptor's and the concussion rifle's shots from the muzzle point, whose differences are the line to patch 177 or a plane's 0 of the other sign), and the free play of every server, 28 to 163 calls, which the scenarios' resets leave behind except for the det pack above.

### 3.9 The entities' clipping, one rule for the client and the server (plan step 24 part 6, decisions 77 to 80)

80 lines in 21 scenarios (2 December 2026; [../../progress/step-24-collision.md](../../progress/step-24-collision.md) sections 2.7 and 12), told apart by building each server fix with a switch of its own and running the scenarios with one turned off at a time (switches removed since; with the three off: golden: SAME): 73 come from decision 80, which entity a trace against several entities names, 7 from decision 79, a box entity's contents its own; decision 78, s.solid carrying a depth of 0 under the origin, changes none (no server code reads s.solid's box).

**Decision 80.** The server tested the entities in the order of its sectors' lists, the last linked first, and named the entity of the last start in solid, else the first entity hit at the nearest fraction: the same situation named one entity or another as the players happened to be linked during the frame. It now names the entity the box starts deepest in (a contact at the start being the nearest), else the nearest hit, of those hit at the same fraction the one whose face holds the box's centre there, and the lowest number only when the geometry cannot part them (two boxes alike: a dead player and its body's copy, two halves of a door). The first call each server's games part at, found by a temporary journal of every entity trace done again with the fix turned off: a trace of one player, with the mask the saber's traces use (`MASK_PLAYERSOLID`, `CONTENTS_CORPSE` and `CONTENTS_LIGHTSABER`), that starts both in the other player's box and in the box of that player's saber (an `ET_GENERAL` entity of `CONTENTS_LIGHTSABER` around the blade): the body was named before (its list order), the saber now (the trace starts deeper in its box). For example `saber_dual_idle`, at 6,450 ms: player 1's trace starts in player 0's body and in its saber, entity 47, and hits the body at 0.904 of its move; then `npc_reborn_64_rep10000`, at 38,800 ms: the player all in solid in the reborn (entity 50) and its saber (entity 52). The saber's code reads the named entity (a saber gives a block, a body a wound), so the scenarios of the sabers change; per 100 swings:

| scenario | before | now |
|---|---|---|
| `saber_dual_idle` (two sabers against a defender standing still, its saber held: the game blocks for it) | 0 wounds, 75 blocks, damage 12 | 25 wounds, 37.5 blocks, damage 2,112 |
| `duel_saber_dual_idle` | 25 wounds, 62.5 blocks | 37.5 wounds, 37.5 blocks |
| `powerduel_saber_dual_idle` | 50 wounds, 62.5 blocks | 62.5 wounds, 37.5 blocks |
| `duel_saber_fast_idle`, `powerduel_saber_fast_idle` | 87.5 wounds, 12.5 blocks | 100 wounds, 0 blocks |
| `saber_staff_idle` | 25 wounds, 50 blocks | 25 wounds, 37.5 blocks |
| `saber_staff_jump` | 454 wounds (several per swing) | 552 |
| `saber_fast_attack` (both attacking) | 46.7 wounds | 40 |
| `duel_saber_fast_attack` | 53.3 wounds | 46.7 |
| `saber_strong_attack`, `saber_staff_attack`, `duel_saber_staff_attack` | the same wounds and blocks | the damage per swing up to 1.9 more or 0.4 less |
| `npc_reborn_64_rep10000` (48 repetitions) | 105 wounds, 168 blocks | 102 wounds, 176 blocks |
| `saber_medium_idle_64_npcreborn_rep6000`, `force_push_3_128_npcreborn_rep4000` | | the damage taken 12 and 5 less |

and `siege_vehicle_atst_vehicle_ride_512_rep5000` (the defender's distance moved, 6 units more), `saber_fast_lunge` and `saber_staff_attack`'s other lines (events). The old numbers are not a balance the game was tuned on: they followed the order the server linked the players in. 3,602 ties at the same fraction and 57,495 starts in several entities in the scenarios (counted with the journal, which runs each trace three times): the face test parts 82 ties and the depth 44,459 starts; the number decides 1,820 ties and 11,630 starts between boxes alike, and 1,700 ties and 1,406 starts between different boxes whose contact is the same (a player standing on its body's copy, the same face hit or the same depth).

**Decision 79.** A box entity's temporary box had Quake 3's `CONTENTS_BODY` whatever the entity's contents; it now has them: a mask without `CONTENTS_BODY` (`MASK_SOLID`) meets a solid box (the sentry gun, the E-Web, entity 44 of `ctf_flag_return`, a box of `CONTENTS_SOLID`), and the contents of a point in a box that is not a body are its own (the flag's box `CONTENTS_TRIGGER` where it gave `CONTENTS_BODY` at 14,400 ms of `ctf_flag_return`). `holdable_sentry_256_rep4000`: the defender's damage taken 3,792 to 2,304, off the ground 240 to 96, distance 3,036 to 1,189, its end place elsewhere; `holdable_eweb_256_rep4000`: both bots' end places and distances; `ctf_flag_return_256_pickup64_rep3000` and `cty_`: the defender's distance 6,641 to 8,589 and end place. The call that turns the sentry's and the E-Web's games was not identified one by one: the journal's first non-saber differences there are the sabers' start contents (`CONTENTS_LIGHTSABER` where `CONTENTS_BODY` was), which no game code reads; the switch tells the lines apart.

### 3.10 Ghoul2's exact test (plan step 24 part 7, step 2: decisions 7, 57 and 88 to 90)

409 lines in 99 scenarios (3 December 2026; [../../progress/step-24-collision.md](../../progress/step-24-collision.md) sections 2.8 and 13), told apart by building each change with a switch of its own and running the scenarios with one turned off at a time (switches removed since; with the four off: golden: SAME; the code without them the same bytes as the run with them all on): 116 come from decision 7 alone (the exact sweep of a sphere of the trace's radius against the model's triangles, the nearest contact kept whatever their number, in place of the segment's test in floats and the radius' approximate test, records stopping at 16), 11 from decision 57 alone (a Ghoul2 hit's fraction and plane the mesh's contact, in place of the box's), 10 from decision 88 alone (the saber's single player traces test a body with a thickness of 3 and their damage is 1.25 times Raven's), 8 need two of them, and 264 change with any one of them (the saber's lines, which all three move); decision 89, the hit's normal from the mesh towards where the trace came from, changes none (no statistic records an effect's direction).

**Decision 7.** The radius' test (the saber's traces, a radius of 2; the shots with `G2TRFLAG_THICK`, at least 1) took a triangle when its three corners were not all beyond one side of a square tube around the segment (half a width of the radius, its corners up to 1.41 times it away), so that it took triangles near the tube that the blade or the shot does not reach, put the hit on the triangle's infinite plane (sometimes off the triangle, before or behind the start), always called it a front face, and stopped at 16 records in the order of the surfaces before they were sorted by that distance: the record kept could be a farther triangle. The exact sweep takes a triangle only when the sphere touches it, its contact the point of the triangle nearest the sphere's centre, a sphere already touching at the start a contact at 0 (the segment's start inside the reach of the body: a missile that moved into a body during a frame). `weapon_8_1` (the repeater's secondary blob against a defender standing still, 48 repetitions): 48 hits, 47 shots through the defender (`EV_MISSILE_MISS`) and every hit located on the back, the side away from the attacker, before; 96 hits, none through, located on the left hand and the head now (2,880 damage to 5,472, the defender killed 48 times, the attacker's score 48); `npc_stormtrooper_128_rep6000`: the stormtroopers' bolts hit the defender 102 times before (feet 13, left leg 45), 59 now (feet 0, left leg 24), the grazes of the square tube gone; `weapon_10_0` (the flechette): 176 shards hit before, 163 now, the arms 22 and 25 to 12 and 12 (2,315 damage to 2,176); the AT-ST's rockets' splash 2,496 to 2,208 (`siege_vehicle_atst_vehicle_destroy_640_rep6000`).

**Decision 57.** A Ghoul2 hit kept the fraction and plane distance of the entity's box, which the trace meets before the body: the saber's damage (the traced length after the contact, `w_saber.cpp`) counted the move from the box's entry, and the server's traces compared the other entities and the world with the box's fraction (a body behind a wall whose box stood before it was hit). The fraction is now the mesh's contact, the plane through the point hit, and the trace keeps what it had before the entity when the body is not nearer. The saber's damage per contact is lower (alone, 16 % less over the 68 saber scenarios), which decision 88 compensates.

**Decision 88.** With decisions 7 and 57 the saber's 68 scenarios lost 8.8 % of their wounds and 41 % of their damage, and the bots' saber deaths fell from 384 to 78: the square tube had made the blade thicker than its radius of 2, and the box's fraction had counted damage outside the body. The thickness of the body's test and a scale of the damage were measured in games of 16 saber bots (3 maps, 10 seeds, 3 minutes each, 90 server-minutes per value) against part 6's build: a thickness of 3 (the blade's drawn width) keeps the wounds without changing the saber against saber blocks (the trace's box stays 2: at 3 the blocks rose 19 %), and a scale of 1.25 keeps every count per minute within 1 % of part 6's (swings +0.1 %, wounds +0.8 %, damage +0.8 %, blocks -2.5 %, deaths +0.4 %, each within its error of about 3 %). In the scenarios, scripted and with fixed health, the 68 saber scenarios: wounds 6,124 to 6,157, damage 134,740 to 119,805, blocks 2,083 to 2,074, saber deaths 384 to 426 (a death there depends on a threshold of health); per scenario, for example `saber_fast_idle` 1.375 wounds and 11.62 damage per swing to 1.125 and 10.75.

### 3.11 Ghoul2's test on LOD 0 (plan step 24 part 7, step 5: decision 83)

256 lines in 75 scenarios (3 December 2026; [../../progress/step-24-collision.md](../../progress/step-24-collision.md) sections 2.8 and 13), all of them from the level of detail: the server tested the models' LOD 3 (`g_g2TraceLod 3`; 476 triangles for a player's model, median, the models without a LOD 3 their LOD 2), it tests LOD 0, the mesh drawn at a fight's distance (2,788 triangles, median); the build of the day with the level of detail turned back to 3 by a temporary switch gave golden: SAME. 211 lines are the sabers' (the swings, the saber throws, the Reborn), 45 the others' (the shots, the seeker, the stormtroopers' bolts, a push on a Reborn, the flags' runs, a swoop). The 68 saber scenarios: wounds 6,157 to 6,105 (-0.8 %), damage 119,805 to 120,522 (+0.6 %), blocks 2,074 the same; per scenario, for example `siege_saber_medium_idle` 30 hits to 36 (damage 144 to 234), `team_saber_dual_back` its 48 hits on the back left shoulder now on the left arm (damage 5,520 to 5,376). The shots meet the drawn mesh where LOD 3's coarser one missed or hit another part: `weapon_5_1` (the blaster's secondary) 100 hits to 104 (damage 2,489 to 2,539), `weapon_8_0` (the repeater) 137 to 146 (2,440 to 2,575), `npc_stormtrooper_128_rep6000` the stormtroopers' bolts 59 to 64 (437 to 478), `weapon_10_0` (the flechette) 163 to 164, the hits by location moved between neighbouring parts.

### 3.12 Ghoul2's test turned to the legs (plan step 24 part 7, step 4: decisions 5, 84 and 99 to 101)

21 lines in 4 scenarios (3 December 2026; [../../progress/step-24-collision.md](../../progress/step-24-collision.md) sections 2.8 and 13), all of them from the model's angles: the engine's hook and the saber's test turned a player's model to its view's yaw and an NPC's to its entity's angles, they turn both as the game posed the model (its legs' yaw, `renderInfo.modelAngles`); with that turned off by a temporary switch, golden: SAME (the removals of decisions 100 and 101 change nothing). The scenarios' players mostly stand facing each other, their legs at their view's yaw, so that few hits move: `saber_fast_attack` 12 more hits on the attacker's right leg (`EV_SABER_HIT` 96 to 108, the attacker's health lost 936 to 960), `duel_saber_fast_attack` 6 more saber hits (72 to 78, idle touches 0.400 to 0.467 a swing), `saber_medium_idle_64_npcreborn_rep6000` the Reborn turned to its legs: 10 wounds to 8, 53 blocks to 55, the Reborn no longer killed (the attacker's score 1 to 0), `weapon_5_1` one blaster bolt fewer on the defender (104 to 103). The 68 saber scenarios: wounds 6,105 to 6,115, damage 120,522 to 120,528, blocks 2,074 to 2,076.

## 4. Names given twice

Two servers play the same commands with other settings; their scenarios are told apart by their place in the file:

| name | first | second |
|---|---|---|
| `weapon_2_1_40` | server `weapon_2` | server `weapon_2_debugmelee` (`g_debugMelee 1`: the alternate kicks) |
| `team_saber_medium_idle_targetally`, `team_weapon_12_0_256_targetally`, `team_force_lightning_3_128_targetally` | server `team_friendlyfire0` (the friendly fire off) | server `team_friendlyfire1` (`g_friendlyFire 1`, `g_friendlySaber 1`) |
| `team_team_switch` | server `team_switch` | server `team_switch_balance` (`g_teamForceBalance 1`: the change refused) |

## 5. Commands

On Windows (Git Bash), the build of the day, then the old commit:

```
bash /e/Git/jka/ModernJK/docs/modernization/tools/gamestats/scenarios.sh <prefix> /e/Git/jka/ModernJK/build/windows-clang-release/bin/jampgamex86_64.dll
BUILD=E:/Git/jka/ModernJK_golden/build-clang DED_EXE=openjkded.x86_64.exe GOLDEN=scenarios_golden_step14.txt bash /e/Git/jka/ModernJK/docs/modernization/tools/gamestats/scenarios.sh <prefix> /e/Git/jka/ModernJK_golden/build-clang/jampgamex86_64.dll
```

The outputs are `C:/Users/<user>/AppData/Local/Temp/gamestats/scenarios_<prefix>.txt`. Comparing the two runs must show only the lines of section 3:

```
diff --strip-trailing-cr <old commit's output> <build of the day's output>
```

On Linux (the VPS), the build of the day: `DED=<modernjkded> BASE=<fs_basepath> scenarios.sh <prefix> <jampgame .so>`, 18 servers at a time by default, with `gamestats.sh`, `gamestats_cfg.sh`, `gamestats_scn.py` and `scenarios_golden.txt` beside it; the outputs in `~/.cache/gamestats` (`GAMESTATS_DIR` for another folder).

## 6. A part of plan step 20, for the goldens

1. The scenarios written and tried on the build of the day, then ported by exact replacements to `codemp/game/g_scenario.c` of `scenarios-golden` and built there (no warning from it).
2. Both builds run; their outputs compared: only section 3's lines, and the part's new scenarios the same in both, or every new difference explained (and added to section 3).
3. If the format changed, every scenario of before checked against the goldens of before without the new line.
4. Two runs of the build of the day give the same file (`cmp`).
5. The goldens written with LF: the old commit's output to `scenarios_golden_step14.txt`, the build of the day's to `scenarios_golden.txt`; the patch written again from the worktree (`git diff "$(git merge-base HEAD master)" -- . ':(exclude)README.md'`).
6. This document updated (the counts, the format, section 3, section 4).
