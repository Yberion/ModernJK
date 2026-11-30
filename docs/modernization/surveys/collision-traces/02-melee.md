# Melee, sword and skinned-model hit detection: a cited survey

Date of the survey: 2026-11-29/30. Scope: how modern games sample and trace a melee weapon's path, what they trace it against, how they parry, how shooters test skinned characters and rewind them for latency, what the continuous-collision literature offers for a moving segment against moving bodies, and the measured costs. The aim is to inform the lightsaber hit detection of ModernJK (Jedi Academy multiplayer: blade sampled at the 20 Hz game pace, traced from the previous to the current position against the world and against players, players first as boxes then, with `G2TRFLAG_DOGHOULTRACE`, against the CPU-skinned Ghoul2 triangles).

How to read this report:

- Every factual statement carries a source number `[n]`; the list is at the end. Labels: **P** = primary (the developers' own talks, blogs, patch notes, code, papers, engine docs), **S** = secondary (articles and interviews by others, reposts of patch notes), **C** = community (wikis, forums, data-mined analyses, third-party products).
- Paragraphs marked **Analysis** are my reasoning, not a claim taken from a source.
- "Not published" means the developer has not described the method in anything I could find. "Not verified" means a claim exists but I could not fetch a page that confirms it.
- Some pages refused a direct fetch (ModDB, IndieDB, Nexus Mods, the Valve developer wiki, counter-strike.net renders only its title). Where a fact comes only from the search engine's reading of such a page, the source entry says so.

---

## 1. Melee and sword hit detection in games

### 1.1 The common pattern: points on the weapon, traced from the previous sample to the current one

**Chivalry: Medieval Warfare (Torn Banner, Unreal Engine 3).** Torn Banner's first developer blog (17 April 2011) describes a socket on the blade's tip and one on the hilt; the game derives 10 points along the sword from them each tick, and traces a line from each point's position on the previous tick to its position on the current tick. The blog says 10 points is "probably overkill" but costs no major performance, and that tracing previous-to-current is much more accurate than a single position per tick because it "eliminates the player pivoting issue" [1]. A second post contrasts this with their Source-engine mod Age of Chivalry, where traces were placed by hand while watching the animations in slow motion, and where hit detection followed first-person animations; Chivalry fires the traces "the length and width of the weapon via code" and bases them on third-person animations "so what you see is what is really happening" [2]. (Both pages refused a direct fetch; see the source list.)

**Mordhau (Triternion, Unreal Engine 4).** A developer (mar0x) wrote in December 2015 that the game runs an authoritative server where "the server alone decides everything", and that "the most important part is getting the hit detection down frame-perfect, you may not notice 16ms of difference when playing offline, but everything adds up over the network" [3]. A student paper (undated; it cites Mordhau's Development Blog #2 of 29 Mar 2016) describes Mordhau's method as "multiple raycasts being positioned on different parts of the weapon", which gives the exact location of a hit [13]. The patch notes show the tracer system's shape over time:

- Alpha Build 6 (25 Sep 2017): "Fixed slomo and ping compensation breaking online", "Removed translation from 1p movement anims and from 3p movement anims (server only): this improves hit detection overall", "Auth tracers now match exactly to 1p ones" [4]. **Analysis:** "auth" reads as the authoritative (server) tracers, so the game has server tracers, ping compensation, and tracers tied to the first-person animation.
- Patch #20 (7 Dec 2020): "Kick no longer has look smoothing, fixing some ghost hits" [5][6].
- Patch #21 (14 Apr 2021): "Fixed a case where the falling ragdolls would register hits at the wrong location as if they were standing upright"; "Fixed bug that was causing nobles to be offset in movement, which also fixes broken hit detection"; the "miss detector" now also detects attacks in recovery and attacks that hit the environment [5].
- Hotfix 2 (21 Apr 2021): "m.DrawTracers now shows red and yellow tracers separately. Red cannot collide with environment"; "Increased number of tip traces that ignore environment from 2 to 4" [5].

The server tick rate is a server setting (`NetServerMaxTickRate`, offered as 30, 60 or 128 by hosts) and costs CPU when raised [7] (community; no official default found).

**Life is Feudal: MMO (Bitbox).** Dev News #88 (26 Jan 2018) states the same method with explicit sub-steps: weapons carry "special nodes"; "each server tick we cast a ray (draw a line) between the current position of the node" and its position on the previous tick; a hit is registered "if a line crosses the hitbox of another player, horse, house, etc." [11]. A server optimisation that changed the tick duration lowered precision ("the precision of the resulting trajectory of the weapon nodes in some cases suffered"); the fix was: "We had to simulate weapon swinging animation ticks multiple times while leaving the global tick intact", plus "an additional interpolation mechanism" [11]. This is the clearest published example of sampling the animation more often than the game tick.

**Unreal community practice.** A 2015–2016 Unreal forum thread compares three methods: a collision box on the weapon (did not register reliably at fast animation speeds), Chivalry-style traces between previous and current points ("super frame dependent although slightly better"), and baked trace points: the author played the animation slowly to capture the trace points, saved them to CSV, and at run time "split those points by the total animation time, and trace to each point", which was accurate [12]. A commercial Unreal plugin describes the same problem ("teleporting through objects" when the weapon moves farther in one frame than its collision size) and sweeps the trace across each frame's distance, interpolating size and rotation, with "a calculation of the necessary amount of traces needed to cover the distance" [14].

**Unreal engine mechanics used by these systems.** An Anim Notify State has Begin, Tick and End events; "the tick fires off every animation update until the end event is hit" [56], so a trace driven from Notify Tick runs once per animation update (per frame). Shape traces (box, capsule, sphere) sweep "from a start point to an end point"; the caller supplies "the size (or orientation)" of the shape [57]; the docs do not describe any rotation during the sweep. On a dedicated server, bone transforms are only refreshed when the skinned mesh's tick option says so: `AlwaysTickPoseAndRefreshBones` refreshes them "whether rendered or not", while `OnlyTickPoseWhenRendered` refreshes them only when rendered [58].

### 1.2 Per-game details beyond the common pattern

**Chivalry 2 (Torn Banner, Unreal Engine 4).** The method is not published; the patch notes show tracers active over windows of frames, with separate first- and third-person tracers:

- Patch 2.3 (Dec 2021): "Removed early tracers for stab-type specials"; "Fixed alignment discrepancy between first person and third person weapon tracers when crouching right before release"; "Sprint charge early attack tracers are disabled for all weapons" [10].
- Patch 2.7 (30 Nov 2022): jab range was inconsistent "especially when jabbing someone who is crouched"; the jab tracers were adjusted so the range is consistent "whether you're pitched up, neutral, or down" [9].
- Patch 2.8 (26 Apr 2023): "Many weapons were able to land hits earlier than intended due to tracers encompassing the handle of the weapon"; "Adjusted tracers for all weapons to address handle hits and further swing-throughs discovered"; for one weapon, "Extended tracer duration by a few frames" [8].

Whether Chivalry 2 decides hits on the attacker's client or on the server is not published (the player claims I found, "hit detection is client-side (attacker)", concern Chivalry: Medieval Warfare and are not verified).

**Mount & Blade II: Bannerlord (TaleWorlds).** The tracing method is not published. The game's data files give each attack a collision window as a fraction of its animation, e.g. `onehanded_thrust` with `collision_check_starting_percent="0.33"` and `collision_check_ending_percent="0.51"` [15] (community mod file). A mod called "Fix Fast Swing Melee Contact" widens the window to 0.01–0.99 so very fast swings register (not verified: Nexus Mods refused the fetch; seen only through the search engine).

**Kingdom Come: Deliverance (Warhorse, CryEngine).** Combat programmer Peter Man: "We realised we had to base the system on physics, and procedural animation. We've developed special algorithms that help the animation to solve problems with the collision of weapons"; the article adds that enemies have 36 zones you can strike [16]. The tracing method is not published.

**Dark Souls / Elden Ring / Sekiro (FromSoftware).** Not published by FromSoftware. Data-mined parameters show attack hitboxes as spheres or capsules: each hit slot has a radius and one or two "dummy poly" points on the model; with the second point set to -1 the hitbox is a sphere, otherwise a capsule; Elden Ring has 16 hit slots per attack [17] (community). Whether these volumes are swept between frames is not verified.

**For Honor (Ubisoft Montreal).** Hit geometry is not published. The GDC 2019 talk describes a "non-authoritative architecture", a deterministic simulation that uses time travel (rollback) for responsiveness, chosen because a traditional model would make it hard to keep "fight precision and fairness" with 8 players and about a hundred NPCs [18]. Players block and attack in one of three directions (left, right, top) [20]. The director said "your exact position is much more important, and your timing is much more important than in a shooter" [19].

**Star Wars Jedi: Fallen Order / Survivor (Respawn).** Hit detection is not published. A 2020 GDC talk on physical animation covers "PhysX parameters, Continuous Collision Detection, Partial Velocity Drive" for character motion, not for hits [22][67]. Difficulty changes the timing windows for reactions, not health ("the reduced window for reactions and timings") [21].

**Star Wars Battlefront II (2017, DICE).** Not published; update 1.37's notes say: "With the increase in hit detection registration for lightsaber swings at various elevations, dodging can result in still getting hit on occasion", and fix "an issue that would cause a lightsaber Hero to deal damage to a blocking enemy who is standing behind them" [23].

**Hellish Quart (Kubold, Unity).** Swords are physical: "Sword fighting using active ragdolls and physical sword collisions"; "the swords actually physically clash and block each other, using the game engine's physics simulation" [24]. The release notes are a record of fighting tunnelling and missed detections of thin, fast blades [25][26][27]:

- 2022.05.25.0: "Increased sword collision detection radius to prevent physics freezing for a moment because of unsolvable scenarios".
- 2022.09.15.0: "The game's physics clock now automatically syncs to your monitor's refresh rate"; "it will set physics refresh rate to half of your monitor's refresh rate"; "increased physics collision detection offset to adjust to a the new faster max angular speed".
- 2023.01.08.0: "Greatly increased the physics solving iterations per frame"; "Lowered down the maximum angular velocity of all swords"; a tip detector "should now detect Hitboxes even if it is already stuck inside one".
- 2025.11.21.1: "edge hit colliders are now very thin and divided to front edge and back edge".
- 2025.11.28.0: "Added a third, backup hit detector to swords to decrease amount of missed detections on very fast swings at 60fps".
- 2026.06.30.0: the two collision modes renamed "More Animation" (formerly Stable) and "More Physics" (formerly Precise) [27]. (A December 2025 note moving cut detection from raycasts to Unity collision callbacks was seen only through the search engine: not verified.)
- 2026.07.03.0: "A bit larger global collision detection offset to ensure thin blades that move fast will collide at 60fps" [26].

**Blade & Sorcery (WarpFrog, Unity, VR).** Physics contacts decide hits: Update 4 (Feb 2019) "Reworked hit detection and improved collisions", "Fixed incorrect weapon velocity calculation when moving"; Update 5 (Apr 2019) "Damage now take into account the mass and torque of the weapon", "Swords can penetrate tougher material with enough force" [28]. Physics rate is not published.

**Overwatch melee (Blizzard).** Community data: Reinhardt's hammer hits "all enemies in a cone in front of Reinhardt", range 4 m, hitbox active for 0.208 s, and turning during the swing widens the area ("striking everyone in a 10 meter diameter rather than a 5 meter cone") [30]; quick melee has a 2.5 m range and is active for 0.128 s [31]. The July 2017 patch fixed a bug that "allowed players with higher latency to swing faster" and "multiple hit registration bugs in Reinhardt's Rocket Hammer" [29].

**Source engine melee (Valve, HL2 Deathmatch code).** Melee is instantaneous, not animation-driven: the server starts lag compensation, traces a line 64 units forward from the eye, and if that misses, sweeps a 32-unit cube (`BLUDGEON_HULL_DIM 16`) along the same path, rejecting targets outside a facing check (`dot < 0.70721f`) [38].

**Halo Infinite melee (343).** "In Halo, we choose to favor the shooter"; for melee, "we have systems that attempt to deal with these edge cases by performing similar latency compensation to what happens when a shot is taken", and "a special code path that should allow the melee to go through even if you died on the server"; the same compensation is "the reason that you sometimes see double back smacks", and lunges take different paths on the server and on each client ("melee phasing") [49]. Halo: Reach's GDC 2011 slides already list melee as "conceptually very simple" but "in practice it's not", with "client melee strikes were sometimes (rarely) ignored by the host" in the public beta [47].

**Naraka: Bladepoint.** Not published (only player discussions found).

### 1.3 Weapon against weapon: parries, blocks, clashes

- **Mordhau.** In 2016: "Parrying occurs once the weapon strikes a player that's in a parry state, and is aiming at one of the weapon's traces, with some angle tolerance"; the developer also described the simpler alternative (a small collider in front of the player, hit by the weapon tracer, counts as a parry) and said they dropped it because they "wanted more control over the parrying process" [3]. By 2021 the game has "block and forward block colliders" (`m.VisualizeBlockCollider`) and the armory stat "Block view tolerance" was removed "since it's no longer used" [5]; Patch #20 reduced the "Max parry angle" to 70 [6]. A chamber is throwing "your own attack along the same angle as the incoming one, just before it connects" [68] (community).
- **Chivalry 2.** Not published; players describe a "parry box" (community, not verified).
- **For Honor.** Blocking is a guard direction state (three directions) [20].
- **Hellish Quart, Blade & Sorcery, Kingdom Come.** Blade-on-blade contact is resolved by the physics engine [24][28][16].
- **Elden Ring.** The attack parameters carry parry flags (`isDisableParry`, `parryForwardOffset`) [17]; the mechanism is not published.
- **Star Wars Jedi / Battlefront II.** Timing windows and a blocking state; Battlefront II patch notes fix blocks that failed from above or behind [21][23].

### 1.4 Tunnelling and ghost hits in practice

- Discrete colliders miss fast swings: the Unreal thread's weapon collider "wouldn't register a hit against the other player reliably" at fast animation speeds [12]; the plugin page says colliders "are framerate dependent, resulting in possible missed hits" [14].
- Previous-to-current tracing is the standard fix [1][11][12]; when the sampling interval grows, precision drops and sub-steps restore it [11].
- Physics engines tunnel with thin, fast, rotating blades: Hellish Quart widened detection offsets, added a backup detector, capped angular speed and tied the physics clock to the display rate [25][26].
- Ghost hits come from views that differ from the authority: Mordhau's kick "look smoothing" caused ghost hits [5]; Chivalry 2 removed "early tracers" and fixed first/third-person tracer misalignment [10]. Speculative CCD in physics engines can create "ghost collisions" too [53][61].

---

## 2. Skinned-model hit detection in shooters

### 2.1 Hitboxes per bone versus per-triangle

- **Source (Valve).** `CBaseAnimating::TestHitboxes` reads the cached bone matrices and calls `TraceToStudio(... set, hitboxbones ...)` against the model's hitbox set; each hitbox references a bone (`set->pHitbox( hitboxIndex )->bone`) and has a box `bbmin`/`bbmax`; bones for hit tests are built with `BONE_USED_BY_HITBOX | BONE_USED_BY_ATTACHMENT` [37].
- **Counter-Strike 2.** A community analysis found that all hitboxes are now capsules (hands and feet were boxes in CS:GO) and that all player models share the same hitbox sizes [43] (secondary/community; no Valve document).
- **Doom 3 (id Software, GPL code).** Traces can test the exact render model: `TraceRenderModel` checks the bounds first, then "test with exact render model", and stores the joint number in the trace result ("trace.c.id will be the joint number") [65]. Rotation sweeps skip render models ("no rotational collision with render models") [65]. This is the closest published precedent to Ghoul2's per-triangle trace.
- **Unreal Engine.** A skeletal mesh can enable per-poly collision ("Uses skinned data for collision data"), with a separate `BodySetup` "Used for per poly collision" [59]; the normal path is the physics asset's simple bodies.
- **FromSoftware.** Attack volumes are spheres/capsules on model points [17] (see 1.2).

### 2.2 How hitboxes follow animation and how the server rewinds them

- **Bernier (Valve, GDC 2001).** Lag compensation moves the other players "backwards in time to exactly where they were when the current player's user command was created", accounting for "both connection latency and the interpolation amount the client was using", may need to rewind other state ("alive or dead", "ducking"), then executes the command and restores everyone [39]. It is "a game design tradeoff": a lagged attacker can appear to shoot "around a corner" [39]. Projectiles were not lag compensated in Half-Life [39].
- **Source SDK 2013 code.** Each lag record stores flags, origin, angles, pre-scaled bounds, simulation time, every animation overlay layer (cycle, order, sequence, weight), the master sequence and cycle, and pose parameters [35]. The rewind time is latency plus interpolation, clamped to `sv_maxunlag` (default `"1.0"` s); between two records the origin is lerped with `frac`, and with `sv_lagflushbonecache` (default 1) the bone cache is invalidated so bones are rebuilt from the rewound animation state [35]. Players are only rewound if they are within `1.5 * MaxSpeed() * sv_maxunlag` or inside a 45° cone in front of the attacker [36].
- **VALORANT (Riot).** "Hit registration in VALORANT works by saving player positions and animation state in a historical buffer"; "To properly figure out if a shot hit or not, we need to run the same animations on the server" [45]. They first animated every frame, then "we could animate every 4th frame" and "in the event of a rewind we could lerp between the saved animations", cutting animation cost 75 %; animation is turned off during the buy phase (another 33 %) [45]. Rewind is limited: "Without limits, a player with 500ms latency could kill you a half second after you'd moved behind cover" [44]. Servers run at 128 ticks [44].
- **Overwatch (Blizzard, GDC 2017).** A translated transcript: hit determination is handled on the client; the server rolls the target back "to the frame you were in when the attacker reported it", including doors, platforms and the payload; a bounding volume around each hero covers "the character's total movement in the last half second", so only heroes whose volume the shot crosses are rewound; above 220 ms of ping some hits are not predicted and wait for the server [33] (S). A secondary article states the same broadphase and the 220 ms clamp, describing it as a switch to extrapolation [34]. Command frames are 16 ms [33][34].
- **Apex Legends (Respawn).** Servers run at 20 Hz and "save the full world state on each tick"; the rewind system "constantly rolls back the world state to see if your shot hit someone"; latency "nonsense can't be eliminated, only transferred between one player or another" and "is distributed symmetrically" [46].
- **Halo: Reach (Bungie).** The host is "authoritative over dealing damage"; shots are sent target-relative ("I shot directly at the head of this player") [47][48]. Measured limits: "100 ms/200 ms" maximum latency for close-quarters play (tournament/casual) against "133 ms/300 ms" for ranged play; 10 Hz minimum packet rate [47].
- **Rainbow Six Siege (Ubisoft).** "all shots need to be validated by the server"; around 100–140 ms ping triggers "additional validation steps"; around 400–500 ms "almost all of your hits will be rejected" [50].
- **Unreal Engine 5.** "Unreal Engine 5 doesn't provide any functionality for performing lag compensation"; Epic's ShooterGame and Lyra samples use client-authoritative hit detection [51]. Rewinding needs location, rotation, "animation pose (or enough information to derive it)" and a server timestamp, and the client must render players only from data the server can reconstruct [51].
- **Counter-Strike 2.** The sub-tick system makes the server use the instant of each input inside a tick ("precise actions between ticks"), and Valve locks servers at 64 ticks [42]; Valve's patch notes keep tuning it, e.g. "Sub-tick timing improvements to various systems including grenade throw animations and revolver firing" (30 Nov 2023) [40], and "Fixed a case mid-spray where lag compensation would rewind target hitboxes further into the past than what was on screen" (Nov 2024) [41]. (counter-strike.net/cs2, Valve's own sub-tick page, rendered only its title for the fetcher.)

### 2.3 Precision problems reported by developers

- The server cannot always rebuild the client's pose: "it is impossible for the server to accurately recreate the pose of the character as seen by a client" with Unreal's default replication; "characters will be in places they never were on the server" [51].
- Animation that differs between client and server breaks hits: Mordhau removed root translation from movement animations on the server [4]; ragdolls registered hits "as if they were standing upright" [5]; Chivalry 2 fixed first/third-person tracer misalignment [10]; Halo: Reach's assassinations: "Animation didn't always fit in the predicted positions on client machines" [47].
- Rewind time errors: CS2 rewound hitboxes "further into the past than what was on screen" [41].
- Latency-dependent behaviour: Overwatch's hammer swung faster with higher latency [29].

---

## 3. Continuous collision for a moving segment or capsule

### 3.1 What engine CCD does and does not cover

- **Unity.** Sweep-based CCD "can only carry out a linear (or directional) sweep, and not an angular (or rotational) sweep" and so "cannot predict collisions that might happen if the physics body rotates"; it "can have a significant impact on performance" [52]. Speculative CCD "expands the broad-phase AABB based on both the object's linear and angular motion", is cheaper, but can cause "ghost collision" and can still tunnel [53].
- **PhysX 5.** Sweep-based CCD "operates using only linear motion" and runs a finite number of CCD substeps (default 1) and "drops any remaining time"; speculative CCD "can catch missed contacts generated by fast angular motions" [54].
- **Jolt.** `LinearCast` motion quality casts the shape after integration and places the body back at the hit ("time stealing"); "Fast rotating long objects are also to be avoided", because the cast rotates the object fully at the start of the step and "there is a chance that the object misses a collision because it rotated through it" [55].
- **Unreal.** Physics substepping splits a frame into `ceil(dt / maxdt)` substeps [60] (community explanation).

**Analysis.** A lightsaber is exactly the "fast rotating long object" these engines warn about. Their CCD is built to keep debris out of walls, not to decide damage along a rotating blade; a saber game needs its own swept test.

### 3.2 Time of impact by conservative advancement (rigid shapes)

Catto (GDC 2013) lists four ways to compute a time of impact: ray casts, linear shape casts (ignore rotation), conservative advancement (handles rotation, accurate) and brute force (sweeping every feature, O(N^3) in 3D, "horribly expensive") [61]. Conservative advancement bounds the approach speed by the relative linear velocity plus `|ω|·r` for each body (r = the shape's maximal radius) and advances by `distance / bound`; it is safe but "I found many cases where CA would need hundreds of iterations to converge" and it is "often too conservative when shapes are close together" [61]. His bilateral advancement uses a separating axis so the separation can go negative, brackets the root and solves it with mixed bisection / false position; it can miss "glancing collisions" where a shape rotates in and out within the step, which he judges acceptable for keeping objects in the world [61]. It handles convex polygons, segments and points, and capsules "by adding a uniform radius" [61]. Earlier, for Tomb Raider: Legend, ray casts forced him to "limit the aspect ratio of shapes ... to prevent tunneling" [61]. Diablo 3 used continuous collision only between dynamic and static objects "since this is expensive" [61].

### 3.3 Articulated (skeletal) bodies

Zhang, Redon, Lee and Kim (SIGGRAPH 2007) generalise conservative advancement to articulated models: from two configurations they build "a continuous motion with constant translational and rotational velocities for each link", bound each link's motion with Taylor models, cull links, and report the first time of contact; a 15-link, 20K-triangle mannequin against a 101K-triangle environment takes 1.22 ms on average on a 3.6 GHz Pentium 4, more than an order of magnitude faster than Redon et al. 2004 (0.26 ms against 3.92 ms in one comparison) [62].

### 3.4 Deforming triangles (skinned meshes)

For triangles whose vertices move, the standard test solves a cubic polynomial per vertex-face and edge-edge pair; Brochu, Edwards and Bridson note it "is vulnerable to rounding error, requiring the use of ad hoc tolerances" and is fragile in near-planar cases, and give a geometrically exact alternative that runs as fast in typical simulations [64]. Interactive CCD for deforming meshes (Tang, Curtis, Yoon, Manocha, 2008) reports 45 ms per frame for a 40K-triangle dancing character, 9.4 ms for a 5K-triangle scene [63] (2008 hardware).

**Analysis.** Exact swept tests against moving skinned triangles are research-grade and cost milliseconds per character; swept tests against per-bone capsules (rigid links moving with constant velocities between samples, as in [62]) are cheap and well understood.

---

## 4. Measured costs and trade-offs

| Item | Measure | Source |
|---|---|---|
| VALORANT server animation for rewind | animating every 4th frame and lerping on rewind cut animation cost 75 %; off during buy phase, a further 33 % over a round; server frame from 50 ms to under 2 ms, budget 2.34 ms | [45] |
| Overwatch rewind broadphase | half-second movement bounds per hero; only heroes the shot crosses are rewound | [33][34] |
| Source rewind filter | only players within 1.5 × max speed × 1 s, or in a 45° cone, are rewound | [36] |
| Apex tick rate | 20 Hz ≈ 5 frames of delay, 60 Hz ≈ 3 frames, for triple the bandwidth and CPU | [46] |
| Chivalry: 10 traced points per weapon | "no major performance hit" | [1] |
| Conservative advancement | can need hundreds of iterations; halving the gap doubles them | [61] |
| Articulated CCD (CATCH) | 1.22 ms, 20K-triangle 15-link model against 101K triangles, 2007 PC | [62] |
| Deforming-mesh CCD (ICCD) | 45 ms per frame, 40K triangles, 2008 PC | [63] |
| Sweep CCD in Unity | "significant impact on performance" when widely used | [52] |
| Diablo 3 | CCD only dynamic vs static because of cost | [61] |
| Mordhau server tick | higher tick rate costs CPU (128 "requires significantly more CPU") | [7] |

Per-triangle hit tests in shipped shooters: no measured cost published (not verified). Microseconds per Ghoul2 trace: not published anywhere I found; ModernJK must measure its own.

---

## 5. Summary table

| Game | Weapon sampling | Swept shape | Target representation | Rate | Anti-tunnelling | Parry detection | Source labels |
|---|---|---|---|---|---|---|---|
| Chivalry: Medieval Warfare | 10 points from tip/hilt sockets, every tick | line per point, previous tick to current tick | not stated | per server tick (value not stated) | previous-to-current lines | not stated | P [1][2] (fetch refused, read via search) |
| Chivalry 2 | tracers over attack windows, separate 1p/3p | not published | not published | not published | tracer windows tuned in frames | "parry box" (players' claim) | P [8], S [9][10], C |
| Mordhau | several tracers along the weapon in the release phase; tip traces | not published (traces per tick implied) | player hitboxes (not detailed) | server tick, 30–128 Hz configurable | authoritative tracers matched to 1p animation; ping compensation | 2016: hit on a player in parry state aimed at the traces with angle tolerance; 2021: block and forward-block colliders; max parry angle 70° | P [3][4][5][6], S [13], C [7] |
| Life is Feudal: MMO | nodes on the weapon | ray per node, previous tick to current | hitboxes of players, horses, buildings | per server tick plus animation sub-ticks | swing animation simulated several times per tick, extra interpolation | not stated | P [11] |
| Bannerlord | collision window as a fraction of the attack animation | not published | not published | not published | modders widen the window for fast swings | not published | C [15] |
| Kingdom Come: Deliverance | physics and procedural animation | not published | 36 strike zones | not published | "special algorithms" for weapon collision | physics | S [16] |
| Dark Souls / Elden Ring / Sekiro | sphere or capsule per hit slot on model points, timed by animation | sweep not verified | not published | not published | not verified | parry flags in attack data | C [17] |
| For Honor | not published | not published | not published | deterministic simulation with rollback | not published | guard direction state | P [18], S [19][20] |
| Star Wars Jedi: Fallen Order / Survivor | not published | not published | not published | not published | not published | timing windows by difficulty | S [21][22] |
| Star Wars Battlefront II (2017) | not published | not published | not published | not published | not published | blocking state (fixes for blocks from behind/above) | S [23] |
| Hellish Quart | physical blade colliders; raycasts or collision callbacks by mode | physics contacts | character colliders/hitboxes | physics clock = half the monitor refresh | larger detection offset, backup detector, thin colliders, capped angular speed, more solver iterations | physical blade collisions | P [24][26], P via copies [25][27] |
| Blade & Sorcery | physical weapon colliders | physics contacts | ragdoll part colliders with materials | not published | not published | physical | P [28] |
| Overwatch melee | volume active 0.128 s (quick melee), 0.208 s (hammer) | cone | hero hitboxes | 16 ms command frames | n/a | n/a | C [30][31], P [29][32], S [33][34] |
| Source (HL2DM melee) | instant, at the attack | line, then 32-unit cube sweep, 64 units | per-bone boxes | per user command | n/a | n/a | P [37][38] |
| Halo Infinite melee | lunge | not published | not published | not published | latency compensation like shots | n/a | P [49] |
| Source (shots) | instant ray | line | per-bone boxes, rewound with animation layers | 1 s rewind max | n/a | n/a | P [35][36][37][39] |
| Counter-Strike 2 | instant ray at the sub-tick instant | line | capsules (community analysis) | 64 Hz plus sub-tick times | n/a | n/a | P [40], S [41][42][43] |
| VALORANT | instant ray | line | positions and animation state in a history buffer | 128 Hz; animation every 4th frame, lerped | n/a | n/a | P [44][45] |
| Overwatch (shots) | client hit determination, server rewind | line | rewound heroes, half-second broadphase | 16 ms | n/a | n/a | P [32], S [33][34] |
| Apex Legends | rewind of full world state | line | not published | 20 Hz | n/a | n/a | P [46] |

---

## 6. Design lessons for a saber game (precision, reactivity, equality, speed)

1. **Trace the swept path, and sample it from the animation, not by linear interpolation of 50 ms samples.** Every published melee system traces from the previous to the current position of points on the weapon [1][11][12]. When the interval between samples grew, Life is Feudal lost precision and fixed it by evaluating the swing animation several times inside one tick [11].
   **Analysis.** A straight line between two samples of a point on a rotating blade is a chord of its arc; for a blade of length L turning by θ between samples, the chord passes up to L·(1 − cos(θ/2)) inside the true arc. For L = 40 units this is 11.7 units at θ = 90°, 3.0 at 45°, 0.77 at 22.5°, 0.19 at 11.25°. The number of sub-steps can be chosen per swing from the angle covered and a tolerance, as the Unreal plugin does for distance [14]. At ModernJK's 100 Hz server tick, sampling the blade at every tick instead of every 50 ms divides θ by 5 and the chord error by about 25; sub-steps on top of that can be bounded by the angle.

2. **Do not rely on generic physics CCD for a rotating blade.** Unity's and PhysX's sweep CCD are linear only [52][54]; Jolt warns that fast rotating long objects can rotate through a collision [55]; Catto's fast algorithm can miss glancing collisions [61]. Options for the blade against a target (analysis, built on [61]):
   - a. Sub-stepped previous-to-current traces (quads or comb of lines) at a bounded angle per sub-step (simplest; precision set by the tolerance).
   - b. Conservative advancement between the blade (a thin capsule: Catto handles capsules by a radius [61]) and each target capsule, with the angular term `|ω|·r` in the bound [61] (exact first contact; iteration count can spike [61]).
   - c. Bilateral advancement (separating axis plus bracketed root finding) [61] (fewer iterations; misses only glancing contacts within one sub-step).

3. **Move the target with the blade.** The target also animates between samples. CATCH interpolates each link with constant linear and angular velocity between two configurations [62]; VALORANT lerps between saved animations [45]; Source lerps origin and animation layers then rebuilds bones [35]. **Analysis.** Testing the blade's sweep against the target at the end pose only can miss limbs that moved into the sweep and hit limbs that moved out of it (ghost hits); evaluating attacker and target at the same sub-step times removes that class of error.

4. **Target representation: triangles for location, capsules for the decision, or both with a broadphase.** Shooters test per-bone volumes (Source boxes [37], CS2 capsules [43]); Doom 3 traced exact render models and returned the joint [65]; Unreal keeps per-poly skeletal collision as a separate option [59]. Exact CCD against deforming triangles costs milliseconds per character [63][64]; against rigid links it costs fractions of a millisecond to about a millisecond [62]. Options (analysis):
   - a. Keep Ghoul2 per-triangle tests (most precise "what you see"), but cull first with a swept bounding volume per player (as Overwatch's half-second bounds [33][34]) and skin only the bones the sweep can reach.
   - b. Per-bone capsules fitted to the Ghoul2 mesh for the hit decision (swept tests are cheap and closed-form or CA), triangles only to refine the hit point.
   - c. Capsules only (cheapest, deterministic, but the visible mesh and the hit shape differ; CS2 made all models share one hitbox set for fairness [43]).

5. **Equality: hit sampling must not depend on any client's frame rate.** Unreal's Notify Tick runs per animation update [56]; frame-driven traces are "super frame dependent" [12]; Hellish Quart ties its physics clock to the display and adds detectors "at 60fps" [25][26]; Overwatch's hammer swung faster at higher latency until fixed [29]. **Analysis.** Server-side sampling at fixed times derived from the swing's start time (a sub-tick timestamp, as CS2 does for shots [42]) gives every player the same blade path whatever their frame rate.

6. **One animation evaluation, shared by client and server.** Ghost hits and misses came from first/third-person mismatches [4][10], client-only smoothing [5], ragdoll pose errors [5] and poses the server could not rebuild [51]. Clients must draw only states the server can reconstruct [51].

7. **Latency: decide what to favour, and cap it.** Lag compensation is "a game design tradeoff" [39]. Halo Infinite compensates melee like shots and gets double back smacks when both clients saw their own hit [49]; Halo: Reach's own limit for close-quarters play was 100 ms (tournament) against 133 ms for ranged [47]; VALORANT, Overwatch and Rainbow Six cap or validate high-latency hits [44][33][50]; For Honor chose deterministic rollback for "precision and fairness" in sword fights [18] (rollback "uses input prediction and speculative execution to send player inputs to the game immediately" [66]); Apex says the latency cost can only be moved between players, and distributes it symmetrically [46]. **Analysis.** In a saber duel both blades matter (attack and block), so rewinding only the target to the attacker's view lets each attacker win on his own screen; deciding blade-against-blade in one server timeline, with any rewind limited to the body and capped, keeps the outcome identical for both players.

8. **Parry and clash detection: geometry for contact, state for intent.** Mordhau moved from "aim angle tolerance" to explicit block colliders and a max parry angle [3][5][6]; physics games let blades collide physically but fight tunnelling and frame-rate dependence [25][26]. **Analysis.** Two blades are two moving segments; the same swept segment-segment test (sub-steps or CA with both angular velocities) gives the first contact time and point, and the game state (block, parry, attack) decides the outcome.

9. **Ghost hits from inflated volumes.** Speculative contacts and enlarged volumes produce ghost collisions [53][61]; Chivalry 2's handle-covering tracers landed hits too early [8]. Inflated volumes belong in the broadphase only; the damage decision uses the exact sweep.

10. **Speed.** Rewind and test only what can be hit (practice of the cited games): broadphase volumes [33][34], cone and distance filters [36]; animate on the server only when it matters and interpolate between stored poses [45]; budget conservative advancement iterations (fallback to discrete on failure, as Catto does) [61].

---

## 7. Not published / not verified

- Not published: Chivalry 2 hit authority and tracer geometry; For Honor hit geometry; Bannerlord, Kingdom Come, FromSoftware, Jedi: Fallen Order / Survivor, Battlefront II and Naraka tracing methods; Blade & Sorcery and Hellish Quart physics step rates; Overwatch's exact rewind window; any per-triangle hit-test cost in a shipped shooter.
- Not verified (claims seen, no fetchable confirmation): Mordhau's default server tick rate (hosts disagree: 30 or 60); Hellish Quart's December 2025 switch to collision callbacks; the Bannerlord fast-swing mod's values; whether FromSoftware sweeps its attack volumes; Elden Ring attacker-side hit decisions (player claims only); Quake 4 returning from Doom 3's per-polygon tests to hitboxes (forum quote only).

---

## 8. Sources

Fetched 2026-11-29/30 unless stated.

1. Torn Banner (posted by Tibberius), "Developer Blog #1 - Hit Detection", ModDB, 17 Apr 2011. https://www.moddb.com/games/chivalry/news/developer-blog-1-hit-detection — **P**. Direct fetch refused (HTTP 403); content read only through the search engine's copy (two searches gave consistent quotes).
2. Torn Banner, "Your Questions... Answered!", IndieDB/ModDB, 2011 (exact date not seen). https://www.indiedb.com/games/chivalry/news/your-questions-answered — **P**. Direct fetch refused (403); read only through the search engine.
3. mar0x (Triternion), posts of 19 Dec 2015 and 1 Mar 2016 in the "Mordhau" thread, Epic Developer Community Forums. https://forums.unrealengine.com/t/mordhau/50400 — **P**.
4. Triternion, "Alpha Build #6 - 9/25/2017", Steam group announcement, 25 Sep 2017. https://steamcommunity.com/groups/mordhau/announcements/detail/1478727831101050242 — **P**.
5. Triternion, Mordhau Steam news: Patch #20 (7 Dec 2020), Patch #21 (14 Apr 2021), Hotfix 1 (16 Apr 2021), Hotfix 2 (21 Apr 2021). https://store.steampowered.com/news/posts/?feed=steam_community_announcements&appids=629760&appgroupname=MORDHAU&enddate=1619179834 — **P**.
6. Mordhau Patch #20 changelog, copy on allpatchnotes.com, 7 Dec 2020. https://allpatchnotes.com/g/mordhau/new-map-improved-combat-and-exciting-skins — **P** text via copy.
7. Host Havoc knowledge base, "How to change your tick rate on your Mordhau server", date not shown. https://hosthavoc.com/billing/knowledgebase/247/ — **C**.
8. Torn Banner, Chivalry 2 Raiding Party Update 2.8 patch notes, 26 Apr 2023. https://chivalry2.com/2023/04/26/patch-notes-2-8/ — **P**.
9. MP1st, Chivalry 2 Update 1.23 / patch 2.7.0 notes, 30 Nov 2022. https://mp1st.com/news/chivalry-2-update-1-23-released-for-winter-update-patch-2-7-0-this-nov-30 — **S** (repost of patch notes).
10. PlayStation Universe, Chivalry 2 Update 1.12 (patch 2.3), 7 Dec 2021. https://www.psu.com/news/chivalry-2-update-1-12-dishes-out-merry-chivmas-content-ps5-crash-fixes/ — **S** (repost of patch notes).
11. Bitbox, Life is Feudal: MMO "(Dev News #88) The Art of Proper Weapon Simulation and the Road Forward" and patch 0.11.3.1 "Melee Hit Detection...", Steam, 26 Jan 2018. https://store.steampowered.com/news/posts/?appids=700030&enddate=1517022100 — **P**.
12. "[System Design] Hit Detection", Epic Developer Community Forums, Nov 2015 – Mar 2016. https://forums.unrealengine.com/t/system-design-hit-detection/337799 — **C**.
13. Daan Coppens, "Reactive Melee Combat: an Unreal Engine 4 IK-based animation solution" (student paper, date not shown; cites Mordhau's Development Blog #2 of 29 Mar 2016). https://assets.ctfassets.net/y4twieuxp19i/2wqlZuwkIgg86cCckQcQYY/25e752b714b77289fa2262400a3c99db/Paper.pdf — **S**.
14. Panthera Digital, "Enhanced Melee Trace for UE5", itch.io product page, date not shown. https://pantheradigital.itch.io/enhanced-melee-trace-for-ue5 — **C**.
15. Fellow93, RealisticBattleProject, `RBMXML/RBM_spear_combat_parameters.xml` (Bannerlord mod data), GitHub. https://github.com/Fellow93/RealisticBattleProject/blob/master/RBMXML/RBM_spear_combat_parameters.xml — **C**.
16. Nick Horth, "See how Warhorse came up with the tense sword duels of Kingdom Come: Deliverance", GameWatcher, 13 Aug 2015. https://www.gamewatcher.com/2015-13-08-see-how-warhorse-came-up-with-the-tense-sword-duels-of-kingdom-come-deliverance — **S**.
17. Souls Modding Wiki, "AtkParam", date not shown. https://soulsmodding.wikidot.com/param:atkparam — **C**.
18. Jennifer Henry (Ubisoft Montreal), "Back to the Future! Working with Deterministic Simulation in 'For Honor'", GDC 2019, GDC Vault abstract. https://www.gdcvault.com/play/1026322/Back-to-the-Future-Working — **P** (abstract only).
19. Cecilia D'Anastasio, "For Honor Is Finally Getting Dedicated Servers", Kotaku, 27 Jul 2017. https://kotaku.com/for-honor-is-finally-getting-dedicated-servers-1797301086 — **S**.
20. Wikipedia, "For Honor". https://en.wikipedia.org/wiki/For_Honor — **S**.
21. Stefan L, "Seven ways Star Wars Jedi: Fallen Order will surprise you", TheSixthAxis, 29 Oct 2019. https://www.thesixthaxis.com/2019/10/29/star-wars-jedi-fallen-order-dark-souls-easy-canon-prequel-lightsaber-combat-form/ — **S**.
22. 80.lv, "GDC 2020 Talk on Physical Animation in Star Wars Jedi: Fallen Order", 9 Sep 2020. https://80.lv/articles/gdc-2020-talk-on-physical-animation-in-star-wars-jedi-fallen-order — **S**.
23. Newsweek, "'Star Wars Battlefront 2' Update 1.37 ... Patch Notes" (DICE notes reproduced; date not shown on the page). https://www.newsweek.com/star-wars-battlefront-2-update-1-37-droid-new-cards-patch-notes-1456376 — **S**.
24. Kubold, Hellish Quart press kit. https://www.hellishquart.com/presskit — **P**.
25. GOG Database, Hellish Quart release notes (developer's notes, versions 2022.05.25.0 to 2026.03.23.0). https://www.gogdb.org/product/1731372333/releasenotes — **P** text via copy.
26. Kubold, Hellish Quart Steam news, update v.2026.07.03.0, 3 Jul 2026. https://steamcommunity.com/app/1000360/allnews/?l=english — **P**.
27. SteamPeaks, Hellish Quart patches (v.2026.06.26.2, v.2026.06.30.0). https://steampeaks.com/app/1000360/hellish-quart/patches — **P** text via copy.
28. WarpFrog, Blade & Sorcery Steam updates 4 (11 Feb 2019), 5 (5 Apr 2019), 6 (27 Jun 2019). https://store.steampowered.com/news/posts/?appids=629730&appgroupname=Blade+and+Sorcery&enddate=1562079036 — **P**.
29. Blizzard, Overwatch patch notes, 27 Jul 2017. https://overwatch.blizzard.com/en-us/news/patch-notes/live/2017/07/ — **P**.
30. Overwatch Wiki (weirdgloop), "Reinhardt". https://overwatch.weirdgloop.org/w/Reinhardt — **C**.
31. Overwatch Wiki (weirdgloop), "Quick melee", last edited 10 Oct 2026. https://overwatch.weirdgloop.org/w/Quick_melee — **C**.
32. Timothy Ford (Blizzard), "'Overwatch' Gameplay Architecture and Netcode", GDC 2017, GDC Vault abstract. https://gdcvault.com/play/1024001/-Overwatch-Gameplay-Architecture-and — **P** (abstract only).
33. Translated transcript of [32], "Overwatch's architecture is designed to synchronize with the web", Moment For Technology, date not shown. https://www.mo4tech.com/overwatchs-architecture-is-designed-to-synchronize-with-the-web.html — **S**.
34. Edgegap, "Game Backend Deep Dive – Overwatch", 2026 (page shows 17 Mar 2026; metadata 27 Nov 2026). https://edgegap.com/blog/game-backend-deep-dive-overwatch-2016-netcode-architecture-rollback — **S**.
35. Valve, Source SDK 2013, `src/game/server/player_lagcompensation.cpp`, master branch. https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/game/server/player_lagcompensation.cpp — **P** (code).
36. Valve, Source SDK 2013, `src/game/server/player.cpp` (`CBasePlayer::WantsLagCompensationOnEntity`), master. https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/game/server/player.cpp — **P** (code).
37. Valve, Source SDK 2013, `src/game/server/baseanimating.cpp` (`TestHitboxes`, `GetBoneCache`), master. https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/game/server/baseanimating.cpp — **P** (code).
38. Valve, Source SDK 2013, `src/game/shared/hl2mp/weapon_hl2mpbasebasebludgeon.cpp`, master. https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/game/shared/hl2mp/weapon_hl2mpbasebasebludgeon.cpp — **P** (code).
39. Yahn W. Bernier (Valve), "Latency Compensating Methods in Client/Server In-game Protocol Design and Optimization", GDC 2001 (PDF copy dated 2003). https://www.gamedevs.org/uploads/latency-compensation-in-client-server-protocols.pdf — **P**.
40. Valve, Counter-Strike 2 Steam patch notes, 2–30 Nov 2023. https://store.steampowered.com/news/posts/?feed=steam_community_announcements&appids=730&enddate=1701728544 — **P**.
41. HLTV, "Lag compensation change headlines CS2 update", 7 Nov 2024. https://www.hltv.org/news/40200/lag-compensation-change-headlines-cs2-update — **S** (repost of patch notes).
42. Dexerto, "What is sub-tick in Counter-Strike 2?", 2 Oct 2023. https://www.dexerto.com/counter-strike-2/counter-strike-2-sub-tick-updates-explained-2094004/ — **S**.
43. Fragster, "Changes in the Counter-Strike 2 hitbox" (analysis by Ansimist), 5 Apr 2023. https://www.fragster.com/changes-in-the-counter-strike-2-hitbox/ — **S/C**.
44. Matt deWet, David Straily (Riot), "Peeking into VALORANT's Netcode", 28 Jul 2020. https://www.riotgames.com/en/news/peeking-valorants-netcode — **P**.
45. Brent Randall (Riot), "VALORANT's 128-Tick Servers", 31 Aug 2020. https://www.riotgames.com/en/news/valorants-128-tick-servers — **P**.
46. Samy Duc (Respawn), "What Makes Apex Tick: A Developer Deep Dive into Servers and Netcode", 28 Apr 2021. https://www.ea.com/games/apex-legends/apex-legends/news/servers-netcode-developer-deep-dive — **P**.
47. David Aldridge (Bungie), "I Shot You First: Networking the Gameplay of Halo: Reach", GDC 2011 slides, hosted by slidetodoc. https://slidetodoc.com/i-shot-you-first-gameplay-networking-in-halo/ — **P** (slides via a third-party host).
48. David Rosen, "GDC Session Summary: Halo networking", Wolfire Games blog, 11 Mar 2011. https://www.wolfire.com/blog/2011/03/GDC-Session-Summary-Halo-networking/ — **S**.
49. Richard Watson (343 Industries), "Closer Look: Halo Infinite's Online Experience", Halo Waypoint, Feb 2022. https://www.halowaypoint.com/news/closer-look-halo-infinite-online-experience — **P**.
50. Ubisoft, "Dev Blog: Ping Abuse, Peeker's Advantage, and Next Steps", Rainbow Six Siege, 18 Oct 2017. https://www.ubisoft.com/en-us/game/rainbow-six/siege/news-updates/1su64agGqZZQWb0mBeJUem — **P**.
51. Jay Mattis (SnapNet), "Performing Lag Compensation in Unreal Engine 5", 21 Feb 2023. https://snapnet.dev/blog/performing-lag-compensation-in-unreal-engine-5/ — **P** for SnapNet's work, **S** about Unreal and Epic's samples.
52. Unity Manual 2022.3, "Sweep-based CCD". https://docs.unity3d.com/2022.3/Documentation/Manual/sweep-based-ccd.html — **P**.
53. Unity Manual 2021.3, "Speculative CCD". https://docs.unity3d.com/2021.3/Documentation/Manual/speculative-ccd.html — **P**.
54. NVIDIA, PhysX 5.1.2 documentation, "Advanced Collision Detection". https://nvidia-omniverse.github.io/PhysX/physx/5.1.2/docs/AdvancedCollisionDetection.html — **P**.
55. Jorrit Rouwe, Jolt Physics, `Docs/Architecture.md`, master. https://github.com/jrouwe/JoltPhysics/blob/master/Docs/Architecture.md — **P**.
56. Epic Games, "Animation Notifications (Notifies)", Unreal Engine 4.27 documentation. https://dev.epicgames.com/documentation/en-us/unreal-engine/animation-notifications-notifies?application_version=4.27 — **P**.
57. Epic Games, "Traces Overview", Unreal Engine 4.27 documentation. https://dev.epicgames.com/documentation/en-us/unreal-engine/traces-overview?application_version=4.27 — **P**.
58. Epic Games, `unreal.VisibilityBasedAnimTickOption`, Unreal Python API 5.6. https://dev.epicgames.com/documentation/en-us/unreal-engine/python-api/class/VisibilityBasedAnimTickOption?application_version=5.6 — **P**.
59. Epic Games, `USkeletalMeshComponent` API (UE 5.7), copy in the mcp-unreal repository. https://github.com/remiphilippe/mcp-unreal/blob/main/docs/ue5.7/api/USkeletalMeshComponent.md — **P** text via copy.
60. Giuseppe, "Everything you always wanted to know about Unreal Engine physics (but were afraid to ask)", A Clockwork Berry, 24 Jan 2016. https://www.aclockworkberry.com/unreal-engine-substepping/ — **C**.
61. Erin Catto (Blizzard), "Continuous Collision", GDC 2013 (slides with notes). https://box2d.org/files/ErinCatto_ContinuousCollision_GDC2013.pdf — **P**.
62. Xinyu Zhang, Stephane Redon, Minkyoung Lee, Young J. Kim, "Continuous Collision Detection for Articulated Models using Taylor Models and Temporal Culling", SIGGRAPH 2007. https://graphics.ewha.ac.kr/projects/details/CATCH/main.pdf — **P**.
63. Min Tang, Sean Curtis, Sung-Eui Yoon, Dinesh Manocha, "Interactive Continuous Collision Detection between Deformable Models using Connectivity-Based Culling" (SPM 2008; IEEE TVCG 2009), project page. https://gamma.cs.unc.edu/CBC/ — **P**.
64. Tyson Brochu, Essex Edwards, Robert Bridson, "Efficient Geometrically Exact Continuous Collision Detection", SIGGRAPH 2012, project page. https://www.cs.ubc.ca/labs/imager/tr/2012/ExactContinuousCollisionDetection/BEB2012.html — **P**.
65. id Software, Doom 3 GPL source, `neo/game/physics/Clip.cpp` (`idClip::TraceRenderModel`). https://github.com/id-Software/DOOM-3/blob/master/neo/game/physics/Clip.cpp — **P** (code).
66. Tony Cannon, GGPO README. https://github.com/pond3r/ggpo — **P**.
67. Game Anim, "Physical Animation in Star Wars Jedi: Fallen Order", 10 Dec 2020 (talk by Bartlomiej Waszak, GDC 2020 Summer). https://www.gameanim.com/2020/12/10/physical-animation-in-star-wars-jedi-fallen-order/ — **S**.

68. Mordhau community site, "Combat Mechanics", no date shown (refers to game version 1.1.1). https://mordhaucommunity.org/docs/en/combat-mechanics/ — **C**.
