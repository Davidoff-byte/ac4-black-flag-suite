# Assassin's Creed IV: Black Flag â€” Co-op Master Plan

**Version:** 1.1 Â· **Date:** 2026-10-27 Â· **Status:** living document, supersedes the route thinking in `PLAN-v2.md`, `PLAN-v3.md` and `COOP-REVIEW.md` (those remain the detailed history).

**Scope.** Two human players, two machines, co-operative play in AC4 Black Flag's single-player open world (the campaign map), with each player seeing and controlling their own character.

**Audience.** Whoever picks this up next: a human, or an AI agent with no memory of the prior sessions. Section 12 is the bootstrap section â€” read that first if you are resuming cold.

---

## 0. Conventions and honesty rules

Every factual claim carries a tag. This is not decoration; it is the difference between this project shipping and it burning another three weeks on a "fix" built on a wrong offset.

| Tag | Meaning |
|---|---|
| **[V]** | Verified against the binary or live in-game **this project**, with the evidence named. |
| **[D]** | Documented in this repo's own notes (`MODLOG.md`, `STATUS.md`, `SHIP-RE.md`, â€¦). Trustworthy but **not re-verified today**; re-check before building on it. |
| **[M]** | Measured â€” a probe, log, or string scan produced the number directly. |
| **[W]** | From the open web; the source is cited and its confidence is stated. |
| **[H]** | **Hypothesis.** Labeled on purpose. Never build on one without a first experiment that could disprove it. |
| **[O]** | **Open / unknown.** Do not pretend otherwise. |
| **[E]** | **Estimate.** Ranges, not commitments. |

**Oracle rule (non-negotiable).** Every work package below has a PASS/FAIL signal that a machine or a script decides, not an impression. "The puppet appeared" is not a pass. "It ran 7 minutes without a crash while the action lane fired N>0 times" is a pass. If a test can pass while the feature is absent, the test is wrong.

**Anti-patterns this project has actually suffered from** (each cost real time â€” see `MODLOG.md`):

1. **Wrong offset, confident tone.** The 2026-10-18 crash diagnosis had two offsets off by `~0x6C` and one boolean condition inverted **[V, 2026-10-23]**. A fix built on it would have failed and looked mysterious.
2. **Proving the wrong thing.** "Receive path works" was proven by `rx == tx` on loopback â€” which is real, but says nothing about two machines, NAT, or whether the peer is *in the same place in the world*.
3. **Fixing one crash site out of eight.** The two known fault addresses were symptoms; six more unchecked dereferences sat in the same two functions **[V]**.
4. **A "pass" that never exercised the feature.** The A3 run "survived 420 s" with `DriveActions=0` â€” it survived because the action lane never ran. Zero action lines means the test proved nothing, not that the code is safe.
5. **Uncommitted source.** The build deployed on 2026-10-18 20:14 had 8 h 40 m of uncommitted work behind it and no zip that matched it **[M]**. One disk failure from losing the only copy.

---

## 1. Direct answer: is the ASI/puppet route the only way?

**No â€” but it is the only route that currently produces open-world co-op, and the alternatives are not "different implementations of the same thing", they are different products with different blockers.**

### 1.1 The six routes

| # | Route | What you would actually get | Verified starting point | Blocker | Verdict |
|---|---|---|---|---|---|
| **R1** | **SP exe + ASI plugin + local puppet avatar** (current) | Free roam in the real campaign world. Both players keep their own world; each sees the other's body, movement and animations. | Two machines, both saw each other's animated puppet (build `FDF433D3`, 2026-10-12) **[D]**; loopback receive/apply/spawn proven (2026-10-18) **[D]** | Puppet is not a real player: no independent engine-side authority, partial combat, no NPC perception, no missions | **The only route with a working result. Continue.** |
| **R2** | **Repurpose the shipped MP exe (`AC4BFMP.exe`)** | Real engine-networked players â€” but in **instanced MP maps**, not the open world | Wolfpack (1â€“4 player PvE co-op), full session layer, P2P with host migration, NAT/UPnP **[M, string scan 2026-10-25]** | (a) session creation is mediated by `api-ubiservices.ubi.com` + Quazal RDV auth; (b) the MP exe has **no SP world** â€” every content path is `game:multi\*`; (c) naval/missions/present-day absent **[M]** | **Do not pivot as the host. Mine it as a design oracle. One cheap LAN probe is worth it (WPX).** |
| **R3** | **Local split-screen / second local player** | Two players, one machine, one copy | `PlayerPadManager::RegisterPlayer` is an 8-slot `padâ†’entity` array (`0x734500`) and the engine polls pads 0â€“3 **[D]** | **G3 FAIL, measured:** `[VPad] PLAYER moved2=0.81` vs `[VPad] PUPPET moved2=0.00` â€” SP merges all pad input onto the single local player; the map is real but unused **[D]** | **CLOSED** (2026-10, with data). Reopening needs input-path RE nobody has done. |
| **R4** | **Engine-native second player inside SP** (v3 "virtual pad": feed the peer's input into a synthetic pad, make the puppet a *real* player entity) | The real thing: one world, two real players, engine handles animation/AI/combat | `RegisterPlayer(pad=1)` persists, puppet gets a live AI + Human, engine polls pad 1 **[D]** | Requires overriding the SP input merge (the thing G3 proved is single-target), then world streaming of all NPCs | **Highest ceiling, highest cost, unproven.** Keep as the v2.0 ambition, not the plan. |
| **R5** | **Pass-through / mashup** (run both exes, exchange state) | Nothing better than R1: two processes cannot share one world simulation | â€” | No shared memory model between SP and MP builds; no serialization of the SP world | **Rejected.** No mechanism. |
| **R6** | **Another AC title** (Unity has shipped co-op missions; AC3/AC4 have MP) | A *different game's* co-op | Unity's co-op is Ubisoft-shipped and server-backed **[W]** | Out of scope â€” the ask is AC4 free roam | **Out of scope.** Mentioned only to stop it being re-proposed. |

### 1.2 Why R2 cannot host the open world (evidence, not opinion)

String scan of both exes, 2026-10-25 **[M]**:

- `AC4BFMP.exe` â€” `Wolfpack` Ã—71, `COOP_*` Ã—**35**, `IsCoop`, `WOLFPACK_PLAYER_COUNT`, `ENGINE_WolfpackEndSynchroKill`, `COOP_SYNCKILL_PLAYER_NAME0..3`; `Session` Ã—4,675 (`GameSessionProtocol::CreateSession_V1`, `JoinSession_V1`, `MigrateHost_V1`); `uplay`/`ubiservices` Ã—3,220 including `https://{env}api-ubiservices.ubi.com/{version}` and `Authorization: Ubi_v1 t=`; Quazal RDV (`AuthenticationServiceRDV::signin`); no dedicated-server path (0 ASCII, only 2 incidental UTF-16 hits in prose).
- MP content is a **separate 9.4 GB map set** under `multi\` â€” `ACGA_Havana`, `ACGA_Prison`, `AC3MP_Charlestown_dlc`, `AC2MP_Whiteroom`, â€¦ Every MP content path is `multi\Data%s.forge`, `game:multi\gamemode_%s.xml`.
- MP has **zero** SP-world *vocabulary* in the exe: `CaribbeanSea` 0, `Havana` 0, `Nassau` 0, `Kingston` 0, `Tulum` 0, `Inagua` 0, `Naval` 0, `Desmond` 0, `PresentDay` 0. (It does have its own Havana *map* â€” `multi\DataPC_ACGA_Havana.forge`, 411 MB â€” which is a small instanced MP level, not the SP open-world Havana.)
- The SP exe has **no** session/replication code at all: `GameSessionProtocol` 0, `JoinSession` 0, `NetPlayer` 0, `NetSessionManager` 0, `Dedicated` 0. Its `Session` hits are all `FleetProtocol::*` (the companion-app fleet minigame), and its `Net*` symbols are challenges/markers. **The earlier note that SP contains `NetSessionManager` strings is wrong** â€” that symbol is not in the binary **[M]**.

So R2 would require, simultaneously: replacing dead Ubisoft session/auth infrastructure, porting the entire SP world + streaming + naval + mission graph into a build that only knows `multi\`, and re-implementing the systems that aren't there. R1 keeps all of that for free and only has to invent a second avatar. R2 is strictly more work, and the parts that are hard in R2 (session infra) are *impossible* without Ubisoft's cooperation.

### 1.3 So what is "the only way"?

Precisely: **R1 is the only route with a demonstrated working result for open-world co-op.** Everything else is either closed with data (R3), impossible as stated (R5), out of scope (R6), or a bigger project behind a dead service (R2).

But within R1 there are **two interaction models**, and the plan must be explicit about which one it is building:

- **M1 â€” Replicated puppet** (current). Each machine runs its own world; the peer is represented by a locally spawned body driven by replicated state. Cheap, robust, proven. Consequence: the world is *not* shared, only the *outcomes you choose to replicate* are. Guards do not chase the puppet because the AI has no reason to.
- **M2 â€” Engine-native second player** (R4). The peer becomes a real player entity; the engine then does animation, collision, AI targeting and combat for them. This is the difference between "a ghost that looks like my friend" and "my friend is in my game".

**The plan's position:** ship M1 to a genuinely good state (tiers T0â€“T2), keep M2 as a research track with a hard gate, and do not let M2's difficulty block M1's polish. This is also what `COOP-REVIEW.md` concluded in its own words: *"The engine has no synchronizable world modelâ€¦ the ceiling is: two independent local worlds, exchanging outcomes"* **[D]**.

---

## 2. Where the project actually stands (audited 2026-10-25)

### 2.1 What is deployed

| Item | Value |
|---|---|
| Deployed ASI | 236,032 B, sha256 `417D56D5â€¦564DBBC0` â€” **action-guard build, deployed 2026-10-23, not yet run** **[M]** |
| Previous ASI (backed up) | 234,496 B, sha256 `5B87CCEEâ€¦465BC9B`, built 2026-10-18 20:14 **[M]** |
| Source of the 234,496 build | commit `99b331e` on `fix/live-game-udp-bind` (was uncommitted for 8 h 40 m) **[M]** |
| Source tree | `bf-coop\ref\AC4Coop` â€” a fork of **Kamzik123/AC4Coop** (remote `fork` â†’ `Davidoff-byte/AC4Coop`) **[M]** |
| Build | MSBuild 17.14.60, VS2022 BuildTools, `Release|x86`, toolset **v143**, no post-build step **[M]** |
| Deploy target | `D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\` next to `AC4BFSP.exe`; needs an ASI loader (`dinput8.dll`, 5.4 MB) **[M]** |
| Game binary | `AC4BFSP.exe` 45,056,040 B, x86, base `0x400000`, **no ASLR**, `.text` 27,494,912 B / 135,109 functions **[V/D â€” size+base+ASLR verified in IDA; function count from `CODE-MAP.md`]** |
| IDA database | **`AC4BFSP.exe.i64` (450 MB) already exists in the game folder** **[M]** â€” reuse it instead of re-analysing from scratch; verify it was built from this exact binary first |

**Hygiene debt that can bite at any time:**

1. `bf-coop\dist\AC4Coop.asi` is a **205,312 B binary** (`7311EAFCâ€¦`) from 2026-10-17 that matches **no zip** and **no recorded hash** â€” but `MODLOG.md:3207` shows a 205,312 B `AC4Coop.asi` did ship inside an earlier tester package, so it may be the only copy of a build a tester actually ran **[M/D]**. It is also the most obvious file a human would grab to ship, and it is not the current one. **Do not delete it: hash it, move it to `backups\`, then replace it at `dist\` with the verified current build.**
2. The game folder holds **11 `.bak` copies** of the ASI (225,280â€“231,936 B) and 5 ini backups. Deploy churn is invisible. Adopt one naming scheme.
3. `bf-coop` itself is **not** a git repo; only `ref\AC4Coop` is. The docs, tools and RE notes have no history.
4. `STATUS.md` was stale for 2.5 h about which binary was deployed; it is now corrected, but the pattern will recur unless deploy is scripted.

### 2.2 Verified capabilities (what co-op already does)

| Capability | Evidence |
|---|---|
| Body spawn from the local player's cached `EntityBuilder` (vtable slot 17 `BuildEntityWithSelector`), `AddEntity` succeeds, renders | Builder `37D6FB30`, entity `0x48CBDFD0`, user-confirmed visual **[D]** |
| Action replication: `SetTargetAction(alias, ch, layer)` + evaluator blend/ratio, drives walk/run/climb on the puppet | Live loopback, `[Net] action ->` firing **[D]** |
| Locomotion replication via the puppet's own `HumanGroundData` (`m_IsSet`, `m_DestSpeedRatio`, `m_DestHeading`) â€” the puppet travels and animates | User-observed walk **[D]** |
| UDP transport, decode, presence gate, per-packet apply, relay, capture counters | Loopback `rx == tx` (357 pkt), `[Net] apply`, `[Relay]`, `[Cap]` **[D]** |
| Death replication recipe (`SetLife(-1)` + flags + is-alive service `+4 |= 0x1000` + death clip `1818493434` + `SetLayer(0x29)`) | Guard dies, falls, no collision â€” **live-tested, recorded in the notes** **[D]** |
| Ship: `EntityGroup` deep clone via `vtable[3]` spawns a second Jackdaw that renders | "The ship-spawn wall is DOWN" **[D]**; class `EntityGroup`, vtable `0x01E4A128`, transform `+0x10..+0x4C` **[D]** |
| Stable entity identity available: `HandleContainer::m_ObjectID` (u64), `ManagedObject::GetObjectID` = `0x9F0B50` | **[D]** |
| Action-lane crash root-caused, fix built | 2026-10-23, this document's project **[V]** |

### 2.3 Known-broken or open

> **SUPERSEDED 2026-10-27 â€” measured, not inferred.** `TransformProbe` on pid 4196 (6,600 frames) shows the
> captured global matrix matching `CC+0x1A0` to 0.0971 m mean / 0.4253 m max across walking and sailing. The
> source is live. Everything below about a stale capture source is retained as history only, and the planned
> capture-source change is cancelled. See `runtime\LIVE-PROBES.md` â†’ L10 result.

| Item | State | The honest sentence |
|---|---|---|
| Action-lane puppet crash (`0x681AED`, `0x6797DC`) | **Fix built, unrun** | Root cause verified; whether the guard eliminates it in practice is **unproven until a 7-minute run with the action lane firing**. |
| Two-machine run on the current build | **Unproven** | The last two-machine success was the `FDF433D3` build on 2026-10-12; everything since is loopback-only. |
| Extrapolation (fix 3) | **Unproven** | `ext` stayed 0 because loopback has no jitter. Cannot be exercised on one machine without an injected-jitter harness. |
| Guard perception of the puppet | **Open, and the old route is dead** | `FocusFlags` in `VisualTargetingComponent` was **disproved**; "enemies target guest" was dropped 2026-10-18 in favour of combat action replication **[D]**. Nobody has shown a guard reacting to the puppet. |
| Ambient NPC sync | **CLOSED by decision** (2026-10-12) | Both clients keep their own NPCs (`DisableSpawns=0`). Reopening is a product decision, not a bug fix. |
| Gait / `destSpeedRatio` (`dst`) | **Open** | `dst` has never been observed non-zero; if the peer walks with `dst=0`, the gait is coming from the action lane alone **[D]**. |
| `maxD` spikes 3.7â€“4.9 m | **Unexplained** | Interpolation is ruled out; correlate with a longer log **[D]**. |
| Ship hull HP | **CONTESTED â€” treat as open** | `SHIP-RE.md` claims `[[ship+0x5C]+0x84]` = 3500â†’3494â†’3853; `PLAN-v2.md` says unknown, `MODLOG.md:2685` says the offset is wrong, and `+0x5C` was re-classified as World. **Do not code against it.** |
| Ship ghost cleanup | **Open** | Ghost does not despawn on peer disembark; cannonball still crashes through the damage path even with the Havok body nulled **[D]**. |
| Mission / progression / save interaction | **Nothing done** | No RE of mission state; saves are per-account encrypted and account-ID bound **[W]**. |
| Camera | **Unexplored** | No documented second camera or free-cam work in the co-op docs. **[O]** |
| Kill identity | **Half done** | Death relay matches by nearest position in `combat_sync.cpp`; `objId`-based matching (PLAN-v2 P0) is designed, not built. |

### 2.4 Documentation conflicts to resolve before quoting either side

These three contradictions exist **inside our own notes** and must be settled or the plan inherits them:

1. **Ship hull HP** â€” "~90% confirmed" (`SHIP-RE.md:207`) vs "unknown"/"offset wrong" (`PLAN-v2.md:30`, `MODLOG.md:2685`). Settle by re-reading the object at `+0x5C` (now believed `World`) or by the anchored-ship typed diff described in `PLAN-v2.md`'s P4 section (the method, not an offset).
2. **Ship visuals** â€” "blocked, masts don't follow" (`COOP-REVIEW.md:83`) vs "SKELETON FOLLOWS â€” WORKING" (`MODLOG.md:2487`, later). The resolution is almost certainly *route-dependent*: the deep-clone route moves the skeleton, the render-override route does not. State which is meant.
3. **`COOP-REVIEW.md` build order item 3** ("enemies-target-guest") is **stale** â€” that route was disproved on 2026-10-18. Do not follow it.

Also note: the "5 pass criteria" referenced in `STATUS.md` vs the **4** bullets actually in `README-TESTER.txt` **[M]**. Fix the reference; ambiguity in pass criteria is how fake passes happen.

---

## 3. What "co-op" means â€” tiered product definition with acceptance tests

The single biggest planning error available here is treating "co-op" as one feature. It is five, with wildly different costs. Each tier below has a machine-checkable pass condition.

| Tier | Name | Player experience | PASS condition (machine-decided) | Cost **[E]** |
|---|---|---|---|---|
| **T0** | **Linked presence** | You see a body where your friend is, moving smoothly, in the same world region | Two machines: both logs show `rx>0`, `g_puppet!=0`, `[Net] apply` per packet, and position error between peers' own reported positions and the puppet < 1.5 m over a 60 s walk | days (mostly done) |
| **T1** | **Believable avatar** | The body walks, runs, climbs, swims, fights with correct animation; no gliding, no T-pose, no teleporting | 10-minute free-roam session, action lane on, **0 crashes**, `[Smooth]` counters: `drop=0 wipe=0 clamp=0`, `maxD < 2.0 m`, and `dst != 0` while walking | 1â€“3 weeks |
| **T2** | **Shared combat outcomes** | A guard you kill dies on their screen and vice versa; damage numbers match; corpses persist | Kill an NPC on A â†’ it dies on B within 200 ms; 20/20 kills matched across two machines, **0 false deaths**, corpse present on both | 2â€“4 weeks |
| **T3** | **Reactive world** | Guards notice and attack the visitor; NPC state (alert, patrol, combat) is consistent | On B, place the puppet in a guard's vision cone with no other target: guard acquires and attacks the puppet in â‰¥ 8 of 10 trials; A sees the same guard state | days to first oracle; acceptance unchanged |
| **T4** | **Shared progression** | Missions, sync points, loot, upgrades, ships, money all behave coherently for both | Not defined yet â€” deliberately. Requires mission-state RE that has not started | **Unknown. Do not schedule.** |

**Product recommendation:** T0+T1 is a shippable "co-op free roam" mod (that is what Kamzik's build is, roughly). T2 makes it feel real. T3 is the leap that makes it a *game*, and is where all the research risk lives. T4 should stay out of scope until T3 is done or abandoned.

> **2026-10-27 revision â€” T3's shape changed.** T3 is no longer "find the filter that hides the puppet". The runtime fleet proved that spawning registers nothing, and found the actual membership call: `mov ecx,[0x02AC1F70]; push <object>; call 0x006608A0` into `Universe+0x18`, ticked by five phases over `Universe+0x08`. The first T3 experiment is therefore a **registration + count oracle**, not a perception probe. See Â§WP8 and `SESSION-2026-10-27.md` Â§5.

---

## 4. Architecture

### 4.1 Current architecture (M1, replicated puppet)

```
  local player (engine)                     peer's player (engine)
        â”‚                                          â”‚
   [capture hooks]                             [capture hooks]
   transform, ctx, action alias/ch,          transform, ctx, action alias/ch,
   ratio, blend, hp, isOnShip                ratio, blend, hp, isOnShip
        â”‚                                          â”‚
        â””â”€â”€â”€â”€â”€â”€â–º PlayerState (fixed struct) â—„â”€â”€â”€â”€â”€â”€â”˜
                        UDP, proto 9
                            â”‚
                    [apply path]
                            â”‚
        â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”´â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”
   g_puppet (local Human clone)            smoothing /
   SetTargetAction, HumanGroundData,       interpolation /
   blend override, death recipe            extrapolation
```

Properties **[V/D]**:
- Fixed-size `#pragma pack(1)` `PlayerState`, `NET_PROTO_VER = 9`; version mismatch fails silently by design.
- Symmetric UDP, each side binds `LocalPort`, sends to `PeerIP:PeerPort`, and **rejects datagrams whose source address â‰  its configured PeerIP**. A wrong address looks exactly like "nothing happens".
- Liveness is vtable-checked (`g_puppetVtbl`); the plugin never touches a stale body (SEH around the per-frame path, fault â†’ disable that hook, not the game).
- Deferred `Net::Init` on first in-world frame + `SO_REUSEADDR` â€” the fix for the silent `bind` failure (`10048`, port held by a non-game PID).

**The structural constraint:** there is no shared simulation. Everything that "syncs" is a value we chose to copy. Anything we did not copy is simply different on the two machines. This is why ambient NPC sync was a lost cause *as designed* â€” it tried to copy a world rather than a set of outcomes.

### 4.2 Target architecture (still M1, but correct)

Three changes, in order of value:

1. **Identity, not proximity.** Every replicated entity carries `m_ObjectID` (u64) + a class tag. Matching by nearest position breaks the moment two guards stand together, and it cannot express "this is the same guard I damaged 3 seconds ago".
2. **Outcome replication with tombstones.** Each side sends *state transitions* (damage, death, alert level) with an id and a short history buffer; receivers apply idempotently and keep a tombstone so late/duplicate packets cannot resurrect a corpse or double-kill.
3. **An explicit authority per system.** Not "host authoritative" for everything (that breaks when the host's world diverges). Practical split:
   - **Player-owned**: each side is authoritative for *its own* avatar (transform, animation, health of self).
   - **World-owner**: the side that originally owns an NPC/objective is authoritative for its outcomes; the other side applies them.
   - **Conflict policy**: last-writer-wins with a monotonic tick, except deaths which are sticky (first death wins; see tombstones).

This is deliberately *not* a netcode rewrite. It is a small, boring protocol change that removes a whole class of "why did that guard come back to life" bugs.

### 4.3 The deferred architecture (M2, engine-native second player)

`PLAN-v3.md` Phase A/B described it: hook `XInputGetState` (3 sites: `0xA065D0`, `0xA28A50`, `0xABF21A`) or extend the device array with a synthetic 560-byte entry, feed the peer's buttons, and give the peer a *real* player entity on pad 1.

Why it is deferred, in one line each **[D]**:
- G1/G2 passed: `RegisterPlayer(pad=1)` persists, puppet gets a live AI+Human, engine polls pads 1â€“3 and even auto-assigned the puppet to pad 2.
- **G3 failed:** `PLAYER moved2=0.81` vs `PUPPET moved2=0.00`. The SP input path merges all pads onto the single local player. The `padâ†’entity` map exists but is not consulted.
- Therefore M2 requires finding and overriding the SP input merge itself â€” undocumented, and the failure mode is "player 2 controls player 1", which is worse than a puppet.

**Gate for M2:** do not start until T1 and T2 are green, and until an RE spike locates the actual input-merge call site (not the pad map). If that spike finds a clean seam, M2 becomes attractive; if it finds the merge is inlined into 40 call sites, drop M2 permanently and say so in the docs.

**M2 gate result (2026-10-25) â€” FAILED, with evidence.** The SP input merge was located and verified: `0x00A07F20` is the pad manager's per-sample merge (vtable slot at `0x25A5838+0x78`), it loops all pads, keeps the **lowest-index active pad** and commits a **single global buffer** (`[esi+0x764]`, qword copies at `0xA0814B/0xA08153/0xA0815B/0xA08163`). The first consumer (`0xA31EE0`) stores events with no pad id and no entity id, so per-pad identity is destroyed immediately. `PlayerPadManager::RegisterPlayer` (`0x734500`) has exactly **one** caller (local-player creation at `0x183199A`), and the padâ†’entity array's only reader is `GetUnusedPadID`'s free-slot test â€” the map is write-only in SP. Additionally `sub_76BF10()` returns the constant `1`, so the enumeration can yield only one pad id. **Conclusion: the "engine-native second player via virtual pad" route (R4/M2) is closed in the form described in `PLAN-v3.md`.** A second player would require synthesizing commands at the controller level, not injecting pads â€” a different and larger project. The puppet route (M1) is therefore the product, not a stepping stone.

---

## 5. Work packages

Format: **Goal â†’ starting facts â†’ tasks â†’ oracle â†’ estimate â†’ risks.**

### WP0 â€” Release hygiene (do first, 1 session)

**Goal:** the repo and the deploy path tell the truth.

Tasks:
1. Delete or overwrite `bf-coop\dist\AC4Coop.asi` (the 205,312 B orphan). Never leave an unlabelled binary at the obvious shipping path.
2. Script deploy: `tools\deploy.ps1` â€” copies `ref\AC4Coop\bin\AC4Coop.asi` + ini to the game folder, timestamps a backup, prints size+sha256, and writes the hash into `STATUS.md`'s deploy line. One command, one truth.
3. Make the build reproducible enough to trust: record `msbuild` version, toolset, and the full source hash (`git rev-parse HEAD` + `git status --porcelain` must be empty) next to every released hash.
4. Resolve the "5 pass criteria" vs 4 bullets mismatch in `README-TESTER.txt`.
5. Decide on the licence problem (see WP10).

**Oracle:** `deploy.ps1` run twice from a clean tree produces the same hash both times, and `STATUS.md` matches the file on disk.

**Estimate:** 1 session.

---

### WP1 â€” Puppet correctness and crash-freedom

**Goal:** the action lane runs in every context for 10+ minutes with zero crashes.

**Starting facts [V, this document's project]:**
- The gate `sub_679220` (VA `0x00679220`) returns 0 for a node with no bound target; the next call dereferences `[node+0x114]` with no null check.
- `node = outer+0xE0`; `+0x114` and `+0x118` are nullable object pointers **nulled by the node constructor `sub_681720`** (`0x681792`) â€” null is legal, not a bug in our data.
- Eight unchecked deref sites exist in two functions: `0x681AED`, `0x681B2B`, `0x681B4F`, `0x681B61` (via `+0x118`), `0x6797DC`, `0x67986E`, `0x6797E4`, `0x679826`.
- `sub_681980` and `sub_679750` have exactly one caller each (`0x734282`, `0x7342EA`), so gating the predicate covers both.
- Fix deployed (unrun): detour at `0x679220`, `if (node[0x114]==0 || node[0x118]==0) return 1`, config `[Coop] GuardNullActionTarget` (default 1).

Tasks:
1. **Run the deployed build.** PASS: â‰¥ 420 s under the A1/A2 config (`DriveActions=1`, `HybridLoco=0`) with `[AG] null target` > 0 **and** `[Net] action ->` > 0 and no crash.
2. If it crashes elsewhere in the same family, use the sibling map in Â§11.A: the remaining overrides (`0x734420`, `0x734460`, `0x7344A0`, `0x736410`, `0x7398E0`, `0x739B30`) were audited as already null-safe, so a new crash is a *new* site â€” record it before touching anything.
3. A/B the guard (`GuardNullActionTarget=0`) to prove the fix causes the difference.
4. Only then re-enable the action lane by default and delete the old "mask out target-needing contexts" workaround rationale (`DriveContextMask=0x440`), or keep it for a different reason and say why.

**Oracle:** as above; a fail with 0 action lines is *inconclusive*, not a pass.

**Estimate:** 1â€“3 sessions (each = 1 game launch, and repeated launches have an operational cost â€” see WP7). **Risk:** the guard's `return 1` semantics have never been observed for a *moving* puppet; watch for frozen or default-pose animation, which would mean "at rest" was the wrong branch to fake.

---

### WP2 â€” Two-machine validation (the real oracle)

**Goal:** the only claim that has ever been unproven â€” two machines, current build â€” becomes proven, with numbers.

**Starting facts:** last two-machine success was `FDF433D3` (2026-10-12) **[D]**. Everything after is loopback. `InterpDelayMs` was tuned to 150 on a single machine.

Tasks:
1. Capture a **baseline telemetry set** on both machines for 10 minutes of identical scripted movement (walk N seconds, run, climb a wall, swim, jump off, fight one guard).
2. Measure: per-packet one-way delay (timestamp echo), jitter, loss; `maxD` distribution; `dst` while walking; action-line rate; `[Smooth]` counters on both sides.
3. Tune `InterpDelayMs` from data: it should be â‰ˆ p95 one-way delay + one packet interval. Current 150 ms is a guess.
4. Record the pass/fail table in `MODLOG.md` with both hashes, both inis, both log paths.

**Oracle:** both sides T0 green simultaneously for 60 s of scripted movement, with p95 position error < 1.5 m and 0 desyncs beyond 3 m.

**Estimate:** 1â€“2 sessions. **Risk:** session availability â€” this is the schedule's critical path and cannot be faked. **Mitigation:** build the scripted-movement harness in WP6 so the two-machine session is 10 minutes of standing at a fixed spot, not a 40-minute manual tour.

---

### WP3 â€” Motion fidelity (gait, smoothing, extrapolation)

**Goal:** the peer's avatar looks like a player, not a slideshow, including on a bad link.

**Starting facts:** `dst` (`m_DestSpeedRatio`) has never been seen non-zero **[D]**. `maxD` spikes 3.7â€“4.9 m unexplained **[D]**. Extrapolation fix 3 unexercised because loopback has no jitter **[D]**. Smoothing fixes 1,2,4,5 measured good on loopback (`frames=227 hold=0 ext=0 clamp=0 eqT=0 drop=0 wipe=0`, `maxD=0.55`) **[D]**.

Tasks:
1. Fix the telemetry defect first: the 2-second position probe read `moved2=0.00` while the user watched the puppet walk **[D]**. A probe that lies is worse than no probe.
2. Add an **injected-jitter harness**: a UDP proxy (extend `tools\fake_peer.py`) that adds configurable delay/jitter/loss/reorder between two local instances or between the game and a replay script. This is how extrapolation gets tested on one machine.
3. With jitter â‰¥ 120 ms, prove `ext > 0` and no rubber-banding beyond the clamp.
4. Gait: instrument `dst` at capture and apply; if the peer's `dst` is 0 while walking, derive speed from position delta as a fallback and document why.

**Oracle:** under 120 ms added delay + 20 ms jitter + 1% loss for 5 minutes: no crash, `maxD < 3 m`, `ext > 0` on â‰¥ 20% of frames, and the avatar never freezes for > 250 ms.

**Estimate:** 1â€“2 weeks. **Risk:** smoothing changes are a regression magnet (each previous round fixed one artifact and created another); keep the counters and the A/B inini.

---

### WP4 â€” Identity and entity matching

**Goal:** replicated entities are addressed by id, not by "closest thing to this position".

**Starting facts:** the wire identity is a u64 object id retrieved through `GetObjectID` (`0x9F0B50` â†’ `sub_A200D0`), which returns **EDX:EAX** â€” all three lookup paths share the epilogue `a20123 mov edx,edi` / `a20126 mov eax,esi`; the IDA `int` prototype truncates the view, the machine does not **[D]**. The id is *stored* in one of three places: a 16-byte registry record (`[eax]`/`[eax+4]`, path 1), a paged handle-table entry (**stride 20, `+0xC` lo / `+0x10` hi**, path 2 â†’ `0xA076A0`), or a pointer-keyed map (`sub_A1EC40`, path 3) **[D]**. An object missing all three gets a **new id minted by `lock xadd` on the per-process counter at `0x4DD982C`** (path 4) â€” those ids cannot match across clients by construction **[D]**. `obj+4 & 0x10000000` means "id registered", **not** "authored" **[D]**. Also note `0x9F0B50` is an accessor, not the storage â€” both statements are true, they describe different things. `combat_sync.cpp` currently matches by nearest position **[D]**. Proto is 9, fixed-size struct **[D]**.

**Verdict (static, 2026-10-27) â€” MIXED, and separable at runtime by id range [D].** The paged table has exactly one logical id writer (`sub_A0BBF0`, stores at `0xA0BD40`/`0xA0BD43`): a **non-zero incoming id is stored verbatim** (no arithmetic), a **zero id is minted** by `sub_A1C9A0` (`mov eax,1` / `lock xadd` / `inc eax` / `xor edx,edx`). The counter is initialised **once per process** to `0xF0000000` (`0x1E323C1 mov dword_4DD982C, 0F0000000h`; upper bound `0xF8000000` at `0x4DD9830`), so **minted ids are `0xF0000001+n` in allocation order**. The authored population is proven: `sub_406AE0` reads u64 pairs out of a parsed data container (`406c40 mov ecx,[esi+4]` / `406c43 mov eax,[esi]`) and inserts them verbatim via `sub_A0BE50` **[D]**. Therefore: **`id >= 0xF0000000` â‡’ minted â‡’ session-local â‡’ needs a mapping layer; `id < 0xF0000000` â‡’ data-sourced â‡’ expected equal across clients.** Registration (`sub_A1F2F0`) never touches the paged table â€” the two are orthogonal. `sub_A1DCF0` writes `obj+4 = (id_hi<<18) | (obj+4 & 0xFF03FFFF)`, so the 18-bit handle **survives**: our handle extraction is safe. But `id_hi` bit 10 aliases the `0x10000000` "registered" flag; all observed producers pass `id_hi = 0`, so the alias is latent, not active. If the split holds on the live test, the authored population needs **no** mapping layer and this WP drops to about 3 days.

**Persistence corroboration (2026-10-27) [D].** The object-reference property serialiser (`0xA51910`) nulls
`0xFFFFFFFF` (the null-id sentinel) and every id in `[0xF0000000, 0xF7FFFFFF]` (`a51ca7` / `a51cb8`), so that
band is non-persistent runtime-reference space â€” the same boundary the mint counter produces. **Wire ids must
therefore be `< 0xF0000000` or host-assigned.** Caveat: `0xA51910` is a generic Ptr serialiser with ten
callers; whether the `.sav` stream is one of them is unproven, so this bounds *what the engine considers
persistable*, not what a save file necessarily contains.

Tasks:
0. Log the band first: `(h, id, id>=0xF0000000, mission, frame)` for a fixed authored guard on both clients. If authored ids match, the mapping layer is scoped to minted entities only. Also record whether the authored id sits below `0xF0000000` â€” an authored id inside the band would be non-persistable and must be treated as suspect, not as portable.
1. Confirm `m_ObjectID` stability across a session and across a respawn (probe both; do not assume respawn keeps the id).
2. Add `objId` + class tag to every replicated entity record; bump proto to 10.
3. Receiver keeps `id â†’ local pointer` maps with expiry; unknown id = ignore (never guess a match).
4. Tombstone table for deaths (id + tick, 30 s TTL) so late packets cannot resurrect.

**Oracle:** with two guards standing 0.3 m apart, damage/death applied to guard A never affects guard B, 20/20 trials; a duplicated packet applied twice produces one death. And: for a fixed authored guard, `id` and `h` are equal on both clients and unchanged after reload; and **no minted id (`>= 0xF0000000`) is ever put on the wire raw** â€” every replicated entity carries either an authored id or a host-assigned wire id.

**Estimate:** 1 week. **Risk:** `objId` may be a runtime handle that is reused after death â€” the tombstone handles the symptom, but the real test is "kill 50 NPCs over 20 minutes and check no id collision".

---

### WP5 â€” Shared combat outcomes

**Goal:** T2. Kills, damage, corpses agree.

**Starting facts:** the death recipe is verified **[D]**: `SetLife(-1)` + `flags |= 0x01000000` + is-alive service `+4 |= 0x1000` + death clip `1818493434` + `SetLayer(0x29)` (+ `ai+0x8C=1` as the AI-side stop). `combat_sync.cpp` caught `DAMAGE 0x485B2190 36->35` and `RX KILL 0x458C5120 ok=true` live, one machine **[D]**. Two-machine RX unproven; hostâ†’guest death suspected blind because `GetEntityAI` (`0x6F5F70`) goes blind if `+0xE8` is cleared **[D]**.

Tasks:
1. Rebuild the combat lane on WP4's identity scheme (kill the position matcher).
2. Damage: replicate *delta + resulting life*, not raw damage, so double-application is idempotent.
3. Death: replicate the death event with the id; apply through the verified recipe; verify `is-alive` flips and the corpse persists on the receiver.
4. Answer the `GetEntityAI` blindness question with a probe, not a theory: log AI-pointer liveness for 3 s after death on both sides.
5. Stretch (not required for T2): sync-kill choreography. The shipped MP binary has the vocabulary for exactly this â€” `M2A_StartWaitSynchroSequence`, `R2A_PlayerInPosForSynchroKill`, `M2A_DispatchSynchroSequenceResult`, `ENGINE_WolfpackEndSynchroKill` **[M]**. That is a design oracle we did not know we had; read it before inventing our own.

**Oracle:** 20 kills initiated on each side, 20/20 mirrored within 200 ms, 0 false deaths, corpse present on both, no crash over 10 minutes.

**Estimate:** 2â€“4 weeks. **Risk:** death replication touches AI state; the A3 lesson (masking the lane hides the bug) applies â€” do not "fix" a crash by disabling combat sync and call it done.

---

### WP6 â€” Test infrastructure (runs in parallel; pays for itself)

**Goal:** stop burning two-machine sessions on things a script can decide.

Components:
1. **`fake_peer.py` upgrade** â€” real protocol encode/decode, configurable jitter/loss/reorder/duplication, replay of captured runs, and a scripted "peer walks this path" mode that drives the *local* puppet through the real apply path.
2. **Scripted movement harness** â€” a fixed 5-action sequence (walk, run, climb, swim, fight) that a human can play identically on both machines in < 10 minutes, with a log marker per action so cross-machine logs can be aligned.
3. **Log analyser** â€” parse `phase1_log_<pid>.txt` + `AC4Coop_action_guard.log`, emit one table: packets, desyncs, `maxD` p50/p95/max, action rate, `[AG]` hits, crash markers.
4. **Crash triage playbook** â€” on a crash: find the WER dump in `%LOCALAPPDATA%\CrashDumps`, note fault address + `ECX/ESI`, then map through IDA (reuse `AC4BFSP.exe.i64`), and record whether the faulting object was the puppet (`node-0xE0` vs `g_puppet` â€” note the last crash's `ESI` was a *component*, so this comparison needs the componentâ†’entity link, which is still unknown **[O]**).
5. **Hash the checker.** The analyser must be in version control and its output used as the pass/fail gate, so a future session cannot quietly reinterpret a failure as a pass.

**Oracle:** the analyser reproduces the known-good loopback run (`rx==tx 357 pkt`) and the known-bad A1/A2 runs from their logs.

**Estimate:** 3â€“5 days. **This is the highest-leverage work in the plan** â€” it converts "I looked at it" into a number.

---

### WP7 â€” Join flow and UX

**Goal:** a human can get into a session without a 20-minute ini ritual.

**Starting facts:** symmetric UDP; each side must set `PeerIP` to the *other* machine; wrong address is indistinguishable from "nothing happens" **[D]**. Port `10048` failures were caused by a foreign process holding 47801, fixed by deferred init + `SO_REUSEADDR` **[D]**. Deployed ini and `.asi` were from different generations **[M]**.

Tasks:
1. **Startup banner** in the game log: version, proto, local/peer IP, bind result, "waiting for peer". The absence of a banner should be impossible to misread as success.
2. **Config profiles**: `HOST.ini` / `GUEST.ini` already exist in `dist\` â€” make them the only supported path and derive everything (host flag, peer address) from one key.
3. **Peer discovery, local-first**: broadcast/multicast on the virtual LAN (Radmin/Hamachi/ZeroTier) to fill `PeerIP` automatically; fall back to manual. No server infrastructure â€” this project must not depend on anything Ubisoft owns.
4. **Version handshake**: exchange `NET_PROTO_VER` + build hash, log a loud mismatch instead of silence.
5. Reduce the launch cost: one launch per boot is a documented zombie-process hazard for the Rogue build; check whether BF shares it, and script a clean-kill + relaunch.

**Oracle:** two fresh machines, given only the mod folder and a shared virtual LAN, reach T0 without editing an ini by hand; a version mismatch prints an explicit error.

**Estimate:** 1 week. **Risk:** none technical; this is scope discipline.

---

### WP8 â€” Reactive world (T3) â€” **decision-gated, not scheduled**

**Goal:** guards notice and fight the visitor.

**Starting facts (2026-10-27; this supersedes the earlier "filter" framing):**
- The naive routes are dead: `FocusFlags`/`+0x660` was **disproved as a bitmask** and the dword `+0x660` has **no code references at all** (X-11: zero test/and/or forms with disp `0x660` in `.text`, and the decompiler never renders `+0x660`), so it is neither a bitmask nor a pointer; `FocusFlags`' offset is still unlocated **[D]**; "enemies target guest" was dropped 2026-10-18 **[D]**; ambient NPC sync is closed **[D]**.
- **A3 (runtime fleet, verified):** spawning does not put anything in the AI tick. Task #8 dispatches a vector of subsystem-handler records; membership is **constructor-time and per-subsystem**, and no entity-spawn path calls the appender. "Push the puppet into the AI tick" is not a thing that exists.
- **A3c (verified):** the entity path is a different vector. `Universe+0x18` (count `+0x1E`) holds **weak handles**; register with `mov ecx,[0x02AC1F70]; push <object>; call 0x006608A0`, unregister with `0x006609A0`. Each add/remove broadcasts to `Universe+0x08` (`vtbl+0x54/+0x58`), and the per-frame tick is **five phases** over that list (`0x657BE0/10/40/70/CA0` â†’ `vtbl+0x3C/40/44/48/4C`).
- **A3d (verified, corrects A3c):** the tick reads the **weak observer list at `Universe+0x08`**, not the strong handle table at `+0x18`. `FUN_006608A0` therefore ticks nothing. The five phases are **task #2** (`Engine::BeginFrame`), nullary fan-outs calling `[obj->vtable + 0x3C/40/44/48/4C]`; the only insertion into `+0x08` is `0x0066F630` â† `0x006DED70` â† **script binding `0x006E6C64`**. No component required; sole field gate `[obj+0x880] âˆˆ {0,1}`. **0 of 5 phases is an AI or perception update** â€” this is the generic frame-observer path, so it explains ticking and lifecycle, not guard awareness.

**First experiment (single machine, no gameplay change):**
1. Spawn the puppet as today.
2. Read `[puppet+0x880]` â€” it must be `{0,1}` or the phase gate will reject the observer.
3. Read the `Universe+0x08` observer count.
4. Call the observer insertion `0x0066F630` with the puppet (the path its own scripts use; `0x006608A0` is the wrong table and ticks nothing).
5. Re-read the count â€” **must be +1**, and log whether any of the five phases (`[obj->vtable+0x3C/40/44/48/4C]`) is invoked on the puppet.
6. Read `+0xA0`/`+0xAC` (`AIActivity*`/`AICondition*`, E8); then the detection band `0x013DD550` with the puppet in a guard's cone.
7. Despawn â†’ remove the observer (the matching path for `+0x08`, **not** `0x006609A0`, which is the strong table).

**Open (post-A3d):** is `0x0066F630` safe to call on a mod object (it has one caller and is script-owned), what `[obj+0x880]` actually is, and â€” the remaining T3 question â€” **where the AI/perception system builds its candidate list**, since none of the five phases does it.

**Oracle:** registration oracle first (count +1, phases observed touching it, band leaves `Unaware`), then the original acceptance test â€” 10 trials, guard acquires and attacks the puppet in â‰¥ 8, state consistent on the other machine.

**Estimate:** the registration experiment is **days**; the acceptance test is the part that may still take weeks. **Recommendation:** run it only after T1/T2 are stable â€” a registered puppet that lacks components is exactly the "freeze rather than error" class.

Fallback that survives all of the above: **client-side illusion** â€” nudge a nearby guard's target/behaviour locally when the puppet is close. Cosmetic, single-machine, no wire cost. **[H]** untried.

---

### WP9 â€” Progression / missions (T4) â€” **out of scope; documented so it is not accidentally promised**

Facts that matter if it is ever attempted **[W]**: AC4 saves are **encrypted and bound to an account id** (ACSaveTool exists to re-key between accounts), and there are three autosave slots. Nothing about live mission-state replication has been reversed. Any plan that says "sync missions" without first answering "what is the mission-state object and where does it live" is fiction.

---

### WP10 â€” Distribution and legal

**Goal:** be able to hand the mod to another person without a lawyer.

**Facts [M/W]:**
- The upstream project we forked (**Kamzik123/AC4Coop**) has **no licence file** and was pushed as a single-commit proof of concept (created 2026-10-11, 1 star, 2 forks). "No licence" means *all rights reserved* by default â€” a public release of a fork is not clearly permitted.
- The mod ships no game assets (correct), but it does require an ASI loader (`dinput8.dll`, Ultimate ASI Loader) and the user's own game copy.
- Anti-cheat: none in AC4 SP, so no circumvention issue. Do not touch MP anti-abuse tooling.

Tasks: ask upstream for permission or a licence; if refused, treat the fork as private and document a clean-room path (the technique â€” `EntityBuilder` spawn + `SetTargetAction` â€” is ours to re-describe, but the code is theirs); credit upstream prominently; never bundle the ASI loader, link to it.

**Oracle:** a package that a stranger can install following only the README, with a licence/credits file that states the upstream situation truthfully.

---

### WPX â€” Optional spike (1 day): can MP run a private lobby without Ubisoft?

**Why:** if Ubisoft ever retires AC4's MP services, a co-op-in-MP-maps product becomes the only networked AC4 that can exist. And if it *already* works offline, it is a cheap, fully-networked co-op experience we could point players at today.

**Evidence:** MP contains `isPrivate`, `PrivateCode`, `Lan`, `Lan Matchmaking`, `SigninLanPlatformRequest`, `LoginWithToken_V1`, and the shared `-offline /launchedfromotherexec` argument blob; AC4's MP servers are reportedly **still live in 2026** (community reports, official decommission list unreadable) **[W]**. No AC4 server emulator exists **[W]**.

**Test:** launch via `AC4BFMPLauncher` with `-offline /launchedfromotherexec`, attempt LAN sign-in and a private Wolfpack lobby, capture whether session creation contacts `api-ubiservices.ubi.com`. 1 day, bounded.

**Do not** sink time into a server emulator. That is a different project with a dead-service dependency and no community precedent.

---

## 6. Reverse-engineering backlog (prioritised, each with a method)

| # | Question | Why it blocks | Method |
|---|---|---|---|
| 1 | Is `m_ObjectID` stable across respawn, and is it reused? | identity for all entity sync | live probe: spawn/kill/reload, log ids |
| 2 | Which function binds a live `+0x114`/`+0x118` target for a real player? | tells us whether the puppet *should* have one, and whether the guard should fake it | IDA xrefs on the candidate writers (`0x7312AA`, `0x67BCFB`, `0x693CF8`, `0x694AE0`, `0x67A17F`) |
| 3 | What is the componentâ†’entity link for the anim node? | crash triage says "component, not entity"; we cannot yet ask "is this the puppet?" from a bare node | IDA: fields at node `+0x0..+0x20`, constructor callers |
| 4 | Where does SP merge pad input onto the single player? | gate for M2 (engine-native second player) | IDA around `XInputGetState` sites `0xA065D0`, `0xA28A50`, `0xABF21A` |
| 5 | What does the AI threat/target list actually consume? | T3, after `FocusFlags` failed | IDA: `VisualTargetingComponent` neighbours; live probe of target fields |
| 6 | Ship hull HP, properly | T2 for naval | anchored-ship typed diff â€” see `PLAN-v2.md`'s **P4** section (it gives the method, not an offset) |
| 7 | Mission/objective state object | only if T4 is ever approved | class enumeration (`CODE-MAP.md`: 89 Domino/Mission classes) |

**Method rule:** every entry ends in a *live probe* that could falsify the static reading. The 2026-10-18 diagnosis was static-only and half wrong.

---

## 7. Verification and test infrastructure

### 7.1 What each environment can and cannot prove

| Environment | Can prove | Cannot prove |
|---|---|---|
| **Loopback (self-send)** | transport, decode, spawn, apply, action lane, crash-freedom | latency behaviour, NAT, ordering under real jitter, perception, anything about "the other player" |
| **Loopback + jitter proxy** | extrapolation, clamping, desync recovery | real network topology; two-clock drift |
| **Two machines, virtual LAN** | everything the product actually claims | only that â€” and it needs two people present |
| **Two machines, internet** | NAT traversal assumptions | nothing extra for a virtual-LAN-first product |

### 7.2 Log contract (make this explicit in code)

Every run must answer, from logs alone: (a) which build, (b) which proto, (c) did the hook install, (d) did packets arrive, (e) did the puppet exist, (f) did the action lane fire, (g) did anything desync beyond threshold. If a log cannot answer one of those, add a line until it can.

### 7.3 Crash triage

1. WER dump in `%LOCALAPPDATA%\CrashDumps` (6 recent AC4BFSP dumps exist, 46â€“101 MB).
2. Fault VA + registers â†’ IDA (reuse the 450 MB `.i64` in the game folder; verify it matches the binary hash first).
3. Classify: **our bug** (hook wrote something wrong) vs **engine bug on a legal state** (the action-lane case) vs **engine bug on illegal state we created**.
4. Only category 2/3 get engine-side guards; category 1 gets fixed in our code.

---

## 8. Risk register

| Risk | Likelihood | Impact | Mitigation |
|---|---|---|---|
| A second-machine session is unavailable for weeks | **High** | Schedule stalls | WP6 harness makes each session 10 minutes; keep the plan's non-network work (WP4, WP7, WP1) unblocked |
| Another wrong-offset diagnosis wastes a cycle | Medium | Days | Oracle rule + "static reading must be confirmed by a live probe" |
| The guard's `return 1` breaks animation subtly | Medium | Days | A/B via `GuardNullActionTarget`, watch for frozen/default pose |
| Engine instability after repeated launches (zombie process) | Medium | Hours per reboot | one-launch-per-boot rule, scripted clean kill (2026-10-25: the pad-hook/NVIDIA claim is unverified; the hook is live and required by puppet spawn â€” see RE-AC4\20-input\hook-gating-and-identity-audit.md) |
| Upstream licence blocks public release | **High** | Distribution only | ask early (WP10), ship privately meanwhile |
| Scope creep into T3/T4 | **High** | Months | T3/T4 are explicitly decision-gated |
| Puppet never becomes a real player (M2 unreachable) | Medium | Product ceiling | M1 tiers are a complete product on their own; M2 has an explicit drop gate |
| Ubisoft retires AC4 MP | Certain eventually | Only affects WPX | WPX is optional and 1 day |

---

## 9. Sequence and gates

```
WP0 hygiene â”€â”€â–º WP1 crash run â”€â”€â–º WP2 two-machine â”€â”€â–º T0 shipped
                    â”‚                    â”‚
                    â””â”€â”€â–º WP3 motion â”€â”€â”€â”€â”€â”˜
WP6 harness (parallel from day 1) â”€â”€â–º feeds all of the above
WP4 identity â”€â”€â–º WP5 combat â”€â”€â–º T2 shipped
WP7 UX (after T0, before public release)
WP10 licence (start immediately â€” long lead time, zero cost)
WP8 reactive world  â”€â”€ decision gate: T2 green + a real second player + appetite
WP9 progression     â”€â”€ out of scope, no gate defined
WPX MP/LAN spike    â”€â”€ optional, 1 day, anytime
```

**Order that wastes the least time if only some of it happens:** WP0 â†’ WP1 â†’ WP6 â†’ WP2 â†’ WP3 â†’ WP7. That path yields a *shippable* T0/T1 mod with honest tests. WP4/WP5 is the second tranche. Everything after is a different project.

---

## 10. Decisions the user needs to make

1. **Product tier target.** Ship T1 as "co-op free roam" and stop? Or commit to T2 (shared combat)? T3 is a research programme, not a milestone.
2. **Two-machine availability.** How often can a real second machine be present? This sets the plan's critical path.
3. **M2 appetite.** Do we spend an RE spike (â‰ˆ1â€“2 weeks) on the SP input-merge seam to see whether a *real* second player is reachable â€” knowing the answer may be "no"?
4. **Upstream licence.** Ask Kamzik for permission/licence now (cheap, long lead), or plan to keep this private indefinitely?
5. **Ambient NPC sync.** It is closed by an earlier decision. Confirm it stays closed â€” because T3 is partly "reopen it in a different form", and pretending otherwise will confuse the next session.

---

## 11. Appendices

### 11.A Verified fact register (current, with source)

| Fact | Source |
|---|---|
| Action node at `outer+0xE0`, ctor `sub_681720`, `+0x114`/`+0x118` nulled at `0x681792`; outer ctor `sub_73BEC0`, vtable `off_1E47678`; `+0xDC` bit `0x10` arms the blend path; `+0xD0`/`+0xD2` are arg masks | IDA 2026-10-23 **[V]** |
| Gate `sub_679220`: `(fc&7)==0 â†’ 1`; `(fc&7)==5 && !(b15&4) â†’ 0`; `(b15&2) â†’ 1`; else `f32[0] > f32[1] || fabs(diff) <= 0.0005` | IDA 2026-10-23 **[V]** |
| Fault sites `0x681AED` (`mov eax,[ecx]`), `0x6797DC` (`mov edx,[ecx]`), plus six latent sites | IDA 2026-10-23 **[V]** |
| `sub_681980` caller = `0x734282` only; `sub_679750` caller = `0x7342EA` only; 15 callers of `0x679220`, all `test al,al` | IDA 2026-10-23 **[V]** |
| Six sibling overrides already null-check both fields | IDA 2026-10-23 **[V]** |
| `AC4BFSP.exe` 45,056,040 B, base `0x400000`, no ASLR, 135,109 functions, `.text` 27,494,912 B | IDA / `CODE-MAP.md` **[V/D]** |
| Game folder contains `AC4BFSP.exe.i64` (450 MB) plus 11 `.bak` ASI copies | filesystem 2026-10-25 **[M]** |
| MP exe: Wolfpack Ã—71, `COOP_*` Ã—60, `GameSessionProtocol::*`, `api-ubiservices.ubi.com`, Quazal RDV, `Dedicated` Ã—0, no SP map vocabulary, `multi\` content only | string scan 2026-10-25 **[M]** |
| SP exe: no `GameSessionProtocol`/`JoinSession`/`NetPlayer`/`NetSessionManager`; `Session` hits are `FleetProtocol::*` | string scan 2026-10-25 **[M]** |
| `PlayerPadManager::RegisterPlayer` = `padMgr[pad] = entity`, `0x734500`, 8 slots; SP merges pad input to one player (G3 FAIL with numbers) | `PLAN-v3.md` **[D]** |
| Death recipe (life, flags, is-alive `+4|=0x1000`, clip `1818493434`, `SetLayer(0x29)`) | `PLAN-v2.md:29` **[D]** |
| Proto 9; symmetric UDP; rejects datagrams not from configured `PeerIP` | `STATUS.md`, `net.cpp` **[D]** |
| Two machines worked on build `FDF433D3` (2026-10-12) | `STATUS.md` **[D]** |
| Kamzik123/AC4Coop: created 2026-10-11, 1 star, 2 forks, **no licence** | GitHub API **[W]** |
| AC4 MP reportedly still online in 2026; no server emulator exists; official decommission list unreadable | community posts / search **[W, UNCONFIRMED official]** |
| AC4 saves encrypted + account-bound; ACSaveTool re-keys them | `linuslin0/ACST` **[W]** |

### 11.B Dead-end register â€” do not re-attempt without new evidence

| Route | Verdict |
|---|---|
| Ambient NPC sync | **CLOSED by user decision 2026-10-12** |
| Second local player / pad-1 native input | **CLOSED** (G3 FAIL, measured) |
| `FocusFlags` / enemies-target-guest (`0x02593FB0`, `+0x660` write) | **DISPROVED** (field is a pointer) |
| Specific-NPC spawn (template ids absent from 62/62 forges) | **NO ROUTE** |
| Crowd hash-spawn `FUN_005FD730` | **AVs 3/3** |
| Our clone route (player-object array, off by `0x2000000`) | **CLOSED** |
| Crowd body + player anim state | **CORRUPTS/CRASH** |
| Raw `+0x8D0` anim writes | **DEAD** (engine request channel only) |
| Keep-AI movement gate | **CRASH/FLICKER** |
| Ship: ctor+AddEntity, base Duplicate, direct deep-copy, drive-own, render-override, matrix write, disable ship-ctrl, `DrivingMode=Fixed`, `m_Duplicate`/`m_FastLoad`, forge blob | **all dead** â€” superseded by `EntityGroup` `vtable[3]` clone |
| `spawn_body` (`GetUnusedPadID` detour `0x344CF0`) | **leave off** (NVIDIA compiler/driver interaction) (2026-10-25: the pad-hook/NVIDIA claim is unverified; the hook is live and required by puppet spawn â€” see RE-AC4\20-input\hook-gating-and-identity-audit.md) |
| Pivot to MP exe as co-op host | **Rejected with string evidence** (Â§1.2) |

### 11.C File map

| Path | Role |
|---|---|
| `bf-coop\ref\AC4Coop\src\phase1.cpp` (5,939 lines) | the co-op runtime: capture, apply, puppet, actions, smoothing, diagnostics, hotkeys |
| `...\src\net.cpp` / `net.h` | Winsock UDP peer link, rx queue, `SO_REUSEADDR`, deferred init |
| `...\src\netstate.h` | the wire `PlayerState`, blend slots, `NET_PROTO_VER` |
| `...\src\action_guard.cpp` / `.h` **(new)** | the `0x679220` null-target guard |
| `...\src\Scimitar\**` | RE'd engine types (Entity, EntityBuilder, Human, ActionComponent, PhysicComponent, â€¦) |
| `...\src\Scimitar\Components\ActionComponent.h` | `SetTargetAction`, evaluator layout, blend fields |
| `...\src\Scimitar\AI\Human.h` | `GetActionComponent`, `GetContextByID`, `HumanBody` |
| `bf-coop\STATUS.md` | single source of truth for "what is proven" |
| `bf-coop\MODLOG.md` (3,588 lines) | the journal; every dead end is recorded here |
| `bf-coop\SHIP-RE.md` | ships: class, transform, clone route, crashes |
| `bf-coop\SHIP-COMBAT-PLAN.md` | passenger mode + ship combat phases |
| `bf-coop\COOP-REVIEW.md` | capability ceiling statement and build order (one stale item) |
| `bf-coop\RE-*`, `CODE-MAP.md` | decompilation corpus index, class inventory |
| `bf-coop\tools\` (~400 scripts) | RE probes, deploy, fake peer, log analysis |
| `bf-coop\RUN-TEST-actionguard.md` | the concrete runbook for the current fix |

### 11.D Log lines that decide things

| Line | Means |
|---|---|
| `[AG] guard installed @ 0x00679220` | the null-target guard is live |
| `[AG] null target node=â€¦ a114=â€¦ a118=â€¦ fc=â€¦` | the guard fired (the crash state was reached and defused) |
| `[AG] install FAILED` | prologue mismatch â€” wrong binary or already hooked |
| `[Net] apply â€¦` | a remote state was applied |
| `[Net] action -> N ch=â€¦ ly=â€¦ ratio=â€¦` | the action lane actually issued an action |
| `[Net] cap action=â€¦` | an action was captured locally |
| `[Smooth] frames=â€¦ drop=â€¦ wipe=â€¦ clamp=â€¦ maxD=â€¦` | motion health |
| `[Relay]`, `[Cap]` | entity/event lanes firing |
| `Phase 0 online. module base = 00400000` | the ASI loaded into the game (not a launcher) |
| `[VPad] PLAYER moved2=â€¦ PUPPET moved2=â€¦` | the local-second-player experiment (closed) |

### 11.E Glossary

- **Puppet** â€” the locally spawned `Human` clone that represents the peer's avatar.
- **Action lane** â€” replaying the peer's animation clips via `SetTargetAction`; as opposed to the **locomotion lane** (`HumanGroundData`) which feeds speed/heading.
- **Hybrid loco** â€” `HybridLoco=1`: use locomotion on ground, action replication off-ground. Note the consequence: with it on, ground combat never runs the action lane.
- **Tombstone** â€” a short-lived record of a death so late packets cannot resurrect the entity.
- **Outcome replication** â€” copying state transitions rather than world state.
- **M1 / M2** â€” replicated puppet / engine-native second player.
- **G3** â€” the gate that failed for local second player (`PLAYER moved2=0.81` vs `PUPPET moved2=0.00`).

### 11.F Prior art and external references

- **Kamzik123/AC4Coop** â€” https://github.com/Kamzik123/AC4Coop â€” the upstream this project forks. Free-roam, UDP, puppet + action replication. Created 2026-10-11, no licence.
- **AC:MPR (Assassin's Creed Multiplayer Revival)** â€” community Discord that organises lobbies on the still-live AC4 MP servers.
- **parnic/AC4BFMPLauncher** â€” https://github.com/parnic/AC4BFMPLauncher â€” launches the MP client directly (useful for WPX).
- **NameTaken3125/ACUFixes** â€” https://github.com/NameTaken3125/ACUFixes â€” plugin-loader architecture for an AnvilNext AC title; the model for a stable plugin/injection framework.
- **linuslin0/ACST** â€” https://github.com/linuslin0/ACST â€” save re-keying; proves saves are account-bound.
- **`universal-modder` knowledge base** â€” field notes on the AC4 UDP-bind session; run `um kb search "assassin's creed"` before a cold start.

---

## 12. Bootstrap for the next agent (read this first)

You are resuming a project with no memory of it. Do this, in order, before proposing anything:

1. Read `bf-coop\STATUS.md` (short) and the last 10 sections of `MODLOG.md`. Read this document's Â§0 (conventions) and Â§2 (state).
2. Run `git -C bf-coop\ref\AC4Coop status --short` and `git log --oneline -5`. If the tree is dirty, **commit it before touching anything** â€” an uncommitted tree cost this project its only copy of a shipped build once.
3. Check whether the deployed `.asi` hash equals the hash of `ref\AC4Coop\bin\AC4Coop.asi`. If not, say so before doing anything else; you do not know what is running.
4. Ask which work package is active. Do not pick one yourself.
5. When you make a claim about an offset or a function: open IDA (the `.i64` is in the game folder), get the disassembly, and put the quote in your answer. If you cannot verify, write **[HYPOTHESIS]** and design the cheapest experiment that would kill it.
6. Before declaring any success, state the PASS condition and show the log line or the number. If you have no number, you have no pass.
7. Update `STATUS.md` and append to `MODLOG.md` when you finish. The next agent's only memory is what you write down.

**Current gate, exactly:** the deployed build (`417D56D5`, 236,032 B) fixes the action-lane crash in principle. It has **not been run**. The next action in the project is WP1's 7-minute run, not new code.

---

## 13. Fact-check review (2026-10-25)

Independent adversarial pass over Â§0â€“Â§12. Evidence: filesystem + `Get-FileHash`, zip entry listing (`System.IO.Compression`), byte-level ASCII **and** UTF-16LE scans of both exes (case-insensitive, pattern â‰¥5 chars), line counts, and `Select-String` against `STATUS.md`, `MODLOG.md`, `PLAN-v2.md`, `PLAN-v3.md`, `SHIP-RE.md`, `netstate.h`. Claims checked: 14 dispatch items â‰ˆ 30 individual assertions. Nothing was edited except this section.

| # | Claim in plan | Verdict | Correction / note |
|---|---|---|---|
| 1 | `dist\AC4Coop.asi` = 205,312 B, `7311EAFCâ€¦`, in no zip, in no log | **CONFIRMED** (size/hash/no-zip) Â· **WRONG** ("no log") | 205,312 B, sha256 `7311EAFC443051B1E8139B839265ED488D8015A56C9F5440DE76F184A9D54A1A` âœ“. All 10 zips checked: none holds a 205,312 B `.asi` (nearest 205,824) âœ“. But `MODLOG.md:3207` records "`AC4Coop.asi` 205,312 bytes" as the ASI in a tester package, and `STATUS.md:12` documents the orphan â€” the phrase was copied from STATUS, so its **[M]** tag is really **[D]**, and WP0.1's delete is not risk-free (size match only, no hash). |
| 2 | Game folder: `AC4BFSP.exe.i64` 450 MB + 11 `.bak` ASI copies | **CONFIRMED** | `AC4BFSP.exe.i64` = 450,529,060 B âœ“. `*.bak` = 16 files: exactly **11** `AC4Coop.asi.bak_*` (225,280â€“231,936 B) + **5** `AC4Coop.ini.bak_*` âœ“. |
| 3 | SP exe has **no** `GameSessionProtocol` / `JoinSession` / `NetPlayer` / `NetSessionManager` | **CONFIRMED** | `AC4BFSP.exe` (45,056,040 B): all four = **0 ASCII, 0 UTF-16LE**, also `Dedicated` 0, `Wolfpack` 0, `COOP_` 0. `FleetProtocol` = 122 ASCII, consistent with the FleetProtocol explanation. No correction needed. |
| 4 | MP exe: Wolfpack Ã—71, `COOP_*` Ã—60, `Dedicated` Ã—0, no Havana/Nassau/Kingston/CaribbeanSea | **PARTLY WRONG** | `Wolfpack` = 71 âœ“. `Havana`/`Nassau`/`Kingston`/`CaribbeanSea` = 0 in both encodings âœ“. `COOP_*` = **35**, not 60 (35 distinct strings, e.g. `COOP_SYNCKILL_PLAYER_NAME0..3`); 60 is the case-insensitive count of `coop` (35+22+3) â€” a different pattern. `Dedicated` = 0 ASCII but **2 UTF-16LE** hits, both inside a prose Ezio description ("dedicated to the destruction of the tyrants"), i.e. harmless but not literally Ã—0. |
| 5 | `README-TESTER.txt` has 4 pass bullets; STATUS says 5 | **CONFIRMED** | `What "working" looks like` has exactly **4** bullets; `STATUS.md:28` says "the 5 in `README-TESTER.txt`". Real mismatch. |
| 6 | `phase1.cpp` 5,939 lines; `MODLOG.md` 3,588 lines | **CONFIRMED** | phase1.cpp = 5,939 LF / 5,939 lines âœ“. MODLOG = 3,588 LF but 3,589 lines (no trailing newline) â€” counts agree under `wc -l`; not an error. |
| 7 | proto 9 | **CONFIRMED** | `netstate.h:116`: `NET_PROTO_VER = 9`; enforced at `net.cpp:221`. |
| 8 | `RegisterPlayer` at `0x734500`; G3 `PLAYER moved2=0.81` vs `PUPPET 0.00` | **CONFIRMED** | `PLAN-v3.md:27` (literal `padMgr[pad] = entity`, 8 slots), `:76` and `:77` give exactly those two numbers. |
| 9 | Ship hull HP contested; SHIP-RE says `[[ship+0x5C]+0x84]`, PLAN-v2/MODLOG say unknown/wrong | **CONFIRMED** | All three quotes exist: `SHIP-RE.md:207` "~90% confirmed", `:214` "hull HP confirmed"; `PLAN-v2.md:30` "**unknown**"; `MODLOG.md:2685` = header "â€¦ship-hull HP offset wrong". **Later in time = MODLOG** (2026-10-17 late) over SHIP-RE's C-sections (2026-10-14). Additional: `SHIP-RE.md:452` itself says `+0x5C` = `World`, "NOT status", contradicting its own `:214` â€” the document is internally split, so the plan's "treat as open" is the right call. Note `PLAN-v2.md:75` is only the "P4 â€” Ship hull HP" header, whose text says "find the real hull field with the decomp"; there is no "anchored-ship typed diff" at `:75` â€” mis-citation in Â§2.4 and Â§6 row 6. |
| 10 | Death recipe: `SetLife(-1)`, `0x01000000`, `+4 |= 0x1000`, clip `1818493434`, `SetLayer(0x29)` | **CONFIRMED** | `PLAN-v2.md:29` contains all five elements plus `ai+0x8C=1`, marked "verified live". Â§2.2's own tag says **[D]**, which is correct â€” see #13. |
| 11 | `FocusFlags`/`0x02593FB0` disproved; `+0x660` is a pointer | **CONFIRMED** (disproof) Â· **source correction** | `MODLOG.md:3484`â€“`3500` and the `[FF]` dump at `:3491` (`+660=01E7F474` â†’ write `â€¦75` â†’ pointer-shaped) âœ“. But `0x02593FB0` does **not** appear in MODLOG; it comes from `COMBAT-RE.md:165` and `vt_class_map.txt:1065` (`VisualTargetingComponent`). Citing it as [D] via MODLOG is imprecise. |
| 12 | Two-machine success = build `FDF433D3`, 2026-10-12 | **CONFIRMED** | `MODLOG.md:2232` header "## 2026-10-12 - WORKING"; `:2237` full sha256 `FDF433D3AD6Dâ€¦`; `STATUS.md:137` agrees. |
| 13 | Tags: anything marked [V]/[M] that is only [D] | **TAG-TOO-STRONG (several)** | (a) Â§2.2 "death recipe is verified **[D]**" â€” self-contradicting under Â§0's own definitions; (b) Â§2.1 orphan "present in no log **[M]**" â€” inherited from STATUS.md, not re-measured; (c) line 88 game-binary row **[V]** â€” size 45,056,040 B confirmed here, but "no ASLR / 135,109 functions / `.text` 27,494,912 B" trace to `CODE-MAP.md` (**[D]**), not to a check made this project; (d) Â§7.3 "7 recent AC4BFSP dumps" **[M]** â€” only **6** exist (46.1â€“101.0 MB, so "44â€“96 MB" holds in MiB). |
| 14 | Internal contradictions | **Two found** | (a) Â§1.2 lists `ACGA_Havana` as MP content and, three bullets later, "MP has **zero** SP-world vocabulary: `Havana` 0". Both are true of the *exe* only: `multi\DataPC_ACGA_Havana.forge` (411,303,936 B) exists on disk as an MP Havana map. The scan is exe-scoped but the sentence is content-scoped â€” fix the wording, not the route. (b) Â§2.2 "Ship: EntityGroup clone â€¦ renders" sits beside Â§2.4's own acknowledgement that `COOP-REVIEW.md` calls it blocked; the plan flags it, so this one is handled. Also unstated in Â§2.1's hygiene list: the **deployed** 236,032 B build's source is currently *untracked* (`?? src/action_guard.cpp`, `?? src/action_guard.h`, `M src/dllmain.cpp`, HEAD `99b331e`) â€” WP0's task list omits a commit. |

**Verdict.** The load-bearing evidence holds: the SP exe really has no session layer in either encoding, the MP exe really is instanced `multi\` content with no `Dedicated`-server path, proto is 9, the deployed hash/size match `417D56D5`/236,032 B, the G3 numbers and `0x734500` are quoted correctly, the death recipe matches `PLAN-v2.md:29`, `FDF433D3`/2026-10-12 is right, and the plan's own "unproven" hedges are honest. Every error found is a *counting or attribution* error, not a route error: the plan is safe to act on for WP0 â†’ WP1 â†’ WP6 â†’ WP2, and the route conclusions (R1 now, R2 as oracle, M2 gated) are not weakened by anything above. The one error with a real consequence attached is item 1: the orphan is described as "present in no log" and slated for deletion, when `MODLOG.md:3207` shows a 205,312 B `AC4Coop.asi` was shipped inside a tester package â€” back it up (or hash it against that package) before deleting. Fix items 1, 4, 13, 14 when the plan is next edited; do not treat them as blockers.
