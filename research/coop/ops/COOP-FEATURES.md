# Co-op features map (2026-11-08)

> **CORRECTION ON ITEM #6 (identity / id resolver) — read this first.** The `[Sync] bind sent=51 bound=51
> unmatched=0 meanErr=0.00 maxErr=0.00` line previously quoted here (and in `FEATURE-QUEUE.md` #6) **does not
> exist on disk**. The only `sent=51` capture is a failure: `[Sync] bind sent=51 bound=0 unmatched=51
> meanErr=0.00 maxErr=0.00` (`phase1_log_26972.txt:4135`). The one real success is `[Sync] bind sent=12
> bound=12 unmatched=0 meanErr=0.01 maxErr=0.13` (`phase1_log_28764.txt:289`), captured in a run with
> `rx=0 pkt` (`:181`) — **local binding only, no peer round-trip**. Identity is therefore **PARTIAL**, not
> `WORKS` and not "never run". Verbatim quotes and caveats: `evidence/verdicts-from-logs.md` §1; status rows:
> `STATUS-TRUTH.md` §1 row 15 and §7. Feature states here are superseded by **`STATUS-TRUTH.md`**
> §1/§3/§4; evidence-file status (CURRENT/SUPERSEDED/WITHDRAWN) is governed by **`EVIDENCE-INDEX.md`** — not
> by the `evidence` column below.

Companion to `COOP-MAP.md` (architecture) — this file is the **feature-by-feature** truth: what is built,
what is proven, what is switched off in the shipped config, and what does not exist.

States: **WORKS** = live-proven · **PARTIAL** = built but a lane or proof is missing · **OFF** = built and
intentionally disabled · **UNVERIFIED** = built, never exercised · **ABSENT** = no code.

Read the `gate` column carefully: several features exist but are **off in the deployed ini**.

## Headline

`[Net] Enabled=0` in the live `AC4Coop.ini`. **The deployed configuration is a solo/tester setup** — no
packet is sent or received until that is 1 on both machines and `PeerIP` points at the other one. Every
network feature below is therefore untested *in the state the game is in right now*, independent of code
quality.

## Session / transport

| feature | state | code | evidence | gate (live) | what's missing |
|---|---|---|---|---|---|
| UDP peer link | **WORKS (loopback-proven)** | `net.cpp:408-413` | live 2026-11-08: game applied 46 peer states and the peer received 10,633 packets (`RX player … AC4C`, `RX entity … AC4E … epoch=24 count=5..12`), `decode_failures=0` | `[Net] Enabled` (**1** in the experiment ini) | a non-loopback peer for the real gate |
| snapshot cadence | WORKS | `phase1.cpp:8605` | source | `SnapshotHz` (default 20, clamp 60) | — |
| interpolation | WORKS | `ComputeInterpolated` | source, no live claim | `Interpolation=1`, `InterpDelayMs=100`, `InterpMaxExtrapMs=100` | live smoothness number |
| strict peer match | WORKS | `phase1.cpp:7801` | source | `NetStrictPeer` (absent → 1) | — |
| world / scene gate | WORKS | `worldId`, `sceneKey` | source | — | — |
| disconnect / despawn | WORKS | 3 s TTL, `DespawnPuppet` | source | — | live check |
| protocol version guard | PARTIAL | `NET_PROTO_VER=11` in every message (9 in the pre-sweep text) | source | — | no explicit handshake log |
| join flow | PARTIAL | — | TASKBOARD T16/T18 | — | a documented 2-machine run |

## Puppet

| feature | state | code | evidence | gate (live) | what's missing |
|---|---|---|---|---|---|
| spawn from cached builder | **WORKS** | `TrySpawnPuppet` | live (D1/D3) | `InstallHooks`, `IntegratePuppet=1` | — |
| own pad slot | PARTIAL | `GetUnusedPadID` detour | live when enabled; **detour off in the live ini** | `LegacyPadIdHook` (**0**) | set 1; puppet otherwise enrols on the player's pad |
| position mirror | **WORKS** | `ApplyRemoteState` | live, `avgD=0.06`, 33 kB/s (C11) | `PuppetPhysics=0` (absent) | — |
| physics warp mode | PARTIAL | `SetGlobalMatrixInternal(&m,true)` | source (C10) | `PuppetPhysics` (0) | live A/B |
| teleport on world switch | PARTIAL | SGM seam | source | `SeekOnSwitch=1` | live |
| action / animation replication | **PARTIAL** | alias+channel+layer, `blendFactors[46]`, ratio | source only — **no live claim** | `DriveActions=1`, `HybridLoco=1`, `MinBlendInMs=100` | one live log proving the puppet's clip matches |
| locomotion drive | PARTIAL | — | source | `DriveLocomotion=1` (live ini) | live proof |
| puppet AI suppression | WORKS | — | source | `DisablePuppetAI=1` | — |
| ship passenger placement | OFF | `ShipPassenger` | source | `ShipPassenger` (absent → 0) | live proof |
| despawn on peer loss | WORKS | — | source | — | live check |

## Combat

| feature | state | code | evidence | gate (live) | what's missing |
|---|---|---|---|---|---|
| damage relay | PARTIAL | `hp` in `EntityState` | C5'/C7 — host-authoritative | `GuestKillMirror` (absent → 1) | guest-side damage application proof |
| death / kill relay | **WORKS** | kill ring, 32 slots | C7 VERIFIED-BINARY+LIVE; C6' partly disproven | `KillTrace=1` | overflow line is `OutputDebugString` only → invisible to the log oracle |
| kill trace | WORKS | `[KT]`/`[GKT]` | `coop_report.py` self-test 18/18 | `KillTrace=1` | no live log yet on this build |
| action-lane null-target guard | **OFF** | `action_guard.cpp` | D-022: enabling it crashed 2026-11-08 | `GuardNullActionTarget` (**0**) | fix the return path, then one attended run |
| deref guards (6 sites) | OFF | `deref_guard.cpp` | source | `GuardNullTarget` (**0**), `GuardStaleTarget` (**0**) | decide per crash-class policy |
| null-return fix | **ON** | `deref_guard.cpp:99` | source | `FixNullReturn` (absent → **1**) | live confirmation |
| null-return observer | **ON** | `deref_guard.cpp:966` | source; latest log shows the cave installed | `NullReturnObserver` (absent → **1**) | — |
| combat observation | OFF | `combat_observe.cpp` | source | `CombatObserve` (**0**) | needed to prove damage lanes |
| enemy targeting / filtering | **READY (gated)** | `IsFighterBody` + **T26** `IsEnemyOfOwner` (`0x1719FF0`, `__cdecl`, ABI verified) | C21 verified; faction predicate proven by the "Nuke Enemies" handler | `SyncEnemiesOnly=1`, `HostileOnly` (0) | enable `HostileOnly=1` and confirm the survivor set in one run |

## NPC / entity

| feature | state | code | evidence | gate (live) | what's missing |
|---|---|---|---|---|---|
| entity snapshot sync | **PARTIAL (local sync proven; peer round-trip unproven)** | `EntitySyncTick`, delta codec | live 2026-11-08 build `8d4d3d0`: `[Sync] bind sent=12 bound=12 unmatched=0 meanErr=0.01 maxErr=0.13`, in a run with `rx=0 pkt` (`phase1_log_28764.txt:181`) — the resolver bound everything it sent, but no peer was listening. Previously claimed `sent=51 bound=51`: that string is not on disk, and the only `sent=51` line is `sent=51 bound=0 unmatched=51` (`phase1_log_26972.txt:4135`). See `evidence/verdicts-from-logs.md` §1 | `EntitySync=1`, `EntityHost=0` (guest) | two real clients for the remaining gate |
| delta encoding | WORKS | 7 B static vs 56 B full | source | — | — |
| identity (id resolver) | **PARTIAL (local binding proven)** | `IdResolver` | C14: `[Sync] bind sent=12 bound=12 unmatched=0 meanErr=0.01 maxErr=0.13` (`phase1_log_28764.txt:289`) — but `rx=0 pkt` (`:181`), so local binding only; the previously quoted `sent=51 bound=51` is not on disk (`sent=51 bound=0` at `phase1_log_26972.txt:4135`). `evidence/verdicts-from-logs.md` §1 | `IdResolver` (absent → 1) | a peer round-trip; `[Sync] bind` is the oracle |
| slot identity | UNVERIFIED | `[Slot] bind` | C14 — see `evidence/verdicts-from-logs.md` §1 | — | same run |
| ambient NPC sync | **ABSENT** (dropped) | — | decision | `DisableCrowd` (absent → 0) | closed by decision, not a bug |
| NPC class names | PARTIAL | `ActionRoleNames` receipt | 0–28 confirmed on PC | — | 29/30 have no PC string |

## World / presentation

| feature | state | code | evidence | gate (live) | what's missing |
|---|---|---|---|---|---|
| ships / naval replication | PARTIAL | `ship_sync.cpp` **not compiled** | C13 not portable; hull HP **disproved** | `ShipSync` (absent → 1), `ShipGhost=0`, `ShipPassenger=0` | find real hull HP (`ShipHealthData`) |
| ship ghost | OFF | — | source | `ShipGhost` (0) | needs hull HP first |
| AI / stealth perception | **ABSENT** | — | T5: puppet has no perception registration | — | the whole feature |
| objectives / missions | **ABSENT (design ready, route corrected)** | no code | holder `MissionManager` (`0x61EDC0`); `OBJECTIVE_*` events carry no ids, so state must be read from the manager | — | multi-day |
| HUD / markers | ABSENT | — | — | — | none |
| save / load | ABSENT | — | — | — | none |
| virtual pad | OFF | `VPadEnable` | source | `VPadEnable` (0) | — |
| windowed / borderless | OFF | `windowed.cpp` | source | `HookWindowed=1` + `[Display]` | — |
| multi-instance | ON | IAT patch | source | `HookMultiInstance=1` | — |
| build gate | WORKS | BCrypt sha256 | `[BG] verdict=KNOWN` today | `ForceUnknownBuild=0` | — |

## Corrections this pass

- **C24 is stale.** It says the enemy filter "covers Guards only", but `IsFighterRole`
  (`phase1.cpp:2690-2704`) accepts 10 roles — 1,3,5,6,15,16,17,23,25,28 — and that set checks out against
  the PS3 enum (receipt `73B4B0`/`54EC00`). The remaining gap is **faction**, not the role list.
- **`handleResolve` already treats the empty-handle singleton as null** (`phase1.cpp:251-259`); earlier map
  text implied otherwise.

## What a 2-player session can do today

With `[Net] Enabled=1`, matching `worldId`/`sceneKey`, and a reachable peer: the puppet **appears, gets a
pad, and mirrors position**; **deaths relay**; **actions/animations are attempted** but unproven. Enemies
may sync by role, without faction. There is **no perception, no objectives, no HUD, no save sync**, and
ships only insofar as a hand-built ghost path that is not compiled.

## Priority (dependency order)

1. **Turn the network on and run it** — `[Net] Enabled=1`, `PeerIP`, one two-machine run with
   `dist/2pc-kit-2026-11-08` (ASI `1ac9730a`); `coop_report.py --expect-hash 1ac9730a` on both logs.
   Nothing below can be judged before this exists.
2. **Identity** (C14) — the same run settles it: `[Sync] bind` / `[Slot] bind` are the oracle.
3. **Faction L2** — property accessor with immediates 1 and 2 (`Faction_IDEnum`); only then is "hostile"
   a fact rather than a role guess.
4. **Guard fix** — the return-path bug behind D-022; until then the crash class ships unmitigated.
5. **Action replication proof** — one log where the puppet's `actionAlias`/blend matches the peer's.
