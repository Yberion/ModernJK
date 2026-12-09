# The client's prediction and interpolation: what other games do, for plan step 33

Plan step 33 ([../PLAN.md](../PLAN.md), [../progress/step-33-prediction.md](../progress/step-33-prediction.md)) reads the client's side again as the server computes it. This page sums up a survey made on 8 December 2026 from primary sources (the developers' talks, documentation, patch notes and source code at pinned commits), in two background reports beside it, each with its numbered sources, the claims it could only read through search excerpts and those it could not verify:

- [client-prediction/01-prediction.md](client-prediction/01-prediction.md): what the client predicts, how a misprediction is corrected and smoothed, the predicted events, the prediction against movers, other players and vehicles, the client's clocks and its input (40 sources);
- [client-prediction/02-interpolation.md](client-prediction/02-interpolation.md): how far behind and how the other players and entities are drawn, the extrapolation, the remote animations, what the attacker sees against what the server tests, the projectiles (58 sources);
- [client-prediction/05-input-thread.md](client-prediction/05-input-thread.md), added on 9 December 2026 for part 5b: where shipped engines read the input and send the commands against the frames, on which thread, the inputs' timestamps, SDL's and Windows' rules for threads (85 sources); section 3 below.

They continue step 14's survey ([tick-and-lag-compensation.md](tick-and-lag-compensation.md): the tick rates, the lag compensation, the input margin, the clock's steering), which they do not repeat. A reference "[01: 13]" is source 13 of the first report.

## 1. This engine against the surveyed ones

| subject | this engine (8 December 2026) | elsewhere |
|---|---|---|
| what is predicted | the local player's movement, weapon, events, items, jump pads, teleporters (Quake 3's set) | the same in Quake 3 [01: 1, 5-7]; Source adds entities the client creates and matches with the server's [01: 12, 13, 17]; Rocket League predicts everything, the ball and the other cars [01: 29]; Unity can predict nearby objects on demand [01: 36i] |
| the error measured | `predictmiss`: every word of the player state, for the last and the first prediction of each tick | Source compares every predicted field of the acknowledged command (`cl_showerror 2`) [01: 13, 14]; Quake 3 the origin only [01: 1] |
| the visible correction | `cg_errorDecay`, linear over 100 ms of time | the same law in Quake 3 and Source [01: 3, 15, 16]; Fusion corrects the rendered state only, at a rate per second [01: 37e]; Unity moves at most 1 unit per reconciliation, snaps above 10 [01: 36e] |
| predicted events | played once, by the event sequence | everywhere: an effect only the first time its command is simulated [01: 12, 13, 36g, 37h] |
| the other players met by the prediction | where the last frame drew them (part 0's finding) | Quake 3 where they are drawn (`lerpOrigin`) [01: 1]; Fusion asks for moving platforms predicted on every machine [01: 37e] |
| the local player drawn | between its last two predicted ticks at the command clock, the tick in progress predicted (one tick ahead) | between or ahead of fixed ticks with a fraction (Source, VALORANT, Unity, Fusion) [01: 17, 36a, 37c, 38]; Fusion states that interpolating between the last two ticks costs a tick of input lag [01: 37c] (here the tick in progress is the newest predicted, the commands being made one tick ahead) |
| input within a tick | made at the tick's start (step 14 part 10) | CS2 sends the fraction of the tick each input happened at [01: 26]; Fusion and Unity accumulate between ticks [01: 36h, 37g] |
| the drawn delay of the others | 2 to 11 ms behind the newest snapshot, by the frame rate (kept on 15 November 2026) | a time, frame-rate independent, in Source, Half-Life, Unity, Fusion; adapted to the measured jitter and loss in Unity, Fusion and Overwatch [02: 1, 5, 29, 44-46, 52]; VALORANT's depends on the frame rate [02: 27] |
| a missing snapshot | the player stays where it was | Source extrapolates up to 0.25 s only when nothing at all arrives [02: 6]; Unity up to 20 ticks [02: 46]; Fusion and Fiedler size the buffer instead [02: 2, 52] |
| the interpolation | linear for positions, angle by angle | Hermite over three samples and slerp in Source [02: 6, 7]; Hermite with the sent velocity in Fiedler [02: 2]; no source measures the gain at 100 updates per second |
| the remote animations | animation numbers sent; the client starts an animation when it sees it, at its own frame time | Source's server-animated entities send the cycle, rate and layers [02: 9-11]; CS:GO moved to server-initiated, synchronised sequences (2015) [02: 24]; For Honor shows a late attack at its proper phase [02: 35]; TF2's players work as this engine [02: 12-14] |
| per-entity time | the snapshot's time for every entity | Source stamps each entity with its own simulation and animation time [02: 5, 8] |
| what the server tests | the poses of its own tick, no rewind (step 14 part 8 dropped) | VALORANT sends the exact time seen and rewinds between stored poses [02: 27, 28]; Fusion tests at the exact fraction seen [02: 54]; Source and Unity rewind whole ticks [02: 16, 50] |
| projectiles | drawn on their trajectory at the drawn time, not predicted | TF2 fills a new rocket's history from its launch velocity [02: 19]; Unity and Halo Infinite spawn the shooter's projectile on its client [02: 37, 49] |

## 2. What it gives step 33

- The client's own check, every field, the first prediction of each tick included, is what Source does; the paired measure of part 0 (a second prediction with the candidate rules, compared on the same ticks) has no counterpart in the sources.
- Colliding with the others where they are drawn is Quake 3's choice; no source keeps a past position on purpose. The newest snapshot is the newest known state, which part 0 measured better (step-33-prediction.md section 4).
- The remote animations: the surveyed games that keep the client in phase with the server send the phase (cycle, montage position) or start it from the server's time; this engine sends neither. Part 0 measured the drawn pose's distance to the server's (section 4); the phase is part 4's question.
- The drawn delay: every surveyed engine but VALORANT defines it in time. It was kept depending on the frame rate on 15 November 2026; the survey is a new fact for that decision, not a decision.
- The extrapolation, the interpolation's order and the projectiles' timeline are options the sources document without measures at this engine's rates: each would be measured first (parts 3 and 4).

## 3. The input against the frames (part 5b, 9 December 2026)

This engine reads the input and makes the tick's command between two frames, when the command clock enters a tick (`CL_InputTick`, step 14 part 10); a tick that begins while a frame is drawn waits for its end (step-33-prediction.md section 14.2). What the sources say ([client-prediction/05-input-thread.md](client-prediction/05-input-thread.md)):

| subject | sources |
|---|---|
| the input processed once per drawn frame, the events queued to the next frame while the game sleeps or draws | Counter-Strike 2 ("when the game is sleeping, it is not processing input ... queued up for processing on the next frame") [05: 13], VALORANT ("Each game frame, the input system will process all the inputs it has received since the previous frame") [05: 85], Overwatch ("we process all those messages on every frame") [05: 21], Quake III [05: 44], Unreal's Character Movement [05: 30, 31]; none names the thread |
| the commands sent once per tick | Counter-Strike 2 [05: 12], Overwatch [05: 21], Unity Netcode for Entities (at the first frame that completes a tick) [05: 39], Photon Fusion 2 [05: 41], Rocket League [05: 43], Unreal's Mover [05: 31] |
| a thread that builds the commands apart from the frames | DOOM 3's optional `com_asyncInput`, a 60 Hz timer thread, off by default, not used by its multiplayer client [05: 45]; DOOM 3 BFG: "Ideally, the usercmds would be built in another thread so you could still get 60hz control accuracy when the game is running slower" [05: 46]; no shipped engine documents one that also sends them |
| the time of an input within the tick used by the game | Counter-Strike 2's sub-tick (movement, shots, releases, view angles) [05: 1-11], Overwatch's high precision mouse input (a shot rewound by its offset in the tick) [05: 21], Quake III's share of a frame a key was held [05: 44] |
| the input read off the main thread by a library | SDL 3 on Windows: the raw mouse while relative and the raw keyboard behind `SDL_HINT_WINDOWS_RAW_KEYBOARD` (on in this engine) on SDL's own thread, its events and event watches there [05: 71, 76]; Unity's polled devices [05: 35]; GameInput's callbacks [05: 64] |
| the threads' rules | SDL 3's `SDL_PumpEvents`, `SDL_PollEvent` and the window's functions on the main thread only, `SDL_PeepEvents` and `SDL_PushEvent` from any thread [05: section 3]; one raw input target window per device class per process on Windows [05: section 3] |

What it gives part 5b: no shipped engine is documented to free the commands from the frames entirely; the open code read (Quake III, DOOM 3, DOOM 3 BFG) makes and sends them on the main thread, and DOOM 3 BFG's authors name the thread as what they would have wanted. On Windows SDL already reads this engine's keyboard and relative mouse on a thread of its own; on Linux and macOS the events come only when the main thread pumps them. No source measures a separate input or command thread against the frame's thread.
