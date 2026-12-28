# What this branch changes compared with OpenJK

Last update: 28 December 2026. ModernJK compared with OpenJK `master` at `260c59c29`. The multiplayer (`src/codemp/` and the shared code it uses), and the single-player games of Jedi Academy and Jedi Outcast where a section says so: the sound (sections 33 to 36 and 38), the seed of the random numbers (section 37), the platform layer, the video rows and the picture's output stage (sections 40 to 42), the keys, the input and the menus (sections 43, 44 and 47), the main loop's wait (section 45), the gamepad (section 46), the collision and the models (sections 61 to 67), the blends from the pose they leave (section 70), your player and the bodies drawn and posed (sections 73 and 74), the animated models' code written once (sections 75 to 82), the engines' memory (section 83), the games under the sanitizers (section 84), the logs (section 86), the frame counter (section 87), the graph of the processor's and the graphics card's time (section 88).

This page lists every change of the branch, with its reason and what it gives. The work follows the goals stated in the [README](README.md): no loss of precision, no compatibility constraint, as few network settings as possible, a netcode other JKA forks can reuse, Windows and Linux. The measurements in full, and the history of each change, are in the step documents of [progress/](progress/README.md).

## How to read this page

- The **summary** is written for players: what changes in plain words, then the delays before and now, in milliseconds.
- Then **one section per change**, always in the same order: **Before** (OpenJK as it is), **Now** (this branch), **Why**, **Gain** (with its cost when there is one). Each section ends with **Technical details**, folded: the same before and now for readers who know the engine, with the file names. There is no code on this page.
- A number is **measured** when it comes from a statistics command in game (`netstats`, `svnetstats`, `predictmiss`, section 27) or from a benchmark. It is **computed** when it is derived from the rates and not measured; the page says which. The "test server" is a Linux dedicated server with one virtual core, played over the Internet at a ping of about 20 ms; the "local server" runs on the player's machine.
- "Before" is OpenJK. Where OpenJK's default differs from the base game's (the server rate: 40 frames per second in OpenJK, 20 in the base game 1.01), both are given: 20 is the rate the game was tuned on, and the reference of this work.

## Summary

### In short

1. **The server runs and sends 100 times a second**, where the base game ran 20 times and OpenJK runs 40 by default. The client sends 100 times a second too.
2. **The rules of the game still run 20 times a second**: saber, force powers, weapons, damage, doors and lifts decide as on a server at `sv_fps 20`; the game is shown and controlled with less delay. The saber's blade is placed from its animation at every tick, without a 20 Hz server's lag of 50 to 90 ms (section [54](#54-the-sabers-path-from-the-animation-at-every-tick-the-players-order-gone)).
3. **The other players are drawn 7 to 11 ms behind the newest news from the server**, where a 20 Hz server gave about 55 ms and OpenJK's default about 30 ms.
4. **Every player is equal**: the same 10 ms movement step and the same delay from a key to the server at 100, 125 or 333 frames per second. No frame rate jumps higher or acts sooner, and no setting gives an edge.
5. **Exact positions, nothing guessed**: the positions and velocities of the players and the missiles reach the client exactly as the server holds them, and the other players are never drawn where they might be.
6. **Shots land where you aim**: every projectile turns towards the point the eyes look at, so it lands at the centre of the screen; the NPCs and the bots aim at the chest of the model they see.
7. **Windows and Linux compute the same game, bit for bit**: the same math functions, random numbers and roundings on every system and compiler.
8. **Messages are about 2.5 times smaller**, which pays for most of the higher rate.
9. **No network setting is left**: `rate`, `snaps`, `cl_maxpackets`, `cl_packetdup` and `cl_timeNudge` are gone; the game computes or fixes their values.
10. **The sound is played by OpenAL Soft**, in the multiplayer and both single-player games: up to 64 sounds heard at once, chosen by how loud they are where you stand, instead of 32 channels where a new sound cut the oldest; every saber, shot and footstep from its own place, real Doppler, nothing played twice, `s_volume` the volume of everything (section [33](#33-the-sound-on-openal-soft)).
11. **Each map's reverb by zones**, as the original game played it on sound cards with EAX: the room you stand in, the rooms around through their doors, the walls and pillars muffling what is behind them; `s_reverb` switches it off (section [34](#34-the-reverb-by-zones)).
12. **The sound comes sooner**: about 50 ms from a sound asked to the system's mix at every frame rate, against 110 to 116 ms with the old mixer, a shot's sound sent before the screen waits for vsync, the sound's work on the main thread about 4 times smaller (section [35](#35-the-sound-measured-and-what-the-measures-changed)).
13. **The sound device in the menus**: the system's default output or the one you choose, followed when it is unplugged and plugged back (section [36](#36-the-sound-device-chosen-in-the-menus)).
14. **A run replayed in the three games**: with one seed and a fixed frame time, a single-player session of Jedi Academy or Jedi Outcast plays the same game and the same sounds again, and a multiplayer demo the same effects and sounds; a tool for testing, not a setting for play (section [37](#37-one-seed-for-every-random-number-stream)).
15. **The sound audited**: the walls heard once behind loops of one sound, the same walls for a player with the reverb off, the fans and beams of three single-player levels sounding again, the mouths following the lines in Force Speed, the sound back when a headset is plugged in after the game started (section [38](#38-the-sound-audited)).
16. **The frame rate you ask, and a precise wait**: `com_maxfps 144` gives 144 frames a second (166 before), the game wakes within a microsecond of each frame's start, every network packet is dated when it arrives, and a server sends its snapshots more evenly (section [45](#45-the-main-loops-wait-and-the-packets-arrival)).
17. **The menus' files read without a fault**: a menu a player adds in a pk3 with a keyword of the wrong type of item, or cut in a quote, no longer closes the game; the keyword is refused with a warning (section [47](#47-the-menus-files-read-without-a-fault)).
18. **The collision written once, faster, with the same results**: everything that stops a player, a shot or a saber against the map is computed by one library meant for the three games, the multiplayer's first; the library alone made the server's tick 12 to 13 % shorter with 16 bots, every result the same to the bit, and with every change of items 19 to 35 the tick is 2 to 23 % shorter than before them on Windows, up to 16 % on a Linux server (the same on `mp/ffa2`); `r_debugSurface 1` draws the collision around you (section [48](#48-the-collision-written-once-and-drawn-for-debugging)).
19. **The world's collision through a hierarchy, the same whatever the map's order**: the traces of the map find the brushes and curved patches they may hit through a hierarchy of boxes instead of the walk down the BSP tree, the server's tick 15 to 38 % shorter with 16 bots than the original code's (15 to 31 % on a Linux server); of two brushes hit at the same distance (a floor of two materials, a clip brush over a wall), the one under the box's centre gives the footsteps, the impact and the slide, no longer the one the map's compiler listed first; a box starting in a brush is always said to (section [49](#49-the-worlds-collision-through-a-hierarchy)).
20. **The collision computed in double**: the distances to the map's faces, the fractions, the nearest contact, the end position and the curved patches computed in double from the map's floats, the trace rounded to floats once when it is written, as Quake3e did to find the x87 builds' ramps and ledges again; a box sliding along a slope or a wall touches it or not by the exact answer, no longer by the floats' rounding, and the server and the renderer agree on the view's cluster; the collision's calls 9 to 15 % longer than section 49's with clang and GCC, within 4 % with MSVC, under 2 % of the server's tick (section [50](#50-the-collision-computed-in-double)).
21. **A malformed map refused, never read past its arrays**: every index of a map's file the collision reads is checked before it is followed, and a map from any pk3 (or downloaded from a server) that names an element out of its arrays, or whose tree loops, is refused with a message naming what; a crafted map that could corrupt the memory of the server or the client when it was read no longer can; the maps `misc_bsp` places in another get the world's hierarchy (section [51](#51-the-maps-loader-checked-and-the-sub-bsps-hierarchy)).
22. **The collision's defects fixed, the curved patches as drawn, the client clipping as the server**: a player lands 0.125 units above a floor as everywhere, a shot no longer passes a thin wall to hit client 0 behind it, a turned door is traced as turned, a curved patch stops what is drawn (no more shots through light fixtures or between two curved walls), the client predicts against the other entities by the server's rules, and of several entities a trace meets, the geometry names the one hit, no longer the order the server linked them in (section [52](#52-the-collisions-defects-fixed-the-curved-patches-as-drawn-one-clipping-rule-for-the-client-and-the-server)).
23. **Hits on the models exact**: a saber, a shot or a missile that meets a player, an NPC or a vehicle hits its drawn model, the mesh drawn at a fight's distance turned to its legs, where the blade or the shot really touches it, the nearest body part, no longer a farther triangle or a graze of an approximate test on a coarser mesh; the client's effects follow the same rules; the blade keeps the damage and deaths per minute of before, measured in games of bots, and the server's tick its time, the model skinned once per pose and its triangles found through a tree (section [53](#53-ghoul2s-hits-exact-on-the-drawn-mesh-turned-to-the-legs)).
24. **The saber where the animation puts it, every player equal**: the server poses every player's and NPC's model at each of its 100 ticks and follows each blade's real path between its 20 Hz decisions, 50 to 90 ms nearer the command and what the clients draw; each point of the blade is traced over its whole move, no longer 16 units from where it was; every blade and body is taken at the same tick and the sabers' clashes and damage are resolved once every player has traced, so that a player's number decides nothing; a game hosted from the menu poses its models at the server's time, as a dedicated server does; the damage is summed and rounded once; in games of bots the damage and the deaths as before, more wounds each smaller; the server's tick 29 to 38 % longer (section [54](#54-the-sabers-path-from-the-animation-at-every-tick-the-players-order-gone)).
25. **The saber's pose cheaper, the same game**: the bones of the players' models are computed by one library for the renderers, with the processor's vector units, every result the same to the bit, and only the work that changed is done again; the server's tick 3 to 4 % shorter with 16 saber bots (section [55](#55-the-ghoul2-skeletons-evaluation-written-once-the-same-bits-less-work)).
26. **Screenshots to the millisecond**: several screenshots in a second each get a file of their own, where a second one in the same second was refused (section [56](#56-screenshots-named-to-the-millisecond)).
27. **The pose as the client draws it, the blends without a fold**: the server turns each player's legs and torso as the client does (13° a tick, no longer 60° at once when a move starts or stops), fades the spine's correction over a blend instead of switching it (a strong attack's blade no longer jumps 34 to 39 units at its start), and blends the animations with the client's times; the models of every game blend each bone in the space of the bone whose animation changes, so that an arm turned far between two animations no longer folds and flips half way (the strong attacks' blade: 31 units in a tick before, 11 now), and an animation changed during its blend starts from the pose shown; the saber's damage scale 1.20 keeps the damage and the deaths per minute of games of bots; the server's tick 4 to 6 % longer (section [57](#57-the-pose-as-the-client-draws-it-the-blends-without-a-fold)).
28. **The players' models fuzzed**: the code that poses a model and tests a saber or a shot against it was given millions of random skeletons, animations and meshes; seven defects that only a malformed model or call could reach are fixed (a model with a coordinate that is not a number could make a hit be lost, be counted 47 units away or carry a position that is not a number; an animation's frame that is not a number could read outside the animation), and every real game is the same (section [58](#58-the-players-models-fuzzed-seven-defects-fixed)).
29. **The single player's collision the multiplayer's**: Jedi Academy's and Jedi Outcast's single player trace through the same library, its curved surfaces the triangles drawn and their cracks closed in the drawing, its view of the collision with `r_debugSurface 1`; every difference from its code before a decided one, on 33.9 million calls (section [61](#61-the-single-players-collision-written-once-its-curved-surfaces-as-drawn)).
30. **The single player's entities clipped as the multiplayer's**: a shot, a trace or the camera meets the entities of Jedi Academy's and Jedi Outcast's single player by the rules of the multiplayer, written once for the three games; the third-person camera, the debris and the saber's flare stop on the crates, racks and wall units at their real shape, where they went through them; water or a door moved by a script is found where it is (section [62](#62-the-single-players-entities-clipped-as-the-multiplayers)).
31. **The areas behind a closed door hidden in the three games**: a wall, a window or a clip that the player cannot see no longer opens the way to the room behind a closed door, so that the game no longer draws that room, sends its characters or lets them see the player through the door (section [63](#63-the-areas-behind-a-closed-door-hidden-in-the-three-games)).
32. **The limbs keep their length between two frames, in the three games**: an arm or a leg that turns fast between two frames of its animation shrank in the multiplayer (the strong attack's hand to 59 % of its length half way) and was stretched back in the single player along a path off its turn; now it turns along its arc at its length, so that the blade on the hand and the body a blow meets are where the animation puts them; the single player's legs no longer jump into a new animation (its game cut their blend after 10 to 20 ms) and its torso no longer jerks when the legs join its animation (the spine's largest turn in one frame 61.9° before, 11.5° now); in the three games, an animation played backwards (the sabers' bounces, the transitions such as the one between the back-left attack and the left attack) no longer starts with a frame of another animation (section [64](#64-the-limbs-at-their-length-between-two-frames-the-single-players-skeleton-shared)).
33. **The single player's blows land on the bodies as the server poses them**: a saber blow, a shot or a missile meets the character's body as the server poses it at its tick (section [74](#74-the-single-players-bodies-posed-by-the-server)), exactly, as in the multiplayer; the blade of the player, of its allies and of the bosses no longer counts lengths thousands of units beyond it (a special attack dealt up to 30,883 points of health in one blow), the part hit is the one the blade touches first, and a shot stops on the body rather than on its box (section [65](#65-the-single-players-blows-on-the-bodies-as-the-server-poses-them)).
34. **The single player's models checked**: a model's file a pk3 brings to Jedi Academy's or Jedi Outcast's single player is checked whole before the game reads it, as in the multiplayer: a broken one no longer crashes the game or corrupts its memory, the character appears with the game's fallback model; the game's calls to the models were given millions of random sequences, and eleven defects they found are fixed, among them a ragdoll that could write into freed memory (section [66](#66-the-single-players-models-files-and-calls-checked)).
35. **The collision and Ghoul2 audited**: the two libraries the traces and the models' hits use were read again against the C++ Core Guidelines; ten old defects fixed, among them a map's brush a player could pass through when its sides were in another order, a place the games took as blocked a rounding before it, and an animation played backwards that stopped two frames short; the games play the same (section [67](#67-the-collision-and-ghoul2-audited)).
36. **Your player predicted against the server's world**: the client predicts your moves against the other players where the server's newest state has them, not where the last frame drew them, the lifts moving as the server moves them, a saber lock's view, the saber styles and a duel's countdown as the server runs them; at 25 ms each way and in contact with the others, the largest error of what you see of your own player is 3 to 6 units where it was 7 to 12 (section [68](#68-your-player-predicted-against-the-servers-world)).
37. **The other players drawn as the server poses them**: their animations, legs and torso, and so their blades, are drawn as the server poses them for its hits, at the same tick and the same at every frame rate: at 125 frames per second and 25 ms each way, a blade's tip drawn 1.8 units from the server's on average and 9 in one frame of a hundred, where it was 4.3 and 54; a head turned to you looks where the server turns it, no longer to where your prediction has you (section [69](#69-the-other-players-drawn-as-the-server-poses-them)).
38. **The saber's hits judged where the bodies were, the blends without a jump**: each tick of a blade's sweep meets the bodies where they were at that tick, no longer where they are up to 40 ms later (13 to 16 % of the contacts judged otherwise); every animation's blend starts from the pose it leaves, in the three games (a blade jumped up to 100 units when a swing bounced); the thrown saber hits where it is, the NPCs are posed after they move; Ghoul2's test skins only the surfaces a sweep may reach, 4 to 5 % of the server's tick saved (section [70](#70-the-sabers-hits-at-each-tick-the-blends-from-the-pose-they-leave)).
39. **The doors, lifts and missiles where the server has them**: the server moves them 100 times a second, so they are drawn at most a tick from where it tests them (a lift at 500 units a second 4 units off, where it was 24; a blaster bolt 18, where it was 110, in one frame of a hundred); a missile is drawn stopped at the first wall or mover its path meets, no longer through it until its explosion (some 5 units past it at most), and a missile that starts its step inside a player's box hits where it touches the model; a missile's trail is never drawn behind its shot's start, where it reached back through the shooter at its first frames (section [71](#71-the-doors-lifts-missiles-and-objects-where-the-server-has-them)).
40. **Your vehicle predicted as the server moves it**: its own state put back at the snapshot's tick, the turbo timed by the command on both sides, its and its rider's animations posed at each predicted tick: on a walking AT-ST your place 0.77 units from the server's on average, where it was 15.8; a swoop's prediction no longer off after a wall or at its turbo (section [72](#72-your-vehicle-predicted-as-the-server-moves-it)).
41. **Your player in the single player drawn when its command runs**: in Jedi Academy's and Jedi Outcast's single player your player moves on the screen 0 ms after your key, where it took 59 to 66 ms, your events played once each and in the force speed; on a plat, a ridden vehicle or in a monster's grip your view stays on the drawn carrier (a ridden swoop 15.6 units off on average before); your shot's projectile leaves the muzzle in the frame of its sound (62 to 100 ms later before, up to 400 under the force speed), launched at your command, and reaches a wall when the drawn world does, without a jump (section [73](#73-your-player-in-the-single-player-drawn-when-its-command-runs)).
42. **The single player's bodies posed by the server**: the single player's server poses every body at its tick, your player at each command, and judges the blows and the shots on those poses, no longer on what the last frame drew (blades 56 ms old, an NPC hit 36.5 units off its place); the bodies' turns the same at every frame rate and in real time under the force speed; the riders and the held bodies placed by the server (section [74](#74-the-single-players-bodies-posed-by-the-server)).
43. **Ghoul2's results the same at every run**: the animated models' calls give the same results to the bit at every run, with any build: a saber blow is no longer tested on a body's previous model, a model bolted to another (a saber in a hand) follows its parent's change at once, and memory nothing wrote is no longer read (section [75](#75-ghoul2s-results-the-same-at-every-run)).
44. **Ghoul2's records written once, its limits the same**: the three games share one definition of the animated models' records, with 1,024 instances and 8 models an instance in each: the single player no longer stops at its 513th instance ("Out of ghoul2 info slots"), the multiplayer no longer refuses an instance's sixth model; about 6,300 lines no game reached removed (section [76](#76-ghoul2s-records-written-once-its-limits-the-same-in-the-three-games)).
45. **Ghoul2's surfaces, bolts and gore written once**: a limb cut off a body keeps hidden the parts its skin hides (a customisable character's other hands and heads were drawn again on its cut-off limb), in the three games one code for the surfaces, the bolts, the traces' walk and the gore marks, Jedi Outcast's skins applied as Jedi Academy's, about 4,900 lines fewer (section [77](#77-ghoul2s-surfaces-bolts-and-gore-written-once-a-cut-limb-keeping-its-hidden-parts-hidden)).
46. **Ghoul2's bones, ragdoll and inverse kinematics written once**: in Jedi Academy a body falling into the ragdoll makes a fall sound when its joints snap, as in the multiplayer; in the three games one code for the bones' animations and angles, the ragdoll and the inverse kinematics, about 8,900 lines fewer (section [78](#78-ghoul2s-bones-ragdoll-and-inverse-kinematics-written-once-a-body-heard-falling-in-jedi-academy)).
47. **Ghoul2's calls written once**: in the multiplayer a model drawn just after a listen server's map loads is posed at its frame's time (it was posed 365 ms in the past, the server's clock), a missing bolt no longer ends the game; in the three games one code for the calls the engines make, each naming its model by the instance and its index and giving its time, about 4,600 lines fewer (section [79](#79-ghoul2s-calls-written-once-each-call-giving-its-model-and-its-time)).
48. **Ghoul2's and models' code written once**: in the multiplayer a mod's two models naming the same missing animation no longer crash the game, a client on a server no longer keeps every map's images (197 MB of textures after six maps, now those of the map); in the single player a saber's or a weapon's point is taken where the body is, not where it was last drawn; the MD3 files checked before they are read; about 4,200 lines fewer (section [80](#80-ghoul2s-and-models-code-written-once-a-bolt-at-the-pose-asked)).
49. **The multiplayer client's Ghoul2 calls fuzzed**: the calls only the cgame and the UI make (the gore, the attachments) and the drawing of the models are now tested with random inputs, as the server's are; the defects they led to are fixed: a bolt read through freed memory after a model was added to a body (no game reaches it in the tests), a mod's model attached to a bone drawn a frame behind the hand, and in the single player a bolt read just after a drawing taken from the drawing's smoothing, up to 24 units off a falling body's pose (section [81](#81-the-multiplayer-clients-ghoul2-calls-fuzzed-three-bolt-defects-fixed)).
50. **Ghoul2's audit**: a dedicated server whose `sv_pure` is set starts its first map again, Jedi Outcast's player keeps its model's state at a saved game's load, a mod's malformed model is refused with why instead of crashing the game, a single player's body no longer takes another's gore marks after a load.
51. **The engines' memory written once**: the three games' engines share one memory system; the single player reads its 137 `.shader` files once a map, no longer twice; a demo played while hosting no longer fails, a `vid_restart` during a level's load no longer drops the game, the multiplayer's menu "Driver info" no longer reads memory freed at the first map; the memory no longer grows at each `vid_restart` (15 MB in the multiplayer, 23 MB in the single player) nor in the menu of the sabers with the dynamic glow (section [83](#83-the-engines-memory-written-once)).
52. **The games under the sanitizers**: every game type, every map of the three games and the network played on Windows and Linux under the tools that find memory read or written out of its place and what C++ leaves undefined, without a report; the defects they led to are fixed: a game of Jedi Academy saved during a scripted line no longer leaves its script stopped after the load, the Windows dedicated server starts with its output in a file, the bots no longer read a waypoint before the first (section [84](#84-the-games-under-the-sanitizers)).
53. **A map's bot routes checked**: a map from anyone can no longer crash the server, or write in its memory, by its file of the bots' waypoints (section [85](#85-the-bots-waypoint-files)).
54. **Logs that keep the last lines**: a crash or a fatal error leaves everything printed before it in the log, the log of the game before is kept, and writing one no longer makes the game wait for the disk (section [86](#86-the-logs)).
55. **The processor's and the graphics card's time on the screen**: `cl_frameGraph 1` draws how long the game, the renderer and the graphics card work on each image, in the three games, to see which one holds the frame rate (section [88](#88-the-graph-of-the-processors-and-the-graphics-cards-time)); `cg_drawFPS` shows the exact rate, and demos can follow one another (section [87](#87-the-frame-counter-and-the-demos-one-after-another)).
56. **The price**: a branch client and an OpenJK server (or the reverse) do not understand each other, and demos of one do not play on the other.

### Delays before and now

#### The words

| word | meaning |
|---|---|
| server frame, tick | one step of the server: it moves the players, runs the game and sends the result. "Tick" is the name of the fixed step of this branch, 10 ms |
| snapshot | the message the server sends to a client: where everything is at that step |
| command | what the client sends to the server: the keys held, the buttons, the view direction, for one step of movement |
| ping, round trip | the time for a message to go to the server and for its answer to come back |
| prediction | the client moves your own player at once, with the same code as the server, without waiting for the server's answer |
| interpolation | the client draws the other players between two snapshots it has already received: a real position, slightly in the past |
| extrapolation | the client draws a player beyond the newest snapshot, going on by its last known speed: closer to the present, but a guess, wrong whenever the player turns |
| display delay | how far in the past the other players are drawn, counted behind the newest snapshot when it arrives |

#### What runs 100 times a second and what stays at 20

In OpenJK one cvar, `sv_fps`, sets everything at once: how often the players move, how often the game's rules run and how often snapshots leave. Raising it lowers the delay but changes the game, since the saber, the force powers and the timers count in server frames. This branch separates the two.

| 100 times a second (every tick, 10 ms) | 20 times a second (every fifth tick, 50 ms) |
|---|---|
| the movement of every player, one command per player | the saber: contacts, damage, blocks, bounces |
| the movement of the bots | the force powers and their timers |
| a snapshot to every client | the thinks of the missiles, the items, the doors and lifts |
| a packet from every client | the bots' decisions, the level's rules (votes, end of a round, siege) |
| | pain, falling and drowning damage, the end of powerups |

In OpenJK's terms: the movement and the network behave as a server at `sv_fps 100` with `snaps 100`, and the rules of the game as a server at `sv_fps 20`. This is proven, not assumed: 40 scripted fights (saber, force powers, weapons) give the same counts of hits, damage, blocks and deaths at 20 and at 100 (section 1).

#### Delay by delay

The client side is OpenJK with its defaults (`cl_maxpackets 63`, `cl_timeNudge 0`, `cg_smoothClients 1`). Averages; the network trips are the same before and now and are left out.

| delay | OpenJK, server at 20 Hz (the base game's rate) | OpenJK, server at 40 Hz (its default) | this branch | section |
|---|---|---|---|---|
| Between two snapshots | 50 ms | 25 ms | 10 ms | [1](#1-server-tick-of-100-hz-with-the-rules-of-the-game-at-20-hz) |
| Other players drawn behind the newest snapshot (display delay) | about 55 ms (computed from the code; 53.0 ms measured with this branch's first rule, the same within 3 ms) | about 30 ms (computed: one interval plus 5 ms) | 7.0 to 7.8 ms at 125 frames per second, 10.5 to 11.4 ms at 333 (measured) | [4](#4-display-delay-of-the-other-players-computed) |
| Smoothing of the other players, added to it | a frame of their movement: 8 ms at 125 frames per second, 17 ms at 60 | the same | none | [5](#5-other-players-never-guessed) |
| When a snapshot is late or lost | the other players go on by their speed for up to 50 ms (a guess) | the same | they wait at their last real position; frames drawn past the newest snapshot: none without loss, 0.2 to 0.5 % with 2 to 9 % of loss (measured) | [5](#5-other-players-never-guessed) |
| From a key to its command | the next drawn frame: 4 ms at 125 frames per second, 1.5 ms at 333, 8 ms at 60 | the same | the next tick: 5 ms at every frame rate | [2](#2-one-command-per-tick) |
| From the command to its packet | at most 63 packets per second, so every second frame at 125 frames per second: 4 ms more (computed) | the same | none: a packet leaves with each command, 100 per second | [8](#8-network-settings-removed) |
| The command at the server | run when it arrives, but dated in the player's own past | the same | run at its tick, about 4 ms after it arrives over the internet (4.1 ms measured on the VPS), the same at 100, 125, 144 and 333 frames per second with a server on the same machine (3.0 to 3.9 ms, where the build before section 45 kept 7.4 to 8.3 ms with its Windows server) | [3](#3-commands-made-at-the-start-of-the-tick), [45](#45-the-main-loops-wait-and-the-packets-arrival) |
| From your movement on the server to the snapshot that shows it | the next server frame: 25 ms | 12.5 ms | none: the snapshot of the same tick | [1](#1-server-tick-of-100-hz-with-the-rules-of-the-game-at-20-hz) |
| Length of a movement step | a drawn frame: 8 ms at 125 frames per second, 3 ms at 333 | the same | 10 ms for everyone | [2](#2-one-command-per-tick) |
| Your own player put right where the prediction did not follow the server's rules: your view in a saber lock, a lock's break, a private duel's countdown, a lift starting or stopping under you | a round trip later, when the server's snapshot comes back: until then the view follows the mouse, your player in the opponent's break animation, a jump made then undone, your player off the lift by its move (5 units) | the same | none: predicted by the server's rules (the view in a lock still off at 7 ticks a minute of locks, 29 before); what the server alone decides (a lock's start, its push) still a round trip later | [68](#68-your-player-predicted-against-the-servers-world) |
| Another player's animation started, as drawn | at the first frame that draws the snapshot holding it: 0 to 8 ms after the server's tick at 125 frames per second, 0 to 3 ms at 333 | the same | at the tick the snapshot gives, the server's, at every frame rate | [69](#69-the-other-players-drawn-as-the-server-poses-them) |
| A door, a lift or a missile as drawn, against where the server has it | up to a server frame of its move: 50 ms (computed) | 25 ms | at most a tick: 10 ms (a lift at 500 units a second 4 units off, a blaster bolt 18, in one frame of a hundred: measured) | [71](#71-the-doors-lifts-missiles-and-objects-where-the-server-has-them) |
| A missile that hits a wall, as drawn | through the wall until the snapshot of its explosion: up to 50 ms (46 ms measured with this branch's first rule) | up to 25 ms | stopped at the first wall or mover on its path (a rocket 2.6 units past it on average, 5.4 at most) | [71](#71-the-doors-lifts-missiles-and-objects-where-the-server-has-them) |
| A decision of the game (a saber hit, damage, a block) | at the next server frame: 25 ms | 12.5 ms, at a rate the game was not tuned on | at the next 20 Hz instant: 25 ms, as the base game | [1](#1-server-tick-of-100-hz-with-the-rules-of-the-game-at-20-hz) |
| Where the server's blade is when a decision of the game judges it | the skeleton of the frame before, placed where the player is now and up to 70 units ahead along its velocity, the animation started at the frame after the command: 50 to 90 ms behind the command | the same with frames of 25 ms (not measured) | the pose of the tick, the animation started at the tick of the command, the blade where the clients draw it | [54](#54-the-sabers-path-from-the-animation-at-every-tick-the-players-order-gone) |
| Your own player in the single player, from your key to the screen | 59 to 66 ms: the command run at the next frame, the player drawn between two snapshots and smoothed (measured) | the same | 0 ms: run before the frame, drawn as the game holds it (measured; one frame at p95) | [73](#73-your-player-in-the-single-player-drawn-when-its-command-runs) |
| Your shot's projectile in the single player, after its sound | 62 to 100 ms (measured; 248 to 400 under the force speed at its level 3), the shot launched 5 to 41 ms after the command | the same | 0 ms, at the muzzle, launched at the command (measured) | [73](#73-your-player-in-the-single-player-drawn-when-its-command-runs) |
| The blade the single player's server traces, against the one drawn | the drawing's, 56 ms old (measured) | the same | the server's pose of the tick: 0 ms (measured) | [74](#74-the-single-players-bodies-posed-by-the-server) |
| A model drawn on a listen server's first frames after its map loads | posed at the server's clock: 365 ms behind its frame (48 of 37,500 drawings in 40 s, measured) | the same | at its frame's time: 0 ms (measured) | [79](#79-ghoul2s-calls-written-once-each-call-giving-its-model-and-its-time) |
| The cgame's load of a map played before, on a remote server | 0.05 s, every map's images kept (197 MB after six maps) | the same | 0.26 to 0.31 s, its images read again, the map's own kept (48 to 75 MB; measured) | [80](#80-ghoul2s-and-models-code-written-once-a-bolt-at-the-pose-asked) |
| The ping shown | counted in server frames: steps of 50 ms | steps of 25 ms | the real round trip, to the millisecond | [7](#7-ping-measured-in-real-time) |
| A player's model loaded during the game (at the first scoreboard, or when you die: the client stops and sends nothing meanwhile) | more than 71 ms per model (measured with the textures compressed by the driver, as OpenJK does, and this branch's image decoder, which is faster than OpenJK's) | the same | 20 ms per model (measured: ten models in 202 ms) | [25](#25-client-fixes-outside-the-netcode) |
| A change of the display applied (Alt+Enter, a resolution, a screen) | a restart of the video that makes the window again: 493 to 732 ms (measured with this branch's build on SDL 2, the same code) | the same | 5 to 18 ms, nothing restarted (328 to 418 ms with step 15's first restart of the video in the same window) | [42](#42-the-pictures-output-stage) |

The whole chain, from your key to another player's screen, both clients at 125 frames per second, in milliseconds (sums of the averages above, computed, not measured end to end):

```
OpenJK, server at 20 Hz
  key -4-> command -4-> packet ==trip==> server -25-> snapshot ==trip==> client -55+8-> screen      96 ms + the trips

OpenJK, server at 40 Hz
  key -4-> command -4-> packet ==trip==> server -12-> snapshot ==trip==> client -30+8-> screen      58 ms + the trips

This branch
  key -5-> command and packet  ==trip==> server  -4-> snapshot ==trip==> client   -7-> screen       16 ms + the trips
```

What it means in a fight:

- **You see the others sooner.** On your screen your own player is at the present and the others are in the past. That gap was the network round trip plus about 55 ms on a 20 Hz server; it is now the round trip plus about 11 ms: 20 ms measured at 125 frames per second on the test server (its shown ping of 20 ms includes the wait for the client's next packet). The server judges saber hits with the positions it holds now, so the smaller the gap, the closer what you aim at is to what the server judges.
- **You learn sooner what happened.** A hit, a block or a death decided by the server is shown about 45 ms sooner than on a 20 Hz server.
- **The others see you sooner**, by about 80 ms against a 20 Hz server and 40 ms against OpenJK's default (the chain above).

What did not get faster, and what it costs:

- The game decides 20 times a second, as the base game does. A saber contact is judged at the next 20 Hz instant, 25 ms later on average: the same as a 20 Hz server, 12 ms more than OpenJK's default of 40, which changes the game's balance.
- A key acts at the next tick, not at the next drawn frame: 5 ms on average instead of 4 ms at 125 frames per second and 1.5 ms at 333. A player at 333 frames per second loses 3.5 ms on its own screen; in exchange every player has the same delay and the same movement.
- There is no lag compensation: a hitscan shot (the disruptor) is judged with the positions the server holds, as before. It was planned for the hitscan shots only (plan step 14, part 8) and dropped on 14 November 2026.
- Bandwidth, measured with 17 or 18 bots: 90 to 115 bytes per snapshot, 100 times a second, about 12 to 15 KB per second down for each client with the packet headers, and about 4.5 KB per second up. OpenJK's format on the same messages would be 2.4 times larger.
- Server CPU, measured on the test server (1 virtual core) with 16 bots and no player: 4.1 % of the core at 100 Hz (5.3 % before the optimisation of plan step 14, part 7, which takes about a third off the time of a tick; section [23](#23-server-fixes)).

#### Prediction, interpolation, extrapolation

| | before | now |
|---|---|---|
| Your own player (prediction) | predicted at every drawn frame, one movement step per frame | predicted tick by tick and drawn between the last two ticks at the frame's exact time: as smooth, the same steps as the server's. Measured against the server: every field right in more than 97 % of the ticks; the position differs in 0.4 % of the ticks, all of them in contact with another player (section [6](#6-prediction-of-your-own-player)) |
| The other players (interpolation) | between two snapshots when the next one is there, then smoothed | always between two snapshots, 100 real positions a second, no smoothing |
| Extrapolation | when the next snapshot is late; and by choice, with a negative `cl_timeNudge` | never. The delay grows by itself on a link with jitter or loss, so that the next snapshot is nearly always there |

### List of changes

Each line links to its section.

**Responsiveness and equality**

| change | before | now |
|---|---|---|
| [1. Server tick](#1-server-tick-of-100-hz-with-the-rules-of-the-game-at-20-hz) | one rate for everything, a setting: 20 or 40 frames per second | 100 ticks per second for the movement and the network, the game's rules at 20, no setting |
| [2. One command per tick](#2-one-command-per-tick) | a command per drawn frame: the movement depends on the frame rate | a command per tick: the same movement for everyone |
| [3. Commands at the start of the tick](#3-commands-made-at-the-start-of-the-tick) | a key waits for the next drawn frame | the same delay at every frame rate |
| [4. Display delay computed](#4-display-delay-of-the-other-players-computed) | about one snapshot interval; `cl_timeNudge` to shift it | as short as the link allows, computed; no setting |
| [5. Other players never guessed](#5-other-players-never-guessed) | smoothed, and carried on by their speed when a snapshot is late | drawn between two real positions only |
| [6. Prediction of your own player](#6-prediction-of-your-own-player) | wrong on lifts at a high server rate, and on a few animations | measured field by field and corrected |
| [7. Ping](#7-ping-measured-in-real-time) | counted in server frames | the real round trip |
| [8. Network settings](#8-network-settings-removed) | `rate`, `snaps`, `cl_maxpackets`, `cl_packetdup`, timeouts | fixed values, nothing to set |

**Precision: the same game on every machine**

| change | before | now |
|---|---|---|
| [9. Player velocity](#9-player-velocity-never-rounded) | rounded at every step: jumps depend on the frame rate | exact |
| [10. Missiles and roundings](#10-missiles-exact-and-one-rounding-rule) | missiles rounded; the rounding differs between compilers | missiles exact; one rule everywhere |
| [11. Math functions](#11-same-math-functions-on-every-platform) | the system's: other results on Windows and Linux | one library: the same bits everywhere |
| [12. Random numbers](#12-same-random-numbers-on-every-platform) | another sequence on each system | one generator: the same numbers everywhere |

**Network format and memory**

| change | before | now |
|---|---|---|
| [13. Messages from the server](#13-messages-from-the-server-coded-by-a-new-codec) | Huffman coding | a new codec: about 0.4 of the bytes, values exact |
| [14. Packets from the client](#14-packets-from-the-client-coded-by-the-new-codec) | Huffman coding | the same codec: about 0.25 to 0.4 of the bytes |
| [15. Server commands](#15-server-commands-sent-once) | repeated in every message until acknowledged | sent once, sent again only when lost |
| [16. Lost gamestate](#16-lost-gamestate-sent-again-quickly) | sent again after a second | sent again after about a round trip |
| [17. Snapshot history](#17-snapshot-history-of-128-messages) | 32 messages | 128 messages: a long loss or a long ping keeps small snapshots |
| [18. Entity store of the server](#18-entity-store-of-the-server-shared) | a copy per client and per snapshot; a forced map restart after hours | one copy while a state does not change; less memory, no restart |
| [19. Messages too large](#19-messages-too-large) | sent empty | sent with the nearest entities |
| [20. Obfuscation](#20-obfuscation-removed) | messages scrambled with a guessable key | not scrambled |
| [21. Demos](#21-demos) | a copy of the network messages | coded for the demo, one snapshot in two, no event lost; old demos do not play |
| [22. Downloads](#22-downloads-over-udp) | several blocks per message, by the rate | one block per message |

**Fixes found on the way**

| change | before | now |
|---|---|---|
| [23. Server](#23-server-fixes) | an idle Linux server used a tenth of a core; a clock change could freeze it; work repeated for nothing at every tick | it sleeps; a clock that only moves forward; about a third less time per tick |
| [24. Game](#24-game-fixes) | three random choices differed between compilers; a zoomed animation restarted at every step; the rocket launcher's homing lock took cloaked players and refused pulled ones; an idle animation went on through a deflected shot; the selected force power lost after a map change; the single player's absorb gave back the wrong amount; a character typed in a menu's field also moved the focus; a menu's command without its argument read a pointer never set; logs with "(null)"; a weapon picked up gave the wrong amount of ammo; an unknown weapon name in a script or a map; an NPC's pain delay while gripped, and a creature's twice its animation; the single player's vehicle flashes and datapad weapons; a weapon's charge counted with the ping's gap, then up to 50 ms short | fixed; a charge is exactly the time held |
| [25. Client](#25-client-fixes-outside-the-netcode) | shots louder at a high frame rate, menu cursor too fast, keypad binds, servers hidden from the browser; images decoded by another library on Windows and on Linux; the pk3 archives read through libraries of 2010 and 2013, the system's on Linux; every texture compressed by the graphics driver as it loads | fixed; one image decoder everywhere, more than twice as fast; one reader of the archives everywhere, 1.8 times as fast; a player's model loaded in 20 ms instead of 71 |
| [26. Shots](#26-the-shots-towards-the-point-aimed-at) | from a fixed point beside the eyes, parallel to the view; the NPCs and the bots fire beside what they aim at, the emplaced gun beside its crosshair | from the same point towards the point the eyes aim at, for every shooter; the crosshair where the shot lands |
| [75. Ghoul2's results the same at every run](#75-ghoul2s-results-the-same-at-every-run) | a saber blow could be tested on a body's previous model; a saber bolted to a hand could follow the hand of before; memory nothing wrote read by the bones, the ragdoll and the single player's traces | the same results to the bit at every run, checked by a digest of every call |
| [76. Ghoul2's records written once](#76-ghoul2s-records-written-once-its-limits-the-same-in-the-three-games) | a definition of the records in each game; the single player stopped at its 513th instance, the multiplayer refused an instance's sixth model; about 6,300 lines no game reached | one definition, 1,024 instances and 8 models an instance in the three games; the code no game reaches removed |
| [77. Ghoul2's surfaces, bolts and gore written once](#77-ghoul2s-surfaces-bolts-and-gore-written-once-a-cut-limb-keeping-its-hidden-parts-hidden) | a copy of the surfaces, bolts, traces' walk and gore in each game; a limb cut off in the multiplayer lost the overrides that hid its skin's other parts; the single player's limbs kept the whole body's; Jedi Outcast applied no skin's hidden surfaces | one code; a limb keeps its own parts' overrides, hidden ones included, and drops the rest of the body's in the three games; Jedi Outcast's skins applied |
| [78. Ghoul2's bones, ragdoll and inverse kinematics written once](#78-ghoul2s-bones-ragdoll-and-inverse-kinematics-written-once-a-body-heard-falling-in-jedi-academy) | a copy of the bones, the ragdoll and the inverse kinematics in each game; Jedi Academy's ragdoll silent at a joint's snap; the multiplayer's bones' list grown by a read, its frames bounded at 100,000, its blends cut by a set without one | one code; the fall sound in Jedi Academy; the list trimmed, the frames bounded by the animation's file, the blend kept; about 8,900 lines fewer |
| [79. Ghoul2's calls written once](#79-ghoul2s-calls-written-once-each-call-giving-its-model-and-its-time) | a copy of the Ghoul2 calls in each game, the single player's naming a model by its address, unchecked; the multiplayer's renderer posing on two clocks of its own, a model drawn after a listen server's map loads 365 ms in the past; a missing bolt ending the multiplayer's game; the bolts' axes on a global flag a failed call left set | one code; each call names its model by the instance and its index, checked, and gives its time; a missing bolt refused; each call asks its bolts' axes |
| [80. Ghoul2's and models' code written once](#80-ghoul2s-and-models-code-written-once-a-bolt-at-the-pose-asked) | a copy of the models' code in each game, the multiplayer's server's own registration; a model that did not load given again as a bad model (a crash); a client on a remote server never counting a level, keeping every map's images and models; the single player's bolts at the bones last drawn smoothed; the MD3 files read unchecked | one code and one registration; a model that did not load refused again; each level counted, the images and models of the levels before freed; the bolts at the pose asked; the MD3 files checked |
| [82. Ghoul2's audit](#82-ghoul2s-audit-a-dedicated-servers-first-map-a-players-surfaces-at-a-load-the-gore-marks-sets) | a dedicated server stopped at its first map with `sv_pure` set; Jedi Outcast's load cleared its player's surfaces' state; a single player's body kept its gore set's tag past its set; a mod's malformed model could crash the game | the map loads; the state kept; the tag dropped; the model refused with why |
| [83. The engines' memory written once](#83-the-engines-memory-written-once) | a memory manager in each engine; the single player's shader files read twice a map; a demo played while hosting dropped; a `vid_restart` in a level's load dropped the single player's game; the menu "Driver info" read freed memory; each `vid_restart` lost 15 to 23 MB | one for the three games; read once; the demo plays; the level plays; the driver's own text; nothing lost |
| [84. The games under the sanitizers](#84-the-games-under-the-sanitizers) | a saved game during a scripted line left the script stopped (Jedi Academy); the binoculars open while the saber flies (Jedi Outcast); the Windows dedicated server crashed without a console; memory read out of its place in the bots, the NPCs, the curved surfaces and the traces | the script goes on; refused; it starts everywhere; read where it is |
| [81. The multiplayer client's Ghoul2 calls fuzzed](#81-the-multiplayer-clients-ghoul2-calls-fuzzed-three-bolt-defects-fixed) | the cgame's and the UI's calls and the drawing fuzzed by none; a bolt read after a model was added evaluated through freed memory; a model attached to a bone drawn a frame behind it; a single player's bolt read after a drawing smoothed | `ghoul2_fuzz_calls_cl`; the skeleton set up again after a model is added; an attached model on the bone as drawn; every bolt outside the drawing exact |

**The sound**

| change | before | now |
|---|---|---|
| [34. The reverb by zones](#34-the-reverb-by-zones) | no reverb (the original's, through EAX, removed with its 32-bit OpenAL path) | each map's reverb by zones, the neighbouring rooms through their doors, the walls and pillars muffling; `s_reverb` |
| [33. The sound on OpenAL Soft](#33-the-sound-on-openal-soft) | a software mixer with 32 channels shared by every sound, a 1995 MP3 decoder, SDL 2's device | OpenAL Soft: 64 voices mixed, chosen by loudness, the others followed silently; real Doppler; the reference decoders; the system's device followed; the loudness after the standard for games, ASWG-R001 (-24 LUFS at the default settings) |

**The three games alike**

| change | before | now |
|---|---|---|
| [37. One seed for every random number stream](#37-one-seed-for-every-random-number-stream) | a fixed seed for the multiplayer's game only (`g_debugSeed`); none in the single player | `com_debugSeed`: every stream of the three games, each its own sequence; a run replays its game and its sounds |

**The sound audited**

| change | before | now |
|---|---|---|
| [38. The sound audited](#38-the-sound-audited) | a wall heard twice behind loops of one sound, a fixed zone with the reverb off, three levels' fans and beams silent or wrong, the lips behind the voices in slow motion, no sound for a game started without a device | each of 40 defects found by an audit and checked in the code, fixed and tested |

**The platform layer**

| change | before | now |
|---|---|---|
| [39. The multiplayer's window and input on a new platform layer](#39-the-multiplayers-window-and-input-on-a-new-platform-layer) | SDL 2 behind a layer of 2005: keys dated by the frame and rounded to the millisecond, the mouse rounded to whole counts and held in the menus, a window created again at each restart of the video, thirteen fixed video modes | a layer written from zero on SDL 3.4.20, linked into the client: keys dated in nanoseconds when they move, the mouse in floats, the system's pointer in the menus, one window kept, borderless fullscreen by default and the screen's own modes |
| [40. The single player's two games on the platform layer](#40-the-single-players-two-games-on-the-platform-layer) | Jedi Academy's and Jedi Outcast's single player still on SDL 2, with `SDL2.dll` beside them; on this branch their view turned neither with the mouse nor with the keys | both on the same layer as the multiplayer, with what section 39 lists; the view turns again |
| [41. The display's rows in the setup menus](#41-the-displays-rows-in-the-setup-menus) | a video mode among eight fixed sizes, a colour depth and full screen on or off, which the quality presets also changed | the display (window, borderless, exclusive), the screen, the resolution and the refresh rate from the screen's own modes; the presets leave the display alone |
| [42. The picture's output stage](#42-the-pictures-output-stage) | the brightness by the screen's ramp, for the whole desktop, given back at each alt-tab and missing from the screenshots (on this branch since section 39, baked into the textures after a restart of the video), with bands in the dark tones once raised; the multisampling in the console only, after a restart; Alt+Enter and a new resolution restarting the renderer and the modules | the game draws into an image of its own and one pass draws it into the window with the brightness, at once, on the whole picture and in the screenshots, the dark tones kept (16 bits a channel, a faint fixed dither); the multisampling an Anti-aliasing row of the menus, applied at once; a change of the display applied at the next image without a restart |

**The three games written once**

| change | before | now |
|---|---|---|
| [43. The keys, the input and the menus written once for the three games](#43-the-keys-the-input-and-the-menus-written-once-for-the-three-games) | the keys, the console's line, the binds, the turn of the view and the menus written twice, once for the multiplayer and once for the single player, which differed: the single player's right Shift, Ctrl and Alt named as the left ones, so their binds came back on the left keys; Home in a long console line leaving the cursor out of sight in the single player, Ctrl-E hiding the line's last character in the three games; one mouse acceleration in the single player; the multiplayer's menus read by botlib's precompiler, which cut a sound's path without quotes: the controls page's rows of keys played no click; a list's arrows moving from the row under the pointer, a greyed row's description shown in no game, a click in a scroll bar paging past the pointer | one code for the three games: the right keys named apart everywhere, the cursor kept in view after every key, the console's line the same in the three games, both mouse accelerations everywhere; one reader of the menus' files, the click played; one code for the menus, the best of each game in the three, the arrows moving the chosen row, every description shown, the scroll bar's thumb under the pointer |
| [44. The menus driven by the keyboard alone, the pointer to the pixel](#44-the-menus-driven-by-the-keyboard-alone-the-pointer-to-the-pixel) | the menus' keys acting only under the pointer, up and down through every item in the file's order, a slider and a text with an action out of the keyboard's reach, no saved game loadable by the keyboard; the pointer read in units of the 640 by 480; the menus' fields without the console's keys, a long name running past its frame; the console's cursor a character of its font | an arrow to the closest item in its direction, Enter on a category to its first row and Escape back, the keys on the item that has the focus, left and right turning every row with values; the pointer to the pixel; the fields edited as the console's line, scrolled inside their frame; one cursor in the console, the chat and the menus |

**Reference**: [27. Settings and commands](#27-settings-and-commands), [28. Build, tests and repository](#28-build-tests-and-repository), [29. Name: ModernJK](#29-name-modernjk), [30. Compatibility](#30-compatibility), [31. C++20, 64-bit Windows, Linux and macOS](#31-c20-64-bit-windows-linux-and-macos), [32. Not changed yet](#32-not-changed-yet).

## A. Responsiveness and equality

### 1. Server tick of 100 Hz with the rules of the game at 20 Hz

**Before.** The cvar `sv_fps` sets how many frames per second the server runs: 20 in the base game, 40 by default in OpenJK. A frame does everything: it runs the game's rules once and sends a snapshot. A higher value shows the game sooner but changes it, because the game was tuned on frames of 50 ms: the saber is traced once per frame, and the force powers, the timers and the bots count in frames.

**Now.** The server runs 100 ticks per second, a constant with no setting. At every tick it moves each player with that player's command and sends a snapshot to every client. Every fifth tick is a "20 Hz instant": the rules of the game run there, with OpenJK's code.

**Why.** To cut the delay without changing the game. Running OpenJK's game code unchanged at 100 Hz breaks it (saber contacts 5 times shorter, damage nearly always 1 point, timers up to 44 % more frequent), and tuning that code tick by tick failed: the saber's reactions need a 20 Hz frame's worth of blade movement.

**Gain.**

- A snapshot every 10 ms instead of every 50 ms (20 Hz) or 25 ms (40 Hz).
- The same game as at `sv_fps 20`. Proof: 40 scripted fights between two bots (saber: 5 styles, defender idle or attacking; 6 force powers; 12 weapons with both fire modes) give the same wounds, damage, deaths, blocks, bounces, shots and hits at 20 and at 100, on Windows (clang, MSVC) and on Linux (GCC). A free-for-all of 16 bots shows no difference beyond the noise (damage -2.8 % with a margin of 1.8 %). Section 54 then placed the saber's blade from its animation at every tick, which changes the saber's results: they are explained there.
- Cost: server CPU (4.1 % of the test server's core with 16 bots and no player, measured; an empty server 1.1 %), bandwidth (summary), and demos, which hold 100 messages per second instead of 20 or 40 (their size is not measured yet: plan step 14, part 11).

<details>
<summary>Technical details</summary>

| | OpenJK | this branch |
|---|---|---|
| Server rate | `sv_fps`, default 40 | `TICK_MSEC` 10 (`qcommon/q_shared.h`); the cvar is removed |
| Game clock | `level.time`, one step per frame | two clocks (`game/g_local.h`, `g_main.c`): `level.time`, read by all game code, is the logic clock, the last multiple of 50 ms; `level.tickTime` is the tick's time, used only for the bots' command times and the sanity clamp of a command's time |
| On the 20 Hz instants | everything, every frame | thinks, the saber, the force powers and missile blocks, space, hacking, jetpack and cloak fuel, the end of powerups, world damage (lava, drowning) and the pain feedback, the level's rules (votes, exit rules, tournament, siege waves and timers), the bots' AI, all missiles, items and movers (doors, lifts, trains: movement, pushes, crush damage; since section 71 their thinks, the ends of the movers' moves and the damage of their pushes, their movement at each tick) |
| Every tick | | the players' commands, the bots' commands, the snapshots; since section 71 the movement of the missiles, the items and the movers |
| Clock of the server's models (ghoul2: bolts and model traces) | `sv.time`, set after the frame | the logic instant of the frame just run (`server/sv_main.cpp`), so an instant evaluates the models 50 ms after the previous one, as every frame did at 20 Hz. With `sv.time` at 100 Hz the blades ran 40 ms ahead of their 20 Hz path (5 times less saber damage) |
| Missiles | moved every frame | moved on the 20 Hz instants only: the engine's model trace depends on the step, so per-tick steps changed which shots hit, where, and the damage (the bryar 38 % less, the homing rocket lethal every time); moved at each tick since section 71, their trace against the models of that tick |
| Bots | their AI and one movement per server frame, inside the frame | one command per tick, run as a player's; their AI every 50 ms on the instants. The debug cvar `bot_debugClientRate` is removed |
| After a stall | catches up to 5 s of frames at once | at most 25 ticks (250 ms); the rest is dropped with a "Hitch" message and the clients follow the server's clock as after a `map_restart` |
| `map_restart`, map load | three frames of 100 ms | the same |
| Client | takes the snapshot interval from the server info | from the constant; `timedemo` advances one tick per frame (50 ms before) |

What OpenJK's code does when run unchanged at 100 Hz, and what this branch does:

| what | OpenJK's code at 100 Hz | this branch at 100 Hz |
|---|---|---|
| Saber traces, damage, bounces | every frame; contacts 5 times shorter, damage nearly always 1 point per contact, attacks rarely bounced | on the 20 Hz instants: the 20 Hz damage, bounces and blocks; a contact is found at the instant after it, up to 40 ms later than a per-tick trace would |
| Force power timers (grip, rage, protect, absorb drains, grip damage, force jump charge, seeker drone) | re-armed with "now + n", so every n + 10 ms instead of n + 50 | the 20 Hz lengths |
| Mind trick broken by an attack in view | within 4 frames (40 ms) | within 200 ms (written as a time: the frame-length variable is removed) |
| Pain sound and view kick | 10 points within one frame, which a blow spread over 5 frames rarely reaches | 10 points within a 50 ms window |
| Movers (doors, lifts) | move and crush every frame | on the 20 Hz instants; the client places them accordingly (section 6); since section 71 they move at each tick, their ends and their damage on the instants |

The scenarios: the server command `scenario` and the script `tools/gamestats/scenarios.sh` (`scenarios40.sh` until plan step 20 widened it), which compares the cases with recorded counts (section 27). Details: [progress/step-14-fixed-tick.md](progress/step-14-fixed-tick.md) sections 9 and 10, [progress/step-14-audit-100hz.md](progress/step-14-audit-100hz.md) sections 9 to 11.

</details>

### 2. One command per tick

**Before.** The client makes one command per drawn frame, and a command moves the player for the length of that frame: 8 ms at 125 frames per second, 3 ms at 333. The movement code does not give the same result for different step lengths, so the frame rate changes the jumps and the air control. The server runs each command when its packet arrives, in the order of arrival. Each command is dated with the time the client draws the world at, which is in the past: on the server every player lives in its own past, behind by its ping and its display delay. A player can hold its commands back and send up to a second of them at once. When a packet is lost, the player stops on the server until the next one.

**Now.** The client makes one command per tick, 100 per second at any frame rate; the view still turns at every drawn frame. Every command moves the player for 10 ms. The server runs exactly one command per player at each tick, the one made for that tick. To make that possible the client runs a second clock, the command clock, slightly ahead of the server: far enough for a command to arrive just before its tick. The server tells the client in every snapshot how early its command arrived (the input margin), and the client speeds its clock up or slows it down by a few percent to keep that margin small.

- Order within a tick: the players run from the lowest client number to the highest at one tick and in the reverse order at the next, so of any two players each is first every other tick.
- A command that arrives after its tick gets no movement, and what it newly pressed (a button, a jump, a force power) goes into the next one: a short press acts a tick late instead of being lost.
- A tick without a command runs the previous one again, for 250 ms at most, then an empty one: a lost packet no longer stops the player, a lost connection does.

**Why.** Equality: the same movement for everyone, every player at the same time on the server, no way to bank commands. It is also what lag compensation by tick would need (planned as step 14 part 8, dropped).

**Gain.**

- The same movement step for every player, by construction (not re-measured as jump heights in game).
- Measured on the test server (ping 20 ms): every tick ran with the player's own command, except 1 or 2 in 100 s. With 5 % of the client's packets lost: 0.34 % of the ticks without it.
- A charged shot is fair: the charge's start and the server's clock are now the same clock. In OpenJK a charge was longer by the player's latency.
- A third of the commands to predict and to run at 333 frames per second.
- Cost: a key acts at the next tick, 5 ms on average, against 4 ms at 125 frames per second and 1.5 ms at 333 with a command per frame.

<details>
<summary>Technical details</summary>

| | OpenJK | this branch |
|---|---|---|
| Commands made | one per frame (`CL_CreateNewCommands`), dated `cl.serverTime`, the drawn time | one per tick of the command clock, made as the clock enters the tick with the input gathered over the tick before, dated with the time that tick ends; below 100 frames per second a frame makes several, and its generic command (a style change, a force power) goes in the first only |
| Command clock | none | `cl.cmdTime = cls.realtime + cl.cmdTimeDelta` (`client/cl_cgame.cpp`). The client keeps the margins of the last 2 s (64 slots of 32 ms) and moves the clock to where the second smallest is 3 ms (`CMD_MARGIN_MSEC`), by at most about 6 % faster or 7 % slower (Counter-Strike 2's limits), or at once at a connection or when the target is more than 100 ms away |
| Input margin | none | measured by the server in real time between a command's arrival and its tick, sent once in the next snapshot (one byte until the tables are retrained; to the millisecond up to 64 ms either way, steps of 8 ms beyond; `INPUT_MARGIN_NONE` when nothing was measured) |
| Commands run | on arrival, in `SV_UserMove` | kept in a buffer per client (`SV_INPUT_BUFFER` 256 commands), run by `SV_RunClientCommands` in the tick loop after the bots' commands and before the game frame (`server/sv_client.cpp`) |
| Order of the players | the packets' order of arrival | rising client numbers at one tick, falling at the next; the bots before the players, in the order of their numbers; the saber and the force powers from client 0 to 31 on the 20 Hz instants, as OpenJK |
| A late command | cannot exist | no movement time; its new presses (buttons, jump, generic command) go into the next command run, as Counter-Strike 2 does |
| No command | the player does not move; with `g_forceClientUpdateRate` 250 an empty command after 250 ms | the last command again (without its generic command) for 250 ms, then an empty one every tick |
| Commands held back | up to a second of them can be sent at once, and all run on arrival | one command runs per tick; a command dated more than 1 s ahead is not kept |
| `g_synchronousClients`, `g_forceClientUpdateRate` | cvars | removed (`G_RunClient` too): every player runs one command per tick and the client always predicts |
| Commands the client keeps | 64 (`CMD_BACKUP`); "Connection Interrupted" past them | 256, that is 2.56 s |
| Times the movement code writes (weapon charge, rocket lock, zoom) | on the client's past clock | on the game's clock; cgame compares them with the command clock (`cg.cmdTime`) instead of the drawn time |
| Random numbers of the movement code | seeded with the command's time | seeded with the command's tick (`PmoveSingle`, `game/bg_pmove.c`) |
| A move of -128 (the keys give -127 to 127; mouse or joystick sums, or a modified client, can give -128) | read back as -127 by the server | never made: the client's bound (`ClampChar`) is -127 to 127, and the server turns a -128 it receives into -127 |

Measured in game (13 November 2026, `svnetstats` and `netstats`):

| | ticks run with the player's command | commands after their tick | client packets lost |
|---|---|---|---|
| local server, 125 frames per second | 10,383 of 10,383 | 0 | 0 |
| local server, 333 frames per second | 10,418 of 10,418 | 0 | 0 |
| test server, 125 frames per second | 9,384 of 9,385 | 1 | 0 |
| test server, 333 frames per second | 10,104 of 10,106 | 2 | 0 |
| test server, 125 frames per second, 5 % of the client's packets dropped | 13,218 of 13,263 | 43 | 659 |

`cg_showmiss` also prints "shown flicker" when an animation or the crouch shown goes back and forth over three frames, and "anim miss" when a snapshot's animations differ from those the client predicted for the same command time. Details: [progress/step-14-fixed-tick.md](progress/step-14-fixed-tick.md) section 11.

</details>

### 3. Commands made at the start of the tick

**Before.** A command is made when a frame is drawn. A key pressed just after a frame waits for the next one, so the wait depends on the frame rate: on average 5 ms at 100 frames per second, 4 ms at 125, 1.5 ms at 333.

**Now.** The command of a tick is made and sent at the moment the tick begins, between two drawn frames if need be: the game then reads the keys and the mouse and sends the packet, without drawing.

**Why.** The client is for every player. A delay that depends on the frame rate favours the players with the fastest machines.

**Gain.** Measured on the test server (ping 20 ms):

| frames per second | input margin on the server | lowest | commands after their tick |
|---|---|---|---|
| 100 | 3.6 ms | 1 ms | 0 |
| 125 | 3.7 ms | 2 ms | 0 |
| 333 | 3.8 ms | -1 ms | 2 of 9,017 |

- The same delay from a key to the server at every frame rate.
- Against one command per tick made at the drawn frames (this branch before the change, 125 frames per second): the margin was 7.3 ms, so a key reaches the server 3.6 ms sooner on average, and your own player is drawn 8 ms less ahead of the others (20 ms instead of 28).
- The packets leave at the ticks, so the ping is steady and the server codes its snapshots against a base one message newer.
- Cost: the wait before a tick ends with a busy loop of up to a millisecond, up to a tenth of a core more on the player's machine. The mouse filter (`m_filter`) and the mouse acceleration read the mouse at the ticks too, so on shorter spans at a low frame rate.

<details>
<summary>Technical details</summary>

- `Com_Frame` (`qcommon/common.cpp`): the wait for the next frame also ends when the command clock enters a tick (`CL_NextCommandMsec`). The input alone then runs, `CL_InputTick` (`client/cl_input.cpp`): the system's events, the key binds (skipped while a `wait` command counts frames), the view's turn, the tick's command and its packet.
- The frames still make the commands that are due when they run (a frame rate with no wait). Since 28 December 2026 a tick that begins while a frame is drawn has its command made just before that frame (section 89).
- Not with a scaled or a fixed time (`timescale`, `fixedtime`), in a demo or in a pause.
- The input code measures on a clock of its own (`s_inputTime`) instead of the frame's time: the keys' held time, the time since the input was last read, the time since the last command.
- The dedicated server has the two functions as stubs (`null/null_client.cpp`).
- Details: [progress/step-14-fixed-tick.md](progress/step-14-fixed-tick.md) section 14.

</details>

### 4. Display delay of the other players computed

**Before.** The client draws the world slightly in the past, so that it nearly always holds a snapshot before and after the drawn time. OpenJK's rule moves the client's time forward a little at each snapshot and back when a frame comes too close to the newest one: it settles about 5 ms further back than needed, and with jitter it often passes the newest snapshot and guesses. The player can shift the result by up to 30 ms with `cl_timeNudge`; a negative value means guessed positions, and an edge over a player who does not use it.

**Now.** The client measures, for the last 2 s, how close to the newest snapshot it could have drawn without passing it, and stays 2 ms behind that. On a link with jitter or loss the delay grows by itself, by about the jitter. `cl_timeNudge` is removed.

**Why.** The least delay that still shows real positions, the same rule for every player, no setting.

**Gain.** Measured with `netstats` (delay behind the newest snapshot when it arrives; a frame "past the newest snapshot" is a guessed one):

| | delay | jitter | frames past the newest snapshot |
|---|---|---|---|
| local server, 125 frames per second | 7.8 ms | 2 ms | 0 of 7,320 |
| local server, 333 frames per second | 10.5 ms | 1 ms | 0 of 7,948 |
| test server, 125 frames per second | 7.3 ms (7.0 ms in a later session) | 0 ms | 0 of 5,457 |
| test server, 333 frames per second | 11.4 ms (10.6 ms in a later session) | 1 ms | 0 of 8,110 |
| test server, 125 frames per second, 2 % of the snapshots dropped | 14.5 ms | 8 ms | 28 of 6,943 (0.4 %) |
| test server, 125 frames per second, 9 % dropped | 19.5 ms | 16 ms | 38 of 7,321 (0.5 %) |
| the same server at 20 Hz, this branch's first rule, no loss | 53.0 ms | 2 to 4 ms | 0 of 2,734 |
| the same at 20 Hz, 9 % dropped | 102.8 ms | 4 ms | 7 of 1,153 (0.6 %) |

- The delay depends on the frame rate: no frame is drawn past the newest snapshot, so the last frame before the next snapshot arrives sets it. At 100 frames per second a frame lasts exactly one snapshot interval, and the delay moves between about 2 and 10 ms over a game (2.1 ms measured in one session).
- OpenJK's own rule was not measured: about 55 to 56 ms at 20 Hz, computed from its code.

<details>
<summary>Technical details</summary>

| | OpenJK | this branch |
|---|---|---|
| Rule (`CL_AdjustTimeDelta`, `client/cl_cgame.cpp`) | 1 ms forward at each snapshot, 2 ms back after a frame within 5 ms of the newest snapshot: it settles where that happens in one interval out of three | at every frame the client's time must not pass the newest snapshot's. Each interval between two snapshot arrivals gives a sample: how far ahead the last frame before the next snapshot could have been. The client keeps the smallest sample of each of the last 64 slots of 32 ms and aims 2 ms under the second smallest |
| Speed of the correction | 1 ms forward or 2 back per frame that brought snapshots | at most about 6 % faster or 7 % slower than real time |
| A late snapshot | pushes the client past the newest snapshot | one in 2 s does not raise the delay, two do |
| Loss | no rule | a lost snapshot gives a lower sample, so loss that comes more than once in 2 s raises the delay by itself |
| An interruption of more than 100 ms | | gives no sample |
| A jump of the server's clock (`map_restart` runs three frames of 100 ms) | the client drifts back in a few snapshots | followed at once, measured on the second snapshot that shows it |
| The player's choice | `cl_timeNudge`, -30 to 30 ms | removed. Debug cvars `cl_debugInterpForce` and `cl_debugInterpDelay` force a delay; they are cheat-protected (reset unless the server sets `sv_cheats 1`) |
| The client's own ping (`snap.ping`, the lagometer) | over its last 32 packets, with the last frame's time: 999 above 320 ms of round trip at 100 Hz, up to a frame short | over its last 256 packets, in real time |

The first rule of this branch (plan step 11) took the second latest arrival of the last 64 snapshots minus a full interval, plus one interval above 5 % of loss. The present one (plan step 14, part 4e) gives 5 to 8 ms less delay at 60 and 125 frames per second and about 1 ms less at 333, simulated on the same arrivals (`tools/clock/sim_clock.py`). Survey of what other games do: [surveys/network-settings.md](surveys/network-settings.md), point 5. Details: [progress/step-14-fixed-tick.md](progress/step-14-fixed-tick.md) section 11, "4e".

</details>

### 5. Other players never guessed

**Before.** With the defaults (`cg_smoothClients 1`, `g_smoothClients 1`) another player is drawn between two snapshots when the next one has arrived, and carried on by its speed for up to 50 ms when it has not: a guess, wrong if the player turned. Its drawn position is also smoothed: at each frame it moves half of the remaining distance, so a moving player is drawn behind by a frame of its movement, and a sudden change of direction is spread over 3 to 4 frames.

**Now.** The other players and the NPCs are always drawn between two snapshots, without smoothing. While a snapshot is missing a player stays at its last real position. Both cvars are removed.

**Why.** The least delay comes first, and nothing is guessed. With 100 snapshots per second the smoothing has nothing left to hide.

**Gain.**

- The other players are drawn a frame sooner: 8 ms at 125 frames per second, 17 ms at 60.
- A change of direction shows at once.
- Cost: with loss, a player stops for the length of the missing snapshot (10 ms each) instead of sliding on. Tested in game with 30 % of the snapshots dropped: playable, nothing wrong reported.

<details>
<summary>Technical details</summary>

- cgame: `CG_CalcEntityLerpPositions` (`cgame/cg_ents.c`) always interpolates, which is what `cg_smoothClients 0` did. The filter on the drawn origin (`cgame/cg_players.c`) is gone; it stays for a player held or thrown by another.
- Game module: `g_smoothClients` is removed and the player's entity state keeps the form of its default (the velocity and the command's time, `BG_PlayerStateToEntityStateExtraPolate`). So the messages do not change: the same bytes, and the form the codec's position prediction and tables were made for (since section 68's extrapolation's review, its `trDuration` the server's bound of 250 ms in place of 50).
- This removal takes the other value than the default of `cg_smoothClients`,'s decision, against the usual rule (a removed cvar keeps its default's behaviour).
- Details: [progress/step-14-fixed-tick.md](progress/step-14-fixed-tick.md) section 13.

</details>

### 6. Prediction of your own player

**Before.** The client predicts your own player with the same movement code as the server, and corrects it when the server's answer differs. Nothing measures how often it differs beyond the position. Several things make it differ:

- on a lift at a server rate above 20 Hz, the client and the server do not place the lift at the same height;
- an animation left and taken again within one step is restarted by the server only;
- some values the movement code keeps from one step to the next are not sent, and start from zero at every snapshot;
- under loss, the client predicts from an older snapshot than the newest it holds.

**Now.**

- A measuring tool, the console command `predictmiss`, compares the whole predicted state of the player with the server's, field by field, at every tick.
- The lifts and doors are placed where the server has them, for your own player, for the other players and for the items standing on them.
- The server's animation rule is applied in the prediction, and the disruptor's zoomed animation is no longer restarted at every step.
- The unsent values are carried over from the client's own prediction.
- Under loss, the prediction starts from the newest snapshot received.
- Your own player is drawn between its last two predicted ticks, at the frame's exact time.
- Your own sounds and effects (a jump, a saber ignited, a hit taken) are played even in a frame where the server has already run every command the client made, which is common on a local server or at a very low ping below 333 frames per second.

**Why.** Every prediction error that can be removed is removed; what is left is what only the server can know.

**Gain.** Measured with `predictmiss` on the test server (ping 20 ms):

| | before the fixes (22,938 ticks) | after (9,696 ticks) |
|---|---|---|
| Ticks where the position differs | 0.6 %, two thirds of them standing on a lift (up to 25 units) | 0.4 %, all in contact with another player (1.0 unit on average, 2.5 at most) |
| On a lift | a fall predicted at every tick | none |
| Zoomed with the disruptor | an animation difference at every tick | none |

- Every field is predicted right in more than 97 % of the ticks. What differs most is what the game decides on the server: the force's regeneration, the jetpack's fuel, the idle animation, hits, blocks, deaths.
- With 20 % of the snapshots dropped: 17,634 frames predicted from a newer snapshot, and one position difference in 13,484 ticks (a respawn).
- Not removed: the contact with another player. The client collided with the others where it drew them (the past), the server where they are; since section 68 the client collides with them where the newest snapshot has them.

<details>
<summary>Technical details</summary>

| | OpenJK | this branch |
|---|---|---|
| Movers for the client's collisions | placed at the snapshot's time, the same as the server's while a snapshot comes per server frame | placed at the server's last 20 Hz instant (`CG_MoverTime`, `cgame/cg_predict.c`): the server moves its movers on the instants only (section 1); since section 71 at each tick (`CG_PredictMoverTick`), `CG_MoverTime` and `CG_CarryWithMover` gone. Also for the ride of the local player, for the other players and entities standing on a mover (`CG_CarryWithMover`, `cgame/cg_ents.c`), for a spectator, a followed player and a demo |
| An animation left and taken again within one step | restarted by the server only (`BG_StartLegsAnim`, `BG_StartTorsoAnim`, `game/bg_panimate.c`) | the prediction applies the same rule, with the animations the command starts from |
| Zoomed with the disruptor | the torso animation is left and taken again at every movement step, on both sides, so its restart bit changes at every tick and is sent at every tick | the animation is kept (`PM_TorsoAnimation`, `game/bg_pmove.c`; shared code, so the server too) |
| Fields of the player state that are not sent (187 of its 388 words) | 0 at every snapshot | those the movement code keeps between steps (force jump drain delay, zoom lock time, use delay, rocket lock time, jump pad frame) are taken from the client's own prediction of the snapshot's tick (`CG_CarryUnsentFields`), unless a respawn or a teleport lies between |
| Snapshot the prediction starts from | cgame's next snapshot, the first one after the drawn time | the newest one received, when it is ahead (`CG_SnapshotAhead`); not across a teleport, a respawn, a change of followed player, a vehicle boarded or left, or a map restart |
| Between two movement steps | the player is predicted up to each frame's time | the predicted states of the last 64 command times are kept; the player is drawn between the newest tick and the one before at the frame's time (`CG_InterpolateTicks`): position and velocity interpolated, the rest the newest tick's, the view angles of the frame, except on an axis the movement holds (wall run, lunge, jump attack). A pilot is drawn at the newest tick |
| Prediction error check | before each replayed command | one more turn after the newest command: with a command per tick, a frame that brings a snapshot and no new command had no check |
| Held view compared | | on 16 bits, the width the field is sent with |
| Measuring tools | `cg_showmiss`: position and animations | also `predictmiss`: writes `predictmiss.txt` with every word that differs, the position differences sorted by cause, and the first cases in full; `tools/predict/ps_fields.sh` puts the field names |

Decided, not done: the force power levels the movement code reads (saber defence, throw, offence) are not sent, so the client predicts with level 0 (the saber's delay after a block: 700 ms predicted for 250); a block came 5 times in 224 s of fights. They are added to the format with plan step 13. A cache of predicted states was measured and not kept (the replay costs 0.27 % of a core at 125 frames per second and 0.51 % at 333 at a ping of 21 ms). Details: [progress/step-14-fixed-tick.md](progress/step-14-fixed-tick.md) sections 11 and 14.

</details>

### 7. Ping measured in real time

**Before.** The server counts a message's round trip on its frame clock, which moves once per frame: steps of 50 ms at 20 Hz. Every packet that acknowledges the message overwrites the time, so the last one counts, not the first. The history holds 32 messages: above a round trip of 1.6 s at 20 Hz (800 ms at 40 Hz) no message is acknowledged within it and the ping shows 999.

**Now.** The real time when the message leaves and when the first packet acknowledging it arrives, over the last 256 messages.

**Why.** The ping is the measure the players read and the server uses (to send a lost command again); it should be the real round trip.

**Gain.** The ping is exact and steady, and measured up to a round trip of 2.56 s. On the test server it shows 19 to 21 ms.

<details>
<summary>Technical details</summary>

| | OpenJK | this branch |
|---|---|---|
| When a message was sent | `svs.time`, the server's frame clock | the real time (`Sys_Milliseconds`) |
| When it was acknowledged | `svs.time` again, written by every packet acknowledging it | the real time of the first packet acknowledging it |
| Messages measured | the last 32 (`PACKET_BACKUP`), in the frame history | the last 256 (`SV_PING_WINDOW`, the window of the client's 8-bit acknowledge), in a history of their own |
| An acknowledge older than the history | could write into the frame of a newer message | ignored |
| "Not acknowledged yet" | a time of -1 (any time at or below 0 counted as none) | an explicit flag |

The ping is the average over the acknowledged messages among the last 256 (`SV_CalcPings`). It holds the network round trip, the wait for the client's next packet (up to a tick) and the processing.

</details>

### 8. Network settings removed

**Before.** The player sets `rate` (bytes per second), `snaps` (snapshots per second), `cl_maxpackets` (packets per second) and `cl_packetdup` (commands repeated against loss), and the server has policies to bound them. A wrong value costs delay or lost commands, and the right one depends on the server.

**Now.** None of them exists. Every client gets a snapshot per tick and sends a packet per tick; each packet repeats the commands of the 2 packets before it; the timeouts are fixed.

**Why.** One of the goals: a value that needs no measuring is a constant, a value that depends on the link is computed (section 4), and what must not be bypassed is enforced by the server. Recent competitive games do the same ([surveys/network-settings.md](surveys/network-settings.md)).

**Gain.**

- Nothing to set, on any link, and no setting that gives an edge.
- Two client packets lost in a row cost no command (one in OpenJK).
- A dead client frees its slot after 30 s instead of 200.

<details>
<summary>Technical details</summary>

| cvars | OpenJK | this branch |
|---|---|---|
| `rate`, `snaps` (client); `sv_clientRate`, `sv_ratePolicy`, `sv_minRate`, `sv_maxRate`, `sv_lanForceRate`, `sv_snapsMin`, `sv_snapsMax`, `sv_snapsPolicy` (server) | the client asks, the server's policies decide; LAN clients unlimited | removed. A snapshot per tick for every client. A fixed rate of 200,000 bytes per second (`SV_CLIENT_RATE`) only paces what is sent in several fragments (a gamestate, a download, a very large snapshot): a single message counts at most 1,500 bytes, which the rate clears within a tick. The server's `status` loses its `rate` column |
| `cl_maxpackets`, `cl_lanForcePackets` | at most 63 packets per second, as a minimum gap checked once per frame; every frame on a LAN | removed. One packet per tick, 100 per second (`MAX_PACKET_RATE`), and one per frame until the first snapshot. The server decodes at most 110 per second on average (`SV_PACKET_RATE`, 10 % above the client's rate, whose clock may run slightly faster), with a burst of 100 (`SV_PACKET_BURST`), and drops the rest unread (`svnetstats` counts them) |
| `cl_packetdup` | 1: each packet repeats the commands of the previous packet | removed: always 2 (`CL_PACKET_DUP`). A repeated command costs 1.5 to 1.9 bytes (measured) |
| `cl_timeout`, `sv_timeout` (200 s), `sv_zombietime` (2 s) | cvars | removed: 60 s while connecting or loading, 30 s in the game (`TIMEOUT_CONNECTING`, `TIMEOUT_ACTIVE`, both sides), 2 s of zombie state (`SV_ZOMBIE_TIME`) |
| `cl_timeNudge` | -30 to 30 ms | removed (section 4) |
| `sv_fps` | 40 | removed (section 1) |

- Configuration files that still set a removed cvar are harmless: the value is stored and never read.
- The UI's `ui_setRate`, which set `cl_maxpackets` and `cl_packetdup` from `rate`, is removed; the game's menus have no network setting.
- The game module no longer advises `/snaps`; its userinfo validation no longer knows `rate` and `snaps`; bots no longer send them; cgame no longer sets `snaps`.
- `g_userinfoValidate` is a bit mask indexed by the position of each checked field, so removing the two fields moves the bits after them. Its default becomes 6291455 (the same checks as OpenJK's 25165823). A server configuration that still stores the old value turns on the extended ASCII check (names with accents refused) until the cvar is reset (`reset g_userinfoValidate`).
- Details: [progress/step-11-settings.md](progress/step-11-settings.md).

</details>

## B. Precision: the same game on every machine

These changes are in the game module and cgame (`src/codemp/game/`, `src/codemp/cgame/`) and in the shared math code. The interface between the engine and the modules is unchanged, but the server's game module and the client's cgame must come from the same source, since cgame predicts the movement with the same code.

### 9. Player velocity never rounded

**Before.** After every movement step the player's velocity is rounded to whole units per second (`pmove_float 0`, the default). The rounding adds up differently with the length of the step, which is the length of a drawn frame: hence the higher jumps at 125 and 333 frames per second. A Windows client and a Linux server did not round a half the same way, which gave prediction errors of up to 2.7 units. Two more cvars, `pmove_fixed` and `pmove_msec`, could force a fixed step for everyone.

**Now.** The velocity is never rounded and the three cvars are removed. With section 2, every player moves in steps of 10 ms.

**Why.** No loss of precision: the client gets the velocity the server holds. And equality: the movement must not depend on the frame rate or on the system.

**Gain.**

- The same jump for everyone.
- A Windows client and a Linux server agree: at most 0.0006 to 0.0009 unit of difference in the movement test, 100 times under the threshold of a prediction error (measured before the math functions were made identical, section 11).
- Cost: 6.5 bytes more per message with bots (6.1 estimated on recorded games), because the tables were trained on rounded velocities; retraining on this build's games (plan step 13) should lower it.
- What it implies: the jumps of 125 and 333 frames per second are gone, and a jump designed for them on a map may no longer pass.

<details>
<summary>Technical details</summary>

| cvar | what it did | OpenJK default | this branch (no cvar) |
|---|---|---|---|
| `pmove_float` | 0: the velocity is rounded to whole units per second at the end of every step. 1: it is kept exact | 0 | always exact |
| `pmove_fixed` | 0: one step per command, as long as the time since the previous command (cut into pieces of at most 66 ms). 1: steps of exactly `pmove_msec` for everyone | 0 | one step per command; every command lasts one tick, 10 ms (section 2) |
| `pmove_msec` | the length of the fixed step of `pmove_fixed 1`, 8 to 33 ms | 8 | not used |

| | velocity rounded (OpenJK default) | velocity exact (this branch) |
|---|---|---|
| Jump height | depends on the frame time | the same for everyone |
| Windows client (MSVC) against Linux server (GCC) | up to 2.7 units of prediction error; with the rounding rule fixed (section 10), 0.0001 to 0.0002 unit in the test, but a rounding can still flip by 1 unit per second | at most 0.0006 to 0.0009 unit, no flip possible |
| Legs of a player pushing against a wall or another player | the velocity the push leaves (under 0.5 unit per second) rounds to 0: the legs stay straight | the legs turn to the velocity's direction only from 1 unit per second on the ground (`BG_G2PlayerAngles`, `game/bg_pmove.c`: the speed under which the movement code takes a player as stopped). Without that threshold the few hundredths of a unit per second the push leaves sideways turned the legs up to 60 degrees, on the client and in the server's model for saber hits |

A mod that takes this game code loses the three `pmove_*` cvars; a mod with its own game code keeps its own physics, as long as its game and cgame match each other. The trap and `Sys_SnapVector` stay in the module interface.

</details>

### 10. Missiles exact and one rounding rule

**Before.** The game rounds a missile's launch point, its velocity and its impact and explosion points to whole units. The rounding function itself differs between compilers: it truncates on most, rounds to the nearest on 32-bit Windows, and the engine's own version rounds a half away from zero with MSVC and to the even number elsewhere.

**Now.** Missiles are not rounded. What is still rounded (events, dropped items, the spawn point) is rounded to the nearest, a half to the even number, on every compiler.

**Why.** The client sees the trajectory the server computes, and a Linux server and a Windows server place things the same way.

**Gain.** Exact trajectories for 0.5 byte more per message on recorded games.

<details>
<summary>Technical details</summary>

| what | OpenJK | this branch |
|---|---|---|
| Missile launch point, velocities, impact and explosion points | rounded to integers (`SnapVector`, `SnapVectorTowards`) | exact |
| `SnapVector` (events, dropped items, spawn point) | truncation, except MSVC 32-bit: nearest | to nearest, ties to even, on every compiler, the rounding mode forced as in `Sys_SnapVector` (the base game's Linux build truncated: its values move by at most 1 unit) |
| `Sys_SnapVector` (the engine's) | ties away from zero with MSVC, to even elsewhere | to even everywhere; no movement call uses it now, kept consistent for any module that does |

Files: `src/shared/qcommon/q_math.c`, `src/shared/sys/snapvector.cpp`. The findings: [progress/snapvector-rounding-report.md](progress/snapvector-rounding-report.md). The base game's code, OpenJK's and the fix side by side, for a merge request upstream: [progress/step-06-cpp-codec.md](progress/step-06-cpp-codec.md), part F.

</details>

### 11. Same math functions on every platform

**Before.** OpenJK calls the system's sine, cosine, arc tangent, power and the like. No standard fixes their last bit: it differs between Linux versions, between Windows versions, between 32 and 64-bit programs and between processors. A Windows client and a Linux server therefore do not compute the same movement, and two Linux servers running the same program do not compute the same game.

**Now.** All the code, the single player and Jedi Outcast included, calls one set of functions, built on a library whose results are the correctly rounded ones (LLVM libc). Reading a number from text (a cvar, a map entity) goes through it too, and pi is the same number on every system.

**Why.** Identical results on Linux and Windows, which the prediction, the scripted tests and the comparison of two servers all need.

**Gain.** The same bits on every compiler, system and processor measured (10 builds and the test server). With section 12, the 40 scripted fights give the same counts with clang, MSVC and GCC, on Windows and on Linux.

<details>
<summary>Technical details</summary>

| what | OpenJK | this branch |
|---|---|---|
| `sin`, `cos`, `tan`, `asin`, `acos`, `atan`, `atan2`, `log`, `log2`, `pow` and their float versions, everywhere in the multiplayer code and `shared` (game, cgame, UI, client, server, botlib, renderers, sound; not the two third-party libraries inside rend2) | the C library's | one entry point, `src/shared/qcommon/q_libm.h` (`Q_sinf`, `Q_sin`, `Q_atan2f`, ...), implemented in `q_libm.cpp` on LLVM libc's correctly rounded functions (`libs/llvm-libc`); each call keeps its precision |
| `Q_rsqrt` (inverse square root) | Quake's approximation, about 0.2 % off | `Q_rsqrtf`, correctly rounded |
| `Q_acos`, `Q_asin` | the C library's with a clamp that never applied | the entry point's |
| `Q_powf(float, int)` | an integer power by repeated multiplication, used by the third-person camera | removed; the name is the entry point's real power, called with the same whole exponent |
| `Q_log2(int)` | integer logarithm | renamed `Q_ilog2` |
| `sqrt`, `floor`, `ceil`, `fabs`, `fmod`, `round`, `lrintf`, `isnan`, `isfinite` | the C library's, called directly | through the same entry point, as inline calls to the C library (IEEE 754 fixes their results) |
| Trigonometry of angles in degrees (`AngleVectors`, `RotatePointAroundVector`, the sine trajectories, field of view, effects) | degrees converted to radians in float, then `sin`, `cos`, `tan` | `Q_sinpif`, `Q_cospif`, `Q_tanpif` of the angle in half turns: exact at multiples of 90 degrees (the radians path differed from the exact result on 1.5 million of 2.1 million angles) |
| Angles from vectors (`vectoangles`, `vectoyaw`, the movers' arc) | `atan2`, `atan` or `acos` in float, times 180 over a float pi | `Q_atan2degf`, `Q_atandegf`, `Q_acosdegf`: computed in double, rounded to float once |
| Vector lengths and normalisation | in float, each operation rounded | in double, each result rounded to float once |
| Text to numbers: `atof` (318 calls, the cvars included), `strtod`, the `sscanf` of floats in map entities, vehicle, effect, ICARUS and BSP strings (28) | the C library's: Windows rounds a decimal exactly halfway between two floats away from even, Linux to even | `Q_atof`, `Q_strtod`, `Q_strtof`, `Q_ScanFloats` on LLVM libc's correctly rounded parser |
| `a * b + c` fused into one instruction | allowed (GCC and Clang do it when the target has the instruction) | `-ffp-contract=off`; no effect on today's builds |
| `cg_smoothCamera` | 0 (default): the third-person camera's damping uses an integer power; 1: the real power | removed: always the damping of 0, computed by the entry point's power function |
| The single-player games (Jedi Academy and Jedi Outcast: game, cgame, UI, engine, renderer, MP3 decoder), plan step 18 | the C library's (about 1,180 calls) | the same entry point, each call at the precision the compiler chose (`sin` of a float calls the float function); the `sscanf` of floats (43) through the same parser |
| Pi | `M_PI`: a float on Windows (`q_math.h`), a double on Linux (glibc), so the seeker drone's orbit, a pendulum's period, the fields of view and effects of cgame and the renderer were computed differently on the two systems | `Q_PI`, a double everywhere, as Linux computed; the calls whose arguments use pi take the double function |

Survey, measurements and choice: [surveys/deterministic-math.md](surveys/deterministic-math.md).

</details>

### 12. Same random numbers on every platform

**Before.** Three generators: Raven's (15 bits, biased ranges), the system's `rand()`, which gives another sequence on Linux and on Windows, and a special one for the saber's choices in the movement code. A Linux server and a Windows server therefore play differently. The connection challenges come from `rand()` and the clock.

**Now.** One generator (xoshiro128++), the same numbers on every platform, without bias, in the multiplayer and the single player alike. The connection challenges come from the system's secure random bytes.

**Why.** Identical results everywhere; and a challenge an attacker cannot guess.

**Gain.** The same game on Windows and Linux for the same seed: a run can be replayed exactly (`com_debugSeed`, section 37).

<details>
<summary>Technical details</summary>

| what | OpenJK | this branch |
|---|---|---|
| Generators | `holdrand` (MSVC's LCG, behind `Q_irand`, `Q_flrand`, `irand`, `flrand`), the C library's `rand()`, `PM_irand_timesync` | one entry point, `src/shared/qcommon/q_rand.h`: xoshiro128++ seeded through SplitMix64, unbiased integer ranges (Lemire), 24-bit floats |
| The saber's choices in the movement code (`PM_irand_timesync`) | drawn by overwriting the command's time (section 24) | from a state seeded with the command's tick; the base game's effective range kept |
| `g_randFix` | how `RandFloat` scaled `rand()`: 0 as the base game, 1 (default) the correct range; its Linux branch never compiled, so Linux servers got values far outside the range | removed: the default's correct range, from the entry point |
| Connection challenges, pure checksum feed | `rand()` and the clock | the system's random bytes (`Com_RandomBytes`) |
| Two draws in one expression | three places (section 24) | none; `tools/rng/unsequenced.py` lists such statements |
| The single-player games, plan step 18 | `rand()` (62 calls) seeded by the game, the engine's and the renderer's never or by the clock; `Q_irand` never seeded, the same draws at every launch | the entry point, its streams seeded as in multiplayer (the game by its seed, the engine from the system's random bytes, the renderer by the clock): the draws change from one launch to the next; the renderer's noise table from a fixed seed, one file for both games |

Survey and measurements: [surveys/random-numbers.md](surveys/random-numbers.md).

</details>

## C. Network format and memory

### 13. Messages from the server coded by a new codec

**Before.** The server writes each message (snapshot, server commands, gamestate) field by field into a bit stream compressed with one fixed Huffman table. A changed value is written in full.

**Now.** A new library, `netcodec`, builds every message. It knows each kind of field: it codes a value against its previous value or against a prediction (a position from the velocity, a time from the snapshot's time, an angle from its last two values), with statistics learnt on real games.

**Why.** Fewer bytes for the same values, so that 100 snapshots per second stay cheap; and exact values, where the old format cut some to their field width.

**Gain.**

| measurement | OpenJK's format | netcodec | ratio |
|---|---|---|---|
| 20 recorded games kept out of the training (maps not used for it), all messages | about 24 MB | 9.24 MB | 0.385 |
| the same, snapshots only | 155.1 bytes per snapshot | 66.9 | 0.432 |
| in game at 100 Hz, test server with 18 bots, the same messages in both formats | 264.6 to 419.2 bytes per message | 112.7 to 171.0 | 0.417 |

- Coding takes about 0.38 and decoding about 0.56 of OpenJK's time on the same messages (clang; the encoder is another 8 to 14 % faster since section 18).
- Every compiler (MSVC, GCC, Clang, 32 and 64 bits) produces the same bytes, checked by tests on each build.
- Tested in game with 5 % and 20 % of the server's messages dropped, and with a Linux server played from a Windows client over the Internet: no message the client could not decode.

<details>
<summary>Technical details</summary>

| | OpenJK (`msg.cpp`, `huffman.cpp`) | this branch (`src/codemp/netcodec/`; `server/sv_netcodec.cpp`, `client/cl_netcodec.cpp`) |
|---|---|---|
| Entropy coder | one static Huffman table for every byte | rANS with a separate probability table for each kind of field, trained on real games |
| Unchanged fields | one bit per field up to the last changed one, plus a count byte | only the changed fields are listed |
| Changed values | written in full, or as a 13-bit integer when integral | coded against the previous value or a prediction |
| Floats | full 32 bits or 13-bit integers | by kind: zero, integral, exact angle step, or the exact 32 bits; `-0.0` kept |
| Booleans | a "changed" bit, then the value | the "changed" flag only |
| `user*` fields of mods | 1 bit wide unless a mod widens them with `netf_overrides.txt` or `psf_overrides.txt` | coded by their C type, so the full value arrives; the overrides files are no longer read |
| Server commands | text through Huffman | each one coded against an earlier command of the same kind, token by token (and sent once: section 15) |
| Game directory (`svc_setgame`) | a separate message | carried by the next message |
| Map instance (`serverId`) | only in the system-info config string | also in every message, coded as "unchanged" (a fraction of a bit), so that the client's packets can code theirs against it |
| Input margin | none | one byte per snapshot until the tables are retrained (section 2) |
| End of message | an `svc_EOF` byte | none |
| Precision | what the field widths allow | exactly what the server holds |

- The engine hands its own data to the codec in place: the snapshots, the entity store, the command buffer, the baselines.
- Not changed: connectionless messages (`getinfo`, `getstatus`, `connect`, the master server); the choice of the base snapshot (the newest one the client acknowledged); the netchan and its fragmentation.
- OpenJK's writer is kept in the server, only to compare sizes (`sv_netcodecCompare`, section 27).
- `cl_shownet 1` still prints the packet sizes and `cl_shownet 3` the snapshot line; `cl_shownet 2` prints one line per decoded operation. The per-entity and per-field output (levels 4, -1, -2) is gone.
- A message the client cannot decode (only possible if it no longer holds the base the server used) is dropped whole; the client then asks for a full snapshot, as before.
- Details: [progress/step-06-cpp-codec.md](progress/step-06-cpp-codec.md), [progress/step-07-engine-integration.md](progress/step-07-engine-integration.md).

</details>

### 14. Packets from the client coded by the new codec

**Before.** Each client packet carries the acknowledges and the commands through the same Huffman coding, the commands scrambled with a key.

**Now.** The same codec as the server's messages. The first command of a packet is coded against the snapshot the client acknowledges (its time, its view angles, its weapon), the others against the command before.

**Why.** Fewer bytes, so that 100 packets per second cost less than OpenJK's 63.

**Gain.**

| measurement | OpenJK's format | netcodec | ratio |
|---|---|---|---|
| six recorded games over the Internet, 81,789 packets | 40.68 bytes per packet | 10.07 | 0.25 |
| in game at 100 Hz, three commands per packet | | 12.6 to 13.6 | 0.38 to 0.41 |

- 100 packets of 13 bytes per second are 1.3 KB per second of payload; OpenJK's 63 packets of 27 to 28 bytes were 1.75 KB (measured in plan step 8).
- Coding takes 0.34 to 0.40 and decoding 0.74 to 0.86 of OpenJK's time.
- The server decodes packets from anyone: the decoder bounds everything it builds, and is tested with 400,000 malformed packets on every build and with a fuzzer.
- In game: no packet the server could not decode, also with 10 % of the server's messages or 20 % of the client's packets dropped, after `map_restart` and after a server demo started in the middle of a game.

<details>
<summary>Technical details</summary>

| | OpenJK | this branch |
|---|---|---|
| `serverId`, last server message received, last server command received | three 32-bit values through Huffman | the message as its low 8 bits (the server takes the nearest number at or below its last message sent); `serverId` as "the same as in that message"; the command acknowledge against the commands that message carried |
| Client commands | text through Huffman, each with its sequence number | their count, the first sequence number against that message, the texts coded as the server's command texts |
| User commands | the first against an empty command, the others against the previous one, XORed with a key, through Huffman | the first against the snapshot of the acknowledged message, the others against the previous one, each field with its own statistics |
| User-command key | XOR with the checksum feed, the acknowledge and a hash of the last command | removed |
| End of packet | a `clc_EOF` byte | none |
| A client command longer than 1,023 characters (no client can send one) | the first 1,024 characters read, the rest read as the next fields of the packet | the packet is refused, as malformed |

- What the server does with the decoded values is unchanged: the acknowledge checks, the `serverId` checks, the client commands with the flood protection, the `sv_legacyFixes` clamps. When the commands run changes (section 2).
- The server keeps, for each client, the few values a packet is coded against for each of its last 256 messages (32 bytes each: 8 KB per client).
- The client codes against the acknowledged message only while it is sure the server has sent fewer than 256 messages since: the time since that message arrived plus the round-trip time it measures must stay under 128 message intervals (1.28 s). Otherwise, or right after a gamestate, the packet is coded without it: about twice larger (estimate), never wrong.
- A packet the server cannot decode is dropped and counted by `svnetstats`.
- `cl_nodelta` is unchanged: the client still asks for a full snapshot when it misses the last one.
- Details: [progress/step-08-client-to-server.md](progress/step-08-client-to-server.md).

</details>

### 15. Server commands sent once

**Before.** A server command (a chat line, a score update, a config string) is repeated in every message until the client acknowledges it: 2.6 times each on real games, about 60 % of the bytes of the commands.

**Now.** A command is sent once. It is sent again only when the message that carried it is lost, or together with a newer command so that they arrive in order.

**Why.** At 100 messages per second, repeating until the acknowledge would send each command many times.

**Gain.**

- Up to 4 % fewer bytes on real games.
- Measured in game: no command repeated without loss, on a LAN (ping 4 ms) and on the test server (19 ms). With 4 to 17 % of the messages dropped, 52 of 498 commands were sent again.
- Cost: a command in a lost message arrives about one ping later than with the repeats. The command buffers are twice larger (256 KB per client on the server, 512 KB on the client).

<details>
<summary>Technical details</summary>

| | OpenJK | this branch |
|---|---|---|
| A command not yet acknowledged | in every message | in one message; again when nothing is heard of that message after twice the ping plus a client packet interval (10 ms), or when a newer command is sent |
| `MAX_RELIABLE_COMMANDS` (`qcommon/qcommon.h`) | 128 | 256: a command is coded against an earlier one up to 127 commands back, so both sides must hold at least 256 to share the reference. The client-to-server buffer uses the same constant |
| Client dropped when this many server commands are unacknowledged | 129 | 257 |

`svnetstats` counts the commands sent and the repeats, by cause. Details: [progress/step-10-acks-reliable.md](progress/step-10-acks-reliable.md).

</details>

### 16. Lost gamestate sent again quickly

**Before.** While a client waits for the gamestate (the first large message of a connection), it sends one packet a second. The server learns that a fragment was lost only from those packets, so a loss costs a second or more.

**Now.** The client sends at its normal rate while it waits.

**Why.** A connection should not hang on one lost fragment.

**Gain.** A lost fragment costs about a round trip. Tested: the connection is immediate with 30 % of the messages dropped.

<details>
<summary>Technical details</summary>

`client/cl_input.cpp`: the packet rate while awaiting the gamestate. The connection's own fixed delays stay (`RETRANSMIT_TIMEOUT`, `sv_reconnectlimit`). Details: [progress/step-10-acks-reliable.md](progress/step-10-acks-reliable.md).

</details>

### 17. Snapshot history of 128 messages

**Before.** A snapshot is coded as the differences from an older one the client has confirmed (its base). Both sides keep the last 32 snapshots, so the base is at most 29 messages back. When the client's confirmation is older than that, the server sends a whole snapshot, in several fragments.

**Now.** Both sides keep 128 snapshots: a base up to 125 messages back.

**Why.** At 100 messages per second, 29 messages are 290 ms. A player with a long ping, or in a long burst of loss, would get whole snapshots at every tick.

**Gain.**

- A base is kept up to 1.25 s of round trip or of loss.
- Tested with 95 % of the server's messages dropped on the client: no whole snapshot needed, 2,171 snapshots coded against a base 9 messages back or more.
- A client that stands still for a moment (a load, a hitch of the system) reads the snapshots that waited all at once: up to 1.28 s none is lost, events included (tested frozen 0.5, 1.0 and 1.2 s). With 32 snapshots, a freeze of a third of a second already lost some at 100 per second; the base game kept 1.6 s at 20.
- Cost: the client keeps 17.4 MB of entity states instead of 4.4 MB. The server's memory is in section 18.

<details>
<summary>Technical details</summary>

- `PACKET_BACKUP` (`qcommon/qcommon.h`) and `eng::kPacketBackup` (`netcodec/engine.h`): 32 to 128. The rest follows: the server's snapshots per client, the codec's frames, the versions kept of each entity (`SV_SNAPSHOT_TICKS`), the client's snapshots, its entity ring (`MAX_PARSE_ENTITIES`, 8,192 to 32,768 states) and its demo frames.
- The format does not change: the base's distance is one symbol that goes up to 255. Its tables were trained on bases at most 29 messages back, so a base further back costs more bits until the retraining (plan step 13); not measured.
- A new client is built in static storage (`SV_DirectConnect`, `server/sv_client.cpp`): with 128 snapshots the structure is 896 KB, too large for the 1 MB stack of a Windows program.
- Details: [progress/step-14-fixed-tick.md](progress/step-14-fixed-tick.md) section 12.

</details>

### 18. Entity store of the server shared

**Before.** For every client the server keeps its own copy of every entity of each of its last 32 snapshots: 139.5 MB for 32 players. The copies are counted on 32 bits, and the server restarts the map before the counter wraps: after about 11.6 hours on one map with 32 players at 20 Hz, which would be 2.3 hours at 100 Hz (computed).

**Now.** The server keeps one copy of an entity's state for as long as it does not change, shared by every snapshot of every client that holds it. The counter is on 64 bits.

**Why.** A window of 128 snapshots (section 17) with a copy per client would take 558 MB. It was also to be the store lag compensation reads (plan step 14, part 8, dropped).

**Gain.**

- Memory: 69.7 MB reserved for 128 snapshots, in use only where a state was written. Measured, whole server process with 16 bots: 42 to 48 MB on Windows (57 MB at the window of 32, before the array was zeroed by the system), 82.6 MB on the Linux test server.
- No forced map restart.
- The encoder skips an entity that did not change since the base without comparing the two states (86.7 % of the entities on recorded games): encoding is 14.3 % faster with clang, 12.1 % with GCC, 8.4 % with MSVC. The bytes sent are the same.

<details>
<summary>Technical details</summary>

- `svs.snapshotEntities` holds `SV_SNAPSHOT_TICKS` (128) versions of each of the 1,024 entities; version v of entity n is at place `n * SV_SNAPSHOT_TICKS + v % SV_SNAPSHOT_TICKS` (`SV_SnapshotPlace`, `server/sv_snapshot.cpp`). A tick compares an entity's state with its last copy once, for the first client that sees it, and writes a new version only if it differs.
- A client's snapshot is a list of places. An unchanged entity is at the same place in a snapshot and in its base, so the encoder skips it on the places alone (library: `EntityRing::index`, `Frame::index`).
- The array is allocated zeroed by the system instead of cleared by hand at every map, and the versions of an entity are neighbours: the memory in use is that of the entity numbers in use. On Linux with transparent huge pages a write makes 2 MB resident, which is why the test server uses more than Windows.
- A snapshot too large is cut by rewriting its list, not the shared states. The bots and `sv_netcodecCompare` read their snapshot's entities through the list.
- Lag compensation would have needed the version each entity had at each tick (a byte per entity and tick); not written, the part is dropped.
- Details: [progress/step-14-fixed-tick.md](progress/step-14-fixed-tick.md) section 12.

</details>

### 19. Messages too large

**Before.** When a snapshot does not fit in a message, the server clears it and sends it empty, with a warning in its console.

**Now.**

- A message that codes larger than 1 KB is also coded in a raw form, and the smaller of the two is sent: a worst case stays close to the raw size.
- A snapshot still larger than the limit (49,152 bytes) is sent with the entities nearest to the player; the others come back in the next message.
- A gamestate that large drops the client, which returns to the menu with the reason.

**Why.** Never drop a snapshot silently.

**Gain.** Tested in game with a lowered limit: 296 snapshots cut, no message the client could not decode.

<details>
<summary>Technical details</summary>

`server/sv_netcodec.cpp` (`SV_NetcodecFitSnapshot`: a binary search over the number of entities). The debug cvar `sv_netcodecMaxBytes` lowers the limit to test both cases; `svnetstats` counts the cut snapshots and the messages sent raw. Details: [progress/step-09-safety-limits.md](progress/step-09-safety-limits.md).

</details>

### 20. Obfuscation removed

**Before.** OpenJK scrambles each message, in both directions, with a key made of the connection's challenge, the message numbers and the last command texts. It is not security: anyone who sees the connection can undo it.

**Now.** Removed in both directions, with the key of the client's commands.

**Why.** The receiver found the key from numbers read in clear at the start of the message; the codec now codes those numbers, so the scheme could not stay as it was.

**Gain.** None for the player. Whether to replace it with real encryption is decided in plan step 12.

<details>
<summary>Technical details</summary>

`server/sv_net_chan.cpp`, `client/cl_net_chan.cpp`: `SV_Netchan_Encode`, `CL_Netchan_Decode` and their counterparts no longer XOR the payload.

</details>

### 21. Demos

**Before.** A demo is a copy of the network messages. A client demo asks the server for a full snapshot to start.

**Now.** A client demo and a server demo are both coded again for the demo, so that the file refers only to what it contains. A demo keeps one snapshot in two (50 per second) and the player draws between them, as recent engines do; a snapshot in between is kept as well when it holds an event the next one no longer shows, so that no sound or effect is lost.

**Why.** A demo is played back from an empty state, so each message may only refer to snapshots and commands that are in the demo. The client cannot know which earlier messages the server's next ones will refer to, and lost messages would leave holes.

**Gain.**

- A client demo is complete by construction, also after losses, and starts without asking the server for anything.
- Size, measured with ten bots: about 12 MB per hour, 1.2 to 1.35 times a demo of the base game at 20 Hz (9.1 MB per hour); keeping every message, it was 2.2 times. Every event of the game is in it.
- Cost: one coding per message kept, about 1.5 microseconds, on the player's machine for a client demo and on the server for each player recorded; the server codes its demos once every message of the tick has left, so no player's message waits.
- What it implies: demos recorded with OpenJK or the base game do not play on this build, and the reverse.

<details>
<summary>Technical details</summary>

| | OpenJK | this branch |
|---|---|---|
| Server demo (`svrecord`, `sv_autoDemo`) content | copy of the messages sent | coded again, as a client demo, from the messages sent, after the tick's sends |
| Server demo start | waits for a full snapshot (`demowaiting`), then forbids older bases (`minDeltaFrame`) | a coded gamestate; the player's own messages are not touched |
| Client demo (`record`) content | copy of the messages received | each decoded message coded again against the demo's last snapshot, with the commands not written yet and without its download block |
| Snapshots kept | every one | one every 20 ms, and any other whose entity event, external event or predictable events the next one would lose (`qcommon/demo_record.cpp`, shared by both demos); a message with a gamestate, a game dir or a map change always |
| Client demo start | asks the server for a full snapshot and waits for it | nothing asked of the server |
| Gamestate at the start | OpenJK's format | coded, with the last 127 server commands |
| Cost | none | one coding per message kept (about 1.5 microseconds), after the tick's sends on the server |

The files keep the `.dm_26` extension for now. As in OpenJK, server demos still open when the server quits have no end marker; the player stops cleanly at the end of such a file. A reader or converter for old demos is decided with the protocol number, at the end of the plan. Details: [progress/step-07-engine-integration.md](progress/step-07-engine-integration.md), part 3.

</details>

### 22. Downloads over UDP

**Before.** The server sends as many 2,048-byte blocks of a file as the client's rate allows in one snapshot interval, up to 8.

**Now.** One block per message.

**Why.** The codec carries one download operation per message. A better path (several blocks per message, or a channel of its own) is decided with the transport, in plan step 12.

**Gain.** None intended. Computed from the code, not measured: a block is sent in two fragments, one per tick, so about 100 KB per second on every link. OpenJK is bounded by the rate: 50 KB per second with its default `sv_clientRate`, 100 KB per second on a LAN. HTTP downloads are not affected.

<details>
<summary>Technical details</summary>

`SV_WriteDownloadToClient` (`server/sv_client.cpp`) gives one block to each coded message; a message above 1,300 bytes leaves in fragments, paced at `SV_CLIENT_RATE`. The window of 8 blocks and the one-second resend of a lost block are OpenJK's.

</details>

## D. Fixes found on the way

### 23. Server fixes

**Before and now.**

| fix | before | now |
|---|---|---|
| The wait before a frame | A dedicated server spends the last millisecond before each frame in a busy loop: up to a tenth of a core at 100 Hz, even when empty. | Outside Windows the server sleeps that millisecond, and a packet that arrives still wakes it at once. |
| Linux's clock | On Linux the engine reads the wall clock. When the system's time is set back (a time synchronisation, a date set by hand), the server runs no frame and sends nothing until the clock catches up; beyond 30 s every client times out. When it is set forward, up to 5 s of frames run at once. | On Linux the engine reads a clock that only moves forward. |
| Small vector operations | Small vector operations (a dot product, a copy, a subtraction) are functions called from every loop of the collision and model code: the dot product alone is 11.5 % of a server tick with 16 bots. | The small vector operations are inline, for the server and the client. |
| The nearest navigation node | At every server frame, for every client, the game searches the nearest navigation node, which only NPCs use. | The navigation node is searched 20 times a second, as on a 20 Hz server. |
| Distances between clients | At every command of every client, the game computes a distance and two arc tangents to every other client, used only in the Jedi Master game type or against a client with force sight on. | The distance and the angles are computed only when a test needs them. |
| A player's model | Every call about a player's model (a bone, a bolt, a collision) looks the model up again by its file name, and reads a setting by its name. | The model lookup is cheaper, on the server and on the client; the setting is found once. |
| Bots' snapshots | The server builds a snapshot for every bot at every tick, and sends it to no one. | A bot's snapshot is built only when the bot is recorded in a demo. |

**Why.** Found while measuring and profiling the server at 100 Hz.

**Gain.** An empty server at 100 Hz on the test server: 9.7 % of a core before, 1.1 % after (measured over 120 s). A change of the system's time no longer freezes the server. The speed changes, with 16 bots and the same game replayed tick for tick (same statistics, the 40 scripted fights unchanged): 35 % less time per tick on the test server with GCC (311 to 201 microseconds), 30 % with MSVC on Windows (360 to 253), about 36 % with clang on Windows (four steps, each timed against the one before: 368 to 309 microseconds, 324 to 274, 279 to 267, 264 to 250). In real time: 5.3 to 4.1 % of the test server's core, 4.8 to 2.6 % of one core of the Windows machine. Nothing changes in the simulation and no delay is added.

<details>
<summary>Technical details</summary>

- `Com_Frame` (`qcommon/common.cpp`): outside Windows the last millisecond is slept in steps of 100 microseconds (`NET_Sleep` takes microseconds, `qcommon/net_ip.cpp`). Windows keeps the busy loop (`select` waits whole timer periods there); OpenJK's cvar `com_busyWait 1` keeps it everywhere.
- `Sys_Milliseconds` (`src/shared/sys/sys_unix.cpp`): `clock_gettime( CLOCK_MONOTONIC )` instead of `gettimeofday`, at the same cost; time spent suspended is no longer counted. The unused `baseTime` parameter is gone.
- `src/shared/qcommon/q_math.h`: `VectorAdd`, `VectorSubtract`, `VectorScale`, `VectorMA`, `VectorSet`, `VectorClear`, `VectorCopy`, `VectorLength`, `VectorLengthSquared`, `Distance`, `DistanceSquared`, `VectorInc`, `VectorDec`, `VectorInverse`, `CrossProduct`, `DotProduct`, `VectorCompare` are `static` inline functions with the bodies they had in `q_math.c` (macros in Quake 3, functions in OpenJK); same semantics, an aliased output included.
- `NAV_FindPlayerWaypoint` on the 20 Hz instants (`game/g_main.c`); `G_UpdateClientBroadcasts` skips a pair of clients when neither of its tests applies (`game/g_active.c`).
- `G2_SetupModelPointers` (`rd-dedicated/G2_API.cpp`, `rd-vanilla/G2_API.cpp`): the cvar `dedicated` is found once (`G2_Dedicated`); the model hash (`generateHashValue`, `tr_model.cpp`) folds the case without `tolower`. The model is still looked up at every call, as in OpenJK.
- `SV_SendClientSnapshot` (`server/sv_snapshot.cpp`): no snapshot for a bot unless it is recorded (`sv_autoDemoBots`, a demo started on it); `BotGetSnapshotEntity`, which the base game's bots never call, then finds no entity.
- The profile and the timings: [progress/step-14-fixed-tick.md](progress/step-14-fixed-tick.md) section 15.
- Windows keeps `timeGetTime`, already monotonic. Its value changes every 0.5 ms with the timer period the engine asks for, so a frame starts 0 to 0.5 ms after its millisecond (measured), without accumulating; `QueryPerformanceCounter` would cost 14.7 ns per call instead of 2.8 for no visible gain.

</details>

### 24. Game fixes

**Before and now.**

| fix | before | now |
|---|---|---|
| The saber's random choices in the movement code (chain ends, lock breaks, flip and jump attacks) | They draw their numbers by overwriting the command's time, so the rest of that movement step reads a random time: footstep and slope timers, weapon charge, saber lock and hand extension times, zoom. | They draw from a seed of their own; the command's time stays intact. The numbers are the same, and the client and the server still agree. |
| Two random draws in one expression | Three places do it, in an order the language leaves to the compiler: the bouncing flechettes of the alternate fire (their speed and their lifetime), an NPC's victory voice and the Galak mech's aim. A server built with MSVC gives other flechettes than one built with clang or GCC. | The draws are made one after the other, in the left-to-right order. |
| The disruptor's zoom | The torso animation is left and taken again at every movement step. | The zoomed animation is kept. |
| The rocket launcher's homing lock (alternate fire, vehicles' missiles) | Meant to refuse a cloaked target, it tests the wrong bits: a cloaked player can be locked, while a player who makes or undergoes a force pull cannot be for about 0.6 s. In single player, a target whose armour just took a hit cannot be locked for 0.5 s, a cloaked one can. | A cloaked target is never locked; a force pull or a hit on the armour no longer matters. |
| A shot deflected during an idle animation | A player in an idle animation (after 5 s without action) whose saber deflects a shot without a block (fired from too close to be seen coming) keeps playing the idle animation while the shot bounces off. | The deflection cuts the idle animation, as any other action does, and the 5 s count starts again. |
| The selected force power after a map change | After a map change or a `map_restart`, a player whose selected power was Heal finds another one selected (the last power known): the server tests the saved power's number as a mask of powers, so Heal never passes and Pull passes only for a player who knows Speed. | The saved power is selected again whenever the player knows it. |
| Single player: Absorb | Absorbing a force power gives back a share of the cost of the power whose number is the attack's level. With Absorb 3, a level 2 push gives back 48 points though it cost the attacker 15, a level 1 push 9, a level 3 push 15, a level 2 grip 48. | A share of the attacking power's own cost: with Absorb 3, 15 points for a push or a pull at any level, 1 for a grip or a drain. |
| Single player: the datapad | When a script gives a force power, the datapad opens on the slot numbered as the power (Push opens on Mind Trick). | It opens on the power given. |
| A menu's text field | A character whose code is also a key's (« ª » on a Spanish keyboard, « « ») is inserted, then moves the focus to the previous or the next field as that key would; in multiplayer a « Ť » typed with the cursor outside the field ends the editing. | The character is inserted and the focus stays in the field. |
| Single player: a script's forced march | A script reading whether an NPC is in a forced march (`get` of `SET_FORCED_MARCH`) reads other flags (crouched, no response) instead. | It reads the forced march. |
| Single player: the renderer's errors | An error (an unknown `rgbGen` in a shader) never reaches the console. | It is printed in red, as a warning is printed in yellow. |
| Multiplayer logs | A siege team change is logged "killed … by (null)"; with `g_statLog`, the concussion rifle's kills and damage are counted under "No Weapon"; `gamestats` prints "(null)" for the NPCs' voice events. | The team change is logged by its name, the concussion rifle counts for itself, every event has its name. |
| Single player: an impact during a move (12 December 2026) | A body's impact (a vehicle hitting a wall or a body: `DoImpact`) can run another body's move, which left the movement code pointing at that move's cleared structure: the first move went on with no entity and the game crashed (`mp/siege_desert` loaded in the single player: 3 sessions of 6, in OpenJK too). | The first move's put back after the impact: 10 sessions of 10. |
| Jedi Outcast: a saber given by `give` (12 December 2026) | The first switch to a saber the player never held attaches its model before choosing it: neither hilt nor blade until a second switch (a picked up or scripted saber is set up first). | Set up before it is attached: drawn at the first switch. |
| A script's `affect()` on an entity that does not exist | The warning prints a name read from random memory (three trees). | It names the entity the script asked for. |
| The weapon statistics of `g_statLog` | At the end of a map, "Combat Data by Weapon" names its lines one weapon off from the second (the melee's numbers labelled "Saber", the saber's "Bryar Pistol", ...), and the last three lines print "(null)". | Each line has its weapon's name. |
| Picking up a weapon | The rule "only half the ammo for a player who has enough" reads the ammo cell numbered as the weapon: with 300 blaster cells and no rocket, an E-11 picked up compares the rockets and gives the full amount; a weapon numbered 10 or more compares an unused cell and always gives the full amount. | The rule reads the weapon's own ammo type. |
| A script or a `misc_weapon_shooter` naming a weapon the game does not have | The weapon becomes `-1`: in single player the game goes back to the menu ("Couldn't find item for weapon -1"); in multiplayer the shooter's map does not load, and the script gives a broken weapon mask. | The name is ignored, with a warning for the script; the shooter keeps its blaster. |
| Single player: the vehicles' muzzle flashes | The flash is taken from the hand weapon numbered as the vehicle's weapon. | The vehicle weapon's own flash, as in multiplayer. |
| Single player: the datapad's weapons | The icons right of the selected weapon test the ammo of a stale weapon number, so a full weapon can show the "no ammo" icon. | Each icon tests its own weapon. |
| An NPC hit while gripped or drained | No pain animation is chosen then, and the pain delay is read from memory before the animations' table: a random delay, the NPC flinching again at once or not for a long time. | No delay in that case, as in single player. |
| The pain delay of a creature or a droid | A non-humanoid NPC's pain delay multiplies its own animation's frames by the humanoid's frame time; for the first pain animation of the 8 that reach it in multiplayer (the AT-ST, the probe, the protocol droid, R2-D2, the hazard trooper, the assassin and saber droids, the rocket trooper), whose frame rate is higher than the humanoid's, the delay is two or three times the animation: an AT-ST's 0.7 s pain gives 1.4 s without another pain reaction, a rocket trooper's 0.57 s gives 1.7 s. | The delay is the animation's own length. |
| A `misc_weapon_shooter` holding the disruptor | Its beam starts at the map's origin (0, 0, 0), not at the shooter: the client the game lends it for the weapon code never gets a position, and the disruptor reads that position, where the other weapons read the entity's (read from the code, not run; the same in 1.01). The beam hits what lies on that line, nothing when the origin is inside a wall, and is drawn from the shooter to where it stops. Only single-player maps of the game have such a shooter. | The beam starts at the shooter and hits what it aims at. Players, bots and NPCs fire from the same point as before. |
| A stormtrooper sent to scout | When a squad has lost its enemy and sends one trooper ahead, he leaves in silence: his chase line is stored as the number 0, which the code reads as "nothing to say" (multiplayer and Jedi Outcast). | He says his chase line as he leaves, unless his group spoke too recently. |
| Single player: breaking free of a drain | A Jedi NPC drained by the player can break free and push him back from the first instant: the test of the drain's length always passes. | Not before 0.5, 1 or 1.5 s of drain (drain level 1, 2 or 3), as the code means. |
| Single player: gripping an object | An object gripped at level 2 or 3 takes two thirds of the grip's damage, as if it absorbed the power. | The full damage; only a character's Absorb reduces it. |
| Jedi Outcast: the items carried to the next level | The item precached at the level's start is the one of the slot before the carried one: carrying a seeker precaches the bacta, and the seeker loads during the game when first used. | The carried items are precached. |
| A script moving an entity to a tag that does not exist | The error is printed, then the entity is moved to a position read from uninitialised memory (three trees). | The script's task fails and the entity stays where it is. |
| Votes in Capture the Ysalamiri | `callvote map`, `kick`, `clientkick`, `g_doWarmup`, `g_gametype`, `map_restart`, `nextmap` and `timelimit` are refused ("… is not applicable in this gametype."). | They are accepted, as in Capture the Flag. |
| Jedi Outcast: the turrets | A `misc_turret` whose muzzle is inside any volume (a trigger, water, fog) never fires. | It fires unless its muzzle is in a solid, a body, a corpse or a shot clip, as in Jedi Academy. |
| Multiplayer: a player strafing on an emplaced gun | For one second, a ghoul2 trace of the client on that player writes through a stale pointer: a wrong hit, or memory overwritten. With `com_optvehtrace`, a traced vehicle is drawn with the strongest animation smoothing. | The smoothing has a bit of its own; the traces are unaffected. |
| Single player: the saber's pull attack | The pulled victim jumps into the "pulled in the air" pose in 2 ms. | It blends into it in 100 ms, the default. |
| A script reading a flag | A `get` of one of 35 flags (`SET_INVISIBLE`, `SET_NOTARGET`, `SET_LOOK_FOR_ENEMIES`, ...) gives the flag's bit, 128 or 2048, where the other booleans give 1; no script of the game reads them. | 1 or 0. |
| Combat points (multiplayer, Jedi Outcast) | An NPC that flees or wants to duck skips the points the map marks FLEE or DUCK and takes ordinary ones (no multiplayer map of the game has combat points). | It takes them, as in Jedi Academy's single player. |
| Landing on a surface without footsteps (`surfaceparm nosteps`, multiplayer) | A small landing plays a stone footstep, whatever the surface (no map of the game has such a surface). | No footstep, as the shader asks. |
| The bots' debug lines (multiplayer, a Debug build with `bot_debug`) | Blue lines are drawn yellow, yellow ones blue, orange ones magenta: the renderer draws a debug colour with three bits. | Each in its colour; the orange is named magenta, the colour three bits draw. |
| A menu or a bot file using `__DATE__` or `__TIME__` (multiplayer) | The botlib's preprocessor frees the C library's static buffer: a corrupted memory or a crash (no file of the game uses them). | The date or the time, nothing freed. |
| A menu's script command without its argument (28 commands of the single player's menus, `startmap`, `giveweapon` and `giveinventory` among them, and the multiplayer's `clearmouseover`; found on 21 November 2026 by MSVC's link-time optimization) | The command reads a pointer that was never set (`String_Parse` sets nothing when the argument is missing): a crash or an action on whatever the memory held (no menu of the game omits an argument). | The command does nothing, as the commands of the same menus that already tested their argument. |
| The weapons' charge (the bryars' and the DEMP2's alternate fire, the bowcaster, the disruptor's sniper shot, the thermal detonator's throw, the rocket launcher's lock, the vehicles' homing missiles) | The charge starts at the time of the command that presses the button and ends at the time of the server frame that fires: the time held plus the gap between the server's clock and the time of the command that releases the button, none for a bot, but for a player a gap that varies with the ping and the packets' timing (read from the code, not measured). On this branch's 100 Hz tick it ended at the last 20 Hz instant, up to 50 ms before the releasing command: the bryar's alternate held 400 ms fired a shot of 1 unit (19 damage) instead of 2 (44), held 1 s 4 units instead of 5; an NPC's charge, its commands dated 50 ms before the instant, lasted 50 ms more than held. | The charge ends at the time of the command that releases the button: exactly the time held, for every player whatever the ping, for the bots and for the NPCs. The charge the client draws was counted that way already, so it agrees with the shot. |

**Why.** Each of the first three made two machines, or the client and the server, compute something different. The lock did the opposite of what its code says, and the idle test compared a block type with the time, so it never held (both found on 16 November 2026, plan step 18). The others were found on 17 November 2026 while typing the enumerations (plan step 18): a number used as a mask or as the index of the wrong table, a character read as a key, tables shorter than their enumeration, a format without its argument. The last five were found the same night while naming the unnamed enumerations: a value of 0 that also meant "none", a misplaced parenthesis, a starting value meant for characters only, a loop one slot off, a failure returned as a success. The weapons' charge was found on 19 November 2026 by the scripted scenarios of plan step 20 (part 2): the 100 Hz tick of plan step 14 had left its end on the logic clock.

**Gain.** The flechette's alternate fire was the one scripted fight of 40 that differed between a clang and an MSVC server; all 40 now agree. No animation difference while zoomed (section 6). A weapon's charge depends only on how long the button is held: in the scripted scenarios, 18 cases of the charged weapons change, a unit more where the time held reaches a multiple of the unit, and a rocket held 750 ms locks on its target.

<details>
<summary>Technical details</summary>

- `PM_irand_timesync` (`game/bg_saber.c`).
- `WP_CreateFlechetteBouncyThing` (`game/g_weapon.c`), `NPC.c`, `NPC_AI_GalakMech.c`.
- `PM_TorsoAnimation` (`game/bg_pmove.c`): the test that sets the weapon's ready animation is skipped while zoomed with the disruptor.
- `PM_RocketLock` (`game/bg_pmove.cpp`) and the single player's `WP_RocketLock` (`src/code/game/g_weapon.cpp`) tested `s.powerups & PW_CLOAKED`, the powerup's number used as a mask (11: the bits of `PW_PULL` and of two powerups never set; 4 in single player: `PW_BATTLESUIT`), now `Bit( PW_CLOAKED )`.
- Single player: taking a saber staff added its one-blade style (medium for the game's staffs) to the styles known as a value, not as a bit, so it taught the fast style; it teaches the medium one now (`g_client.cpp`, `NPC_stats.cpp`, `g_items.cpp`, `wp_saberLoad.cpp` of `src/code/game`).
- The weapon log (`g_log.cpp`) kept its two tables of pickups with their sizes swapped: picking up a force enlightenment, the force boon or the ysalamiri was counted in the next player's row, and for the last player slot written past the end of the table, into another global variable. Nothing visible (the only reader serves awards that nothing computes); each pickup counts for its player now and nothing is written out of the table.
- The scripts' `SetForcePowerLevel` (`game/g_ICARUScb.cpp`, and `Q3_Interface.cpp` of the single-player games) tested the level where it meant the power's index, so a map's script with a power index past the last wrote past the player state's force levels: the index is tested now.
- `G_CheckClientIdle` (`game/g_active.cpp`): `ps.saberBlocking >= level.time` (a block type, 0 to 2, against the time) replaced by `ps.saberBlockTime >= level.time`, true for 150 to 250 ms after a deflection (defence 2 and 1; never in defence 3).
- The calls of printf-like functions are checked by the compiler (17 November 2026, plan step 18): the multiplayer UI's warnings about a menu's `cursor` keyword and about the full string pool printed only their colour code, the effects' "no free slots" message printed the effect's name as a number, the NPC scale warning lost its `%`; a message whose argument held a `%` (a file name, an error, a command) was formatted twice. Each prints its text now.
- The Interrogator droid's patrol talk named a sound file the game does not have, so the droid was silent; it plays the probe droid's three talk sounds now (`AI_Interrogator.cpp`, `NPC_AI_Interrogator.cpp`; 17 November 2026).
- Found while typing the enumerations and fixed after a decision (17 November 2026, plan step 18):
  - `WP_InitForcePowers` (`game/w_force.cpp`): `forcePowersKnown & sess.selectedFP` is `forcePowersKnown & Bit( sess.selectedFP )`, the saved power tested in range first;
  - the single player's absorb (`src/code/game/wp_saber.cpp`, six calls of `WP_AbsorbConversion`) took `forcePowerNeeded[level of the attack]`, a line from multiplayer, whose table is indexed by level and power, while the single player's is indexed by power only: `forcePowerNeeded[attacking power]` now;
  - the single player's datapad (`src/code/cgame/cg_draw.cpp`) put the power's number in the slot index: `CG_DataPadUpdatedPowerSlot` (`cg_main.cpp`) finds the slot that shows the power (Jedi Outcast's slots are in the powers' order, so it had no such problem);
  - `Item_TextField_HandleKey` (`ui/ui_shared.cpp`, multiplayer and single player) tested a character, its flag removed, against the keys after inserting it: the key of the event is an empty optional for a character now (`KeyEvent_Key`);
  - ICARUS's `GetFloat` of `SET_FORCED_MARCH` (`Q3_Interface.cpp` of the single-player games) tested `scriptFlags & SET_FORCED_MARCH`, the field's number as a mask: `SCF_FORCED_MARCH` now;
  - `CL_RefPrintf` (both clients) and `SV_RefPrintf` (multiplayer) printed `PRINT_ALL`, `PRINT_WARNING` and `PRINT_DEVELOPER` only; `PRINT_ERROR`, which the single-player renderer uses for shaders, is printed in red;
  - `modNames` (`game/g_combat.cpp`) had no name for `MOD_TEAM_CHANGE`; `weaponFromMOD` (`game/g_log.cpp`) lacked the cells of `MOD_VEHICLE`, `MOD_CONC` and `MOD_CONC_ALT`, so every cell after them was three off; `eventnames` (`game/bg_misc.cpp`) stopped at `EV_TAUNT`, 76 events before the end;
  - the `affect()` warning of ICARUS's sequencer (`Sequencer.cpp` of the three trees) had a `%s` without its argument (found when the format attribute was given to `IGameInterface::DebugPrint` and `I_DPrintf`); two script texts were given as formats (`CenterPrint`), so a `%` in them was read as a conversion;
  - without a visible effect: a negative `g_maxHolocronCarry` made picking up a holocron write before `holocronsCarried` (over `hasDetPackPlanted`), and is a limit no more; the saber's return to ready from an attack (`PM_SaberAnimTransitionAnim`, three trees) was computed from `newmove`, there `LS_READY`, where the attack left (`curmove`) is meant, on a path no caller takes; `debugSetSaberMove` refuses a negative move (debug builds); the botlib's entity types (`be_aas_entity.cpp`) had Quake 3's `ET_MOVER` (4, the game's force field), now the game's 6; the scripts' "failed sscanf on `SET_PARM%d`" message named the parm one below.
- Found while typing the weapons and the animations and fixed after a decision (17 November 2026, plan step 18):
  - `weaponNameFromIndex` (`game/g_log.cpp`) lacked `WP_MELEE`, `WP_CONCUSSION` and `WP_BRYAR_OLD`;
  - `Pickup_Weapon` (`game/g_items.cpp`) read `ps.ammo[giTag]`, the weapon's number as an ammo type: `ps.ammo[weaponData[weapon].ammoIndex]` now;
  - `Q3_SetWeapon` (the three trees) and `misc_weapon_shooter` (multiplayer and single player) converted `GetIDForString`'s `-1` into a weapon: the name goes through `G_WeaponFromName` (Jedi Outcast: the `-1` tested), an unknown one ignored;
  - the single player's vehicle muzzle (`src/code/cgame/cg_players.cpp`) read `weaponData[weapMuzzle[i]]`, while `weapMuzzle` indexes `g_vehWeaponInfo`: its `iMuzzleFX` through `CG_PlayEffectID`;
  - the single player's datapad (`CG_DrawDataPadWeaponSelect`, `src/code/cgame/cg_weapons.cpp`) tested `CG_WeaponCheck( i )`, a counter left at the last weapon, for the icons on the right: `weaponSelectI`;
  - `NPC_ChoosePainAnimation` (`game/NPC_reactions.cpp`) read the length of animation `-1` when none was chosen: 0 then; and it took the frame count from the NPC's animation set and the frame time from the humanoid's (`bgHumanoidAnimations`), as did the knockdown's length in `G_CheckSpecialDeathAnim` (`game/g_combat.cpp`): both go through `BG_AnimLength( localAnimIndex, anim )`, one set for both, as the single player does; checked in the game's files: `BOTH_PAIN1` is at 20 frames per second (30 for the rocket trooper) in the sets of the rancor, the wampa, the AT-ST, the howler, the probe, the protocol droid, R2-D2, the hazard trooper, the assassin and saber droids, 10 for the humanoid; in multiplayer the rancor, the wampa and the howler never reach `NPC_ChoosePainAnimation`: their pain functions of their own (`NPC_Rancor_Pain`, `NPC_Wampa_Pain`, `NPC_Howler_Pain`, as in 1.01) take the delay from the animation's own timer (the summary's line cited the rancor and 14 sets until 20 November 2026, corrected in plan step 20 part 9: 11 sets have `BOTH_PAIN1` faster than the humanoid's);
  - without a visible effect: the portable E-Web wrote its weapon's number into the weapon mask (`Bit( WP_EMPLACED_GUN )` now); cgame registered the ammo model of the ammo type numbered as the weapon (`CG_RegisterWeapon`); the session cvars of the single-player games (`sessionpowers`, `sessionweapons`) with more numbers than powers or weapons wrote past their tables; Jedi Outcast's anim sounds with `cg_reliableAnimSounds 2` and its saber lock print with `d_saberCombat 1` read out of their tables; the tactician award's loop (`g_log.cpp`, never called) read one cell past its table.
- Found while naming the unnamed enumerations and fixed after a decision (17 November 2026, plan step 18):
  - the troopers' movement speech (`NPC_ST_StoreMovementSpeech`, `NPC_ST_SayMovementSpeech`, the three trees): `speechType_t` starts with `SPEECH_NONE`, so that a cleared NPC has nothing to say, and `gNPC_t::movementSpeech` is a `speechType_t`; the Galak mech counted its anger taunts in the same field, they have their own, `angerTaunts` (`AI_GalakMech.cpp`, Jedi Outcast and multiplayer);
  - the drain's minimum length (`WP_CheckForceDraineeStopMe` and `WP_ForcePowersUpdate`, `src/code/game/wp_saber.cpp`) was written `level.time-(debounce > level*500)`, always true; the drain's start is kept in `gclient_t::forceDrainStartTime` (set by `WP_ForcePowerStart`), since the debounce it read also paces the drain's damage;
  - the grip (`WP_ForcePowersUpdate`, `src/code/game/wp_saber.cpp`) started from its own level for an entity that is not a character, where the absorb's result is meant: an empty optional for an object;
  - `Player_CacheFromPrevLevel` (`src/codeJK2/game/g_client.cpp`) registered the item of slot `i-1` for bit `i`: slot `i`, as in Jedi Academy;
  - ICARUS's `GetVector` and `Get` (`TaskManager.cpp`, the three trees) returned `TASK_FAILED`, 1, read as true by their callers, when a tag or a value was not found: `false`; the single player's `CIcarus::Run` returns whether the script started, so that `g_ICARUSDebug 3` prints "Script … executed" for the scripts that started, not for those that failed; `SetFloatVariable` returned `VTYPE_FLOAT`, 1, for a variable that does not exist: `false` (no caller reads it);
  - without a visible effect: the single player's `UI_GiveInventory` (`src/code/ui/ui_main.cpp`) accepted a negative slot from a menu script, which wrote before `inventory`; `CG_UseItem` (`cg_event.cpp`, the single-player games) let the slot `INV_MAX` through, one past the last item;
  - the single player's and Jedi Outcast's saved games change format (the drain's start, Galak's taunts): `iSAVEGAME_VERSION` is 2, and a save of an earlier build is refused with a message.
- The Debug builds (`_DEBUG`, without `FINAL_BUILD`) compile again, with no warning (17 November 2026): the code only they compile had `char *` given `const char *` values, a saber colour given to `G_TestLine`'s integer, `%d` for sizes, strings given as formats, a format without the `%s` of its argument, a `switch` without its default, two variables never read.
- Found while typing the families of flags and fixed after a decision (18 November 2026, plan step 18):
  - `GTB_ALL` (`game/bg_public.h`, the votes' game types in `g_cmds.cpp`) was 0x1FF, without `Bit( GT_CTY )`;
  - `turret_fire` (`src/codeJK2/game/g_turret.cpp`) called `gi.pointcontents( start, MASK_SHOT )`, the mask as the entity to skip, any contents refusing the shot: `pointcontents( start, ent->s.number ) & MASK_SHOT`, as Jedi Academy;
  - `GHOUL2_CRAZY_SMOOTH` (`G2API_AbsurdSmoothing`, set by cgame for 1 s on a player strafing on an emplaced gun, `bg_pmove.cpp`) had the bit of `GHOUL2_ZONETRANSALLOC`, which tells the trace code that the transformed vertices are in the zone (`G2_misc.cpp`): 0x4000 now;
  - the single player's pull attack (`src/code/game/bg_panimate.cpp`) passed `SETANIM_FLAG_HOLD` as `NPC_SetAnim`'s blend time: `SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD`, the timers set after it as before;
  - the gets of ICARUS (`Q3_Interface.cpp` of the single-player games, `g_ICARUScb.cpp`) return a flag through `Q3_FlagValue`, 1 or 0;
  - `NPC_CollectCombatPoints` (`NPC_combat.cpp`, multiplayer and Jedi Outcast) skipped the DUCK and FLEE points when one was asked for: the reverse, as the single player; the INVESTIGATE test, inverted in the three games, kept with a comment;
  - without a visible effect: `FL_BOUNCE` (multiplayer `g_local.h`) shared `FL_UNDYING`'s bit, a free one now; the single player's `CP_SHORTEST_PATH` was `CP_SAFE` (`0x0004000`, a zero missing), so its retry test was never reached; the simplified `FX_AddSprite` and `FX_AddLine` (`FxUtil.cpp` of the single-player games) and the navigation's debug lines (`cg_main.cpp`) gave `FX_ALPHA_LINEAR` as the alpha's parameter and not as a flag, two of them dropping their `flags`; the botlib's trace (`sv_bot.cpp`) wrote the surface flags into `value` where the grapple test reads `flags`, and `AAS_TravelFlagForType_inline` tested `TRAVELFLAG_NOTTEAM1/2` on a zero; the renderers' `contents != CONTENTS_SOLID` on a node (always true) and `G2_bones.cpp`'s `flags < 0` (never true) removed.
- Found while turning the numeric `#define` constants into constants and fixed after a decision (19 November 2026, plan step 18):
  - the UI's `globalservers` (`ui/ui_main.cpp`) sent the source minus one, while `CL_GlobalServers_f` reads 0 as every master server and n as `sv_master<n>`: the source itself (section 25);
  - `PM_FootstepForSurface` (`game/bg_pmove.cpp`) returned material 0 for a `nosteps` surface, sent with `EV_FOOTSTEP` and played by cgame as stone (in Quake 3, 0 meant no event): an empty optional, and no event;
  - `PC_ExpandBuiltinDefine` (`botlib/l_precomp.cpp`) freed `ctime`'s static buffer for `__DATE__` and `__TIME__`: not freed;
  - the botlib's debug line colours (`botlib/botlib.h`) follow the renderer's three bits (`R_DebugPolygon`): `LINECOLOR_BLUE` 4, `LINECOLOR_YELLOW` 3, `LINECOLOR_ORANGE` renamed `LINECOLOR_MAGENTA` (5);
  - without a visible effect: `BotAISetup` (`game/ai_main.cpp`) returned false when the botlib's setup succeeded (`!trap->BotLibSetup()`, ignored by `G_InitGame`), false on a failure now; `PS_ExpectTokenType` (`botlib/l_script.cpp`) named the expected punctuation by indexing the table with its number (the next entry; past the table for the last), on a path no caller takes: `PunctuationFromNum`.
- The weapons' charge (19 November 2026, plan step 20): `WP_FireBryarPistol`, `WP_DisruptorAltFire`, `WP_BowcasterMainFire`, `WP_DEMP2_AltFire`, `WP_FireRocket`, `WP_FireThermalDetonator` and `WP_FireVehicleWeapon` (`game/g_weapon.cpp`) count from `ps.weaponChargeTime` or `ps.rocketLockTime` (set from `cmd.serverTime`) to `ps.commandTime`, the time of the command that fires (Pmove sets it before `PM_Weapon`, and `ClientEvents` runs right after Pmove), instead of `level.time`; cgame counted to `cg.cmdTime` already. A `misc_weapon_shooter` (`game/g_misc.cpp`) sends no command: its `commandTime` is set to `level.time` before it fires, so that its charge stays full, as before (only single-player maps of the game have one). The bots' AI still decides when to release with `level.time` (`ai_main.cpp`).
- The legs of a player pushing against a wall: section 9. `g_randFix`: section 12.

</details>

### 25. Client fixes outside the netcode

Made on the way while testing, mostly as TaystJK does.

| fix | before | now | files |
|---|---|---|---|
| Menu cursor speed | moves by raw screen pixels: 3 times faster than the desktop at 1920 x 1080 | moves by mouse deltas scaled to the 640 x 480 menu space | `ui_main.c` |
| `r_aspectCorrectFonts` | narrows the spacing but not the glyphs: letters overlap | narrows both | `tr_font.cpp` |
| Keypad with num lock on | keypad keys become digits everywhere, so `KP_*` binds never fire in game | digits only while typing (and not while binding a key) | `sdl_input.cpp`, `ui_shared.c` |
| Right shift, ctrl, alt | the same keys as the left ones | keys of their own (`RSHIFT`, `RCTRL`, `RALT`), bindable apart; shortcuts accept either side | `cl_keys.cpp`, `sdl_input.cpp`, `ui_shared.c` |
| Dropped while connecting | a client dropped before its game screen runs (kicked while loading, for example) keeps waiting | back to the menu with the reason | `cl_parse.cpp` |
| Image files | JPEG decoded by libjpeg 9a on Windows and by the system's library on Linux, which give other pixels (up to 71 levels of 255 on a channel of a player's skin); PNG refused unless 8-bit RGB or RGBA with sides that are powers of two; a malformed TGA stops the game | one decoder for JPEG, PNG and TGA on every platform, the same pixels everywhere (those the Linux build drew), every PNG accepted, a malformed image refused with a warning. The game's JPEG files decode 2.4 times as fast and its PNG files 2.0 times: a map loads in 0.89 s instead of 1.16 s and a player's model in 19 ms instead of 27 (measured with the textures' compression off) | `src/shared/rd-common/tr_image_codec.cpp`, `tr_image_load.cpp` |
| Archive files (pk3) | read through minizip (2010) on zlib 1.2.8 (2013) on Windows and on the system's zlib on Linux; an archive's directory read entry by entry, twice; the CRC-32 of a file computed and never looked at; a file that could not be inflated handed to the game as it was | one reader on every platform, on zlib-ng 2.3.3 built with the project: all of the game's files read in 2.08 s instead of 3.70 (1.8 times as fast), the directories of its four archives in 0.5 ms instead of 81; a file whose CRC-32 is wrong, or that cannot be inflated, is refused with a warning, as a file that is not there; a file read in pieces (a video, music) is still inflated as it is read | `src/shared/qcommon/q_pk3.cpp`, `q_pk3.h`, `src/shared/qcommon/files.cpp` |
| Textures handed to the graphics card | compressed by the graphics driver as each one is loaded (`r_ext_compress_textures` 1), in DXT5 even when opaque: the client waits for the driver, 43 ms of the 71 a player's model takes, and a map loads in 2.06 s; the textures lose detail | handed as they were decoded (`r_ext_compress_textures` 0; 1 brings the compression back, for a graphics card short of memory): a player's model loads in 28 ms instead of 71 and a map in 0.89 s; the textures keep the files' pixels; they take more video memory, 436 MB instead of 130 on `mp/ffa3` with ten players' models. The same in the two single players since 24 December 2026: at most 993 MB of video memory instead of 356 in Jedi Academy and 677 instead of 223 in Jedi Outcast, over three maps ([step-39-sp-loads.md](progress/step-39-sp-loads.md)) | `rd-vanilla/tr_init.cpp` (both renderers) |
| Shader scripts | a texture with no script is looked up in the scripts' table, then searched again by reading the whole text of every script: 7.6 ms of each player's model, for nothing | looked up in the table only, which holds every script (checked on the game's scripts): a player's model loads in 20 ms instead of 28 | `rd-vanilla/tr_shader.cpp` |
| Server browser | a ping of 0 means "request sent", "no answer" and "answered in 0 ms" at once, so a server answering in under 1 ms (same machine or LAN) is hidden | each server has a state of its own (not asked, waiting, answered, no answer); the ping is only a measure | `client.h`, `cl_main.cpp`, `cl_lan.cpp`, `cl_uiapi.cpp`, `ui_public.h`, `ui_main.c`, `ui_syscalls.c` |
| Shots' sound and muzzle flash | the muzzle effect, which carries the shot's own sound, started again at every frame drawn during the 20 ms of the flash: 3 copies of the sound at 125 frames per second, 7 at 333, so a shot was louder the higher the frame rate (rocket launcher: -10.9 and -6.5 dBFS while firing), with more of the flash's particles | once per shot at every frame rate, as the single-player game does (rocket launcher: -12.2 dBFS at 125 and at 333) | `cg_weapons.c`, `cg_local.h` |
| A looping sound set again on an entity | added in a new slot each time (up to 8), the copies summed by the mixer | updated in place | `cg_ents.c` |
| Single player: the sky without a cloud layer (12 December 2026) | drawn through the generic stages with no vertex: its empty arrays locked raised two OpenGL errors at every frame, printed at each saved game's load (`glGetError() = 0x501`) | drawn only when it has clouds, as the multiplayer's renderer | `tr_sky.cpp` |
| A window opened behind another program (12 December 2026) | took itself for the focused one until it had the focus once (`com_unfocused` 0): the gamepad shook at its shots, the mouse was held for its view, its frames ran at the focused rate | knows from its opening whether it has the focus | `engine.cpp`, `window.cpp` |
| Server browser, the sources "Internet 1" to "Internet 5" | "Internet 1" asks every master server, "Internet 2" Raven's (`sv_master1`) instead of master.jkhub.org (`sv_master2`): an empty list while Raven's does not answer; `sv_master5` is never asked alone | "Internet n" asks `sv_master<n>` | `ui_main.cpp` |
| The console's messages (22 November 2026) | each part writes its warnings and errors its own way: `WARNING:` with or without yellow, the bot library's `Warning:`, `Error:` and `Fatal:` (an error that stops nothing), the renderers' warnings yellow without a word and their developer's messages red; the effects system's messages printed always in the single player outside the final build (never in a release), only with `developer` in the multiplayer; some debug messages written only to the Windows debugger's window; two debug messages print no number (`%4.2 secs`) | one look per level in every part: `^3WARNING: ` before a warning, `^1ERROR: ` before an error that stops nothing, a developer's message without a colour; the effects system's and the debugger's messages are developer's messages, in the console; the two debug messages print their number | `src/shared/qcommon/q_fmt.h`, every printing call |
| A message written in several calls (22 November 2026) | a cvar out of range warns in up to four calls, yellow up to the first; a shader without its opening brace in three; about 25 warnings, errors and developer's messages forget their line's end and run into the next message | one line per message, in its colour: `cvar 'x' must be integral and is out of range (min 0), setting to 0` | `q_fmt.h`, `cvar.cpp`, `tr_shader.cpp` |
| A script's entity named by a script runner (22 November 2026) | a `target_scriptrunner` run on an activator without a script name names it `newICARUSEnt<n>` in a buffer that later formatting overwrites, so that its name can change and the scripts no longer find it | the name copied | `g_target.cpp` |
| The single player's videos played outside a level: the opening logos, Jedi Outcast's last video (27 November 2026) | a key in a video's first 1.2 s refused, a guard against skipping a level's video by firing: the first click on the LucasArts logo was lost | stopped by the first key; a level's video keeps its 1.2 s | `cl_keys.cpp` |

The server browser's change adds an import for the UI module, `trap->ext.LAN_GetServerState`, and makes `serverInfo_t` larger, so an existing `servercache.dat` is discarded once, favourites included.

### 26. The shots: towards the point aimed at

**Before.** Every shot of a hand weapon started at a fixed point beside and below the eyes (12 units forward, 0 to 8 right, 4 to 10 down) and flew parallel to the view, never towards the point the eyes look at. The default crosshair (`cg_dynamicCrosshair 1`) was drawn where such a straight shot lands, so it moved on the screen with the distance of what is aimed at; with `cg_dynamicCrosshair 0` it stayed at the centre while the shots landed 2 to 8 units right of it and 4 to 6 below. The NPCs and the bots aimed from their eyes and fired from that point: a stormtrooper's bolts passed 6 units right of the eye level it aimed at and 6 below, and never touched a player standing with a saber (225 bolts in 48 tries). The emplaced gun's two barrels fired 10 units on each side of the point its crosshair shows, beside a thin model. A swoop's rider saw the rider's own crosshair while the swoop's lasers fired level from 43 units lower. All of it is the base game's (the same code in 1.01).

**Now.** A ray from the eyes along the view finds the point aimed at (against the world and the players' models, as far as the map's view distance), and the projectile leaves the same fixed point as before, turned towards that point: it lands at the centre of the screen at any distance, unless something stands between that point and the point aimed at, which it then hits. The beams (the disruptor, the concussion rifle's alternate fire, the DEMP2's charged blast) are traced from the eyes. The emplaced gun's two barrels fire towards the point its crosshair shows. The NPCs and the bots that shoot aim at the chest of the model they see, from their eyes, as a player aims; holding a saber, the melee or nothing, they aim as before, since their view moves their blade or their blows. The crosshair (`cg_dynamicCrosshair 1`, the default) is drawn where the shot lands: at the centre in first person, and in third person below the centre by the camera's height; `cg_dynamicCrosshair 0` keeps it at the centre of the screen, in both views. A swoop's rider whose swoop fires (holding the melee or the saber off) sees the swoop's crosshair. Unchanged: the thrown items (the thermal detonator, the trip mine, the det pack), the stun baton, the melee, the saber, the E-Web, the vehicles, a rider's blaster, and in third person the bolt's start against the drawn barrel (5 to 24 units behind its flash).

**Why.** What is seen should be what happens, for every shooter alike: a crosshair that moved, NPCs and bots that missed what they aimed at exactly ([surveys/shot-offsets.md](surveys/shot-offsets.md) section 11). The start stays at the fixed point, inside the shooter's box (decided on 20 November 2026, after the game was tried): started at the muzzle of the weapon's model, as Unreal Engine 5's tutorial does, a shot depended on the animation the server last posed (the first shot after an idle animation left the lowered weapon) and, for a player against a wall, started inside the wall and ran along its face.

**Gain.** Measured in the scripted fights, 48 tries each:

| case | before | now |
|---|---|---|
| A blaster bolt aimed level at a player 256 units away | the right arm in one shot in two, the head otherwise | the head every time |
| A rocket aimed from the eyes at a player's head | passes beside the head and hits the right arm: 85, the player survives | hits the head: 130, the player dies |
| A stormtrooper against a player standing with a saber | no bolt touches the player | the bolts reach the player: 218 blocked by the saber, sent back into the trooper (2 deaths) |
| A stormtrooper against a player holding the bryar | hits the left arm (1,656 damage) | hits the chest (2,070) |
| The emplaced gun aimed 2 degrees up at a player 204 units away | 144 of 432 bolts hit | 192 |
| A blaster bolt against a wall 16 to 48 units away, the view 75 degrees up to 75 down | lands beside the centre of the screen | lands on the point the eyes aim at, to 1 unit (480 shots) |

The bots with guns in free play (siege, 6 servers of 3 minutes before and after, measured with the weapon model's muzzle as the start, since dropped): 17.0 % of their missiles hit a player before, 16.4 % then, within the spread of the servers (13.8 to 19.0 %); their own aim error is larger than the offset was.

The cost: per shot, two traces (the ray from the eyes, the line from the eyes to the muzzle point); per aim of an NPC or a bot that shoots, the bolt of its target's chest (1.2 to 2.5 microseconds), at the 20 Hz instants; no byte on the network; 12 bytes per client, the angles its model was posed with. cgame: two more traces per frame for the crosshair while a projectile weapon is held.

<details>
<summary>Technical details</summary>

- `game/g_weapon.cpp`: `WP_AimPoint`, the ray against `CONTENTS_SOLID|CONTENTS_BODY` with the ghoul2 models, as the crosshair's, as far as `g_cullDistance` (the map's `distanceCull`). `WP_AimFromMuzzle`, in `FireWeapon` for the weapons of `BG_FiresFromMuzzle` (the bryars, the blaster, the bowcaster, the repeater, the flechette, the rocket launcher, the DEMP2's and the concussion rifle's primary fire; `game/bg_misc.cpp`, shared with cgame): from `CalcMuzzlePoint`'s point, unchanged, the direction towards the point aimed at; a point at or behind the muzzle point keeps the view's direction. That point is inside a player's box (at most 14.4 units from its axis, the box 15 wide on each side), so no wall stands between it and the eyes; for a shooter whose box is smaller, a wall in between is hit there, the shot going on along the line from the eyes to the muzzle point (towards the point aimed at, on the same wall, it would run along the wall's face). The weapons' spread is applied after, unchanged. The eyes are the entity's origin raised by its view height (`WP_EyePoint`), as `CalcMuzzlePoint` takes them.
- `WP_FireConcussionAlt` and `WP_DEMP2_AltFire` trace from the eyes; the concussion's beam is still drawn from the muzzle point (`EV_CONC_ALT_IMPACT`'s `origin2`). `WP_FireEmplaced`: the point from between the barrels (46 above the gun), each barrel's bolt towards it.
- The NPCs and the bots: `G_AimSpot` (`game/g_utils.cpp`) gives the target's `thoracic` bolt with the angles the server last posed its model with (`renderInfo.modelAngles`, stored by `WP_SaberPositionUpdate` after `G_G2PlayerAngles`), for a shooter holding a weapon that is not the saber, the melee or nothing; `NPC_FaceEnemy`, `NPC_CheckCanAttack`, `NPC_BSPointShoot`, `NPC_BSAdvanceFight` and `NPC_BSFollowLeader` aim at it from the eyes (`SPOT_HEAD_LEAN`), the sniper at the last place it saw its enemy from the eyes (`Sniper_CheckFireState`); the line-of-fire tests and the grenadier's and the Galak mech's lobs are unchanged. The bots: `headlevel` in `ai_main.cpp`.
- `cgame/cg_draw.cpp`, `CG_ScanForCrosshairEntity`: the ray from the predicted eyes along the predicted view; for those weapons, the same muzzle point computed from the predicted origin and view (`WP_MuzzlePoint`, as `CalcMuzzlePoint`), the same wall test, then the line to the ray's end, the crosshair where it first meets something. A speeder's rider holding the melee or the saber off: from the speeder (`CG_CalcVehicleMuzzlePoint`); a rider's own weapon: as before. `cg_dynamicCrosshairPrecision` removed, its default kept (the models traced); `cg_dynamicCrosshair` kept (decided on 20 November 2026), 0 drawing the crosshair at the centre as before.
- The scripted fights and their goldens: [progress/step-20-scenarios.md](progress/step-20-scenarios.md) section 18, [tools/gamestats/GOLDEN.md](tools/gamestats/GOLDEN.md) section 3.

</details>

## E. Reference

### 27. Settings and commands

Removed cvars. A removed cvar keeps the behaviour of its default, except `cg_smoothClients`.

| cvar | what stays | section |
|---|---|---|
| `sv_fps`, `bot_debugClientRate` | a tick of 10 ms; the bots send a command per tick | 1 |
| `g_synchronousClients`, `g_forceClientUpdateRate` | one command per player and tick; the last command repeated 250 ms | 2 |
| `cl_timeNudge` | the display delay is computed | 4 |
| `cg_smoothClients`, `g_smoothClients` | the other players between two snapshots, not smoothed; the messages as with `g_smoothClients 1` | 5 |
| `rate`, `snaps`, `sv_clientRate`, `sv_ratePolicy`, `sv_minRate`, `sv_maxRate`, `sv_lanForceRate`, `sv_snapsMin`, `sv_snapsMax`, `sv_snapsPolicy` | a snapshot per tick | 8 |
| `cl_maxpackets`, `cl_lanForcePackets`, `cl_packetdup` | a packet per tick, the commands of 2 packets repeated | 8 |
| `cl_timeout`, `sv_timeout`, `sv_zombietime` | 60 s while connecting, 30 s in the game, 2 s of zombie state | 8 |
| `pmove_float`, `pmove_fixed`, `pmove_msec` | exact velocity, steps of one tick | 9 |
| `cg_smoothCamera` | the default's camera damping | 11 |
| `g_randFix` | the default's correct range | 12 |
| `g_debugSeed` | the engine's `com_debugSeed`, which seeds every stream of the three games | 37 |
| `com_validateZone` | no walk of every block at each allocation; each block checked when it is freed | 83 |
| `sv_padPackets` | nothing: it padded only OpenJK's format | 13 |
| `cg_dynamicCrosshairPrecision` | the crosshair's ray traced against the players' models | 26 |
| `s_khz`, `s_mixahead`, `s_mixPreStep`, `s_separation`, `s_testsound`, `s_soundpoolmegs`, `s_sdlBits`, `s_sdlChannels`, `s_sdlDevSamps`, `s_sdlMixSamps` (and the menus' `s_UseOpenAL`) | OpenAL Soft mixes at the device's rate and pans in 3D; every sound decoded when registered, outside the zone | 33 |
| `s_doppler` | Doppler on, for every moving sound | 33 |
| `s_threshold1` to `s_threshold4` | the lip sync's levels, Jedi Academy's (0.3, 4, 6, 8) for every game | 33 |
| `cl_aviFrameRate`, `cl_aviMotionJpeg`, `cl_avi2GBLimit`, `cl_forceavidemo`, `r_aviMotionJpegQuality`, and the single player's `cl_avidemo` | no video recorder: a player records with a program made for it | 33 |
| `r_gammaShaders` (the multiplayer's) | the brightness applied by the output stage's pass, to every picture | 42 |
| `r_overBrightBits` | no overbright, as with the default: the lights at their own scale | 42 |
| `cm_noCurves`, `cm_playerCurveClip`, `cm_noAreas` | the curved patches collide, those that are player clips stop the players, the doors close their areas | 48 |
| `cm_extraVerbose`, `com_showtrace` | no message per patch, no count of the traces | 48 |
| `cm_debugSize`, `r_debugSurfaceUpdate` | the drawing of the last patch hit is gone: `r_debugSurface 1` draws the collision | 48 |
| `r_patchStitching` | the edges of neighbouring curved patches stitched, as with the default and in the single player | 83 |

Changed: `r_debugSurface 1` draws the collision around the view instead of the facets of the last curved patch a trace hit; 2 and above still draw the bots' areas (section 48). `cl_shownet` has levels 1, 2 and 3 (section 13). `g_userinfoValidate` has a new default (section 8). `r_ext_compress_textures` defaults to 0 in the three games: the graphics driver no longer compresses the textures (section 25); a configuration file holds it only where a player had set 0, so nothing is to reset.

Changed: the lagometer (`cg_lagometer 1`) counts in time and shows one more measure. A column was one drawn frame (upper graph) or one snapshot (lower graph): the graph held 0.48 s at 100 frames per second and 0.14 s at 333, so a loss left it before it could be read, sooner for a player at a high frame rate. A column is now 50 ms of real time and shows the worst of what happened in it: 2.4 s for everyone. Every bar is a delay, so a thin graph is a good connection: the usual values are about one pixel high.

| where, colour | what it measures | what it means for you | usual | when it grows |
|---|---|---|---|---|
| top, cyan (new) | how long your command waited on the server before the tick that ran it (the input margin; the highest of the 50 ms) | a delay added to your keys and your mouse; the client keeps it as short as it safely can | about 4 ms: 1 pixel (12 pixels for 50 ms) | your packets reach the server irregularly: the client then sends them earlier so that none is late |
| top, magenta (new), the whole band | a command reached the server after its tick | the server ran that tick with your previous command; what you had just pressed took effect a tick later (10 ms) | none | packets of yours late or lost |
| middle, blue, below the line | how far behind the newest snapshot the world is drawn (the farthest of the 50 ms) | the other players are shown that much in the past, on top of the network's own delay | 7 to 11 ms: 1 pixel (16 pixels for 150 ms) | the snapshots arrive irregularly or get lost: the client waits longer so that the next one is there in time |
| middle, yellow, above the line | a frame was drawn after the newest snapshot ran out: the next one was late | the other players stand still for that time, then catch up at once | none | a snapshot later than the blue delay covers |
| bottom, green | your ping (the highest of the 50 ms) | the round trip to the server: your own movement is predicted, but hits, damage and the other players reach you after it | 20 ms is half a pixel, 100 ms about 3 pixels (24 pixels for 900 ms, as before) | the route to the server |
| bottom, yellow in place of green | the server held a snapshot back to respect the rate | a snapshot sent late | none: the rate is 200,000 bytes per second | a message far larger than usual |
| bottom, red, the whole band | a snapshot of the server never arrived | the other players' positions of that tick are missing: if the next snapshot is not there in time, they stand still until it comes (the yellow above the line) | none | loss on the way from the server |
| an empty column | nothing was read in those 50 ms | the connection was interrupted, or the client itself was stopped (a load, for example) | none | |

The client gives cgame the input margin with each snapshot (`snapshot_t`, `cgame/cg_public.h`): the client and cgame must be of the same build. Details: [progress/step-14-fixed-tick.md](progress/step-14-fixed-tick.md) section 16.

Added cvars, all for debugging or measuring:

| cvar | side | what it does |
|---|---|---|
| `sv_netcodecCompare` | server | also codes each message and each client packet in OpenJK's format and prints the byte ratios, every 10 s (1) or every message (2) |
| `sv_netcodecMaxBytes` | server | the largest message the server codes (0: 49,152 bytes), to test what happens to larger ones (section 19) |
| `cl_debugInterpForce`, `cl_debugInterpDelay` | client, cheat-protected | force a display delay (section 4) |
| `cg_testChase` | client, cheat-protected, default 0 | an aid of the measuring sessions: the view turned at each frame to the nearest other living player or NPC, so that a scripted player meets the bots (`docs/modernization/tools/predict/prediction_session.sh`) |
| `com_demoAllSnapshots` | engine (multiplayer), cheat-protected, default 0 | a demo recorded with every snapshot, where it keeps one in two (section 14's size), so that a measure of the drawing plays each snapshot at its time (section 69) |
| `net_delaysim`, `net_jittersim`, `net_losssim` | engine (multiplayer), default 0 | a latency and a loss to measure the prediction and the interpolation on one machine: the milliseconds each packet takes, each way, up to how many more at random, the order kept, and the percent lost; the loopback's packets of a listen server delayed when sent, the datagrams of a dedicated server and its client when received; the packets dated when they come, as a datagram; the draws from `com_debugSeed` when it is set |
| `s_muteWhenUnfocused` | client, archived, default 1 | the sound muted while the window has not the focus (section 33) |
| `s_reverb` | client, archived, default 1 | the reverb of the zones; 0 switches it off, the walls and the water still muffling (section 34) |
| `s_musicMult` | client (multiplayer cgame) | the music's level, which the cgame lowers to 0.3 under a short tune (becoming the Jedi Master, dying as the Jedi Master) and raises back over a second; at most 1, back to 1 at a disconnection (section 38) |
| `s_device` | client, archived, default empty | the output the sound plays on, by its name ("Sound device" in the sound menus); empty, the system's default, followed when it changes (section 36) |
| `com_debugSeed` | engine (server and client, the three games), cheat-protected | a non-zero value seeds every random number stream at each level's start (the game, the cgame, the UI, the engine, the renderer's weather), each with its own sequence: with `fixedtime` set before the level loads, a run replays the same game and the same sounds (section 37) |
| `r_debugSurfaceContents` | client, cheat-protected, default 0 | the contents `r_debugSurface 1` draws, a mask of the map's contents bits (1 solid, 2 lava, 4 water, 16 player clip, 32 monster clip, 64 bot clip, 128 shot clip, 131072 slime); 0 draws them all (section 48) |

Added commands. The statistics commands print their counters since the previous call.

| command | side | what it prints |
|---|---|---|
| `svnetstats` | server | the server's CPU time: the server frames and, within them, the game frames, the bots, the players' commands and the snapshots sent, each with its count, mean and largest time, the frames longer than a tick and the share of one core. Then for each client: messages, bytes per message, messages sent raw, snapshots without a base, snapshots cut to fit, the base's age; the ping; server commands sent and repeated, by cause; client packets, bytes per packet, packets not decoded or dropped above the packet rate, commands per packet, packets lost on the way and the length of each run of losses; how much the time a snapshot leaves changes against the game clock; the ticks run with and without the player's command, the late commands, the mean and lowest input margin |
| `netstats` | client | messages lost on the way and not decoded, bytes per message, snapshots without a base, the base's age; the display delay, the jitter of the arrivals, the frames drawn past the newest snapshot; the command clock (how far ahead of the drawn time, the mean and lowest input margin the server reported); client packets sent, bytes per packet, packets coded without a base |
| `predictmiss` | client (cgame) | writes `predictmiss.txt`: every difference between the predicted player state and the server's (section 6); the position misses of the first prediction of each tick too, the one the player saw first, over the whole horizon of the prediction; the ticks in a saber lock, on a mover and in a private duel's countdown with their misses; with `cg_predictShadow 1` (cheat), a second prediction of each frame with a change being measured, compared on the same ticks (section 68) |
| `posetruth` | server (game module) | writes `posetruth.txt` until called again: at each tick, each player's and NPC's pose as the server poses it for its saber's traces (origin, view angles, animations and their frames and loop lengths, the legs' and torso's turns, each blade, the yaw to a look target) |
| `posedrawn` | client (cgame) | writes `posedrawn.txt` until called again: each other player's and NPC's pose as each frame draws it; `docs/modernization/tools/predict/pose_cmp.py` compares it with `posetruth.txt` (a looping animation's frames modulo its length), `pose_causes.py` sorts the blade's errors by cause, `pose_halves.py` gives a half's frames by animation, `blend_pop.py` the blade's jump at each change of animation, `pose_demo.sh` plays a demo at a fixed frame time writing it (section 69) |
| `gamestats` | server (game module) | combat statistics: saber swings, wounds, damage, blocks, parries, locks; projectiles blocked, force damage, deaths; for each force power the starts, the periodic events and the time held; the health taken and the deaths by cause, the shots by weapon and fire mode, the saber attacks started, bounced or deflected by style, the special saber moves started by move; during a scenario, what each bot did by role (health and force given and taken, the instants off the ground, knocked down, mind tricked and in a saber lock, the distance moved, the end place) and what they added to the scores (each role's score and captures, the red and blue team scores) |
| `scenario` | server (game module), cheat | `scenario saber <repetitions> <fast\|medium\|strong\|dual\|staff> <mode> [distance]` (the modes `idle`, `attack` and the special moves: `throw`, `lock`, `kata`, `back`, `backcrouch`, `jump`, `lunge`, `cartwheel`, `backflip`, `kick`, `airkick`, `rollstab`, `stabdown`), `scenario force <repetitions> <power> [level] [distance] [the defender's level]`, `scenario weapon <repetitions> <weapon number> <0\|1\|2> [distance]`, `scenario turret <repetitions> <g2\|hoth> [distance]`, `scenario off`, with the options `hold=`, `rep=`, `pickup=` (a holocron or the Jedi Master's saber in front of the attacker, which walks onto it first) and `target=ally` (the attacker's teammate as the target) (the syntax in full at the top of `game/g_scenario.cpp`): two or three bots that are not spectators, placed face to face and reset every 2 s, play a fixed script of commands timed in milliseconds; `gamestats` is printed at the end. With `scenario_trace <n>` the two bots' state at every 20 Hz instant and every health loss are printed for the first n repetitions. Every reset puts the bots back in a state that does not depend on what came before |

`cg_showmiss` prints two more kinds of lines (section 2).

Removed commands: `video`, `stopvideo` (the video recorder), `mp3_calcvols` (section 33). Changed: `s_show 1` (cheat) writes the sound log, one `SNDLOG` line per sound started, replaced, merged or ended and the voices playing (section 33).

### 28. Build, tests and repository

| | OpenJK | this branch |
|---|---|---|
| New library | | `src/codemp/netcodec/`: C++20, its interface for the engine in `engine.h`, trained tables compiled in; linked by the client and the dedicated server |
| Math functions | the C library's | `libs/llvm-libc/`: the headers of LLVM libc's math functions (Apache 2.0 with LLVM exceptions, a fixed commit, `update.py` to refresh them); `src/shared/qcommon/q_libm.cpp` in the static library `qlibm`, linked by every binary that uses `q_math.c`, the single-player targets included; `-ffp-contract=off` for GCC and Clang |
| Image libraries | libjpeg 9a and libpng 1.6, built with the project on Windows only; the system's on Linux | `libs/wuffs/` (Wuffs, MIT, decodes JPEG, PNG and TGA) and `libs/stb/` (stb_image_write, writes the screenshots and the video capture), vendored and compiled inside `src/shared/rd-common/tr_image_codec.cpp`, the only file that knows them, shared by the multiplayer and the single-player renderers with the loader (`tr_image_load.cpp`); the multiplayer renderers no longer link libjpeg, libpng or zlib; `lib/jpeg-9a` and `lib/libpng` are removed from the repository, with the options `UseInternalJPEG` and `UseInternalPNG`; the single-player renderers build the same two files; the measurements: `docs/modernization/tools/imagebench/`, [surveys/image-libraries.md](surveys/image-libraries.md) |
| Compression libraries | zlib 1.2.8, built with the project on Windows only, the system's on Linux; minizip, always the repository's | `libs/zlib-ng/` (zlib-ng 2.3.3, zlib licence, its source tree built by its own CMake file on every platform), known to `src/shared/qcommon/q_pk3.cpp` only, one file for the multiplayer and the single-player engines; `lib/zlib` and `lib/minizip` are removed from the repository, with the option `UseInternalZlib`; nothing links the system's zlib any more; the measurements, the checks of the reader and its fuzz target: `docs/modernization/tools/zipbench/`, [surveys/compression-libraries.md](surveys/compression-libraries.md) |
| File system | `qcommon/files.cpp` twice: 3,071 lines in the single-player engine, 4,384 in the multiplayer one, 56 functions identical and 21 nearly | one: `src/shared/qcommon/files.cpp` and its interface `src/shared/qcommon/files.h`, built by both engines; what differs between them (the configuration files' names, the modules loaded from pk3 files, the sound buffer cleared before a read) is in each engine's `qcommon/files_engine.h`. The multiplayer engines' machine code is unchanged; the single-player engine gets the multiplayer file system, whose pure-server code stays idle in it, and opens the same files in the same order on a scripted session |
| Random numbers | `holdrand` in `q_math.c`, the C library's `rand()` | `src/shared/qcommon/q_rand.h` and `q_rand.c`; tools `docs/modernization/tools/rng/` |
| Scripted fights | | `docs/modernization/tools/gamestats/scenarios.sh` runs the scripted cases on Windows or Linux and compares them with `scenarios_golden.txt`, the same on every platform (`scenarios_golden_step14.txt` holds the counts of step 14 part 4b, the commit the first cases come from; 40 cases until plan step 20, which widens them: [progress/step-20-scenarios.md](progress/step-20-scenarios.md)) |
| Tests of the library | | round trip on about 36,000 recorded messages, 100,100 synthetic messages, malformed-input test and fuzzer, determinism hashes per compiler, movement determinism (game against cgame, compiler against compiler); client packets: 100,000 synthetic packets, the recorded packets through the library and through the engine interface, 400,000 malformed packets, and a fuzzer |
| Language and targets | C++11 (`-std=c++11`); Windows in 32 and 64 bits, Linux, macOS, the BSDs, and code for PowerPC, Alpha, Solaris, IRIX and Cygwin | C++20 for every C++ target, MSVC in strict mode; Windows x64, Linux and macOS (x86_64 and arm64) only (section 31) |
| Compilers checked | | MSVC x64, GCC 12 and 16, Clang (llvm-mingw on Windows, Clang 14 on Linux); 32-bit builds were checked until 16 November 2026 |
| `.gitattributes`, `.gitignore` | | line endings of scripts, demo files and local traces ignored |
| GitHub workflow | installs libjpeg, libpng and zlib on Linux and macOS; builds Windows and Linux in 32 and 64 bits | installs none of them, since no build links them; 64-bit jobs only (not run) |
| Study, plan, progress | | `docs/modernization/` (this folder) |

### 29. Name: ModernJK

**Before.** The game carries OpenJK's names: the programs `openjk.x86_64` and `openjkded.x86_64`, the window "OpenJK (MP)", the configuration `openjk.cfg` (`openjk_server.cfg` for the dedicated server), the settings folder `Documents\My Games\OpenJK` on Windows and `~/.local/share/openjk` on Linux, the modules in a folder `OpenJK`, the version "OpenJK-MP".

**Now.** Everything a player sees is named ModernJK: `modernjk.x86_64` and `modernjkded.x86_64`, the window "ModernJK (MP)", `modernjk.cfg` and `modernjk_server.cfg`, `Documents\My Games\ModernJK` and `~/.local/share/modernjk`, the folder `ModernJK`, the version "ModernJK-MP". The single-player game is renamed the same way: `modernjk_sp.x86_64`, the window "ModernJK (SP)", `modernjk_sp.cfg`, the version "ModernJK".

**Why.** The branch is a game of its own (15 November 2026): it does not play with OpenJK or the base game (section 30), so it does not take their names or their files.

**Gain.** An OpenJK and a ModernJK installation no longer share a configuration file or a settings folder. The cost: a configuration of OpenJK is not read any more; copy `openjk.cfg` to `modernjk.cfg` (and `openjk_server.cfg` to `modernjk_server.cfg` on a server) to keep it.

<details>
<summary>Technical details</summary>

`src/codemp/qcommon/q_shared.h`: `PRODUCT_NAME` (which names the configuration files), the window and console titles, the settings folder's names, and `MODERNJKGAME` (formerly `OPENJKGAME`), the folder the engine looks in for the modules; `src/codemp/qcommon/game_version.h`: `JK_VERSION`. The top-level `CMakeLists.txt` names the programs (`MPEngine`, `MPDed`) and the project; `src/codemp/cgame`, `src/codemp/game`, `src/codemp/ui` and the single-player `src/code/game` install the modules in `ModernJK`; the Windows resources (`src/codemp/win32/modernjk.rc`, `modernjkded.rc` and the modules') and the icons (`src/shared/icons/ModernJK.ico`, `modernjkcmd.ico`) are renamed, as are the installer's names (`cmake/Modules/InstallConfig.cmake`). The names in the build and the code that meant this repository are renamed too: `InModernJK`, `MODERNJK_VISIBILITY_FLAGS`, `ModernJKLibDir`, `modernjk_add_zlib_ng`, `netcodec_MODERNJK_DIR`, the single-player cgame calls `CG_MODERNJK_MENU_PAINT` and `CG_MODERNJK_GETMENU_BYNAME`, the build folders `build-modernjk/` and `build-netcodec/modernjk-clang`. Unchanged: the copyright notices, the comments that name OpenJK's own code or choices, and the names of the Jedi Outcast engine (`openjo_sp`, OpenJK's name for it).

</details>

### 30. Compatibility

| combination | works |
|---|---|
| Branch client with branch server | yes |
| Branch client with an OpenJK or base game server, or the reverse | no, and the connection is not refused: the protocol number is still 26, so the two sides connect and nothing they receive makes sense (decided at the end of the plan) |
| Branch build playing an OpenJK or base game demo | no |
| Demo of the branch played by OpenJK | no |
| Game and cgame modules built from OpenJK with the branch engine | not checked since the server ticks at 100 Hz (it worked before plan step 14). OpenJK's game code run at 100 Hz does not play as at 20 Hz (section 1). The server's game and the client's cgame must come from the same source, or the prediction misses |
| Mods that widened `user*` fields with the overrides files | they get the full values without the files (section 13) |
| Server browser, master server, `getstatus`, `getinfo` | yes, unchanged |
| Configuration files from OpenJK | yes, once copied under the new name (section 29); removed cvars are stored and never read |

### 31. C++20, 64-bit Windows, Linux and macOS

**Before.** OpenJK's C++ is built as C++11, and its build and code still carry 32-bit Windows and Linux, the BSDs, and branches for PowerPC, Alpha, Solaris, IRIX and Cygwin. A 32-bit Windows build made with MSVC played its sound through OpenAL and EAX (with the 32-bit `OpenAL32.dll` and `EaxMan.dll`, also copied into the 64-bit installations); every other build mixes its sound itself.

**Now.** Every C++ file is built as C++20, MSVC in its strict standard mode (the C files stay C until plan step 18). The build stops on a target that is not 64-bit or not Windows, Linux or macOS; Windows is x86_64 only, Linux and macOS x86_64 or arm64. The code of the other targets, the OpenAL and EAX path and their libraries are removed. Every warning of a clang build is fixed and every string literal is const (MSVC's strict mode refuses one given as `char *`); three bugs of the single-player game it showed are fixed as their code meant: an air kick no longer counts in the multikick, a fall kills only past the health (at least 20, five times for a howler), and the ragdoll leaves flat ground alone. The warnings of MSVC and GCC 12 are fixed the same way, and the bugs they showed with them: in multiplayer, a skin name sent by another player could write one byte past a buffer of the client, an effect file's value made only of spaces left a range unset, and the Galak mech could lob with an unset velocity; in single player, the seeker's spawn trace used a random box, the DEMP2's charged shot detonating in the air took a random direction for its effect, loading a save of the original game read past its data, and a long misc_model name overflowed its buffers. rend2, OpenJK's experimental renderer, is removed (a more recent one is to come).

**Why.** One language level and three systems in 64-bit (16 November 2026): the platforms the game is built and tested on, and a modern C++ for the work ahead (the C code in C++, plan step 18; a modern CMake project, step 19; the new platform layer, step 15).

**Gain.** No change in game: the 40 scripted scenarios give the same counts. Less code to read and keep (about 5,700 lines of sound code for a path no 64-bit build compiled). A bug fixed: the `com_affinity` setting on Windows x64 filled only half of the processor mask and left the rest uninitialized. The cost: no 32-bit build.

<details>
<summary>Technical details</summary>

Top-level `CMakeLists.txt`: `CMAKE_CXX_STANDARD` 20, required, without extensions (MSVC's `/std:c++20` implies `/permissive-`), the checks of the pointer size, the system and the processor, the x86 flags removed (`/arch:SSE2`, `-msse2`, `-mstackrealign`, `-mfpmath=sse`: none changed the x64 code). `src/shared/qcommon/q_platform.h` refuses another processor on Windows and another system. Removed: `id386`, `idppc` and their code, the `USE_OPENAL` blocks of `snd_dma.cpp`, `snd_mem.cpp`, `snd_local.h` and `sdl_sound.cpp`, `client/OpenAL`, `client/eax`, `lib/OpenAL32.lib`, `lib/ALut.lib`, the x86 binaries of `libs/SDL2`, the i686 toolchain files, the presets `msvc-x86`, `mingw-clang-x86` and `gcc-x86`, and `netcodec_pmove_101` (the original 1.01 movement code in 32-bit x87; its results: [progress/step-06-cpp-codec.md](progress/step-06-cpp-codec.md)). `codemp/rd-rend2` and the option `BuildMPRend2` removed. `CMAKE_CXX_SCAN_FOR_MODULES` off (the project has no C++20 module; MSBuild's scan files of two sources named `files.cpp` collided). The warnings and how each was checked: [progress/step-17-cxx20-64bit.md](progress/step-17-cxx20-64bit.md).

</details>

### 32. Not changed yet

| subject | where |
|---|---|
| Lag compensation: none, as in OpenJK (planned for the hitscan shots, dropped on 14 November 2026) | plan step 14, part 8 |
| The freeze when the scoreboard first shows players whose models are not loaded: shorter (20 ms per model instead of 71, section 25), but the models waiting are still loaded in one frame, their images read and decoded while the game waits | not planned (14 November 2026: enough for now) |
| A long client hitch: beyond 1.28 s the oldest snapshots are skipped (1.6 s in the base game) | tested, left as it is (plan step 14, part 11) |
| Priority and culling per client: no priority; the culling against wallhacks prototyped | plan step 40, optional, likely never done (28 December 2026) |
| The delay the other players are drawn with depends on your frame rate: about 2 ms at 100 frames per second, 7 at 125, 11 at 333 | kept as it is (15 November 2026): extrapolating would make the delay equal but guess the positions and the angles; a fixed delay would add a few milliseconds at 100 and 125 frames per second |
| Encryption, or a replacement for the removed obfuscation; several download blocks per message | plan step 12 |
| Tables retrained on games of this build; the force power levels the prediction lacks; a wider `saberAttackChainCount` | plan step 13 |
| The client's window and input rewritten on SDL 3 | plan step 15 |
| Protocol number, handshake, support of the old protocol, old demos | end of the plan |
| An acknowledgement bitfield, a snapshot history sized from the round trip | not planned (reasons in [progress/step-10-acks-reliable.md](progress/step-10-acks-reliable.md)) |

## F. The sound

### 33. The sound on OpenAL Soft

**Before.** OpenJK plays the sound with the base game's software mixer, one copy in each engine: 32 channels shared by every sound, the looping ones included; a new sound takes a free channel or the oldest one, whatever its loudness or distance; the looping sounds are added again at every frame and those of one file are merged into one channel; the mixer paints 150 ms ahead in 16-bit integers with hard clipping, takes the nearest sample when it resamples and pans only left and right; SDL 2 plays the result. MP3 files are decoded by FreeAmp's decoder of 1995. Settings choose the mixing rate (`s_khz`, the menu's "sound quality") and EAX, which OpenJK cannot play.

**Now.** One sound module for the multiplayer and both single-player games (`src/shared/sound`), on OpenAL Soft 1.25.2:

- every sound is played with a class (voice, weapon, saber, force, vehicle, world, body, ambient, interface, announcer) that gives its distances, its volume (voices or effects), its priority and its own gain (the sabers' sounds 2 dB down, tuned by ear), and, where one sound must replace another, a slot of its entity (a new line cuts the character's last one, a shot cuts the weapon's charge);
- at every frame the 64 sounds loudest where you stand are mixed, four at most of one sound and its variants (a near sound before a far new one, a fast weapon's newest shots), the looping sounds of one file one sound as before (the torches of a room one fire, not echoes of one another, a crowd's hums of one saber one hum), their sum capped as before at full volume on each ear in front, whatever the volume setting; the others are followed silently and heard again from where they have got to when they become loud enough;
- the looping sounds are started once, moved and stopped;
- real Doppler for every moving sound; under water, every sound muffled;
- the loudness after the standard for games at home, ASWG-R001 (Sony's Audio Standards Working Group, recommended by Microsoft and Nintendo too through the Game Audio Network Guild): -24 ±2 LUFS of integrated loudness (ITU-R BS.1770) at the default settings, measured on duels at -23.2 LUFS; the peaks held 2 dB under full scale by OpenAL Soft's limiter, so that their true peak stays under the standard's -1 dBTP (-1.7 dBTP at worst, a crowd with every slider at 1); the volume settings moving the loudness evenly;
- the system's default device followed (headphones plugged in, a device removed); the sound muted, not paused, while the window has not the focus (`s_muteWhenUnfocused`);
- the files decoded by the reference decoders: dr_mp3, dr_wav, libFLAC and stb_vorbis; a sound's name is looked for as `.flac`, `.wav`, `.ogg`, then `.mp3`; every sound decoded when it is registered;
- the music and the single player's dynamic music streamed, the cinematics' sound on a stream of their own;
- the video recorder removed;
- the "sound quality" and "EAX" items removed from both games' menus (a `modernjk.pk3` for each game).

**Why.** The defects below, each shown in game on the old mixer by a sound log first; one code for the three games instead of two copies; a library that mixes on its own thread in floating point, with a good resampler, and that follows the system's devices.

**Gain.**

| fix | before | now |
|---|---|---|
| A crowded fight | the 32 channels full: a new sound cut the oldest still playing, a near hit as well as a far footstep (crowd: 4,932 sounds cut in 90 s) | 64 sounds mixed, the quietest followed silently; none cut (crowd: the 64 full at 57 % of the frames, up to 147 more followed) |
| A sound that starts out of range | stopped for good at its first silent frame, even if its source comes closer (free play: 812 in 90 s) | followed silently, heard when it comes in range (none lost) |
| Doppler | on the multiplayer's missiles only, with a wrong formula: your own rocket started 2.76 times higher (about 18 semitones) for 70 ms, a missile passing close chirped as it left | real Doppler for every moving sound, the speed of sound about 12,000 units per second: a rocket about one semitone lower going away, higher coming |
| The rocket launcher's lock | its ticks and tone played at the target, at 0.41 to 0.48 of their volume 900 units away, silent beyond 1,506 | at your ears, as a cue of the screen |
| "No force" (multiplayer) | played at the first player's position (entity 0), faint or silent for everyone else | at your ears |
| Shots (multiplayer) | every shot played twice, by the weapon's sound and by its muzzle effect, 6 dB louder than in the single player; an alternate shot played the regular shot's sound beside its own | once, the muzzle effect's, as in the single player, played as the shooter's in the three games: your own at your ears, the others' from the shooter, every shot 2 dB above the sound as recorded; the alternate shots their alternate effect's own sound; your own shot heard with the gun hidden or zoomed |
| The rocket's explosion | two copies of one sound at the same instant (its effect asks for two) | one sound at twice the volume: as loud, one voice |
| Sabers hitting walls | multiplayer: every hit on a wall anywhere in the level cut the one playing elsewhere (crowd: 2,527 cut); a blade scraping a wall asked for a sound every 100 ms, each cut by the next 100 ms after its start; single player: one per character, from the character, cut by its next, for one blade drawn in N | in the three games each blade's own sounds, from the point it touches: a blade scraping a wall plays a sound every 250 ms, four at once at most, each whole, those after the first 3 dB down (a 3 s scrape: twelve); a new strike after the blade left the wall heard at once; never two of one blade within 100 ms; four at once at most of the level's hits on walls |
| A saber turning on (multiplayer) | a single saber's ignition played with a second sound, the default of the absent second saber (`enemy_saber_on`), by the client and the server; a player appearing heard turning its saber on twice, 7 ms apart (the cgame's refreshes of the weapon's model taken for weapon changes), and every player seen for the first time heard turning it on (fifteen bots arriving: 60 ignitions) | once per real change, in the client and the server: a switch to the saber, a spawn, a respawn; a removed saber silent; none for a player seen for the first time (fifteen bots arriving: 25) |
| Debris | each chunk of a breaking object cut the previous one | each chunk its own sound |
| The ambient sets' calls (Yavin's creatures) | the delay before the next call drawn again at every frame: nearly always the shortest, about every 10 s where the set asks for 10 to 50 | the delay drawn once, between the set's two times |
| The MP3 files | the old decoder inverted the polarity, decoded 50 files wrongly and cut the end of 3,054 sounds | the reference's samples; the sounds start 26 to 38 ms earlier (the encoder's header skipped) |
| The mixing | nearest-sample resampling, 16-bit integers clipped, left and right only | OpenAL Soft: the bsinc24 resampler, floating point, 3D panning |
| A cinematic's mono sound | queued as mono though decoded as stereo pairs: its first half at half speed (read in the code) | queued as stereo |
| Under water | nothing (only the EAX path, which OpenJK cannot play, muffled the sound) | every sound muffled, -30 dB at 5 kHz |
| The volume settings | `s_volume`, `s_volumeVoice` and `s_musicvolume` a straight gain: the settings heard crowded near 0 (0.05 is -26 dB), most of each slider useless | their cube, the slider moving the loudness evenly over its whole course: 0.5 is -18 dB, 1 the sounds as recorded; the defaults the same levels as before (`s_volume` 0.79, `s_musicvolume` 0.63, `s_volumeVoice` 1); a configuration set on the old curve to be set again once (with the mix's margin below, 0.048 is now about 0.51) |
| The loudness | the game mixed far louder than recommended: a duel at the default settings -15 LUFS, a crowd's peaks 15 dB above full scale at full volume, clipped by the device | the whole mix 9 dB down: a duel at the default settings -23 LUFS (ASWG-R001's -24 ±2 LUFS for games at home), OpenAL Soft's limiter holding a crowd's peaks 2 dB under full scale (sample peaks, 1 ms of look-ahead) instead of clipping, their true peak under ASWG-R001's -1 dBTP (+0.4 dBTP with the library's threshold at full scale) |
| The window loses the focus | the device paused, the sound's clock frozen | muted, the sound going on (`s_muteWhenUnfocused 0` keeps it) |
| Another sound device | the device chosen at the start kept | the system's default device followed |

Costs: a level's sounds take 36 to 44 MB as decoded samples (measured on `mp/ffa3` and `yavin1`), where the old zone held 15 to 31 MB with the voices kept as MP3; the video recorder is gone (a program made for it records the game); the single player's saved games of OpenJK are refused (their version raised: a character's voice is written as its state, its saber's last hit on a wall no longer written). The mixing's CPU and latency are measured with the reverb in plan step 21, part 5.

<details>
<summary>Technical details</summary>

| | OpenJK | this branch |
|---|---|---|
| Code | `client/snd_*.cpp`, `snd_mp3.cpp` or `cl_mp3.cpp`, `mp3code/` in each engine; `sdl/sdl_sound.cpp` | `src/shared/sound` (a static library, its tests `modernjk.sound` and three fuzzers), `engine/` compiled by each engine |
| The modules' access | the multiplayer's import tables (`S_*`, `AS_*`); the single player's numbered system calls; `gi.VoiceVolume` | one `sound::Api*` in every import table (`trap->sound`, `gi.sound`) |
| The cgames' sound | each cgame calling the engine's sound itself (`trap->S_*`, `cgi_S_*`) | one layer for the three cgames, `src/shared/cgame/cg_sound.cpp`, compiled by each against its own headers; each tree's own part in its `cgame/cg_sound.cpp` (the engine's sound, an entity's velocity, an NPC's type) |
| A sound sent by the server (multiplayer) | its channel in the event | its class, slot and loop flag packed in the same field (`BG_PackSoundEvent`, `src/shared/qcommon/q_sound.h`) |
| The data's channels (animation events, scripts, effects) | played on that channel | turned into a class and a slot (`BG_SoundUseOfChannel`) |
| Lip sync | an integer: -1, 0, 1 to 4 | an explicit state (not talking, silent, levels 1 to 4) |
| Voices | positioned, 768 to 2,018 units; quiet ones 346 to 596; the howler's and the sand creature's as normal voices | the same distances; the howler's and the sand creature's as quiet voices, as the EAX path played them |
| `CHAN_LESS_ATTEN` | 2,048 units in the multiplayer, 1,280 in the single player | the vehicle class, 2,048 to 3,298 everywhere |
| The listener's own sounds | not positioned, at 0.75 | the same |
| Latency | the mixer painting 150 ms ahead (about 70 ms estimated) | OpenAL Soft's default, 3 periods of 512 frames (about 32 ms reported on Windows) |

The work, its decisions, the inventory of every call and the sound logs: [progress/step-21-sound.md](progress/step-21-sound.md).

</details>

### 34. The reverb by zones

**Before.** OpenJK has no reverb. The base game had one, by zones (the files `eagle/<map>.eal`, made with Creative's editor), but only through its 32-bit OpenAL path with Creative's EAX Manager, on a sound card with EAX and with `s_UseOpenAL 1` (off by default in the multiplayer and in Jedi Outcast); OpenJK removed that path (section 31), so every room sounds dry, and the walls and pillars the files describe muffle nothing.

**Now.** Each map's reverb by zones, as the original's EAX path played it, through OpenAL Soft's EFX, in the multiplayer and both single-player games:

- the game's zone files converted once (`tools/eal_converter`), 57 for Jedi Academy and 26 for Jedi Outcast's single player, in each game's `modernjk.pk3` (`eagle/<map>.efxzones`); every map both games play has one;
- the reverb of the room you stand in and, on 37 of Jedi Academy's maps (15 of its 23 multiplayer maps), the reverbs of the two rooms whose door is nearest, each heard from its door as you turn; every sound sent to the reverb of its own room;
- on the other maps (Jedi Outcast's, most of the duels, the academy) the reverb of the room you stand in, turning into the next room's in one second;
- the walls between rooms and the pillars inside one muffle the sounds behind them, as the files say; the characters' voices never, as in the original;
- under water, the "underwater" reverb beside the muffling of section 33;
- `s_reverb` ("Reverb:" in the sound menus of the three games, on by default) switches the reverb off; the walls, the pillars and the water muffle all the same, for every player.

**Why.** The game's sound designers made a reverb for every map, which no one has heard since sound cards with EAX are gone (hardware EAX ended with Windows Vista), and never in a 64-bit build or on Linux.

**Gain.**

| fix | before | now |
|---|---|---|
| A room's sound | dry everywhere | the room's reverb: a hall's long tail, a corridor's short one, a cave's echo |
| The rooms around | nothing | on `mp/ffa3` in the hall of the TIE fighter, the lunch room heard through its door and the north hall to the side; their reverbs panned towards their doors in the listener's whole orientation (the original's pan took the view's pitch for a turn: looking up 60 degrees moved a door ahead to the side, looking straight up put every door in one direction of the world) |
| `mp/siege_korriban` | (the original) its file refused for one room without its first aperture, played with one reverb | its neighbours, as on the other multiplayer maps |
| A sound behind a wall | as loud as in the open | muffled as the file says: behind the glass walls of Jedi Outcast's `doom_comm`, at 0.58 of its level and its high frequencies 14 dB lower; Jedi Academy's only wall, in `t1_danger`, -1,507 mB |
| A sound behind a pillar | as loud | muffled by up to 60 dB at the high frequencies and 15 dB at the low ones, by the angle it turns around the pillar's edge (`mp/siege_desert`'s 73 pillars, `mp/ffa3`'s 5); also behind the 69 pillars whose zone the editor's renumbering had made wrong, which the original never applied (`t2_rancor`'s 12, `yavin_temple`'s 31, 14 of `mp/siege_hoth`'s) |
| The 64 sounds mixed in a crowd | chosen by distance and volume | a sound behind a wall counts as the quieter sound it is (as FMOD does) |
| Under water | the muffling of section 33 | and the "underwater" reverb |

Costs: three reverbs take about 0.74 % of a core (measured on 15 November 2026 with 32 voices), the zones' calculations an estimated 0.01 ms per frame (measured since: about 1.5 % of a core for the mixing with 64 voices, the reverb 0.9 % of it, the zones 6 to 7 us per frame; section 35 and [progress/step-21-sound.md](progress/step-21-sound.md) section 14.4); the zone files 1.1 MB of text in the two archives. The loudness measured again after ASWG-R001 (section 33): on `mp/duel1`, whose one reverb is a courtyard's, the duels at the default settings at -22.8 LUFS on average with the reverb and -23.3 without (the bots' runs differ by up to 3 dB), a crowd with every slider at 1 at -1.7 dBTP at worst; still within -24 ±2 LUFS and under -1 dBTP. A map with long reverbs measured since (section 35): the TIE fighter's hall of `mp/ffa3`, within the range.

<details>
<summary>Technical details</summary>

| | the original's EAX path | this branch |
|---|---|---|
| The data | `eagle/<map>.eal`, read by Creative's `EaxMan.dll` 3.0 (closed, 32-bit) | `eagle/<map>.efxzones`, a text file the module reads (`src/shared/sound/zones/zones.cpp`): the environments in the values of EFX's "EAX reverb", the zones' BSP, the apertures, the obstacles, the diffraction boxes; converted by `tools/eal_converter` through EalMan (`libs/ealman`, a portable rewrite of `EaxMan.dll`, which the game never links), every file checked against EalMan to the bit |
| The listener's zone | every 100 ms | every frame; out of every zone, the last zone's reverbs |
| The neighbours | the two environments whose nearest aperture is nearest, every 100 ms | the same, every 100 ms and when the listener enters another environment |
| A sound's reverb | its environment's slot when one holds it, else left as it was (EAX 4's default: the listener's) | its zone's slot, else the listener's; none for the announcer, the interface and the voices heard everywhere |
| Occlusion, obstruction | EAX 4's source properties from `GetSourceDynamicAttributes`, the voices left out | the same values, computed by the module, turned into EFX low-pass filters on the direct sound and the send as OpenAL Soft's own EAX layer turns them; the exclusion not played |
| One reverb | Jedi Academy: switched at once; Jedi Outcast: morphed in 1 s by ten steps | both: ten steps of 100 ms, the original's interpolation (`EAX3ListenerInterpolate`) on EFX's values |
| Under water | the "underwater" environment in slot 0, every source sent to it with -3000 mB of occlusion | the same, `EFX_REVERB_PRESET_UNDERWATER` |
| A file the original refused | one reverb | `mp/siege_korriban` repaired (one room lacking its first aperture); `t3_byss` one reverb |
| A zone in the file's default environment (five of Jedi Outcast's files) | that environment | the same, the converter adding it to the file |
| A diffraction box naming another zone than the one holding it (69 boxes) | never applied | given the zone that holds its centre by the converter |
| `s_UseOpenAL` | the whole EAX path, off by default in the multiplayer and Jedi Outcast | removed (section 33); `s_reverb`, the reverb alone, on by default |

`soundinfo` prints the map's zones, the listener's environment and the slots; `s_show 1` adds them to the sound log every 50 frames, with each voice's send and direct filter. The work, the data counted and the original's code read: [progress/step-21-sound.md](progress/step-21-sound.md) section 13.

</details>

### 35. The sound measured, and what the measures changed

**Before.** The new sound of sections 33 and 34 was heard but not measured: its CPU, its memory, its delay, its loudness on a map with long reverbs. The client drew the screen and swapped it before it ran the sound's frame, so a sound the game asks while drawing (a shot, a hit) waited for the swap. The music was decoded in large blocks; the mute without the focus could be changed only in the console; the project's archive was `modernjk.pk3`.

**Now.**

- the sound's frame runs between the screen's drawing and its swap, in the multiplayer and both single-player engines;
- the music decoded in small blocks, a little at every frame;
- the module's own work per frame made smaller, the same results;
- "Mute when unfocused" (`s_muteWhenUnfocused`, on by default) in the sound menus of the three games, under "Reverb", in each game's languages;
- the archive named `z_ModernJK.pk3`, so that it is read after nearly every archive a player adds to `base` (the archives of a folder are read in their names' order, the last one's files winning); the install scripts delete the old `modernjk.pk3`.

**Why.** A sound should start when the game asks it, at every frame rate, with or without vsync (GUIDELINES section 1, "For every player"); the sound's frame should not make the slowest frames; a setting players may want to change should be in the menus.

**Gain.**

| fix | before | now |
|---|---|---|
| A sound asked while the screen is drawn | waits for the swap: with vsync up to one frame (2.7 ms measured at 359 Hz; 6.9 ms at 144 Hz, 10 ms at 100 Hz), 0.9 ms without vsync at 125 frames per second | sent before the swap: 0.05 ms with vsync, 0.08 ms without |
| The music's decoding | 8,192 frames at once every 186 ms, about 0.1 ms on the main thread: the slowest frames of a level (99th percentile 118 us against 33 us with the music stopped) | 1,024 frames at a time, about one MP3 frame per frame; the same 0.74 to 1.5 s queued |
| The module's work per frame | a voice's zone found twice, two tables as large as the sounds and the events cleared at every frame, every looping voice's state asked | each once; on one demo played by both builds, 7 to 8 % less (21.7 to 20.2 us per frame at 125 frames per second, 14.4 to 13.3 us at 333) |
| The mute without the focus | the console only | its item in the sound menus |
| The project's archive | `modernjk.pk3`, before any archive named after it (`mp_*`, `pak*`, `zz*`) | `z_ModernJK.pk3`, after nearly all of them |

Measured on the development machine (Windows 11), the old mixer of section 33 against this branch:

| measure | the old mixer | this branch |
|---|---|---|
| The main thread's time in the sound per frame, fifteen bots on `mp/ffa3` | 57 to 104 us (0.80 % of a core at 100 frames per second, 1.91 % at 333) | 16 to 22 us (0.22 % to 0.54 %); OpenAL Soft's mixing thread about 1.5 % of a core more, the reverb 0.9 % of it |
| The memory | 945.8 MB private | 956.9 MB (within one sample's spread) |
| A sound asked to its onset in the Windows mix | 110 to 116 ms, 30 to 45 ms between the earliest and the latest | about 50 ms at 100, 125, 333 frames per second and with vsync, within about 10 ms |
| The loudness of a long reverb (the TIE fighter's hall of `mp/ffa3`, 3.1 s), ASWG-R001's -24 ±2 LUFS and -1 dBTP | | a crowd -21.8 to -24.4 LUFS with the reverb, -23.7 to -23.9 without; the duels that fight -24.7 to -25.4 LUFS; every true peak at -5.0 dBTP or under |

Costs: none measured for the swap's order (the same work at another moment); the music's 32 buffers hold the same frames as the 4 did.

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| The sound's frame | `SCR_UpdateScreen()` (drawing, then `re->EndFrame`, the swap), then `SND_Frame` | `SCR_UpdateScreen(CL_UpdateSound)`: the function run after the drawing, before `re->EndFrame`; the module tables and the other callers keep `SCR_UpdateScreen()` |
| The music's stream | 4 buffers of 8,192 frames (`src/shared/sound/stream/stream.cpp`) | 32 buffers of 1,024 frames |
| A voice's zone | `ZoneOf`, then `ObstaclesOf` walking the BSP again for the same point | the zone found given to `ObstaclesOf` (an overload; the converter's check against EalMan goes through the former) |
| The loops' groups, the events' counts | `assign` over every registered sound and every event at every frame | only the entries the frame used cleared |
| A looping voice | its state asked of OpenAL Soft at every frame | not asked: a looping source stops only when the module stops it or the device is lost |
| OpenAL Soft's buffer on Windows | 32 ms | unchanged: a buffer sized by Windows from its period, as Microsoft documents it (22 ms, about 10 ms less delay), was measured without an underrun on the development machine and not kept, its margin smaller on machines and drivers not measured |
| The loudness's method | `session.sh`'s waits half their intended length (`wait` counts two per frame): about 29 s measured after 10 s of settling, the recording from the device's opening | 60 s after 20 s; `loudness.py --from` starts the measure at the second the session prints (read in the console's log) |

The measures and the tools: [progress/step-21-sound.md](progress/step-21-sound.md) section 14.

</details>

### 36. The sound device chosen in the menus

**Before.** The sound played on the system's default output only: to hear the game in a headset while the system's default stayed on the speakers, a player had to change the default for every application.

**Now.** "Sound device", the first row of the sound menus of the three games: "Default" (the system's default output, followed when it changes, as before) or one of the system's outputs, a click or an arrow moving to the next one; the console's `s_device` (the output's name, empty for the default), kept in the configuration. The chosen output unplugged, the sound goes to the default, and comes back to the chosen one when it is plugged in again; `soundinfo` lists the outputs, the one in use marked. On Windows and Linux alike (WASAPI, PipeWire, PulseAudio; ALSA, which reports no output plugged in, finds the chosen one again at the next start).

**Why.** A player may want the game in a headset while other applications stay on the speakers, and the menus already hold the other sound settings.

**Gain.**

| fix | before | now |
|---|---|---|
| The output the game plays on | the system's default, always | the default, or the output chosen in the menu, changed at once without a restart |
| The chosen output unplugged during a game | (no choice) | the sound on the default meanwhile, back on the chosen output when it is plugged in again |

Costs: one integer compared per frame (the setting's modification count); the outputs listed only when the menu's row is clicked, their names kept until the next click (a few hundred bytes); no change to the CPU of the mixing or to the latency.

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| The device opened | `alcOpenDevice(nullptr)`, the default | the chosen name, else the default |
| The events | the default changed | the default changed, an output added (`ALC_EVENT_TYPE_DEVICE_ADDED_SOFT`) |
| The move at a frame | reopen on the default when it changed or the device was lost | `DecideMove`: the chosen output when it is there, else the default; the outputs listed only when the move depends on them |
| The names | OpenAL Soft's ("OpenAL Soft on Haut-parleurs (Realtek(R) Audio)" on Windows) | the system's ("Haut-parleurs (Realtek(R) Audio)"), which OpenAL Soft opens as well |
| The interfaces | | `sound::Api::OutputDevices`, which both interfaces already reach; an owner-drawn row (`UI_SOUND_DEVICE`) cutting the name to the width its menu gives it (`special`) |
| The menus | effects, music, voices, reverb, mute without the focus | the sound device first, the rest one row down |

The work: [progress/step-21-sound.md](progress/step-21-sound.md) section 15.

</details>

## G. The three games alike

### 37. One seed for every random number stream

**Before.** A run could be replayed only in the multiplayer, and only its game: `g_debugSeed` fixed the game module's seed, while the cgame, the menus, the engine and the renderer's weather took the clock's or the system's random values, so a demo played twice picked other variants of its sounds (footsteps, saber hits) and other effects. The single-player games of Jedi Academy and Jedi Outcast had no fixed seed at all: two sessions never played the same game.

**Now.** `com_debugSeed`, a setting of the engine, replaces `g_debugSeed`. Set before the level loads, with `fixedtime`, it seeds every random number stream of the three games at each level's start: the game, the cgame, the menus, the engine (the multiplayer's NPC navigation and client effects, the sound's ambient sets and music) and the renderer's weather, each stream with its own sequence drawn from the one seed, the game's the seed itself as before. Not set, every stream takes the clock's or the system's values, as before.

**Why.** Two sessions of one build must be comparable line for line: the sound's checks of the single player could compare only the kinds of sounds two sessions played, and those of the multiplayer had to set the variants aside. And the same system of random numbers in the three games.

**Gain.**

| fix | before | now |
|---|---|---|
| A single-player session started again with the same seed and fixed frame time | other outcomes and other sounds at every launch | the same: 160 of 160 sounds started in Jedi Academy (`yavin1b`), 70 of 70 in Jedi Outcast (`artus_mine`), 194 of 194 on `t2_trip`, the wind's one-shots at the same moments |
| A multiplayer demo played twice with the same seed | the same sounds with other variants, from the cgame's clock seed | the same: 275 of 275 sounds started |
| The seed's reach | the multiplayer's game module | every stream of the three games, each its own sequence |
| The single player's game seed | the frame's start time; the level's global time given the clock's milliseconds instead (the two swapped, both clock values, so nothing visible) | the seed, or the clock's when none is set; the global time in its own place |
| The single player's connection port | the clock's milliseconds | the system's random bytes, as in the multiplayer (no effect on the loopback) |
| A single-player level loaded by `devmap` with `fixedtime` set before | every cheat refused (`god`, `give`, `npc spawn`, `s_show`), `fixedtime` and the seed back to 0: the session on the real clock | the cheats allowed, `fixedtime` and the seed kept, as without `fixedtime` |

Costs: none. Each stream is seeded once per level, as before; no memory, no bytes on the network, no delay.

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| The setting | `g_debugSeed`, the multiplayer game module's, read at `G_InitGame` | `com_debugSeed`, both engines', cheat-protected as `fixedtime`; the game's seed chosen by the engine (`SV_InitGame`, `sv_game.cpp`), the cgame, the UI and the renderers reading it themselves |
| The streams from one seed | | `Rand_InitFixed( seed, randStream_t )` in `src/shared/qcommon/q_rand.h`: SplitMix64 seeding of the stream's number above the seed's 32 bits; `RAND_GAME`, number 0, the same sequence as `Rand_Init( seed )`, so a scenario's game replays as before |
| The engine's stream | the system's random bytes, once at the start | the same, then from `com_debugSeed` at each level's start when it is set (`Sys_InitRandForLevel`: the multiplayer server's `SV_InitGame`, every client's `CL_InitCGame`), since the scripts set it in a cfg run after the engine's start |
| The single player's `ge->Init` | `com_frameTime` in the random seed's place, `Com_Milliseconds()` in the global time's | the seed, then `com_frameTime` as the global time, in the order of `InitGame`'s parameters |
| The single player's game and cgame | one module, one stream | the same (decided 25 November 2026: one stream per module, as in the multiplayer) |
| `Com_RandomBytes` | the multiplayer's engine only | `src/shared/sys/sys_main.cpp`, one definition for both engines |
| The single player's systeminfo | written in a frame where a server frame runs only; with `fixedtime 8` the first frame after `devmap` (8 ms, less than the server's 50) returned first, so the client, which shares the server's cvars, took back the spawn's `helpUsObi` 0 and reset the cheat-protected cvars | written before `SV_Frame` waits for its next frame, as the multiplayer's (`code/server/sv_main.cpp`) |
| Tests | | `modernjk.rand` (`test/qcommon/q_rand.cpp`): each stream's first values against the published algorithms computed in Python, the game's stream the same as `Rand_Init`'s, the streams different from each other, a stream seeded again repeating itself |
| `Rand_Init`, `Rand_InitFixed` | inlined where the compiler chose | never inlined: MSVC 19.52 at `/O2`, inlining the seeding into a loop over the seed, used the counter sign-extended for `(uint32_t)seed`, so that a negative seed gave every stream the same numbers (found by the test; no caller of the game in such a loop); the seed now crosses the call as 32 bits |
| The scripts | `set g_debugSeed` | `set com_debugSeed` (`tools/gamestats/gamestats_cfg.sh`, `tools/soundlevel/session.sh`, `tools/visibility/coverrun.sh`) |

A single-player session sets the seed and `fixedtime` on the command line (`+set`): a `set` of a cheat-protected cvar is refused before `devmap`.

The work: [progress/step-30-random-seed.md](progress/step-30-random-seed.md).

</details>

## H. The sound audited

### 38. The sound audited

**Before.** An audit of the sound (25 November 2026, by three agents reading the module, the engines' glue, the data paths, the reverb and the cgames), each finding checked again in the code and in the game's data, found defects of three kinds: what a player heard wrongly (walls muffling twice, a zone frozen with the reverb off, silent or wrong sounds on three single-player levels, the lips behind the voices in slow motion), what failed to recover (no sound for a game started without a device, a sound restart that failed losing every sound's handle), and work done for nothing (the music read twice at each level, the listener sent to OpenAL Soft at every frame).

**Now.** Each fixed, with a test that fails before the fix and passes after it where a test can show it.

**Why.** The sound the players hear must be the same for all, the original game's where it was right, and must come back when the device does.

**Gain.**

| fix | before | now |
|---|---|---|
| Loops of one sound behind a wall (two torches, sabers' hums), merged into one voice | the wall's attenuation counted twice, and the merged voice filtered by the wall of whichever copy held the source (a far player's hum behind a wall muffled the near one) | the wall counted once per copy, the merged voice filtered for its high frequencies and sent to the reverb as its loudest copy |
| `s_reverb 0` | the listener's zone no longer followed, while the walls' and pillars' filters used it: on `mp/siege_desert` none of the 73 pillars' boxes muffled anything for that player, who heard the enemies behind them louder than the others | the zone followed with the reverb off, the walls and pillars the same for every player |
| A set's name given twice in `sound/sound.txt` | the first definition used: Jedi Outcast's `artus_detention` fan and two vents silent, `cairn_reactor`'s 16 beams and Jedi Academy's `vjun2` beam with another beam's sounds and no stop sound | the original game's choice: the brush model's set over a local one, the later of two of one kind |
| A set without some keywords (a mod's) | silent, or a one-shot at every frame | the original game's defaults (10 to 25 s, a volume of 255, a radius of 250) |
| A general set fading in | its first one-shot at a fraction of its volume, then its delay of 10 to 50 s spent | its first one-shot once the fade has ended |
| The lips of a character speaking in Force Speed or a script's slow motion | following the frame's clock, which follows `timescale`: behind the voice | following the voice as it plays |
| A game started without a sound device | no sound until `snd_restart`, even once a headset was plugged in | the device tried again every second, quietly; the sounds the game registered meanwhile keep their handles and play |
| `snd_restart` failing (no device), then again with one | every handle the modules held pointing to nothing or to another sound until the next level | the sounds kept and given back; only the sounds that were loaded loaded again, the freed ones with their length |
| A dynamic music missing one of its transition pieces (a mod's) | no music for the whole level | played, warned, a missing transition going straight to the next state's piece |
| A level's dynamic music | read twice at its start (the preload and the first snapshot), and after each cinematic | read once per level |
| `s_allowDynamicMusic` changed | at the next music | at once |
| The multiplayer's music under a short tune (becoming the Jedi Master) | at full volume: `s_musicMult`, which the cgame sets, read by nothing | lowered to 0.3 for 5 s, as the cgame asks |
| A volume setting above 1 (the console) | the mix pushed into the limiter, which raises the quiet sounds against the loud ones for that player | at most 1 |
| `EV_MUTE_SOUND` and the sound trackers | an entity's number from the network used unchecked: a hostile server or demo could write outside the entities | a number outside the entities ignored |
| A disconnection in the multiplayer (`connect` in a game) | the level's loops and the music's duck playing on over the connection; the reverb computed in the menus (both games) | stopped; the zones left |
| A thrown saber returning, a fading corpse's hum | the hum 1.5 dB above a held saber's; the corpse's restarted at every frame for 2.2 s | at a held saber's level; the corpse's a loop |
| The single players' own saber hum in third person | on the body, muffled by a pillar or a zone between the body and the camera | at the camera while the view is the player's, as the multiplayer's |
| The listener's velocity during a death fall's camera (multiplayer), a cinematic or another entity's view (single players) | the player's: a Doppler shift on every sound while the camera stood still | none |
| The single players' jump grunt | a sound of the world, under `s_volume` and muffled by walls | a voice, under `s_volumeVoice`, never muffled, without the voice's slot so that it cuts no line (the original game played it on `CHAN_AUTO`) |
| A sound started twice in one frame in a slot | one voice at twice the gain | the second replaces the first, as a channel did |
| The zone files' matrix of obstacles | written in every file, the default obstacle at 0 mB counted as one: every sound of 65 maps looked up, at every frame, an obstacle that changed nothing | written only when one of its obstacles acts; the 83 files converted again, each checked against EalMan |
| Smaller defects | a `sound.txt` with lines ended by a carriage return alone read as one line; a WAV without its frame count said to have none; a level's name with a folder not found in `dms.dat`; the silence asked by `s_dynamic` kept on every later music; `dms.dat`'s problems shown to developers only; a hand-made zone file with a density of 0 giving values that are not numbers, or boxes out of order ignored; the reverb chosen from the map before's place until the game gave the new one; a sound at the listener with an entity's slot cutting that slot without taking it | each fixed |

Costs: none to measure. The listener and the streams' gains are now sent only when they change (OpenAL Soft computes every voice again at each change of its listener); a mono sound is moved into its buffer, not copied; the last level's dynamic music is kept in memory until the next level (its files, as the old mixer kept them).

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| The merged loops (`voices/voices.cpp`) | the player copy's `VoiceZone` on the merged source | `mergedZone`: the loudest copy's, its broadband gain 1 |
| The reverb's frame (`zones/reverb.cpp`) | returned before the listener's zone with the reverb off | the zone first; nothing after a load until `SetListener` (`listenerKnown_`); a logarithmic fade from or to 0 done linearly; boxes sorted by zone at parse (`zones.cpp`) |
| The ambient sets (`ambient/`) | the first set of a name; defaults 0; lines split on `\n` | duplicates kept as the original's `CSetGroup` map did; its defaults; `\r` and `\n`; a general set's one-shots after its fade in |
| The bank (`bank/`) | `Names()`, every name loaded again at a restart | `Save()`: name, loaded, length; `Restore` loads only those that were |
| The glue (`engine/engine.cpp`) | `SND_Restart` with a local state; no retry; `Silent::Register` gave none | `kept` and its handles, the silent sound registering into it; `SND_Frame` tries a failed start every second, its messages printed only when it opens; volumes at most 1; `s_musicMult` |
| The music (`stream/music.cpp`) | every track required; `Stop` freed the level's; `pendingStart_` | explore and action required; the last level's kept (`ForgetLoaded` at a level's registration); `pendingStart_` removed (unreachable) |
| The cgames | `EV_MUTE_SOUND` unchecked, the corpse's one-shot, the hums' volumes and places, the listener's velocity, the jump grunt, the effect sound's rule written three times | checked; a loop; `kSaberHumVolume`, `CG_SaberHumOrigin`; zero velocity; `Voice`; `BG_EffectSound` in `q_sound.h` |
| OpenAL Soft's build (`Dependencies.cmake`) | JACK and PortAudio off on Linux only | off everywhere |
| The converter (`tools/eal_converter`) | the matrix written when a `d` or an obstacle appeared in it; the check's ratios compared at any level | the matrix written when an obstacle of it acts (the default one only when its level is not 0); a ratio compared where its level is not 0; 65 of the 83 files without their matrix (`assets/jka/eagle`, `assets/jk2/eagle`) |
| Tests | | the merged loops behind a wall, the reverb off from the map's load, a map loaded with the listener not yet given, a density of 0, boxes out of order, the 83 zone files the games ship read and written back, a robustness test of the reverb, the duplicate sets and the defaults, the first one-shot after the fade, the lip sync with the clock behind the sound, a restart's sounds saved and restored, the dynamic music read once and played without a transition, the setting changed while it plays, the sound events' packing, the channels, the voices' levels and the effect sound's rule; the system fuzzer loading zones and reading `dms.dat` and `sound.txt` from its input, the decoders' reading after a failed seek |

Not changed, with the reason (each in the work's document): decisions documented as they are (a missing sound never looked for again, the best format looked for first), defects that need a run to show and were not reproduced (a reopen retried every frame, races of a few microseconds, the output modes' boost), a delayed effect's sound losing its shooter (no effect of the games' data has one on a shot).

The work: [progress/step-21-sound.md](progress/step-21-sound.md) section 16.

</details>

## I. The platform layer

### 39. The multiplayer's window and input on a new platform layer

**Before.** The client's window, keyboard and mouse went through SDL 2.0.12 (2020) and a layer inherited from ioquake3: the window created again at every restart of the video, a table of thirteen video modes, every key and mouse event dated when the frame read it and rounded to a millisecond, the mouse's motion rounded to whole counts, the mouse held by the game in its menus, and keys the engine's table did not know left without any way to bind them.

**Now.** A layer written from zero on SDL 3.4.20 (`src/shared/platform`), linked into the client: no `SDL2.dll` beside it. The multiplayer's client is on it; the single player's two games follow.

**Why.** The most responsive possible, the same for every player whatever the frame rate, and no setting for hardware that no longer exists.

**Gain.**

| fix | before | now |
|---|---|---|
| The share of a tick a movement key is held | from times rounded to the millisecond at which the frame read the key: a tap of 3.2 ms in a tick of 10 ms counted 0.3 or 0.4 | from the time the key moved at, in nanoseconds, the keyboard read raw on Windows: 0.32, whatever the frame rate |
| The mouse's motion | rounded to whole counts when read | in floats up to the view angles |
| The mouse in the menus, the console, a level loading | held by the game; in a window, alt-tab or the Windows key to get it back | the system's pointer with the game's image at the size it had: free to leave the window, moving at the desktop's speed also at a low frame rate. Taken only in game |
| The pointer on a second screen | never (the mouse was held) | free in a window and in borderless fullscreen, kept on the game's screen in exclusive fullscreen (a click elsewhere would minimize the game) |
| The window at a restart of the video (`vid_restart`, Alt+Enter) | destroyed and created again | the same window, changed where it stands |
| The display | `r_mode` (thirteen sizes), `r_fullscreen`, `r_noborder`, `r_customwidth`, `r_customheight`, `r_displayRefresh`, `r_centerWindow` | `r_displayState` (0 a window, 1 borderless fullscreen, the default, 2 exclusive fullscreen), `r_screen`, `r_windowWidth` and `r_windowHeight` (1280 by 720), `r_exclusiveMode` (`1920x1080@144`, one of the screen's own modes; empty for its present mode) |
| Linux under Wayland | through XWayland, SDL 2 preferring X11 | natively, SDL 3 trying Wayland first (then X11); the window placed by the compositor, as Wayland wants, fullscreen on the screen chosen |
| The OpenGL context | sixteen attempts lowering the colour, the depth and the stencil | one request (24, 24, 8 and the samples), one more without multisampling, then an error saying what failed |
| `modelist` | the thirteen fixed sizes | each screen with its number, its desktop's mode and its own modes, written as `r_exclusiveMode` takes them |
| The console key | `cl_consoleKeys`, `cl_consoleUseScanCode`, `cl_consoleShiftRequirement` | the key under Escape on every layout; with Shift it is the key its layout marks |
| A key the engine's table has no code for (`§`, `°`, `´`, F13...) | cannot be bound | bound by a name (`U+00A7`, `F13`), up to sixteen such keys at once |
| The right Alt on Linux, where most European layouts make it Alt Gr (27 November 2026) | a key of its own (`MODESWITCH` in the controls menu): Alt+Enter with it did nothing and `RALT` was never pressed | the right Alt (`RALT`), as on Windows; Alt Gr still types its characters |
| The system's arrow in game (27 November 2026) | seen once left over the view after changes of the display, until the next Alt+Enter | hidden: the mouse's focus taken back when Windows deactivates the window for an instant |
| A character typed in a menu | sent to the UI and the cgame as a key with a flag (`K_CHAR_FLAG`) | its own event (`CharEvent`), beside `KeyEvent` |
| Escape in a menu over the game, while a row waits for the key to bind or a field is edited | the menu closes (the original game's) | the bind is cancelled or the editing ends; the menu stays |
| The screen's brightness table | set by the game for the whole screen, put back at each loss of the focus | never touched: `r_gamma` acts on the textures as they are loaded (after a `vid_restart`) until the renderers' output stage |
| A `.dat` file outside the archives, on a server that checks its clients' archives (`sv_pure 1`) | read in place of the archives' own (an exception made for the journal's files): a changed `base/ext_data/dms.dat` was taken | ignored, as the other data outside the archives |
| The journal (`journal 1` and `2`, `journal.dat`, `journaldata.dat`) | recorded and replayed the system's events, never the network's packets | removed, in the three games: demos, `com_debugSeed` with `fixedtime` and the scripted scenarios replay a session |

Costs: about 2.8 MB more in the client's executable (SDL 3 linked statically, measured: 5.8 to 8.6 MB with clang), and one DLL of 1.5 MB less beside it, 1.35 MB more on disk in all. Measured against the build before this work on 26 November 2026, a quiet machine, clang ([progress/step-15-platform.md](progress/step-15-platform.md) section 14.17): the process's CPU on a demo played in real time 1 to 25 % of a core lower (39.3 against 51.8 % at 333 images a second), the time between images as regular (99th percentile 3.59 against 3.81 ms at 333), the input margin the same, the reading of the input 5 us a frame against up to 176 us with a mouse at 8,000 reports a second, a restart of the video 330 to 420 ms against 490 to 730, the start to the main menu 0.16 to 0.19 s shorter, the memory the same; borderless fullscreen shown directly, the program owning the screen, as before.

Not there yet in the multiplayer: no joystick nor gamepad; `r_ext_multisample` is read when the program starts. In borderless fullscreen the screen goes black for about 10 ms at each alt-tab, as with the build before: NVIDIA's OpenGL driver gives the window the screen as in exclusive fullscreen, and gives it back to the compositor at each alt-tab (SDL's issue 12791).

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| The library | SDL 2.0.12, a prebuilt DLL on Windows, the system's on Linux | SDL 3.4.20 in `libs/SDL3`, built with the project as a static library, its unused subsystems off; on Linux X11 and Wayland required at build and opened at run time |
| The layer | `src/shared/sdl/sdl_window.cpp`, `sdl_input.cpp` | `src/shared/platform`: `platform.h` (the clock, the start), `window/`, `input/`, and `engine/`, which each engine compiles; the C++ Core Guidelines throughout, every finding of clang-tidy an error |
| The engine's side | `WIN_Init`, `WIN_Present`, `WIN_SetGamma`, `WIN_Shutdown`, `IN_Frame`, `Sys_QueEvent` | `Platform_OpenWindow` (once), `Platform_Frame`, `Platform_Display`, `Platform_Present`; the events given straight to `CL_KeyEvent`, `CL_CharEvent`, `CL_MouseEvent`, `CL_PointerEvent` |
| The client's clock | `timeGetTime`, `CLOCK_MONOTONIC` | the layer's, SDL's (`SDL_GetTicksNS`), the one the events are dated on; the dedicated server keeps its own |
| A key's time | an `unsigned` of milliseconds, in the bind's command | an `int64_t` of nanoseconds, in the bind's command, in `kbutton_t`, up to `CL_KeyState` |
| The modules' interfaces | `KeyEvent(int)`, `MouseEvent(dx, dy)` | `KeyEvent(fakeAscii_t)`, `CharEvent(int)`, `MouseEvent(x, y)` the pointer's place in pixels; `UI_API_VERSION` 7, `CGAME_API_VERSION` 6 |
| The renderer's interface | a window created and destroyed through its imports | the display asked as it is; a new export `ext.LoadImagePixels` for the pointer's image |
| A key's name on X11 and Wayland | the layout's symbol, also one the layer does not name (Alt Gr's `ISO_Level3_Shift`, SDL's `SDLK_MODE`) | a key that types no character and whose symbol the layer does not name takes its place's code (`KeyCodeOf`), as SDL gives it on Windows and macOS |
| The mouse's focus in relative mode | lost when Windows deactivated the window between two frames, SDL drawing its arrow until the pointer itself moved | `Input::Poll` turns the relative mode off and on again on `SDL_EVENT_WINDOW_MOUSE_LEAVE` while the mouse turns the view and the window has the keyboard |
| The tests | none | `modernjk.platform` on SDL's dummy video driver; `modernjk_test_platform real` by hand for a window with a context |

The work: [progress/step-15-platform.md](progress/step-15-platform.md) section 14.

</details>

### 40. The single player's two games on the platform layer

**Before.** The single player's engine, which builds Jedi Academy and Jedi Outcast, still opened its window and read its keys and its mouse through SDL 2 and the old layer, with `SDL2.dll` beside each executable. On this branch the view did not turn in either game, with the mouse or with the keys, while the menus worked.

**Now.** Both games run on the layer of section 39, through the same engine part as the multiplayer: what that section lists holds for them too. SDL 2 and the old layer are gone from the repository.

**Why.** One system for the three games: a change of the window or of the input is made once.

**Gain.**

| fix | before | now |
|---|---|---|
| The view in game (this branch's own defect) | never turns: in a level, moving the mouse or holding the key bound to `+left` leaves the view where the level started it | turns as in the original game |
| The share of a frame a key is held | from times rounded to the millisecond at which the frame read the key | from the time the key moved at, in nanoseconds |
| The mouse's motion | rounded to whole counts when read | in floats up to the view angles |
| The mouse in the menus and the console | held by the game, the pointer drawn by the game and moved by the mouse's own counts (three times the desktop's speed in a window 1,920 wide) | the system's pointer with the game's image at the size it had (48 of the menus' 640 by 480), at the desktop's speed, free to leave the window |
| The mouse while a video plays | held | held, and no pointer over the video |
| The window, the display's settings, `modelist`, `minimize`, Alt+Enter, the console key, the keys without a code, the brightness table | as section 39's "before" | as section 39's "now" |
| Escape in a menu over the game, while a row waits for the key to bind or a field is edited | the menu closes (the original games') | the bind is cancelled or the editing ends; the menu stays |
| The right Shift, Ctrl and Alt in the engine's shortcuts (this branch's own defect, since they are keys of their own) | ignored: the right Alt with Enter does nothing, the right Ctrl with Page Up scrolls the console by one line | as the left ones: Alt+Enter, Shift+Escape, the console's and the fields' shortcuts take either side |
| Jedi Outcast, the picture stored in a saved game (OpenJK's since March 2025) | upside down: on the loading screen when the save is loaded, and beside the save in the load menu | upright, for a save made from now on |
| `SDL2.dll` beside the two executables | needed | gone |
| A setting with a range, after a number out of range was read (the three games; OpenJK's) | refused whatever its value and put back to its default: in the console, `r_primitives 1e999` then `r_primitives 1` gives `cvar 'r_primitives' must be numeric, setting to 0`, and so does every such setting after it | checked on its own value: `r_primitives 1` is taken |

Not there yet: no joystick nor gamepad.

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| The view that did not turn | `CL_MouseMove` (`src/code/client/cl_input.cpp`) computed the mouse's rate as `SQRTFAST(mx * mx + my * my)`, which is `x * Q_rsqrtf(x)`: with no motion, 0 times the inverse root of 0. The old approximation of the inverse root gave a large number and the product was 0; since the inverse root is exact (section 11) it is infinite and the product is not a number, which the test for "no motion" after it let through into the view angles for the rest of the level | the function returns before the rate when the mouse did not move, as the multiplayer's does |
| The engine's side | `WIN_Init`, `IN_Frame`, the system's event queue | `Platform_OpenWindow`, `Platform_Frame`, the events given straight to `CL_KeyEvent`, `CL_CharEvent`, `CL_MouseEvent`, `CL_PointerEvent` |
| Who has the mouse | decided in the old layer | each client's `CL_MouseTurnsView`, which the engine part asks: the multiplayer's in game while no menu, console nor cgame menu takes the pointer; the single player's the same, and while a video plays |
| The UI (in the engine) | `_UI_KeyEvent(int)` with `K_CHAR_FLAG`, `_UI_MouseEvent(dx, dy)`, the pointer drawn | `_UI_KeyEvent(fakeAscii_t)`, `_UI_CharEvent(int)`, `_UI_MouseEvent(x, y)` the pointer's place in pixels; `K_CHAR_FLAG` gone from the three games |
| The renderer's interface | a window created and destroyed through its imports | the display asked as it is; the pointer's image read through `R_LoadImage`, which it already exported |
| SDL 2 | `libs/SDL2` (a prebuilt DLL for Windows), the system's on Linux, `src/shared/sdl/` | removed; the build asks for no SDL 2 package |
| The key codes (`fakeAscii_t`) | defined twice, `src/codemp/ui/keycodes.h` and `src/code/client/keycodes.h` | once, `src/shared/qcommon/q_keycodes.h` |
| A number's check (`Q_isanumber`, `src/shared/qcommon/q_string.cpp`) | `errno` read after the conversion, which sets it only when it fails: an error left by an earlier call made every number "not numeric" | `errno` cleared before the conversion |

The work: [progress/step-15-platform.md](progress/step-15-platform.md) section 14.14.

</details>

### 41. The display's rows in the setup menus

**Before.** The video page of the six setup menus (the multiplayer's, Jedi Academy's and Jedi Outcast's, from the main menu and in game) showed a video mode among eight fixed sizes from 640 by 480 to 2048 by 1536, a colour depth (16 or 32 bits) and full screen on or off; the quality presets also set the full screen, a mode of 640 by 480 or 800 by 600 and the colour depth. Since sections 39 and 40 these rows wrote settings the engines no longer read: they did nothing.

**Now.** Four rows in their place, each fed by the screens the system reports:

- **Display**: Window, Borderless, Exclusive (`r_displayState`).
- **Screen**: each screen by its number and its name, "1: AW2724HF" (`r_screen`).
- **Resolution**: in a window, the screen's own sizes that fit in the part a window can take, without the taskbar (`r_windowWidth`, `r_windowHeight`); in exclusive fullscreen, "Desktop" (the screen's present mode) then each size of the screen's modes (`r_exclusiveMode`); greyed in borderless fullscreen, showing the desktop's size.
- **Refresh rate**: in exclusive fullscreen at a size of its own, the rates the screen has at that size, the highest first (`r_exclusiveMode`); greyed otherwise, showing the desktop's rate.

The vertical sync's row takes a third value, Adaptive (`r_swapInterval -1`). The quality presets leave the display alone. "Apply" restarts the video, as before, on the same window.

**Why.** Each display setting has its row in the menus (decided 25 November 2026), and a list written in a menu cannot know a player's screens: a screen of 2560 by 1440 at 165 Hz had no row for its size nor its rate.

**Gain.**

| fix | before | now |
|---|---|---|
| The sizes offered | eight sizes written in the menu, 4:3 and 5:4 for most, whatever the screen | the screen's own: on a screen 1920 by 1080, nineteen sizes for exclusive fullscreen, and for a window the sixteen that fit above a taskbar |
| The refresh rate | not in the menus (`r_displayRefresh` in the console) | among the screen's rates at the chosen size: 360, 300, 254.87, 240... down to 23.98 on a screen of 360 Hz (eighteen rates) |
| A second screen | not in the menus | chosen by its number and name |
| The vertical sync | off or on | off, on, or adaptive: an image late for the screen's refresh is shown at once, with a tear, instead of a whole refresh later (on a driver without it, the plain vertical sync) |
| The quality presets | changed the mode to 640 by 480 or 800 by 600, the full screen and the colour depth | the picture's quality only |

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| The rows | `ITEM_TYPE_MULTI` with fixed lists of `ui_r_mode`, `ui_r_colorbits`, `ui_r_fullscreen` | the state a list of `ui_r_displayState`; the screen, resolution and refresh rate rows owner-drawn (`UI_DISPLAY_SCREEN`, `UI_DISPLAY_RESOLUTION`, `UI_DISPLAY_REFRESH`), as the sound device's row is; greyed by `cvarTest` on `ui_r_displayState` and `ui_r_refreshChoice`, the menus given a `disableColor` |
| What each row shows and gives | | `src/shared/platform/menus/display.cpp`, without SDL, compiled by both engines and the multiplayer's UI module (`modernjk_platform_menus`), tested in `modernjk.platform` |
| The screens for the UI | | `Platform_Screens`, read when the window opens, at each start of the renderer and when a screen is plugged, unplugged or changes its desktop's mode or usable area; the multiplayer's UI through `uiImport_t::ext.Screens` (`UI_API_VERSION` 8) |
| `getvideosetup`, `updatevideosetup` | copied `r_mode`, `r_fullscreen`, `r_colorbits`, `r_depthbits` | copy `r_displayState`, `r_screen`, `r_windowWidth`, `r_windowHeight`, `r_exclusiveMode` |
| The texts | | `assets/jka/strings/<Language>/MODERNJK.str` and `assets/jk2/strip/MENUS4.sp`, in English, French, German and Spanish |

The work: [progress/step-15-platform.md](progress/step-15-platform.md) section 14.16.

</details>

### 42. The picture's output stage

**Before.** The game drew straight into its window. The brightness slider (`r_gamma`) changed the screen's own colour table: the whole desktop was brightened while the game ran, the table was given back at each alt-tab and taken again when the game came back (the picture changed a little each time), and the screenshots were taken without it. On this branch since section 39 the table was never touched, and the brightness was baked into the textures when they were loaded: a change needed a restart of the video, and what is not a texture (the colours of the vertices, the fog, part of the menus and the HUD) stayed as it was. The multisampling (`r_ext_multisample`) was the window's: in the console only, applied at the next restart. A change of the display (Alt+Enter, the resolution, the screen, from the menus' Apply or the console) restarted the renderer and the game's modules, about a third of a second, and brought the menus back to their first page.

**Now.** The three games draw their whole picture into an image of their own, the scene; at the end of each image one pass draws it into the window and applies the brightness there.

- **The brightness** changes the whole picture at once while the slider moves, the menus and the HUD included, the same in a window, in borderless and in exclusive fullscreen, with or without the focus; the desktop is never touched.
- **The screenshots**, the level shots and Jedi Outcast's saved pictures are read after the pass: they show what the screen shows.
- **The dark tones** keep their levels when the brightness is raised: the scene holds 16 bits a channel, and the pass adds a faint fixed noise as it rounds the picture to the screen's 8 bits, so a dark gradient shows no bands; a colour the menus or the HUD draw exactly stays as it is.
- **Anti-aliasing** (the multisampling) has its row on the advanced video page of the six setup menus: Off, 2x, 4x, 8x, as far as the graphics card allows, applied at the next image without a restart.
- **The window** itself holds the finished picture only: its colour, without depth, stencil nor samples, which the scene has.
- **A change of the display** (Alt+Enter, the resolution, the screen, the display state; from the menus, the console or a configuration file) is applied at the next image without restarting anything: the scene follows the window's size, the menus and the HUD their new scale. So does a change of size the system makes (a window moved to a screen of another scale, a Wayland compositor resizing it), which was drawn at the old size before. The menus' Apply restarts the renderer only for the texture settings that need it (and asks first, as before, since the menus then go back to their main page); otherwise it applies at once, without the question, and the player stays on the video page, whose display rows follow a change made meanwhile (Alt+Enter, the console) unless the page has a change of its own to apply.

**Why.** Recent games leave the screen's table alone (Microsoft's documentation of DirectX asks it, since the table may hold the monitor's calibration) and apply the player's brightness in a last pass of their own, so that it is the same everywhere, in the captures included, and changes at once (decided 25 November 2026; the decisions of 26 November 2026 in [progress/step-15-platform.md](progress/step-15-platform.md) section 16.2).

**Gain.**

| fix | before | now |
|---|---|---|
| The brightness slider | the desktop brightened with the game and put back at each alt-tab (this branch: a restart of the video, the textures only) | the whole picture at once, the desktop untouched |
| A screenshot with the brightness raised | as dark as without it | as bright as the screen |
| A dark gradient with the brightness raised (`r_gamma` 2), measured in four levels' dark places | 15 or 16 of the screen's 64 darkest levels, bands up to 16 levels apart (the screen's ramp, as an 8-bit scene) | 47 to 64 of them, the steps of one level left hidden by the dither |
| The multisampling | `r_ext_multisample` in the console, then a restart of the video | the Anti-aliasing row, applied at the next image |
| The single player's dissolve (the screen melting into the next) | started from what the driver had left in the window after the last swap | started from the last image drawn |
| Alt+Enter, a new resolution or screen applied | a restart of the renderer and the modules, 330 to 420 ms, the menus back to their first page | 5 to 18 ms (the system's switch of the window 3 to 13 ms), the player where they were |
| A window moved by the system to a screen of another scale | the picture drawn at the old size, cut or partial | the picture at the window's new size |
| The picture on Linux after a change of the display or of the anti-aliasing, then a level loaded (this branch's own defect, since the scene's first version) | black but for a piece of it in the bottom left corner, the size of one of the level's textures; Alt+Enter brought it back | the whole picture |
| The dynamic glow's images with the glow off (the original games') | three images of the window's size left in the graphics card's memory at each level loaded, about 34 MB at 1920 by 1080 (computed), freed at the program's end | freed at each restart of the renderer |

The cost, measured on 27 November 2026 against the build before this work (NVIDIA's RTX 5070 Ti, clang): the pass takes 15 µs of the graphics card per image at 1920 by 1080, 31 to 37 µs with 4 samples and their resolve; a demo played in borderless fullscreen at 100, 125 and 333 images a second and with the vertical sync at 165 Hz keeps the same times between images (their 99th percentile within 0.15 ms of the build before's at 100, 125 and 333, 6.4 ms against 7.6 at 165 Hz), the same delay to the screen and the same processor's load within its noise; played without a cap, 983 to 985 images a second against 979 to 986. No image of delay added. The scene's colour takes 16.6 MB of the graphics card's memory at 1920 by 1080, 66 MB with 4 samples (computed); not measured on an integrated graphics card, where its traffic, twice the window's, weighs more.

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| Where the picture is drawn | the window's back buffer, with its depth, stencil and samples | a framebuffer object of the renderer (`src/shared/rd-common/output/`, its README): one colour image and one `DEPTH24_STENCIL8` image; multisampled, renderbuffers and a single-sampled copy for the resolve |
| The brightness | the screen's ramp (SDL 2), then `R_LightScaleTexture` on the textures; the multiplayer's `r_gammaShaders` (0 by default): the back buffer copied each image and drawn through ARB programs and a 3D table of 64 levels a channel | one pass in GLSL 1.30 into the window, `pow(c, 1 / r_gamma)` in floating point, the formula of the ramp's table, `r_gamma` kept in [0.5, 3] |
| What reads the picture | the back buffer: the dynamic glow's copies, the distortion's capture, the post-render entities' copy, the flares' depth, the overdraw's stencil, the dissolve | the scene, made readable first (`Output_MakeReadable`: resolved when multisampled) |
| The captures (`RB_ReadPixels`) | the back buffer, then `R_GammaCorrect` with the screen's ramp | the window's back buffer after the pass |
| The window's context | 24 bits of colour, 8 of alpha (SDL 3's default), 24 of depth, 8 of stencil, the samples of `r_ext_multisample` | 24 bits of colour only (`platform::Context::OpenGl`) |
| OpenGL | any version | 3.0 or later, checked at the start, with the driver's text when below |
| `r_ext_multisample` | latched, read when the window opened | applied at the next image; 2, 4 or 8 at most what the driver allows, which `r_ext_multisample_avail` gives the menus' row (owner-drawn, `UI_MULTISAMPLE`) |
| Overbright (`r_overBrightBits`) | needed the screen's ramp and fullscreen, 0 by default | removed; `r_mapOverBrightBits` still scales the lightmaps when loaded |
| The display's settings (`r_displayState`, `r_screen`, `r_windowWidth`, `r_windowHeight`, `r_exclusiveMode`) | latched: applied by a restart of the video (`vid_restart`), which Alt+Enter and the menus' Apply ran | applied at the next frame by the platform layer's engine part, then `CL_DisplayChanged`: the renderer's new export `DisplayChanged` (the scene's and the dynamic glow's images made again at the new size, the textures kept), the menus' pointer image, the UI's and the cgame's new call (they read the configuration again and compute their scales again); also on the system's own change of size (`SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED`) |
| The menus' Apply (`UI_UpdateVideoSetup`) | always `vid_restart` | `vid_restart` only when `r_picmip`, `r_texturebits`, `r_detailtextures`, `r_ext_compress_textures`, `r_subdivisions` or `r_allowExtensions` has a new value |
| The textures' names | chosen by the renderers (`1024 + giTextureBindNum++`), while the scene's were given by the driver: Mesa gives the name after the highest in use (`_mesa_HashFindFreeKeyBlock`), so the scene made again during a session took names the renderers then gave the next level's textures, which replaced its images | every name given by the driver (`qglGenTextures`) |
| The dynamic glow's three images | made at each start of the renderer, deleted only when `r_DynamicGlow` was on | deleted at each shutdown of the renderer, their names cleared |
| The interfaces' versions | | the multiplayer's `REF_API_VERSION` 12, `CGAME_API_VERSION` 7, `UI_API_VERSION` 9; the single player's `REF_API_VERSION` 21 and `GAME_API_VERSION` 13 (the cgame's command `CG_DISPLAY_CHANGED` is in the game's library) |
| The scene's colour | the window's, 8 bits a channel | `GL_RGBA16`, 16 bits a channel unsigned normalized, which clamps the blends as the window does (chosen by the measure of the banding against `RGBA8`; `RGBA16F` would not clamp them) |
| The dither | none | in the pass, Jorge Jimenez's interleaved gradient noise (SIGGRAPH 2014), fixed, within 0.375 of a level: an exact level kept |
| The tests | | `modernjk.rd-common` (`test/rd-common`); by hand, `modernjk_test_rd_common real` draws the 256 levels of grey through the pass on the system's driver and reads them back: exact at `r_gamma` 1, within one level of the curve otherwise |

The work: [progress/step-15-platform.md](progress/step-15-platform.md) section 16.

</details>


## J. The three games written once

### 43. The keys, the input and the menus written once for the three games

**Before.** The clients' keys (their states, their binds, the console's line and its history, the chat's line, the keys' names) and their input (the buttons of the game's commands, the view turned by the keys, the mouse and the joystick, a command's movement) were written twice: once in the multiplayer's client and once in the single player's, which builds Jedi Academy and Jedi Outcast. The two copies had drifted apart, and a fix made in one was missing from the other. The menus' files were read by two readers: botlib's precompiler, lent by the engine to the multiplayer's UI and cgame, and the file's text split at its spaces in the single player. The menus themselves (an item's drawing, its keys and pointer, its scripts) were two copies of one code, each with its own fixes and defects.

**Now.** One code for the three games (`src/shared/client`, `src/shared/ui/ui_parse.cpp` for the menus' files and `src/shared/ui/ui_shared.cpp` for the menus), compiled by each client and each menus' module; each tree keeps only where a key goes beside the console (its own modules, its own menus, a video playing), the making of its commands, its menus' calls into its own engine (a model's Ghoul2 calls, the string package, the clipboard) and the values of its game (the buttons' bits, a key's movement while walking, the sizes its menus are drawn for). Where the two games' menus differed, the behaviour chosen is the one that works for the player, in the three games.

**Why.** A change made once, the same behaviour for every player of the three games (decided 26 and 27 November 2026; [progress/step-15-platform.md](progress/step-15-platform.md) section 17).

**Gain.**

| fix | before | now |
|---|---|---|
| The right Shift, Ctrl and Alt in the single player | named `SHIFT`, `CTRL` and `ALT`, as the left ones: the right Ctrl bound to crouch worked until the game was started again, then the left Ctrl crouched instead of firing and the right one did nothing (reproduced in Jedi Academy) | `RSHIFT`, `RCTRL` and `RALT`, as in the multiplayer: each bind comes back on its key |
| Home and End in a console line longer than the console, in the single player | Home took the cursor to the line's start without showing it: the line stayed scrolled, the cursor out of sight (read in the code) | the line's start shown, the cursor on it, as in the multiplayer |
| Ctrl-E in a long console line, in the three games | the line's last character hidden, the cursor one column past the line shown | the last characters shown, the cursor after them, as End does |
| Ctrl-E in a short console line, then a line typed past the console's width, in the three games | the line scrolled from a negative place, and the characters drawn at its start read from the memory before the line (read in the code) | the line scrolled from its start |
| A character typed in the middle of a long console line, in the three games | the text left of the cursor moved by one at each character, the cursor staying in its column | the cursor moves, the text stays, until the cursor reaches the console's edge |
| A control character in the clipboard pasted into the console, in the three games | acted as its key: a Ctrl-C emptied the line, a Ctrl-V pasted again without end | left out: only the printable characters are typed in |
| The mouse's acceleration in the single player | one formula, `cl_mouseAccel` added to the sensitivity times the mouse's speed | the multiplayer's two: `cl_mouseAccelStyle` 1 gives the power curve of `cl_mouseAccel` and `cl_mouseAccelOffset` (0 and 5 by default, no acceleration while `cl_mouseAccel` is 0) |
| The cgame's filter of the commands, in the multiplayer | each command typed or run by a key copied into the memory shared with the cgame, which could refuse it or put another in its place; the game's cgame accepted every one | removed: a copy and a call into the cgame less for each command |
| A click on a row of keys of the multiplayer's controls page, on its moves' list (double click) and on Setup's "Show driver info" | no sound: botlib's precompiler cut the script's `play sound/interface/button1` at each `/` and `.`, and the pieces after `sound` went to the UI as unknown scripts | the menus' click plays, as in the single player's same menus (tried by hand) |
| A menu file cut short, in the single player | its reader read empty keywords without end, the game stuck while loading the menus (read in the code) | the file's end stops the reading, with a warning, its last menu left out, as in the multiplayer |
| The anisotropic filter's slider of the multiplayer's setup | ended at 16, the menu file's number, whatever the graphics card allows | ends at the card's maximum, as in the single player |
| A long automatically wrapped text in the multiplayer (a siege objective's description, a long error message) | drawn below its box, over the items under it | cut by "..." at the box's last line, a click showing the next line and a right click the previous one, as in the single player (the cut checked on a screenshot) |
| The error box's lines, the same menu in the three games | 200 units wide in the multiplayer, 10 of them out of the box on the left; 110 in the single player | 180: the box less its margin on each side |
| A short rules' description in the multiplayer (a weapon, an item, a force power) | a scroll bar beside it, the text fitting or not | a scroll bar only when the text is longer than its box, as in the single player |
| The description shown at the bottom under the pointer, in both single players | in the item's style: a shadowed item's description lost its shadow | in the menu's style when it writes one (`descTextStyle`), else the item's |
| A greyed row's description (the setup's Resolution row, the load menu's greyed Load and Delete buttons) | shown in no game: the pointer's moves skipped a greyed item | shown, without the focus nor the row's glow (tried by hand) |
| A list's row text against its selection bar | moved by the list's `textaligny` in the multiplayer (Jedi Academy's saved games 7 pixels below their bar under that rule), not in the single player (the server browser's text at the top of its bar under that rule) | centred in its bar: every list of the three games' menus within a pixel of its middle |
| A list's chosen row in the multiplayer (a server, a map, a force configuration) | in the text's colour | in the menu's focus colour, as in the single player |
| A list that becomes shorter than its chosen row in the single player (a saved game deleted) | its first row chosen, the game not told: the preview showed another save | its last row chosen and the game told: the preview follows |
| The multiplayer's character and sabers in the menus (the profile) | lit by no added light | lit from the front by a white light at the camera, as in Jedi Academy |
| A full screen menu without a background picture, in the multiplayer | the renderer's default picture drawn under its background item | its background tinted by its `backcolor`, nothing without one, as in the single player |
| An automatically wrapped text in a font other than the default (the multiplayer's siege class and objective descriptions, in arialnb) | measured in ergoec: its lines broken too early | measured in its own font |
| A bind's key name in Jedi Academy's controls | shrunk by a width measured in ergoec while drawn in arialnb | measured in its own font |
| The multiplayer's datapad moves | the model loaded again at each move and its saber attached again | the next animation set on the model |
| The error box's frame and its button's glow in the single player (items without a colour of their own) | in the colour the item drawn before them left | the colour reset after each item, as in the multiplayer |
| Up or down on a list's first or last row, in both single players | the focus kept on the list: only Tab left it | the focus given to the item before or after it, as in the multiplayer (down on the last saved game) |
| A keypad's key bound with num lock on, in the single player | bound as its digit (5 for the keypad's 5): the engine was never told a key was awaited | bound as the keypad's key (`KP_5`; tried by hand) |
| The colour chosen by the arrows in the multiplayer's profile | not applied: the game got no item and the colour's script ran on none | applied, as by a click |
| The multiplayer's menus' models when the menus are read again | never freed | freed, as in the single player |
| The arrows and the page keys on a list, in the three games | moved from the row under the pointer, which its least move changed; at the visible rows' edge a key scrolled without choosing a row and went back to the menu: many presses before the list's end, and in the single player the focus left a long list in its middle | the chosen row moved wherever the pointer is, the list scrolling with it; the key leaves the list only at its first or last row (tried by hand) |
| A row of choices without a cvar, in the single player | turned one past its last choice | from the last choice back to the first |
| A click in the single player's setup | changed an owner-drawn row that had the keyboard's focus (the resolution) wherever it was | a row takes a mouse button only under the pointer, as in the multiplayer |
| The single player's text fields (a save's description) | no paste, the editing not ended by a click outside, the wheel one row at a time | Ctrl-V pastes, a click outside ends the editing, Ctrl and the wheel scroll 5 rows, as in the multiplayer (tried by hand) |
| The single player's warnings for a menu asked for that does not exist and for `show` or `hide` of a name no item has | always in the console | a message with `developer` 1 only; a hidden item loses the focus in the three games, where the multiplayer's kept it |
| The multiplayer's texts with `r_aspectCorrectFonts` 1 or 2 on a wide screen | each space drawn at its full width but measured narrowed, 0.75 unit more on a 16:9 screen: the bowcaster's rules description in French ran onto its scroll bar, the texts aligned on the right ended at different places, an edit field's cursor fell short after each space | the space narrowed as the other letters, in the drawing and in a cut at a width: a text ends where its measure says (screenshots before and after) |
| An edit field's cursor, in the three games | the character `\|` drawn at the pen's place, its glyph right of it: in ergoec, the cursor before "idri" showed between the "i" and the "d" | a thin bar on the boundary between two letters, blinking as before (tried by hand) |
| A click in a scroll bar's shaft, in the three games | a page turned, what the pointer was over read when it last moved: clicks at one place went on turning pages past the pointer to the end, the least move turned the next one back; a grid of pictures' shaft (the profile's portraits) did nothing | the thumb's middle moved under the pointer, and dragged while the button is held, in every list and scrolled text whose bar is drawn (tried by hand) |
| Quitting Jedi Outcast after an error, with `developer` 1 and `logfile` 1 or 2 | the "recursive error" lines without end and Windows' error box, the game never quitting; the session's `qconsole.log` left with its last 7 lines | the game quits, its log whole (tried by hand) |

The cost: none at run time measured or expected; the console's line drawn at each frame reads the line once and copies the characters shown, as before. The menus load as fast or faster (the multiplayer's main menus 79.2 ms then 76.7 ms, its in-game menus 11.6 ms then 8.2 ms, the single player's unchanged, medians of 5 sessions). The single player's menus of the saved games use a name their `menudef.h` does not define, `FEEDER_SAVEGAMES`, read as 0 as before: a warning in the console, one line at Jedi Academy's start and two at a level's, three at Jedi Outcast's start. The menus' code: not measured, nothing expected; an edit field's cursor measures the text before it at each frame while the field is edited, as the old cursor did, and the single player no longer measures again at each frame the texts that are not from the string package.

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| The keys' code | `src/codemp/client/cl_keys.cpp` and `keys.h`, `src/code/client/cl_keys.cpp` and `keys.h` | `src/shared/client/engine/cl_keys.cpp` and `keys.h`, compiled by each client against its own `<client/client.h>`; each tree's `client/cl_keys.cpp` holds six small functions: what a key does during a video, what Escape closes or opens, whether the client's own menu takes the keys, where a key and a character go beside the console |
| The input's code | `src/codemp/client/cl_input.cpp` and `src/code/client/cl_input.cpp`, each with its buttons, its view and its movement | `src/shared/client/engine/cl_input.cpp` and `input.h`: the buttons and their common commands, the view turned at every frame, a command's movement over its span, the mouse's movement gathered until the next command; each tree's `client/cl_input.cpp` makes its commands (per tick in the multiplayer, per frame in the single player), with four small functions (the view centred, the automap's keys and mouse, the fighters' pitch) and its game's values in its `client.h` |
| A button's share of a span | `CL_KeyState`, `IN_KeyDown`, `IN_KeyUp` in each tree; `kbutton_t` in each `client.h` | `src/shared/client/button.h`, with its tests; `kbutton_t` defined once |
| A text field's editing and the keys' names | in the engines' code | `src/shared/client` (`field.h`, `keynames.h`): a static library independent of the engines, after the C++ Core Guidelines, with its tests (`modernjk.client`) |
| `field_t` | defined in each tree's `qcommon.h` | one definition, `src/shared/client/field.h` |
| The menus' types | each tree's `ui/ui_shared.h`, `menuFont_t` in the multiplayer's `q_shared.h` | `src/shared/ui/ui_shared.h`, the union of the two games' types; each tree's `ui/ui_shared.h` gives its game's values (the sliders' size, an item's Ghoul2 instance, the single player's Ghoul2 functions); `menuFont_t` in `src/shared/qcommon/q_clientflags.h`; the multiplayer's menu scripts read through `const char**` |
| The single player's `Cmd_AddCommand` | without a command's description, the file system's code taking one through `files_engine.h` | a form taking the description, which it ignores, in its `qcommon.h` |
| The multiplayer's cgame interface | `IncomingConsoleCommand`, `TCGIncomingConsoleCommand`; `CGAME_API_VERSION` 7 | removed; `CGAME_API_VERSION` 8 |
| The menus' files' reader | the multiplayer's: botlib's precompiler through a handle (`PC_LoadSource`, `PC_ReadToken`), `ui/jamp/menudef.h` loaded as its global definitions, the keyword readers taking the handle; the single player's: `COM_ParseExt` on the file's text, three tables for the names of the styles, the types and the alignments, its integer, float, text and colour readers returning true when they failed | `src/shared/ui/ui_parse.cpp` (the interface library `modernjk_ui_menus`, with the menus' code), compiled by the multiplayer's UI and cgame and by the single player's engine: the single player's reader, the names of the `#define NAME value` lines of the game's `menudef.h` (`MENUDEF_FILE`) read where a number is, a word it does not define read as 0 with a warning; a `;` against a word in a script a command's end and a number read on the lines after its keyword, as botlib's precompiler did; every reader true when it read a value; a menu file's top level (`UI_ParseMenu`) and a list of menu files (`UI_ParseMenuList`) written once; each tree reads a file (`UI_ReadMenuFile`) |
| The multiplayer's UI and cgame interfaces | botlib's precompiler given (`PC_AddGlobalDefine`, `PC_LoadSource`, `PC_FreeSource`, `PC_ReadToken`, `PC_SourceFileAndLine`, `PC_LoadGlobalDefines`, `PC_RemoveAllGlobalDefines`); `UI_API_VERSION` 9, `CGAME_API_VERSION` 8 | removed, botlib keeping its precompiler for the bots; `UI_API_VERSION` 10, `CGAME_API_VERSION` 9 |
| The single player's cgame's HUD menus (`loadhud`) | read through the engine's calls on the single player's reader | the same calls on the shared reader; `cgi_UI_ParseExt` takes a `const char**` |
| The menus' code | `src/codemp/ui/ui_shared.cpp` and `src/code/ui/ui_shared.cpp`, two copies that had drifted apart | `src/shared/ui/ui_shared.cpp`, compiled by the multiplayer's UI and cgame and by the single player's engine (`modernjk_ui_menus`), each against its own headers: the union of the two games' keywords and script commands, one behaviour where they differed; each tree's `ui/ui_shared.cpp` keeps its own small functions (a menu file read, a text of the string package, the language's changes, a model's Ghoul2 calls and the models freed, a key held, the clipboard, a script's item, a missing menu, a feeder's row, a talking head) |
| An item's font | the menu's number in the multiplayer (`iMenuFont`), the registered font's handle in the single player | the number its menu writes (`menuFont_t font`), turned into a font by each module when drawn |
| The display context's text functions | a limit counted in characters in the multiplayer; functions of their own with handles and widths in the single player (`drawTextWidth`, `drawTextWithCursorWidth`, `textWidthHandle`, `textHeightHandle`, `ownerDrawItemHandle`) | one set, the limit a width in pixels (`drawText`, `textWidth`, `textHeight`, `ownerDrawItem`); `drawTextWithCursor` and the modules' `Text_PaintWithCursor`, `UI_DrawTextWithCursor` and `CG_Text_PaintWithCursor` removed, the cursor drawn by the menus' code (`fillRect`) |
| A game's own values | in each copy's code | each tree's `ui/ui_shared.h`: `SLIDER_BAR_Y`, `SLIDER_THUMB_Y`, `WRAPPED_LINE_GAP`, `TEXTSTYLE_BLINK_SHOWN`, `CHAR_MODEL_CVAR`, `MODEL_FIXED_VIEW`, `ITEMRECT_IN_MENU`, `g_bindCommands`, `g_bindCount` |
| A click in a scroll bar's shaft | a page by `Item_ListBox_HandleKey` or `Item_TextScroll_HandleKey`, from the state of the pointer's last move | `Item_HandleKey` reads what the pointer is over at the click (`Item_ListBox_MouseEnter`, `Item_TextScroll_MouseEnter`), `Item_StartCapture` starts the thumb's drag in the shaft too (`Item_ListBox_OverShaft`); the scrolled text's page by a click removed |
| Code nothing used | `Menus_ShowByName`, `Menus_HideItems`, `Item_Image_Paint`, the multiplayer's `Menu_HitTest`, `Rect_ToWindowCoords`, `Menu_GetFocusedItem`, `Menu_ScrollFeeder`, `Display_GetContext`, the single player's `Item_HandleSelectionNext`, `Item_HandleSelectionPrev` and `UI_Cursor_Show`; the cached assets' effects pictures (8 registered by the multiplayer's UI, 8 by its cgame) and three sounds no menu plays | removed |
| The multiplayer renderer's spaces | drawn at their full width by `RE_Font_DrawString`, measured narrowed by `RE_Font_StrLenPixelsNew` with `r_aspectCorrectFonts` | `RE_Font_AspectAdvance` for the spaces and the letters, the cut at a width with the narrowed advance too |
| The single player's console log at the exit | closed first in `Com_Shutdown`, opened again by the next line printed | closed last, kept closed after (`logfileClosed`) |

The work: [progress/step-15-platform.md](progress/step-15-platform.md) section 17.

</details>

### 44. The menus driven by the keyboard alone, the pointer to the pixel

**Before.** The menus read the pointer in whole units of their 640 by 480, two to four pixels on today's screens. Their keys needed the pointer: a list, a scrolled text, a row of choices, a yes or no row and a slider took a key only while the pointer was over them, and left and right turned no row's value but the setup's display rows. Up and down stepped through every item in the file's order, the category buttons and the rows mixed, Tab as down, and a text with an action was out of the keyboard's reach. The menus' text fields were edited by code of their own, without the console's keys (Ctrl+A, Ctrl+E, Shift+Insert), scrolled by a count of characters most fields left at 256, so a long text ran past its frame. The console's cursor was a character of its font, the menus' a thin bar.

**Now.** The menus are driven by the keyboard alone, as recent engines' are: an arrow gives the focus to the closest item in its direction, Enter on a category's button gives it to the first row it shows and Escape takes it back, the keys act on the item that has the focus wherever the pointer is, left and right turn every row with values. The pointer is read to the pixel. The text fields are edited as the console's line, their text scrolled in pixels inside their frame, and the console, the chat and the menus show one cursor.

**Why.** The menus usable without the mouse, for every player and for the gamepad to come (plan step 15, part 5), with the rule of Godot, Unity, Unreal Engine, Microsoft's XAML and Android rather than the file's order (decided 27 and 28 November 2026; [progress/step-15-platform.md](progress/step-15-platform.md) sections 17.8 and 17.22 to 17.26).

**Gain.**

| fix | before | now |
|---|---|---|
| The pointer in the menus, in the three games | read in whole units of the 640 by 480 (2 to 4 pixels): the item under it, a click, a slider's value and a drag to that unit | read to the pixel (floats from the platform layer to the menus); a dragged scroll bar's thumb drawn under the pointer |
| Two buttons overlapping by a unit (the multiplayer's play menu, 25 places of the menus) | unreachable in whole units; with the pointer to the pixel, the glow went to the lower button while the white text stayed on the upper, and the glow vanished once the upper was left; in any overlap the focus passed from one to the other at each move | the pointer is over one item that takes the focus, the first under it in the file's order: the glow and the white text always on the same button (tried by hand) |
| The multiplayer cgame's menus | their clicks and drags read the pointer's place before its last move | the place copied before the menus handle the move |
| A key on a list, a scrolled text, a row of choices, a yes or no row, a slider | taken only while the pointer was over the item (Enter on the display state's row, reached by the arrows, showed "Apply" without a change) | the keyboard acts on the item that has the focus wherever the pointer is; a mouse's button and the wheel on the item under it (tried by hand) |
| Left and right on a row with values | only the setup's display, sound device and multisampling rows | every row with values: the sliders, the rows of choices, the yes and no rows, and the modules' 25 older rows (game type, bots, handicap, force side and ranks, team colour, crosshair...), the keypad's 4 and 6 too (tried by hand) |
| A slider by the keyboard | not at all | the arrows by 1 % of its range (held, about 3 seconds end to end), Page Up and Page Down by 10 %, Home and End to its ends, as WAI-ARIA's slider (tried by hand) |
| A press on a slider's bar beside its thumb | the value under the pointer, no drag | the value under the pointer, then the thumb dragged while the button is held, as a scroll bar (tried by hand) |
| The arrows in a menu | up and down through every item in the file's order, wrapping; left and right nothing; Tab as down, no Shift+Tab; past the items' end the step read one item beyond the menu's array | the closest item in the arrow's direction (Android's `FocusFinder` rule: the band in front first, so that up and down stay in a column of rows), nothing past an edge; Tab and Shift+Tab in the file's order (tried by hand) |
| Enter on a category's button (Display, Sound...) and Escape | the category's rows shown, the focus left on the button; Escape closed the menu | the focus on the first row shown, in reading order; Escape takes it back to the button, a second Escape as before (tried by hand) |
| A text with an action (the multiplayer's bots' slots, the profile's colour...) | out of the keyboard's reach | reached by the arrows, pressed by Enter |
| A list marked notselectable (Jedi Academy's load menus, the datapad's moves...) | the keys scrolled it without choosing a row: no saved game could be loaded by the keyboard | the keys choose a row as the mouse does, the list scrolling at its edge (tried by hand) |
| The keypad's 8 and 2 in a field being edited | the focus moved twice (the field, then the menu) | once |
| A menu's text field | its own editing: no Ctrl+A, Ctrl+E nor Shift+Insert; scrolled by a count of characters, 256 when the menu wrote none, so a long name ran past its frame by its label's width, the cursor drawn past the text cut; the cursor at the text's start when the editing began; a letter in a field of numbers ended the editing | edited as the console's line (Ctrl+A, Ctrl+E, Ctrl+V and Shift+Insert, Ctrl+C emptying it, the keypad without num lock); its text scrolled in pixels inside its frame, the cursor in view; the cursor at the end by Enter, at the click's place by a click; a letter in a field of numbers left out (tried by hand) |
| The keypad's period with num lock in a field | its key and its "." both came: the menus' fields deleted a character at each "." typed on the keypad | where characters are typed, it comes as the period's key alone; without num lock it is Delete in every field, the console's too (tried by hand) |
| The console's and the chat's cursor | its font's characters (an underscore, a block), blinking at 256 ms where the menus' bar blinked at 128 ms | the menus' cursor: a bar between two characters, a twelfth of their height on whole pixels, an underscore under the next one in overstrike; one blink, 256 ms, everywhere (tried by hand) |
| A click on the console's line | nothing | the cursor between the two characters nearest the pointer (tried by hand) |

The cost: nothing at each frame but the menus' cursor measuring the text before it while a field is edited, as before; an arrow passes once over the menu's items (a hundred at most); a key in a field copies its line (256 bytes at most) and measures a few widths of text. The single player's menus of the saved games still name `FEEDER_SAVEGAMES`, read as 0 with its warning (section 43).

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| The pointer's place | `CL_PointerEvent` cutting the window's pixels to integers for `UIVM_MouseEvent`, `CGVM_MouseEvent`, `_UI_MouseEvent`; the display context's `cursorx`, `cursory` integers; `UI_API_VERSION` 10, `CGAME_API_VERSION` 9 | floats from the platform layer to the menus (`MouseEvent(float, float)`, `Display_*` with floats, the download menu's `cls.cursorX` and `cursorY`); `UI_API_VERSION` 11, `CGAME_API_VERSION` 10 |
| The hover | every item under the pointer entered, the focus given by `Item_SetFocus`, which answers false for the item that already has it | `Item_TakesFocus`; the item the pointer is over found before `Menu_HandleMouseMove`'s loop, the other items under it that take the focus left in its first pass, before any `mouseEnter` |
| The keys and the pointer | each key function testing `Rect_ContainsPoint` with the pointer | `Item_TakesKey` (`Key_IsPointer`); `UI_KeyPreviousValue` and `UI_KeyNextValue` in `src/shared/ui/ui_shared.h`, used by the shared rows and the modules' 25 rows |
| The slider | the mouse's buttons and Enter setting the value under the pointer; a drag from the thumb only | its keyboard's keys (`Item_Slider_HandleKey`); `Item_Slider_BarRect`, a drag from the bar too (`Item_StartCapture`) |
| The navigation | `Menu_SetNextCursorItem` and `Menu_SetPrevCursorItem` stepping through the file with a pretended pointer at each item's corner | `src/shared/ui/navigation/` (`modernjk_ui_navigation`, a static library without the engines, under its own clang-tidy checks, tested in `test/ui`: `Neighbour`, Android's `FocusFinder`, `FirstInReadingOrder`); `Menu_Navigate`, `Item_TakesKeyboardFocus`, `Menu_FocusByKey`, `Menu_FocusShownRows`, the menu's `keyOrigin` and `Menu_KeyOriginWaits` (also in `Menu_TakesEscape`); Tab and Shift+Tab rewritten without a pretended pointer |
| A list marked notselectable | its keys' six scrolling branches, `listBoxDef_t::notselectable` | removed; the keyword read and left |
| The menus' fields | `Item_TextField_HandleKey`, `Item_TextField_HandleChar` editing the cvar's text themselves; `maxPaintChars` | `g_editField`, a `field_t` edited by `PressKey` and `TypeCharacter` (`Item_TextField_StartEditing`, `Item_TextField_PlaceAt`, `Item_TextField_Limits`, `Item_TextField_Store`, `Item_TextField_KeepCursorInView`, `Item_TextField_TextX`, `Item_TextField_Width`); `editFieldDef_t::maxPaintChars` removed, its keyword read and left; `modernjk_client` built position independent and linked by the menus' code |
| The shared field (`src/shared/client/field.h`) | the console's limit only; no keypad | `FieldLimits` (`maxLength`, `digitsOnly`) given to `TypeCharacter`; the keypad's period, 4, 6, 7, 1 and 0 in `PressKey`; their tests in `test/client` |
| The keypad with num lock | its digits made the digits' keys where characters are typed (`KeypadTypesDigits`) | its period too, as `A_PERIOD` |
| The edit fields' cursor | the console's and the chat's `Field_VariableSizeDraw` drawing the characters 10 and 11; the menus' bar a unit of the 640 by 480, blinking at 128 ms | a bar of a twelfth of the characters' height on whole pixels (`SCR_FillRect`, `DC->fillRect`, `Q_roundf`), an underscore in overstrike, blinking at 256 ms in both; `Console_PointerMoved`, `Console_ClickField` |
| The menus' dump's trace | the edit fields' `maxPaintChars`, the lists' `notselectable` | without them |

The work: [progress/step-15-platform.md](progress/step-15-platform.md) sections 17.22 to 17.26.

</details>

## K. The main loop's wait

### 45. The main loop's wait and the packets' arrival

**Before.** Between two frames, and in the multiplayer between a frame and each command tick, the game slept until about a millisecond before the deadline and spun the last millisecond; the system's sleep, in whole periods of its timer, often woke later than that and the frame started up to 0.6 ms late. The frame rate was counted in whole milliseconds: `com_maxfps 144` gave 166 frames a second. The multiplayer read its network packets only during that wait, and dated each when it got to it: a packet that came during a frame waited for the next wait, and its time was the moment it was read. The dedicated server on Windows spun its last millisecond at every tick.

**Now.** The wait sleeps until its deadline less how late the system's sleeps woke in the last 5 to 10 seconds, measured as it runs, then spins over what is left; on Windows every sleep counts (its timer's own lateness), elsewhere the four latest of each 5 seconds are left out (the scheduler's, which a margin does not foresee). A wait where no rate is asked (`timedemo`) sleeps without a spin. The frame's length is exact, in nanoseconds. A thread reads the socket, as Valve's networking library and Unreal Engine's receive thread do, dates each packet in nanoseconds when it arrives and queues it; the frame handles the queue after its wait, and before each command it makes between two frames. The pings and the server's input margin use the packets' arrival.

**Why.** The most precise and responsive loop, the same for every player at every frame rate (NVIDIA Reflex limits the frame rate by an interval in microseconds, before the input is read, as this loop does).

**Gain.** Measured on a quiet machine and on the VPS against the build before, 28 and 29 November 2026 ([progress/step-15-platform.md](progress/step-15-platform.md) sections 18.5 and 18.6):

| fix | before | now |
|---|---|---|
| `com_maxfps` | in whole milliseconds: 144 gave 166 frames a second, 165 gave 166, 240 gave 250 | exact: 144 gives 144.0, 165 gives 165; a limit under the screen's refresh rate for G-SYNC and FreeSync works |
| The frame's start against its deadline (a demo, 100 to 333 frames a second) | 12 to 31 µs late on average, 0.35 to 0.75 ms at the 99th percentile | 0.1 to 0.2 µs on average, 0.2 to 0.3 µs at the 99th percentile |
| The same in a game, a command tick between the frames (100 to 333) | 2 to 63 µs on average, up to 0.69 ms at the 99th percentile; a start over 0.1 ms late in 97 spans of 2 s of 100 | 0.1 to 0.2 µs on average, 0.2 to 0.3 µs at the 99th percentile; a start over 0.1 ms late in 10 spans of 100 |
| A command's wait at the server before its tick (the input margin, 100 to 333 frames a second) | 7.4 to 8.3 ms on average | 3.0 to 3.9 ms on average with the Windows dedicated server on the same machine (its clock was in whole milliseconds and its ticks late), the lowest the same (2 to 3 ms), no command after its tick; with the VPS's server over the internet 4.1 ms, as before (4.2 ms) |
| The server's sends against its ticks (the VPS, one player over the internet) | 0.071 ms off on average, 0.46 % of them a millisecond or more | 0.029 ms, 0.10 % |
| A packet's time | when the main loop got to it, up to a frame later; in whole milliseconds on the server (`timeGetTime` on Windows) | when it arrived, in nanoseconds; the input margin rounded down to the millisecond, so the client is never told more than it had |
| The dedicated server alone (two bots, 100 Hz, Windows) | 7.4 to 8.9 % of a core | 1.5 to 6.6 % from one start to the next |
| The dedicated server in the fast mode of the game's measures (`timedemo`, Windows) | 85 to 88 % of a core each (it spun its last millisecond) | 3 to 4.5 % |
| `com_maxfps 0` | a thousand frames a second at most, the wait spun | the same |
| `timedemo` in the single player (14 December 2026, for the renderer's measures) | none: without a cap, a frame of 1 ms at least | as the multiplayer's: the frames back to back, their time `fixedtime`'s |
| `com_busyWait` | 1 spun the whole wait | removed (its default, a sleep, kept) |

Costs, all of them CPU, since the wait spins over what the system's sleep cannot hit. Windows' waitable timer of high resolution wakes on the system clock's tick, 0.5 ms apart at its fastest on the machine measured (Microsoft's documentation: its accuracy "is limited only by the maximum supported resolution of the system clock"), so a start on time costs half a tick of spin a wait on average; nothing found that sleeps finer. The client at 100 and 125 frames a second takes 2 to 5 points more of a core (33 and 39 % on a demo against 29 and 34 %), about the same at 144 and 333 on a demo, less in a game (34 and 49 % against 48 and 78 %). The Windows dedicated server with a client takes 7.4 to 10.8 % of a core against 1.0 to 1.9 %. The Linux dedicated server on a shared virtual processor, over 120 s: 1.7 % on an empty level, 2.3 % with two bots, 5.4 % with sixteen, against 0.85, 1.5 and 4.4 %. A thread, asleep in the system, and a queue that keeps its buffers (1,024 packets at most between two frames) in the multiplayer's programs; no byte on the network.

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| The frame's deadline | `minMsec = 1000 / com_maxfps` and a `bias` that caught up a late frame, `Com_TimeVal` | `Com_FramePeriod`, `Com_NextFrameDeadline` in `src/shared/qcommon/q_pacing.h` (tested in `test/qcommon`): the previous deadline plus the period, at most one period behind the last frame's start; the dedicated server's still its next tick on its whole milliseconds (`SV_FrameMsec`) |
| The wait | `NET_Sleep((wait - 1) * 1000)` or `Sys_Sleep(timeVal - 1)`, then `NET_Sleep(0)` or `Sys_Sleep(0)` in a loop; outside Windows the dedicated server's last millisecond in steps of 100 µs | `Sys_WaitUntil` (`src/shared/sys/sys_main.cpp`), the client's and the dedicated server's, over `SleepLateness` (`q_pacing.h`: two spans of 5 s, each its five latest sleeps, a sleep counted up to a millisecond; how many of a span's latest are left out given by `sys_main.cpp`, none on Windows, four elsewhere) and `Sys_SleepNanoseconds`; `Sys_SleepUntil`, without the spin, for `timedemo`: the platform layer's `SleepFor` (`SDL_DelayNS`) in the clients, a waitable timer of high resolution or `nanosleep` in the dedicated server; the spin's turn x86's `pause` or ARM's `yield` |
| The clocks | the client's the platform layer's; the dedicated server's `timeGetTime` (Windows) or `CLOCK_MONOTONIC` in milliseconds | `Sys_Nanoseconds`: the platform layer's in the clients, the performance counter (Windows) or `CLOCK_MONOTONIC` in nanoseconds in the dedicated server; `Sys_Milliseconds` counts it in whole milliseconds |
| The packets | `NET_Sleep`'s `select()` and `NET_Event` in the main loop | a `std::jthread` in `net_ip.cpp` (`select()` with a timeout of 0.1 s, in which its stop is seen; `recvfrom` until the socket is empty), `NET_Receive` after the wait and before each command made between two frames (the command acknowledges the newest snapshot, as when the main loop read the socket in its wait), `NET_PacketNanoseconds` and `NET_PacketMilliseconds` (a loopback packet's time when the event loop takes it); started after the socket opens and stopped before it closes |
| The command ticks | `CL_NextCommandMsec()` read the clock itself | `CL_NextCommandMsec(time)`, the millisecond it is read at given, so that the wait's end is that millisecond plus its answer |
| The arrival used | `Sys_Milliseconds()` when the packet was handled | `NET_PacketMilliseconds()` for the snapshot's ping, the server list's, the server's ping of a client, the server's budget of packets and the rate of packets without a connection; `client_t::inputArrival` in nanoseconds and the margin computed in nanoseconds (`SV_RunClientCommands`) |
| `com_busyWait` | a cvar, and a `Sys_Sleep(5)` in the main loop it alone used | removed |
| The single player's `timedemo` | none | `com_timedemo` in `src/code/qcommon/common.cpp`, the deadline its frame's start |

The work: [progress/step-15-platform.md](progress/step-15-platform.md) section 18; the single player's `timedemo`, [progress/step-25-renderer.md](progress/step-25-renderer.md) decision 10.

</details>

## L. The gamepad

### 46. The gamepad, in the three games

**Before.** No gamepad was read since the platform layer replaced SDL 2's code, which polled one joystick chosen by number, once the player had turned a setting on, without a layout (button 3 was whatever the device called so) and without noticing a device plugged later. The menus still showed the joystick's rows, three of which no code read.

**Now.** A gamepad works when it is plugged, with nothing to turn on, in the multiplayer and in both single-player games: every gamepad SDL 3 knows the layout of, the one used last when several are plugged. Its buttons are bound by their place (`bind PAD_SOUTH +moveup` is the bottom face button on an Xbox, a PlayStation and a Nintendo gamepad), and the menus show what the gamepad prints on it; the three games ship default binds. The left stick moves, at the speed of its push, and the right one looks, by a dead zone on the stick's length and a curve, with nothing that depends on time. The gamepad drives the menus (the cross or the stick, the bottom face button to accept, the right one to go back) and shakes with the game: the camera's shake, the damage taken, the player's shot, a clash of sabers on him. The controls menus have a "Gamepad" category of their own, beside "Mouse".

**Why.** A feature the game had and lost with SDL 2, written again as recent games do it (the scaled radial dead zone, the buttons by their place, the prompts by the device, hot plug), and following Microsoft's Xbox Accessibility Guidelines 107 and 110 ([progress/step-15-platform.md](progress/step-15-platform.md) section 19).

**Cost.** Measured on Windows on 29 November 2026: 2 ms at the start (SDL's gamepads, DirectInput left out; 54 ms with it, which is why it is a setting, off by default); without a gamepad, one look for a gamepad a second (0.04 µs) and nothing else; no byte on the wire but what the analog movement adds to a command while the stick moves (not measured).

| fix | before | now |
|---|---|---|
| a gamepad plugged | nothing read | read at once, found within a second when plugged while playing |
| the settings | `in_joystick` to turn on, `in_joystickNo`, `in_joystickUseAnalog`, `joy_threshold` | none needed; `in_gamepadDeadZone`, `in_gamepadYawSpeed`, `in_gamepadPitchSpeed`, `in_gamepadCurve`, `in_gamepadSwapSticks`, `in_gamepadInvertX`, `in_gamepadInvertY`, `in_gamepadRumble`, `in_gamepadDirectInput` to tune |
| a gamepad left plugged in (28 December 2026) | read only once `in_joystick` was turned on | `in_gamepad 0`, or "Use the gamepad: No" in the "Gamepad" category: SDL's gamepads stopped, nothing read, no vibration |
| a button in a bind | `JOY3`, whatever the device called button 3 | `PAD_SOUTH`, `PAD_L1`, `PAD_L2`...: the same button on every gamepad |
| the menus with a gamepad | not driven | driven, the pointer hidden meanwhile |
| vibrations | none (`use_ff` was read by nothing) | four sources, one setting from off to full |
| a row of the module's own drawing turned by the arrows (the servers' Source and Game, the crosshair...) | the value changed and the focus moved to another row | the value changes |
| Enter on the servers' list | nothing | the server chosen is joined |
| Enter on the button of the category already open | the focus stayed on the button | the focus goes to the category's first row |
| Jedi Outcast's text language row | two rows drawn one over the other | one row |

## M. The menus' files

### 47. The menus' files read without a fault

**Before.** The menus' reader trusted its files. A keyword of one type of item in an item of another type (a model's `asset_model` in a button, a list's `columns` in a text) took the item's data for its own: the game closed while it loaded its menus, or wrote over the menus' memory and closed later, or ran on with wrong values. A list of menu files whose last quote was left open was read past its end, and a model's name shorter than four characters before its start. The menus the games ship never do any of this; a menu a player adds in a pk3 (a mod's) could.

**Now.** Such a keyword is refused as one that does not parse: a warning names it, and the item and its menu are left out; the game goes on. The end of a text is never read past, in the menus' files and in every text the engine reads the same way. The menus the games ship load as before, the two items that give their length before their type included.

**Why.** The menus are read from the archives of the game's folder, which any pk3 a player adds can supply. The faults were found by a fuzzer written for the menus' reader, which now keeps them found ([progress/step-15-platform.md](progress/step-15-platform.md) section 20.8).

**Gain.** No fault while a damaged or hostile menu file loads. Cost: one comparison per keyword of an item's type, when the menus load.

| fix | before | now |
|---|---|---|
| a model's keyword in an item that is not a model (`asset_model`, `model_rotation`...) | the game closed while loading the menus | the keyword refused, the item and its menu left out, a warning |
| a list's, a field's, a multiple choice's or a scrolling text's keyword in an item of another type | its data written over a smaller structure, into the menus' memory: the game closed at a later text, or ran on with wrong values | the keyword refused, the item and its menu left out, a warning |
| an item's type changed to one with another structure (its `type` given after keywords of another) | the first structure kept for the new type | the new type's structure made |
| a quote left open at the end of a list of menu files, or of any text the engine reads | the text read past its end | the text ends there |
| a model's name shorter than four characters | read before its start | read as a name without the extension |
| the menus' memory full (4 MB for the menus, 128 KB for the multiplayer's HUD) | the next item or text written through a null pointer: the game closed | the menu that does not fit left out, with a message |

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| An item's typed data | `itemDef_t::typeData`, a union of five structures, made by `Item_ValidateTypeData` at the first keyword that needs it and taken by each keyword as its own | `itemDef_t::typeDataKind` (`itemDataKind_t`) says which structure it holds; `Item_ValidateTypeData` makes it again when the item's type has another; the keywords take theirs through `Item_ListBoxData`, `Item_EditData`, `Item_MultiData`, `Item_ModelData`, `Item_TextScrollData` (`src/shared/ui/ui_shared.cpp`), null for another type |
| Jedi Outcast's anisotropic filter's row | a multiple choice's structure taken as a slider's (`Item_ApplyHacks`) | a slider's structure |
| A quoted word the text's end cuts | `COM_ParseExt` stepped over the ending zero; `SkipRestOfLine` the same on a last line without its end (both trees' `qcommon/q_shared.cpp`); the menus' reader added a second zero | both stay on the zero; the second zero removed |
| `asset_model`'s extension | `&name[strlen(name) - 4]` | compared when the name has four characters at least |
| `UI_Alloc` returning null | written through by `MenuParse_itemDef` and `String_Alloc` | checked: the menu's reading ends; the text kept without its entry in the strings' table |
| The fuzzer | none for the menus | `ui_fuzz_menus` (`src/shared/ui/fuzz/fuzz_menus.cpp`, the fuzz preset) |

The work: [progress/step-15-platform.md](progress/step-15-platform.md) section 20.

</details>

## N. The collision

### 48. The collision written once, and drawn for debugging

**Before.** The collision (the traces of boxes and points through the map, the contents of a point, the visible sets and the areas) was the engine's C code, a copy in each tree, its state in globals, with Quake 3's capsules that no code of Jedi Academy uses. A brush of a map placed in another (`misc_bsp`) took the surface flags of the world's shader of the same number, and a malformed map was read past its arrays. `r_debugSurface 1` drew the facets of the last curved patch a trace hit.

**Now.** One library, `src/shared/collision`, meant for the three games, from which the multiplayer's client and dedicated server are built (the single player's engines since section [61](#61-the-single-players-collision-written-once-its-curved-surfaces-as-drawn)). Every result is the same to the bit as before: the same operations, in the same order and the same types. It is faster. The capsules, the dead code and the collision's settings are gone, each setting's default kept. `r_debugSurface 1` draws the collision around the view: every brush and curved patch within 512 units coloured by its contents, the doors and lifts where they are drawn, the traces of the last 10 ms, and the face at the centre of the screen outlined, with a line in the console that names it (its brush or patch, its contents, surface flags and material in words, its shader, its plane); `r_debugSurfaceContents` keeps some contents alone (16: the player clips).

**Why.** Precision and reactivity first, and one code for the three games: the faster structure of the world's traces and their computation in `double` come next, written once in this library ([progress/step-24-collision.md](progress/step-24-collision.md)). The view shows what the map's collision is where a player gets stuck or slides, as Unreal's "Player Collision" view and Doom 3's `g_showCollisionWorld` do.

**Gain.** Measured on Windows with clang on a quiet machine, 30 November 2026: the collision's calls of games with 16 bots replayed in 0.72 to 0.79 of the time of the code before; the server's tick with 16 bots 11.8 % shorter on `mp/ffa3` (155.3 µs against 176.2) and 13.4 % on `mp/ctf5` (136.1 against 157.2), each pair of servers playing the same game. At the step's end (8 December 2026), with every change of sections 48 to 67, against the code before the step: the server's tick with 16 bots 22.9 % shorter on `mp/ffa3` (101.9 µs against 132.2), 16.7 % on `mp/ctf5` (108.4 against 130.1) and 1.6 % on `mp/ffa2` (103.8 against 105.5), one server at a time on one logical core, a game of 3 minutes each, each build with its own game module (the games differ: the saber's path and the hits on the models changed them); on the Linux test server (GCC 15, one virtual core, the lower of two games each) 15.7 % shorter on `mp/ffa3` (172.0 µs against 204.1), 6.3 % on `mp/ctf5` (183.6 against 195.9) and 0.1 % longer on `mp/ffa2` (173.9 against 173.7), each game the same as on Windows. Cost: none while the view is off (its polygons do not exist, the traces go through exactly the calls of before); turned on, 2.2 MB built in 18 ms on `mp/ffa3`, 3.7 MB and 32 ms at most on the multiplayer's maps, freed when it is turned off.

| fix | before | now |
|---|---|---|
| the collision's code | a copy in each tree, C with its state in globals | one library for the three games, the multiplayer's built from it |
| the time of the collision | the code of before | 0.72 to 0.79 of it on the recorded games; the tick 12 to 13 % shorter with 16 bots |
| a brush of a map placed in another (`misc_bsp`) | the surface flags of the world's shader of the same number: footsteps and impacts of another texture | its own map's shader (no map of the three games has one) |
| a malformed map (a side's or a node's plane, a patch's vertices or shader out of the file, a patch's grid past 129 columns, a facet with more than 26 border planes) | read past its arrays | refused with a message naming the element and the index (none of the 102 maps of the three games meets any) |
| `r_debugSurface 1` | the facets of the last curved patch a trace hit | the collision around the view, the brush models, the target named in the console, the traces |
| the collision's settings | `cm_noCurves`, `cm_playerCurveClip`, `cm_noAreas`, `cm_extraVerbose`, `cm_debugSize`, `r_debugSurfaceUpdate`, `com_showtrace` | removed, their defaults kept (section 27) |

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| The files | `src/codemp/qcommon/cm_load.cpp`, `cm_patch.cpp`, `cm_polylib.cpp`, `cm_test.cpp`, `cm_trace.cpp`, `cm_local.h`, `cm_patch.h`, `cm_polylib.h` | the library `modernjk_collision` (`src/shared/collision`, under the C++ Core Guidelines, the strict warnings, clang-tidy at zero) and its engine part `src/shared/collision/engine/cm_engine.cpp`, the engine's `CM_*` functions; the old files kept as they were in `docs/modernization/tools/collision/replay/reference` for the step's comparisons |
| `trace_t`, `cplane_t`, `contentsFlags_t` | in each tree's headers | one definition for the trees: `src/shared/qcommon/q_trace.h`, `q_plane.h`, `q_surfaceflags.h` (the single player's bit `0x00200000` named `CONTENTS_NOSHOT` in both) |
| The capsules | `SVF_CAPSULE`, a `capsule` parameter in the game's `Trace` and `EntityContact`, the cgame's `CM_TempModel`, `CM_Trace`, `CM_TransformedTrace` and the renderer's `CM_BoxTrace` | removed (no code set `SVF_CAPSULE`, none of the 7.4 million calls recorded asked for one); `GAME_API_VERSION` 4, `CGAME_API_VERSION` 12, `REF_API_VERSION` 13 |
| Dead code | `CM_PositionTest` (unreachable: model 0 is always the world, traced through its tree), `CM_TraceToLeaf`, `CM_GenericBoxCollide`, `CM_CalcExtents`, `CM_StoreBrushes`, `CM_CullWorldBox`, `CM_CullBox`, declarations without a definition | removed |
| The proof | | `collision_replay` (`docs/modernization/tools/collision/replay`): 7,377,932 calls recorded on four maps and calls drawn at random on the 102 maps of the three games give the same bytes, built by clang, GCC 15 and MSVC (the random calls on the 23 multiplayer maps with GCC and MSVC); the 302 scenarios `golden: SAME` |
| The debug drawing | `CM_DrawDebugSurface(drawPoly)`, the last patch hit kept in globals during the traces | `CM_DrawDebugSurface(const debugDrawView_t*)` with the view, the scene's inline models and the renderer's functions (`R_DebugFace`, `R_DebugLine`), `CM_FreeDebugSurface` once `r_debugSurface` reads 0 after it was drawn; the cgame's `CM_Trace` and `CM_TransformedTrace` and the game's `Trace` swapped in their tables for recording ones while it is on (`CL_RecordCGameTraces`, `SV_RecordGameTraces`) |

The work: [progress/step-24-collision.md](progress/step-24-collision.md) section 7.

</details>

### 49. The world's collision through a hierarchy

**Before.** A trace through the map walked down its BSP tree to the leaves its box crossed and tested the brushes and curved patches each leaf listed, in that order, and its result depended on that order. Of two brushes hit at the same distance, the one listed first gave the plane the movement slides along, the surface flags (the footsteps' material, the impact effect, the marks) and the contents: on the seam of a floor made of two brushes of other materials, or a wall a clip brush covers, it was whichever the map's compiler had put first. A trace stopped at the first hit at distance 0, so a brush the box started in, listed later, was not seen: the trace did not say the box started in solid. A shot's test of a curved patch skipped a facet nearer than a brush already hit, and returned the brush's farther hit. A patch hit reported its plane's type and sign bits from an earlier hit; a trace wholly in solid could report the plane of a farther hit. A point exactly on a brush's face was inside it, unless a plane of the BSP passed there.

**Now.** The world's brushes and patches are in a hierarchy of boxes, eight per node, which a trace walks nearest first, testing the eight boxes at once with AVX2 (four at a time on a processor without it, with the same results); each brush and patch is tested on its own, from the whole move, and the trace keeps the nearest by a rule that does not depend on any order: of those hit at the same distance, the one whose face holds the box's centre there, then the lowest number. The box starts in solid if it starts in any brush. A patch is tested as if nothing were hit before it, and reports its own plane. The contents of a point go through the hierarchy too, a point on a brush's face inside it everywhere. Faster: the world's traces take 0.19 to 0.63 of the original code's time.

**Why.** Precision and equality: a trace's result now depends on the map's geometry only, not on the order a compiler wrote its leaves in; the structure is the one recent engines and physics libraries use (DarkPlaces since 2010, Apex Legends' tree of four children per node, Jolt's, Box3D's), written here so that the tests of the brushes and patches keep Quake 3's arithmetic to the bit ([progress/step-24-collision.md](progress/step-24-collision.md) section 2.2).

**Gain.** Measured on a quiet machine, 30 November and 1 December 2026: the collision's calls of games with 16 bots replayed in 0.28 to 0.59 of the original code's time with clang on Windows (0.33 to 0.70 on a processor without AVX2; 0.72 to 0.79 with section 48's library alone), 0.30 to 0.70 with GCC 15 on Linux (0.34 to 0.81), 0.31 to 0.62 with MSVC (0.33 to 0.68), each against the original code built by the same compiler; the server's tick with 16 bots 37.8 % shorter on `mp/ffa3` (106.6 µs against 171.4), 32.4 % on `mp/ctf5` (110.2 against 162.9), 17.7 % on `mp/ffa2` (105.4 against 128.0) with clang on Windows, and on a Linux server built by GCC 15 (one virtual core of an AMD EPYC) 30.7 % (158.4 µs against 228.5), 21.3 % (157.9 against 200.7) and 15.4 % (142.2 against 168.1). Cost: 256 bytes per node of the hierarchy and a copy of each brush's planes four by four, built in about 6 ms when a map is loaded.

| fix | before | now |
|---|---|---|
| two brushes hit at the same distance (a floor of two materials, a clip brush over a wall) | the one the map's compiler listed first gives the plane, the footsteps, the impact and the contents | the one whose face holds the box's centre there, then the lowest number: on a seam, the brush under the player (5,210 of the 1,102,246 world traces of a game of 16 bots on `mp/ffa3` change) |
| a box starting in a brush after a hit at distance 0 | not said to start in solid when the brush was listed later | always (3 to 35 traces of such games) |
| a point traced through a curved patch near a brush | a facet nearer than the brush's hit skipped: the shot stops on the brush behind (95 traces on `mp/ctf5`) | the patch's facet hit |
| a patch hit | the plane's type and sign bits of an earlier hit | its own |
| a trace wholly in solid | could report the plane, surface and contents of a farther hit | only a hit at distance 0 |
| a point on a brush's face where a BSP plane passes | outside | inside, as everywhere else |
| `r_debugSurface 1` | the collision around the view (section 48) | the same, and the boxes of the world's hierarchy around it, a colour per depth |
| a cartwheel next to a wall and a slanted brush (scenario `saber_staff_cartwheel`) | slides along the slanted face, which the walk listed first | along the wall under the box's centre: 3 units less over 48 repetitions ([tools/gamestats/GOLDEN.md](tools/gamestats/GOLDEN.md) section 3.5) |

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| The world's traces | the BSP walk (`TraceThroughTree`), the brushes and patches of each leaf crossed, a stamp per brush against a second test | a bounding volume hierarchy (`src/shared/collision/hierarchy.h`): built by the surface area heuristic over 32 bins, eight children per node split directly as Embree does, leaves of at most 8 primitives, the same on every compiler and system; nodes of 256 bytes, their boxes tested four at once with SSE2 or NEON, the eight in one with AVX2 where the processor has it (chosen when the map is read, a function compiled for AVX2 alone, no fused multiply-add), widened by the box and a margin of 1 unit plus 2^-19 of the largest coordinate, the nearest child taken first; each primitive's contents beside the leaves' list; a trace with a coordinate beyond 2^30 units or not finite tests every primitive |
| The brushes' test | plane by plane | the planes' distances four at once in SIMD, the same operations per lane as the scalar test, its logic plane by plane in order |
| A brush model's trace | its brushes in order, a stop at a hit at distance 0 | all of them, by the same rule |
| The world's point contents | the brushes of the BSP leaf holding the point | the brushes of the hierarchy's leaves whose box holds it, their sides tested four at once with the same operations per lane, inlined into the walk so that the AVX2 walk runs no SSE code |
| A contact at a fraction of exactly 1 (a rounding of huge coordinates) | refused by the test against the trace's fraction | refused explicitly |
| The proof | | `collision_replay`: every world trace gives the bytes of every primitive tested (`--oracle`) on the 7.4 million recorded calls and 10.2 million drawn at random on the 102 maps of the three games, every difference from the original code explained by the primitives' own results (a tie, a start in solid, a nearer hit, a patch's plane); the same with GCC 15 and MSVC on the recordings and on 200,000 calls per multiplayer map, the SSE2 and AVX2 walks the same bytes; two libFuzzer targets (`src/shared/collision/fuzz`), the traces against the oracle and the loader; the 302 scenarios, one line different (above) |

The work: [progress/step-24-collision.md](progress/step-24-collision.md) section 8.

</details>

### 50. The collision computed in double

**Before.** The collision computed in floats, as the 64-bit builds of every Quake 3 engine since the x87 left them: the distance from a box to a brush's plane is the difference of two numbers near the box's coordinates, which floats hold to about 10^-4 units at 1,000 units from the map's origin, so that a box sliding along a surface 0.125 units from it crossed it or not by that rounding, and a player's ground test on a slope far from the origin could stop at 0.4 of its way where the exact answer is 0.49775. The curved patches were generated in floats too, their planes placed up to 8 × 10^-4 units from where an exact computation puts them, and OpenJK widened the epsilons that merge their planes (0.0001 to 0.00015, 0.02 to 0.0235) because the floats split planes the x87 builds had found equal and some maps passed the limit of planes per patch. The renderer and the collision did not take the same side of a node's plane for a view lying on it, so that the two could put the view in two clusters.

**Now.** Everything of the collision is computed in double from the map's floats (the distances, the fractions, the choice of the nearest contact, the end position, the turned doors, the contents of a point, the leaves of the visible sets, the patches' generation), and the trace is rounded to floats once, when it is written; the game's positions and the network stay floats. The patches merge their planes with id's epsilons again. Two contacts at the same place to the float the trace is written in are told apart by section 49's rule (the face under the box's centre, then the brush, then the lowest number), so that a patch laid on a wall no longer wins or loses by its generation's rounding. The renderer finds the view's leaf with the collision's test.

**Why.** Precision and equality, as Quake3e did to find the x87 builds' ramps and ledges again (computing the distances in double, `USE_FIXED_PRECISION`): measured against an oracle computing the same tests in `__float128`, the floats' result was not the exact one written in floats in 6 to 8 % of the world's traces of games with 16 bots (mostly in their last bits), up to 20 units away along a move, the doubles' in a few traces in a million, all on a patch's facet at the epsilon's boundary ([progress/step-24-collision.md](progress/step-24-collision.md) sections 2.3 and 9).

**Gain.** The precision above, for a cost measured on a quiet machine on 1 December 2026: the collision's calls of games with 16 bots replayed in 1.09 to 1.13 times section 49's time with clang on Windows, 1.13 to 1.15 with GCC 15 on Linux, 0.99 to 1.04 with MSVC, so still 0.31 to 0.65 of the original code's time with clang, 0.35 to 0.82 with GCC, 0.31 to 0.63 with MSVC. The server's tick with 16 bots against section 49's server: +1.7 % on `mp/ffa3`, +1.2 % on `mp/ctf5`, -6.0 % on `mp/ffa2` with clang on Windows, +5.3 %, +0.8 % and -7.9 % on a Linux server built by GCC 15; the two servers' results differ, so their games diverge and these numbers mix the collision's cost (about 2 µs of a tick of 110 to 160) with other games. Memory: the brushes' planes copied in double four by four (144 bytes per group instead of 80, 2.7 to 4.9 MB on `mp/ctf3`), the patches' planes in double.

| fix | before | now |
|---|---|---|
| a box sliding along a surface 0.125 units from it | crossed it or stopped on it by the floats' rounding (264 traces of bots running down a slope of `mp/ffa3`; up to 20.6 units off along a move on `mp/ctf5`) | the exact answer, as the oracle in `__float128` gives it (603 of 604 such traces on `mp/ffa3`); the bots' end places 10^-5 units apart, the next trace correcting the floats' misses |
| a player's ground test on a slope far from the origin | 0.4 of its way where the exact answer is 0.49775 | 0.49775416 |
| a curved patch's planes | up to 8 × 10^-4 units from their exact place, 541,969 planes on the 102 maps of the three games with OpenJK's wider epsilons | placed as in `__float128`, 460,103 planes with id's; a player thrown onto the curved slopes near the spawn of `mp/ffa3` slides elsewhere (3 scenarios, [tools/gamestats/GOLDEN.md](tools/gamestats/GOLDEN.md) section 3.6) |
| a patch laid on a wall | equal to the wall's face in floats, the rule gave the wall | the same in double, though its generation moves it by 10^-12 units: same float, same place, the rule |
| a view exactly on a node's plane | in front for the server, behind for the renderer: two clusters (as (-1024 -1953 1072) on `mp/ffa3`) | in front for both |
| a door turned by 90 degrees | its matrix in floats | in double, exact at multiples of 90 degrees (`Q_sinpi`, `Q_cospi`) |

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| The numbers | floats, with the engine's conversions to double where its constants were doubles | `Real`, `double` in the games: the exact tests written once as templates (`src/shared/collision/exact.h`, `patch_impl.h`, `winding.h`), each float of the map or of the game converted exactly where it is used, the result rounded to floats once (`WriteTrace`); a fraction just below 1 written as the float below 1, never 1 |
| The brushes' planes four at once | four float lanes | copies in double four by four (`PlaneGroup`, 1 to 3 % faster than converting the map's floats in the registers with clang and GCC), two double lanes at a time (SSE2, NEON), each lane the scalar test's operations (tested bit for bit); the four lanes of AVX2 for them measured and not kept (no faster with GCC, slower with MSVC) |
| The hierarchy | floats | floats still (it only chooses the primitives tested, with a margin of 1 unit); the trace's points rounded to floats for its ray, the nearest contact's bound rounded up |
| A trace's preparation | | each axis computed in scalars and the work built where it is returned (`MakeTraceWork`), the ray filled in place (`MakeRay`), the swept box's sides and the absolute values by `std::min` and `std::max` with the conditions' bits: GCC filled arrays on the stack and copied them by wider loads the processor cannot forward from the stores; GCC 1.26 to 1.38 of section 49's time before, 1.13 to 1.15 after, profiled with `perf` |
| The ties | the same float fraction | the same float fraction: two contacts whose double fractions give the same float |
| The patches | generated in floats, OpenJK's epsilons 0.00015 and 0.0235 | generated in double and kept in double, id's 0.0001 and 0.02; their boxes rounded outward to floats |
| The leaf of a point | `d < 0` behind, in floats; the renderer `d > 0` in front | both `d < 0` behind, in double |
| `q_libm.h` | `Q_sinpif`, `Q_cospif` | `Q_sinpi`, `Q_cospi` in double: exact reduction to an eighth of a turn, then `Q_sin` or `Q_cos` |
| The proof | | `collision_replay` with section 49's library copied beside it (`part2/`) and an oracle of precision in `__float128` (`precision.cpp`): section 49's code against the recordings as before, every difference of the library from it classed and judged by the oracle, the two results' distance from it along the move; the 7.4 million recorded calls and 10.2 million drawn at random on the 102 maps; `--patches`, the patches' counts in the three precisions; the scenarios' `move`, bots on the slopes and walls; the tests of the lanes, the roundings and `Q_sinpi`; the trace's fuzzer |

The work: [progress/step-24-collision.md](progress/step-24-collision.md) section 9.

</details>

### 51. The map's loader checked, and the sub-BSPs' hierarchy

**Before.** The collision read a map's file trusting most of its numbers: a leaf's list of brushes, a node's children, a model's brushes and surfaces, a leaf's cluster and area, the visibility's rows were followed without a check, so that a map from a pk3 a server or a player adds (and a client downloads from a server) could make the server or the client read or write outside its arrays, or loop for ever on a tree whose node is its own child. A map of 2^31 areas made the server allocate a table of 2^62 counters. The temporary box an entity is traced as took the handle 511, the 512th model's, though a map of 512 models was accepted, and the maps `misc_bsp` places in another could pass the 512 models the cgame keeps, which it then wrote past its table. A map placed by `misc_bsp` was traced brush by brush, and the view of the collision did not draw it.

**Now.** Every index the collision reads is checked before anything follows it, the BSP tree is checked to be a tree (each node the child of one node, at most 1,024 deep), the areas within the 256 a snapshot carries, and a malformed map is refused with a message naming the element, its number, the value and the array (`leaf brush 0 names brush 2, out of the map's 2`). The temporary box's handle is past the models'; a map placed by `misc_bsp` that brings the models past 512 is refused with its message. A placed map is traced through its own hierarchy, as the world, and drawn by `r_debugSurface 1` with its hierarchy's boxes, turned as it is placed, the target named with its map (`sub-BSP 1 model 0, brush 60`).

**Why.** A map is data from outside the game, which any pk3 brings (decision 15 of the step). The loader's fuzzer, seeded with the tests' map of 1,790 bytes, found in seconds a map that made the hierarchy's build write outside its table of bins (a scale grown infinite between two brushes' centres closer than a float's step), there since section 49; fixed.

**Gain.** Robustness, for no cost measured: none of the 102 maps of the three games refused, every trace of the recorded games and of the calls drawn at random on the 102 maps the same bytes as section 50's, the maps loaded in the same time (6.6 ms against 6.7 on `mp/ffa3`, 7.2 against 7.4 on `mp/ctf5`, clang on a quiet machine, 1 December 2026), the collision's calls of the recorded games in the same time (+0.7 to +1.1 % in the replay, whose own resolution of the placed maps' handles costs 1 to 2 %), the server's tick with 16 bots 1.5 to 2.4 % shorter than section 50's on `mp/ffa3`, `mp/ctf5` and `mp/ffa2`, within the servers' spread, the 302 scenarios `golden: SAME`.

| fix | before | now |
|---|---|---|
| a map's index out of its arrays (a leaf's brushes or surfaces, a node's child, a model's brushes or surfaces, a leaf's cluster or area, the visibility's rows) | followed: memory read or written outside the arrays | refused with a message naming the element, its number, the value and the array |
| a BSP tree whose node is its own child, or a node two nodes share | the loader and the traces walked it for ever, or twice at each level | refused |
| a map of more than 256 areas | a table of areas × areas counters allocated; the snapshot's area bits written past their 32 bytes | refused |
| two brushes' centres closer than a float's step in a crafted map | the hierarchy's build wrote outside its table of bins (since section 49) | the last bin taken: no write outside |
| the temporary box's handle | 511, the 512th model's in a map of 512 models | 512, past every model's |
| maps placed by `misc_bsp` past 512 models in all | the cgame wrote past its table of drawn models | the placed map refused: `CM_LoadSubBSP: maps/t3_stamp.bsp: its 227 models and the 343 loaded before it are more than the 512 a game may have` |
| a brush of fewer than six sides | its bounds read from the next brush's sides | refused (none in the 102 maps) |
| a map placed by `misc_bsp` | traced brush by brush, not drawn by `r_debugSurface 1` | traced through its own hierarchy, drawn with its boxes, its brushes named (no map of the three games has one) |

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| The loader | `load.cpp` checked the indices it followed itself (a side's plane, a node's plane, a patch's vertices and shader), warned of a leaf's or a model's surfaces out of the map | every index the collision reads checked where its array is known, each lump read after those its indices name (the surfaces before the models); a node's children in range, each node the child of one node at most, node 0 of none, 1,024 nodes deep at most (90 on the 102 maps); a leaf's cluster from -1 below the visibility's count, its area from -1 to 255; the visibility's rows within its lump; a patch's size checked before its product; 2^26 brushes and patches at most (a hierarchy's child numbers); the warnings refusals |
| The models | `usesTree`: the world's model 0 through the hierarchy, every other model through its list | `ModelKind`: the world (its tree's brushes and patches), a placed world (a sub-BSP's model 0, its list), a brush model; the first two through their clip map's hierarchy (`BuildHierarchy` takes the model) |
| The engine part | `BOX_MODEL_HANDLE` 511, resolved before the sub-BSPs' handles | 512 (`MAX_SUBMODELS`), resolved after them; `CM_LoadSubBSP` refuses a sub-BSP past 512 models in all; the debug drawing's `debugDrawModel_t::subBsp`, given by the renderer from its model's name (`*k-i`), each sub-BSP's polygons built once it is loaded |
| The proof | | the tests (`test/collision/load.cpp`): 28 malformed maps refused with their messages, read as a world and as a sub-BSP, the test map read as a sub-BSP traced through its hierarchy with the world's results; `collision_replay` on a copy of `mp/ffa3` placing `mp/duel3` (`compose_misc_bsp.py`): the placed map's hierarchy the bytes of every primitive tested, every difference from the code before the library explained, the same results with clang, GCC 15 and MSVC; the 23 multiplayer maps loaded by the dedicated server (`load_maps.sh`); the loader's fuzzer 2 minutes from the test map, the traces' fuzzer 2 minutes on four maps, no defect |

The work: [progress/step-24-collision.md](progress/step-24-collision.md) section 10.

</details>

### 52. The collision's defects fixed, the curved patches as drawn, one clipping rule for the client and the server

**Before.** A brush within 0.125 units of a moving box was left out by a test of the two boxes without the collision's epsilon, so that a player landing on a floor stopped 0.000015 units above it instead of 0.125, as everywhere else. A box at rest across a curved patch was not found in it, and a trace gave the contents of what it started in only when it hit it. A trace against a player whose box it missed reported entity 0, which the server took for client 0: a shot through a thin wall could hit client 0 behind it. An entity touching more than 16 clusters was sent by 16 of them and a last one, so that a breakable wall could be culled from a place that sees it. A door or a lift turned by other angles than multiples of 90 degrees was traced by sweeping the box unturned in its own frame, so that a player entered its slanted faces. The curved patches collided with Quake 3's facets, within 16 units of the curve: shots crossed what is drawn, some patches had no collision at all, and neighbouring patches left cracks between them. The client predicted its movement against the entities with rules of its own (their order, the merge of their traces, the boxes, the contents). Of several entities a trace met, the server named the one its lists of entities happened to give last or first, and every entity traced as a box had the contents of a body.

**Now.** A brush is left out of a trace only when one of its axial sides leaves the swept box in front of it, as its planes' test would find. A box at rest is tested against the patches. A trace gives the contents of every brush, patch and entity its box starts in, apart from what it hits. A trace against an entity names it only when its box is hit or holds the start. An entity keeps all its clusters. A turned door or lift is traced through a copy of it turned to the world's axes, its bevels computed again exactly, a few copies kept per model. A curved patch collides with the triangles the renderer draws at its default (`r_subdivisions 4`), stitched to its neighbours as the renderer stitches them, with a hierarchy over its facets. The client clips its prediction against the entities by the server's rules where it has the data, and the contents of what its traces start in come through the cgame's import table. Of several entities, the one the box starts deepest in is named, else the nearest hit, and of those hit at the same distance the one whose face holds the box's centre; the lowest number only when the geometry cannot part them. A box entity's box has the entity's contents. `s.solid` carries a box whose bottom is at the origin. The server's search of the entities in a box tests four boxes at once from copies kept in its sectors.

**Why.** Precision, equality and the client predicting what the server computes: decisions 9 to 14 of the step, and the defects found since by its inventory ([progress/step-24-collision.md](progress/step-24-collision.md) sections 2.5 and 2.7). The old ties followed the order the server happened to link the players in, so that the same saber blow was a block or a wound by that order ([tools/gamestats/GOLDEN.md](tools/gamestats/GOLDEN.md) section 3.9); the new rule ranks the entities as section 49 ranks a map's brushes.

**Gain.** Precision and equality first, for a cost measured on a quiet machine with clang on Windows, 2 and 3 December 2026, against section 51's build: the collision's calls of the recorded games of 16 bots in the same time on `mp/ffa3`, `mp/ffa2` and `mp/siege_desert` (-0.3 to +0.2 %), 2.7 to 3.5 % longer on `mp/ctf5`, whose curved pipes now collide with the renderer's finer triangles; the server's search of the entities in a box half as long (7.7 µs a tick to 3.8 on `mp/ffa3` with 16 bots). The server's tick with 16 bots +8.7 % on `mp/ffa3`, +1.3 % on `mp/ctf5`, -1.3 % on `mp/ffa2`, its games different since the fixes change them: on `mp/ffa3` the extra time is the game's own frame, more saber fights and their Ghoul2 tests (+4.3 µs of +7.5, profiled), not the collision. The costs those profiles found in this section's code then taken off, every result the same: the tick 1.3 to 1.6 % shorter on the three maps, the same games (91.9 µs to 90.5 on `mp/ffa3`). Memory: the patches' facets 523,535 on the 102 maps of the three games against 83,997, 123.7 MB as kept (1.89 MB on `mp/ffa3`, 2.38 MB at most on a multiplayer map, `mp/ctf1`), a map's load 17.5 ms on `mp/ffa3` and 16.7 on `mp/ctf5` against 6.6 and 7.3; `svEntity_t` 16 bytes smaller; a turned model's copies built when a trace asks for them, 4 kept per model. Network: none (`s.solid` the same 24 bits).

| fix | before | now |
|---|---|---|
| a brush within 0.125 units of a moving box | left out by the boxes' test without the epsilon: a player placed above `mp/ffa3`'s floor landed at `z = 192.000015`, 0.000015 above the floor's top, its next moves different from everywhere else | tested unless an axial side refuses it, as its planes do: it lands at `192.125`, 0.125 above (336 lines of the scenarios, [tools/gamestats/GOLDEN.md](tools/gamestats/GOLDEN.md) section 3.7) |
| a box at rest across a curved patch | not found in it: two flechette shards lay on `mp/ffa3`'s curved slopes until they expired | found in it: they explode, as in the single player and Quake 3 |
| the contents of what a trace starts in | given only with a contact: the bots' navigation, which tries a trace again without the bots' clip when it starts in it, never did | the contents of every brush, patch and entity holding the start: 101 tries in 12 s for a reborn spawned in `mp/ffa3`'s bots' clip |
| a shot traced at client 0 behind a thin wall | the trace against client 0's box, missed, reported entity 0, and the Ghoul2 test ran on client 0: a disruptor's shot stopped on client 0's body 35 units behind the wall (at 11 of 15 spawn points of `mp/ffa3`) | stopped by the wall |
| an entity touching more than 16 clusters (17 brush models on 8 multiplayer maps) | 16 clusters and a last one: `mp/siege_hoth`'s breakable wall `*29` culled from a place that sees it, sent from the spawn point where none of its clusters is seen | every cluster |
| a point outside the map (cluster -1) in `SV_inPVS` | the byte before the visibility's row read | not visible |
| a door or a lift turned by other angles than multiples of 90 degrees (none on the multiplayer's maps, 23 `func_rotating` on the single player's) | the box swept unturned in the model's frame: a player entered a slanted face by 6.2 units; of the boxes traced through turned models on the 102 maps of the three games, 548 started in solid where the geometry does not, ends up to 350 units off | traced through a copy turned to the world's axes with every bevel the geometry asks for: 0.00142 units at most from the exact geometry |
| a placed model's hit plane | its distance, type and sign bits in the model's frame | in the world's frame |
| a curved patch | Quake 3's facets, within 16 units of the curve: 8.26 % of the segments shot at the drawn patches came out of them again before the collision stopped them; 20 patches of `mp/ctf4` without collision (a ceiling light's fixture: a shot hits the wall 435 units behind it); a crack between `mp/ffa3`'s tower walls 267 and 266 (a shot crosses 244 units behind them); facets up to 1.42 units above `mp/ffa3`'s curved slope and 8.6 in front of `mp/duel1`'s curved wall | the renderer's triangles, stitched: 4 segments of 13.6 million out again, each through a facet's edge; every patch collides; the players land and move on the drawn surface (87 lines of the scenarios, [tools/gamestats/GOLDEN.md](tools/gamestats/GOLDEN.md) section 3.8) |
| a point starting exactly on a patch facet's plane | taken for behind it: moving into the facet it passed by it, moving out of it it hit it, up to 1 unit away | on the side it moves to |
| the client's clipping of its prediction against the entities | its own rules: the entities in another order, an earlier start in solid dropped, the local player's standing box, the brush models' angles at another time, the contents of a point without the boxes, the predicted vehicle's height read from the wrong bits; 950 of 1.25 million predicted traces of a game of 16 bots on `mp/ffa3` differed from the server's, 7,903 of 26.06 million in the scenarios | the server's rules where the client has the data; left: the boxes `s.solid` cannot carry (vehicles, which the client computes from their type) and a box's own contents, which the client counts as a body's (94 of the movement's 14.38 million contents of a point measured) |
| a box whose bottom is at the origin in `s.solid` | sent with a depth of 1 (a player's box in some saber moves) | a depth of 0, in the same 24 bits |
| the entity a trace against several names | the last start in solid, else the first nearest hit, in the order the server linked them: a saber's trace starting in a player's box and in its saber's named either | the one the box starts deepest in, else the nearest hit, of equal hits the one whose face holds the box's centre, the lowest number last; on the client and the server (80 lines of the scenarios, mostly the sabers': [tools/gamestats/GOLDEN.md](tools/gamestats/GOLDEN.md) section 3.9) |
| an entity traced as a box | `CONTENTS_BODY`, whatever the entity's contents: a flag's trigger box answered as a body, a solid sentry gun passed by the masks without bodies | the entity's contents |
| a map's leaf naming a cluster past the leaves' count | `cluster + 1` overflowed, and a map without visibility asked for a row of 2^31 bytes | refused (found by the loader's fuzzer) |

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| A brush's test in a trace | `BoxMissesBrush`, the boxes' test | `SweepMissesBrush`: an axial side leaving the swept box in front of the brush, computed as `PlaneCollision` computes it (no brush it refuses gives a contact, over 17.8 million calls checked); the position test keeps the boxes' test |
| The contents of the start | none without a contact | `Nearest` ORs every brush and patch the box starts in, a brush model's position test every one that holds it; given apart (`traceDetails_t::startContents`, `src/shared/qcommon/q_trace.h`; the world's trace of a caller that merges several, `CM_BoxTrace` with `contentsFlags_t* startContents`, those alone, without the face test); `SV_Trace` ORs the world's and every entity's holding the start, the entities after "all in solid" traced for their contents alone |
| A box at rest and the patches | not tested | `PositionTestInPatchCollide` (Quake 3 1.32's test, without its array of 4,096 classes) |
| The entity of a missed box | `entityNum` 0 | none until the box is hit or holds the start (`SV_ClipMoveToEntities`) |
| The clusters of an entity | 16 and `lastCluster` | 16, or a `collision::ClusterSet` of bytes over the range of its clusters, the leaves' list grown until it holds every leaf of the box |
| `SV_inPVS`, `SV_inPVSIgnorePortals` | `mask[-1]` read for a cluster of -1 | false for a cluster below 0 |
| A turned model | the box swept in the model's frame, the end turned back | `TurnedModel` (`turn.cpp`): each brush's own sides turned, the compiler's bevels (`noshader`) left out, the polygons cut again (q3map's `CreateBrushWindings`), the axial planes from the box rounded outward to floats, every edge bevel the separating axes ask for, the patches' facets turned and their bevels made again by the engine's rules; the shape built once per model, 4 copies kept by the caller (`TurnedModels`), the least recently used built again; 2.8 to 8.1 µs a copy at new angles on average, 68.5 µs at most for a turning model of the single player (`t2_rancor`'s `*43`, 56 brushes) |
| A patch's facets | `SubdivideGridColumns` within 16 units (`SUBDIVIDE_DISTANCE`), Quake 3's epsilons, a quadratic search of planes, arrays of `MAX_PATCH_PLANES` | `grid.cpp`: the renderer's `R_SubdividePatchToGrid` and `R_StitchAllPatches` in its arithmetic, to the bit (checked against its code copied in the replay's `reference/tr_patch.cpp`), 65 points a side at most; the facets in double, each quad's two triangles, tolerances at the floats' scale, the planes found by their values in hash tables, a hierarchy of the facets' boxes for a patch of more than 8; a facet 12 bytes, a border 4 (`FacetPlane`), a plane 32 |
| The costs a profile found | | the world's trace without the face test, a placed model's plane keeping its type and sign bits, an insertion sort for the short lists of entities and facets: the tick 1.3 to 1.6 % shorter, the same games |
| The entities' sectors | `worldSector_t` lists through the `svEntity_t`s, each box read in its `sharedEntity_t`, 1,824 bytes apart | `collision::EntitySectors` (`sectors.h`): Quake 3's tree of 16 sectors, each node's boxes four to a block of 112 bytes, tested four at once (SSE2, NEON), the same lists in the same order; `svEntity_t` 16 bytes smaller |
| The entity named | the last start, else the first nearest | `traceDetails_t`: the depth the box starts in a brush, the face test of the nearest contact; the server sorts its list by number; the same rule in `CG_ClipMoveToEntities` |
| `s.solid` | encoded and decoded in each module, the depth clamped to 1 | `EncodeSolidBox`, `DecodeSolidBox` and `SOLID_BMODEL` in `src/shared/qcommon/q_solid.h`, a depth from 0 to 255 |
| The cgame's clipping | `CG_ClipMoveToEntities` with its own merge, `CG_PointContents` testing the brush models | `CG_EntityClipModel` (a brush model at its trajectories at `cg.physicsTime`, a box from `s.solid`, a vehicle's from its type), the server's merge, `CG_TraceWorldAndEntities` (the world blocking at once), the boxes in `CG_PointContents`; the import table's world trace with the start's contents, its entities' traces with `traceDetails_t`, `CGAME_API_VERSION` 13 |
| The temporary box | `CM_TempBoxModel` with `CONTENTS_BODY` | with the entity's contents (`SV_ClipHandleForEntity`) |
| The proof | | `collision_replay` with section 51's library copied beside it (`part5/`): every difference from it told by its fix (`ExplainFixes`, 0 unexplained on the 7.4 million recorded calls and 10.4 million drawn at random on the 102 maps), the boxes through turned models judged against the exact geometry (`judge.h`), `--patch-shots` (segments shot at every solid patch's drawn triangles), `--patch-grids` (the grids against the renderer's code); `mp/ffa3_turned` (`compose_turned.py`); the tests of each fix and of the sectors against Quake 3's lists; the two fuzzers; the client's traces done again on the server with the client's rules; the scenarios' changed lines each told by its fix built with a switch, turned off in turn |

The work: [progress/step-24-collision.md](progress/step-24-collision.md) section 12.

</details>

### 53. Ghoul2's hits exact, on the drawn mesh turned to the legs

**Before.** When a saber's damage trace, a shot or a missile met the box of an entity with a Ghoul2 model, the game tested the model's triangles in two ways: a point exactly in floats, a trace with a radius (the saber's ±2, the shots marked thick) by an approximate test that took a triangle when its corners were not all beyond one side of a square tube around the trace, so that it took triangles near the blade or the shot without their touching, put the hit on the triangle's infinite plane, and kept at most 16 hits in the order of the model's surfaces before sorting them: the nearest could be missing. The hit's point and normal came from the model, but its fraction and plane from the entity's box, which the trace meets before the body: a body behind a wall whose box stood before it was hit, and the saber's damage counted its move outside the body. The normal pointed into the model. The server tested the models' LOD 3 and the client their LOD 2, coarser meshes than the one drawn at a fight's distance, a player turned to its view, not to its legs as the game draws it and as the server places the sabers. Every test skinned the whole model again, though the saber's traces test the same target many times in one instant. The client's test had rules of its own and lost the point and the normal of a hit.

**Now.** The test is a sphere of the trace's radius moved along it against the triangles of the mesh drawn at a fight's distance (LOD 0), exact, in double: the first contact over all the triangles, its point on the mesh, its normal towards where the trace came from, its fraction along the trace; the trace takes the fraction and plane of that contact, and keeps a wall or another entity that is nearer. A player or an NPC is turned as the game posed its model, its legs' yaw. The model's surfaces are skinned once per pose and kept, and each surface's triangles are found through a tree of boxes built once on the model's rest pose and refitted to the pose when a test first reaches the surface, so that a test touches about 1 % of the triangles. The client tests with the server's rules, on the model as it draws it. The saber's damage traces keep their box of 2 to find what the blade sweeps (the walls, the other sabers) and test a body with a thickness of 3, the blade's drawn width (`saberRadius` stays the drawing's); their damage is 1.25 times Raven's (0.1 × 0.33 × 1.25).

**Why.** Precision and equality: a hit where the blade or the shot touches what is drawn, the body part it touches, the same rules on both sides. The exact test alone made the saber 41 % weaker in the scenarios (the square tube had made the blade thicker, the box's fraction counted damage outside the body); the thickness and the damage's scale were measured in games of bots so that the game's pace stays ([progress/step-24-collision.md](progress/step-24-collision.md) decisions 7, 57, 82 to 105 and 107).

**Gain.** Measured on a quiet machine with clang on Windows, 3 December 2026, against section 52's build, 16 bots, the same seeds: the server's tick 0.2 % longer on `mp/ffa3` (88.9 µs to 89.1), 1.2 % on `mp/ctf5` (88.1 to 89.2), 0.9 % on `mp/ffa2` (82.4 to 83.2): the exact test on the drawn mesh costs what the approximate test on LOD 3 cost; without the trees, the exact test of every triangle of LOD 3 had made it 31 to 47 % longer. In games of 16 saber bots (3 maps, 10 seeds, 3 minutes each), every count per minute within 1 % of before: swings +0.7 %, wounds -0.2 %, damage +0.2 %, saber against saber blocks 0.0 %, deaths -0.5 %, each within its error of about 3 %.

| fix | before | now |
|---|---|---|
| a trace with a radius against a model | a square tube, triangles taken near it without touching, the hit on the triangle's infinite plane | the sphere's exact first contact, its point on the mesh |
| the nearest hit | the nearest of 16 hits kept in the surfaces' order: the repeater's secondary blob against a defender facing it located on its back, 47 of 95 shots through it (`weapon_8_1`) | the nearest of all: on the hand and the head, none through |
| a graze | the stormtroopers' bolts hit a defender's feet 13 times and left leg 45 times (`npc_stormtrooper_128_rep6000`) | the feet 0, the left leg 24 |
| a hit's fraction and plane | the entity's box's: a body behind a wall whose box stood before it hit, the saber's damage counted from the box | the model's contact: the wall stays, the damage counted from the body |
| a hit's normal | into the model: the disruptor's flesh effect on a player played into the body | towards where the shot came from, as on a wall |
| the mesh tested | LOD 3 on the server, LOD 2 on the client, coarser than the one drawn | LOD 0, the one drawn at a fight's distance: the blaster's secondary 100 hits to 104, the repeater 137 to 146 (`weapon_5_1`, `weapon_8_0`) |
| the model's turn | the view's yaw: a player strafing was tested with its legs where it looks | its legs', as drawn and as the server places the sabers |
| the saber's damage traces | box and body test ±2 (a square tube up to 2.83 wide) | box ±2, body 3 thick (the drawn blade), damage × 1.25: the same pace in games of bots |
| a model tested many times in one instant | skinned at every test, every triangle tested | skinned once per pose (73 % of the tests in a game of saber bots read the kept model), about 1 % of the triangles tested through each surface's tree |
| the client's hit | its point and normal lost (the trace stopped at the box, its sides 15 units from a player's centre: a mark or the crosshair's target off the body), its own rules | the server's rules and the whole contact, on the model as drawn |
| `com_optvehtrace 1` | Raven's vehicles' cache: a table 4 bytes a surface for 8-byte entries (an overflow of the heap), vertices another test could overwrite | removed, the vehicles through the cache per pose as at the default |

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| The file format | `mdx_format.h` in each tree, `mdxaBone_t` also in the multiplayer's `q_shared.h` (`MDXABONEDEF`) | `src/shared/rd-common/mdx_format.h`, one definition (the stored names `MDX_NAME_LENGTH` bytes); `mdxaBone_t` in `q_math.h`, the single player's saved games writing it through `SavedGameClassArchiver<mdxaBone_t>` |
| The library | | `modernjk_ghoul2` (`src/shared/ghoul2`, under the C++ Core Guidelines, clang-tidy at zero): `SkinSurface` (the engines' `R_TransformEachSurface` to the bit, without the normals), `SkinCache`, `SweepTriangles`, `TriangleTree` (four children per node, at most four triangles per leaf, built by the surface area heuristic), `RefitTriangleTree`, `SweepTree` (SSE2 or NEON, `SweepTriangles`' result to the bit), `SurfaceBounds`, `SweepMayReach`; tests in `test/ghoul2` |
| The cache | | `G2_TransformModelForTrace` (`src/codemp/ghoul2/G2_skin_cache.cpp`, both renderers): the pose's key from the models and their overrides' bytes, the surfaces, their boxes and their trees' boxes laid out in the cache's storage; not for a skeleton smoothed over the frames (the client's) |
| The trees | | `src/codemp/ghoul2/G2_triangle_trees.cpp`: built at LOD 0 when a model's file is read (`R_LoadMDXM`, `ServerLoadMDXM`), forgotten when the models' cache frees it; refitted at the first test that may reach the surface's box |
| The test | `G2_TracePolys`, `G2_RadiusTracePolys`, up to 16 records sorted by distance, `g_g2TraceLod` 3, `cg_g2TraceLod` 2 | `SweepTree` per surface, the nearest contact across the models, one record with `CollisionRecord_t::mFraction`, LOD 0 (`G2_TRACE_LOD`); the `useLod` parameter removed from `Trace`, `SV_Trace` and `G2API_CollisionDetect` |
| The traces | `SV_ClipMoveToEntities` and `G_G2TraceCollide` took the record's point and normal; the cgame its own copy | `src/codemp/qcommon/g2_trace.h`, the server's hook, the saber's test and the cgame's: the model tested, its radius, the record's point, normal, fraction and plane through the point; `g2TraceFlags_t` in `q_shared.h`, `CG_G2Trace` given flags |
| The angles | `s.apos.trBase`, `ps.viewangles[YAW]`, the cgame's `lerpAngles[YAW]` | `entityShared_t::modelAngles` with `SVF_MODEL_ANGLES`, written at the 20 Hz instants from `renderInfo.modelAngles`; the cgame's `centity_t::modelAngles`, the angles the model is drawn with |
| Removed | | the listen server's sharing never compiled (`G2API_OverrideServer`, `G2API_OverrideServerWithClientData`, the attachments, `_G2_LISTEN_SERVER_OPT`), `com_optvehtrace`, `G2API_CollisionDetectCache`, `GHOUL2_ZONETRANSALLOC` |
| The saber | `CheckSaberDamage`: `0.1f * 0.33f`, the body test the box's radius | `SABER_BODY_TRACE_RADIUS` 3, `SABER_DAMAGE_SCALE` 1.25 (`w_saber.h`) |
| The interfaces | `GAME_API_VERSION` 4, `CGAME_API_VERSION` 13, `UI_API_VERSION` 11, `REF_API_VERSION` 13 | 6, 15, 13 and 14 |
| The measures | | gamestats' servers given Windows' standard heap under lldb (`_NO_DEBUG_HEAP=1`), which turned the low-fragmentation heap off and checked every block |

The work: [progress/step-24-collision.md](progress/step-24-collision.md) section 13.

</details>

### 54. The saber's path from the animation at every tick, the players' order gone

**Before.** The server placed the sabers only at its 20 Hz instants. At an instant it took the blade from the skeleton 50 ms back (the renderer's clock, set after the frame), placed at the player's place of the instant and up to 70 units ahead along its velocity (Raven's "predict the origin"), and the animations a command changed started at the instant after it: the server's blade ran 50 to 90 ms behind the command and behind what the clients draw. Between two instants the blade's base moved in a straight line and its direction by its Euler angles. Three defects came with it, all in Raven's code: the damage traces of the default style covered 16 units from each point's old place instead of its move, so that a fast swing tested only the first 16 units of a 50-unit move and a slow one 11 units beyond where it went; the players were taken in the order of their numbers, each moving its blade, tracing, then changing its animations, so that client 1 met client 5's blade as it stood 50 ms earlier, and a clash's effects (a bounce, a broken parry, a knockaway) were written as soon as its trace met the other saber, the players traced after it starting from them; and on a game hosted from the menu the bolts read the client's displayed clock, 26 ms later than the server's on average. Each trace's damage was rounded up, the blades were compared with each other at the instants with 16 units more, and the thrown saber was placed at the instants only.

**Now.** At each of its 100 ticks the server poses the models of the players and the NPCs at the tick's time: the animations started at the tick of the command that changed them, the legs and the torso turned as the game draws them, the model at the player's place, without the lead; it keeps each lit blade's place there, the thrown saber's along its trajectory. At a 20 Hz instant every player's blades and saber boxes are placed before any trace; each blade is traced through its places since the instant before, each point over its whole move, the straight parts merged within 0.25 units; two blades are compared at the same moment of their paths; a clash's effects and the blades' damage are kept and resolved once every player has traced, the stronger attack first, then the earlier contact along the paths, the numbers only last, two blows truly at the same time both counting; the damage is summed per victim and instant and rounded once. The server's Ghoul2 calls (the bolts, the model tests, the animations, the inverse kinematics) take the tick's time, so that a game hosted from the menu poses its models as a dedicated server does. The rules of the game still decide at the 20 Hz instants.

**Why.** Precision, responsiveness and equality: the blade where its animation is at its tick, 50 to 90 ms nearer the command and what the players see; no player favoured by its number (the clients' saber updates run in reverse order change no line of the scenarios); the same game hosted from the menu as on a dedicated server (the same counts, checked) ([progress/step-24-collision.md](progress/step-24-collision.md) decisions 106 and 108 to 118).

**Gain.** In games of 16 saber bots (3 maps, 10 seeds, 3 minutes each) against section 53's build, per game: swings -7.4 %, wounds +25.7 %, damage +1.6 %, blocks +5.7 %, deaths +4.2 %, each within about 3 % of noise but the swings and the wounds: the exact path finds more contacts, each smaller; the saber's damage scale kept at 1.25. The special moves keep Raven's damage windows, which the single player has too (decision 118): the blade at its tick meets them as written. The cost, measured as an indication on a busy machine (one server on one core, 16 bots, three seeds): the server's tick 83.8 to 108.2 µs on `mp/ffa3` (+29 %), 82.4 to 113.4 on `mp/ctf5` (+38 %), 75.4 to 103.2 on `mp/ffa2` (+37 %), the pose at every tick about a quarter of the frame after its models' lookup by name was taken off (6.0 % of the frame to 0.1 %); the skeleton's own work (the bones' evaluation, the matrices, the trigonometry), about 11 % of the frame, is the part's next step.

| fix | before | now |
|---|---|---|
| a point's damage trace (defect) | 16 units from its old place: a fast swing's first 16 units of 50, a slow one 11 units beyond its move (in the scenarios 18,253 contacts by the 16 units alone, 2,741 by the moves alone) | its whole move between two places of the blade, without a lead |
| the players' order (defect) | the numbers': client 1 met client 5's blade and saber box as 50 ms earlier, the bodies turned as at this instant for some and the instant before for others, a clash's effects at once (reversed, 216 lines of the scenarios moved: `saber_fast_attack`'s blocks 84 to 120) | every player posed and placed at the tick before any trace, the clashes and the damage resolved after every trace: reversed, no line moves |
| a game hosted from the menu (defect) | the bolts at the client's displayed clock: 8,000 of 8,000 at another time than the server's, 26 ms later on average | the server's tick, the same counts as on a dedicated server |
| the server's blade | the skeleton 50 ms back at the instant's place, up to 70 units ahead along the velocity, the animations started at the instant after the command: 50 to 90 ms behind | the pose of the tick at the player's place, the animations started at the command's tick |
| the path between two instants | a straight line for the base, the Euler angles for the direction | the blade's places at the four ticks between, the straight parts merged within 0.25 units |
| blade against blade | the instants' places, 16 units longer | the two blades at the same moment of their paths, their length |
| the damage | rounded up at each trace: five traces of 0.66 made 5 | summed per victim and instant, rounded once |
| the thrown saber | placed at the instants | placed at every tick along its trajectory |
| the dual sabers' jump attack against a standing opponent | 3 wounds a jump, the opponent killed each time (`saber_dual_jump`) | the blade crosses the body between the two damage windows of the animation, as in the single player: no wound |

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| The pose | `WP_SaberPositionUpdate` at the instants, `G_UpdateClientAnims` at its end; `properOrigin` with the lead | `WP_SaberPose` from `G_RunFrame` at every tick for the entities `G_SaberPosesEntity` names, the animations first; `gclient_t::saberSamples`, a ring of six places per blade (`SABER_WINDOW_SAMPLES`), `saberPoseOrigin`, `saberPoseAngles` |
| The instant | each player placed its blades and traced in turn | `WP_SaberBladesInstant` for every posed entity, then the traces; `WP_SaberResolveInstant` after the entities' loop |
| The path | `G_SPSaberDamageTraceLerped`, `CheckSaberDamage`'s `SABER_EXTRAPOLATE_DIST` | `WP_SaberWindow`, `WP_SaberSimplifyPath` (`SABER_PATH_TOLERANCE` 0.25, Douglas-Peucker on the base and the tip), `G_SPSaberDamageTracePath`; the `extrapolate` parameter removed |
| Blade against blade | `WP_SabersIntersect` on the instants' quads, 16 units longer | the quads at the sub-step's two ticks (`WP_SaberSampleAt`) |
| The resolution | the clash written in `CheckSaberDamage`, the damage applied by each player | `saberClash_t`, `saberDamage_t`, sorted by `WP_SaberContactTime` |
| The damage | `Q_ceil` at each trace | summed in floats (`WP_SaberDamageAdd`), rounded once in `WP_SaberDamageVictim` |
| The Ghoul2 time | `G2API_SetTime(sv.time / 50 * 50, 0)` after the frame; the renderers' `G2API_GetBoltMatrix`, `G2API_GetBoneAnim`, `G2API_AnimateG2ModelsRag`, `G2_DoIK`, `G2_Set_Bone_Angles_IK` and `G2_Set_Bone_Angles_Rag` read the global clock | the server's wrappers pass `sv.time` (the bolts, the tests, the animations, the bones' angles, the inverse kinematics), `G2API_SetTime(sv.time, 0)` before the frame; since sections 70 and 72 the animations, the tests and the bolts at the time the game gives (a change's tick, a sub-step's tick, the command's time); the renderers take the time they are given, the client's wrappers pass `G2API_GetTime` |
| The models' lookup | `G2_SetupModelPointers` found the model by its name at each call | kept while the models' cache is unchanged (`R_ModelGeneration`, `CGhoul2Info::mModelGeneration`) |
| The interfaces | `GAME_API_VERSION` 6, `REF_API_VERSION` 14 | 7 and 15 |
| The measures | the gamestats servers in fast mode waited 1 ms between two frames | their frames back to back (`Com_Frame` with `timedemo`): the scenarios in 24 s instead of 2 min 37 s, the same bytes |

The work: [progress/step-24-collision.md](progress/step-24-collision.md) section 14.

</details>

### 55. The Ghoul2 skeleton's evaluation written once, the same bits, less work

**Before.** Each renderer evaluated a model's bones with Raven's scalar code: every bone looked its override up by a search from the start of the model's list, every `G2API_SetBoneAngles` computed the angles' matrix again even with the same angles, and every `G2API_SetBoneAngles` or `G2API_SetBoneAnim` made the next bolt evaluate the whole skeleton again, even when it wrote the values already there.

**Now.** The evaluation is written once in the shared library (`src/shared/ghoul2/skeleton.h`), its kernels with SSE2 or NEON and every result the code before's to the bit; each bone finds its override through an index that the list's version keeps exact; an angles' matrix is computed again only when its inputs change; a skeleton whose inputs are the last construction's to the bit keeps the bones it evaluated (34.9 % of the constructions in games of 16 saber bots), except the client's drawing, whose smoothing is untouched.

**Why.** Section 54 poses every player at every tick: the bones' work became a large share of the server's frame. Making it cheaper keeps section 54's precision and changes no result.

**Gain.** The server's tick 3.4 to 4.2 % shorter than section 54's on the quiet development machine (clang, 16 saber bots: `mp/ffa3` 101.3 to 97.2 µs, `mp/ctf5` 106.8 to 102.3, `mp/ffa2` 99.3 to 95.9); on the VPS (GCC) within its noise of section 54's (+2.5 %, +2.7 %, -0.6 %). The same games to the byte: the scenarios golden: SAME, 30 free games of 16 saber bots identical, a listen server's counts a dedicated server's. Against upstream OpenJK in real time, a second of game with 16 saber bots costs 38 to 50 % less processor than OpenJK at its `sv_fps` 40, about as much as at `sv_fps` 20 (-21 % to +16 % by map and run), with five times its frames.

| change | before | now |
|---|---|---|
| a bone's override | a search from the list's start at each bone evaluated | an index of each bone's first entry, built again when the list's version changes |
| the bones' arithmetic | scalar | SSE2 or NEON kernels, the same operations in the same order, no fused multiply-add: the same bits |
| a compressed bone | four divisions by 16383 and three by 64 | one vector division for the four, multiplications by 1/64 (exact for a power of two): the same bits |
| an angles' matrix | computed at every `G2API_SetBoneAngles` | computed again only when its angles, flags, orientations, bone or skeleton change (31 % of the calls skipped in games, 76 % in the scenarios) |
| a skeleton's construction | every bone evaluated again after any `G2API_SetBoneAngles` or `G2API_SetBoneAnim`, the same values included | the bones kept while the inputs are the last construction's to the bit, each bone checking its override when it is evaluated |
| a root bone with replaced angles (defect, never met in the games) | read the matrix before its array (its parent is -1) | takes the root matrix |

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| The library | `G2_TransformBone`, `G2_TimingModel`, `UnCompressBone`, `MC_UnCompressQuat`, `Multiply_3x4Matrix` in each renderer | `src/shared/ghoul2/skeleton.h` and `skeleton.cpp`: `DecompressBone`, `BlendBones`, `MultiplyBones`, `AnimationBone`, `TimeAnimation`, `EvaluateBone`, `OverrideIndex`; the renderers' functions call it, `SBoneCalc` is `ghoul2::BoneFrames`; the ragdoll's and the inverse kinematics' branches the code before never reached not taken |
| The bone type | `mdxaBone_t` in `q_math.h` | moved unchanged to `src/shared/qcommon/q_bone.h`, the library's `ghoul2::Bone`: the engines' matrices read where they lie |
| The overrides' list | `std::vector<boneInfo_t>` | `boneInfo_v`: a version changed at each change of its entries' bones and at each copy and move, its index (`Find`, `Version`) |
| The angles | `G2_Generate_Matrix` at each call | `boneInfo_t::anglesInputs`, checked in `G2_Set_Bone_Angles_Matrix` |
| The constructions | `mCurrentTouch` advanced at each `G2_TransformGhoulBones` | `CBoneCache::mLastConstruction` (104 bytes an entry of the list), `G2_SameConstruction`, `G2_KeepConstruction`, the check in `G2_TransformBone`; `G2_SameOverride` compares member by member and is always inlined (`Q_ALWAYS_INLINE`, `src/shared/qcommon/q_platform.h`) |
| Tried and removed | | the bones' names in a sorted table (2.5 points of the frame slower than `Q_stricmp`'s loop); each bone's last decompressed frames kept (no faster: 15 KB a model read at each tick for 17 bytes already in the cache) |
| The checks | | the code before kept beside the library by temporary switches, every bone compared to the bit (131.5 million in the scenarios, 191 million in 30 free games, 1.5 million on a listen server) and every kept bone of the skipped constructions evaluated again (52 million, 124 million, 787,000): 0 different; the tests in `test/ghoul2` |

The work: [progress/step-24-collision.md](progress/step-24-collision.md) section 14.5 items 8 and 9.

</details>

## O. The screenshots

### 56. Screenshots named to the millisecond

**Before.** A screenshot's file was named after the local date and time to the second (`screenshots/shot2026-12-04_20-38-55.jpg`): a second screenshot in the same second had the same name, and the game refused it (`ScreenShot: Couldn't create a file`).

**Now.** The name carries the milliseconds too (`screenshots/shot2026-12-04_20-43-48-010.jpg`): three screenshots a frame apart in the same second gave three files. The check that refuses an existing file stays.

**Why.** A key held or pressed quickly takes every screenshot asked.

**Gain.** One more reading of the clock per screenshot.

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| The name | `R_ScreenshotFilename` in each tree's `rd-vanilla/tr_init.cpp`, two copies: `time` and `strftime` to the second | one definition in `src/shared/rd-common/tr_image_codec.cpp`, beside the functions that write the screenshots, declared in both `rd-common/tr_common.h`: `std::chrono::system_clock`, the seconds by `strftime`, then `-` and the milliseconds on three digits; the three renderers (`rd-vanilla`, `rdsp-vanilla`, `rdjosp-vanilla`) |

</details>

## P. The models' pose and blends

### 57. The pose as the client draws it, the blends without a fold

**Before.** The server turned a player's legs and torso from the view at each pose with a frame of 100 ms: the legs turned by their whole offset in one tick when a move started or stopped (60° on a step to the right), and the torso pitched at most 29° less than the client drew it, not at all within 20° of the horizon. The spine's correction for the torso's motion bone was switched off at once when the legs joined the torso's animation: at a strong attack's start the blade jumped 34 to 39 units in one tick. The server blended every animation over 150 ms; the client over 100 ms, 200 for a flip, none into or out of a death. Ghoul2 blended two animations by mixing each bone's matrix relative to its parent linearly: a bone that turns far from one animation to the other, as the right arm between a strong attack's start and its attack (the upper arm 143 to 179°), was squashed half way and flipped, the arm folding and the blade turning 41° in one tick, on the server's traces and on the clients' screens. An animation changed during its blend restarted from the frame of the animation it interrupted, not from the pose shown: at a staff attack's start with a step, the blade jumped 23 to 25 units.

**Now.** The server keeps each player's swings and advances them by the time since its last pose, as the client: 13° a tick. The spine's correction fades until the blend in progress ends, at once when no blend runs. The server blends with the client's times, one rule for both. Each bone of a model in a blend is computed with the animation before and with the new one, both down the bones of that blend from the bone whose animation changes, and the two joints are blended: the rotation as a quaternion the shorter way, the way kept for the whole blend, the place and the scale in a straight line. A blend started during another starts from each bone as it was shown. The saber's damage scale is 1.20 (1.25 before).

**Why.** The server traces the saber on the model the players see. Its legs, its torso and its blends now follow the client's, and the blends no longer fold a bone through its parent's space, so that the blade does not jump where neither the animation nor the client puts it. The usual alternatives were measured on the same two strong attacks: blending each bone's rotation by quaternions (ozz-animation, Unreal's transforms) and inertialization (Gears of War) both turn the arm the long way round, the blade up to 30 units higher, with a jump when a gap passes 180° (148 units in a tick); blending in the space of the blend's bones, as Unreal's mesh space option does, follows the hand's own turn.

**Gain.** The largest step of the blade in one tick of the strong attacks replayed: to the right 15.7 to 10.9 units, forward and to the right 26.8 to 11.8, a staff attack's start 25 to 9. Games of 16 saber bots: the wounds per minute +8.5 to +16.3 %, the damage 0.0 to +7.4 % and the deaths +0.5 to +7.5 % by map, within 2 to 6 % of noise. **Cost**: the server's tick +3.8 to +5.0 µs (+4.0 to +5.1 %) on the development machine (clang), +4.8 to +6.9 µs on Windows with MSVC, +3.5 to +5.0 µs on Linux with GCC, +7.6 to +10.4 µs on the test server (+4.6 to +6.1 %), all of it in the game's frame (the games differ too: more wounds); a bone in a blend 2.9 to 53 ns, nothing outside the blends; 228 bytes a bone and model (12 KB for a player's 53 bones). The single-player games keep their own skeleton code and the linear blend until they move to the shared library.

| fix | before | now |
|---|---|---|
| the server's legs and torso | turned from the view at each pose by a frame of 100 ms: the legs 60° in one tick, the torso up to 29° short | swings kept per player, advanced by the time since the last pose: 13° a tick, the client's angles |
| the spine's correction | switched at once when the legs join the torso's animation or leave it: the blade 34 to 39 units in a tick | faded until the blend in progress ends, at once without a blend (a death, `cg_animBlend 0`) |
| the server's blends | 150 ms, always | the client's: 100 ms, 200 for a flip, none into or out of a death |
| a bone turned far between two animations | its matrix mixed linearly relative to its parent: squashed half way and flipped, the blade 31 units in a tick | its two poses composed down the blend's bones, the joints blended by quaternions, the way kept for the blend: no fold |
| an animation changed during its blend | restarted from the interrupted animation's frame: the pose jumped back | starts from each bone as shown |
| the saber's damage scale | 1.25 | 1.20: the damage and the deaths per minute of games of bots within their noise |

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| The legs' and torso's swings | locals of `G_G2PlayerAngles`, `FRAMETIME` | `gclient_t::poseTorsoYaw`, `poseTorsoPitch`, `poseLegsYaw`, their swinging flags, `poseSwingTime`, `poseTeleport`; started again from the view at the first pose, after a teleport or a pause longer than 100 ms |
| The spine's correction | `BG_G2ClientSpineAngles`: on or off | `BG_UpdateSpineCorrection`, `bgSpineCorrection_t` (`gclient_t::spineCorrection`, `clientInfo_t::spineCorrection`): the weight from where it stands to its target until the end of the blend of the animations' last change; `BG_G2PlayerAngles` given the pose's time and whether the animations blend |
| The blends' times | 150 in `G_UpdateClientAnims`, the rule in `CG_SetLerpFrameAnimation` | `BG_AnimBlendTime` (`bg_panimate.cpp`) for both; a saber lock's frames `SABER_LOCK_BLEND_TIME` (150 ms) |
| The blend | `local = BlendBones(blendLerp, local, ..., before)` in `EvaluateBone` | `src/shared/ghoul2/skeleton.cpp`: `Composed` (the composition with the parent and the angles, the code before's to the bit), each blended bone's two poses (`BlendPoses`, `CBoneCache::mBlends` in `rd-vanilla` and `rd-dedicated`), `BlendJoints` (Shepperd's quaternions of the joints' rows, normalized, the way kept from the blend's first evaluation, Holden's dead blending's rule); `BoneFrames::blendStart` carried down with the frames |
| A blend interrupting another | the interrupted animation's frame | `ShownLocal`: the bone's last matrix relative to its parent then, without its postmultiplied angles, kept for the blend (`BlendPoses::shownLocal`); not for replaced or premultiplied angles, nor a pose older than 200 ms |
| The tests | the evaluation against the code before, every bone | the bones outside a blend to the bit, the frames of all; `TestTheBlendFollowsTheJoints`, `TestABlendInterruptedStartsFromTheShownPose` (`test/ghoul2`) |

The work: [progress/step-24-collision.md](progress/step-24-collision.md) section 14.6, decisions 123 to 129; the scenarios: [tools/gamestats/GOLDEN.md](tools/gamestats/GOLDEN.md) section 3.14.

</details>

### 58. The players' models fuzzed, seven defects fixed

**Before.** The library that poses the players' and the NPCs' models (section 55) and tests a saber or a shot against their mesh (section 53) was checked against the code before on random skeletons and meshes in its tests, but never on the values a malformed model's file or call can give: a coordinate, a frame or a speed that is not a number, huge, or negative.

**Now.** Two fuzzers run it under AddressSanitizer and UndefinedBehaviorSanitizer: one on any skeleton (an animation's frames of any compressed bones, a hierarchy, overrides with any animation, blend and angles, evaluations one after the other with blends interrupted), one on any surface (vertices with any weights, triangles, the bones' matrices, then sweeps of any coordinates and radius, each sweep through the tree compared to the bit with the sweep over every triangle). The seven defects they found are fixed; a value of a real model or call gives the same result as before.

**Why.** A model reaches the server and the clients from any pk3; its file is the next to be checked (the collision's maps were in section 51).

**Gain.** No defect left after 3 minutes of each fuzzer (1.75 to 1.88 million inputs); the tests, the scenarios golden and the replays the same.

| fix | before | now |
|---|---|---|
| an animation's frame not a number or beyond an int (an animation's speed or time far beyond any file's) | converted to an int, which C++ leaves undefined | a frame out of every animation (-1), read as its first, as on the x86 processors before |
| a blend frame not a number | passed its range check (both comparisons false for a NaN), then read the animation's data at frame `INT_MIN` on x86, out of its arrays | caught by the check: the animation's first frame |
| a triangle's centre not a number in the tree's build | converted to a bin, which C++ leaves undefined | the first bin (the last one beyond the range) |
| a sweep against a corner not a number | a contact with a fraction and a point not a number (an edge's or a corner's test let the NaN through) | no contact from that edge or corner |
| a sweep's radius below 0 | every triangle touched (the distance compared to its square), the boxes shrunk: a surface skipped although it held a contact | a radius below 0 or not a number is a point's |
| a corner not a number in a leaf of the tree | the leaf's box not a number, the leaf's other triangles never tested by the tree | the boxes grown from an empty box, a coordinate not a number left out |
| a sliver of a triangle (its width below 1e-15 of its length) | its three edge tests passed by their rounding for a point on its long edges' line far beyond it: a point sweep counted 47 units away | the face's contact also within the triangle's box |

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| The fuzzers | | `src/shared/ghoul2/fuzz/fuzz_skeleton.cpp` (`ghoul2_fuzz_skeleton`), `fuzz_mesh.cpp` (`ghoul2_fuzz_mesh`), `reader.h`, in the `windows-clang-fuzz` preset as the collision's; a difference stops the mesh's fuzzer and names its check |
| The frames | `static_cast<int>` in `TimeAnimation`; `blendFrame < 0 \|\| blendFrame >= numFrames + 1` | `Truncated` (-1 beyond an int's range less one or not a number); `Q_isnan(blendFrame) != 0 \|\| ...` |
| The tree's bins | `std::min(BINS - 1, static_cast<std::size_t>(place))` | the first bin below 0 or for a NaN, the last from `BINS - 1` |
| The edges' and corners' tests | `disc < 0`, `t < 0 \|\| t > 1`, `along < 0 \|\| along > nn` | `!(disc >= 0)`, `Q_isnan(t) != 0 \|\| ...`: a NaN fails them (`Q_isnan`, `q_libm.h`, as the guidelines ask) |
| The radius | `sweep.radius` read as given | `RadiusOf`: 0 below 0 or for a NaN, for the triangles and the boxes |
| The boxes | `std::min` and `std::max` from the first corner, which keep a NaN given first | `GrowBy` from infinities, the box first: a NaN given second is left out |
| The face's contact | the three edge tests | and `WithinTriangleBox` (a margin of 1e-9 of the coordinates' magnitude) |
| clang-tidy | eight findings in the library (part of them from section 57) | zero: the checks of a NaN written with `Q_isnan`, De Morgan's form the check proposes letting a NaN through again |

The work: [progress/step-24-collision.md](progress/step-24-collision.md) section 14.7, decisions 130 to 132.

</details>

### 59. The models' files checked before they are read

**Before.** A player's or an object's model is two files, a mesh (`.glm`) and its skeleton with its animations (`.gla`), which any pk3 can bring: a server sends them to its players, a player adds them. The renderers followed every number these files hold without a check: where each surface, triangle list or bone lies, which vertex a triangle uses, which bone a vertex follows, which compressed bone a frame names. A file that lies, damaged or made on purpose, made the game read or write outside it: a crash, or memory corrupted. A file named as an animation that held a mesh naming itself as its animation crashed the server or the client loading it.

**Now.** Each model's file is checked whole when it is read from the disk, before anything follows its numbers: every element where the format places it, every index within its array, the bones and the surfaces each a tree. A malformed file is refused with a line naming what is wrong (a copy of Desann's model broken on purpose: `RE_RegisterModel: models/players/desann_broken/model.glm: LOD 0 surface 0 triangle 0 names vertex 103, out of its 3`), and the game takes its usual fallback, as for a missing file: the player appears as Kyle (or Jan). The 193 model files of the game are all accepted.

**Why.** A file from outside is checked before its numbers are followed (GUIDELINES.md section 6), as the maps have been since section 51. The order of the elements is the one Raven's tool and the Blender exporter write, so that no two elements overlap and the loaders' own writes into the file cannot change a number already checked.

**Gain.** A malformed model no longer crashes or corrupts the game; the game's models behave as before (the scenarios golden: SAME). **Cost**: 0.32 ms at most for a file, once, when it is read from the disk (the largest animation, 10 MB); the server's tick the same (16 bots, three maps: +0.1, -0.0 and +0.0 %, the same games).

| fix | before | now |
|---|---|---|
| a model's file from a pk3 | every offset, count and index followed as the file gives it | checked whole when read from the disk; a malformed one refused with why, the game's fallback model |
| a file named `.gla` holding a mesh whose animation is itself | registered again and again until the stack overflowed: the server or the client crashed (reproduced on the server) | refused: `it is named as an animation but is not one` |
| a mesh naming more bones than its animation has | its vertices read past the skeleton's bones | refused, checked at each load (the animation may come from another pk3) |
| a surface of more than 1,000 vertices or 2,000 triangles | `ERR_DROP`: every client loading the model sent back to the menu | the model refused, the game goes on with the fallback |
| a blend from a frame past the animation's last (frames given beyond the file) | the compressed bones' first bytes read as indices, up to 16.7 million: past the file | the animation's first frame, as for the other frames out of the animation |
| a surface named with fewer than 4 letters (`top` of the turret chair) | the `_off` suffix's test read a byte before the name | `ends_with` |

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| The check | none: `R_LoadMDXM`, `R_LoadMDXA`, `ServerLoadMDXM`, `ServerLoadMDXA` (`rd-vanilla`, `rd-dedicated`) followed the offsets | `ghoul2::CheckAnimationFile`, `ghoul2::CheckMeshFile` (`src/shared/ghoul2/file.h`): Carcass's order (the tables, then the elements one after the other, the file ending with the last; the frames padded to 4 bytes), each hierarchy a tree (each child listed once by its parent, no loop, at most 256 bones, 256 surfaces deep), each index within its array, at most `SHADER_MAX_VERTEXES` vertices and `SHADER_MAX_INDEXES / 3` triangles on a surface |
| Where | | `G2_CheckFile` (`src/codemp/ghoul2/G2_file.cpp`, both renderers) from `RE_RegisterModels_GetDiskFile`, with the length `FS_ReadFile` returns (dropped before); a refused file freed, never in the models' cache; a file named `.gla` an animation; a file shorter than its identifier refused |
| The mesh against its animation | not compared in the multiplayer | at each registration in `R_LoadMDXM` and `ServerLoadMDXM`: the mesh's `numBones` (an old model of 72 bones: 53, its table's largest bone plus one) within the animation's |
| The blend frame | `blendFrame < numFrames + 1` (`EvaluateBone`) | below `numFrames`; `G2_Animation` spans `numFrames * numBones` indices |
| `mdx_format.h` | included `q_math.h` | `q_bone.h` and `q_platform.h`, its vectors `float[3]` and `float[2]` (`vec3_t`'s and `vec2_t`'s type), its weights' conversions written (`static_cast`, the same values): the library includes it under its strict warnings |
| The tests | | 23 malformed animations and 21 malformed meshes refused with their messages (`test/ghoul2`); `modernjk_test_ghoul2 --check <files>` |
| The fuzzer | | `ghoul2_fuzz_load` (`src/shared/ghoul2/fuzz/fuzz_load.cpp`): any file checked, an accepted one read as the renderers read it |

The work: [progress/step-24-collision.md](progress/step-24-collision.md) section 14.8, decisions 133 to 136.

</details>

### 60. The game's calls to the models fuzzed, fourteen defects fixed

**Before.** The game module drives the models through the renderer's Ghoul2 calls: animations, angles, bolts (the points a saber or a weapon hangs on), the ragdoll, the inverse kinematics, copies of instances, the traces' test. The calls took the game's values as they came: a model's index, a bolt's link, an animation's frames and speed, a blend's time. A wrong value from a bug in a game module read or wrote outside the renderer's lists, left a model without a skeleton that the traces then read, or overflowed an int. Two defects reached real games: a model copied onto another instance (a saber onto a player) shared its skeleton cache with its source, freed twice once the source had been evaluated; and an animation that had ended without looping or freezing left its frames unset, then read when a blend started from it.

**Now.** A fuzzer runs the dedicated server's renderer with the calls the game API makes, in sequence, with any values, under AddressSanitizer and UndefinedBehaviorSanitizer. Every value a call gives is defined where it is first followed, in both renderers; the game's own calls give the same results as before.

**Why.** The server runs the game's calls every tick; a game module's bug must not corrupt the server's memory. The models' files were checked in section 59; the calls are the other input of the same code.

**Gain.** No defect left after 20 minutes of the fuzzer (792,783 inputs); the scenarios golden: SAME. **Cost**: none; the server's tick -0.2 to -0.0 % on three maps (16 bots, the same games), once the checks of the bolt links read the instance's size once per skeleton built rather than at each model (a first version cost +1.4 to +1.7 %).

| fix | before | now |
|---|---|---|
| a model's index out of the instance (negative, or past its models) | read out of the list in 11 calls, a negative one passed the check of 8 more | each call checks it and answers as for a model not set up |
| a model copied onto another instance | kept its source's skeleton cache: freed twice when both instances went (once the source had been evaluated) | makes its own when it is first evaluated, as a copy of a whole instance did |
| an animation ended without looping or freezing | its frames left unset, then read by a blend starting from it or by `G2API_GetBoneAnim`: whatever was on the stack | the bone animates no more: no blend from it, `G2API_GetBoneAnim` false |
| a bolt link naming no model, the model itself, or a loop | the model never got a skeleton, then the traces' test read it; a bolt past the model's bolts read out of the list | such a link attaches to nothing; models in a loop built last; a bolt past the bolts gives the identity matrix |
| a copy's target index | negative: written out of the list; huge: the instance resized to billions | among the five models an instance holds |
| a model's name of 64 bytes or more | copied past its record (`strcpy`) | refused |
| the ragdoll's and the inverse kinematics' frames | set as the game gave them: their difference overflowed an int | bounded as the animation call bounds them (0 to 100,000) |
| an animation's speed of 0, a blend's time or frame far beyond an int | converted to an int or summed past an int (undefined in C++) | the sums in 64 bits; a conversion only within an int, else now or the first frame |
| the first model of an empty instance (smoothing, ragdoll, inverse kinematics) | read out of the list | nothing done |
| a model's records' size at each load | computed through a null pointer (undefined in C++) | `offsetof` |
| the server's two calls of the inverse kinematics | no check of a null instance | checked, as every other call |

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| The fuzzer | | `ghoul2_fuzz_calls` (`src/codemp/ghoul2/fuzz/fuzz_calls.cpp`, the `windows-clang-fuzz` preset): `rd-dedicated`'s sources with the engine's import table, zone and printing given by the target, the game's models from `build/ghoul2/models` (`GHOUL2_FUZZ_MODELS`), `Q_Error` ending the input |
| One definition for both renderers (`src/codemp/ghoul2/g2_local.h`) | | `CGhoul2Info_v::InRange`, `G2_MAX_INSTANCE_MODELS` (5), `G2_BoltLinkOf`, `G2_BoundAnimFrames`, `G2_IntOr`; `G2_SurfaceInfoBytes` (`mdx_format.h`) |
| The bolt link's readers | `(mModelBoltLink >> MODEL_SHIFT) & MODEL_AND` used as an index | `G2_BoltLinkOf` in `G2_Sort_Models` (the models in a loop appended last), `G2_ConstructGhoulSkeleton`, `G2_SetRootSurface`; `G2_GetBoltMatrixLow` the identity past the bolts |
| The timing | `G2_TimingModel` void | `bool`: whether the animation runs; `G2_Get_Bone_Anim_Index` reads the frames only then |
| The copy | `ghoul2To[modelTo] = ghoul2From[modelFrom]` | then `mBoneCache`, `mTransformedVertsArray` null, `mSkelFrameNum`, `mMeshFrameNum` 0, the gore set's `mRefCount` + 1 |
| The library | `int` sums of the times | `std::int64_t` (`TimeAnimation`, `Composed`, the blend's time): the same values where an int's was exact |

The work: [progress/step-24-collision.md](progress/step-24-collision.md) section 14.9, decisions 137 to 139.

</details>

### 61. The single player's collision written once, its curved surfaces as drawn

**Before.** Jedi Academy's and Jedi Outcast's single player kept a collision of their own, Quake 3's in floats: a box in a brush took the brush's contents or lost them depending on the order the brushes were tested in, a turned model's normal was turned back by the opposite angles (wrong when it turns on two axes), a curved patch's collision was its own subdivision within 16 units of the curve, and its renderer drew a crack between two patches subdivided differently, where the background shows through. `r_debugSurface 1` drew nothing.

**Now.** Both single-player engines use the collision library the multiplayer uses (sections [48](#48-the-collision-written-once-and-drawn-for-debugging) to [52](#52-the-collisions-defects-fixed-the-curved-patches-as-drawn-one-clipping-rule-for-the-client-and-the-server)): the world through the hierarchy, computed in double, the contact chosen by the geometry when two are at the same place, every map checked when it is read, the turned models exact, the curved patches the triangles the renderer draws. The single player's renderer subdivides and closes its patches' cracks as the multiplayer's does, and puts the view in the cluster the server puts it in. `r_debugSurface 1` shows the collision around the view (without the game's own traces). Jedi Outcast's swamp water stays water.

**Why.** One collision for the three games, precision first: what a player sees of a curved surface is what stops them and their shots.

**Gain.** Every difference from the single player's code before is one of the decided changes below, on 33.9 million calls: four recorded sessions of the two games and 7.9 million calls drawn at random over their 79 maps; every map of the two games loads. **Cost**: not timed for the single player, which has no tick to measure; the library's own measures of sections 48 to 50 hold.

| fix | before | now |
|---|---|---|
| the contents of a trace that starts in a brush | those of the start's brush, unless a brush tested after it replaced them | those of every brush it starts in and of what it hits, whatever the order |
| a turned model's normal | turned back by the opposite angles: elsewhere when the model turns on two axes | turned back exactly |
| a curved patch | its collision within 16 units of the drawn surface; drawn with cracks between two patches of different subdivisions | its collision the drawn triangles; the cracks closed, as in the multiplayer |
| the view's cluster | the renderer's test in floats, a point on a plane behind it | the collision's test, the server's cluster |
| a saved game's traces | their surface, contents and entity written as one byte each (an entity's number modulo 256 once loaded) | written whole; a game saved before does not load |
| `cm_noAreas`, `cm_noCurves`, `cm_playerCurveClip`, `com_showtrace` | settings | removed at their defaults |
| `fixedtime` | a held key's share of a frame from the real time | from the fixed time: a scripted session plays again the same |

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| The engines' collision | `src/code/qcommon/cm_*.cpp` | `src/shared/collision` and its engine part, declared once (`src/shared/collision/engine/cm_public.h`); each tree's own part `qcommon/cm_engine.cpp` (a renderer reading the map, the modules' traces for the view, the bots' areas, Jedi Outcast's slick brushes not solid) |
| `trace_t` | the single player's own | `traceResult_t` (`src/shared/qcommon/q_trace.h`); the single player's `trace_t` derives from it and adds its 16 Ghoul2 records |
| The renderers' patches | a subdivision in each renderer, the stitching in the multiplayer's | `src/shared/rd-common/tr_curve.cpp`, `tr_patch_stitch.cpp`, both renderers |
| The view of the collision | the multiplayer's renderer | `src/shared/rd-common/tr_debug_draw.cpp`, both renderers |
| The proof | | `collision_replay_sp`, `collision_replay_jo` (`reference_sp/`, the single player's code before), `collision_replay` classing each difference; `sp_random.sh`, `sp_sessions.sh`, `sp_load_maps.sh` |

The work: [progress/step-24-collision.md](progress/step-24-collision.md) section 15.2, decisions 16, 17, 39, 48, 49 and 149.

</details>

### 62. The single player's entities clipped as the multiplayer's

**Before.** Jedi Academy's and Jedi Outcast's single player kept Quake 3's server for the entities: a trace stopped its search of the entities where the world stopped it and multiplied the two fractions; of several entities it met, the one named depended on the order the server had linked them; a trace that started in an entity reported its contents only when it hit it; a trace that missed the player's box still tested the player's model; every entity traced as a box answered as a body; the contents of a point tested each brush model where it spawned, so that water or a door a script had moved read empty where it was; an entity in more than 16 clusters could be culled from a place that sees it, and a point in solid read the byte before the visibility's row. The cgames clipped their traces with rules of their own: every box a body taken from the snapshot's rounded square, the trace's mask never tested, so that the third-person camera, the debris and a saber's flare went through the solid crates, racks and wall units.

**Now.** The single player's server and cgames clip the entities by the multiplayer's rules (section [52](#52-the-collisions-defects-fixed-the-curved-patches-as-drawn-one-clipping-rule-for-the-client-and-the-server)), the merge of the entities' traces written once for the three games: the entities traced over the whole move, in the order of their numbers, the one the box starts deepest in named, else the nearest hit; the contents of every entity the box starts in; the player's model tested only when its box is hit; each box with its entity's contents; the contents of a point at the entities' current places, which Jedi Outcast's cgame now asks the server for, as Jedi Academy's did. The cgames, which share the game's entities, test each entity as the server does: its contents against the mask, a box's exact size. The entities' search through the multiplayer's sectors, every cluster of an entity kept, a point in solid seeing nothing.

**Why.** Precision and one rule for the three games (decisions 45, 69, 75, 150 to 153 of [progress/step-24-collision.md](progress/step-24-collision.md)).

**Gain.** What a player sees stopped is what stops the camera and the effects; a moved water or door is where it is drawn. **Cost**: more entities' boxes traced when the world stops a trace early, the entities behind the wall now tested (1.0 to 2.9 times as many box traces on four recorded sessions, about 0.8 µs each, at most 0.03 % of a session's time); no byte on the network (none in the single player), the engine and the game module built together (three of the cgame's system calls take one argument more).

| fix | before | now |
|---|---|---|
| water moved by a script (`vjun2`'s pool, drained 96 units down) | read empty where it went, and where it was (the entities found by their current box, tested at their first place) | water where it is |
| the third-person camera against a solid crate (`artus_detention`'s crate 375, the player crouched with the crate behind) | through the crate, ending behind it: the screen shows the crate, the player hidden | stopped at the crate's face, the player in view |
| the cgames' boxes (1,727 box entities on the 79 maps: 1,178 solid, 679 not square, 1,011 on their origin) | a body's, the snapshot's square of whole numbers one unit deeper, the mask never tested: the camera, the debris and the saber's flare passed through every solid one | the game entity's exact box and contents, the mask tested as the server tests it |
| a box entity on the server (a `misc_model_breakable` with its solid flag) | a body: the traces of `MASK_SOLID` went through it | its contents: they stop on it |
| the entities a trace searches (`SV_Trace`) | those before the world's hit, the fractions multiplied (an entity within 0.125 units of the wall skipped) | the whole move, the nearest by its fraction |
| the entity a trace against several names | the order the server linked them in | the one the box starts deepest in, else the nearest hit, of equal hits the one whose face holds the box's centre |
| the contents of what a trace starts in | the entity's only when it was hit | every entity the box starts in |
| a trace missing the player's box | the player's model tested anyway | no model tested |
| an entity in more than 16 clusters | 16 clusters and a last one | every cluster |
| a point in solid (`SV_inPVS`, `SV_inPVSIgnorePortals`) | the byte before the visibility's row read | sees nothing |
| Jedi Outcast's cgame's contents of a point | the brush models alone, where they spawned | the server's, as Jedi Academy's |

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| The entities' merge | written in each server and cgame (the multiplayer's two after section 52) | `src/shared/qcommon/q_trace_merge.h` (`TraceMerge`, `SortEntityNumbers`), the five callers |
| The single player's sectors | Quake 3's lists in `sv_world.cpp`, 8 levels | `collision::EntitySectors` (8 levels), `collision::ClusterSet` |
| The single player's `svEntity_t` | the sectors' links, a last cluster | `manyClusters` |
| The cgames' system calls | `CG_CM_BOXTRACE`, `CG_CM_TRANSFORMEDBOXTRACE`, `CG_CM_TEMPBOXMODEL` as Quake 3's | one argument more each: the contents of what the world's box starts in, an entity's trace's details (`traceDetails_t`), a box's contents |
| The single player's Ghoul2 test of the traces | its 16 records, the normal alone | the same, its model tested along the move up to the world's hit, until the single player's Ghoul2 step |

The work: [progress/step-24-collision.md](progress/step-24-collision.md) section 15.3, decisions 45, 69, 75 and 150 to 153.

</details>

### 63. The areas behind a closed door hidden in the three games

**Before.** A map is cut into areas at its doors: while a door is closed, the game does not draw the area behind it, does not send its entities and does not let the characters on each side see each other. In the multiplayer and Jedi Outcast any entity standing across two areas opened that way when it was turned off or broken, even where a door that hides the other side stays closed: on Jedi Outcast's `artus_detention`, once the invisible wall in front of the warden's door was turned off, the room behind the closed door was drawn (326 surfaces instead of 37), its entities sent (41 instead of 20) and its guard could see the player through the door. Jedi Academy's single player let only an opaque entity do it, read from its contents at that moment, which Jedi Outcast's code clears before it opens the way.

**Now.** In the three games, only a door or a mover with an opaque brush opens and closes the way between two areas, read from its brushes, the same when it opens and when it closes.

**Why.** An entity the player sees through cannot hide what is behind it; every such entity of the game's maps stands in the opening of a real door (decision 51 of [progress/step-24-collision.md](progress/step-24-collision.md)).

**Gain.** Less drawn and sent behind closed doors, no character seeing through them. **Cost**: none measured; a map that puts an areaportal inside a door made only of transparent brushes, already wrong before (the room behind hidden while the door is closed), keeps that room hidden when the door is open too (none among the game's maps).

| fix | before | now |
|---|---|---|
| an invisible wall turned off in front of a closed door (`artus_detention`'s `block_warden_door`) | the room behind drawn, its entities sent, its guard seeing the player through the door | hidden until the door opens |
| a window broken in a door's opening (`t2_wedge`) | Jedi Academy: nothing; Jedi Outcast's and the multiplayer's rule would have kept the room behind joined once the door closed | nothing, in the three games |

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| `SV_AdjustAreaPortalState` | Jedi Academy: the entity's contents `CONTENTS_OPAQUE` at the call; Jedi Outcast and the multiplayer: any entity | a brush model whose brushes hold `CONTENTS_OPAQUE` (`CM_ModelClosesAreaPortals`, `src/shared/collision/engine/cm_engine.cpp`), both servers |

The work: [progress/step-24-collision.md](progress/step-24-collision.md) section 15.4, decision 51.

</details>

### 64. The limbs at their length between two frames, the single player's skeleton shared

**Before.** An animation holds 20 frames a second; between two of them, at every tick and every frame drawn, each bone mixed the two frames' matrices linearly, which shortens a bone that turns fast: half way between two frames 107° apart (the strong attack's left hand), the hand was at 59 % of its length, pulled towards the elbow; running, the shin 2.7 % shorter; a medium blow's forearm 13.7 %. The multiplayer drew and traced that shrunken pose (the blade on the hand, the body a blow meets). Jedi Academy's and Jedi Outcast's single player stretched each bone back to its length afterwards, along the linear mix's path, which lags the real turn (19.5° of the hand's 107° a quarter of the way, in place of 26.75°), and evaluated its skeleton with its own copy of the code, without the multiplayer's corrections of the blends (the arm folding through a strong attack's start) and without its savings. Its torso jerked when the legs joined the torso's animation: the spine's correction switched off at once (61.9° of yaw in one frame on `t2_rancor`), 90 ms after the bones; and its game, setting the same animation again at most frames as the feet's speed changed, cut a blend into a walk or an attack 10 to 20 ms after it started, the legs jumping to the new animation (59.2° of the spine in one frame). In the three games, an animation played backwards (141 of Jedi Academy's humanoid: the sabers' bounces, the transitions between two attacks such as the back-left attack and the left attack, the walks backwards) showed first a frame of the next animation in the file and never its own first: the right hand jumping 26 units in one frame entering the transition between the back-left attack and the left attack; and Jedi Academy's single player never blended into such an animation.

**Now.** Between two frames each bone turns about its joint along its arc, keeping its length (the two frames' rotations mixed as quaternions), in the three games; a whole frame is posed as before. An animation played backwards shows its own frames, from its last to its first, and the single player blends into it (the right hand 3 units in a frame at most entering that transition). The single player's skeleton is the multiplayer's code, now written once for the three games' renderers, with its blends, its exactness and its savings; its blends last the time the game asks; its torso's correction switches with the bones and fades over the blend in progress, as the multiplayer's (11.5° in a frame at most in the same scene).

**Why.** A limb does not shrink between two frames of its animation; the measure on the game's animation files found two frames far enough apart to shorten a bone by more than 1 % in 5.8 % of Jedi Academy's players' bones and 11.7 % of Jedi Outcast's (decisions 145 and 154 of [progress/step-24-collision.md](progress/step-24-collision.md)); one code for the three games (decision 129).

**Gain.** The models posed where the animation puts them between frames, in the multiplayer and the single player; the single player's skeleton exact to its code before outside the blends (1.26 million bones compared, none different) and evaluated less often (a skeleton asked again with the same inputs kept, a bone's angles' matrix kept for the same angles). The saber scenarios' damage +2.0 %, their wounds +0.8 %, their blocks -0.9 %; in games of 16 saber bots every count within its noise, the saber's damage scale kept. **Cost**: the server's tick -1.3 to +3.4 % with 16 saber bots (the two builds' fights differing); the single player's saved games of the three commits before do not load (the bones' list larger).

| fix | before | now |
|---|---|---|
| a limb turning fast between two frames, in the multiplayer | shortened (the strong attack's hand to 59 % half way) | at its length, along its arc |
| the same in the single player | stretched back along the straight mix, behind the turn (19.5° in place of 26.75° a quarter of the way through 107°) | along its arc (25.2°) |
| a blend in the single player (a strong attack's start) | the arm folding through the linear mix of each bone's matrix, a blend interrupted jumping back to the old animation's frame | the multiplayer's blends (section 57) |
| the single player's torso when the legs join its animation | the spine's correction off at once, 90 ms after the bones: 61.9° of yaw in one frame | switched with the bones, faded over the blend: 11.5° at most |
| the single player's blend into a walk or an attack | cut 10 to 20 ms after it starts (the game sets the same animation again at most frames): the legs jumping, the spine 59.2° in one frame | kept for the 100 ms the game asked |
| an animation played backwards, in the three games (the chain of the back-left attack and the left attack) | first a frame of the next animation in the file, never its own first: the right hand 26 units in one frame | its own frames: 3 units at most |
| the single player's blend into an animation played backwards | none: the data's gap (41 to 62 units) in one frame | the blend the game asks |

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| the mix of two frames | the matrices' twelve floats, linearly (`BlendBones`); the single player's `r_ghoul2unsquash` normalizing each bone's rows after | the quaternions the shorter way round, given the length the two have between them, one matrix built (`ghoul2::AnimationBetween`, `src/shared/ghoul2/skeleton.cpp`), turning about the bone's joint, whose place is mixed linearly |
| the skeleton's engine side | a copy in each of the multiplayer's two renderers, the single player's own `G2_TransformBone` | `src/shared/ghoul2/engine/G2_skeleton.cpp` and `G2_bone_list.h`, compiled by the three games' renderers; each tree's own part: `G2_BoneSmoothing`, `G2_Generate_Matrix`, `G2_Find_Bone_In_List`, `R_ModelGeneration` |
| the single player's settings | `r_ghoul2unsquash` 1, `r_ghoul2nolerp` 0, `r_ghoul2noblend` 0 | removed (their defaults' behaviour, unsquash replaced by the mix) |
| the spine's correction | the multiplayer's fade in `bg_pmove.cpp`; the single player's switch at once (`CG_G2ClientSpineAngles`), on the entity's state's animations | written once, `src/shared/qcommon/q_spine_correction.h`; the single players' on the game's animations (`ps.legsAnim`, `ps.torsoAnim`), their blend time the one their game gave the changed part's bone |
| the single player's animation set again | `G2_Set_Bone_Anim_Index` without the blend's flag: the blend in progress cut | the blend in progress kept when the animation is the one the bone plays |
| an animation played backwards | the frames from `first + numFrames` down to `first` (the server's `G_UpdateClientAnims`, the cgame's `CG_SetLerpFrameAnimation`, the single players' `PM_SetAnimFinal`); Jedi Academy's single player without a blend | from `first + numFrames - 1` down to `first - 1`, the faces' rule; the blend the game asks |

The work: [progress/step-24-collision.md](progress/step-24-collision.md) section 15.5, decisions 145, 154 to 158, 160 and 161; the scenarios' changed lines: [tools/gamestats/GOLDEN.md](tools/gamestats/GOLDEN.md) section 3.15.

</details>

### 65. The single player's blows on the bodies as the server poses them

**Before.** In Jedi Academy's and Jedi Outcast's single player, a saber blow, a shot or a missile that met a character tested a coarse copy of its body: the saber's traces, the moves' and the bots' asked for the model's last level of detail (about 476 triangles a player, where the game draws 2,800 at a fight's distance). The blade of the player, of its allies and of the bosses was a square tube that marked every triangle it met, up to 16 of them in no order of distance, each "hit" placed where the blade's line crosses the triangle's plane, sometimes thousands of units beyond the blade (24,493 units for a blade of 20): the damage counted those lengths, so that a special attack, which the game does not cap (a super-break won, a stab at a fallen enemy), dealt up to 30,883 points of health in one blow, and the body part hit came from the first of those records, often far from where the blade met the body. A shot or a missile stopped at the character's box, up to 16 units before its body, its effects turned into the body. The models were posed at the renderer's own clock, which kept the menu's time on the level's first frames after a menu had been shown.

**Now.** The body as the server poses it at its tick (since section [74](#74-the-single-players-bodies-posed-by-the-server): its newest pose; at first the bones the drawing last set), its triangles tested exactly as in the multiplayer (section 54), the blade a capsule of its radius; each blow gives the place where the blade enters the body and the place where it leaves it, the damage the blade's length between them (the special attacks 109 to 321 points a blow in the duels measured); the part hit the one the blade or the shot touches first; a shot or a missile stops on the body, its effects facing out. Each call poses the models at the time it gives; a hit's test takes the body's newest pose (section [74](#74-the-single-players-bodies-posed-by-the-server)).

**Why.** The single player tests what it draws and what the multiplayer tests, with one code for the three games (decisions 141 to 144 and 162 to 164 of [progress/step-24-collision.md](progress/step-24-collision.md)).

**Gain.** A blow hurts where it lands. In scripted duels (10 seeds a game, against the commit before), the blows the game caps: Jedi Academy's damage +14 % (its error about 16 %, within the noise), Jedi Outcast's -36 % (about 24 %), the median blow the same (21 points before, 20 now; the mean lost the false lengths), the saber's damage unscaled. **Cost**: a test of a character 12 µs before, 29 µs now in the sessions (15 and 28 in the duels), the single player's smoothed skeleton skinned at each test: about 0.03 % of the game's time; the multiplayer's tick the same (-0.8 to -0.4 %, its code moved); the single player's saved games of the commits before do not load (a record holds its fraction).

| fix | before | now |
|---|---|---|
| a blow of the player's, an ally's or a boss's saber | up to 16 triangles of the coarse copy touched by a square tube, each placed where the blade's line crosses its plane (up to 24,493 units away) | where the blade's capsule enters and leaves the body as drawn |
| a special attack (a super-break won, a stab at a fallen enemy) | up to 30,883 points of health in one blow (those lengths, uncapped) | the blade's length inside the body (109 to 321 points measured) |
| a reborn's blow, a shot | the coarse copy crossed, up to 16 crossings in the order of its surfaces | where the segment enters and leaves the body as drawn |
| where a shot or a missile stops on a character | its box, up to 16 units before the body, its effects into the body | the body, its effects facing out |
| the part a blow hits | the first of up to 16 records by distance, often a false one | the part touched first |
| the time the models are posed at | the renderer's clock: the menu's time on the level's first frames after a menu | the time each call gives; a hit's test, the body's newest pose (section 74) |
| a game module of another version (a build mixed with an older one) | the message, then the game crashing | the message, the game back to the menu |

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| the single player's test | Raven's `G2_TracePolys` (a point) and `G2_RadiusTracePolys` (a square tube), up to 16 records in the surfaces' order; the level of detail the trace asks (`useLod`: 10 for 26 of Jedi Academy's traces and 17 of Jedi Outcast's) | the library's exact sweep at LOD 0 (`G2_TRACE_LOD`), through the surfaces' trees; for `G2_COLLIDE` the nearest contact and the farthest (`ghoul2::SweepTreeFarthest`), each with its side; `G2_RETURNONHIT` the nearest |
| the engines' side of the test | the multiplayer's `src/codemp/ghoul2/G2_skin_cache.cpp` and `G2_triangle_trees.cpp`, each renderer's sweep of a surface and record | `src/shared/ghoul2/engine/G2_trace.h`, `.cpp`, `G2_skin_cache.cpp`, `G2_triangle_trees.cpp`, compiled by the three games' renderers; a smoothed skeleton skinned into storage of its size, the pose's key holding the models' generation |
| a record | `CollisionRecord_t` (the multiplayer), `CCollisionRecord` (the single player, no fraction) | `CollisionRecord_t`, `src/shared/qcommon/q_collision_record.h`, the three games' one definition with its `mFraction` |
| the single player's server's hook | the model tested up to the world's hit, the trace keeping its box's fraction and end, the first record's normal | the whole move, the nearest contact taken when nearer than what the trace had (`SV_TakeGhoul2Hit`, `src/shared/qcommon/q_g2_trace.h`) |
| `useLod` | in the game's trace (476 calls), the moves', `CG_Trace`, `SV_Trace`, `Rag_Trace`, `G2API_CollisionDetect` | removed; `G2API_CollisionDetect` out of the games' imports, which never called it |
| the interfaces' versions | `GAME_API_VERSION` 13, `REF_API_VERSION` 21 since part 4 began | 14 and 22: a module of the commits before refused |
| the Ghoul2 time | the renderer's clocks (`G2API_SetTime`, `G2API_GetTime`) replacing every call's time; the UI setting them to its own | each call's time (the games' calls that passed 0, `level.time` or `cg.time` alone given `cg.time ? cg.time : level.time`); the engine's hook `Com_Ghoul2Time`; `G2API_SetRagDoll` given one |

The work: [progress/step-24-collision.md](progress/step-24-collision.md) section 15.6, decisions 85, 141 to 144 and 162 to 164.

</details>

### 66. The single player's models' files and calls checked

**Before.** Jedi Academy's and Jedi Outcast's single player followed every number of a model's files as the file gave them (section 59 checked only the multiplayer's): a broken file from a pk3 made the game read or write outside it, a surface of more than 1,000 vertices or 2,000 triangles sent the game to the menu (`ERR_DROP`), a file named as an animation that held a mesh crashed it. A mesh's bones were compared with its animation's by three rules: the multiplayer refused more and took fewer, Jedi Academy's single player refused another count but took one of Jedi Outcast's old humanoids unbounded, Jedi Outcast's checked nothing. The calls the single player's game makes to its models took its values as they came: an index past a model's lists, an offset naming any model of the cache as an animation, a ragdoll on an instance whose first model is free. An animation that had ended without looping or freezing left its frames unset, then read when a blend started from it, as in the multiplayer before section 60.

**Now.** Each model's file is checked whole when it is read from the disk, by the multiplayer's code, now the three games' (`stormtrooper` taken for a refused character, the single player's fallback); a mesh names its animation's bones, after a humanoid of the other game's skeleton is renamed, in the three games. A fuzzer runs the single player's renderer, Jedi Academy's and Jedi Outcast's, with the calls its game makes, in sequence, with any values, under AddressSanitizer and UndefinedBehaviorSanitizer; every value is defined where it is first followed; the games' own calls give the same results as before.

**Why.** A file from outside is checked before its numbers are followed, and a module's call before its indices are (GUIDELINES.md section 6), in the three games with one code (decisions 146 to 148 and 165 to 171 of [progress/step-24-collision.md](progress/step-24-collision.md)).

**Gain.** A broken model no longer crashes or corrupts the single player; Jedi Outcast's 92 model files and Jedi Academy's 193 are all accepted (the longest check 0.32 ms, once a file); no defect left after 10 minutes of each fuzzer (558,215 and 779,768 inputs). The four sessions end as before, the multiplayer's scenarios are the same (golden: SAME). **Cost**: none measured in a game; the multiplayer's server's tick the same (16 bots, three maps: -0.4, +0.1 and -0.3 %, the same games); a ragdoll's bones' list keeps room for its skeleton's bones (53 entries a body at most).

| fix | before | now |
|---|---|---|
| a model's file from a pk3, in the single player | every offset, count and index followed as the file gives it; a surface too large sent the game to the menu | checked whole when read from the disk; a broken one refused with why, the game's fallback model |
| a mesh's bones against its animation's | three rules; a Jedi Outcast humanoid in Jedi Academy unbounded, nothing checked in Jedi Outcast (bones read past the skeleton) | one rule, the animation's bones after the renaming; a mesh made for another skeleton refused |
| more than 8 models on one instance (the single player) | the 33rd overwrote a list on the stack | the 9th refused, as a missing file |
| a model's name longer than its 64 bytes (the single player) | cut, the file of the cut name loaded | refused |
| a bolt past the bolts given to an attachment (the three games) | read out of the list | refused |
| a bolt or an added surface removed by an index past its list | read and written out of the list | refused |
| a surface's name or parent asked by a number past the model's surfaces | read past the file's tables | refused |
| an offset of a model's animation (`G2API_SetAnimIndex`) | any model of the cache taken as its animation: another skeleton, its vertices read past the bones | an animation with the mesh's bones, else refused |
| a ragdoll whose bones' list grows during its frame (the three games) | the list moved under the pointers the ragdoll holds: a write into freed memory | the list keeps room for the skeleton's bones |
| a ragdoll on an instance whose first model is free, or without a pelvis in its list (the three games) | read through a free model, or before its list | no ragdoll, or no pelvis offset |
| a ragdoll's settle frame past its animation (the three games) | read past the animation's frames | its first frame, as the other frames out of an animation |
| an angle not a number or beyond an int's range (the three games) | converted to an int, undefined in C++ | 0; every real angle the same |
| the inverse kinematics started on a model not set up (the three games) | read through a null animation | refused |
| the gore of the first model when the trace skips it (the three games) | the next model traced, which the transform had not built | the trace stops at the first model too |
| an animation ended without looping or freezing | its frames read unset by a blend starting from it | the bone animates no more: no blend from it |
| the multiplayer client's drawing of a model bolted by a link to no model of the instance | the link decoded by hand, the list read out of its models | the link decoded once, as its skeletons' construction does since section 60 |

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| The files' check | `src/codemp/ghoul2/G2_file.cpp`, the multiplayer's renderers | `src/shared/ghoul2/engine/G2_file.cpp` and `.h`, the three games' renderers, from each `RE_RegisterModels_GetDiskFile` |
| The mesh's bones | `bonesNamed > animationBones` in the multiplayer; Raven's count in Jedi Academy's single player; none in Jedi Outcast's | `G2_CheckMeshBones` in the four loaders, `G2_OLD_HUMANOID_BONES_NAMED` (53) and `G2_NEW_HUMANOID_BONES_NAMED` (72) from `OldToNewRemapTable` and `NewToOldRemapTable`, one definition in `G2_file.h` (three identical copies before) |
| The calls' checks | the multiplayer's `g2_local.h` | `src/shared/ghoul2/engine/G2_calls.h` (`G2_BoltLinkOf`, `G2_BoundAnimFrames`, `G2_IntOr`); each tree's `G2_MAX_INSTANCE_MODELS` (5, 8) and `CGhoul2Info_v::InRange` |
| The ragdoll's list | room for the skeleton's bones reserved when the list was made (`G2_Init_Bone_List`), lost by a copy; Raven's `G2_Add_Bone` can also make a second entry for a bone | `G2_RagDollSetup` reserves the list's size plus the skeleton's bones before it takes its pointers |
| The fuzzer | `ghoul2_fuzz_calls`, the dedicated server's renderer, a bone's name never null | the same with a null bone's name (the inverse kinematics' start), and `ghoul2_fuzz_calls_sp`, `ghoul2_fuzz_calls_jo` (`src/code/ghoul2/fuzz/fuzz_calls_sp.cpp`, the `windows-clang-fuzz` preset), the models from `build/ghoul2/models` and `build/ghoul2/jo/models` |

The work: [progress/step-24-collision.md](progress/step-24-collision.md) section 15.7, decisions 146 to 148 and 165 to 171.

</details>

## Q. The audit

### 67. The collision and Ghoul2 audited

**Before.** The collision's library (section 48 onwards) and Ghoul2's (sections 53 to 66) had been written step by step, each part checked by its own measures. Read again whole against the C++ Core Guidelines' text and the project's rules, they kept a few defects of the engines before them and forms the rules refuse: a sub-BSP asked by an index that names none read outside the memory; a brush of a map whose first six sides are not the axial ones had wrong bounds, and a player passed through it; the games' test of a free place counted a trace stopped a rounding before its end as stuck, in Jedi Outcast and the multiplayer and Jedi Academy's release builds alike, but not in Jedi Academy's debug build; an animation played backwards to its first frame stopped two frames short (the X-wing's and the Z-95's gears closing); the single player's visibility test through a closed door added the program's time to an `int` that overflowed; a bone the single player's game asks by name could be listed twice, what was set on the second no longer applying; the values that meant two things (-1 for "every area" or "no plane", 0 for "running", a count of 0 for "a node") were magic numbers.

**Now.** The defects fixed (table below), every behaviour the same otherwise: the multiplayer's scenarios give the same statistics (golden: SAME), the single player's sessions end as before, the replay's oracle finds no unexplained difference. The values that meant two things are explicit states (an optional, a flag, a mask), without growing the structures the traces read; the libraries' interfaces return their results where no copy follows (a pose's matrix an optional; a trace is still written where the game holds it), take records in place of numbers in a row (a vertex, a triangle, a surface in a pose), and take no two parameters of the same type side by side where one could be given for the other; clang-tidy checks the guidelines' rules it can on the eight modules that follow them, their fuzzers and their headers included (it had read no module's header on Windows), the C library's math functions refused there.

**Why.** The audit of plan step 24's part 9: each library read against the guidelines' published text section by section, each finding verified in the code before it was decided (decisions 172 to 206 of [progress/step-24-collision.md](progress/step-24-collision.md)); a change of a hot interface kept only if measured no slower.

**Gain.** The defects of the table gone. **Cost**: none measured in a game. Against the build before the audit, the virtual machines off: the server's tick with 16 bots the same (106.1 µs against 106.1 on `mp/ctf5`, 103.2 against 102.9 on `mp/ffa3`, 102.9 against 102.5 on `mp/ffa2`, the lowest of three rounds of each of three seeds, the same games), the collision's calls of the four recorded games replayed in 0.9975 to 1.0029 of their time, netcodec's benchmarks the same (within 0.3 %); a map's load 0.5 to 0.9 % longer where it has patches (its patches' grid kept in 16 bits: at 8 bytes a plane, 67.6 KB, the heap gave its pages back to the system at each load), the check of the brushes' sides about 20 µs a load. The interfaces of the last decision (decision 197) measured on their own in [progress/step-24-collision.md](progress/step-24-collision.md) section 16.3.

| fix | before | now |
|---|---|---|
| a sub-BSP's entities asked by an index naming none (a faulty game module) | read outside the memory, in OpenJK too | refused (`ERR_DROP`) |
| a brush whose first six sides are not -x, +x, -y, +y, -z, +z | bounds read from the wrong sides: traces passed through the brush | the map refused with why; the 102 maps' 427,531 brushes all have them |
| the games' test of a free place (`G_CheckInSolid`), a trace stopped within 0.99999713 of its move | stuck in Jedi Outcast, the multiplayer and Jedi Academy's release builds (`t1_surprise`'s waypoint refused at the load), free in Jedi Academy's debug build | free in the three games, the debug build's tolerance |
| a navigation point whose NPC's box starts free under a low ceiling (`kor1`'s `t195`) | refused since the drawn curved ceiling (section 61) | kept, as in the original game |
| an animation played backwards down to its frame 0 (the X-wing's and Z-95's gears closing) | stopped at frame 2, the gears' joints 2 units out | ends at frame 0, retracted |
| the single player's visibility test through a closed door (`SV_inPVS`) | the program's time added to an `int` at each test, an overflow after a few thousand | timed only with `com_speeds`, as its other branches |
| a bone asked by name with the flag to add, already listed after a freed entry (the single player) | listed twice: what was set on the second no longer applied | found, added only when missing |
| the areas' doors closed more often than opened | the counts left below 0 before the error | refused before the count changes |
| a patch with more planes than it may hold | its bevels took plane 0 and the generation went on until its end | the generation stops at the first plane refused (the patch refused either way) |
| a ragdoll or an inverse kinematics move given an end frame of `INT_MIN` (a faulty game module; the four renderers) | `endFrame - 1` computed first: a signed overflow, undefined | the frames bounded as the API bounds every call's |

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| The explicit states | -1, `INT_MIN`, 0 meaning "none" in the patches' generation, the areas' bits, the debug drawing, Ghoul2's contacts, trees, pauses and overrides' index | `std::optional` (a plane, a face's shader, a trace's time, an override's place), `KeptFacet` once a facet's planes are all found, `WriteAllAreaBits`, `Contact::held`, `TreeNode::leaves`, `OverrideFlags::AnimPaused`; `Contact` (48 bytes), `TreeNode` (24), `BoneOverride` (56) and `BlendPoses` (228) kept, `static_assert`; the grid's planes in 16 bits (33.8 KB, a map's load) |
| The interfaces | the brush's state in the trace's work; Ghoul2's vertices and triangles as floats and ints, a tree's sweep six parameters | `BrushCrossing`, the trace's work const; `SkinnedVertex`, `mdxmTriangle_t`, `SurfacePose`; `ShownLocal` returning `std::optional<Bone>`; the traces returned measured 1.7 to 1.9 % of the tick (a copy into the game's trace at each) and left written into the caller's |
| clang-tidy | the modules' headers unread on Windows (`/` alone in their filters); the fuzzers unchecked | `[/\\]`; the fuzzers under their library's checks (`fuzz/.clang-tidy`); `misc-include-cleaner` (1,091 fixes), `bugprone-easily-swappable-parameters` without implicit conversions, `bugprone-unsafe-functions` given the math functions, in the eight modules |
| The rule forms | `ClipMap` default-constructible, `new`, `shared_ptr`, a constructor assigning `*this`, `Grow` twice, magic numbers, long functions | `ClipMap` made by `Load` alone (`Loader` a class), `make_unique` through a key, `unique_ptr`, a delegating constructor, one `Grow`, named constants, `AddTriangleFacet`, `TimeAnimation` and `EvaluateBone` split, concepts on the templates, asserts on the preconditions |

The work: [progress/step-24-collision.md](progress/step-24-collision.md) section 16, decisions 172 to 206.

</details>

## R. The client's prediction

### 68. Your player predicted against the server's world

**Before.** The client shows your own player before the server confirms its moves: it runs the same movement code on your commands, from the server's newest state of your player. But the world it ran them against was not the server's: the other players and the NPCs stood where the last frame had drawn them (the prediction runs before the frame places them), 3 to 10 ms older than the drawing by the frame rate, itself behind the newest snapshot, where the server moves you against them at the tick; a door or a lift stayed where the snapshot had it for all the commands predicted, where the server moves it at each of its 20 Hz instants and carries you with it; in a saber lock your view followed the mouse until the next snapshot turned it back to the opponent; the saber styles came from a rule of the client's own; a private duel's countdown let you jump; and at a saber lock's break your player was predicted in its opponent's animation.

**Now.** The prediction runs against what the server's newest state shows, by the server's rules: the other players and NPCs where the snapshot the prediction starts from has them, with their box from it; the movers moved at each tick the predicted commands pass, your player carried by the one it stands on; in a saber lock the view turned to the opponent as the server turns it; the items touched where and when the server touches them; the saber styles by the server's own rule, now one function both sides call; a duel's countdown applied; at a lock's break each duelist its own animation; the saber spinning in the air with a jetpack pushed by the same random draw on both sides. What the client does not know stays as it was: where the others move during the round trip (nothing guessed), what the server decides (a hit, a lock's start, its push).

**Why.** What you see of your own player is what the server will compute, wherever the client has the data (plan step 33, part 1).

**Gain.** Measured with `predictmiss` on scripted sessions with bots on a local server, 25 ms each way, each change against the code before it on the same ticks (a second prediction with the change, a measuring tool since removed): see the table; the rows of a lock's break, the saber styles, a duel's countdown and the spin with a jetpack come from reading the code, which no session reached. **Cost**: none in the bytes; the prediction's world built once per frame from the snapshot.

| fix | before | now |
|---|---|---|
| contact with the other players, the error of what you saw (the first prediction of a tick) | up to 11.9 units (125 frames per second), 10.7 (100), 7.2 (333), 14.7 (125, 50 ms each way) | 3.1, 6.3, 5.0, 12.8 |
| standing on a lift that starts or stops while predicted | 5 units off for a few ticks, the lift's move before the server's | none |
| your view in a saber lock | off at 29 ticks a minute of locks, the mouse's | 7 |
| a saber lock's course | 10 to 20 ticks a minute with your animation or place off, 856 in one session | 4 to 5 |
| a lock's break between a single saber and two sabers or a staff | your player in the opponent's losing or winning animation | your own |
| the saber styles before each predicted move | a staff's base for any saber half switched off, two sabers too | the server's rule |
| a private duel's countdown | a jump predicted, refused by the server | none |
| the saber spinning in the air with a jetpack | a random push on each side, different | the same |

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| the entities the prediction clips | the drawn list (`cg_solidEntities`, the next snapshot's entities with the drawn one's states), boxes at `lerpOrigin` | `CG_BuildPredictSolids`: the entities of the snapshot the prediction starts from, each by its state there (a player or an NPC at `pos.trBase`, another box at its trajectory at `cg.physicsTime`, a brush model's trajectories), the local player and the map's permanent entities as before; the other traces keep the drawn world |
| the movers during the prediction | at the instant of the snapshot it starts from (`cg.physicsTime`) for every command | `CG_PredictMoverTick`: after the command of each tick, moved to it and the player standing on one carried (`G_MoverPush`); the drawing by the trajectory predicted against and the drawn one (`CG_PredictedToDrawn`), the local player's last two ticks brought to one instant before they are interpolated |
| the other players' states the movement code reads (`cgSendPS`) | the drawn states, into which the prediction wrote back what it changed, read again by the next frame | the snapshot's states at each frame; only what the prediction changes written into the drawn states |
| the saber lock's view | the view set from the drawn snapshot and the opponent's drawn place while the lock lasts past the command's time; replaced by the movement code's view update | `SetClientViewAngle`'s rule: the view and `delta_angles`, from the places in the snapshot, while the lock lasts past the server's logic clock (`level.time`, the last instant before the tick) |
| the items | their drawn state at the drawing time (`cg.time`) | their state in the snapshot at the logic clock (`G_TouchTriggers`) |
| the saber styles | the client's rule in `CG_PreparePmove` | `BG_SaberStyleForSabers` (`src/codemp/game/bg_saberLoad.cpp`), the server's code moved out of `ClientThink_real` |
| a lock's break (`PM_SaberLockResultAnim`) | the cgame set both duelists' animations on the local player | each its own, the opponent's in the cgame's copy of its state |
| the jetpack's spin | `Q_irand` of each module's stream | `PM_irand_timesync` (seeded by the command's time) |
| the movement code's model | the local player's always | none for a model that is not a humanoid, as the server |

The work: [progress/step-33-prediction.md](progress/step-33-prediction.md) section 8, decisions 7 and 12 to 20.

</details>

### 69. The other players drawn as the server poses them

**Before.** The server judges a saber's hits on each player's model as it poses it at each tick; the client drew the same players with its own rules: an animation started at the first frame that drew it, 0 to 8 ms after the server's tick by the frame's phase; the legs' yaw and the torso's pitch swung by the frame's length from the client's own last pose; a torso joining the legs' run taken up at the legs' frame where the server restarted it, the speeds of rage, force speed and the saber's transitions each side its own. So the blades you saw were not the server's: at 125 frames per second, 4.3 units off at the tip on average and 54 in one frame of a hundred (`mp/duel1`), different again at another frame rate.

**Now.** One function poses the models' animations for both sides (`BG_G2UpdateAnims`), each change started at the server's tick, which the snapshot that first shows it gives; the legs' and the torso's turns swung at each snapshot's tick by the server's rule and drawn between the two ticks; a half taking up the other's frame only when the other already plays the animation and goes on with it, on the server too; the speeds of the movement code's timers on both sides. A head turned to a target looks where the server turns it: the target where this frame draws it, and you where the server has you at that time, not where your prediction has you.

**Why.** What you see of another player is what the server judges, at every frame rate (plan step 33, part 4).

**Gain.** Measured by `posetruth` and `posedrawn` (the server's pose and the drawn one at the same times), 25 ms each way, 125 frames per second, 40 s of bots, the same demo played at 10, 8, 7 and 3 ms a frame for the frame rates. **Cost**: none in the bytes; the client keeps each player's change ticks.

| fix | before | now |
|---|---|---|
| a blade's tip as drawn against the server's (`mp/duel1`, mean, p99) | 4.3, 54 units | 1.8, 9 |
| the same, `mp/ffa3` (players coming into view: their animations' start not sent, plan step 13) | 3.9, 50 | 2.5, 36 |
| the same at 10, 8, 7 and 3 ms a frame (mean; a demo played again, before section 70's changes) | 3.9, 4.6, 4.6, 4.3 | 1.7, 1.7, 1.8, 1.7 |
| the legs' yaw (p99) | 7.5 to 10 degrees | 0.001 |
| a torso joining the run after a swing (`BOTH_RUN2`) | 1,126 of 3,075 frames off, 2.6 frames on average | on the legs' frame |
| a wall run's flip ending | frozen on its last frame for its whole length | played |
| the fast and strong styles' transitions | the legs on the client 1.5 times as fast as on the server (fast), 0.75 times (strong) | the same speed |
| the client with a broken arm on a humanoid | its animations set again at every frame | once |
| a head turned to you (the yaw: a bot's mean; an NPC's mean, p99) | 3.9; 2.1, 21 degrees off | 0.000; 0.06, 1.2 |
| a dying player's blade (62 deaths) | drawn 1 to 4 frames in the first pose of the fall, up to 113 units from where the server last traced it, then gone | gone from the fall's first frame, as on the server, which neither traces nor places a dead player's blade |

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| the bones' animations | the server's `G_UpdateClientAnims` and the cgame's `CG_SetLerpFrameAnimation`, each its own rules | `BG_G2UpdateAnims` (`bg_panimate.cpp`), called by both with the change's time: on the client the snapshot's (`legsAnimTime`, `torsoAnimTime`, `animSpeedTime`, `forceFrameTime`, `cg_snapshot.cpp`) |
| the swings | `BG_G2PlayerAngles` by `cg.frametime` on the client | `BG_G2PlayerSwingTo` at each snapshot's tick, its state kept per entity, the frame drawn between two ticks |
| the client's reads of a bone's frame | at Ghoul2's clock whatever time was given | at the time given (`cl_cgameapi.cpp`) |
| a saber lock's frame | set again by the server at every tick with its blend (cut after a tick) | set when it changes, the halves set again after it |
| the broken arm's bones | two disabled copies | one in the shared function, disabled, compiling |
| a mounted gun's head | turned by the last legs' turn computed, another player's | by none |
| `cg_debugAnim` | the legs' animation printed as the torso's | right |
| a look target's place | its `lerpOrigin` as the drawing order left it; you at your prediction | `CG_LookTargetOrigin`: at this frame's time; you from your snapshots |
| a dead player's blade | a retraction begun while the death's snapshot holds the saber (`player_die`'s `s.weapon` rebuilt from the player state by `ClientEndFrame`), cut by the next snapshot | its length 0 at once (`CG_Player`); measured by [`death_cmp.py`](tools/predict/death_cmp.py) |

The work: [progress/step-33-prediction.md](progress/step-33-prediction.md) section 9, decisions 21 to 28, 31 to 33, 38; a dying player's blade: section 11, decision 49.

</details>

### 70. The saber's hits at each tick, the blends from the pose they leave

**Before.** The server traces each blade along its path at each tick between two 20 Hz instants, but it tested every piece of that path against the bodies where they stood at the instant, up to 40 ms after the piece: a blade swept through empty air where a running player would be later counted as a hit, a blade that crossed a player where it was missed. Every animation change with a blend started from a frame mirrored within its frame (Raven's code, in the three games), so that the model and its blade jumped by up to a frame (100 units at a swing that bounces) before blending. A saber lock's blend started a tick after the lock was decided; the thrown saber was traced 50 ms ahead of where it was; an NPC was posed before it moved in the tick.

**Now.** Each tick of a blade's path meets the bodies as they were at that tick: their places, angles and poses kept for the ticks between two instants, near a blade only, the bodies moved there for the pieces of path that may meet them. A blend starts from the pose it leaves. A lock's blend starts at the tick that decided it, the thrown saber is traced where it is, the NPCs move before they are posed. Ghoul2's test of a body skins only the surfaces a sweep may reach, bounded by their bones before.

**Why.** Every hit judged on what happened at its tick in the server's world, the same for every player whatever their ping (no rewind to what anyone saw); the models' animations without a jump (plan step 33, part 4).

**Gain.** See the table: the paired comparison traced both rules on the same pieces of path (16 bots, 60 s, seed 5); the free games of 16 saber bots (3 maps, 10 seeds, 3 minutes) against the code without the change. **Cost**: the server's tick, 16 bots, against the commit before part 4: `mp/ffa3` 101.8 to 117.4 µs (+15.3 %), `mp/ctf5` 107.3 to 121.3 (+13.0 %), `mp/ffa2` 103.5 to 110.3 (+6.6 %), of which the lazy skinning saves 4 to 5 %; the server's memory 45 to 59 MB (the poses kept); none in the bytes.

| fix | before | now |
|---|---|---|
| a blade meeting a body (`mp/ffa3` and `mp/duel1`, 1,392 and 2,366 contacts) | 92 and 197 hits where the body would be later, 91 and 184 contacts missed where it was | each at its tick |
| the balance (wounds, damage, deaths a minute) | 268.1, 4,599, 29.5 | 270.2, 4,644, 30.2 |
| a blade at a change of animation (the jump across a change, p99, largest) | 16.5, 94.6 units (the server's poses) | 5.3, 10.3 |
| a saber lock's start, the drawn blade against the server's | 50 to 105 units off at its first frame | 0 to 4 |
| the thrown saber | traced 20 to 25 units ahead along its flight, 40 degrees ahead in its spin | where it is |
| an NPC's pose | a tick behind its snapshot (the drawn NPC fitting best 10 ms later) | its tick |
| Ghoul2's test of the bodies | every surface skinned, 93 % never reached by a sweep | the reached ones; the server's tick -4.0 to -4.9 % |

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| a sub-step's bodies | at the instant | `WP_RewindBodies`: those whose box meets the sub-step's sweep, at its tick or at the instant, moved to their place and pose of the tick (a copy of the Ghoul2 instance with its skeleton kept at each tick when another's blade is near, `G2API_CopyGhoul2Pose`, `G2_CopyPose`), one without a pose then taken out; the Ghoul2 test at the time the body was posed at (`SV_G2API_CollisionDetect` takes the time given) |
| the merged sub-steps (decision 111 of plan step 24) | merged where the path is straight | the same, split back into their ticks where a body may meet them |
| a blend's source frame | `AnimationBetween(int(blendFrame), fraction, blendOldFrame)`: the fraction on the earlier frame | the fraction on the following frame, as the animation's own frames (`skeleton.cpp`, the three games); `test/ghoul2` checks a blend's first pose |
| a lock's start | the bones set at the next pose with its time | `saberLockStartTick`: from the tick that decided it; `SV_G2API_SetBoneAnim` takes the time given, `GAME_API_VERSION` 8 |
| the thrown saber | `level.tickTime + 50` | `level.tickTime` |
| the NPCs' thinks | in the entities' loop, after the poses | a pass before the poses (`G_RunFrame`) |
| the skinning for the traces | every surface at once | `G2_PrepareTraceSurface`: a surface bounded by its bones' boxes moved by their matrices (`ghoul2::BoxVerticesByBone`, `ghoul2::BoundSurfaceByBones`), skinned by `G2_SweepSurface` at the first sweep that may reach that bound; the gore and the surfaces whose weights are not convex at once; `test/ghoul2` checks the bound holds every vertex; `REF_API_VERSION` 16 |

The golden: [tools/gamestats/GOLDEN.md](tools/gamestats/GOLDEN.md) sections 3.16 to 3.20. The work: [progress/step-33-prediction.md](progress/step-33-prediction.md) section 9, decisions 22, 26, 27, 34 to 37, 39 to 41.

</details>

### 71. The doors, lifts, missiles and objects where the server has them

**Before.** OpenJK moves the doors, the lifts, the missiles and the dropped objects at each server frame, 50 ms apart at the base game's 20 Hz (25 at its default 40), while the client draws them on their trajectories at the frame's time: between two server frames a lift is drawn up to a frame of its move from where the server has it, a missile up to a frame of its flight ahead of where the server tests it. A missile is drawn on past the wall or the body it hits until the snapshot of its explosion comes, and past a saber that deflects it, then jumps back. A missile whose step starts inside a player's box and touches the model on its path hits the box where it starts, the model's place not taken. A player a lift carries is posed, its blade traced and its body tested before the lift's push of the frame: 5 units below where every client sees it on `mp/ffa3`'s lift going up, 5 above going down.

**Now.** The server moves the doors, the lifts, the missiles and the objects at each tick, 100 times a second; what the game decides about them (a door that opens, a missile's think, an object at rest) stays on its 20 Hz instants. Drawn on their trajectories, they are at most a tick from where the server has them. A missile is drawn stopped at the first wall or door its path meets, where the server's next step stops it; a missile's step that starts inside a player's box hits where it touches the model. The other players' legs and torso turn by a step for each tick of a lost snapshot, as the server turns them. The doors and lifts move before the players are posed: a player on a lift is posed and its hits traced where everyone sees it.

**Why.** What you see of the world is where the server tests it, and a missile hits the model where it touches it (plan step 33, part 3).

**Gain.** Measured by `enttruth` and `entdrawn` (the server's entities at each tick and the drawn ones at the same times), 25 ms each way, 125 frames per second, 40 s of bots, a scripted player shooting and a scenario's shots. **Cost**: the server's tick, 16 saber bots, against the code before the part: `mp/ffa3` 116.9 to 119.1 µs (+1.9 %), `mp/ctf5` 121.3 to 124.9 (+3.0 %), `mp/ffa2` 109.7 to 112.7 (+2.7 %), the doors and the lift of `mp/ffa3` +3.2 % alone; the movers moved before the poses within the tick's spread (-0.8 to +0.5 %); none in the bytes.

| fix | before | now |
|---|---|---|
| a lift at 500 units a second, drawn against the server's place (mean, largest) | 11.2, 24 units (this branch's first rule) | 1.8, 4 |
| a player a lift carries at 500 units a second, the server's pose against where everyone sees it (a scenario's 40 s) | 5 units off at 125 ticks | where it is seen |
| a blaster bolt (mean, p99) | 48, 110 units | 9.1, 18 |
| a rocket (mean, p99) | 18.7, 43 units | 3.6, 7.2 |
| a rocket drawn past a wall (mean, largest) | 21, 38 units, 35 rockets of 37 | 2.6, 5.4, 11 of 31 |
| a blaster bolt drawn into a body (a scenario's 58 hits) | 55 units on average, 76 at most, every bolt | 0.8, 19 bolts of 58 |
| a missile starting its step inside a player's box | hits the box where it starts | hits the model where it touches it (6 scenarios at 20 Hz, the same hits, 11 points of damage less in 3,207) |
| the other players' turns across a lost snapshot (5 % of loss, frames with the torso's pitch off by more than 0.2 degree) | 302 and 544 | 239 and 448 |
| a missile's trail at its first frames (the blaster's line runs 90 units behind the bolt: a bolt drawn before it flew so far) | behind the shot's start, through the shooter's head or back, in 12 of 20 shots on a server on the machine (0 of 20 before the missiles moved at each tick, the bolt first drawn after 50 ms) | cut at the shot's start: from the muzzle, after a bounce from the wall |
| a dropped saber or a limb | 492 to 770 bounces a game | 183 to 281: comes to rest sooner |
| the balance with every weapon (deaths a minute, 30 games of 16 bots; the missiles at each tick against them at 20 Hz) | 29.1 | 29.4 (± 0.8) |

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| the movers | `G_RunMover` on the instants (`G_GRID20_STEP`), `G_MoverTeam` at `level.time` | `G_MoverTeam` at each tick at `level.tickTime`, a blocked mover backed up by a tick (`level.previousTickTime`); `blocked`, `reached` and the think on the instants; the cgame's `CG_MoverTime` and `CG_CarryWithMover` removed, the prediction moving them at each tick (`CG_PredictMoverTick`) |
| the movers' place in the frame | `G_RunMover` in the entities' loop, after the poses (`WP_SaberPose`) and the players' saber traces | a pass before the poses, after the NPCs' thinks (`G_RunFrame`); a mover that comes during the frame moves in the loop |
| the missiles and the items | `G_RunMissile` and `G_RunItem` on the instants at `level.time` | at each tick at `level.tickTime`; the bounces (`G_BounceMissile`, `G_BounceItem`), the deflections (`G_ReflectMissile`, `G_DeflectMissile`), a limb at rest and an item falling off an edge start their trajectories again at the tick; the thinks on the instants |
| a missile's trace that starts in a box | `startsolid`: a second trace without the model's test, the hit at the start | the model's contact when the trace touches the model of the entity it tests (`G_RunMissile`) |
| a drawn missile | its trajectory at the frame's time | `CG_MissileStop`: a point traced from the server's place at the snapshot's tick against the world and the movers; the missile's box with plan step 13 (decision 48) |
| a lost snapshot's swings | one step of 20 ms | a step for each tick of the gap (`CG_SetNextSnap`); `SWING_RESTART_MSEC` in `bg_public.h` |
| a missile's effect | the effect file's lines and tails wherever they reach | cut at the missile's start, its trajectory's base (`FX_PlayMissileEffectID`, a cgame import: `CGAME_API_VERSION` 16; `CFxScheduler::PlayMissileEffect`); the single players' effects systems too (`CFxMissileStart` around `CG_Missile`) |
| the measuring tools | | `enttruth` (`g_main.cpp`), `entdrawn` (`cg_ents.cpp`), [`ent_cmp.py`](tools/predict/ent_cmp.py), `net_losssim` (`net_chan.cpp`), the session script's `WEAPONS=1`, `MOVES=shoot` and `MOVES=watch` |

The golden: [tools/gamestats/GOLDEN.md](tools/gamestats/GOLDEN.md) sections 3.21 and 3.22. The work: [progress/step-33-prediction.md](progress/step-33-prediction.md) section 10, decisions 42 to 48; a player a mover pushes: section 13, decision 62; the trail: section 19, decisions 147 and 148.

</details>

### 72. Your vehicle predicted as the server moves it

**Before.** The client predicts the vehicle you pilot from its last snapshot, but the vehicle keeps a state of its own that the server does not send (the time of its last impact, its turbo's time, its flags) and the client did not put back when it played its ticks again: after a wall, at a turbo or a hard brake, it predicted another move than the server's, which the next snapshot corrected (up to 45 units on a swoop). The server timed a turbo by its own clock, the client by the command's. On a walking AT-ST or a running tauntaun you sit on the vehicle's skeleton: the client evaluated it at the frame's clock with the walk started at another time, the server at the tick that ran your command, so your view was 16 units from where the server had you at every tick on a walking AT-ST. A fighter's gravity on a planet was computed by the server only.

**Now.** Before each prediction the client puts back the vehicle's own state of the snapshot's tick; both sides time the turbo by the command; the vehicle's and its rider's animations are computed in the prediction as the server computes them, the vehicle's skeleton posed at each predicted tick, and you are placed on it at your command's time on both sides; a fighter's gravity follows the same rule on both sides; the vehicle reads the same command on both sides.

**Why.** What you see from a vehicle is where the server has you (plan step 33, part 2).

**Gain.** Measured by `predictmiss` (the vehicle you pilot and you against the server's at each tick), 25 ms each way, 125 frames per second, 40 s on a steered track. **Cost**: the server's tick within its spread (16 saber bots, no vehicle: `mp/ffa3` +0.3 %, `mp/ctf5` +0.6 %, `mp/ffa2` -0.1 %); none in the bytes; the client keeps a copy of the vehicle's state for each predicted tick.

| fix | before | now |
|---|---|---|
| a swoop's prediction after hitting a wall | 153 ticks off in 40 s, 35 units at most | none |
| a swoop's turbo starting | 45 units off | none |
| a swoop's turbo ending, 20 ms of jitter | up to 6.5 units off, even a tick from the server's state | none |
| a swoop's hard brake (the slide brake) | 5.5 units off | none |
| a tauntaun's turbo | 8.3 units off | none |
| your place on a walking AT-ST (mean, largest) | 15.8, 25.2 units | 0.77, 2.8 |
| your place on a running tauntaun (mean, largest) | 2.4, 13.1 units | 0.42, 4.1 |
| a fighter's gravity over a planet | wrong at 95 of 309 ticks of flight | right (1 tick at the take-off) |

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| the vehicle's own state (`Vehicle_t`: `m_iHitDebounce`, `m_iTurboTime`, `m_ulFlags`...) | left as the last prediction left it | kept at each predicted tick, the snapshot's tick's put back (`CG_KeepVehicle`, `CG_PutBackVehicle`); sent with plan step 13 |
| the turbo's clock (`ProcessMoveCommands`, `ProcessOrientCommands` of the speeders, the fighters, the animals; the animal's turbo animation) | the server's `level.time` | the command's time on both sides |
| the vehicle's animations | `AnimateVehicle` and `AnimateRiders` on the server only | shared for the walkers and the animals, run in the prediction of the piloted vehicle |
| the piloted vehicle's skeleton | posed by the drawing once a frame, its changes dated by the snapshots' transition, which compared two states already holding them | posed at each predicted tick from the state before it (`CG_PoseVehicleTick`), its changes dated by the snapshots the prediction starts from (`CG_PilotedVehicleAnimTimes`) |
| the rider's place | the driver bolt at the server's tick, the client's frame | at the command's time: `AttachRiders` given the time, the server's `G2API_GetBoltMatrixAtTime` (a game import, `GAME_API_VERSION` 9) |
| the client's bolts (`CL_G2API_GetBoltMatrix`) | at the frame's Ghoul2 clock whatever time asked | at the time asked (a rider, the movement code's feet on a slope); the drawing asks the frame's time, unchanged |
| a fighter's gravity | the server's rule, the client 0 | the rule on both sides (`FighterNPC.cpp`); a fighter in space taken as over a planet by the client until plan step 13 sends `inSpaceIndex` |
| the vehicle's command | the server's without the strafe and the jump, the attack buttons only; the client's whole | `BG_VehicleMoveCmd` on both sides |
| `posetruth` | a vehicle's view angles | its orientation (`vehOrientation`) |
| the measuring tools | | `predictmiss`'s vehicle lines (`vtick`), the session script's `MOVES=ride` and `SETUP`'s `wait`, `cg_testOrbit`, `probeopen` (`TMP33`), [`vehicle_miss_runs.py`](tools/predict/vehicle_miss_runs.py), [`ent_pose.py`](tools/predict/ent_pose.py), [`big_movers.py`](tools/collision/big_movers.py) |

The golden: [tools/gamestats/GOLDEN.md](tools/gamestats/GOLDEN.md) section 3.23. The work: [progress/step-33-prediction.md](progress/step-33-prediction.md) section 12, decisions 51 to 61.

</details>

### 73. Your player in the single player drawn when its command runs

**Before.** In Jedi Academy's and Jedi Outcast's single player the game and the drawing run in one process, yet the drawing showed your player as a client of a distant server does: between two snapshots of the 20 Hz server, then smoothed, the command made with the last frame's clock and run at the next frame, so that your player moved on the screen 59 to 66 ms after your key; your events (a shot's sound, a footstep) at each snapshot; on a plat, the smoothing put you up to 21 units off it; riding a vehicle or held by a monster, your view stayed at your server place while the carrier was drawn between two ticks (a ridden swoop 15.6 units off on average, 45 at most). A shot of yours was heard at once but its projectile seen 62 to 100 ms later (up to 400 ms under the force speed), launched by the server 5 to 41 ms after your command (the server's frame's time, not the command's), its first frame 115 to 133 units from the muzzle, and at a wall it jumped some 80 units in one frame, 35 ms early. Jedi Outcast played each of your events twice, in the same frame, and skipped them during the force speed.

**Now.** Your player is drawn as the game holds it after your newest command, which is made at the frame's clock and run before the frame is drawn: 0 ms after your key. Your events and view changes come from the game's state at each frame, once each, in the two games, the force speed included; on a moving plat, a ridden vehicle or in a monster's grip, your view moves as far as the drawn carrier is from the server's, so that you stay on it as it is drawn. Your shot is launched at your command's time and drawn from the game's state from its launch: its sound, its flash and its projectile in the same frame, the projectile at the muzzle, its trail never behind it, and it reaches a wall when the drawn world does, on the same flight its snapshot then brings. The client's prediction of the single player, which never ran (its loop behind `if (1)`), is removed.

**Why.** In the single player the game is there: what you see of your own player and of its shots is what the game holds, at the time it holds it (plan step 33, part 6 and its end).

**Gain.** Measured on scripted sessions of the two games (100 to 333 frames per second; the shots at 125, 24 blaster shots on `mp/duel1` and `duel_pit` loaded in the single player, with and without the force speed). **Cost**: none measured in the drawing; the shots' trail cut in the effects system (section [71](#71-the-doors-lifts-missiles-and-objects-where-the-server-has-them)).

| fix | before | now |
|---|---|---|
| your player on the screen after your key | 59 to 66 ms | 0 ms (one frame at p95) |
| your height above `t2_dpred`'s moving plat (mean, p95, largest) | 1.03, 4.05, 21.27 units | 0.02, 0.00, 0.00 |
| your view on a ridden swoop, off the drawn swoop (mean, largest) | 15.58, 45.25 units | 0.00, 0.00 |
| your view in a sand creature's grip (mean, largest) | 0.02, 12.52 units | 0, 0 |
| your view in a moving rancor's grip (`mp/siege_desert`, 2,292 frames) | not measured | 0.00 on average, 3.01 at most |
| your shot's projectile after its sound | 62 to 100 ms (248 to 400 under the force speed at its level 3) | 0 ms |
| your shot's launch on the server | 5 to 41 ms after your command | at your command |
| your shot's first frame | 115 to 133 units from the muzzle | at the muzzle |
| your shot at a wall | a jump of 78 to 91 units in one frame, 35 ms early | at its speed to the wall, every step |
| Jedi Outcast: your events | each twice in the same frame | once |
| Jedi Outcast: your events during the force speed | skipped | played (a session: 71 shots, 7 footsteps and 2 steps in the slow motion) |

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| the local player drawn | between two snapshots, then smoothed (`cg_smoothPlayerPos`, `cg_smoothPlayerPlat`, `cg_smoothPlayerPlatAccel`) | the game's player state after the newest command (`CG_PredictPlayerState`, one file for the two games: `src/code/cgame/cg_predict.cpp`), the view angles of the newest command; the three settings removed |
| on a mover, a ridden vehicle, in a monster's grip | the smoothing, a push along the mover | moved as far as the drawn carrier is from the server's (`CG_PlayerCarrierOffset`, each game's own part) |
| the command | made with the last frame's clock, run at the next frame | made at the frame's clock, run before the frame is drawn (`CL_Frame`) |
| the player's events | at each snapshot (`CG_TransitionSnapshot`); Jedi Outcast's again from its entity (the game copies its newest event there: `ClientThink_real`), Jedi Academy's not (`CG_TransitionEntity`) | at each frame from the game's state; entity 0's events left out in the two games |
| the player's animations | started at the last frame's time | at its command's time (`CG_AnimationStartTime`) |
| a missile's launch | the server's clock (`level.time`, the last 20 Hz frame) | the player's shot at its command's time when that command ran in the server's last two frames (`G_LaunchMissile`, `FireWeapon`'s scope: `CreateMissile`, the thermal detonator, the trip mine); its first trace from the launch (`launchedAtCommand`, the bounces' and impacts' time) |
| the player's missiles not in a snapshot yet | not drawn | drawn from the game's state (`CG_AddPlayerMissiles`), a missile before its launch at its start |
| a missile the game stopped or turned ahead of the drawn world | drawn from the game's state: at the wall at once | along the flight as drawn up to the place of the change (`CG_MissileFlightBeforeChange`) |
| the dead prediction | the `Pmove` loop behind `if (1)`, `CG_TouchTriggerPrediction`, `CG_TouchItem`, `cg.predictedError` and `cg_errorDecay`, `cg.hyperspace` | removed |
| Jedi Outcast's `CG_SetClientViewAngles` | its own | Jedi Academy's, the two games' one function |

The work: [progress/step-33-prediction.md](progress/step-33-prediction.md) sections 17 and 19, decisions 73, 74, 77, 78, 117, 120, 133, 144, 146, 150 and 151.

</details>

### 74. The single player's bodies posed by the server

**Before.** The single player's server judged the blows and the shots with what the drawing had left in its state: the cgame wrote each drawn blade, muzzle and body point (the eyes, the hands, the feet) into the game at each frame, so that a tick traced a blade drawn 56 ms before (60 at most) and a shot left a muzzle as old; the Ghoul2 test of a hit read the bones last drawn, an NPC hit before its think up to 36.5 units from where the server had it; the bodies' turns (the legs, the look, a droid's head, the AT-ST's legs) moved by the drawn frame's length, other turns at another frame rate, and slower in the real time under the force speed; a rider's, a rancor's or a wampa's victim's place was the drawn bolt's, up to 19.5 units off the server's, and the sand creature's victim was placed by the drawing alone; the AT-ST's gun that fired was the drawn frame's parity; Jedi Academy's cinematics could evaluate an animation in the wrong file (a kneeling student drawn stretched flat in `academy1`'s opening).

**Now.** The server poses each body at its tick, your player at each of its commands, by the game's own rules, and the drawing shows the bodies between two poses: the blades, the muzzles and the body's points are the pose's, at the time a tick or a shot uses them; the Ghoul2 test of a hit takes the body's newest pose; the turns are made by time, at the look they had at 85 frames per second (Raven's frame cap), the same at every frame rate and in real time under the force speed; the server places the riders and the held bodies itself, the sand creature's victim at the bolt of its mouth; the AT-ST switches its guns at each shot; a model's animation file change sets it up again. The animations keep their start on Raven's clock (plan step 36).

**Why.** The single player's server judges what it computes itself, at the time it judges it, as the multiplayer's does (plan step 33, part 6 and its audit).

**Gain.** Measured on the two games' scripted sessions at 125 frames per second, and their saber fights in the arenas (`mp/duel1`, `duel_pit`) on ten seeds a build. **Cost**: the single player's tick +69 µs with seven bodies (+39 in Jedi Outcast), the drawing 18 µs a frame lighter; a stab down lands about 4 times on a reborn instead of 7 to 8 (the body tested where it is drawn, its scale included).

| fix | before | now |
|---|---|---|
| the blades a tick traces | the drawing's, 56 ms old (60 at most) | the pose's, 0 ms, the player and the NPCs |
| the muzzle a shot leaves | the drawing's, 56 to 59 ms old | the pose's, 0 ms (in the first person view the drawn barrel: one frame) |
| an NPC hit before its think | its bones as last drawn, up to 36.5 units off | its newest pose |
| a strafe's swing to 54 degrees | by the frame's length | 140 to 141 ms at 85, 100 and 333 frames per second |
| the same swing at `timescale 0.5` (the force speed) | 264 real ms | 136 |
| the rancor's victim's place (`mp/siege_desert`, largest) | 19.5 units off the server's | the server's, 7.1 (the mouth's own motion) |
| the sand creature's victim (`t1_danger`) | placed by the drawing alone | placed by the server at each command |
| the AT-ST's main gun that fires | the drawn frame's parity | switched at each shot |
| `academy1`'s opening cinematic | a kneeling student stretched flat on the floor | kneeling |

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| the bodies' pose | the drawing's, written into the game (`CG_Player`) | the server's: `G_PoseBodies` at each tick's end, `G_PosePlayer` after each command, `G_PoseMoved` after a move and before its events (`src/code/game/g_pose.cpp`, the two games' one file); `CG_PoseBody`, `CG_PoseDrawn` and `CG_BodyPoints` once in `src/code/cgame/cg_pose.cpp` |
| the turns | at each drawn frame (`cg.frameInterpolation`, per-frame caps) | by time at the look of 85 frames per second (`src/code/game/bg_turn.h`: `BG_TurnFraction`, `BG_TurnLimit`, `BG_TurnCapped`), by the real time under a timescale |
| the Ghoul2 test of the hits | the bones last set on the model, the last frame's Ghoul2 time | the newest pose's bones, its animations' time, its angles and its scaled model's raise (`game_export_t::PoseForHitTest`, `G_PoseForHitTest`) |
| a test while a frame is drawn | left its bones on the drawn model | the drawn bones set back before the scene (`G_PoseFrameStart`, `G_PoseFrameRender`) |
| the blade's length | grown by the drawing | by the pose at each tick, drawn between two poses |
| a Ghoul2 model's pointers | looked up by its name at each call | kept while the renderer's models stay the same, set up again when its animation file changes (`G2_SetupModelPointers`, `R_ModelGeneration`) |
| the held bodies | the drawn bolt (`CG_Player`) | `AttachRiders`, `G_HeldByMonster`, `G_HeldBySandCreature` |
| the measuring tools | | `posetruth` and `posedrawn` in the multiplayer's lines, `pose_cmp.py --tick 50`, `sp_cmp.py`, `sp_session.sh` ([tools/predict](tools/predict/)) |

The work: [progress/step-33-prediction.md](progress/step-33-prediction.md) sections 17 and 18, decisions 75 and 80 to 128.

</details>

## S. Ghoul2 written once

### 75. Ghoul2's results the same at every run

**Before.** The animated models' code (Ghoul2) gave results that changed from one run to the next or from one build to another: the multiplayer's saber kept a body's past poses while its model's address stayed the same, which the memory gives to the next model once one is freed; a model bolted to another was posed again only when itself changed; several values were read from memory nothing had written.

**Now.** A digest of every Ghoul2 call's results and of every vertex drawn, bit for bit, checks the three games at each change (the scenarios, the single player's sessions, a multiplayer demo, the fuzzers), and the defects it found are fixed: the results are the same at every run, with the memory filled with zeros or with a pattern.

**Why.** Plan step 34 writes the three games' Ghoul2 code once; a digest stable to the bit is what shows each part changes nothing it does not mean to (plan step 34, part 1).

**Gain.** Between two runs of the scenarios, 18 of the 424 digests changed, none now; the fuzzers' inputs whose results changed with the memory's content: 82 of the single player's and 14 of Jedi Outcast's (the multiplayer's from one run to another), none now. **Cost**: the server's tick the same within the measure's noise (Windows, clang, 16 bots, the same games played: `mp/ffa3` 118.1 to 119.0 µs, `mp/ctf5` 125.8 to 125.6, `mp/ffa2` 113.4 to 113.2), the digest costing nothing while `r_ghoul2Digest` is 0.

| fix | before | now |
|---|---|---|
| a body's past poses for the multiplayer's saber | kept up to 50 ms after the body's model was freed and another made at the same address (a model or a team changed): a blow tested on the old model's pose | the body's model known by its handle, never given to another: the old poses dropped |
| a model bolted to another, read after its parent changed at the same instant (the three games) | the parent's pose of before: a saber bolted to a hand followed the hand before its change | the chain of models it is bolted to read: the pose of now |
| an animation call (the three games) | could set a bone's ragdoll or angles flags without what they need | sets the animation's flags only; an angles call the angles' flags only |
| a trace with no map loaded (the single player, Jedi Outcast) | `allsolid`, `startsolid`, the entity, the plane and the flags what the memory held | zero, as in the multiplayer |
| a bone's angles turned about an orientation that is not an axis | the matrix's angles what the memory held | the call refused |
| a bone override added (the ragdoll's and the inverse kinematics' fields) | about 60 fields what the memory held | zero |
| the ragdoll's parameters of a held body (the single player) | the settle frame and the ground what the memory held | known values: frame 0, no ground |

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| the digest | | `src/shared/ghoul2/engine/G2_digest.h` and `G2_digest_fuzz.h`: every call's results and the vertices drawn folded into a 64-bit FNV-1a hash when `r_ghoul2Digest` (a cheat) is set before the renderer loads, printed by `g2digest`; the fuzzers' `GHOUL2_FUZZ_DIGEST`; the references: `scenarios_ghoul2.txt` (424 lines), the single player's sessions, a multiplayer demo, `digest_fuzz.sh` |
| a body's past poses for the saber | known by the instance's address | by its handle: `G2API_InstanceHandle`, `CGhoul2Info_v::Handle` (`REF_API_VERSION` 17, `GAME_API_VERSION` 10) |
| a bolted model's chain | its own model's construction only (`G2_NeedsRecalc`) | the models it is bolted to read too (`G2_NeedsRecalcBolted`, `G2_calls.h`, a test in `test/ghoul2`) |
| an orientation | any value | one of the six axes (`G2_IsAxis`) |
| the records | `boneInfo_t`, the single player's `trace_t`, `CRagDollUpdateParams` with fields left to the memory | every field given a value |
| an animation's or angles' call | every flag given set | `BONE_ANIM_TOTAL`'s or `BONE_ANGLES_TOTAL`'s only |

The work: [progress/step-34-ghoul2.md](progress/step-34-ghoul2.md) section 4, decisions 1 and 22 to 27.

</details>

### 76. Ghoul2's records written once, its limits the same in the three games

**Before.** Each game defined the animated models' records (Ghoul2's instances, their models, bones, bolts and surfaces) itself, with its own limits: the single player stopped with "Out of ghoul2 info slots" at its 513th instance, the multiplayer refused an instance's sixth model. About 6,300 lines of the three copies were reached by no game: the multiplayer's saved instances, the cgames' resize exports, the timers and the leak tracker, the big-endian and `#if 0` blocks. In the multiplayer, a bone whose animation had ended kept its entry in the overrides' list with a flag no call needs.

**Now.** One definition for the three games (`src/shared/ghoul2/engine/G2_types.h`), with 1,024 instances and 8 models an instance in each. The code no game reaches is removed with its interfaces' entries. A bone's entry is freed by the next stop or removal once its animation has ended, as in the single player. The single player's saved games of before load.

**Why.** Plan step 34 writes the three games' Ghoul2 code once: the types first, so that the code written once later works on the same records (plan step 34, part 2).

**Gain.** The limits of the table below; a saved game of the code before loaded with the same entities and the same Ghoul2 calls after it. **Cost**: the single player's instances' array 14 KB more; the server's tick the same within the measure's noise (Windows, clang, 16 bots, the same games played: `mp/ffa3` 117.9 to 117.7 µs, `mp/ctf5` 125.0 to 124.9, `mp/ffa2` 112.4 to 113.3).

| fix | before | now |
|---|---|---|
| the single player's instances (a level with many animated models) | the game stopped at the 513th ("Out of ghoul2 info slots") | 1,024, as in the multiplayer |
| an instance's models in the multiplayer | a sixth refused | 8, as in the single player |
| a bone whose animation ended (the multiplayer) | its entry kept for ever, `G2API_GetBoneAnim` giving back a flag no call sets | freed by the next stop or removal, as in the single player |
| the single player's Ghoul2 timers (Windows builds) | a timer around each Ghoul2 surface drawn, read by `com_G2Report`, whose default printed nothing | removed with the setting |

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| the records and the instance | `ghoul2_shared.h` in each tree, `CGhoul2Info_v` and `IGhoul2InfoArray` in the multiplayer's `g2_local.h` | `G2_types.h`, included by each tree's `ghoul2_shared.h`; the flags `boneFlags_t` and `ghoul2Flags_t` in `src/shared/qcommon/q_ghoul2flags.h` |
| the instances' array's name | the multiplayer's `TheGhoul2InfoArray` declared for every module (`g2_local.h`), the single player's one name a module | one name a module, as in the single player: `TheGhoul2InfoArray` where `RENDERER` is defined (now in the multiplayer's renderer, dedicated server and calls' fuzzer too), `_TheGhoul2InfoArray` in the single player's engine, `TheGameGhoul2InfoArray` in its game; one name in every module would let a Linux engine's definition take the renderer's place |
| the single player's saved records | `sg_export` and `sg_import` members | `ojk::SavedGameClassArchiver` specializations (`ojk_saved_game_class_archivers.h`), the same bytes; an entity's instance handle read and dropped, the instance made again by `G2API_LoadGhoul2Models` |
| the members | `lastTime` (4 bytes a bone override), `position` (48 bytes a bolt), `BONE_NEED_TRANSFORM`, `BONE_ANIM_NO_LERP`, `mdxaBone_v` | removed |
| the interfaces | | the multiplayer's renderer `REF_API_VERSION` 18, game `GAME_API_VERSION` 11, cgame `CGAME_API_VERSION` 17; the single player's renderer `REF_API_VERSION` 23, games `GAME_API_VERSION` 16 |
| the checks | | the scenarios, the single player's sessions, the demo and the fuzzers the same as part 1's code patched with the part's changes of a result; `sp_save_load.sh` ([tools/ghoul2](tools/ghoul2/)) |

The work: [progress/step-34-ghoul2.md](progress/step-34-ghoul2.md) section 5, decisions 4, 16 and 28 to 30.

</details>

### 77. Ghoul2's surfaces, bolts and gore written once, a cut limb keeping its hidden parts hidden

**Before.** Each game had its own copy of the animated models' surfaces, bolts, traces' walk and gore marks (Ghoul2's `G2_surfaces.cpp`, `G2_bolts.cpp`, `G2_misc.cpp` and the gore). When the multiplayer cut a limb off a body, it removed the overrides of the surfaces no longer drawn, among them those a skin turns off: 140 of Jedi Academy's 305 skins hide surfaces, many under a limb (a customisable character's other hands, heads and torsos), which the limb then drew again. The single player kept the whole body's overrides, bolts and bolted models on a limb. Its search of a surface's override went through a cache of 512 surfaces, written past by a mesh of more. Jedi Outcast applied no skin's hidden surfaces. Each copy also held the generated surfaces and the bolts on a surface's number, which no game makes.

**Now.** One code for the three games. A limb keeps every surface under its root and every bone they refer to, drawn or not, so that its hidden parts stay hidden, and drops the rest of the body's overrides, bolts and bolted models, in the three games. A freed bolt or surface override leaves the list's end trimmed; a surface's override is found by a search of the model's list. A skin turns off the surfaces it hides and leaves the others as the model's file has them, Jedi Outcast's as Jedi Academy's. One gore structure, the gore compiled in the three games; the generated surfaces and the bolts on a surface's number removed with their interfaces' entries.

**Why.** Plan step 34 writes the three games' Ghoul2 code once; of two behaviours, the most correct is kept (plan step 34, part 3).

**Gain.** The limbs' hidden parts; about 4,900 lines fewer. **Cost**: none measured in the games: the scenarios, the single player's sessions and the multiplayer demo give the same digests as the code before; the server's tick the same within the measure's noise (Windows, clang, 16 bots, the same games played: `mp/ffa3` 118.8 to 119.2 µs, `mp/ctf5` 125.1 to 125.1, `mp/ffa2` 113.1 to 112.7).

| fix | before | now |
|---|---|---|
| a limb cut off a body whose skin hides surfaces under it (the multiplayer) | the hidden surfaces drawn again on the limb (shown on the calls: a surface turned off, then the root set at its parent, reads as drawn) | kept hidden |
| a limb cut off in the single player | the whole body's overrides, bolts and bolted models kept on the limb | those of the rest of the body removed, as in the multiplayer |
| a surface's override in the single player, a mesh of more than 512 surfaces | the cache written past its end | a search of the list, no bound |
| Jedi Outcast's skins | their hidden surfaces never applied | applied as Jedi Academy's (none of its 105 skins hides one) |
| a gore mark on a scaled body in the multiplayer (Desann, scale 1.35) | made on the body at scale 1, and the entity's scale zeroed until its next drawing | made at the body's scale |

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| the code | `G2_surfaces.cpp`, `G2_bolts.cpp`, `G2_misc.cpp` in each renderer (the multiplayer's client, its dedicated server, the single player), the multiplayer's `G2_gore.cpp` | `src/shared/ghoul2/engine/G2_surfaces.cpp`, `G2_bolts.cpp`, `G2_misc.cpp`, `G2_gore.cpp`, declared by `G2_model.h`; each renderer compiles them with its own `tr_local.h`; each tree's own part `G2_GoreMarksAllModels` (the bone overrides' removal shared with the bones since section 78, a model's removal and a mark's time the shared calls' since section 79); the single player's saved instances in `G2_save.cpp` |
| the root surface | the surfaces drawn under it (`G2_FindRecursiveSurface`), the bones they refer to (`G2_ConstructUsedBoneList`) | every surface of its subtree and every bone they refer to |
| the gore | `SSkinGoreData` in each tree's `q_shared.h`, the multiplayer's without the single player's direction, depths and first model; `_G2_GORE` | one definition, `src/shared/qcommon/q_ghoul2gore.h`; the multiplayer's marks oriented by their angle between depths ±1000 (every triangle under the mark, as before); `CGAME_API_VERSION` 18; the gore compiled in the three games, Jedi Outcast's saved games unchanged; a mark's time given by its caller |
| the generated surfaces | `G2API_AddSurface`, `G2API_RemoveSurface`, `G2API_AddBoltSurfNum`, the surface 10000, `surfaceInfo_t`'s `gen*`, `boltInfo_t`'s `surfaceType` | removed, with `G2API_RemoveBolt` and `G2API_GetParentSurface`, which no game calls: `REF_API_VERSION` 19 (multiplayer) and 24 (single player), `GAME_API_VERSION` 17 (Jedi Academy, Jedi Outcast); the single player's saved games of before load (the same bytes) |
| the checks | | the scenarios, the single player's sessions and the demo the same as part 2's code; the calls' fuzzers the same as part 2's code patched with the part's changes of a result |

The work: [progress/step-34-ghoul2.md](progress/step-34-ghoul2.md) section 6, decisions 5 to 7, 14, 15 and 31 to 37.

</details>

### 78. Ghoul2's bones, ragdoll and inverse kinematics written once, a body heard falling in Jedi Academy

**Before.** Each game had its own copy of the animated models' bones (their animations and angles), the ragdoll and the inverse kinematics (Ghoul2's `G2_bones.cpp`, three copies of about 3,800 lines). Jedi Academy's ragdoll played nothing when a body's joint snapped past its limit (Raven's "fixme: add params callback"), where the multiplayer's cgame plays a body's fall sound. The multiplayer added an empty override when a bone's animation was read, bounded an animation's frames at 100,000 whatever its file, cut a blend in progress when the game set the same animation again without one, and stopped an ended animation when it was unpaused; the single player let a game's call move a bone its ragdoll owns. Each copy held code no game reaches: the single player's inverse kinematics, whose only call Raven took out in 2002, the ragdoll's older versions and debug drawings.

**Now.** One code for the three games, each game's tuning of the ragdoll kept (the passes in a wall, the iterations of a body falling fast, the single player's push off a wall). A joint's snap tells the game through the ragdoll's parameters: Jedi Academy plays a body's fall sound, the multiplayer's engine tells its cgame without the shared memory. A bone's list is trimmed when an override is freed and grows by no read; the frames are bounded by the animation's file; a blend in progress is kept when its animation is set again without one; the bones the ragdoll owns refuse the game's calls; an ended animation stays paused. The code no game reaches is removed with its interfaces' entries.

**Why.** Plan step 34 writes the three games' Ghoul2 code once; of two behaviours, the most correct is kept (plan step 34, part 4).

**Gain.** A body heard falling in Jedi Academy; about 8,900 lines fewer. **Cost**: none measured in the games: the scenarios, the single player's four sessions and the multiplayer demo give the same digests as the code before (no call of theirs gave frames out of a file); a session where the NPCs fall into the ragdoll differs from the sound's random draw on; the server's tick the same within the measure's noise (Windows, clang, 16 bots, the same games played, the least of three runs: `mp/ffa3` 118.8 to 119.8 µs, `mp/ctf5` 126.4 to 126.6, `mp/ffa2` 112.7 to 113.6).

| fix | before | now |
|---|---|---|
| a body's joint snapping past its limit in Jedi Academy's ragdoll (10 in a session of three bodies) | silent | the body's fall sound, as in the multiplayer |
| a bone's animation read in the multiplayer for a bone without an override | an empty override added to the list | nothing added |
| an animation's frames past its file | the multiplayer's up to 100,000 (a frame past the file evaluated as frame 0); the single player's end then 1, written into the call's `const` parameter | the file's bounds in the three games: a start out of it 0, an end past it the file's end |
| the same animation set again without a blend during a blend into it (the multiplayer; no case in the scenarios, the demo or the fuzzers) | the blend cut, the bones jumping | the blend kept, as in the single player |
| an ended animation unpaused (the multiplayer's code, which no multiplayer game calls) | the animation stopped | the unpause refused, the bone left paused |
| a game's call setting a bone the ragdoll owns (the single player; none in its sessions) | applied over the ragdoll | refused, as in the multiplayer |
| an index below 0 given to a bone's call by its index | read and written before the list in the multiplayer (and by `G2API_StopBoneAnglesIndex` in every game) | refused |

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| the code | `G2_bones.cpp` in each renderer (the multiplayer's client, its dedicated server, the single player), 11,288 lines; the ragdoll's parameters in each tree's gore header, the inverse kinematics' in each `q_shared.h` | `src/shared/ghoul2/engine/G2_bones.cpp`, declared by `G2_model.h`; `G2_ragdoll.h`; `src/shared/qcommon/q_ghoul2ik.h`; each game's tuning (`G2_RAG_*`) in its tree's Ghoul2 header; the ragdoll's traces each tree's own (`Rag_Trace`) |
| the ragdoll's calls to the game | the multiplayer's through `ri.CGVM_RagCallback` and the shared memory (a trace, a bone snapping, a bone in a wall, the debug drawings); the single player's through the update parameters (a bone in a wall), its snap empty | the update parameters' `BoneSnap` and `EffectorCollision` in the three games, the multiplayer's engine forwarding the snap to the cgame (`RagBoneSnap`); the multiplayer's traces through `CGVM_RagTrace`: `REF_API_VERSION` 20, `CGAME_API_VERSION` 19 |
| the frames | the multiplayer's `ghoul2::BoundFrames` (100,000), the single player's API writing into its `const` parameters | `ghoul2::BoundFramesToFile` in `G2_Set_Bone_Anim_Index` and the ragdoll's and inverse kinematics' sets, tested in `test/ghoul2` |
| the code no game reaches | Jedi Academy's game's inverse kinematics (`PM_IKUpdate`, `BG_IK_MoveLimb`); the games' imports `G2API_SetBoneIKState`, `G2API_IKMove`, Jedi Outcast's `G2API_SetRagDoll`, `G2API_AnimateG2Models`; the ragdoll's `_OLD_STYLE_SETTLE` versions, debug drawings and counters, `RagDollBegin`, `RagDollSettled`, `Collision`, `DebugLine`, `groundEnt`; `r_ghoul2blendmultiplier` | removed: `REF_API_VERSION` 25 (single player), `GAME_API_VERSION` 18 (Jedi Academy, Jedi Outcast) |
| the checks | | the scenarios, the single player's four sessions and the demo the same as part 3's code; the calls' fuzzers and the session `ja_ragdoll` the same as part 3's code patched with the part's changes of a result |

The work: [progress/step-34-ghoul2.md](progress/step-34-ghoul2.md) section 7, decisions 5, 7 to 10, 21, 35 and 39 to 43.

</details>

### 79. Ghoul2's calls written once, each call giving its model and its time

**Before.** Each game had its own copy of the Ghoul2 calls the engines make for their games (`G2_API.cpp`, three copies of about 2,000 lines). The single player's games named a model by its address (`&ent->ghoul2[ent->playerModel]`), which only a debug build's `assert` checked; the multiplayer named it by the instance and its index. The multiplayer's renderer kept two clocks of its own, the client's and the server's, and took the server's when the client's ran more than 200 ms ahead, as after a listen server's map loads: the models drawn then were posed 365 ms in the past. A bolt's axes were chosen by a global flag, which a call that failed left set for the next. A missing bolt given to the multiplayer's `G2API_SetNewOrigin` ended the game. The single player kept an instance whose models were all removed, and ended the game on a model whose animation was not one.

**Now.** One code for the three games. Every call naming a model takes the instance and the model's index, checked there; the single players' games' 596 calls rewritten. Every call depending on the time takes its caller's: the multiplayer's two clocks are removed. Each call asks its bolts' axes. An instance is freed with its last model, in the three games; a model that does not load adds nothing to an instance; a mesh whose animation is not one is refused, the game going on. The multiplayer's engine allocates and frees its games' instances. The code no game reaches is removed with its interfaces' entries.

**Why.** Plan step 34 writes the three games' Ghoul2 code once; of two behaviours, the most correct is kept (plan step 34, part 5).

**Gain.** A model drawn at its frame's time in every case; a missing bolt no longer ends the multiplayer's game; about 4,600 lines fewer. **Cost**: none measured in the games: the single player's sessions and a saved game of before the same; the scenarios' and the demo's results the same as the code before patched with the part's changes, their digests counting fewer calls (the clocks' and the bolts' flags' calls removed); the server's tick the same within the measure's noise (Windows, clang, 16 bots, the same games played, the least of three runs: `mp/ffa3` 118.3 to 118.1 µs, `mp/ctf5` 125.2 to 125.2, `mp/ffa2` 112.9 to 112.8).

| fix | before | now |
|---|---|---|
| a model drawn just after a listen server's map loads (the multiplayer; 48 of 37,500 drawings over 40 seconds with 8 bots) | posed at the server's clock, 365 ms behind its frame | posed at its frame's time |
| a bolt's matrix asked in the model's axes by a call that fails (the multiplayer) | the flag left set: the next call's matrix not turned as its caller expects | each call asks its axes |
| a missing bolt given to `G2API_SetNewOrigin` (the multiplayer's cgame gives `G2API_AddBolt`'s -1, `cg_ents.cpp:1158`) | the game ended (`ERR_DROP`) | refused, the model's origin unchanged |
| a model's collisions at equal distances (the multiplayer) | sorted again by a comparison that never returns 0: in any order | the trace's stable order, as in the single player |
| a model attached to a bolt from or onto a free model (the multiplayer) | the link written | refused, as in the single player |
| a model that does not load (the multiplayer) | a free entry left at the instance's end | nothing added, as in the single player |
| the last model removed from an instance (the single player) | the instance kept, `G2API_HaveWeGhoul2Models` true without a model | the instance freed, false (the games' calls on it refused as before) |
| a mesh whose animation is not one (the single player, a broken mod's model) | the game ended (`ERR_DROP`) | the model refused, the game going on, as in the multiplayer |
| the animation's name while the single player plays a level's copy of the humanoid's | the copy's (`_humanoid_kor1`): the ragdoll's humanoid parts missed (read) | the humanoid's, the mesh's, as in the multiplayer |
| a game's index out of its instance (the single player) | read and written out of the list in a release build | refused (none in the sessions) |

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| the code | `G2_API.cpp` in each renderer (the multiplayer's client, its dedicated server, the single player), 5,858 lines | `src/shared/ghoul2/engine/G2_API.cpp` (1,519 lines) and `G2_API.h`, which `G2_model.h` includes; each tree's own part in its `tr_ghoul2.cpp`: `G2_RegisterModel` (the listen server's registration), `G2_PersistentMalloc` and `G2_PersistentFree` (the instances kept over a renderer's restart), `Rag_Trace`, `G2_GoreMarksAllModels` |
| a model in a call | the single player's address (`CGhoul2Info*`), the multiplayer's instance and index; the multiplayer's renderer allocating its games' instances (`CGhoul2Info_v**`) | the instance and the index in every call (`CGhoul2Info_v&, int`), checked once; the single players' imports and their 596 calls, the multiplayer's engine's wrappers allocating and freeing the instances (`src/codemp/qcommon/g2_game_instances.h`, the renderer's array reached by `TheGhoul2InfoArray`) |
| the time | the multiplayer's `G2API_SetTime`, `G2API_GetTime` (the client's clock unless 200 ms ahead of the server's), read by the drawing, the ragdoll's start, the gore, the cgame's and the UI's calls and the effects | each call's: the cgame's `cg.time` (`G2API_SetRagDoll`'s new argument), the UI's, the server's `sv.time`, the effects' frame's, the drawing's `tr.refdef.time` |
| the bolts' axes | `gG2_GBMUseSPMethod`, `gG2_GBMNoReconstruct` (read nowhere), set by the engine's wrappers before the call | `g2BoltAxes_t` given by each call: the multiplayer's games' calls turned 90° about Z, `G2API_GetBoltMatrix_NoRecNoRot` and the single player's the model's |
| the interfaces | | `REF_API_VERSION` 21 (multiplayer), 26 (single player); `CGAME_API_VERSION` 20, `UI_API_VERSION` 14, `GAME_API_VERSION` 12 (multiplayer), 19 (Jedi Academy, Jedi Outcast) |
| the code no game reaches | 13 calls no game makes (`G2API_DetachG2Model`, `G2API_GetAnimFileName`, `G2API_Get/SetGhoul2ModelFlags`, `G2API_GetSurfaceIndex`, `G2API_SetLodBias`, `G2API_SetShader`, `G2API_IsPaused`, `G2API_StopBoneAngles(Index)`, `G2API_SetBoneAnglesMatrix(Index)`, `G2API_GetRagBonePos`); Jedi Outcast's six imports of the ragdoll; the single player's debug reporter (`G2API_DEBUG`) and `r_ghoul2timebase`; the multiplayer client's vertex heap (256 KB, never read) | removed |
| the checks | | the single player's five sessions and a saved game of part 0 the same as part 4's code; the scenarios (the golden SAME), the demo and the calls' fuzzers the same as part 4's code patched with the part's changes of a result |

The work: [progress/step-34-ghoul2.md](progress/step-34-ghoul2.md) section 8, decisions 2, 3, 5, 7, 11, 30 and 44 to 51.

</details>

### 80. Ghoul2's and models' code written once, a bolt at the pose asked

**Before.** Each game had its own copy of the models' code (`tr_model.cpp`: the registration, the files' cache, the MD3 meshes) and of the skeleton's construction and the Ghoul2 files' loaders (`tr_ghoul2.cpp` but the drawing); the multiplayer had a third copy of the registration for its server's game, which named a mesh's surfaces as the file wrote them where the client lowercased them and removed their `_off`. A model that did not load was given again as a bad model when asked again: two of a mod's models naming the same missing animation crashed the multiplayer's game at the second. A client on a remote server never counted a level, so that it kept the images and models of every map it played. The single player constructed the skeleton for a bolt with the drawing's smoothing: a saber's or a weapon's point was taken where the body was last drawn, smoothed, out of date for a body out of view. The MD3 files were read unchecked, their levels of detail and their surfaces' sizes ending the game (`ERR_DROP`).

**Now.** One code for the three games: the models in `src/shared/rd-common/tr_model.cpp`, the skeleton in `src/shared/ghoul2/engine/G2_skeleton.cpp`, the loaders in `G2_load.cpp`; one registration for the client and the server's game, the server's naming the surfaces as the client's. A model that did not load gives 0 again. A client counts each level it loads, freeing at its end the images and models' files of the levels before. Every bolt read outside the drawing is at the pose of the time asked, in the three games; the drawing's smoothing unchanged. The MD3 files are checked where they are read (`ghoul2::CheckMd3File`), a malformed one refused with why, the game going on.

**Why.** Plan step 34 writes the three games' Ghoul2 and models' code once; of two behaviours, the most correct is kept (plan step 34, part 6).

**Gain.** No crash on a mod's model whose animation is missing; a client's textures the map's own (47.7 to 75.4 MB where they grew to 197.1 MB over six maps); a single player's bolt at the pose asked (on `t2_rancor`, 1,566 of 19,000 bolts read 10 units or more from it, up to 34); the MD3 files of any pk3 checked; about 4,200 lines fewer. **Cost**: a map played again loads its images again, 0.26 to 0.31 s where a client kept them (0.05 s); the multiplayer's server's results and the single player's sessions changed only by the decisions above (the scenarios' statistics the same); the server's tick the same within the measure's noise (Windows, clang, 16 bots, the least of three runs, against part 5's code patched with the part's first changes: `mp/ffa3` 117.4 to 117.7 µs, `mp/ctf5` 125.1 to 124.8, `mp/ffa2` 112.5 to 112.9).

| fix | before | now |
|---|---|---|
| two of a mod's player models naming the same missing animation (the multiplayer) | the second crashed the game (a null animation read) | both refused with their warning, the game going on, as in the single player |
| a client on a remote server changing its map (the multiplayer; 6 maps with bots) | every map's images kept, 70.6 MB of textures growing to 197.1 MB | the map's own, 47.7 to 75.4 MB; a map played again loads its images again |
| a saber's or a weapon's point read by the single player's game (Jedi Academy) | at the bones last drawn, smoothed: 1.7 units off on average on `t2_rancor`, 34 at most for a body out of view | at the pose of the time asked, as in the multiplayer |
| an NPC's stump's cap after a limb is cut (the multiplayer's server) | its surface not found by its name (`torso_cap_head_off` in the file): the cap off on the server, the client drawing it | turned on, the server's traces hitting it as drawn |
| a mesh registered first by a listen server's game | its surfaces' names, as the file wrote them, given to the client through the shared cache (read) | the same names for both |
| a damaged single player's saved game naming more than 8 models in an instance | loaded whatever its count; past 32, the models listed beyond the skeleton's list on the stack | refused as damaged |
| an MD3 file malformed, missing a level of detail or holding a surface of 1,000 vertices or 2,000 triangles | read past its end, or the game ended (`ERR_DROP`), or a null drawn (a crash) | refused with why; none of the games' 871 files, and one of the mods' tried (28 December 2026: 1,012 distinct models of 96 pk3 files, the games' among them): a surface of 1,084 vertices |

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| the code | `tr_model.cpp` and `tr_ghoul2.cpp` in each renderer (the multiplayer's client, its dedicated server, the single player), 8,890 lines | `src/shared/rd-common/tr_model.cpp` and `tr_model.h`, `src/shared/ghoul2/engine/G2_load.cpp`, the skeleton in `G2_skeleton.cpp`; each tree's own part in its `tr_model.cpp` (a level's start and end, the pure servers' check, the memory) and its `tr_ghoul2.cpp` (the drawing, Jedi Academy's levels' own humanoid animation) |
| the registration | the client's (`RE_RegisterModel`) and the server's copy (`RE_RegisterServerModel`, `ServerLoadMDXA`, `ServerLoadMDXM`) | one (`modelRegistration_t`): the client's looks the shaders up and loads every type, the server's Ghoul2's files only; `refexport_t::RegisterServerModel` removed (`REF_API_VERSION` 22) |
| the smoothing (`r_Ghoul2AnimSmooth`) | the single player's at every skeleton constructed for a bolt | the drawing's only, in the three games |
| a level | counted by the server's load (`SV_SpawnServer`) | also by the multiplayer's client before its renderer, UI and cgame register (`CL_DownloadsComplete`); the lightmaps deleted at every level in the single player too |
| the MD3 files | `R_LoadMD3`'s limits (`>=` in the multiplayer's client, `>` elsewhere), `ERR_DROP` | `ghoul2::CheckMd3File` (`src/shared/ghoul2/file.h`) from the files' check, its fuzzer (`ghoul2_fuzz_load`) and test |
| the checks | | the scenarios (the golden SAME), the single player's sessions, the demo and the calls' fuzzers the same as part 5's code patched with the part's changes of a result, a saved game of part 0 the same |

The work: [progress/step-34-ghoul2.md](progress/step-34-ghoul2.md) section 9, decisions 5, 12, 13, 17 and 52 to 59.

</details>

### 81. The multiplayer client's Ghoul2 calls fuzzed, three bolt defects fixed

**Before.** The Ghoul2 calls only the multiplayer's cgame and UI make (the gore marks, an entity or a model attached to a model, the skinless models) and the client's drawing of the models were tested by no fuzzer: the server's drives the dedicated server's renderer. The single player's fuzzer drew each surface the moment it was added, before its gore marks were chained to it, so that the copy of a body's vertices into its marks was never tested. In the three games, a bolt read just after a model was added to its instance, at the time of the bolt before it, evaluated the skeleton through the bone list the instance freed when it grew. In the drawing, a model attached to a bone was placed on its parent's bone as smoothed at the parent's last drawing, a frame behind. In the single player, a bolt the game read at the time of a drawing that followed its skeleton's construction took the drawing's smoothed bones, not the pose at the time asked.

**Now.** `ghoul2_fuzz_calls_cl` drives the client's renderer with the game's, the cgame's and the UI's calls and the drawing, the listen server's game, the cgame and the UI sharing the models' cache; the single player's fuzzer draws an entity's surfaces once it has added them all, as the renderer's back end does. A bolt read after a model was added sets the skeleton up again. A model attached to a bone follows the bone as drawn. Every bolt read outside the drawing is on the exact bone.

**Why.** The client's calls fuzzed once the renderers' code is one (plan step 24's decision 173, plan step 34's decision 18); the defects the fuzzer led to, each decided (plan step 34, part 7).

**Gain.** No read of freed memory after a model is added (none in the games' checks; a mod's order of calls could); a mod's model attached to a bone moving with the hand; the single player's falling bodies' bolts at the pose asked (on `ja_ragdoll`, 402 bolts were read off it, up to 23.9 units). **Cost**: a skeleton set up again after a model is added, before the next bolt (none in the checks); the scenarios' statistics and the multiplayer's demo the same; the server's tick not measured (a comparison a bolt read).

| fix | before | now |
|---|---|---|
| a bolt read after a model was added to the instance, at the time of the bolt before (the three games) | its bones evaluated through the bone list of before, freed (AddressSanitizer's heap use after free; no game reaches it in the checks) | the skeleton set up again |
| a model attached to a bone, drawn (the multiplayer and Jedi Academy; a mod's, the games attach theirs to surface tags) | on its parent's bone smoothed at the parent's last drawing, a frame behind the drawn bone, then smoothed by its own model | on the bone smoothed at this drawing, then smoothed by its own model: a third of a frame behind the drawn bone (found by the audit; since section 82, on the exact bone, smoothed by its own model as its parent's bone is) |
| a bolt the game reads at the time of a drawing that followed its skeleton's construction (Jedi Academy) | at the drawing's smoothed bones: on `ja_ragdoll`, 402 of 434 such reads off the pose asked, 1.07 units on average, 23.9 at most | at the pose asked, as every other bolt read outside the drawing |

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| the fuzzers of the calls | `ghoul2_fuzz_calls` (the dedicated server's renderer), `ghoul2_fuzz_calls_sp`, `ghoul2_fuzz_calls_jo` | `ghoul2_fuzz_calls_cl` too (`fuzz_calls.cpp` without `DEDICATED` on the client's `rd-vanilla/tr_ghoul2.cpp` and `tr_model.cpp`; the gore, `G2API_AttachEnt`, `G2API_SkinlessModel`, `G2API_AttachG2Model`, `R_AddGhoulSurfaces`; the module of each model's creation chosen by the input); `G2API_CopyGhoul2Pose` in the multiplayer's two; `digest_fuzz.sh` over the four |
| the single player's fuzzer's drawing | each surface drawn at once | an entity's surfaces drawn once added, each body's before its marks |
| a moved model's bone cache | kept by `G2_NeedsRecalc` | a construction when the cache's list (`CBoneCache::rootBoneList`) is not its model's |
| a bone a model is attached to, in the drawing | `CBoneCache::EvalUnsmooth`: the matrix of its last smoothing, or the exact one before any | smoothed at this drawing when it is not yet |
| a bolt outside the drawing | `EvalUnsmooth`: smoothed when a drawing at the same time left the cache smoothed | the exact bone (`G2_GetBoltMatrixLow`) |
| Jedi Outcast's skeletons in the drawing | smoothing set, unused (its drawing skins with the exact bones) | not smoothed (`G2_DRAWING_SMOOTHS`, each tree's Ghoul2 header) |
| the checks | | the scenarios (the golden SAME, the Ghoul2 digests SAME), the demo, a saved game of part 0 and the sessions the same as part 6's but `ja_ragdoll`; the fuzzers the same as part 6's code patched with the part's changes of a result; the four fuzzers' corpora the same with the locals at zero or a pattern and the heap at 0 or 255 |

The work: [progress/step-34-ghoul2.md](progress/step-34-ghoul2.md) section 10, decisions 60 to 68.

</details>

### 82. Ghoul2's audit: a dedicated server's first map, a player's surfaces at a load, the gore marks' sets

**Before.** Since the models' code was written once (section 80), a dedicated server stopped at its first map when `sv_pure` was set (a game folder's configuration may set it) or under `devmapmdl` and `devmapall`; since Jedi Outcast's skins were applied (section 77), its player lost its model's surfaces' state at a saved game's load (the AT-ST's lost side guns drawn and firing again); a single player's body out of view at a load could take another body's gore marks; the instances' ids overflowed after about 2,100,000 frees of one slot; a thrown saber of the single player read its skin before the cgame's list; a mod's malformed model could crash the drawing, the ragdoll or the bolts; a Ghoul2 surface drawn after others of its shader could write past the drawing's indexes.

**Now.** The server loads its map; Jedi Outcast keeps its player's surfaces' state; a model follows its gore marks' set only while it exists, and gives it back when it is copied over; the ids wrap within an int; a saber without a skin draws without one; the files' checks refuse a malformed model with why (none of the games' files); the batch is drawn before an overflow.

**Why.** Plan step 34's audit (part 8): ten readers went through the step, every point verified at its last commit; the points that need no decision fixed.

**Gain.** A pure dedicated server runs again; Jedi Outcast's saved games keep the player's model as it was saved; no read past an array on a mod's model, after a load or in a batch of large surfaces.

| fix | before | now |
|---|---|---|
| a dedicated server's first map with `sv_pure` set, `devmapmdl` or `devmapall` | the server stopped (a null cache read) | the map loaded |
| Jedi Outcast's player at a saved game's load | its model's surface overrides cleared by its skin's: the AT-ST's lost side guns drawn and firing again | kept, as before section 77 |
| a model's gore set at a single player's load or a renderer's restart | its tag kept, naming the next marks' set: a body out of view drawing another's marks | dropped, the marks lost as before |
| a model or an instance copied over another holding gore marks | their set kept for ever | given back |
| an instance copied onto itself | emptied | left as it is |
| a slot of the instances freed 2,097,151 times | a negative handle: the instance refused, the slot lost | the slot's first id again |
| the single player's thrown saber | its skin read before the cgame's list at every frame | none |
| a mod's malformed model: an `.md3` holding a Ghoul2 file, an MD3's levels of other frames, its floats not finite or its offsets not aligned, a mesh's surface of 1,000 vertices or 9 levels of detail, a bone without a name, 100,000 frames, a bolt on a surface of 2 vertices | a crash or a read past the arrays | refused with why, or no bolt |
| a Ghoul2 surface drawn after others of its shader | its indexes counted a third: written past the array | the batch drawn first |
| a drop during a model's registration | the registration's flag left set: no model freed at a level's end | put back |
| a single player's saved game of before | loaded, with the bytes of what no game has any more | refused with its version's message (version 5) |
| a model attached to a bone, drawn (a mod's) | smoothed twice: a third of a frame behind its parent's drawn bone; a bolt read on it after a drawing at the same time off the exact pose | on the exact bone, smoothed by its own model as its parent's bone is |
| a damaged single player's saved game | its overrides' and bolts' numbers followed: a write past the bone cache | refused as damaged |
| a pose copied onto another model from a model without a bone cache (the fuzzer's; the game copies between the same models) | the destination's cache kept, its tables the old skeleton's: read and written past them | the cache made again |
| a mesh refused at its first registration (its animation missing), asked again once the animation loads | taken from the cache unprocessed: its surfaces' names and shaders wrong, no triangle trees | read again and processed |

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| the models' cache before it exists | read by `RE_RegisterModels_DumpNonPure`, `RE_RegisterModels_DeleteAll`, `RE_RegisterModels_LevelLoadEnd` | nothing done; the dedicated server's `r_modelpoolmegs`, never registered, read only where it is |
| Jedi Outcast's `G_SetSkin` | `G2API_SetSkin` given its skin's surfaces | none (`renderSkin` 0) |
| the gore sets' tags | kept by `DeserializeGhoul2Info` and the single player's `G2_LoadGhoul2Model` | dropped; `G2API_CopyGhoul2Instance` clears the destination's marks, `G2API_CopySpecificG2Model` and `G2_CopyPose` give the destination's set back; an instance or a model onto itself left |
| the instances' ids | rolled over when `(id >> 10) > 1 << 21`, never | when `id > INT_MAX - MAX_G2_MODELS` |
| `G2API_SetGhoul2ModelIndexes` | `skinList[mCustomSkin]` | within `G2_GAME_SKINS` (each tree's Ghoul2 header) |
| the files' checks | | `G2_CheckFile` (an `.md3` name an MD3), `ghoul2::CheckMd3File` (offsets aligned, floats finite), `CheckMeshFile` (fewer than 1,000 vertices and 2,000 triangles a surface, `MAX_LEVELS_OF_DETAIL` 8), `CheckAnimationFile` (named bones, fewer than `FRAMES_LIMIT` frames, the compressed bones anywhere after the frames), `RE_RegisterModel` (an MD3's levels of one frame count); `test/ghoul2` |
| a surface bolt, a tag | three vertices read from any surface; a tag's frame bounded above | the identity on a surface of fewer; bounded below too (`R_GetTag`) |
| `RB_SurfaceGhoul` | `RB_CheckOverflow(numVerts, numTriangles)` | `numTriangles * 3` |
| the registration's flag | put back after the call returns | put back as the call ends, an exception included |
| a pause by an index | accepted on a free entry | refused |
| an attached model's bone in the drawing | `CBoneCache::EvalUnsmooth`, smoothed at this drawing; Jedi Outcast's skeletons not smoothed (`G2_DRAWING_SMOOTHS`) | `Eval`, the exact bone; both removed |
| a single player's saved game | its models' count checked | each override's, bolt's and root's number within its model, the lists' counts within 65,536 (`G2_save.cpp`) |
| a mesh refused at its first registration | kept in the models' cache | dropped (`RE_RegisterModels_Forget`) |
| a model's bone cache of another skeleton's size | reused (`G2_TransformGhoulBones`) | made again |
| the multiplayer renderers' own part | the same functions in `rd-vanilla` and `rd-dedicated` | `src/codemp/rd-common/tr_ghoul2_common.cpp`; each renderer's `G2_RegistersOnServer` |
| a player's box's heights | `DEFAULT_MINS_2`, `DEFAULT_MAXS_2`, `CROUCH_MAXS_2` in the three `bg_public.h`, `RAG_DEFAULT_MINS_2` in the ragdoll | `src/shared/qcommon/q_playerbox.h` |
| the single player's saved games | zeros for the generated surfaces, a bolt's surface type, the custom shader; `thinkF_removeBoltSurface_reserved` | removed; `iSAVEGAME_VERSION` 5 |
| the ragdoll's collision | `int collisionType` | `bool fromFall` (`GAME_API_VERSION` 20 in Jedi Academy and Jedi Outcast) |
| the interfaces | | removed: the multiplayer renderer's `G2API_ListBones` and `G2API_ListSurfaces`, the modules' `G2API_GetBoltMatrix_NoReconstruct`, `G2API_InitGhoul2Model`'s `customShader` and `CGhoul2Info::mCustomShader` (multiplayer `REF_API_VERSION` 23, `GAME_API_VERSION` 13, `CGAME_API_VERSION` 21, `UI_API_VERSION` 15; single player `REF_API_VERSION` 27); the settings `broadsword_kickbones`, `broadsword_playflop`, `broadsword_effcorr`, `broadsword_extra1`, `broadsword_extra2`, `broadsword_smallbbox`, read by no code |
| the calls' fuzzers | no skin | 15 skins of the fuzzers' surfaces' names (`G2_fuzz_skins.h`), the client's and the single player's targets |
| the code | | the includes after GUIDELINES.md section 4, the orphans the step left, the declarations written twice, the dedicated server's sub-BSP its own part, `modelcacheinfo`'s line, the comments |
| the checks | | the calls' fuzzers the same as part 7's code patched with the part's changes of a result (an instance copied onto itself and the gore sets given back: the multiplayer's 1,086 inputs, the client's 528, Jedi Outcast's 63; a free entry's pause: 1); the scenarios (the golden SAME, the Ghoul2 digests SAME), the demo and the single player's five sessions the same as part 7's; a saved game of part 0 the same as part 7's until decision 88, then refused with its version's message; a saved game of part 8's build loaded without error, the same entities as one of the build without decision 88; the four calls' fuzzers and the files' fuzzer two minutes each, no error; the drawing's overflow counted in none of the games' checks; the tick not measured |

The work: [progress/step-34-ghoul2.md](progress/step-34-ghoul2.md) section 11, decisions 69 to 88.

</details>

### 83. The engines' memory written once

**Before.** Each engine had its own memory manager, copied from Raven's two code bases: every allocation a block of the C library with 36 bytes around it, what lives as long as a map freed block by block (about 7,600 on a client). The single player's server read the 137 `.shader` files when it loaded a map, its client's renderer freed them and read them again. A demo played while hosting a game was dropped ("CM_ClipHandleToModel: bad handle 0"); a `vid_restart` in the frame of a single player's level load dropped the game ("Ghoul2 model was reloaded and has changed, map must be restarted"); the multiplayer's menu Setup, Video, "Driver info" read a text freed at the first map; Ctrl+C on a Windows dedicated server shut it down from another thread while it ran.

**Now.** One memory system for the three games: what lives as long as a map or the renderer lies in blocks of 2 MiB given back at once; a block is refused with a message when it is not one in use. The `.shader` files are read once a map. The demo plays, the level plays, the menu shows the driver's own text, the server ends on its own thread.

**Why.** Plan step 38: two copies of one manager, their defects in both.

**Gain.** The memory in use the same as before with a third of the blocks (3,194 on a client on `mp/ffa1`, where it had 9,106), 137 files fewer read at each map of the single player. The maps' loads and the server's tick take the same time as before (measured in the same session, nine maps loaded, three played by bots): the gain is in what is no longer lost and in the defects below.

| fix | before | now |
|---|---|---|
| a demo played while hosting | dropped at its first trace | plays |
| `vid_restart` in the frame of a map's load, single player | the game dropped | the level plays |
| the multiplayer's menu "Driver info" after a map | a text already freed | the driver's own |
| a mod's skin with a line without a shader | a dedicated server stopped by a player's model | a default shader |
| a custom map's `fx_explosion_trail` with `fxfile2` or `misc_teleporter`, single player | a string freed while its other entity used it | a copy each |
| a `vid_restart` in a level (a video setting applied) | 14.8 MB lost each time in the multiplayer, 23 MB in the single player: the models' files | freed, read again |
| the multiplayer's menu of the sabers with `r_DynamicGlow 1` | four to five small blocks lost at each frame with a hilt that glows | none |
| a gore mark | four times the memory it needs (5.2 MB in a fight of bots) | its size (1.4 MB) |
| `r_patchStitching 0`, multiplayer | the curves' memory lost at each map, up to 1 MB | the setting removed |
| more than 2,048 surfaces of animated models in a frame, single player | the first ones drawn wrong (read) | 65,536 |
| a mod's level of the single player with too many names | memory written past their pool | an error that says so |
| a mod's vehicle with a text of more than 127 characters, multiplayer | memory written past it | the text whole |
| a saved game of Jedi Outcast whose image is damaged | an image of a random size, a crash possible | no image |
| an error in the middle of a frame, once the view is drawn | the interrupted frame drawn with freed skeletons: a crash possible in place of the menu | the menu, with the error's message |
| the player's sabers or settings changed, a Jedi's body or a map's shooter removed, Jedi Academy | their texts (130 bytes for each change of a pair of sabers) and the shooter's 7 KB kept until the level's end | freed at once |
| a saved game loaded, whose NPC had changed its script while its spawner was still to make others, Jedi Academy | the spawner given its NPC's script | its own |
| a `vid_restart` in a level, single players | 180 to 330 short texts (1.7 KB) kept each time until the level's end | freed |
| a `vid_restart` in a level | the animated models' array lost each time: 1.4 MB in Jedi Academy, 350 KB in Jedi Outcast, 70 KB in the multiplayer | freed |
| a saved game that does not exist loaded, single players | two bytes of another variable zeroed: a crash possible, by chance not seen; Jedi Outcast's message without the name (`'%s'`) | the message, with the name |
| a blue team's vote for its leader (`callteamvote leader`), multiplayer | on every client, the scores shown at 0, the flags' state and the map's models lost | the vote alone |
| the game started by a script with a path written with `/`, Windows | the renderer of another folder taken without a word: an error at the start or at each map | its own |
| a fatal error while hosting a game, multiplayer | a crash, its message never shown | the message |
| a mod's NPC with an empty text in its file, Jedi Outcast | the address of a text already gone kept for its sounds | no text |

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| the managers | `qcommon/z_memman_pc.cpp` of each engine | `src/shared/memory` (the library, its tests and its fuzzer), `src/shared/memory/engine` (`Mem_Allocate`, `Mem_Free`) |
| an allocation that fails | caches freed, a second's pause before each new try, then a fatal error; a crash when no renderer was loaded | the same without the pause; no renderer asked when none is loaded |
| `zone_details` | a table of each tag's bytes and blocks | a line per tag (bytes, blocks, allocations since the start), one per arena, the totals |
| removed | `com_validateZone` (0 by default), `zone_memrecovertest` (debug builds), `r_patchStitching` (1 by default) | |
| the game modules' memory | the single players' `gi.Malloc`, `gi.Free`, `gi.bIsFromZone` and their cgames' system calls `CG_Z_MALLOC`, `CG_Z_FREE`; the multiplayer's `TrueMalloc`, `TrueFree`, `MemoryRemaining`, which no module called | `gi.Mem_Allocate`, `gi.Mem_Free`, `gi.Mem_Holds` in the single players, their cgames included; none in the multiplayer |
| the interfaces | | `REF_API_VERSION` 24 in the multiplayer, 28 in the single player; the single players' `GAME_API_VERSION` 22; the multiplayer's `GAME_API_VERSION` 14, `CGAME_API_VERSION` 22, `UI_API_VERSION` 16 |

The work: [progress/step-38-memory.md](progress/step-38-memory.md) sections 5 to 11, decisions 1 to 72.

</details>

### 84. The games under the sanitizers

**Before.** Only the tests ran under AddressSanitizer and UndefinedBehaviorSanitizer; the games stopped at their start or at their first bot.

**Now.** The four programs play every game type and every map of the three games under them, on Windows with clang and MSVC and on Linux with GCC and Clang, without a report.

**Why.** Plan steps 28 and 31: these tools find what neither the compilers nor a game played by hand show.

**Gain.** The defects below. The scripted scenarios give the same results.

| fix | before | now |
|---|---|---|
| a game saved while a character says a line its script waits for, Jedi Academy | the script stopped for good after the load | it goes on |
| the binoculars and the light goggles while the saber is thrown, Jedi Outcast (since the C code in C++) | they open | refused, as in the original game |
| a packet received while the game closes, multiplayer | the network's thread read a clock already closed: a crash possible | the network stops first |
| the Windows dedicated server with its output in a file or a pipe | a crash at its start | it starts |
| two curved surfaces side by side seen from afar, the three games (read in the code) | a point's level of detail read two places too far, sometimes past the array: a gap possible | the point's own |
| a bot on a mod's map whose waypoints name one that does not exist, multiplayer (read in the code) | the server crashes | not taken |
| 32 dynamic lights at once, the three games | none lights the walls | all of them |
| the flash where two sabers meet, single players | its transparency at random | opaque, as in the multiplayer |
| the mind trick's glow on an NPC, multiplayer | on some of them, or on another NPC | none: the marks are the players' |
| the bots at the end of a path, multiplayer | the waypoint before the first read: a crash possible | none read |
| the bots' sight, multiplayer | the entity before the first read: something in the way could be ignored | nobody ignored |
| the first picture of an opening scene, single players | nothing drawn: its field of view computed before the picture's size was known | drawn |
| an NPC without a combat point or an alert, the three games | the one before the first read, and a combat point's mark possibly written there | nothing |

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| the cgame's calls, single players | `VM_Call` and `VM_DllSyscall` read 8 and 16 arguments whatever the number given | an array of the arguments given, the others 0; `vmachine.cpp` removed; `GAME_API_VERSION` 23 |
| the player's state in the single players' messages | every field read and written as 4 bytes | with its own size |
| the module's memory (`BG_Alloc`), multiplayer | multiples of 4 | multiples of 8, as its pointers want |
| the scripts' streams, the loopback's packets, the map's faces, the models' lists kept in a `vid_restart` | integers and pointers read at any address through a pointer | copied |
| clang's builds with UndefinedBehaviorSanitizer | the functions' types checked | not checked |
| GCC's Debug builds | a game module never unloaded (symbols unique to the process), its last map's data kept: crashes at a change of map | `-fno-gnu-unique` |

The work: [progress/step-28-sanitizers.md](progress/step-28-sanitizers.md).

</details>

### 85. The bots' waypoint files

**Before.** The reader of a map's waypoints (`botroutes/<map>.wnt`) trusted the file: a list of neighbors, a word or a file of any length was copied into arrays of a fixed size.

**Now.** Every length is checked. What does not fit is ignored, with a warning in the console.

**Why.** The file comes with the map, and a map can come from anyone: a file made on purpose could take control of the server.

**Gain.** The defects below. The 20 files of the game are read as before.

| fix | before | now |
|---|---|---|
| a waypoint with more than 32 neighbors, on a mod's map | memory written past the list; with 200 neighbors the server crashes when the map loads, at an address taken from the file | the first 32 kept |
| a waypoint with 32 neighbors, then `bot_wp_save` | the next waypoint moved to x = 0, in the game and in the file | not moved |
| a file cut before its end, or with a word too long | memory read or written past the file's | the waypoint cut is ignored |

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| `LoadPathData` (`ai_wpnav.cpp`) | eight loops up to a character, without a limit | one reader of a field, limited to the file and to the field's array |
| a neighbor's number | any | a waypoint's (0 to 4,095), or ignored |
| `CalculatePaths`, `SV_BotCalculatePaths`, `CreateNewWP_FromObject` | the place after the last neighbor read and written | the neighbors alone |

</details>

### 86. The logs

**Before.** `qconsole.log` was written line by line by the thread of the game (`logfile` 2) or kept in memory by blocks of 4 KB (`logfile` 1), which a crash lost.

**Now.** A thread writes the logs, `qconsole.log` still only when `logfile` is set; 2 still writes each line at once. A crash writes what waits first, on Windows and Linux; a warning or an error is in the file at once.

**Why.** A log serves when something goes wrong: it must hold the last lines, and never slow the game.

**Gain.** `logfile` 1 is enough to keep the last lines: a line costs the game under 0.1 microsecond, against 2.6 with `logfile` 2, and up to 8.9 milliseconds when the disk was busy (measured).

| fix | before | now |
|---|---|---|
| a crash, with `logfile` 1 | the last lines lost: 20 of 20 in the test | all in the file |
| a fatal error | its message in no log | the log's last line |
| the log of the game before | erased at each start | kept: `qconsole.previous.log` |
| a dedicated server and a client from the same folder | both write into `qconsole.log` | the server has `qconsole_server.log` |
| the colour codes in the console's log | `^3WARNING: ...` | `WARNING: ...` |
| 424 messages of a problem | without a word to look for, some red or yellow | `ERROR: ` or `WARNING: ` before them |
| the Linux dedicated server stopped by `kill` or Ctrl+C | cut: the players wait for their timeout, `games.log` has no end | it quits in order, the players told |
| the same, started with `nohup`, its terminal closed | stopped | it goes on |
| a dedicated server stopped by Ctrl+C on Windows | the players read "Received signal 0" | "Server quit" |

<details>
<summary>Technical details</summary>

| | before | now |
|---|---|---|
| the logs' code | in each engine, the game and the bot library | `src/shared/logs`, `FS_OpenLog`, `Sys_PrintDated` |
| `games.log`, `security.log` | the game's module through the file system | the same thread, the same lines |
| removed | `g_logSync` (0 by default), `botlib.log`, which nothing opened, `BotDumpAvoidGoals` and `BotDumpGoalStack` | |
| the interface | `GAME_API_VERSION` 14 | 15 |

The work: [progress/step-27-logs.md](progress/step-27-logs.md).

</details>

### 87. The frame counter and the demos one after another

**Before.** `cg_drawFPS` took one image's time in eight, in whole milliseconds, and averaged sixteen of them: at a steady 144 images a second it showed 141 to 145. In the multiplayer, the command of `nextdemo` never ran: the end of a demo left the function before it.

**Now.** The counter counts every image of the last eight tenths of a second or so, and divides by the time they took, in the three games. `nextdemo` runs its command at the end of a demo, at the next frame.

**Why.** The main loop keeps the rate asked exactly ([progress/step-15-platform.md](progress/step-15-platform.md) section 18): the counter must show it. The defect of `nextdemo` is the original game's.

**Gain.** Measured on 28 December 2026 with `com_maxfps 144`, in the three games:

| fix | before | now |
|---|---|---|
| `cg_drawFPS` at 144 images a second | 141 to 145 | 144 |
| the same, just after one image of 20 ms (computed) | 128, that image counted as if it were eight | 142, the true rate |
| `set nextdemo "demo b"`, then `demo a` | the main menu after `a` | `b` plays after `a`; `set nextdemo quit` leaves the game |
| `a` left before its end, an error in it, or a broken file | the main menu | the main menu, and `nextdemo` is forgotten |

<details>
<summary>Technical details</summary>

- The counter: `src/shared/cgame/cg_frame_rate.h`, one for the three games, in place of the code each `cg_draw.cpp` had; its test, `test/cgame/cg_frame_rate.cpp`, plays rates from 30 to 333 on a clock of whole milliseconds.
- After a stop of the drawing (the counter turned off and on, a cinematic), the counter takes up to a second to be right again: the stop is in the time it counts, as before.
- `CL_DemoCompleted` puts the command of `nextdemo` in the command buffer before the disconnection, whose `Q_Error(ERR_DISCONNECT)` leaves the function. In a script, the commands left in the buffer run first.

</details>

### 88. The graph of the processor's and the graphics card's time

**Before.** Nothing in the game told how long the graphics card worked; `com_speeds` prints the processor's times in whole milliseconds, where an image takes one or two.

**Now.** `cl_frameGraph 1` draws a graph at the right of the screen, above the multiplayer's lagometer, in the three games. For each image: the game's time in dark blue, the renderer's above it in light blue (the graphics driver it calls included), the time the processor waits for the graphics card in grey, and the graphics card's own time as an orange mark. Their means are written above, with the swap's (the image given to the window, which with the vertical sync waits for the screen). The texts and the graph have a dark ground of their own, to be read on a bright picture. A column is 50 ms of real time, the graph 4.8 seconds. Its height follows the game (from 1 to 100 ms, written beside it); a hitch of a whole column is cut at the top.

**Why.** The processor and the graphics card work at the same time, each on its own image, unless the processor waits for the card in the middle of one: the longer of the two holds the frame rate. A work moved from the processor to the graphics card, as plan step 25's renderer will do, is a gain only if the longer one gets shorter, the data's way to the card included. The game's part is what no renderer changes.

**Gain.** The parts add up to the images a second the counter shows: checked on 28 December 2026 on still scenes, uncapped, on the development machine (RTX 5070 Ti, Ryzen 9 9950X3D, 1920 by 1080):

| still scene | game | renderer | wait | swap | the sum gives | the counter | graphics card |
|---|---|---|---|---|---|---|---|
| `mp/ctf2`, the defaults | 0.05 ms | 0.60 ms | 0.24 ms | 0.11 ms | 1,000 | 1,009 | 0.14 ms |
| the same, `r_flares 0` | 0.05 ms | 0.60 ms | 0 | 0.09 ms | 1,351 | 1,373 | 0.12 ms |
| `mp/ffa3`, the defaults | 0.06 ms | 0.78 ms | 0 | 0.08 ms | 1,087 | 1,095 | 0.14 ms |
| the same, `r_finish 1` | 0.06 ms | 0.78 ms | 0.05 ms | 0.09 ms | 1,020 | 1,019 | 0.14 ms |
| the same, `r_DynamicGlow 1` | 0.06 ms | 0.79 ms | 0.21 ms | 0.09 ms | 870 | 867 | 0.26 ms |
| the same, with the vertical sync (359 Hz) | 0.09 ms | 0.75 ms | 0.24 ms | 1.71 ms | 358 | 359 | 0.23 ms |

A flare on the screen costs a fourth of the frame rate there: the renderer reads a pixel back to know whether something hides it, and waits. The driver's own share is not in the graph; a profile gives it ([progress/step-25-renderer.md](progress/step-25-renderer.md) section 3.4).

**Cost.** Next to nothing while it is off (a test at each change of part, a setting looked up at each image). On, the graph is itself drawn and is in the times it shows; no difference seen in the frame rate, within the runs' own spread.

<details>
<summary>Technical details</summary>

- The processor's time is the main thread's, cut in parts that follow one another (`framePart_t`): the wait between two frames, not shown; the game, that is the engine, the modules, the sound, the server when it is hosted and the commands made between two frames; the renderer, that is a scene prepared and the commands of an image executed (what the game adds to a scene, a few hundredths of a millisecond, is in the game's); the waits for the card (`glFinish`, `glReadPixels`); the swap. The driver's own threads are not in it.
- The graphics card's time: `GL_TIMESTAMP` queries (OpenGL 3.3; "GPU none" without them) at the image's first command and after its last one, and around each wait of the processor's, during which the card has nothing to do. They are read once the card has answered. Between two waits, a moment when the card is short of commands still counts. A card slows its clock when it has little to do: two renderers are compared at the same frame rate, or with the clock locked; PresentMon's measures stay step 25's.
- The means and the height leave out one slice of twenty, the longest: a load or a screenshot does not hide the rest. The mean of a slice hides a hitch shorter than it at a high frame rate: at 333 images a second, an image of 10 ms raises its column by half a millisecond.
- `src/shared/client/frame_times.h` (the times by slices), `src/shared/client/engine/frame_graph.cpp` (the parts and the graph, compiled by each client), `src/shared/rd-common/output/gpu_timer.h` (the queries), `RendererPart` and `CardWait` in `src/shared/rd-common/output/engine/engine.h`; the renderers tell the engine through two imports, `GraphicsTime` and `FramePart` (`REF_API_VERSION` 26 in the multiplayer, 30 in the single player).

</details>

### 89. The commands that fell during a frame, and the client's packets without a base

**Before.** The command of a tick is made when the tick begins (section 3), but not while a frame is being drawn: one that fell there waited for the frame's end. The client then sent all its commands earlier to make up for the latest ones. At 100 images a second the frames and the ticks have the same length, so the commands fall in the drawing for a while, then out of it: the input margin (the lagometer's cyan bar) and the ping rose and fell, about every two seconds. At the other rates some commands fell in it all the time.

**Now.** At a rate whose frames divide the tick (100 and 200 images a second), the frames are moved once so that a tick begins with a frame: no command falls in the drawing any more. At the other rates a command that would fall during the frame about to start is made just before that frame, which is taken to last as long as the last one.

**Why.** The least delay from a key to the server, the same at every frame rate, and a steady one.

**Gain.** Measured on 28 December 2026 on servers of the same machine, before and now at the same time, the frames given work to last as on slower machines; at 100 images a second over ten places of the frames against the ticks:

| images a second | a frame's work | margin before | now | seconds in which it moved by 3 ms or more, before | now |
|---|---|---|---|---|---|
| 100 | 3.1 ms | 3.9 ms | 3.0 ms | 4 of 23 | 0 of 25 |
| 100 | 5.6 ms | 5.5 ms | 3.0 ms | 7 of 25 | 0 of 25 |
| 100 | 8.2 ms | 8.0 ms | 3.7 ms | 15 of 34 | 2 of 28 |
| 200 | 2.7 ms | 3.9 ms | 3.4 ms | 16 of 52 | 1 of 52 |
| 125 | 3.0 ms | 5.1 ms | 3.8 ms | 37 of 52 | 39 of 52 |
| 125 | 5.6 ms | 6.2 ms | 5.8 ms | 52 of 52 | 52 of 52 |
| 144 | 2.8 ms | 5.4 ms | 4.5 ms | 49 of 49 | 41 of 49 |
| 144 | 5.6 ms | 6.4 ms | 6.0 ms | 52 of 52 | 52 of 52 |
| 333 | 0.9 ms | 3.9 ms | 4.1 ms | 0 of 52 | 0 of 52 |
| 359, the vertical sync | 1.1 ms | 5.2 ms | 4.7 ms | 39 of 49 | 41 of 49 |
| 60 | 13.6 ms | 13.1 ms | 10.6 ms | 53 of 53 | 53 of 53 |

| fix | before | now |
|---|---|---|
| the client's packets on a link shorter than a frame (the same machine, a local network) | up to 29 in 100 of a session's, up to all of them in the sessions of step 15, coded without the message they answer: 26 bytes instead of 10 | none, but a few after a hitch |

- A key reaches the server sooner, by 0.4 to 1.3 ms at 125 and 144 images a second, by up to 4 ms at 100 where the drawing is long; nothing at 333, where a frame is too short to matter.
- At 100 images a second the margin and the ping are steady. At 125 and 144 the margin still differs from one command to the next, some being made ahead and the others not; its mean is lower.
- The player is drawn as smoothly as before (his place compared with his speed at every frame, 4,000 to 14,000 frames a session), and the frames keep their rate: 10.000 ms between two at 100, one of them longer, by a frame's work at most, when the frames are moved.
- Tried by hand on the VPS's server, over the Internet, at 100 images a second: the margin steady. The ping it shows goes by steps of 10 ms, before as now (plan step 13).

<details>
<summary>Technical details</summary>

- `Com_Frame` (`qcommon/common.cpp`): a frame is due and a command is due within the last frame's work (from the end of its wait to the end of `Com_Frame`). At 100 and 200, and while the machine keeps that rate, the frame's deadline becomes the command's, and the next deadlines follow it. Otherwise the command is made first, by `CL_InputTick( ahead )`; one at most, so that a hitch does not send several.
- Made ahead at 100 images a second too, as first written, the margin stayed at 3 ms plus the lead, up to 9 ms, for as long as the frames fell there; the move leaves 3 ms.
- `cl.cmdDeltaAt` holds the command clock's offset plus the lead: the sample of `CL_AdjustCmdDelta` is then the margin the command would have had on time. Without it the clock lost a millisecond at a time, until the command fell after the frame and came late: the margin still moved, over some five seconds.
- `CL_CurrentCmdNumber` (`client/cl_input.cpp`): cgame is given a command made ahead only when the command clock enters its tick, so that the prediction and the drawing between two ticks do not change. The engine's ring of commands may then hold one more than cgame knows of: cgame asks for `CMD_GIVEN` (255) at most.
- The packets without a base: `CL_NetcodecRoundTrip` took the message's arrival on the last frame's clock and the packet's sending on the present one, so on a link shorter than a frame the round trip was negative and refused. Both are on the real clock now (`NET_PacketMilliseconds`, `Sys_Milliseconds`). On a link longer than a frame it did not happen.
- The measure: `docs/modernization/tools/pacing/margin_trace.py`, `margin_sessions.py` and `margin_read.py`. The rows of 144 images a second at 2.8 ms and of the vertical sync were measured before the frames' move was added, which does not touch these rates.

</details>
