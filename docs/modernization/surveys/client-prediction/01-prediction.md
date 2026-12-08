# Client-side prediction, reconciliation and clocks in reference games and engines

Written on 8 December 2026. A background report of plan step 33's survey ([../client-prediction.md](../client-prediction.md)); it continues [../tick-and-lag-compensation.md](../tick-and-lag-compensation.md) (step 14). That page already covers tick rates, lag compensation, the input margin, late and missing commands, and the clock steering rates (CS2's 106 % / 93 % limits, Unity's 0.9 to 1.1 time scale, Rocket League's throttle); they are not repeated here. This page covers what the client predicts, how a misprediction is corrected and smoothed, predicted events, prediction against movers, other players and vehicles, and the client's clocks and input sampling.

How each claim is labelled:

- no label: read in the primary source itself (source code at a fixed commit, official documentation, the developer's slides, blog or patch notes);
- **search excerpt**: the primary page refused the tool (HTTP 403, a page rendered only by JavaScript, or a browser check), so its text was read only through search engine excerpts of that page;
- **not verified**: no primary text could be read; the claim is reported only to say that it could not be checked.

Quotes are short and exact; the tool used to read the pages limits a quote to 125 characters, so long sentences are cut with "...".

Code read: ioquake3 at commit `52088b9eae247d8e321c8dc1fb49a879652854f9` (4 November 2026), Quake3e at `93a40f91bac25ad3076515148d5b4161863fb068` (29 November 2026), Source SDK 2013 at `a8d287ef50ec77075dc67d9c012378e8bb4cb2a6` (8 December 2026), Unity Netcode for Entities package source 7.2.0 (through the needle-mirror copy of the published package), and Counter-Strike 2's protobuf definitions as extracted by SteamDB.

## Summary

- Quake 3 predicts the local player's movement, weapon state and firing events, item pick-ups, jump pads and teleporter entry; it predicts no other entity and no projectile [1][5][6][7]. Source and Half-Life add a general "predictable entity" system: weapons, and entities the client creates during prediction (later matched with the server's), each predicted field compared field by field [12][13][17]. Rocket League predicts every physics object, the ball and the other cars included [29]. Unity and Fusion predict the owner's objects and interpolate the rest; Unity can also predict nearby objects [36a][36i][37a]. CS2 predicts hit effects and kill ragdolls as player options, off at high ping [23].
- Two families of reconciliation: re-predict from the newest authoritative state every frame (Quake 3 [1], Unity [36a], Fusion [37b]), or re-simulate only when a difference is detected (Source with `cl_pred_optimize 2` [13], Unreal's Character Movement Component, which corrects only when the server sends `ClientAdjustPosition` [30], Rocket League [29], Unreal's Chaos resimulation [33]).
- Error detection: Quake 3 compares only the origin, against the previous frame's prediction at the same command time, above 0.1 unit [1]. Source compares the result it stored for the acknowledged command with the server's state, every predicted field included, above 0.5 unit for the origin; above 64 units it treats the error as a teleport [13][14].
- Visual smoothing: Quake 3 and Source both decay the error linearly over 100 ms, applied to the view (eye) origin [3][5][15][16]. Fiedler multiplies an offset by 0.95 to 0.85 per frame [39b]. Fusion corrects a fraction of the error per second times the frame time (search excerpt) and only on the rendered state [37e]. Unity's default moves the predicted position at most 1 unit per reconciliation and snaps above 10 [36e]. VALORANT snaps [38].
- Predicted events: all sources use the same rule: an effect plays only the first time its command or tick is simulated (Bernier [12], Source `IsFirstTimePredicted` [13], Unity `IsFirstTimeFullyPredictingTick` [36g], Fusion `IsForward` (search excerpt) [37h]), and the server does not send the shooter the effects the shooter predicted (Quake 3 `SVF_NOTSINGLECLIENT` [8], Source (search excerpt) [21], probably CS2's user command flags, inferred from their names [26]). Unreal's prediction plugin types each event: not replayed during resimulation, replicated and rolled back, or server only (search excerpt) [34].
- Clocks: Quake 3 steers an integer millisecond offset by 1 or 2 ms per snapshot [9]. Unity, Fusion, VALORANT and Source draw the predicted player between fixed ticks with a fraction [17][36a][36f][37c][38]. CS2 sends, in each command, the fraction of a tick at which each input happened and the tick and fraction the player was looking at [26]. Fusion and Unity accumulate input between ticks so that no press and no mouse movement is lost [36h][37g].
- Not verified: the Overwatch (GDC 2017) and Halo: Reach (GDC 2011) talks; only their abstracts or titles could be read.

## 1. What is predicted, and what is deliberately not

### Quake 3 (ioquake3, Quake3e)

- Movement. `CG_PredictPlayerState` "Generates cg.predictedPlayerState for the current cg.time"; "we simulate all unacknowledged commands each time, not just the new ones" [1]. It starts from `cg.nextSnap`'s player state when usable, otherwise `cg.snap`'s, and sets `cg.physicsTime` to that snapshot's server time [1]. The movement code is shared: `Pmove` "Can be called by either the server or the client" [7].
- Weapon state and firing. `PM_Weapon` lowers the ammunition (`pm->ps->ammo[ pm->ps->weapon ]--;`), sets `weaponTime`, and adds `EV_FIRE_WEAPON`, `EV_NOAMMO` and `EV_CHANGE_WEAPON` through `PM_AddEvent`, which calls `BG_AddPredictableEventToPlayerstate` [7]. On the client, `CG_FireWeapon` ("Caused by an EV_FIRE_WEAPON event") sets the muzzle flash time, plays the flash sound and ejects brass [6]. Footsteps are events added by `PM_Footsteps` [7].
- Item pick-ups (`CG_TouchItem`, controlled by `cg_predictItems`, default 1 [5]): the client adds a predicted `EV_ITEM_PICKUP`, hides the item ("remove it from the frame so it won't be drawn"), and "if it's a weapon, give them some predicted ammo so the autoswitch will work"; "We don't predict touching our own flag" [1].
- Triggers (`CG_TouchTriggerPrediction`, "Predict push triggers and items"): a jump pad is applied with `BG_TouchJumpPad`; a teleporter only sets `cg.hyperspace` [1].
- Not predicted: other entities and players (drawn by `CG_CalcEntityLerpPositions`, interpolated or extrapolated [4]); projectiles (server entities); damage, which the client learns from the player state (`CG_TransitionPlayerState` calls `CG_DamageFeedback` when `damageEvent` changes [2]); impacts: `CG_MissileHitWall` is "Caused by an EV_MISSILE_MISS event, or directly by local bullet tracing", and `CG_ShotgunPattern` does "the same traces the server did to locate the hit splashes" [6].
- Bernier (Valve, 2001) describes Quake 3 as "a system where movements and weapon effects are predicted client-side", in which "the results of your shots are still subject to latency" [12].
- Quake3e does not ship a game module; its client changes are covered in section 5 [10][11].

### Half-Life and Source (Valve)

- Movement: "In Half-Life, minimizing discrepancies between client and server in the prediction logic is accomplished by sharing the identical movement code for players" [12].
- Weapons: "we chose to avoid this complication by moving the implementation of a weapon's firing logic into "shared code" just like the player movement code"; the weapon state ("ammo, when the next firing of the weapon can occur, what weapon animation is playing, etc.") is part of the authoritative state and replicated to the client; "Predicting weapon firing on the client will likely lead to the decision also to predict weapon switching, deployment, and holstering" [12].
- Projectiles: not lag compensated, but "that's not to say that we don't predict the sound of you firing the projectile on the client" [12].
- Source generalises this to any predictable entity. The Valve Developer Community page lists the requirements: the entity "should be manipulable by the local player", its predicted functions must be shared code, it calls `SetPredictionEligible(true)`, and synchronised variables must be "both networked and present in the entity's prediction table" (search excerpt) [20]. "Prediction is only possible for the local player and entities affected only by him" (search excerpt) [19].
- In the SDK, `CPrediction::RunSimulation` runs every predictable entity; entities created by the client during prediction run only on a command's first prediction (`if ( !IsFirstTimePredicted() )` ... `continue;`) [13]. When the server's entity arrives, the client's copy is matched with it: "Find corresponding client side predicted entity and remove it from predictables", and "Only draw until it's ack'd since that means a real entity has arrived" [17].
- `cl_predictweapons` (default 1): "Perform client side prediction of weapon effects." [13]
- Not predicted: "If the effect is triggered or relies on a server event, the client will not be able to predict it" (Weapon Prediction page, search excerpt) [21]. Hits are decided by the server with lag compensation (`cl_lagcompensation` "Perform server side lag compensation of weapon firing events." [13]).

### Counter-Strike 2

- Valve's page: "servers know the exact instant that motion starts, a shot is fired, or a 'nade is thrown" (search excerpt; the page's body did not load) [22]. This is about the server's timing of inputs (section 5), not about what the client predicts.
- Damage prediction, added on 13 November 2024 (release notes read through Valve's Steam news feed): "Damage prediction allows clients to immediately play the audio/visual effects" of inflicting damage; "Predicted body shot effects (disabled by default), head shot effects (disabled by default)," and kill ragdolls (enabled by default) can be toggled separately; "Damage prediction is not active when you have high ping." [23] The notes warn that it can be wrong; the wording "e.g. due to aim punch, tagging, or a death that your client isn't yet aware of" was read only in search excerpts of a repost of the same notes [23].
- The game's own user command message carries `is_predicting_body_shot_fx`, `is_predicting_head_shot_fx` and `is_predicting_kill_ragdolls` [26]. The names suggest that the client tells the server, in each command, which hit effects it already plays; Valve does not document their use.

### Overwatch (GDC 2017, Tim Ford)

Not verified. Only the GDC Vault abstract could be read: the talk covers "how this networked simulation works," "and how it leverages determinism to achieve responsiveness and precision." [27] The video was not watched and no slides or official transcript were found. The commonly cited details (16 ms command frames, prediction of movement, weapons and ability "state scripts", rollback and replay on a misprediction, predicted projectiles, hit prediction stopping above about 220 ms) could not be checked in a primary source.

### Halo: Reach (GDC 2011, David Aldridge)

Not verified. The GDC Vault page gives only the title, speaker and track [28a]. Bungie's archived announcement of the slides describes the talk ("learn what kinds of network introspection tools you need to build into your next online game, and marvel at the low-tech way we measure lag.") but contains no technical content and no working link to the slides [28b].

### Rocket League (GDC 2018, Jared Cone)

From the slides [29]:

- The first design: "Client predicts his vehicle", "Server authoritative ball", "Client interpolates ball", so "Client's vehicle and the ball exist in two different timelines". Lag compensation was considered ("Client predicts hitting the ball", "Server performs lag compensation, confirms hit, updates ball trajectory").
- The design used: "Client predicts everything": "Client drives to where the ball is going to be"; "Works well with ball (predictable)"; "Not as well with cars (unpredictable)"; "No server-side lag compensation."

### Unreal Engine

- Character Movement Component (5.9 documentation): the autonomous proxy runs its move locally and records it ("the `ReplicateMoveToServer` function records the results of a character's movement"); root motion from montages is predicted ("root motion information is captured by the `FSavedMove_Character` structure"); animations are not compared: the server and the owning client "do not check to see that they are playing the same animation" [30].
- Gameplay abilities: the "Local Predicted" execution policy runs the ability on the client at once and lets the server correct it ("This option provides a good balance of responsiveness and accuracy.") [35].
- Network Prediction plugin events (NetSimCue traits, search excerpt): "Weak" cues are "a non replicated cue that only plays during "latest" simulate" and are not played during rewind or resimulation, for "cosmetic, non critical events. Footsteps, impact effects, etc."; "Strong" cues are invoked and replicated to all; "ReplicatedNonPredicted" cues are "Only invoked on authority" and "Not predicted so controlling client will see delays!" [34].
- Mover runs on either the Network Prediction plugin or Chaos networked physics; "Physics-driven Mover actors are not synchronized with those using Network Prediction." [32b]

### Unity Netcode for Entities (1.9 documentation)

- Each networked object ("ghost") is predicted or interpolated: "Owner predicted mode, where only the owning client will predict the ghost, and all other clients will interpolate it." [36a]
- Prediction switching opts in ghosts the client interacts with, because prediction is "CPU intensive"; a ghost moved between the two timelines can jump "by more than 2 x Ping ms", smoothed by `SwitchPredictionSmoothing` over `TransitionDurationSeconds` [36i].
- Predicted spawning: a client-spawned ghost is matched with the server's ghost by type and tick "within a five-tick window"; "If classification fails, the locally predicted spawn is deleted after a grace period." [36j]

### Photon Fusion 2

- "the client uses prediction in an attempt to have the local game state keep up with the server game state"; remotely controlled objects ("Proxies") are shown from snapshots: "Fusion interpolates the "render state" between two snapshots." [37a]
- The KCC add-on recommends render interpolation "for all characters not controlled by the local player" [37c]. Moving platforms must be predicted (section 4).

### VALORANT (Riot, 2020)

"your client is always locally predicting the results of your inputs and showing you the likely outcome"; "the client's prediction almost always agrees with the server about where a shot landed." [38] The article does not list what is not predicted.

### Fiedler and Gambetta

Both describe prediction of the local player's movement only. Fiedler: the client should "keep a circular buffer of past character state and input for the local player on the client" [39a]. Gambetta: "each player sees itself in the present but sees the other entities in the past" [40b].

## 2. Reconciliation

### 2.1 How the client returns to the authoritative state

| source | when | how |
|---|---|---|
| Quake 3 | every frame | copies the newest snapshot's player state and runs every command not acknowledged [1] |
| Bernier / Half-Life | every frame | "the last acknowledged movement from the server is used as a starting point" and the stored commands are run on it [12] |
| Source | on a new world update | `RestoreOriginalEntityState();` then `PerformPrediction(...)`. With `cl_pred_optimize 2` ("for not repredicting if there were no errors (2)."), if the acknowledged commands had no error (`!m_bPreviousAckHadErrors`), it keeps its stored results and predicts only the new commands (`skipahead = ( m_nCommandsPredicted - m_nServerCommandsAcknowledged );`). Without a new update it restores the last predicted frame: "Always restore since otherwise we might start prediction using an "interpolated" value" [13] |
| Unreal, Character Movement Component | only when the server sends a correction | the server re-runs each move and checks "if its position after the ServerMove matches the client's reported end location"; if so it acknowledges it with `ClientAckGoodMove`, "Otherwise, it sends a correction with a ClientAdjustPosition RPC"; the client "uses its `SavedMoves` queue to re-trace its steps to get a new final position" [30] |
| Rocket League | when the difference is large | "Compare server physics to recorded history", "Large difference requires correction", "Revert all physics actors to that frame in history", "Run multiple physics frames to catch up"; "Expensive corrections", "200ms ping, 120hz = 24 correction frames" [29] |
| Unreal, Chaos resimulation | when the difference is large enough | "If the state information differs enough, it triggers a physics resimulation." Each physics tick's state is cached for at least a round trip [33] |
| Unity | every received snapshot | "Only ghosts that received an update in the snapshot are rolled back, not the whole simulation."; "Then all the ticks up to the current server tick are recalculated." [36a]; "For a 300ms connection, expect ~22 frames of re-simulation." [36b] |
| Photon Fusion | every received state | "The Resimulation Loop reconciliates the local state with the latest state received from the Server or Host." [37b] |
| VALORANT | on a correction | "This usually means instantly adjusting the positions or state of mispredicted characters back to where they should be." [38] |

Quake 3, Unity and Fusion always re-predict. Source, Unreal and Rocket League re-simulate only when a difference is found, which saves CPU time but needs a stored result per command to compare with.

### 2.2 How a prediction error is detected and measured

- Quake 3: after re-predicting, when the new prediction reaches the previous frame's command time (`if ( cg.predictedPlayerState.commandTime == oldPlayerState.commandTime ) {`), the old origin is compared with the new one, adjusted for a moving ground entity; an error counts above 0.1 unit (`if ( len > 0.1 ) {`) and `cg_showmiss` prints `"Prediction miss: %f\n"`; "a teleport will not cause an error decay" [1]. Only the origin is compared.
- Source: `CheckError` compares the result stored for the last acknowledged command (`GetPredictedFrame( commands_acknowledged - 1 )`) with the server's origin [13]. `MIN_PREDICTION_EPSILON` is 0.5 ("Complain if error is > this and we have cl_showerror set"); `MAX_PREDICTION_ERROR` is 64 ("Above this is assumed to be a teleport, don't smooth, etc.") [14]. Every field of the prediction table is compared too: `cl_showerror` is "Show prediction errors, 2 for above plus detailed field deltas."; a field can be excluded (`FTYPEDESC_NOERRORCHECK`) [13][17]. An entity with an error sets `m_bPreviousAckHadErrors`, which disables the skip of section 2.1 [13].
- Unreal: the server detects the error (above) [30]. `NetworkLargeClientCorrectionDistance`: "If client error is larger than this, sets bNetworkLargeClientCorrection to reduce delay between client adjustments."; corrections are throttled by `NetworkMinTimeBetweenClientAdjustments` [31].
- Rocket League: the client compares the server's physics state for a frame with its own recorded history for that frame [29].
- Fusion KCC: the debug drawing shows the "Detected prediction error - last render position vs expected position between fixed positions with the same timestamp" [37f].

### 2.3 How the visible error is smoothed

| source | what is offset | law | values |
|---|---|---|---|
| Quake 3 | the view origin (`cg.refdef.vieworg` in `CG_CalcViewValues`), which the third-person camera starts from; the code read applies it nowhere else | linear: `f = ( cg_errorDecay.value - t ) / cg_errorDecay.value;` then `VectorMA( cg.refdef.vieworg, f, cg.predictedError, cg.refdef.vieworg );`. A new error is added to what remains of the old one (`VectorScale( cg.predictedError, f, cg.predictedError );` then `VectorAdd( delta, cg.predictedError, cg.predictedError );`) | `cg_errordecay` 100 ms [1][3][5] |
| Source | the eye origin (`CBasePlayer::CalcPlayerView`: "Apply a smoothing offset to smooth out prediction errors.") | linear: `errorAmount = 1.0f - errorAmount;` with `errorAmount` the time since the error divided by `cl_smoothtime`; errors "sum all errors within smoothing time"; none when dead, in a demo, paused, or above 64 units | `cl_smooth` 1, `cl_smoothtime` 0.1 s, range 0.01 to 2.0 [14][15][16] |
| Unreal, Character Movement Component | other players (simulated proxies) | `NetworkSimulatedSmoothLocationTime`: "How long to take to smoothly interpolate from the old pawn position on the client to the corrected one sent by the server." (not used by Linear smoothing); `NetworkNoSmoothUpdateDistance`: "Maximum distance beyond which character is teleported to the new server location without any smoothing." | defaults not found in a primary source [31]. The pages read do not describe smoothing of the local player's own correction [30] |
| Unreal, Chaos resimulation | the rendered object | "the mode interpolates the rendering of the object from its current state to the new state" | not given [33] |
| Unity, `DefaultTranslationSmoothingAction` | the predicted ghost's position component itself (the action writes the component; the documentation does not say whether this is visual only) | `trans.Position = backup.Position + (trans.Position - backup.Position) * delta / dist;` when `delta < dist < maxDist`: the position moves at most `delta` per reconciliation from the previous prediction towards the corrected one | `maxDist` 10 ("If the prediction error is larger than this value, the entity position is snapped"), `delta` 1 [36d][36e] |
| Photon Fusion KCC | the rendered position only: "This feature affects only visual/render, data in fixed update snaps to new state received from server." | speed `KCCSettings.PredictionCorrectionSpeed` | [37e] |
| Photon Fusion, `InterpolatedErrorCorrectionSettings` | transforms | a rate in 1/s times the frame time is the share of the accumulated error corrected that frame ("MaxRate = 15, rendering delta time = (1/60)s: at maximum 25% (15 * 1/60)") | `MaxRate` 10 (search excerpt; the page now sits behind a browser check) [37i] |
| Fiedler | position and orientation offsets kept apart from the simulation state | "I multiply the position error offset by some factor each frame (eg. 0.9)"; "0.95 for small position errors (25cms or less)", 0.85 from about 1 m, blended linearly; the orientation is slerped 0.1 per frame towards identity | [39b] |
| VALORANT | none: "instantly adjusting" | | [38] |

The Quake 3, Source and Fusion laws are written in time, so the result does not depend on the frame rate. Fiedler's factors are per frame as written: the same 0.9 removes the error faster at 333 frames per second than at 100 (a remark of this survey, not of the article).

### 2.4 Client-only state carried across corrections

- Bernier: if prediction changes "fields that are not replicated from the server to the client", "you will need to store the intermediate results of prediction" in a sliding window, and on an acknowledgement copy "the data that is totally client side to the new starting or "from state"" [12].
- Source stores every predictable entity's full state after each command (`StorePredictionResults`: `entity->SaveData( "StorePredictionResults", predicted_frame, PC_EVERYTHING );`) and restores it with `RestoreEntityToPredictedFrame` [13].
- Rocket League records the physics state of every frame ("Record history") and replaces it on a correction ("Update history to new data") [29].
- Quake 3 restarts from the snapshot's player state and carries nothing between frames apart from the error offset and the item touch guard (`cent->miscTime`) [1].

### 2.5 Debugging tools

| source | tool | what it shows |
|---|---|---|
| Quake 3 | `cg_showmiss` | the error of each miss (`"Prediction miss: %f\n"`) and `"WARNING: changed predicted event\n"` [1][2] |
| Quake 3 | `cl_showTimeDelta` | the clock offset each snapshot, `"<RESET> "` and `"<FAST> "` [9] |
| Source | `cl_showerror` 1 and 2 | `"pred error %6.3f units (%6.3f %6.3f %6.3f)"`, then each predicted field that differs [13] |
| Source | `cl_predictionlist`, `cl_pdump`, `cl_pclass` | "Show which entities are predicting", "Dump info about this entity to screen.", "Dump entity by prediction classname." [13] |
| Unreal | `p.NetShowCorrections` | not verified: Epic's issue page refused the tool; community pages describe a red capsule at the client's wrong position and a green one at the correction |
| Unity | PlayMode Tools | network simulator, logging level, packet dumps; the API lists prediction error names (search excerpt) [36k] |
| Fusion KCC | path drawing, logs, recorders | the detected error, the applied error and the correction as coloured lines; resimulated ticks shown in red in the log [37f] |
| Halo: Reach | | the talk promised "network introspection tools" and "the low-tech way we measure lag" (not read) [28b] |

## 3. Predicted events: no duplicates, no misses

- Bernier states the rule: "it's important not to create footstep sounds, etc. multiple times as the old commands are re-run"; "it's important for the server not to send the client effects that are already being predicted on the client"; "the client just marks those commands which have not been predicted yet on the client and only plays effects if the user command is being run for the first time on the client." [12]
- Quake 3: events are numbered in the player state (`eventSequence`). `CG_CheckPlayerstateEvents` plays an event "if we have a new predictable event" (`i >= ops->eventSequence`), or if "the server told us to play another event instead of a predicted event we already issued" (the event in the same slot differs from the previous frame's prediction) [2]. Re-running the commands regenerates the same events with the same numbers, so they are not played again. `CG_CheckChangedPredictableEvents`, which compares the server's events with those played and prints the warning, is defined but its only call is commented out (`//CG_CheckChangedPredictableEvents(&cg.predictedPlayerState);`) [1][2]. The server sends the predictable events to the other clients as temporary entities, "send to everyone except the client who generated the event" (`t->r.svFlags |= SVF_NOTSINGLECLIENT;`) [8].
- Source: `IPredictionSystem::SuppressEvents( !IsFirstTimePredicted() );`, with `m_bFirstTimePredicted = !cmd->hasbeenpredicted;` and `cmd->hasbeenpredicted = true;` after the run [13]. On the server, effects created during a predicting player's command are not sent to that player: "the server will suppress any temporary entities or other special effects which are created during that player's simulation tick" (search excerpt) [21]; the interface comment: "this includes not sending network data to" "the local player from the server if needed." [18]
- Unity: a spawn system should check `IsFirstTimeFullyPredictingTick` ("True when this ServerTick is being predicted in full for the first time.") so that re-simulated ticks do not spawn again [36g][36j]. `InputEvent` keeps one-off presses "registered exactly once, even when the exact input tick where the input event was first registered is dropped on its way to the server" [36h].
- Fusion: `IsForward` is true "If this is not a re-simulation but a new forward tick" (search excerpt) [37h]; the documentation's samples apply changes only on forward ticks (search excerpt), and the render loop is described as "an entry for interpolation and visual feedback logic such as VFX and animation." ("an entry for interpolation and visual feedback logic such as VFX and animation") [37b].
- Unreal Network Prediction plugin: the cue's `Resimulate` trait says "whether the cue will be invoked during resimulates (which will require cue to be rollbackable)"; `ReplicationTarget` "will also determine if the cue needs to be saved locally for NetIdentical tests (to avoid double playing)" (search excerpt) [34].
- CS2: the user command flags of section 1 [26].

## 4. Movers, other players and vehicles

- Quake 3 collides the predicted player with two kinds of solids from the newer snapshot (`cg.nextSnap` unless a teleport) [1]:
  - brush movers (doors, platforms) at their trajectory evaluated at the snapshot's time: `BG_EvaluateTrajectory( &cent->currentState.pos, cg.physicsTime, origin );`;
  - box entities, other players included, at `cent->lerpOrigin`, where they are drawn.
  After the commands, the player standing on a mover is moved by the mover's displacement from `cg.physicsTime` to `cg.time` (`CG_AdjustPositionForMover`, "Also called by client movement prediction code", which handles rotating movers too) [1][4]. Drawn movers are evaluated at `cg.time` [4].
- Unreal, Character Movement Component: a character standing on another actor uses `ReplicatedBasedMovement`, which "applies additional logic to make sure the client is based correctly according to the server" [30]; the page gives no detail.
- Photon Fusion KCC: "In host mode, movement of the platform must be predicted on all (server and clients)", and the platform script must run before the character, so "any KCC moves and collides with most up-to-date state of platforms and other KCCs" [37e].
- Unity: prediction switching exists so that the client predicts what it interacts with, colliding dynamic objects among them; the page does not describe collisions between an interpolated and a predicted ghost [36i].
- Rocket League: predicting only the car while interpolating the ball put them in "two different timelines"; predicting everything solved hitting a moving ball ("Reliably hit moving objects") at the cost of mispredicting other cars [29].
- Vehicles and physics pawns, Unreal: in Chaos resimulation "Physics Pawns work by having the player inputs drive the movement of the Pawn through physics forces", the inputs being applied again during a resimulation; "The client is half a Round Trip Time (RTT) ahead of the server." [33] Mover's physics example: "The physics simulation runs ahead of the game thread at a fixed tick rate", the game thread "smoothly interpolates towards the most recent physics state", and "there is some delay between player input and pawn movement" [32b].
- Source: nothing was found in the sources read on what the predicted player collides with.

## 5. Client clocks and input sampling

### Quake 3 and Quake3e

- `CL_AdjustTimeDelta`: "We attempt to have cl.serverTime exactly equal the server's view" of time plus the time nudge. With `deltaDelta` the difference between the measured and current offsets: above 500 ms (`RESET_TIME`) the offset is reset; above 100 ms, "fast adjust, cut the difference in half"; otherwise "slow drift adjust, only move 1 or 2 msec": minus 2 ms if the last frame was extrapolated, else plus 1 ms, "move our sense of time forward to minimize total latency" [9].
- `CL_SetCGameTime`: `cl.serverTime = cls.realtime + cl.serverTimeDelta - tn`, clamped to "guarantee that time will never flow backwards"; `cl.extrapolatedSnapshot` is set when the time comes within 5 ms of the newest snapshot [9]. All these clocks are integer milliseconds.
- Quake3e adds `cl_autoNudge`, "Automatic time nudge that uses your average ping as the time nudge" ("(0..1] - factor of median average ping to use as timenudge"), computed as `(int)((CL_AvgPing() * autoNudge) + 0.5f) * -1`; `cl_timeNudge` stays limited to -30 to 30 [10][11].
- Bernier's model of the client clock: "the client adopts that value as its clock", "Smoothing out discrepancies in the client clock can be solved in various ways." [12]

### Drawing the predicted player between fixed ticks

| source | method | cost stated |
|---|---|---|
| Source | predicted and client-created entities are drawn at `currentTime += ( gpGlobals->interpolation_amount * TICK_INTERVAL );` [17] | |
| VALORANT | "We simulate slightly into the future (e.g. move #408) as needed to make sure we know exactly" "where the client will be at frame boundaries."; "We then linearly interpolate the state of the world within a move update to draw things exactly" "where they should be when the frame is rendered." [38] | |
| Unity | "Ticks that execute in between full ticks are called partial ticks." "Partial ticks have a variable `deltaTime`." [36a]; `ServerTickFraction` "Only meaningful on the client that run at variable step rate."; `IsPartialTick` [36g] | |
| Photon Fusion KCC, render interpolation | "linear interpolation between states in last two fixed ticks" | "Increases input lag by fixed time step (~16.67ms on 60Hz simulation)" [37c] |
| Photon Fusion KCC, render prediction | "fully predicted, ahead of last fixed tick" | "Immediate response without additional input lag"; "CPU cost - executing whole KCC pipeline including physics queries"; "Requires careful implementation to not introduce accumulation of partial integration error"; recommended for "Immediate response (lowest input lag, targeting e-sport, shooters)" [37c] |
| Unreal Network Prediction / Mover | recommended settings: "Set Preferred Ticking Policy to Fixed.", "Set Simulated Proxy Network LOD to Interpolated.", "Set Enable Fixed Tick Smoothing to True." [32b] | |
| Fiedler, Fix Your Timestep | `const double alpha = accumulator / dt;` blends the previous and current states [39c] | |

### Input sampling and frame rate

- CS2: each command holds `repeated .CSubtickMoveStep subtick_moves = 18;`, each step a `button`, `pressed`, `optional float when = 3;`, analog movement deltas and `pitch_delta` / `yaw_delta`; the CS2 command also holds an input history whose entries carry `render_tick_count` with `render_tick_fraction`, `player_tick_count` with `player_tick_fraction`, the interpolation sources (`src_tick`, `dst_tick`, `frac`), the view angles and the `shoot_position` [26]. Valve's release notes since 2025 refer to this timing: "Improved timestep-independence of subtick movement acceleration." (17 September 2025), "Various improvements to subtick shooting consistency." (16 September 2025), "sv_subtick_movement_view_angles will now only send subtick view angles to the server with other subtick events" "instead of sending them for every frame they change." (26 September 2025), "Landing time is now calculated with subtick precision" (21 January 2026) [24][25].
- Unity: input is gathered every frame and sent per tick: "in tick 10.3, input is gathered and sent to the server as input for tick 10"; "in tick 10.7, the input has changed but is not sent to the server."; `InputEvent` for presses [36h].
- Photon Fusion: "Unity resets mouse deltas every `Update`."; `OnInput` runs at the fixed tick, so "brief inputs need to be accumulated in `Update` to avoid being missed" [37g]. The BR200 sample keeps a per-frame "Render Input" used "to process render predicted movement and look rotation", an "Accumulated Input" consumed at each tick, and a "Fixed Input" for the simulation; look input is averaged over 25 ms [37d].
- Unreal, Character Movement Component: one move per frame with its own time; "Any similar moves in the buffer are combined together into a single `FSavedMove_Character`"; each `ServerMove` carries "a timestamp for when the move occurred"; "If the server's timestamp and the client's timestamp have too large of a discrepancy", "the client's timestamp is considered expired and the move is discarded", otherwise `ProcessClientTimeStampForTimeDiscrepancy` creates "an override for the delta time in the next step" [30].
- VALORANT: "The duration of buffering is directly dependent on simulation tick rate (and render framerate on clients)"; "Players running at a higher framerate will see updates sooner."; "running at 144 FPS would bring the total advantage of an enemy peeker down to ~71ms (a 49% reduction)!" [38]
- Bernier on variable frame times: "If your framerate is totally constant then frametime will be a correct measure. Otherwise, the frametimes will be incorrect" [12].
- Overwatch: not verified (section 1).

## 6. What differs from Quake 3's model

Each item is a mechanism found in the sources, compared with the engine's model (prediction from the newest snapshot over every unacknowledged command each frame, `cg.predictedError` decay, interpolation of other players, integer millisecond clocks).

1. **The error measured for the same command, every predicted field.** Source keeps its prediction result for each command and compares the one for the acknowledged command with the server's state, field by field, with a field-level report (`cl_showerror 2`) [13][14]. Quake 3 compares only the origin, with the previous frame's re-prediction [1].
2. **Re-simulation only on a detected error.** Source (`cl_pred_optimize 2`) [13], Unreal [30], Rocket League [29] and Chaos resimulation [33] skip re-simulation when the acknowledged state matches; Unity rolls back only the ghosts present in the snapshot [36a].
3. **The predicted player drawn at a fraction of a tick.** Source [17], VALORANT [38], Unity's partial ticks [36a] and Fusion's render prediction [37c] draw the local player between or ahead of fixed ticks; Fusion states that interpolating between the last two ticks costs one tick of input lag [37c].
4. **Input timing inside the tick.** CS2 sends the fraction of a tick at which each button change and look change happened, and the tick and fraction the player was looking at [26]; Valve's notes apply it to acceleration, shooting and landing [24][25]. Fusion and Unity accumulate look deltas and latch presses across frames so that the frame rate loses none [36h][37g].
5. **Smoothing applied to the rendered state only, with a time-based law.** Fusion's KCC corrects only the render and lets the simulation snap [37e]; its error correction rate is per second times the frame time [37i]. Source applies its offset to the eye origin over `cl_smoothtime` [15][16]. Quake 3 adds its offset to the view origin in `CG_CalcViewValues` [3]; the difference lies in Fusion's per-second rate and in its explicit split between the rendered and the simulated state.
6. **A teleport threshold for corrections.** Source: no smoothing above 64 units [14]; Unity snaps above 10 units [36e]; Unreal: `NetworkNoSmoothUpdateDistance` for other players [31].
7. **First-time-only effects, stated per entity or per event type.** Source's `IsFirstTimePredicted` [13], Unity's `IsFirstTimeFullyPredictingTick` [36g], Fusion's `IsForward` [37h], Unreal's cue traits (non-replayed, replicated with rollback, or server only) [34]. Quake 3 does the same through event sequence numbers [2].
8. **Predicted entities created by the client and matched with the server's.** Source's client-created predictables, drawn until the real entity is acknowledged [13][17]; Unity's predicted spawning matched by type and tick within five ticks, deleted when unmatched [36j].
9. **Predicted hit effects as a player option, disabled at high ping, announced to the server.** CS2 [23][26].
10. **Prediction of objects the player interacts with.** Rocket League predicts everything so that a car and the ball share one timeline [29]; Unity predicts nearby ghosts on demand [36i]; Fusion requires moving platforms to be predicted on every machine [37e]. Quake 3 collides with movers at the snapshot time and carries the player along to `cg.time` [1][4].
11. **Client clock offset driven by an average ping (Quake3e `cl_autoNudge`)** as an alternative to a fixed `cl_timeNudge` [10][11].

## 7. Not verified or not found

- Overwatch, GDC 2017 (Tim Ford): only the abstract [27]; the video and the 2016 developer update video were not watched; no slides or official transcript found. The Rocket League slides cite this talk under "Upstream Throttle" ("Server can tell client to run faster or slower") [29].
- Halo: Reach, GDC 2011 (David Aldridge): only the title and Bungie's announcement [28a][28b]; the slides (a .pptx of over 500 MB according to Bungie's post) were not found.
- Valve Developer Community pages ("Source Multiplayer Networking", "Prediction", "Weapon Prediction"): HTTP 403; read through search excerpts only [19][20][21]. `net_graph` was not checked.
- Counter-Strike 2's page "Moving Beyond Tick Rate": its body did not load; read through search excerpts [22]. The use of the `is_predicting_*` and `subtick_moves` fields is inferred from the field names [26].
- Unreal: the API pages (`ENetworkSmoothingMode`, `UCharacterMovementComponent`, the Network Prediction classes) render only with JavaScript; the Network Prediction cue traits were read through search excerpts [34]; the default smoothing times (0.1 s location, 0.05 s rotation, 256 and 384 units) appear only in third-party copies of the engine source and are not used here; `p.NetShowCorrections` only in community pages (Epic's issue tracker returned 403); the smoothing of the local player's own correction was not found.
- Photon Fusion `InterpolatedErrorCorrectionSettings` and `NetworkRunner.IsForward`: search excerpts (the API site now shows a browser check) [37h][37i].
- Rocket League: the slides do not describe how a correction is smoothed on screen.

## 8. Sources

All accessed on 8 December 2026.

1. ioquake3, `code/cgame/cg_predict.c` (`CG_PredictPlayerState`, `CG_BuildSolidList`, `CG_ClipMoveToEntities`, `CG_TouchItem`, `CG_TouchTriggerPrediction`), commit 52088b9: https://github.com/ioquake/ioq3/blob/52088b9eae247d8e321c8dc1fb49a879652854f9/code/cgame/cg_predict.c
2. ioquake3, `code/cgame/cg_playerstate.c` (`CG_CheckPlayerstateEvents`, `CG_CheckChangedPredictableEvents`, `CG_TransitionPlayerState`): https://github.com/ioquake/ioq3/blob/52088b9eae247d8e321c8dc1fb49a879652854f9/code/cgame/cg_playerstate.c
3. ioquake3, `code/cgame/cg_view.c` (`CG_CalcViewValues`): https://github.com/ioquake/ioq3/blob/52088b9eae247d8e321c8dc1fb49a879652854f9/code/cgame/cg_view.c
4. ioquake3, `code/cgame/cg_ents.c` (`CG_AdjustPositionForMover`, `CG_CalcEntityLerpPositions`, `CG_InterpolateEntityPosition`): https://github.com/ioquake/ioq3/blob/52088b9eae247d8e321c8dc1fb49a879652854f9/code/cgame/cg_ents.c
5. ioquake3, `code/cgame/cg_main.c` (cvar table): https://github.com/ioquake/ioq3/blob/52088b9eae247d8e321c8dc1fb49a879652854f9/code/cgame/cg_main.c
6. ioquake3, `code/cgame/cg_weapons.c` (`CG_FireWeapon`, `CG_MissileHitWall`, `CG_ShotgunPattern`): https://github.com/ioquake/ioq3/blob/52088b9eae247d8e321c8dc1fb49a879652854f9/code/cgame/cg_weapons.c
7. ioquake3, `code/game/bg_pmove.c` (`Pmove`, `PM_Weapon`, `PM_AddEvent`, `PM_Footsteps`): https://github.com/ioquake/ioq3/blob/52088b9eae247d8e321c8dc1fb49a879652854f9/code/game/bg_pmove.c
8. ioquake3, `code/game/g_active.c` (`SendPendingPredictableEvents`, `ClientThink_real`): https://github.com/ioquake/ioq3/blob/52088b9eae247d8e321c8dc1fb49a879652854f9/code/game/g_active.c
9. ioquake3, `code/client/cl_cgame.c` (`CL_AdjustTimeDelta`, `CL_SetCGameTime`, `CL_FirstSnapshot`): https://github.com/ioquake/ioq3/blob/52088b9eae247d8e321c8dc1fb49a879652854f9/code/client/cl_cgame.c
10. Quake3e, `code/client/cl_cgame.c` (`CL_TimeNudge`, `CL_AvgPing`), commit 93a40f9: https://github.com/ec-/Quake3e/blob/93a40f91bac25ad3076515148d5b4161863fb068/code/client/cl_cgame.c
11. Quake3e, `code/client/cl_main.c` (registration of `cl_autoNudge`, `cl_timeNudge`): https://github.com/ec-/Quake3e/blob/93a40f91bac25ad3076515148d5b4161863fb068/code/client/cl_main.c
12. Yahn W. Bernier (Valve), "Latency Compensating Methods in Client/Server In-game Protocol Design and Optimization", GDC 2001 (PDF, read in full): https://www.gamedevs.org/uploads/latency-compensation-in-client-server-protocols.pdf
13. Source SDK 2013, `src/game/client/prediction.cpp` (`CPrediction::Update`, `_Update`, `ComputeFirstCommandToExecute`, `RunSimulation`, `PerformPrediction`, `CheckError`, `StorePredictionResults`, `RestoreEntityToPredictedFrame`; cvars), commit a8d287e: https://github.com/ValveSoftware/source-sdk-2013/blob/a8d287ef50ec77075dc67d9c012378e8bb4cb2a6/src/game/client/prediction.cpp
14. Source SDK 2013, `src/game/client/prediction_private.h` (`MIN_PREDICTION_EPSILON`, `MAX_PREDICTION_ERROR`): https://github.com/ValveSoftware/source-sdk-2013/blob/a8d287ef50ec77075dc67d9c012378e8bb4cb2a6/src/game/client/prediction_private.h
15. Source SDK 2013, `src/game/client/c_baseplayer.cpp` (`cl_smooth`, `cl_smoothtime`, `NotePredictionError`, `GetPredictionErrorSmoothingVector`, `CalcRoamingView`): https://github.com/ValveSoftware/source-sdk-2013/blob/a8d287ef50ec77075dc67d9c012378e8bb4cb2a6/src/game/client/c_baseplayer.cpp
16. Source SDK 2013, `src/game/shared/baseplayer_shared.cpp` (`CBasePlayer::CalcPlayerView`): https://github.com/ValveSoftware/source-sdk-2013/blob/a8d287ef50ec77075dc67d9c012378e8bb4cb2a6/src/game/shared/baseplayer_shared.cpp
17. Source SDK 2013, `src/game/client/c_baseentity.cpp` (`BaseInterpolatePart1`, prediction fields, client-created predictables; first 100,000 characters read): https://github.com/ValveSoftware/source-sdk-2013/blob/a8d287ef50ec77075dc67d9c012378e8bb4cb2a6/src/game/client/c_baseentity.cpp
18. Source SDK 2013, `src/game/shared/ipredictionsystem.h`: https://github.com/ValveSoftware/source-sdk-2013/blob/a8d287ef50ec77075dc67d9c012378e8bb4cb2a6/src/game/shared/ipredictionsystem.h
19. Valve Developer Community, "Source Multiplayer Networking" (HTTP 403; search excerpts only): https://developer.valvesoftware.com/wiki/Source_Multiplayer_Networking
20. Valve Developer Community, "Prediction" (search excerpts only): https://developer.valvesoftware.com/wiki/Prediction
21. Valve Developer Community, "Weapon Prediction" (search excerpts only): https://developer.valvesoftware.com/wiki/Weapon_Prediction
22. Valve, "Counter-Strike 2" page, section "Moving Beyond Tick Rate" (body not loaded; search excerpts only): https://www.counter-strike.net/cs2
23. Valve, "Counter-Strike 2 Update", 13 November 2024 (section [ DAMAGE PREDICTION ]), read through Valve's Steam news feed: https://api.steampowered.com/ISteamNews/GetNewsForApp/v2/?appid=730&count=4&enddate=1731715200&feeds=steam_community_announcements&maxlength=0 (post: https://steamstore-a.akamaihd.net/news/externalpost/steam_community_announcements/1783238125194269)
24. Valve, "Counter-Strike 2 Update" posts of 16, 17 and 26 September 2025, read through the Steam news feed: https://api.steampowered.com/ISteamNews/GetNewsForApp/v2/?appid=730&count=12&enddate=1758931200&feeds=steam_community_announcements&maxlength=0 (posts 1811138915340164, 1811138915373173, 1811772772259703)
25. Valve, "Counter-Strike 2 Update", 21 January 2026, read through the Steam news feed: https://api.steampowered.com/ISteamNews/GetNewsForApp/v2/?appid=730&count=12&enddate=1770000000&feeds=steam_community_announcements&maxlength=0 (post 1822556746157780)
26. Counter-Strike 2 protobuf definitions extracted from the game by SteamDB (GameTracking-CS2), `Protobufs/usercmd.proto` (`CSubtickMoveStep`, `CBaseUserCmdPB`) and `Protobufs/cs_usercmd.proto` (`CSGOInputHistoryEntryPB`, `CSGOUserCmdPB`, `CSGOInterpolationInfoPB`), master branch: https://github.com/SteamDatabase/GameTracking-CS2/blob/master/Protobufs/usercmd.proto and https://github.com/SteamDatabase/GameTracking-CS2/blob/master/Protobufs/cs_usercmd.proto
27. GDC Vault, Timothy Ford (Blizzard), "'Overwatch' Gameplay Architecture and Netcode", GDC 2017 (abstract only): https://www.gdcvault.com/play/1024001/-Overwatch-Gameplay-Architecture-and
28. a. GDC Vault, David Aldridge (Bungie), "I Shot You First: Networking the Gameplay of HALO: REACH", GDC 2011 (title only): https://www.gdcvault.com/play/1014345/I-Shot-You-First-Networking ; b. Bungie.net news "I Shot You First!", 28 March 2011, archived copy: https://bnetarchive.haloman30.com/News/content3b8d.html?type=news&cid=31071
29. Jared Cone (Psyonix), "It IS Rocket Science! The physics and networking of Rocket League", GDC 2018 slides (PDF, text extracted in full): https://media.gdcvault.com/gdc2018/presentations/Cone_Jared_It_Is_Rocket.pdf
30. Epic Games, "Understanding Networked Movement in the Character Movement Component", Unreal Engine 5.9 documentation: https://dev.epicgames.com/documentation/en-us/unreal-engine/understanding-networked-movement-in-the-character-movement-component-for-unreal-engine
31. Epic Games, Unreal Python API 5.8, `unreal.CharacterMovementComponent` (property descriptions; first 100,000 characters read): https://dev.epicgames.com/documentation/en-us/unreal-engine/python-api/class/CharacterMovementComponent
32. a. Epic Games, "Mover Features and Concepts", Unreal Engine 5.9: https://dev.epicgames.com/documentation/en-us/unreal-engine/mover-features-and-concepts-in-unreal-engine ; b. "Mover Examples in Unreal Engine", 5.9: https://dev.epicgames.com/documentation/en-us/unreal-engine/mover-examples-in-unreal-engine
33. Epic Games, "Networked Physics Overview", Unreal Engine 5.9: https://dev.epicgames.com/documentation/en-us/unreal-engine/networked-physics-overview
34. Epic Games, Network Prediction plugin API, `TNetSimCueTraits`, `ReplicatedNonPredicted`, `FSavedCue` (JavaScript pages; search excerpts only): https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Plugins/NetworkPrediction/TNetSimCueTraits , https://dev.epicgames.com/documentation/unreal-engine/API/Plugins/NetworkPrediction/ReplicatedNonPredicted , https://dev.epicgames.com/documentation/unreal-engine/API/Plugins/NetworkPrediction/FSavedCue
35. Epic Games, "Using Gameplay Abilities in Unreal Engine", 5.9: https://dev.epicgames.com/documentation/en-us/unreal-engine/using-gameplay-abilities-in-unreal-engine
36. Unity Netcode for Entities:
    a. "Introduction to prediction", 1.9.3: https://docs.unity3d.com/Packages/com.unity.netcode@1.9/manual/intro-to-prediction.html
    b. "Prediction", 1.0.17: https://docs.unity3d.com/Packages/com.unity.netcode@1.0/manual/prediction.html
    d. "Prediction smoothing", 1.9.3: https://docs.unity3d.com/Packages/com.unity.netcode@1.9/manual/prediction-smoothing.html and the API page `DefaultTranslationSmoothingAction`: https://docs.unity3d.com/Packages/com.unity.netcode@1.9/api/Unity.NetCode.DefaultTranslationSmoothingAction.html
    e. Package source 7.2.0, `Runtime/Snapshot/DefaultTranslationSmoothingAction.cs` (needle-mirror copy of the published package): https://github.com/needle-mirror/com.unity.netcode/blob/master/Runtime/Snapshot/DefaultTranslationSmoothingAction.cs
    f. "Time synchronization", 1.9.3: https://docs.unity3d.com/Packages/com.unity.netcode@1.9/manual/time-synchronization.html
    g. API `NetworkTime`, 1.9: https://docs.unity3d.com/Packages/com.unity.netcode@1.9/api/Unity.NetCode.NetworkTime.html
    h. "Command stream and input events", 1.9.3: https://docs.unity3d.com/Packages/com.unity.netcode@1.9/manual/command-stream.html
    i. "Prediction switching", 1.9.3: https://docs.unity3d.com/Packages/com.unity.netcode@1.9/manual/prediction-switching.html
    j. "Ghost spawning", 1.9.3: https://docs.unity3d.com/Packages/com.unity.netcode@1.9/manual/ghost-spawning.html
    k. Namespace `Unity.NetCode`, 1.2 (search excerpts) and "PlayMode Tool" (search excerpts): https://docs.unity3d.com/Packages/com.unity.netcode@1.2/api/Unity.NetCode.html , https://docs.unity3d.com/Packages/com.unity.netcode@1.5/manual/playmode-tool.html
37. Photon Fusion 2:
    a. "Network Simulation Loop" (updated 21/07/2026): https://doc.photonengine.com/fusion/v2/concepts-and-patterns/network-simulation-loop
    b. "Fusion Update Loop" (updated 11/06/2026): https://doc.photonengine.com/fusion/v2/concepts-and-patterns/fusion-update-loop
    c. Advanced KCC, "Render Behavior" (updated 16/07/2026): https://doc.photonengine.com/fusion/v2/addons/advanced-kcc/render-behavior
    d. BR200 sample, "Player" (updated 11/06/2026): https://doc.photonengine.com/fusion/v2/game-samples/br200/player
    e. Advanced KCC, "Features" (prediction correction, platform processor; updated 16/07/2026): https://doc.photonengine.com/fusion/v2/addons/advanced-kcc/features
    f. Advanced KCC, "Debugging" (updated 11/06/2026): https://doc.photonengine.com/fusion/v2/addons/advanced-kcc/debugging
    g. "Player Input" (updated 30/09/2026): https://doc.photonengine.com/fusion/v2/manual/input/player-input
    h. API `NetworkRunner` and `Simulation` (`IsForward`, `IsResimulation`; search excerpts only): https://doc-api.photonengine.com/en/fusion/current/class_fusion_1_1_network_runner.html , https://doc-api.photonengine.com/en/fusion/current/class_fusion_1_1_simulation.html
    i. API `InterpolatedErrorCorrectionSettings` (search excerpts only): https://doc-api.photonengine.com/en/fusion/current/class_fusion_1_1_interpolated_error_correction_settings.html
38. Matt deWet and David Straily (Riot Games), "Peeking into VALORANT's Netcode", 28 July 2020: https://www.riotgames.com/en/news/peeking-valorants-netcode (formerly https://technology.riotgames.com/news/peeking-valorants-netcode)
39. Glenn Fiedler (Gaffer On Games): a. "What Every Programmer Needs To Know About Game Networking", 24 February 2010: https://gafferongames.com/post/what_every_programmer_needs_to_know_about_game_networking/ ; b. "State Synchronization", 5 January 2015: https://gafferongames.com/post/state_synchronization/ ; c. "Fix Your Timestep!", 10 June 2004: https://gafferongames.com/post/fix_your_timestep/
40. Gabriel Gambetta: a. "Client-Side Prediction and Server Reconciliation": https://www.gabrielgambetta.com/client-side-prediction-server-reconciliation.html ; b. "Entity Interpolation": https://www.gabrielgambetta.com/entity-interpolation.html
