# Survey: where shipped engines read input and send commands, relative to rendering

Written on 9 December 2026. A background report of plan step 33's survey ([../client-prediction.md](../client-prediction.md)) for its part 5b (decision 69, [../../progress/step-33-prediction.md](../../progress/step-33-prediction.md) section 15); it continues [../tick-and-lag-compensation.md](../tick-and-lag-compensation.md) section 11 (the input margin, late and missing commands, the clock's steering) and [01-prediction.md](01-prediction.md) (the input within a tick), which it does not repeat. Read again at their sources on the same day: Valve's FAQ sentence on input queued to the next frame [13] and DOOM 3 BFG's comment on usercmds built in another thread [46]; SDL's raw keyboard hint in the vendored `libs/SDL3/include/SDL3/SDL_hints.h`.

Date of research: 2026-12-09. Scope: the client problem stated in the brief (one thread; a command can only leave during the wait between frames, so a frame of 1 to 8 ms delays it by 2 to 6 ms). The survey reports facts only. It does not recommend a design.

How sources were read:

- Most pages were downloaded with curl and searched as text, so quotes are verbatim. Bold and italic markup is dropped.
- Code is quoted at a pinned commit or tag. SDL is quoted at tag `release-3.4.20`, which is the version vendored in `libs/SDL3`. The vendored copies of `SDL_windowsrawinput.c`, `SDL_windowsevents.c` and `SDL_events.h` were compared byte for byte with the tag and are the same.
- "(search excerpt only)" marks a claim read only through a search engine's summary. The page itself was not fetched, or could not be read.
- The Valve Developer Community wiki blocks automated clients. It was read through a 2024 web.archive.org snapshot. That wiki can be edited by the community, so it is not a pure Valve source; it is labelled where it is used.

---

## 1. Summary

### 1.1 Table

| Engine / product | Where input is read, on which thread | Command send schedule | Input timestamps / sub-tick use | Sources |
|---|---|---|---|---|
| Counter-Strike 2 (Source 2) | Input is processed per frame. Valve says that while the game sleeps for V-Sync "it is not processing input from keyboards and mice, and those input events are queued up for processing on the next frame". The SDL maintainer says CS2 uses SDL's GetRawInputBuffer / raw-input-thread change [15]; in SDL3, raw mouse input on Windows runs on a dedicated SDL thread (section 3). | "the client sends a message once per tick containing a user command" (64 ticks/s). The clock is adjusted continuously to hold a target "receive margin". | Sub-tick: "servers know the exact instant that motion starts, a shot is fired, or a 'nade is thrown" (search excerpt only). Release notes mention sub-tick timing of key releases, view angles, jumps and landings. Valve does not say where the timestamps come from. | [1]–[15] |
| VALORANT | Not stated. Movement is simulated at a fixed 128 Hz, decoupled from the render frame rate. | Not stated. The client "sends its input and movement results"; the server queues moves per client and adjusts its basis to keep the queue short. | Not stated. A "Raw Input Buffer" setting changes "which APIs are used for processing Raw Input". | [16]–[19] |
| Overwatch | "we process all those messages on every frame" (raw input, per rendered frame). Aim and commands are decided per 62.5 Hz tick. | "we never send more than one input per tick to the server" | With High Precision Mouse Input (2019; option removed on 2026-09-08), shots are placed at the sub-tick instant of the button press or release, with rewind by the sub-tick offset. | [20]–[24] |
| Source engine 1 (Source SDK 2013) | Client DLL `CreateMove` runs "once per tick". `ExtraMouseSample` runs between ticks when the frame rate exceeds the tick rate; it updates the view, not the command. The engine-side caller is closed source. | Commands are packed several per packet at `cl_cmdrate` ("usually 30") packets per second. | Key state uses a sample time (`IN_SetSampleTime`). No hardware timestamps in the SDK code read. | [25]–[28] |
| Unreal Engine 5, Character Movement Component | Movement and its "move" are built in the component's `TickComponent`. The docs say "at the client's frame rate" but do not name the thread. | "sends ... a 'move' at the client's frame rate"; similar moves are combined before the `ServerMove` RPC. | Not documented. | [29]–[32] |
| Unreal Engine 5, Mover + Network Prediction / Networked Physics | Input is "authored" for a fixed simulation tick through `ProduceInput` (API pages: search excerpt only). "player input from several game world frames" may feed one simulation tick. | Clients send inputs for a specific simulation timeframe; the server buffers them. Networked physics has server-side time dilation in 1 % steps (`np2.TimeDilation*`, bounds 0.9 to 1.1) and a client/server tick offset updated every 10 physics ticks. | Not documented. | [31]–[34] |
| Unity Input System | Event-based input is received "on a system-specific thread (which may be Unity's main thread)" and is "picked up once per frame". Polled devices are sampled "in the background at a fixed frequency on a dedicated thread" (on Win32, only XInput gamepads). | n/a (input library) | Every event has a timestamp on the `Time.realtimeSinceStartup` timeline. | [35]–[38] |
| Unity Netcode for Entities | Input is gathered in `GhostInputSystemGroup`, every client frame (partial ticks). | Commands go out "on completion of the client's first partial tick per full tick", with the previous n ticks as redundancy (default 4). | Commands carry the tick. The server reports how long commands wait in its buffer, and the client adjusts its clock to that. | [39]–[40] |
| Photon Fusion 2 (Unity) | `OnInput` "runs at a fixed timestep alongside `FixedUpdateNetwork`". Unity input refreshes in `Update`, so brief inputs must be accumulated per frame. | Once per simulation tick (`OnInput`). | Not documented. | [41] |
| Rocket League (Psyonix) | Not stated. Physics runs at a fixed 120 Hz. | "Client sends input for every physics frame". The server buffers input; an "Upstream Throttle" makes the client run extra or fewer physics frames. | Not stated. | [42]–[43] |
| Quake III Arena (id Tech 3; JKA's ancestor) | OS events are drained per frame on the main thread (`Com_EventLoop`). Commands are built per frame (`CL_CreateNewCommands`). | `CL_SendCmd` is "Called every frame"; packets are throttled by `cl_maxpackets` (15 to 125). | Key events carry the OS message time (`msg.time`). The key-down fraction of each frame is computed from those times ("partial frame summing"). | [44] |
| DOOM 3 (id Tech 4) | `com_asyncInput` (default 0) "sample input from the async thread": a 60 Hz waitable-timer thread builds buffered usercmds, which are read back per tic (`TicCmd`). Default: the main thread. | The multiplayer client builds its usercmds on the main thread (`GetDirectUsercmd`) and sends them per 16 ms tic from `idAsyncClient::RunFrame`, which is called from the main-thread `Frame`. | Not used. | [45] |
| DOOM 3 BFG (id Tech 4.5) | One usercmd is built per frame on the main thread, then copied into every game tic of the frame. The game and draw code runs on a second thread (`com_smp`). | `SendUsercmds` runs after the game thread finishes, "so that prediction data is up to date". | Not used. The source says: "Ideally, the usercmds would be built in another thread so you could still get 60hz control accuracy when the game is running slower." | [46] |
| NVIDIA Reflex (SDK) | The sleep call goes "at the very start of each frame (e.g. before input sampling)". The game's message pump queues input "to be read in the upcoming frame". | n/a | Latency markers per frame. The `INPUT_SAMPLE` marker is deprecated and was removed from Streamline. | [47]–[50] |
| Quake Champions, DOOM Eternal / id Tech 7 | No primary source on input sampling was found. | — | — | — |

### 1.2 Findings by question

Q1, where and on which thread input is sampled:

- Three shipped games say outright that input is processed once per rendered frame: CS2 [13], Overwatch [21] and Quake III [44]. None of the three names the thread. Unreal's CMC [30][31] and Unity [35][36] also handle input per frame.
- In id Tech 4:
  - DOOM 3 has an optional 60 Hz timer thread that builds usercmds (`com_asyncInput`, off by default). Its multiplayer client still builds and sends commands on the main thread [45].
  - DOOM 3 BFG has no input thread, and its source comments say it should have one [46].
- At the library level, input does arrive off the main thread. Sources: SDL3's Windows raw-input thread [71][76], Unity's background polling thread [35], and GameInput's callback worker thread [64].
- No engine in this survey publicly documents a dedicated thread that builds and sends user commands at the tick rate, independent of frames. DOOM 3's optional async input path comes closest, and it covers command building only, not sending.

Q2, command send schedule:

- Per tick: CS2 [12], Overwatch [21], Netcode for Entities [39], Fusion [41], Rocket League [43], Mover/Network Prediction [31].
- Per frame: UE CMC [31], Quake III [44].
- No source in this survey says commands are built or sent on a thread other than the frame or game thread. Most sources do not name the thread. In the open code read (Quake III, DOOM 3, DOOM 3 BFG), commands are sent from the main thread.
- In Netcode for Entities, the send is tied to the first frame that completes a partial tick [39].

Q3, timestamps:

- Used for gameplay:
  - CS2 sub-tick [1]–[11].
  - Overwatch sub-tick shots [21].
  - Quake III key-held fractions from OS message times [44].
- Exposed by input libraries:
  - Unity: every event [38].
  - GameInput: µs per reading [63].
  - SDL3: ns per event. The precision depends on the backend (section 3.3).
- Windows raw input itself carries no timestamp. `RAWINPUTHEADER` has no time field [57]; `GetMessageTime` gives ms [60].

Q4, pitfalls: see section 3 (SDL main-thread rules, SDL's raw-input thread, event-watch threads, one raw-input target window per device class per process, message-only windows, window-drag freezes) and section 2.13 (measured numbers).

---

## 2. Details per source

### 2.1 Counter-Strike 2 (Valve, Source 2)

Sub-tick claim (search excerpt only) [1]: "Sub-tick updates are the heart of Counter-Strike 2. Previously, the server only evaluated the world in discrete time intervals (called ticks). Thanks to Counter-Strike 2's sub-tick update architecture, servers know the exact instant that motion starts, a shot is fired, or a 'nade is thrown. As a result, regardless of tick rate, your moving and shooting will be equally responsive and your grenades will always land the same way."

Command schedule and clock, from Valve's own FAQ [12] (2024-12-05):

- "the client sends a message once per tick containing a user command to the server, and the upstream tick miss rate is the percentage of ticks that occur on the server where the next user command has not arrived from the client."
- "(Counter-Strike 2 uses 64 ticks per second. Deadlock uses 60 ticks per second)"
- "Under absolutely perfect conditions, we would try to adjust our timing such that messages arrived just before they are needed. If they arrive too early, this adds latency and has the exact same affect as an increased ping time. The amount of time that that a message arrives early is called the receive margin in the Source 2 Engine. It's the margin of error we have to absorb random delays, whether those delays are caused inside the computer or gameservrer, or somewhere on the network."
- "The Source2 engine continually adjusts the clock to obtain the desired receive margin. If jitter is present on the network, usually the engine can automatically increase the buffering so that the most delayed packets still arrive on time."

Input processed per frame, from Valve's video-settings FAQ [13] (2024-06-26):

- "V-Sync has one major downside; when the game is sleeping, it is not processing input from keyboards and mice, and those input events are queued up for processing on the next frame instead. This results in higher input latency (the amount of time between an input event and the time you see its effects on-screen)."
- "NVIDIA Reflex is an option on many NVIDIA graphics cards that reduces input latency by inserting a sleep interval before input processing, meaning the game has more time to collect the latest input before rendering the next frame."

Release notes (Steam news feed for app 730):

- [7] 2024-02-28: "Improved behavior when user input does not arrive on the server in time due to packet loss or client frame rate issues". Valve names client frame rate as a cause of late commands.
- [6] 2024-02-15: "Deleted cq_netgraph and cq_netgraph_problem_show_auto. Instead, use cl_hud_telemetry_serverrecvmargin_graph_show."
- [5] 2024-02-06:
  - "The amount of peeker's advantage in the steady state is reduced by 16ms"
  - "Also reduced the frequency of situations that lead to very large peeker's advantage due to excessive command queue depth"
  - "Added cl_ticktiming console command that prints a report breaking down the various sources of latency"
  - "Added an option to buffer server updates and user commands by one or more packets."
- [14] 2024-11-12: "Improved clock synchronization to better handle downstream jitter bursts."
- [2] 2023-06-06: "Releasing movement keys now correctly convey their sub-tick timing."
- [4] 2023-10-17: "Command aliases now leverage subtick accuracy"
- [3] 2023-11-08: "The visual and audio feedback from sub-tick input—such as movement acceleration and muzzle flashes—will now always render on the next frame"
- [10] 2025-07-30: "Fixed a case where movement button changes were ignored while adjusting view angles at very high frame rates"
- [9] 2025-08-02: "Bhopping jump spam clock now starts at the instant the input is registered, rather than then end of the subtick where that command was processed."
- [8] 2025-09-26: "sv_subtick_movement_view_angles will now only send subtick view angles to the server with other subtick events instead of sending them for every frame they change."
- [11] 2026-01-21: "Landing time is now calculated with subtick precision"

SDL in CS2, from the SDL maintainer in issue #8756 [15]:

- 2024-01-03: "FYI, this is a risky change for overall event processing, so the CS2 team is going to test it internally for a while before it goes public."
- 2024-07-30: "CS2 is now using this." This refers to the GetRawInputBuffer / raw-input-thread work in [76][77].
- The reporter (a user, so secondary context) wrote: "I have a Razer Viper 8Khz and when playing CS2, the game gets very laggy on Windows when moving the mouse."

Not stated by Valve: whether any thread other than the frame thread samples input or sends commands, and which clock stamps the sub-tick events.

### 2.2 VALORANT (Riot Games)

"Peeking into VALORANT's Netcode", Matt deWet and David Straily, 2020-07-28 [16]:

- Fixed simulation: "To prevent this, we decouple our simulation updates from game ticks (your render framerate). Regardless of render framerate, clients and servers always update movement, physics, and other related systems with a fixed timestep: exactly 128 times per second."
- "Shown above, a client running at 60 FPS will simulate multiple movement ticks per frame, while a higher frameright client might blend a single simulation update across multiple frames. We simulate slightly into the future (e.g. move #408) as needed to make sure we know exactly where the client will be at frame boundaries."
- Server queue: "Each client sends its input and movement results to the server, which runs its own version of the simulation and sends a correction down to the player if it disagrees with their results. When the server starts receiving data from a client, it establishes a basis between that client's timeline and its own (client A's update #239 maps to server update #400). As each update arrives from a client, the server slots it into the corresponding slot in its queue."
- "The server sets up its basis (and adjusts as needed) to maintain a healthy queue of upcoming moves to execute. As mentioned above, we keep this queue as short as possible to minimize latency but long enough to smooth over the uneven rate at which the updates arrive."
- Buffering: "The duration of buffering is directly dependent on simulation tick rate (and render framerate on clients), because: Frames of movement data are buffered at tick-granularity Moves may arrive mid-frame and need to wait up to a full tick to be queued or processed Processed moves may take an additional frame to render on the client"
- "We run clients and servers running with minimal buffering, targeting one buffered frame of movement data for clients and an average of half a frame of movement data on servers."
- Measured: "running at 144 FPS would bring the total advantage of an enemy peeker down to ~71ms (a 49% reduction)!" and "The difference between winning and losing a gunfight in our experiments often came down to 20-50ms."

"VALORANT's 128-Tick Servers", Brent Randall, 2020-08-31 [17]. This page was read through a summarizing fetch tool; the quote is as that tool returned it: "To give defenders the time they need to react to aggressors, we determined that VALORANT would require 128-tick servers."

Patch notes 3.07 (2021-10-05) [18]:

- "VALORANT has used Raw Input for devices since launch. Enabling “Raw Input Buffer” will adjust which APIs are used for processing Raw Input."
- "Should result in minor performance improvement and identical input latency when used with standard input devices and gaming mice."
- "Major performance improvement when used with 8000hz polling rate mice."

Patch notes 7.12 (2023-12-05) [19]: "Raw Input Buffer Beta tag removed Default value changed from off to on".

"The State of Hit Registration", Kevin Lee (VALORANT Game Systems team), 2020-08-06 [85], added on 2026-12-09 after the report: "The moment you press a key, the input is sent to our input system (subject to a small amount of hardware/operating system latency). Each game frame, the input system will process all the inputs it has received since the previous frame."; "When you fire a shot, that "fire" input is sent to the server alongside a timestamp for what frame in the simulation the shot happened."

Not stated by Riot: which thread reads input and the client send rate. The input is processed once per game frame [85].

### 2.3 Overwatch (Blizzard)

Developer post by Derek Mulder ("gameplay engineer on Overwatch"), 2019-11-05, with an update on 2019-11-07 [21]:

- "Overwatch simulates (or ticks) every 16 milliseconds, or at 62.5Hz. Each tick, we update the players aiming direction based on whatever raw inputs we've received from the mouse hardware since the previous tick."
- "At 1000Hz, this means the mouse movement done between game ticks can be done by as many as 16 discrete mouse movements delivered from the hardware."
- "Looking around will feel the same as it always has, since the final rendered view always took into account any and all raw input messages received from hardware prior to that frame."
- "Subframe aiming only takes place when a mouse button is either going down or up, and only when using primary or secondary fire."
- Update: "Commands and logic still happen on tick boundaries, but for shots that were triggered between tick boundaries we re-position the game state to that sub-tick frame of reference for hit detection (for example, if you fired 8ms before a tick boundary, we rewind both yourself and others backwards in time by an extra 8ms so that everything lines up w/ that point in time)."
- Update: "We do update the players most up to date view/aim direction every rendered frame, but this is cosmetic only relative to the logic update rate. Client framerate doesn't matter for the server, since we never send more than one input per tick to the server."
- Update: "Both with and without this option, Overwatch doesn't directly poll mouse inputs. The mouse hardware sends raw input messages to the game at it's polling rate, and then we process all those messages on every frame."
- Update: "The system is set up polling rate agnostic, and should handle any update rate mouse hardware wants to throw at it, though technically the higher your polling rate, the bigger the CPU cost (though still small)."

Patch notes:

- PTR, 2019-10-23 [20]: "Enabling this option will allow Overwatch to use your mouse's native polling rate when determining exactly where to shoot. Note: There may be a slight performance cost to enabling this option."
- Retail, 2026-09-08 [22]: "Removed the High Precision Mouse Input setting, as the problem it was built to solve has now been addressed through other means. The setting's removal does not change how mouse input functions in-game."

GDC 2017 talks [23][24]: only the GDC Vault overviews could be read. For example [23]: "In this session, Blizzard's Timothy Ford will cover how this networked simulation works, and how it leverages determinism to achieve responsiveness and precision." The talks' content is not available as primary text (section 4). Rocket League's 2018 slides cite this talk next to their "Upstream Throttle" slide [43].

### 2.4 Source engine 1 (Valve, Source SDK 2013)

Valve Developer Community wiki, "Source Multiplayer Networking" (community-editable; 2024 archive) [25]: "The client creates user commands from sampling input devices with the same tick rate that the server is running with. A user command is basically a snapshot of the current keyboard and mouse state. But instead of sending a new packet to the server for each user command, the client sends command packets at a certain rate of packets per second (usually 30). This means two or more user commands are transmitted within the same packet. Clients can increase the command rate with cl_cmdrate."

Source SDK 2013 `src/public/cdll_int.h` at commit 644840e [26]:

```
// This function is called once per tick to create the player CUserCmd (used for prediction/physics simulation of the player)
// Because the mouse can be sampled at greater than the tick interval, there is a separate input_sample_frametime, which
//  specifies how much additional mouse / keyboard simulation to perform.
virtual void			CreateMove (
...
// If the game is running faster than the tick_interval framerate, then we do extra mouse sampling to avoid jittery input
//  This code path is much like the normal move creation code, except no move is created
virtual void			ExtraMouseSample( float frametime, bool active ) = 0;
```

`src/game/client/in_main.cpp` at the same commit [27]: `CInput::CreateMove( int sequence_number, float input_sample_frametime, bool active )` writes `cmd->command_number = sequence_number;` and `cmd->tick_count = gpGlobals->tickcount;`. `ExtraMouseSample` builds a `CUserCmd dummy`.

Valve Developer Community wiki, "Usercmd" (community-editable; 2024 archive) [28]:

- "Usercmds intended for transmission to the server are created when the engine invokes IBaseClientDLL::CreateMove (once per tick). The usercmds created are stored in a circular buffer (CInput::PerUserInput_t::m_pCommands) until the engine invokes IBaseClientDLL::WriteUsercmdDeltaToBuffer to compress and serialize them to the server."
- "Note: IBaseClientDLL::ExtraMouseSample, which can be run by the engine between calls to CreateMove, executes most of the same client code."

The engine side (`CL_Move` and the code that decides when `CreateMove` runs and when packets are sent) is not in the SDK. Its thread is not verifiable from primary sources.

### 2.5 Unreal Engine 5 (Epic Games)

"Low Latency Frame Syncing" [29]:

- "Low-latency frame syncing mode modifies the way thread syncing is performed between the game, rendering and RHI threads, and the GPU, to greatly reduce and control input latency. In previous engine releases, the game thread synced with the rendering thread at the end of the frame. When the r.OneFrameThreadLag CVar is enabled (as the default), this syncing ensures that the game thread does not get more than one whole frame ahead of the rendering thread."
- "In a 30 Hz title with rhi.SyncInterval set to 2, this can lead to a worst case input latency of up to 130 ms."
- "We can accurately control input latency by syncing the start of the game thread frame to an arbitrary point relative to the vsync."
- Mode 2: "Game thread syncs with the swap chain present +/- an offset in milliseconds."
- "This would have a best case input latency of ~66ms (two 30 Hz frames). Increasing rhi.SyncSlackMS to 10 would result in a ~76ms best-case input latency."

"Networked Movement in the Character Movement Component" (updated 2025-12-10) [30]:

- "During its TickComponent function, UCharacterMovementComponent will call PerformMovement to calculate desired acceleration within the world based on what movement mode it is currently using as well as the player's input variables, commonly represented with the control input variables in APlayerController."
- "Similar FSavedMove entries are combined together. The autonomous proxy sends a condensed version of their data to the server with a ServerMove RPC."
- "Autonomous proxy characters call ReplicateMoveToServer during TickComponent instead of calling PerformMovement directly."

"Comparing Mover and Character Movement Component" [31]:

- "With CMC, the owning client sends a combination of inputs and state as a "move" at the client's frame rate. The server receives them and performs the same move immediately."
- "With Mover and Network Prediction, the server and clients simulate on a shared timeline, with clients running predictively ahead of the server by a small amount of time. Clients author inputs for a specific simulation timeframe, and that is all they send to the server. The server buffers these inputs until their simulation time comes."
- "player-provided inputs, such as move input and button presses, must be combined into a single input command for the movement simulation tick rather than immediately affecting the Mover actor's state."
- "Depending on your project settings, you may have player input from several game world frames contributing to a single movement simulation tick."

Console Variables Reference [32]:

- `r.OneFrameThreadLag` 1: "Whether to allow the rendering thread to lag one frame behind the game thread (0: disabled, otherwise enabled)".
- `rhi.SyncSlackMS` 10: "Increases input latency by this many milliseconds, to help performance (trade-off tunable). Gamethread will be kicked off this many milliseconds before the vsync".
- `np2.PredictionAsyncFrameBuffer` 3: "Additional frame offset to be added to the local to server offset used by network prediction".
- `np2.NumRedundantCmds` 3: "(DEPRECATED 5.4, only part of the legacy physics frame offset logic) Number of redundant user cmds to send per frame".
- `np2.TickOffsetUpdateInterval` 10: "How many physics ticks to wait between each tick offset update."
- `np2.TimeDilationAmount` 0.01: "Server-side CVar, Disable TimeDilation by setting to 0. Value is in percent where 0.01 = 1% dilation. Example: 1.0/0.01 = 100, meaning that over the time it usually takes to tick 100 physics steps we will tick 99 or 101 depending on if we dilate up or down."
- `np2.TimeDilationMax` 1.1 and `np2.TimeDilationMin` 0.9.

Mover API (search excerpt only) [33]:

- `IMoverInputProducerInterface::ProduceInput(int32 SimTimeMs, FMoverInputCmdContext& InputCmdResult)` "contributes additions to the input cmd for this simulation frame".
- `EMoverTickPhase::ProduceInput` is "the tick where an input for the next movement step is authored".
- `FMoverStandaloneProduceInputTickFunction` is a "Tick task for producing input before the next movement simulation step".

`UNetworkPhysicsComponent` API (search excerpt only) [34]: `InputsToNetwork_Owner` is "The number of inputs the owning client should send to the server with each RPC, replicated from the server. This is dynamically scaled based on when there are holes in the inputs buffer".

Not found in public Epic documentation: a statement of which thread reads OS input. The engine source is behind an Epic account and was not read.

### 2.6 Unity Input System 1.15

`InputSystem.pollingFrequency` [35]:

- "Input data is gathered from platform APIs either as events or polled periodically."
- "In the former case, where we get input as events, the platform is responsible for monitoring input devices and sending their state changes which the Unity runtime receives and queues as InputEvents. This form of input collection usually happens on a system-specific thread (which may be Unity's main thread) as part of how the Unity player loop operates. In most cases, this means that this form of input will invariably get picked up once per frame."
- "In the latter case, where input has to be explicitly polled from the system, the Unity runtime will periodically sample the state of input devices and send it off as input events. Wherever possible, this happens in the background at a fixed frequency on a dedicated thread."
- "The default polling frequency is at least 60 Hz or what is suitable for the target device."
- "Note that it depends on the platform which devices are polled (if any). On Win32, for example, only XInput gamepads are polled."

"The input events queue" [36]:

- "The incoming events are stored in a queue, and by default are processed each frame."
- "Because a device can cause events at times when the input system can't process them (for example, during the rendering phase of the player loop), these events are placed in an incoming queue, and the input system processes them in batches at frequent intervals."
- "event (d) in the diagram is received from the device by the input system at time 0.012 s, but the time at which your code receives the event callback is at the start of the next frame, at about 0.03 s. It retains its timestamp of 0.012 s".

"Optimize for fixed-timestep or physics-based scenarios" [37]:

- "Because input that occurs during partially elapsed time steps isn't processed until the frame after the time step has fully completed, this has implications for increased input lag in fixed time step mode."
- "To get the minimum possible latency from the Input System and minimize lag, set the input system update mode to Process Events in Dynamic Update."

"Input events" [38]: "time | Timestamp of when the event was generated. This is on the same timeline as Time.realtimeSinceStartup."

The claim that `ProcessEventsInFixedUpdate` assigns events to a fixed-update timeslice by timestamp was seen in a search excerpt only. The API page that was fetched did not contain it.

### 2.7 Unity Netcode for Entities 1.14

"Use the command stream to handle user inputs" [39]:

- "Each client sends a continuous command stream to the server when NetworkStreamConnection is tagged as in-game. This stream includes all user inputs and acknowledgements of the last received snapshot, and is typically one packet per NetworkTime.ServerTick."
- "The CommandSendPacketSystem automatically sends the queued commands on completion of the client's first partial tick per full tick, along with commands from the previous n ticks (where n is defined by ClientTickRate.TargetCommandSlack plus ClientTickRate.NumAdditionalCommandsToSend) as a buffer against packet loss."
- "For example: in tick 10.3, input is gathered and sent to the server as input for tick 10. In tick 10.7, the input has changed but is not sent to the server. In tick 11.2, the input for the full previous tick 10 is sent".
- "with a default value of 4" (redundant commands). Also: "Use the InputEvent type within IInputComponentData inputs to make sure that one-off events ... are synchronized properly with the server and registered exactly once".

"Time synchronization" [40]:

- "To make accurate adjustments, the server tracks how long it keeps commands in a buffer before it uses them. This is sent back to the client and the client adjusts its time so it receives commands just before it needs them."
- "TargetCommandSlack | Specifies the number of simulation ticks the client tries to make sure the commands are received by the server before they are used on the server."

### 2.8 Photon Fusion 2

"Player Input" [41]:

- "Fusion gathers inputs by calling INetworkRunnerCallbacks.OnInput() on the InputAuthority."
- "This happens because Unity's input system refreshes in Update, but OnInput runs at a fixed timestep alongside FixedUpdateNetwork. One Update frame might contain zero, one, or several OnInput calls — so brief inputs need to be accumulated in Update to avoid being missed."
- "Unity resets mouse deltas every Update. Capturing them only in OnInput results in lost precision and "stuttery" rotation".

### 2.9 Rocket League (Psyonix), GDC 2018

GDC Vault page [42]: speaker Jared Cone, Psyonix. Slide text [43], extracted from the PDF's text layer:

- "Fixed tick rate (120hz, 8.33ms)"
- "Rocket League Challenges | Input delay is not an option | Client prediction for rigid-body vehicles | Collision with moving objects | 100% server authoritative"
- "Wait for client input? | Player inputs to server suffer jitter, loss | To compensate, server waits for input before running physics | Not good for rigid-body simulation | Can result in de-sync when hitting moving object"
- "Input Buffer | Client sends input for every physics frame | Client inputs do not arrive at constant rate | Server buffers client input | No need to pause for input | Eliminates some cheats (speed, jitter) | Increases average latency"
- "Input Buffer Requirements | Try to avoid empty buffer (runs physics using previous player input) | Try to avoid large buffer (adds latency)"
- "Upstream Throttle | Server can tell client to run faster or slower | Buffer low? Client runs extra physics frames | Buffer full? Client runs fewer physics frames | Overwatch Gameplay Architecture and Netcode GDCVault.com"
- "Downstream Throttle | Server consumes 0, 1, or 2 inputs per frame | Buffer low? Use 1 input for 2 frames | Buffer full? Consume 2 inputs for 1 frame | Effective but with minor desyncs"
- "Summary | ... Fixed tick rate and client input buffers FTW"

The slides do not say which thread reads input.

### 2.10 id Software engines (GPL source releases)

Quake III Arena, commit dbe4ddb [44]:

- `code/client/cl_input.c`: "argv(2) will be set to the time the event happened, which allows exact control even at low framerates when the down and up events may both get qued at the same time."
- `CL_KeyState`: "Returns the fraction of the frame that the key was down". `IN_KeyDown` comments: "save timestamp for partial frame summing".
- `CL_CreateNewCommands`: "Create a new usercmd_t structure for this frame".
- `CL_SendCmd`: "Called every frame to builds and sends a command packet to the server."
- `CL_ReadyToSendPacket`: `cl_maxpackets` is clamped to 15..125; "the accumulated commands will go out in the next packet".
- `code/client/cl_main.c` `CL_Frame`: `CL_SendCmd();` (line 2047) runs before `SCR_UpdateScreen();` (line 2056).
- `code/qcommon/common.c`: `com_frameTime = Com_EventLoop();`.
- `code/win32/win_main.c`: "save the msg time, because wndprocs don't have access to the timestamp", `g_wv.sysMsgTime = msg.time;`.
- `code/win32/win_glimp.c`: an "SMP acceleration" section with `GLimp_SpawnRenderThread`. This moves the renderer back end to a second thread; input and commands stay on the main thread.

DOOM 3, commit a9c49da [45]:

- `neo/framework/Common.cpp`: `idCVar com_asyncInput( "com_asyncInput", "0", CVAR_BOOL|CVAR_SYSTEM, "sample input from the async thread" );`.
- `idCommonLocal::SingleAsyncTic`: "The system will asyncronously call this function 60 times a second to handle the time-critical functions that we don't want limited to the frame rate: sound mixing / user input generation (conditioned by com_asyncInput) / packet server operation / packet client operation / We are not using thread safe libraries, so any functionality put here must be VERY VERY careful about what it calls."
- In the body: `Sys_EnterCriticalSection();` ... `if ( usercmdGen && com_asyncInput.GetBool() ) { usercmdGen->UsercmdInterrupt(); }`.
- `neo/framework/UsercmdGen.h`: `const int USERCMD_HZ = 60;`. `UsercmdInterrupt` is "Called async at regular intervals." Its body processes "the system mouse events", "the system keyboard events" and joystick, then stores `buffered[(com_ticNumber+1) & (MAX_BUFFERED_USERCMD-1)] = cmd;`.
- `neo/sys/win32/win_main.cpp`: "create an auto-reset event that happens 60 times a second", `CreateWaitableTimer` + `SetWaitableTimer( hTimer, &t, USERCMD_MSEC, ...)`, and an "Async" thread created at `THREAD_ABOVE_NORMAL`.
- `idCommonLocal::Frame` (main thread) calls `idAsyncNetwork::RunFrame();`.
- `neo/framework/async/AsyncClient.cpp` `idAsyncClient::RunFrame`: "generate user commands for the predicted time", `while ( gameTimeResidual + clientPredictTime >= USERCMD_MSEC ) { SendUsercmdsToServer(); ...`. `SendUsercmdsToServer` takes `usercmdGen->GetDirectUsercmd()`. That function reads mouse, keyboard and joystick and builds a usercmd on the calling thread; it does not use the async buffer, which is read through `TicCmd`.

DOOM 3 BFG, commit 1caba19, `neo/framework/common_frame.cpp` [46]:

- `idCVar com_smp( "com_smp", "1", ..., "run the game and draw code in a separate thread" );`.
- Non-SMP path comment: "the GPU will stay idle through command generation for minimal input latency".
- "Prepare usercmds and kick off the game processing in a background thread".
- "Stuff a copy of this userCmd for each game frame we are going to run. Ideally, the usercmds would be built in another thread so you could still get 60hz control accuracy when the game is running slower."
- "Send local usermds to the server. This happens after the game frame has run so that prediction data is up to date."

No primary source on input was found for Quake Champions, DOOM (2016) or DOOM Eternal / id Tech 7.

### 2.11 NVIDIA Reflex

`NvLowLatencyVk.h`, REFLEX repo commit c2522ce [49]:

- `NvLL_VK_Sleep`: "It is recommended to call this function at the very start of each frame (e.g. before input sampling). If there is a need to sleep, due to frame rate limit and/or low latency features for example, this call provides an entry point for the driver to sleep at the optimal point in time to achieve the lowest latency."
- `NvLL_VK_SetLatencyMarker`: "VK_SIMULATION_START must be the first marker sent in a frame, after the frame's Sleep call (if used). VK_INPUT_SAMPLE may be sent to record the moment user input was sampled and should come between VK_SIMULATION_START and VK_SIMULATION_END."

`pclstats.h` at the same commit [50]: `//PCLSTATS_INPUT_SAMPLE = 6, Deprecated`, `PCLSTATS_PC_LATENCY_PING = 8`, `PCLSTATS_CONTROLLER_INPUT_SAMPLE = 13`. A ping thread posts a registered window message every 100 to 300 ms (`minPingInterval = 100`, `maxPingInterval = 300`).

Streamline `docs/ProgrammingGuidePCL.md`, commit 625db07 [48]:

- "PCL = input sampling latency + simulation start to present + present to displayed."
- "Windows messages with ID == sl::PclState::statsWindowMessage are sent to the application periodically. The time this ping message is sent is recorded and is used to measure the latency between the simulated input and the application picking up the input. This is the input sampling latency."
- "Typically, the application's message pump would process keyboard and mouse input messages into a queue to be read in the upcoming frame."
- "eInputSample marker was removed, this was already deprecated and removed in the native Reflex SDK but was never propagated to SL".

Streamline `docs/ProgrammingGuideReflex.md` [47]: "I>S | Input to simulation start latency in average frame times."

The "NVIDIA Reflex SDK Integration Guide.pdf" in the REFLEX repo is stored in Git LFS and was not read.

### 2.12 Microsoft input APIs (non-SDL)

- "Taking Advantage of High-Definition Mouse Movement" [51]: "The advantage to using WM_INPUT is that your game receives raw data from the mouse at the lowest level possible." Also: "Internally, DirectInput creates a second thread to read WM_INPUT data, and using the DirectInput APIs will add more overhead than simply reading WM_INPUT directly."
- GameInput readings [62]:
  - "Retrieving a reading is an extremely fast and lightweight operation—no memory allocations or copies are performed, and the API call is lock-free with no kernel mode transitions."
  - "Games with less complex input needs might simply poll for new input once per frame".
  - "The input stream maintains the last half second of historical readings in its buffer."
- `IGameInputReading::GetTimestamp` [63]: "The microsecond timestamp describing when the input was made."
- GameInput callbacks [64]:
  - "Internally, GameInput serializes the dispatching of callbacks so that only one callback is executed at a time. GameInput guarantees that callbacks are dispatched in chronological order."
  - "Callbacks are dispatched from an internal worker thread in GameInput."

Raw input threading rules are in section 3.4.

### 2.13 Measured latency and cost results found

| Result | Source |
|---|---|
| UE4 parallel rendering, 30 Hz, `rhi.SyncInterval 2`: worst case input latency up to 130 ms. Best case ~66 ms with `r.GTSyncType 2`, ~76 ms with `rhi.SyncSlackMS 10`. | [29] |
| VALORANT: peeker's advantage down to ~71 ms at 144 FPS (−49 %); gunfights often decided by 20–50 ms. | [16] |
| CS2: steady-state peeker's advantage reduced by 16 ms (Feb 2024). | [5] |
| Overwatch: 62.5 Hz tick; at 1000 Hz polling, up to 16 mouse reports per tick. High precision mode has "a small CPU cost overhead". | [21] |
| VALORANT Raw Input Buffer: "identical input latency" with standard mice, "Major performance improvement" with 8000 Hz mice. | [18] |
| SDL3 `GetRawInputBuffer` change: "This is a huge performance improvement for high polling rate mice, like the Razer Viper 8K mouse." A user test in the issue (secondary context): "Before the app was very slow while moving the mouse and FPS were dropping quite a lot. Now it works properly." | [77], [15] |
| SDL raw-input thread: "A nice side effect of this is that we'll get mouse input at the lowest latency possible". This is a statement, not a measurement. | [76] |
| Changing SDL raw input mode used to cost "several ms" (thread start/stop). A later PR found that `RegisterRawInputDevices` itself causes the long delays. | [79], [83] |

No published measurement was found that compares input or commands on a separate thread with input or commands on the frame thread in a shipped game.

---

## 3. SDL and OS constraints

### 3.1 SDL3 main-thread rules (tag release-3.4.20)

`SDL_events.h` [65]:

- `SDL_PumpEvents`: "\threadsafety This function should only be called on the main thread." Also: "Without calls to SDL_PumpEvents() no events would ever be placed on the queue."
- `SDL_PollEvent`: "As this function may implicitly call SDL_PumpEvents(), you can only call this function in the thread that initialized the video subsystem." Also: "\threadsafety This function should only be called on the main thread." The same rules apply to `SDL_WaitEventTimeout`.
- `SDL_PeepEvents`: "\threadsafety It is safe to call this function from any thread." Also: "You may have to call SDL_PumpEvents() before calling this function. Otherwise, the events may not be ready to be filtered when you call SDL_PeepEvents()."
- `SDL_PushEvent`: "\threadsafety It is safe to call this function from any thread."

`SDL_init.h` [68], `SDL_IsMainThread`: "On Apple platforms, the main thread is the thread that runs your program's main() entry point. On other platforms, the main thread is the one that calls SDL_Init(SDL_INIT_VIDEO)". `SDL_RunOnMainThread`: "If this is called on another thread, this callback is queued for execution on the main thread during event processing."

Main-thread-only functions in other headers:

- `SDL_video.h` [69]: 115 functions are marked "should only be called on the main thread", including `SDL_GL_MakeCurrent` and `SDL_GL_SwapWindow`.
- `SDL_mouse.h` [66]: 24. Among them are `SDL_GetRelativeMouseState` and `SDL_SetWindowRelativeMouseMode`.
- `SDL_keyboard.h` [67]: 14.

`SDL_GetKeyboardState` is marked safe from any thread, with this caveat [67]: "Note that this function is "thread safe," in that calling it from two threads at once will return the same array and that it won't be reallocated or free'd without warning, as more events arrive, the contents of this array may change without warning or any sort of thread synchronization. For apps that need precision, it is better to use the key events in the SDL event queue."

`SDL_GetRelativeMouseState` [66]: "This function returns the cached synchronous state as SDL understands it from the last pump of the event queue." Also: "useful for reducing overhead by processing relative mouse inputs in one go per-frame instead of individually per-event, at the expense of losing the order between events within the frame".

`SDL_GetTicksNS` and `SDL_GetPerformanceCounter`: "It is safe to call this function from any thread." [70]

### 3.2 Event filters and watches: which thread

`SDL_SetEventFilter` [65]: "**WARNING**: Be very careful of what you do in the event filter function, as it may run in a different thread! The exception is handling of SDL_EVENT_WINDOW_EXPOSED, which is guaranteed to be sent from the OS on the main thread".

`SDL_AddEventWatch` [65]: "**WARNING**: Be very careful of what you do in the event filter function, as it may run in a different thread!" Also: "the callback is called for events posted by the user through SDL_PushEvent(), but not ... for events posted by the user through SDL_PeepEvents()."

Mechanism, from `src/events/SDL_events.c` [74]: `SDL_PushEvent` calls `SDL_CallEventWatchers(event)` and then `SDL_PeepEvents(event, 1, SDL_ADDEVENT, 0, 0)`. The watchers therefore run synchronously on whichever thread pushes the event. For raw mouse input on Windows, that is the SDL raw-input thread (3.3).

SDL wiki, "AppFreezeDuringDrag" [84]:

- "On some operating systems (notably Windows, but others as well), your call into SDL_PollEvent, SDL_WaitEvent, SDL_WaitEventTimeout, or SDL_PumpEvents may block during resizing or dragging. This means these functions will not return and yield control to your code, until the OS is done with this operation, so new frames of video won't render, and other tasks, like game logic and multiplayer network upkeep, will not have a chance to run."
- It names `SDL_AddEventWatch` (for `SDL_EVENT_WINDOW_EXPOSED`) and the `SDL_main.h` callbacks as the ways to still get called.

### 3.3 SDL3's Windows raw-input thread

From `src/video/windows/SDL_windowsrawinput.c` [71]:

- `WIN_RawInputThread` calls `SDL_SYS_SetupThread("SDLRawInput")`.
- It creates `CreateWindowEx(0, TEXT("Message"), NULL, 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, NULL, NULL)`.
- It registers the mouse (`USB_USAGE_GENERIC_MOUSE`, `dwFlags = 0`) and optionally the keyboard, with `hwndTarget = window`.
- Then: "Make sure we get events as soon as possible", `SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);`.
- Loop: "The high-order word of GetQueueStatus() will let us know if there's currently raw input to be processed. If there isn't, then we'll wait for new data to arrive with MsgWaitForMultipleObjects()."
- Each wakeup calls `WIN_PollRawInput(_this, poll_start)`, with `Uint64 usb_8khz_interval = SDL_US_TO_NS(125);`.

When it runs:

- `src/video/windows/SDL_windowsmouse.c`: `WIN_SetRelativeMouseMode(bool enabled) { return WIN_SetRawMouseEnabled(SDL_GetVideoDevice(), enabled); }`. The thread therefore exists while relative mouse mode is on.
- It also runs for the keyboard when `SDL_HINT_WINDOWS_RAW_KEYBOARD` is "1" [70]: "\"0\": The Windows message loop is used for keyboard events. (default) / \"1\": Low latency raw keyboard events are used."
- In 3.4.20, changing the mode tears the thread down and recreates it (`CleanupRawInputThreadData` then `CreateThread`). Commit 43e90c7 [79] (2026-03-17) and PR #15239 [83] change this on the main branch; the 3.4.20 code read here predates them.

Event timestamps from that thread, `WIN_PollRawInput` in `src/video/windows/SDL_windowsevents.c` [72]:

- `count = GetRawInputBuffer(input, &size, sizeof(RAWINPUTHEADER)); poll_finish = SDL_GetTicksNS();`.
- Mouse reports are spread over the poll interval: `Uint64 time = poll_finish - (delta * (mouse_total - mouse_index)) / mouse_total;`.
- Keyboard reports use `poll_finish`.
- `WIN_HandleRawMouseInput` sends both motion (`SDL_SendMouseMotion`) and buttons (`SDL_SendMouseButton`). The wheel is excluded: "We don't handle RI_MOUSE_WHEEL and RI_MOUSE_HWHEEL here because some input devices have inverted wheel direction in raw mode."

Why the thread exists, commit 31851a5 (2024-01-03) [76]: "It turns out that when you enable raw input and then process Windows messages, you'll get the currently pending input in GetRawInputBuffer(), and you'll get any new input that occurs while processing messages as WM_INPUT. The fix for this is to create a dedicated thread to handle raw input and only use GetRawInputBuffer() in that thread. A nice side effect of this is that we'll get mouse input at the lowest latency possible, but raw mouse events will now occur on a separate thread, outside of the normal event loop processing."

Issue #8841 (2024-01-14) [80] proposed a "dedicated `WM_INPUT` thread" with a `HWND_MESSAGE` window and a QPC timestamp at arrival. The maintainer answered: "This was implemented in https://github.com/libsdl-org/SDL/commit/31851a50d2e30efa1a3c74ae83592d6a29ffc5b7." and "It's actually more efficient with high data rate mice. It also blocks until there are events, so it combines the best of both worlds."

Known problems:

- Commit a9a51ce (2024-06-03) [78], "Disable raw keyboard input by default": "It interferes with keyboard hooks and most applications don't expect key events coming from another thread".
- Issue #9409 [81] (2024-03-31) reported busy looping, fixed in d99b732f0, and raw keyboard input breaking the low-level keyboard hook. A user (secondary context) wrote: "in SDL3 with `SDL_SetRelativeMouseMode(SDL_TRUE)` or `SDL_HINT_WINDOWS_RAW_KEYBOARD` set to `1` (default) this no longer works."
- Issue #11336 [82] (open): "because raw input processing for keyboards are placed on the same thread as mice, it is disabled by default to preempt edge cases due to being asynchronous from the main thread."

Other SDL input paths and their timestamps:

- Window messages on the main thread [72]: `WIN_GetEventTimestamp` turns `msg.time` (ms, via `WIN_SetMessageTick(msg.time)`) into SDL ns time with an offset. When the message tick is not valid it returns 0, and `SDL_PushEvent` then stamps `SDL_GetTicksNS()`.
- GameInput, when `SDL_HINT_WINDOWS_GAMEINPUT` is "1" (default "0") [70]: polled from `WIN_PumpEvents`, on the main thread (`if (_this->internal->gameinput_context) { WIN_UpdateGameInput(_this); }`). Timestamps come from `reading->GetTimestamp()` (µs) plus an offset [73].
- Joysticks on Windows [70]: `SDL_HINT_JOYSTICK_THREAD`, "\"1\": A separate thread is used for handling raw input messages. (default)".
- Linux, read in source [75]:
  - Wayland and X11 read input inside `Wayland_PumpEvents` and `X11_PumpEvents`, on the main thread. No input thread was found; the only threads created there are for cursors and libdecor.
  - Wayland uses `highres_timestamp_ns` when the compositor provides it, and otherwise the protocol's ms time (`Wayland_EventTimestampMSToNS`).
  - X11 converts the X server's ms time (`X11_GetEventTimestamp`).
- Every SDL event [65]: `Uint64 timestamp; /**< In nanoseconds, populated using SDL_GetTicksNS() */`.

### 3.4 Windows raw input and message queues (Microsoft documentation)

- Message queues are per thread [59]: "The system maintains a single system message queue and one thread-specific message queue for each GUI thread." Input is posted "to the message queue of the thread that created the destination window. A thread's message queue receives all mouse and keyboard messages for the windows created by the thread."
- Target window [52] (`RAWINPUTDEVICE.hwndTarget`): "A handle to the target window. If NULL, raw input events follow the keyboard focus to ensure only the focused application window receives the events." `RIDEV_INPUTSINK`: "If set, this enables the caller to receive the input even when the caller is not in the foreground. Note that hwndTarget must be specified."
- One registration per process [53] (`RegisterRawInputDevices`): "Only one window per raw input device class may be registered to receive raw input within a process (the window passed in the last call to RegisterRawInputDevices). Because of this, RegisterRawInputDevices should not be used from a library, as it may interfere with any raw input processing logic already present in applications that load it." Consequence for SDL: SDL's raw-input thread registers the mouse class for the process while relative mode is on (3.3).
- `GetRawInputBuffer` [54]: "Performs a buffered read of the raw input messages data found in the calling thread's message queue." Also: "If all raw input messages have been successfully read from message queue then QS_RAWINPUT flag is cleared from the calling thread's message queue status." SDL issue #9409 found a case where that flag was not cleared [81].
- About Raw Input [55]: "Buffered method reads an array of RAWINPUT structures at a time and is useful for high-frequency devices such as mice at 1000Hz, where multiple events may accumulate between message loop iterations."
- `WM_INPUT` [56]: "Sent to the window that is getting raw input."
- No timestamp in the data [57] (`RAWINPUTHEADER`): the members are `dwType`, `dwSize`, `hDevice`, `wParam`.
- `GetMessageTime` [60]: "the elapsed time, in milliseconds, from the time the system was started to the time the message was created (that is, placed in the thread's message queue)."
- Message-only windows [58]: "A message-only window enables you to send and receive messages. It is not visible, has no z-order, cannot be enumerated, and does not receive broadcast messages. The window simply dispatches messages." Also: "To create a message-only window, specify the HWND_MESSAGE constant in the hWndParent parameter of the CreateWindowEx function."
- High-resolution timer [61] (`CreateWaitableTimerExW`, relevant to timer-driven threads such as DOOM 3's): "CREATE_WAITABLE_TIMER_HIGH_RESOLUTION ... Creates a high resolution timer. Use this value for time-critical situations when short expiration delays on the order of a few milliseconds are unacceptable. This value is supported in Windows 10, version 1803, and later."

---

## 4. What is unverified

1. Overwatch GDC 2017 talks [23][24]. The content (command frames, client clock adjustment, input buffering) is available only as video and secondary transcripts. Nothing from them is used here beyond the GDC overview text and Rocket League's slide citing the talk.
2. CS2 product page [1]: quoted from a search excerpt only. The page renders client-side and its text was not fetched.
3. CS2 internals: which thread samples input, which clock stamps sub-tick events, and whether commands are ever sent outside the frame loop. Valve says nothing on these points. The facts used are the FAQ [12][13], the release notes [2]–[11][14], and the SDL maintainer's statement [15].
4. VALORANT: which thread reads input, and the client command send rate. The APIs behind "Raw Input Buffer" are not named by Riot; the SDL issue reporter says GetRawInputBuffer (secondary context [15]).
5. Source engine 1: the engine-side `CL_Move` (when `CreateMove` and `ExtraMouseSample` are called, and from which thread) is closed source. The "once per tick" wording comes from the SDK header [26] and the community-editable wiki [28].
6. Unreal Engine:
   - Which thread reads OS input: not stated in the public docs read.
   - Mover `ProduceInput` and `EMoverTickPhase` [33], and `UNetworkPhysicsComponent` [34]: search excerpt only, because the API pages render client-side.
   - Engine source requires an Epic account and was not read.
7. Unity `ProcessEventsInFixedUpdate` timeslicing by timestamp: search excerpt only.
8. Rocket League: the in-game input buffer modes (Legacy, STS, CSTS) appear only in community pages and were not used.
9. Quake Champions, DOOM (2016) and DOOM Eternal / id Tech 7: no primary source on input sampling or command threads was found.
10. NVIDIA "Reflex SDK Integration Guide.pdf": stored in Git LFS and not read. Only the headers [49][50] and the Streamline docs [47][48] were used.
11. The 3.4.20 SDL raw-input code was read. Later main-branch changes [79][83] were read only through their commit message and PR text, not their code.
12. No source measured a shipped game's command-send timing with input or commands on a separate thread versus on the frame thread.

---

## 5. Sources

Counter-Strike 2 / Valve

1. Valve, "Counter-Strike 2" (Limited Test announcement page), https://www.counter-strike.net/cs2 , 2023-03-22. Search excerpt only.
2. Valve, "Release Notes for 6/6/2023", https://steamstore-a.akamaihd.net/news/externalpost/steam_community_announcements/5151601211245593238 , 2023-06-06.
3. Valve, "Release Notes for 11/8/2023", https://steamstore-a.akamaihd.net/news/externalpost/steam_community_announcements/5302486387996463019 , 2023-11-09.
4. Valve, "Release Notes for 10/17/2023", https://steamstore-a.akamaihd.net/news/externalpost/steam_community_announcements/5218041989037110376 , 2023-10-18.
5. Valve, "Release Notes for 2/6/2024", https://steamstore-a.akamaihd.net/news/externalpost/steam_community_announcements/5589599109259623924 , 2024-02-07.
6. Valve, "Release Notes for 2/15/2024", https://steamstore-a.akamaihd.net/news/externalpost/steam_community_announcements/8033928544494328936 , 2024-02-16.
7. Valve, "Release Notes for 2/28/2024", https://steamstore-a.akamaihd.net/news/externalpost/steam_community_announcements/5688680204367902811 , 2024-02-28.
8. Valve, "Counter-Strike 2 Update", https://steamstore-a.akamaihd.net/news/externalpost/steam_community_announcements/1811772772259703 , 2025-09-26.
9. Valve, "Counter-Strike 2 Update", https://steamstore-a.akamaihd.net/news/externalpost/steam_community_announcements/1806698490728902 , 2025-08-02.
10. Valve, "Counter-Strike 2 Update", https://steamstore-a.akamaihd.net/news/externalpost/steam_community_announcements/1806698490631712 , 2025-07-30.
11. Valve, "Counter-Strike 2 Update", https://steamstore-a.akamaihd.net/news/externalpost/steam_community_announcements/1822556746157780 , 2026-01-21.
12. Valve, Steam Support FAQ "Source2 Telemetry HUD", https://help.steampowered.com/en/faqs/view/5E6F-5B36-5485-F6B9 , FAQ timestamp 2024-12-05.
13. Valve, Steam Support FAQ "CS2 - Video Settings Recommendations", https://help.steampowered.com/en/faqs/view/418E-7A04-B0DA-9032 , FAQ timestamp 2024-06-26.
14. Valve, "Counter-Strike 2 Update", https://steamstore-a.akamaihd.net/news/externalpost/steam_community_announcements/6148070194801765962 , 2024-11-12.
15. libsdl-org/SDL issue #8756, "Mice with high polling rate causes significant lag on Windows", https://github.com/libsdl-org/SDL/issues/8756 , opened 2023-12-28. Statements by the SDL maintainer (slouken) on 2024-01-03 and 2024-07-30; the other comments are user reports.

VALORANT / Riot Games

16. Matt deWet, David Straily (Riot Games), "Peeking into VALORANT's Netcode", https://www.riotgames.com/en/news/peeking-valorants-netcode (redirected from technology.riotgames.com), 2020-07-28.
17. Brent Randall (Riot Games), "VALORANT's 128-Tick Servers", https://www.riotgames.com/en/news/valorants-128-tick-servers , 2020-08-31. Read through a summarizing fetch tool.
18. Riot Games, "VALORANT Patch Notes 3.07", https://playvalorant.com/en-us/news/game-updates/valorant-patch-notes-3-07/ , 2021-10-05.
19. Riot Games, "VALORANT Patch Notes 7.12", https://playvalorant.com/en-us/news/game-updates/valorant-patch-notes-7-12/ , 2023-12-05.

Overwatch / Blizzard

20. Blizzard, "Overwatch PTR Patch Notes – October 23, 2019", https://overwatch.blizzard.com/en-us/news/patch-notes/ptr/2019/10/ , 2019-10-23.
21. Derek Mulder (Blizzard, Overwatch gameplay engineer), "New Feature – High Precision Mouse Input (Gameplay Option)", https://us.forums.blizzard.com/en/overwatch/t/new-feature-%E2%80%93-high-precision-mouse-input-gameplay-option/422094 , 2019-11-05 (post 1) and 2019-11-07 (post 130).
22. Blizzard, "Overwatch Retail Patch Notes – September 8, 2026", https://overwatch.blizzard.com/en-us/news/patch-notes/live/2026/09/ , 2026-09-08.
23. Timothy Ford (Blizzard), "'Overwatch' Gameplay Architecture and Netcode", GDC 2017, https://www.gdcvault.com/play/1024001/-Overwatch-Gameplay-Architecture-and (overview only).
24. Dan Reed (Blizzard), "Networking Scripted Weapons and Abilities in 'Overwatch'", GDC 2017, https://www.gdcvault.com/play/1024041/Networking-Scripted-Weapons-and-Abilities (overview only).

Source engine 1

25. Valve Developer Community (community-editable wiki), "Source Multiplayer Networking", https://developer.valvesoftware.com/wiki/Source_Multiplayer_Networking , read via https://web.archive.org/web/2024id_/https://developer.valvesoftware.com/wiki/Source_Multiplayer_Networking .
26. Valve, Source SDK 2013, `src/public/cdll_int.h`, commit 644840ecd3e214df4f40955fa868b087074cbcd7, https://github.com/ValveSoftware/source-sdk-2013/blob/644840ecd3e214df4f40955fa868b087074cbcd7/src/public/cdll_int.h .
27. Valve, Source SDK 2013, `src/game/client/in_main.cpp` and `src/game/client/cdll_client_int.cpp`, same commit, https://github.com/ValveSoftware/source-sdk-2013/blob/644840ecd3e214df4f40955fa868b087074cbcd7/src/game/client/in_main.cpp .
28. Valve Developer Community (community-editable wiki), "Usercmd", https://developer.valvesoftware.com/wiki/Usercmd , read via the 2024 web.archive.org snapshot.

Unreal Engine / Epic Games

29. Epic Games, "Low Latency Frame Syncing", https://dev.epicgames.com/documentation/en-us/unreal-engine/low-latency-frame-syncing-in-unreal-engine , revision updated 2025-03-25.
30. Epic Games, "Networked Movement in the Character Movement Component", https://dev.epicgames.com/documentation/en-us/unreal-engine/understanding-networked-movement-in-the-character-movement-component-for-unreal-engine , updated 2025-12-10.
31. Epic Games, "Comparing Mover and Character Movement Component", https://dev.epicgames.com/documentation/en-us/unreal-engine/comparing-mover-and-character-movement-component-in-unreal-engine , updated 2025-03-24.
32. Epic Games, "Console Variables Reference", https://dev.epicgames.com/documentation/en-us/unreal-engine/unreal-engine-console-variables-reference , updated 2025-03-24.
33. Epic Games, Mover API: https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Plugins/Mover/IMoverInputProducerInterface and https://dev.epicgames.com/documentation/unreal-engine/API/Plugins/Mover/EMoverTickPhase . Search excerpt only.
34. Epic Games, `UNetworkPhysicsComponent` API, https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/Engine/UNetworkPhysicsComponent . Search excerpt only.
(Epic guide pages 29–32 were read through the site's `community/api/documentation/document.json?path=...` endpoint, which returns the same page content as JSON.)

Unity / Photon

35. Unity, Input System 1.15, `InputSystem` class API (`pollingFrequency`), https://docs.unity3d.com/Packages/com.unity.inputsystem@1.15/api/UnityEngine.InputSystem.InputSystem.html .
36. Unity, Input System 1.15, "The input events queue", https://docs.unity3d.com/Packages/com.unity.inputsystem@1.15/manual/timing-input-events-queue.html .
37. Unity, Input System 1.15, "Optimize for fixed-timestep or physics-based scenarios", https://docs.unity3d.com/Packages/com.unity.inputsystem@1.15/manual/timing-optimize-fixed-update.html .
38. Unity, Input System 1.15, "Input events", https://docs.unity3d.com/Packages/com.unity.inputsystem@1.15/manual/Events.html .
39. Unity, Netcode for Entities 1.14, "Use the command stream to handle user inputs", https://docs.unity3d.com/Packages/com.unity.netcode@1.14/manual/command-stream.html .
40. Unity, Netcode for Entities 1.14, "Time synchronization", https://docs.unity3d.com/Packages/com.unity.netcode@1.14/manual/time-synchronization.html .
41. Photon (Exit Games), Fusion 2, "Player Input - OnInput & INetworkInput", https://doc.photonengine.com/fusion/current/manual/data-transfer/player-input .

Rocket League / Psyonix

42. Jared Cone (Psyonix), "It IS Rocket Science! The Physics of 'Rocket League' Detailed", GDC 2018, https://www.gdcvault.com/play/1024972/It-IS-Rocket-Science-The .
43. Jared Cone (Psyonix), slides of the same talk, https://media.gdcvault.com/gdc2018/presentations/Cone_Jared_It_Is_Rocket.pdf , 2018. Text read from the PDF's text layer.

id Software

44. id Software, Quake III Arena GPL source, commit dbe4ddb10315479fc00086f08e25d968b4b43c49: `code/client/cl_input.c`, `code/client/cl_main.c`, `code/qcommon/common.c`, `code/win32/win_main.c`, `code/win32/win_glimp.c`. https://github.com/id-Software/Quake-III-Arena/tree/dbe4ddb10315479fc00086f08e25d968b4b43c49 .
45. id Software, DOOM 3 GPL source, commit a9c49da5afb18201d31e3f0a429a037e56ce2b9a: `neo/framework/Common.cpp`, `neo/framework/UsercmdGen.h`, `neo/framework/UsercmdGen.cpp`, `neo/sys/win32/win_main.cpp`, `neo/framework/async/AsyncClient.cpp`. https://github.com/id-Software/DOOM-3/tree/a9c49da5afb18201d31e3f0a429a037e56ce2b9a .
46. id Software, DOOM 3 BFG Edition GPL source, commit 1caba1979589971b5ed44e315d9ead30b278d8b4, `neo/framework/common_frame.cpp`. https://github.com/id-Software/DOOM-3-BFG/blob/1caba1979589971b5ed44e315d9ead30b278d8b4/neo/framework/common_frame.cpp .

NVIDIA

47. NVIDIA, Streamline `docs/ProgrammingGuideReflex.md` (version 2.14.16), commit 625db07d4bca5abc67d781c42af7e7fb0761f1b6, https://github.com/NVIDIA-RTX/Streamline/blob/625db07d4bca5abc67d781c42af7e7fb0761f1b6/docs/ProgrammingGuideReflex.md .
48. NVIDIA, Streamline `docs/ProgrammingGuidePCL.md`, same commit, https://github.com/NVIDIA-RTX/Streamline/blob/625db07d4bca5abc67d781c42af7e7fb0761f1b6/docs/ProgrammingGuidePCL.md .
49. NVIDIA, REFLEX `Reflex_Vulkan/inc/NvLowLatencyVk.h`, commit c2522cee75be7a952ab29281c4cf6d978c5e2e0e, https://github.com/NVIDIA-RTX/REFLEX/blob/c2522cee75be7a952ab29281c4cf6d978c5e2e0e/Reflex_Vulkan/inc/NvLowLatencyVk.h .
50. NVIDIA, REFLEX `Reflex_Stats/pclstats.h`, same commit, https://github.com/NVIDIA-RTX/REFLEX/blob/c2522cee75be7a952ab29281c4cf6d978c5e2e0e/Reflex_Stats/pclstats.h .

Microsoft

51. Microsoft, "Taking Advantage of High-Definition Mouse Movement", https://learn.microsoft.com/en-us/windows/win32/dxtecharts/taking-advantage-of-high-dpi-mouse-movement .
52. Microsoft, "RAWINPUTDEVICE structure (winuser.h)", https://learn.microsoft.com/en-us/windows/win32/api/winuser/ns-winuser-rawinputdevice .
53. Microsoft, "RegisterRawInputDevices function (winuser.h)", https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-registerrawinputdevices .
54. Microsoft, "GetRawInputBuffer function (winuser.h)", https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getrawinputbuffer .
55. Microsoft, "About Raw Input", https://learn.microsoft.com/en-us/windows/win32/inputdev/about-raw-input .
56. Microsoft, "WM_INPUT message", https://learn.microsoft.com/en-us/windows/win32/inputdev/wm-input .
57. Microsoft, "RAWINPUTHEADER structure (winuser.h)", https://learn.microsoft.com/en-us/windows/win32/api/winuser/ns-winuser-rawinputheader .
58. Microsoft, "Window Features" (Message-Only Windows), https://learn.microsoft.com/en-us/windows/win32/winmsg/window-features .
59. Microsoft, "About Messages and Message Queues", https://learn.microsoft.com/en-us/windows/win32/winmsg/about-messages-and-message-queues .
60. Microsoft, "GetMessageTime function (winuser.h)", https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getmessagetime .
61. Microsoft, "CreateWaitableTimerExW function (synchapi.h)", https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-createwaitabletimerexw .
62. Microsoft GDK, "GameInput readings", https://learn.microsoft.com/en-us/gaming/gdk/docs/features/common/input/overviews/input-readings (archived page; points to docs.xbox.com).
63. Microsoft GDK, "IGameInputReading::GetTimestamp", https://learn.microsoft.com/en-us/gaming/gdk/docs/reference/input/gameinput/interfaces/igameinputreading/methods/igameinputreading_gettimestamp .
64. Microsoft GDK, "GameInput callbacks", https://learn.microsoft.com/en-us/gaming/gdk/docs/features/common/input/advanced/input-callbacks .

SDL (tag release-3.4.20 unless noted; base URL https://github.com/libsdl-org/SDL/blob/release-3.4.20/)

65. `include/SDL3/SDL_events.h` (`SDL_PumpEvents`, `SDL_PollEvent`, `SDL_WaitEventTimeout`, `SDL_PeepEvents`, `SDL_PushEvent`, `SDL_SetEventFilter`, `SDL_AddEventWatch`, event `timestamp` field).
66. `include/SDL3/SDL_mouse.h` (`SDL_GetRelativeMouseState`, `SDL_GetMouseState`, `SDL_SetWindowRelativeMouseMode`).
67. `include/SDL3/SDL_keyboard.h` (`SDL_GetKeyboardState`).
68. `include/SDL3/SDL_init.h` (`SDL_IsMainThread`, `SDL_RunOnMainThread`).
69. `include/SDL3/SDL_video.h` (`SDL_GL_MakeCurrent`, `SDL_GL_SwapWindow`, main-thread markings).
70. `include/SDL3/SDL_hints.h` (`SDL_HINT_WINDOWS_RAW_KEYBOARD`, `SDL_HINT_WINDOWS_GAMEINPUT`, `SDL_HINT_JOYSTICK_THREAD`) and `include/SDL3/SDL_timer.h` (`SDL_GetTicksNS`, `SDL_GetPerformanceCounter`).
71. `src/video/windows/SDL_windowsrawinput.c` (raw-input thread) and `src/video/windows/SDL_windowsmouse.c` (`WIN_SetRelativeMouseMode`).
72. `src/video/windows/SDL_windowsevents.c` (`WIN_PollRawInput`, `WIN_HandleRawMouseInput`, `WIN_GetEventTimestamp`, `WIN_PumpEvents`).
73. `src/video/windows/SDL_windowsgameinput.cpp` (GameInput timestamps).
74. `src/events/SDL_events.c` (`SDL_PushEvent`, `SDL_CallEventWatchers`).
75. `src/video/wayland/SDL_waylandevents.c`, `src/video/x11/SDL_x11events.c` (pump functions, timestamps).
76. SDL commit 31851a50d2e30efa1a3c74ae83592d6a29ffc5b7, Sam Lantinga, "Fixed dropping raw input because of mixing GetRawInputBuffer() and WM_INPUT handling", 2024-01-03, https://github.com/libsdl-org/SDL/commit/31851a50d2e30efa1a3c74ae83592d6a29ffc5b7 .
77. SDL commit 8fe4a45edf7fcba60b15e44132d701a5afd1e70c, Sam Lantinga, "Use GetRawInputBuffer() instead processing raw input one at a time", 2024-01-02, https://github.com/libsdl-org/SDL/commit/8fe4a45edf7fcba60b15e44132d701a5afd1e70c .
78. SDL commit a9a51cebde21fb198abc661f1d57f48d40eb2327, Sam Lantinga, "Disable raw keyboard input by default", 2024-06-03, https://github.com/libsdl-org/SDL/commit/a9a51cebde21fb198abc661f1d57f48d40eb2327 .
79. SDL commit 43e90c7b1cc73745657d607f685ccabf7ca21e47, Sam Lantinga, "Make changing raw input mode on Windows a very fast operation", 2026-03-17, https://github.com/libsdl-org/SDL/commit/43e90c7b1cc73745657d607f685ccabf7ca21e47 .
80. SDL issue #8841, "dedicated `WM_INPUT` thread using `GetMessage()`", 2024-01-14, https://github.com/libsdl-org/SDL/issues/8841 .
81. SDL issue #9409, "Raw input related issues", 2024-03-31 (open), https://github.com/libsdl-org/SDL/issues/9409 .
82. SDL issue #11336, "Windows: handle rawkeyboard on the main thread, and use rawkeyboard by default", 2024-10-26 (open), https://github.com/libsdl-org/SDL/issues/11336 .
83. SDL pull request #15239, "Improve Windows raw input thread handling", 2026-03-20 (merged 2026-03-23), https://github.com/libsdl-org/SDL/pull/15239 .
84. SDL Wiki, "Why does my app freeze while the window is being resized or dragged/moved?" (AppFreezeDuringDrag), https://wiki.libsdl.org/SDL3/AppFreezeDuringDrag .
85. Kevin Lee (Riot Games), "The State of Hit Registration", https://playvalorant.com/en-gb/news/dev/the-state-of-hit-registration/ , 2020-08-06 (added on 2026-12-09).
