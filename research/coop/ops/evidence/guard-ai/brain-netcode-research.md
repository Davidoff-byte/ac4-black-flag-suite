# External NPC brain: netcode research (web, 2026-11-22)

Scope: published techniques relevant to the proposed design, where the mod acts as an external
"brain" for every guard (routine, placement, alert, combat actions), sends its decisions to both
games, and each engine plays them with native animation. Context measured by the project: about
42 ms host-to-guest action latency on the LAN rig after the fix (earlier 331 ms). Symptom on the guest:
counters cannot be timed, and guard hits do not line up with guard animations.

Rules for this file: every claim carries its source URL. **[UNSOURCED]** means I could not find a
primary or acceptable secondary source and the statement is my own reasoning or community lore.
**[SECONDARY]** means a third-party summary, not the developer. Nothing here is verified against
AC4 binaries. All AC4-specific statements in the recommendations are *unverified design hypotheses*
until the decompile and live probe agree (AGENTS.md rule).

Sources were reached on 2026-11-22. Several GDC Vault pages only expose the abstract; where a
talk's body could not be read, that is stated.

---

## 1. Scheduled / time-stamped command execution

### 1.1 Age of Empires: commands scheduled two turns ahead
- AoE I/II sent commands for execution two communication turns in the future: a command issued
  on turn 1000 runs on turn 1002, so the message has time to arrive and be acknowledged before it is
  needed. Turns were typically 200 ms. https://www.gamedeveloper.com/programming/1500-archers-on-a-28-8-network-programming-in-age-of-empires-and-beyond
- Turn length adapted. Each client reported its average frame time and its worst average ping; the
  host set a turn length of about one round trip, split into as many sim frames as the slowest
  machine could run. Turn length went up fast when latency rose and came down slowly. Same URL.
- Measured tolerance for RTS commands: about 250 ms command latency was not noticed, 250-500 ms was
  very playable, and above 500 ms was noticeable. A **steady** 500 ms felt better than latency that
  swung between 80 and 500 ms, which players called jerky. Same URL.
- Every client ran the same simulation from a shared seeded RNG plus the same timed commands, and
  checksums over world, pathing and targeting state caught desync. A desync stopped the game. Same URL.

### 1.2 Deterministic lockstep with a playout (jitter) buffer
- Fiedler's lockstep example plays each input at the first input's arrival time plus 100 ms, trading constant
  added latency for smooth playback despite jitter; the simulation can step at most 4 frames per
  render frame to catch up. https://gafferongames.com/post/deterministic_lockstep/
- Lockstep requires the same inputs, the same initial state and the same delta time, with results
  matching to the bit; different compilers, builds or floating-point optimisation can break it. Same URL.

### 1.3 Fighting games: fixed input delay plus rollback
- Delay-based netcode waits for both players' inputs before advancing. When latency varies, the
  game stalls and the added delay can stay high for seconds after the network recovers.
  https://words.infil.net/w02-netcode-p4.html
- Rollback games keep a **small fixed** input delay that never changes during the match. Killer
  Instinct and Injustice 2 use 3 frames for everyone; some titles let players pick 0-8 frames. The
  argument is that players adapt to a steady delay. Same URL. (At 60 fps, 3 frames is about 50 ms;
  that conversion is mine.)
- Mortal Kombat X's earlier delay-based netcode swung between 5 and 20 frames of delay.
  https://words.infil.net/w02-netcode-p3.html
- Under rollback, remote moves often appear a few frames into their startup, so the defender sees a
  shortened windup. https://words.infil.net/w02-netcode-p4.html
- Photon Quantum (a commercial deterministic rollback engine) says that adding a little input delay
  reduces predicted frames and mispredictions. It suggests a small `OffsetMin` such as 2 if you try
  it, and warns against changing input delay without testing. It hides corrections by lerping the
  view from the mispredicted to the corrected position.
  https://doc.photonengine.com/quantum/current/concepts-and-patterns/mispredictions-and-entity-views

### 1.4 For Honor: a global action clock, then a fixed offensive delay (most directly relevant)
- For Honor first aligned every player action to the next 100 ms tick of a global clock ("Time
  Snap"). That added a random 0/33/66 ms input delay and doubled as latency compensation. Players
  found stance changes inconsistent, so Time Snap was removed.
  https://www.ubisoft.com/en-ca/game/for-honor/news-updates/4qgcoZf3m61lpWD8GlN4JO/input-delay-in-for-honor
- Its replacement delays only **offensive** inputs (light, heavy, guard break, attack releases) by a
  fixed 33 ms. This cuts the part of an attack the defender never sees from 100 ms to 66 ms at
  100 ms latency. **Parries and counter guard breaks are exempt**, so defensive timing is unchanged.
  Same URL.
- Design goal: at least 100 ms between a successful and a failed block, because a 33 ms gap felt too
  tight to defenders. Same URL.

### 1.5 Halo / Destiny
- Halo 3 campaign co-op used synchronous lockstep: everyone confirms before the game advances, one
  slow connection lags everybody, and the guide says consistency is essential for AI. Multiplayer
  instead used a host-authoritative asynchronous model with prediction. [SECONDARY: fan guide
  marked Bungie-approved] https://halo.bungie.org/misc/networkguide.html
- A Bungie AI engineer (Max Dyckhoff) said network co-op needed every operation to be
  deterministic from the random seed plus player input, and that shared-thread data and
  uninitialised memory had to be removed. The interview does not name the title.
  https://halo.bungie.org/misc/kamikazegrunts.html
- Destiny (GDC 2015, Justin Truman) mixes peer-to-peer and cloud servers to get low-latency action
  with drop-in co-op. The talk covers host handoff at region boundaries and ungraceful migration.
  Only the abstract was readable. https://gdcvault.com/play/1022246/contactUs
- "I Shot You First: Networking the Gameplay of Halo: Reach" (GDC 2011, David Aldridge). Only the
  title page was readable, so I make no claims about its content. https://gdcvault.com/play/1014345/I-Shot-You-First-Networking
- Supreme Commander: fully synchronous peer-to-peer lockstep. A rejoining player needs a full copy
  of the state, and desync is detected rather than corrected.
  https://www.forrestthewoods.com/blog/synchronous_rts_engines_2_sync_harder/ ,
  https://www.gamedeveloper.com/design/opinion-synchronous-rts-engines-and-a-tale-of-desyncs

### 1.6 How much delay is acceptable: NPC actions vs player actions
- Claypool & Claypool (CACM 2006), Table 1: performance tolerance is about 100 ms for first-person
  avatar games, about 500 ms for third-person avatar games (sports, RPG) and about 1000 ms for
  omnipresent games (RTS). The paper ties sensitivity to the precision and deadline of the action.
  (Read from the WPI tech report PDF.) https://ftp.cs.wpi.edu/pub/techreports/pdf/06-13.pdf ;
  CACM version: https://cacm.acm.org/magazines/2006/11/5798-latency-and-player-actions-in-online-games
- Caveat [UNSOURCED, reasoning]: the 500 ms third-person figure comes from coarse actions (Madden
  carries, RPG combat time), not frame-tight parry windows. A counter window has a high-precision,
  short-deadline profile, which by the paper's own framework moves it toward the 100 ms class.
- **NPC decisions are not input latency** [UNSOURCED, reasoning]: no player is waiting on an
  NPC's decision, so delaying when it executes by D costs nothing on either screen, as long as both
  machines start the animation on the same tick. The only visible cost is that NPC reactions to
  *player* actions arrive D later, and that is bounded by the AoE and Claypool tolerances above.
  This is the core argument for scheduling NPC actions instead of sending them "now".

---

## 2. Melee hit resolution under latency

### 2.1 Favor the shooter (attacker) vs favor the defender
- Classic lag compensation favors the shooter: the server rewinds to the shooter's view, so a target
  who has just reached cover can still be hit. Gambetta calls this the least-bad option.
  https://www.gabrielgambetta.com/lag-compensation.html
- Valve keeps about 1 s of location and animation history and by default rewinds only players.
  [SECONDARY: search-result excerpt; the page returned 403 to the fetcher]
  https://developer.valvesoftware.com/wiki/Lag_Compensation
- Valorant: the server rewinds to the simulation time the client was viewing, but caps the rewind
  so a high-latency player cannot land kills long after the target is behind cover. Riot sized the
  128-tick servers partly to give defenders time to react. https://www.riotgames.com/en/news/peeking-valorants-netcode ,
  https://www.riotgames.com/en/news/valorants-128-tick-servers
- Overwatch's 2016 netcode generally favored the shooter in laggy conditions. [SECONDARY: press
  coverage of the Blizzard developer video] https://www.pcgamesn.com/overwatch/cute-stickers-and-little-cups-help-explain-the-overwatch-netcode
- **For Honor, a melee game, went the other way:** it delays offensive inputs by a fixed 33 ms and
  leaves parries undelayed, which tilts timing toward the defender.
  https://www.ubisoft.com/en-ca/game/for-honor/news-updates/4qgcoZf3m61lpWD8GlN4JO/input-delay-in-for-honor

### 2.2 Shipped titles named in the brief
- **For Honor**: 8 players and about a hundred NPCs on a non-authoritative architecture, described as
  a variant of deterministic simulation with "time travel" (rollback). Strict determinism produced
  desync bugs. Only the abstract was readable. https://gdcvault.com/play/1026077/Back-to-the-Future-Working
  Later, PvP moved to dedicated servers (removing host migration and resyncs). PvE, campaign and
  custom matches did not move at first.
  https://www.ubisoft.com/en-us/game/for-honor/news-updates/2HayRoZjbJzSEJAhJMpeF7/for-honor-now-on-dedicated-servers-on-all-platforms
- **Dark Souls / Elden Ring**: no FromSoftware technical source found. Players report that hits are
  judged from the attacker's view (getting hit while out of range on your own screen) and that
  latency lengthens effective roll i-frames. [UNSOURCED: community only]
  https://steamcommunity.com/app/1245620/discussions/0/3758850346171791546 ,
  https://www.nexusmods.com/darksouls3/mods/1021
- **Monster Hunter**: no Capcom technical source found. Players report quality depends on who hosts.
  [UNSOURCED: community only] https://steamcommunity.com/app/582010/discussions/0/1735462352474699890
- **Ghost of Tsushima Legends**: no netcode source found. Sucker Punch's blog covers enemy design
  for coordination only. [UNSOURCED for netcode] https://blog.playstation.com/2022/03/18/ghost-of-tsushima-legends-finding-the-fun-in-multiplayer/
- **Assassin's Creed Unity**: GDC 2015 "Networking Gameplay and AI in Assassin's Creed Unity"
  (Charles Lefebvre). It covers join-in-progress co-op with host migration in a streaming open world
  and replication of spawning, gameplay mechanisms and NPC AI. Its existing systems were not
  network-friendly. Only the abstract was readable, so **how Unity assigned NPC authority is
  UNSOURCED.** https://gdcvault.com/play/1022168/Networking-Gameplay-and-AI-in
- **AC Brotherhood MP**: no networking talk found. The GDC 2011 Brotherhood talk covers crowd AI and
  animation, not netcode. [UNSOURCED for netcode]
  https://gamedeveloper.com/design/video-ai-and-animation-in-i-assassin-s-creed-brotherhood-i-
- **Sifu**: single-player, so there is nothing to learn here. **Hitman**: no co-op melee netcode
  source found. [UNSOURCED]

### 2.3 Which side should decide whether a guest's counter succeeds?
- Sources point one way. For Honor protects the defender's parry timing
  (https://www.ubisoft.com/en-ca/game/for-honor/news-updates/4qgcoZf3m61lpWD8GlN4JO/input-delay-in-for-honor).
  Fiedler's distributed-physics design lets each player's own interactions apply locally, as if
  that player were the server, so they feel lag-free
  (https://gafferongames.com/post/networked_physics_in_virtual_reality/). Shooter-favoring games
  resolve on the actor's own screen within a rewind cap
  (https://www.riotgames.com/en/news/peeking-valorants-netcode).
- Applied to PvE co-op [UNSOURCED, synthesis]: the guest's own screen is the only place where the
  guest's timing exists, so the **guest should decide its own counter/parry/dodge against an NPC
  attack aimed at the guest**. The host acts as an arbiter with a cap (did that NPC have that attack
  in flight at that tick, within N ms?), not as the judge of timing. In PvE the "victim" of a
  generous guest decision is an NPC, so there is no one to feel cheated. That removes the main
  fairness objection to client-side resolution.

---

## 3. NPC authority models in co-op

| Model | Shipped / documented example | Pros | Cons for a hooked, non-deterministic engine |
|---|---|---|---|
| Host-authoritative AI, replicated to guests | Halo 3 MP host authorises damage and object creation ([SECONDARY] https://halo.bungie.org/misc/networkguide.html); AC Unity replicated NPC AI (abstract only, https://gdcvault.com/play/1022168/Networking-Gameplay-and-AI-in) | One truth, no desync class | Guest sees NPCs one-way latency late plus interp buffer; guest-targeted attacks arrive late; this is the current symptom |
| Distributed authority / ownership migration | Unity NGO distributed authority (https://docs.unity3d.com/Packages/com.unity.netcode.gameobjects@2.11/manual/terms-concepts/distributed-authority.html); Photon Fusion shared mode with master-client-owned objects (https://doc.photonengine.com/fusion/current/manual/shared-mode-master-client); FiveM/OneSync on GTA V (https://docs.fivem.net/docs/scripting-reference/onesync/) | The interacting player simulates without lag | Ownership churn; on handoff the new owner's engine must take over a running AI; Unity says the model is not suited to accurate predictive motion |
| Full deterministic lockstep | AoE (https://www.gamedeveloper.com/programming/1500-archers-on-a-28-8-network-programming-in-age-of-empires-and-beyond); Halo campaign ([SECONDARY] https://halo.bungie.org/misc/networkguide.html); For Honor (https://gdcvault.com/play/1026077/Back-to-the-Future-Working) | Bandwidth independent of NPC count | Needs bit-exact determinism (https://gafferongames.com/post/deterministic_lockstep/); a hooked retail engine with threads and frame-rate-dependent update cannot be made deterministic from outside |
| Replicated *decisions*, local execution | For Honor's "heroic" AI used a replicated decision system on top of the deterministic sim (https://gdcvault.com/play/1024035/contactUs) | Small messages; native animation; matches the proposed brain | Execution drifts because the engine is not deterministic, so periodic state correction is needed |

Details:
- Unity NGO distributed authority: the owner of an object is its authority. Distributable objects are
  spread across clients and rebalanced on join and leave. One session owner handles global state.
  When a client leaves, its objects and their last state move to the others. Unity says the model is
  less suited to games that need accurate predictive motion, and that trusting clients makes
  cheating easier. https://docs.unity3d.com/Packages/com.unity.netcode.gameobjects@2.11/manual/terms-concepts/distributed-authority.html
- Photon Fusion shared mode: an object can be set so the shared-mode master client always holds its
  state authority, and authority follows when the master changes.
  https://doc.photonengine.com/fusion/current/manual/shared-mode-master-client
- Fiedler's VR physics: authority (gained by interacting) can be taken over, while ownership (held
  while grabbing) cannot. Each object carries authority and ownership sequence numbers, ownership
  outranks authority, and the host arbitrates all packets and overrides with corrections.
  https://gafferongames.com/post/networked_physics_in_virtual_reality/
- **FiveM/OneSync, the closest precedent to this project** (multiplayer injected into a
  single-player engine, GTA V). There is no server-authoritative ownership. A nearby client owns and
  simulates each entity, ownership migrates as players move, and entities outside a player's range
  (424 units focus zone) are culled and migrated or disowned. Server-created entities stay orphaned
  until a client is in scope. The documented pattern is: the server writes an init state bag, the
  owning client applies it and clears it, and the server re-checks and recreates on timeout, because
  ownership can change mid-handler and server-side changes can fail silently.
  https://docs.fivem.net/docs/scripting-reference/onesync/ ,
  https://docs.fivem.net/docs/scripting-manual/migrating-from-other-platforms/ ,
  https://docs.fivem.net/docs/cookbook/2020/07/10/a-quick-note-about-onesync-server-side-persistence/
  Forum reports show migration-induced desync and lost entities in practice.
  https://forum.cfx.re/t/onesync-severe-vehicle-entity-desync-with-repeated-ownership-migration-and-invalid-uniqifier-reproducible-on-clean-server/5422910
- Destiny "physics host" vs "mission/activity host" split: the physics host holds authoritative
  physics state, while the activity host is more authoritative for the state it tracks. Destiny 2
  moved both into data centres. [SECONDARY: community write-up of the GDC talk]
  https://gist.github.com/nessus42/df399f31e4ab41192cbd51b32e9d7b73 ; talk abstract
  https://gdcvault.com/play/1022246/contactUs
- GTA Online's native ownership model: no Rockstar primary source found. [UNSOURCED; FiveM docs
  above describe FiveM's own sync layer on that engine, not Rockstar's]
- Far Cry / Watch Dogs co-op: no primary source found. [UNSOURCED]

---

## 4. Clock synchronization between two peers

- NTP's four-timestamp exchange: offset θ = ½[(T2−T1)+(T3−T4)] and round-trip delay
  δ = (T4−T1)−(T3−T2). https://www.rfc-editor.org/rfc/rfc5905 (Section 8). Erratum 5020, which
  proposed changing the sign, was rejected, so the RFC formula stands. https://rfc-editor.org/errata/eid5020
- NTP's clock filter keeps the last 8 samples, sorts them by delay and uses the offset of the
  **lowest-delay** sample. Its purpose is to pick the samples most likely to be accurate. RFC 5905
  Section 10, same URL. (Reasoning, not quoted from the RFC: low-delay samples have the least
  queueing asymmetry.)
- Unity Netcode for Entities is a game-engine version of the same idea. The client estimates server
  time from RTT and the latest snapshot. The server reports how long each command waited in its
  buffer, and the client tunes its clock so commands arrive just ahead of use (`TargetCommandSlack`).
  Corrections are small time-scale changes, never jumps, and the ticks never move backwards. The
  interpolation delay comes from RTT, jitter and packet rate plus a loss margin.
  https://docs.unity3d.com/Packages/com.unity.netcode@1.5/manual/time-synchronization.html
- Unity stamps commands with `InputTargetTick`, the tick a command must be raised for to arrive in
  time. It is distinct from the predicted server tick. RTT is clamped by a max predict-ahead value,
  and above it the server gets old commands. Same URL and API pages, e.g.
  https://docs.unity3d.com/Packages/com.unity.netcode@1.5/api/Unity.NetCode.NetworkTimeSystem.html
- Unreal's built-in replicated server time (`GetServerWorldTimeSeconds`) refreshes on a configurable
  period (`ServerWorldTimeSecondsUpdateFrequency`). Developers report it is not accurate enough and
  build their own round-trip sync.
  https://docs.unrealengine.com/4.26/en-US/API/Runtime/Engine/GameFramework/AGameStateBase/ServerWorldTimeS-/index.html ,
  https://medium.com/@invicticide/accurately-syncing-unreals-network-clock-87a3f9262594 [SECONDARY]
- AoE did not use wall-clock sync. Turn numbers were the shared clock, and the host set the turn
  length from measured ping.
  https://www.gamedeveloper.com/programming/1500-archers-on-a-28-8-network-programming-in-age-of-empires-and-beyond
- Rocket League: the server queues client inputs in a per-client buffer and repeats the last input
  when the buffer runs dry, with selectable buffer strategies. https://www.epicgames.com/help/en-US/rocket-league-c182/rocket-league-gameplay-c194/rocket-league-input-buffering-settings-a10374
- "A Stream-based Time Synchronization Technique for Networked Computer Games" (often attributed to
  Z. B. Simpson): I could not locate a copy or confirm its authorship. [UNSOURCED]

---

## 5. Deterministic subsets (AI decisions deterministic, physics and animation local)

- **For Honor is the strongest shipped precedent for a split.** Battlefield soldiers ran on a
  distributed peer-to-peer deterministic simulation that kept dozens of actors in sync *without
  network traffic*. The "heroic" opponent AI had its own pipeline with a *replicated decision
  system*. https://gdcvault.com/play/1024035/contactUs ; free video linked from
  https://gamedeveloper.com/design/video-deterministic-vs-replicated-ai-building-i-for-honor-i-s-battlefield
  (Note: in For Honor the whole gameplay sim was deterministic, so this is not "AI deterministic,
  physics local". It shows decisions being replicated separately from cheap crowd behaviour.)
- Halo separates deterministic state (world objects and their movement) from local-only state
  (sounds, rendering). [SECONDARY: interview with Bungie's Chris Butcher about Halo 1/2]
  https://electronics.howstuffworks.com/halo-network.htm
- AoE kept cosmetic randomness out of the sim RNG by saving and re-seeding it around non-sim calls.
  https://www.gamedeveloper.com/programming/1500-archers-on-a-28-8-network-programming-in-age-of-empires-and-beyond
- I found **no shipped example** that runs only the AI decision layer deterministically on a
  non-deterministic physics and animation engine with periodic correction. [UNSOURCED: absence of
  evidence from my searches, not proof]
- Reasoning on why the split is fragile [UNSOURCED]: AI decisions read perception (positions, line
  of sight, animation state). If those inputs come from a local non-deterministic engine, the same
  seed still yields different decisions as soon as the inputs drift, which is the same failure mode
  Fiedler describes for any lockstep. https://gafferongames.com/post/deterministic_lockstep/
  A single decider (the brain on the host) that *transmits decisions* avoids that whole class of
  problem. For this engine, that is the "replicated decision" half of For Honor's split, not the
  deterministic half.

---

## 6. Practical numbers from shipped or documented systems

| System | Number | Source |
|---|---|---|
| Age of Empires | 200 ms turns; commands run 2 turns later; ~250 ms unnoticed, 250-500 ms playable, >500 ms noticeable; 15 fps sim target | https://www.gamedeveloper.com/programming/1500-archers-on-a-28-8-network-programming-in-age-of-empires-and-beyond |
| For Honor | old global 100 ms action tick; now 33 ms fixed delay on offensive inputs, 0 ms on parries; ≥100 ms success/fail block gap target; 30 fps | https://www.ubisoft.com/en-ca/game/for-honor/news-updates/4qgcoZf3m61lpWD8GlN4JO/input-delay-in-for-honor |
| Fighting games | fixed 3 frames (KI, Injustice 2); user 0-8 frames elsewhere; MKX delay-based 5-20 frames | https://words.infil.net/w02-netcode-p4.html , https://words.infil.net/w02-netcode-p3.html |
| Fiedler lockstep | 100 ms playout buffer; 60 Hz inputs | https://gafferongames.com/post/deterministic_lockstep/ |
| Fiedler snapshot interp | buffer ≈ 3× send interval to survive 2 lost packets: 10 pps → 300 ms (+1-2 frames jitter = 350 ms), 30 pps → ~150 ms, 60 pps → ~85 ms | https://gafferongames.com/post/snapshot_interpolation/ |
| Gambetta | other entities rendered ~one update interval (≈100 ms) in the past | https://www.gabrielgambetta.com/entity-interpolation.html |
| Source engine | 100 ms default interp (2 × 1/20 Hz updaterate); interp capped at 0.25 s; 1 s lag-comp history | [SECONDARY excerpts] https://developer.valvesoftware.com/wiki/TF2_Network_Graph , https://developer.valvesoftware.com/wiki/Lag_Compensation |
| Valorant | 128 Hz sim (7.8125 ms); client targets ~1 buffered frame, server ~½; rewind capped | https://www.riotgames.com/en/news/peeking-valorants-netcode |
| Overwatch | ~21 Hz client update raised to 63 Hz (2016) | [SECONDARY] https://gameinformer.com/b/news/archive/2016/09/10/overwatch-39-s-39-high-bandwidth-39-update-is-now-live.aspx |
| Rocket League | 120 Hz physics, 60 Hz server updates | [SECONDARY, unverified against the talk] https://www.gdcvault.com/play/1024972/ ; input buffer: https://www.epicgames.com/help/en-US/rocket-league-c182/rocket-league-gameplay-c194/rocket-league-input-buffering-settings-a10374 |
| NTP | 8-sample filter, pick min delay | https://www.rfc-editor.org/rfc/rfc5905 |
| Unreal CMC | correction gated by `MAXPOSITIONERRORSQUARED` and `ClientErrorUpdateRateLimit` in `[/Script/Engine.GameNetworkManager]`; the doc page gives no defaults | https://dev.epicgames.com/documentation/en-us/unreal-engine/understanding-networked-movement-in-the-character-movement-component-for-unreal-engine |
| Photon Quantum | try `OffsetMin` ≈ 2 ticks of input delay; lerp corrections | https://doc.photonengine.com/quantum/current/concepts-and-patterns/mispredictions-and-entity-views |
| FiveM/OneSync | 424-unit focus/cull zone | https://docs.fivem.net/docs/scripting-reference/onesync/ |
| Human factors | tolerance ~100 ms first-person, ~500 ms third-person, ~1000 ms omnipresent | https://ftp.cs.wpi.edu/pub/techreports/pdf/06-13.pdf |

Correction thresholds for melee/action co-op games specifically (e.g. snap distance for NPCs):
no published number found. [UNSOURCED]

---

## Recommendations for an external NPC brain in a hooked single-player engine

These are design hypotheses drawn from the sources. None is verified against AC4. Each needs the
decompile and probe gates before code.

1. **One decider, decisions replicated, execution local.** Run the brain on the host only and send
   decisions such as `{guard, action, target, exec_tick}`, never per-machine re-decisions. Do not try
   to make AC4's AI deterministic: lockstep needs bit-exact sims, and a hooked retail engine is not
   one. This is For Honor's replicated-decision half, not its deterministic half.
   (https://gdcvault.com/play/1024035/contactUs , https://gafferongames.com/post/deterministic_lockstep/)
2. **Schedule every NPC action into the future on a shared tick (AoE-style).** Set
   `exec_tick = now + D`, with D a fixed value that covers one-way latency, jitter and one lost
   packet. On the measured 42 ms LAN that is roughly 100 ms (my estimate, following Fiedler's 100 ms
   playout and the 3× send-interval rule). Keep D **constant** rather than chasing latency, because
   steady delay beats variable delay. NPC decisions are not player input, so D is invisible as long
   as both machines start on the same tick.
   (https://www.gamedeveloper.com/programming/1500-archers-on-a-28-8-network-programming-in-age-of-empires-and-beyond ,
   https://gafferongames.com/post/deterministic_lockstep/ , https://gafferongames.com/post/snapshot_interpolation/ ,
   https://words.infil.net/w02-netcode-p4.html)
3. **Build a proper peer clock first.** Use NTP-style 4-timestamp pings, keep the last 8 samples,
   take the offset from the minimum-RTT sample, and slew gently without ever stepping backwards
   (Unity Netcode's approach). Log the residual so the oracle can check "both peers started attack X
   within ≤1 frame". (https://www.rfc-editor.org/rfc/rfc5905 ,
   https://docs.unity3d.com/Packages/com.unity.netcode@1.5/manual/time-synchronization.html)
4. **The defender decides its own counter.** When a guard attacks the *guest*, the guest's game
   resolves counter, dodge and block locally against the locally playing (and now tick-aligned)
   windup. It then reports `{counter, guard, attack_id, tick}` and the host validates with a cap
   (attack existed and was in its window within N ms), the way Valorant caps rewinds. Never delay or
   re-time defensive inputs, as For Honor exempts parries. PvE has no human victim, so a generous
   guest decision costs nothing in fairness.
   (https://www.ubisoft.com/en-ca/game/for-honor/news-updates/4qgcoZf3m61lpWD8GlN4JO/input-delay-in-for-honor ,
   https://www.riotgames.com/en/news/peeking-valorants-netcode ,
   https://gafferongames.com/post/networked_physics_in_virtual_reality/)
5. **Give the defender a readable windup.** If D cannot fully cover a spike, start the attack late
   but whole on the late machine (shift its start) rather than skipping into it mid-windup. Rollback
   is known to show remote moves a few frames into startup, and For Honor added offensive delay
   specifically to give back the hidden part of an attack.
   (https://words.infil.net/w02-netcode-p4.html ,
   https://www.ubisoft.com/en-ca/game/for-honor/news-updates/4qgcoZf3m61lpWD8GlN4JO/input-delay-in-for-honor)
6. **Use per-guard engagement ownership for combat timing, with host arbitration.** Whichever player
   a guard is fighting owns that guard's *combat timing* (the attack schedule is aligned to that
   player's view). The host still owns routine, alert and spawn. Resolve conflicts with sequence
   numbers, where engagement outranks patrol, as in Fiedler's ownership > authority rule. Avoid full
   simulation-ownership migration: FiveM shows a hooked single-player engine taking over running
   entities is where desyncs and lost entities appear.
   (https://gafferongames.com/post/networked_physics_in_virtual_reality/ ,
   https://docs.fivem.net/docs/scripting-manual/migrating-from-other-platforms/ ,
   https://forum.cfx.re/t/onesync-severe-vehicle-entity-desync-with-repeated-ownership-migration-and-invalid-uniqifier-reproducible-on-clean-server/5422910)
7. **Correct state periodically and smoothly.** Send low-rate authoritative guard snapshots
   (position, facing, alert, health) and lerp small errors as Quantum and Unreal do. Snap only beyond
   a threshold and only when not mid-attack. Thresholds must be measured on AC4; no published
   melee-specific value exists.
   (https://doc.photonengine.com/quantum/current/concepts-and-patterns/mispredictions-and-entity-views ,
   https://dev.epicgames.com/documentation/en-us/unreal-engine/understanding-networked-movement-in-the-character-movement-component-for-unreal-engine)
8. **Make the oracle numeric before building.** PASS means both peers log
   `attack_start(guard, attack_id)` with a clock-corrected difference of ≤1 frame (≤33 ms at 30 fps)
   in ≥99% of attacks over a scripted fight, and guest counter success rate on LAN is within an
   agreed margin of solo play. The For Honor ≥100 ms readability target and the Claypool precision
   classes are the yardsticks. (https://www.ubisoft.com/en-ca/game/for-honor/news-updates/4qgcoZf3m61lpWD8GlN4JO/input-delay-in-for-honor ,
   https://ftp.cs.wpi.edu/pub/techreports/pdf/06-13.pdf)
9. **Keep the shared RNG only for cosmetic, low-stakes choices.** Shared seeds are fine for idle
   variation, as AoE re-seeded around non-sim randomness. Never let a seeded decision depend on
   locally sensed state. Anything that changes combat outcome goes through the brain's transmitted
   decision.
   (https://www.gamedeveloper.com/programming/1500-archers-on-a-28-8-network-programming-in-age-of-empires-and-beyond ,
   https://halo.bungie.org/misc/kamikazegrunts.html)
