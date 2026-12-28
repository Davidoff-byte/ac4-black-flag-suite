# INI key reference (plan item X14)

Every config key `AC4Coop.asi` reads, re-extracted from the source **2026-11-08 (X14 refresh)** after
this session's additions. No source was changed; the live ini was read only.

Method: `Select-String -Path ref\AC4Coop\src\*.cpp -Pattern 'GetPrivateProfile(Int|String)A'`, then the
same pattern applied line-by-line with a regex so that (a) two calls on one line are both counted and
(b) the default is taken from the call itself instead of being read out of a comment.

Measured now:

* **87 literal call sites** in 8 files (`phase1.cpp`, `dllmain.cpp`, `net.cpp`, `deref_guard.cpp`,
  `action_guard.cpp`, `build_gate.cpp`, `combat_observe.cpp`, `windowed.cpp`).
* **81 distinct literal keys**: 70 `[Coop]`, 3 `[Display]`, 8 `[Net]`.
* **+4 helper-only keys** — `HookFrame`, `HookPad`, `HookWindowed`, `HookMultiInstance` reach
  `GetPrivateProfileIntA("Coop", key, 1, ...)` at `dllmain.cpp:245` (`HookEnabled(key)`), so the key
  name comes from the caller, not from a literal. They are marked **helper** below.
* **85 distinct key names in total** (81 literal + 4 helper).
* Six keys are read twice: `ShipHPSync`, `EntitySelfTest`, `[Net] Enabled`, `LocalPort`, `PeerPort`,
  `PeerIP` — 81 + 6 = 87 call sites. ✔

`NET_PROTO_VER = 11` (`ref/AC4Coop/src/netstate.h:141`; "11: entity chunking + worldId, hullHP removed,
shipMaxHP") — both peers must match. **The previous copy of this file said 10 at `netstate.h:119`; that
was already stale before this sweep.**

Live ini diffed: `D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4Coop.ini`
(17,154 bytes, 246 lines, 59 keys). Result in §4: **1 stale, 26 relying on defaults**.

> Line numbers in this file were re-derived today and are **not** the ones from the previous sweep —
> `phase1.cpp` alone is 9,895 lines now and nearly every row moved. Cite this file, not an older copy.

---

## 1. `[Coop]` — 74 key names (70 literal + 4 helper)

| section | key | default | meaning | file:line |
|---|---|---|---|---|
| Coop | ActionDeathLog | 0 | action-death log (probe output) | `phase1.cpp:4154` |
| Coop | BindDiag | 0 | pad-bind diagnostic logging | `phase1.cpp:9023` |
| Coop | CombatObserve | 0 | 4 prologue hook patches on combat sites, log only (5000-line cap) | `combat_observe.cpp:387` |
| Coop | CombatTest | 0 | F15 single-player GO/NO-GO combat experiment; writes dead encoding to one guard | `phase1.cpp:8889` |
| Coop | CorpseKeepSec | 30 | age a corpse out of the packet after N s (floor 0 = never); corpses are also capped at 24 records/snapshot so a corpse-heavy scene stays inside one 26-record chunk | `phase1.cpp:4172` |
| Coop | CrowdProbeIntegrate | 1 | crowd probe: actually add the built entity (0 = build + log only) | `phase1.cpp:869` |
| Coop | CrowdProbeLiveKeys | 1 | crowd probe: read live selector keys | `phase1.cpp:703` |
| Coop | DamageRelay | 0 | relay health/damage between peers; off = one static int test per matched entity, no engine access | `phase1.cpp:4924` |
| Coop | Diag | 0 | periodic diagnostic scope printers (per-world walk sampling + 5 s formatting); high volume | `phase1.cpp:3924` |
| Coop | DisableCrowd | 0 | alias that also sets `g_disableSpawns` | `phase1.cpp:9828` |
| Coop | DisablePuppetAI | 1 | disable the puppet's behavior component (pure playback dummy) | `phase1.cpp:9803` |
| Coop | DisableSpawns | 0 | decline every ambient spawn so both clients see the same empty world | `phase1.cpp:9827` |
| Coop | DriveActions | 1 | replicate the peer's action clip onto the puppet | `phase1.cpp:9802` |
| Coop | DriveContext | 0 | replicate the peer's Human CONTEXT (parkour/climb/swim); experimental | `phase1.cpp:9801` |
| Coop | DriveContextMask | `""` (string) | bitmask of contexts the puppet may enter (release ini uses `0x440` = InAir\|Swim) | `phase1.cpp:9822` |
| Coop | DriveLocomotion | 0 | replicate speed/heading onto the puppet | `phase1.cpp:9797` |
| Coop | EntityHost | 0 | this client owns entity spawning (host = 1) | `phase1.cpp:5442` |
| Coop | EntitySelfTest | 0 | entity lane self-test | `phase1.cpp:4664`, `phase1.cpp:5509` |
| Coop | EntitySelfTestMax | 1 | self-test entity count | `phase1.cpp:5546` |
| Coop | EntitySelfTestOffset | 0 | self-test id offset | `phase1.cpp:5549` |
| Coop | EntitySync | 0 | replicate NPC entities | `phase1.cpp:5440` |
| Coop | FixNullReturn | 1 | wrap the `sub_733FB0` caller at `0x006817FA`; removes a guaranteed NULL-deref crash | `deref_guard.cpp:997` |
| Coop | ForceUnknownBuild | 0 | proceed on an unrecognised EXE build instead of refusing | `build_gate.cpp:420` |
| Coop | GhostMarkerSuppress | 1 | remove the player-marker clone the ghost ship spawns (hooks `0x1223790` add / `0x114CC30` deactivate; refuses engine teardown when `+0x3C` is non-null) | `phase1.cpp:2032` |
| Coop | GhostProxy | 0 | duplicate the peer's ship as a local "ghost proxy" (bounded oldest-overwrite source ring, ≤8 id pairs; no supported hide seam, so the source stays visible) | `phase1.cpp:1100` |
| Coop | GuardNullActionTarget | 0 | action guard at `0x00679220`; **changes engine logic**, needs a supervised run | `action_guard.cpp:264` |
| Coop | GuardNullTarget | 1 | six null-target guards on `[node+0x114]`/`[node+0x118]` | `deref_guard.cpp:995` |
| Coop | GuardStaleTarget | 1 | validates the object loaded at `0x006795FD` (the `0x0073448F` crash) | `deref_guard.cpp:996` |
| Coop | GuestKillMirror | 1 | mirror guest-side kills | `phase1.cpp:7120` |
| Coop | HookFrame | 1 | install the frame hook (**helper**) | `dllmain.cpp:245` |
| Coop | HookMultiInstance | 1 | allow a second game instance (**helper**) | `dllmain.cpp:245` |
| Coop | HookPad | 1 | install the pad hook (**helper**) | `dllmain.cpp:245` |
| Coop | HookSgm | 1 | SGM hook (live ini sets it 0) | `phase1.cpp:9885` |
| Coop | HookWindowed | 1 | install the windowed-mode hook (**helper**) | `dllmain.cpp:245` |
| Coop | HostileOnly | 0 | restrict entity sync to bodies hostile to the local player (`0x17114C0` faction test); list layout verified, never called in a live game — opt-in | `phase1.cpp:3604` |
| Coop | HybridLoco | 1 | per-context action ownership; exactly one action-writer at all times | `phase1.cpp:9804` |
| Coop | IdentityBand | 0 | read-only id-band diagnostic, 32 nearest entities, once/sec | `phase1.cpp:8888` |
| Coop | IdResolver | 1 | use the id resolver instead of raw pointers | `phase1.cpp:9843` |
| Coop | InstallHooks | 1 | master switch; 0 disables every hook | `dllmain.cpp:244` |
| Coop | IntegratePuppet | 0 | actually add the puppet to the world + `RegisterPlayer` (0 = build + log) | `phase1.cpp:543` |
| Coop | KillTrace | 1 | kill tracing (log; no ini comment — see §4.3) | `phase1.cpp:3383` |
| Coop | KrLog | 0 | key-resolution log | `phase1.cpp:9815` |
| Coop | LegacyPadIdHook | 1 | legacy pad-id hook path | `phase1.cpp:9861` |
| Coop | MinBlendInMs | 100 | blend length when the peer cut with no blend (0 = copy the cut) | `phase1.cpp:9817` |
| Coop | NetStrictPeer | 1 | reject packets from a peer that fails the proto/identity check | `phase1.cpp:8881` |
| Coop | NullReturnObserver | 1 | detour `sub_733FB0` prologue, log NULL returns; read-only but a hot-path detour | `deref_guard.cpp:999` |
| Coop | Probe | 0 | low-volume probe lane: the one-shot per-world `[Ident]` entity walk; `Diag=1` also enables it | `phase1.cpp:3931` |
| Coop | PuppetParkX | 0 | park the puppet at this X when idle | `phase1.cpp:9807` |
| Coop | PuppetPhysics | 0 | drive the puppet's physics body | `phase1.cpp:1451` |
| Coop | RegisterPad1 | 0 | additionally `RegisterPlayer(pad=1)` for the puppet | `phase1.cpp:567` |
| Coop | RelevanceRadiusM | 250 | replicate an NPC within this many m of self/peer (0 = no filter) | `phase1.cpp:9835` |
| Coop | ReloadBuilder | 1 | reload the player's released EntityBuilder by id before building | `phase1.cpp:500` |
| Coop | SceneAware | 1 | scene-key gating of replication | `phase1.cpp:8882` |
| Coop | SeekOnSwitch | 1 | seek a new clip to the peer's playback phase instead of frame 0 | `phase1.cpp:9816` |
| Coop | ShipDump | 0 | dump ship state (probe) | `phase1.cpp:2868` |
| Coop | ShipDumpFloats | 0 | dump ship floats (probe, verbose) | `phase1.cpp:2872` |
| Coop | ShipGhost | 0 | spawn a ghost ship for the peer | `phase1.cpp:8884` |
| Coop | ShipGhostSelfTest | 0 | ghost-ship self-test | `phase1.cpp:8885` |
| Coop | ShipHPSync | 0 | replicate the peer's ship hull HP (read `GcLShip+0xD0` via vtable slot 0x1B4, write via slot 0x12C; max HP at `+0xB4`) — `ops/evidence/hull-hp-found.md` | `phase1.cpp:1000`, `phase1.cpp:8886` |
| Coop | ShipPassenger | 0 | replicate the peer as a ship passenger | `phase1.cpp:8883` |
| Coop | ShipRelevanceRadiusM | 1000 | ship relevance radius (ships use their own wider radius) | `phase1.cpp:9836` |
| Coop | ShipSync | 1 | replicate ship transforms/state | `phase1.cpp:2610` |
| Coop | ShipTest | 0 | **ship-test harness** — sinks quest ships (see save safety, RELEASE-PROFILE §C) | `phase1.cpp:2831` |
| Coop | ShipTestFracPct | 45 | harness: damage fraction percent | `phase1.cpp:2835` |
| Coop | ShipTestRadiusM | 250 | harness: search radius for test ships | `phase1.cpp:2836` |
| Coop | StageLog | 0 | stage/animation log | `phase1.cpp:9813` |
| Coop | SyncEnemiesOnly | 1 | sync only enemy NPCs, not civilians | `phase1.cpp:3912` |
| Coop | SyncMaxEntities | 32 | how many of the nearest candidates are actually emitted (clamped to `MAX_SYNC_ENTITIES`) | `phase1.cpp:3950` |
| Coop | SyncRadiusM | 60 | proximity scope that replaced the class filter, clamped to 0..1000; 0 = no cutoff | `phase1.cpp:3939` |
| Coop | TransformProbe | 0 | read-only transform source dump (wire/cc1A0/cc1C0/node), every 30 frames | `phase1.cpp:8887` |
| Coop | VPadEnable | 0 | virtual pad (second-player input injection) — master switch | `phase1.cpp:372` |
| Coop | VPadTest | 0 | virtual-pad test pattern | `phase1.cpp:384` |
| Coop | WatchDeadBit | 0 | Ctrl+Alt+L: PAGE_GUARD on `svc+4`, catches the dead-bit writer | `phase1.cpp:8895` |
| Coop | WatchTarget | 0 | Ctrl+Alt+J: read-only address dump for the nearest soldier | `phase1.cpp:8894` |

## 2. `[Display]` — 3 keys

| section | key | default | meaning | file:line |
|---|---|---|---|---|
| Display | Borderless | 0 | borderless (WS_POPUP) when windowed | `dllmain.cpp:538` |
| Display | ForceWindowedMs | 5000 | how long to keep re-asserting windowed after attach (code default 5000 ms; live ini 0) | `windowed.cpp:101` |
| Display | Fullscreen | 0 | 0 = windowed (needed for two instances), 1 = leave fullscreen | `dllmain.cpp:537` |

## 3. `[Net]` — 8 keys

| section | key | default | meaning | file:line |
|---|---|---|---|---|
| Net | Enabled | 0 | peer-to-peer link master switch; 1 on **both** machines | `net.cpp:675`, `phase1.cpp:8908` |
| Net | InterpDelayMs | 100 | render the puppet this many ms behind local time (~100 LAN, 150–200 jittery WAN) | `phase1.cpp:9830` |
| Net | InterpMaxExtrapMs | 100 | extrapolation cap when a packet is late | `phase1.cpp:9831` |
| Net | Interpolation | 1 | 1 = buffer + lerp, 0 = snap to latest packet | `phase1.cpp:9829` |
| Net | LocalPort | 47801 | local UDP port | `net.cpp:677`, `phase1.cpp:8910` |
| Net | PeerIP | `"127.0.0.1"` (string) | the **other** machine's IP | `net.cpp:680`, `phase1.cpp:8906` |
| Net | PeerPort | 47801 | peer UDP port (same-PC test uses a different port for auto port-swap) | `net.cpp:678`, `phase1.cpp:8911` |
| Net | SnapshotHz | 20 | snapshot send rate | `phase1.cpp:9798` |

---

## 4. Diff against the live ini (re-measured 2026-11-08)

Live ini has **59** keys. The code has **85** key names. Intersection **58** (`CorpseKeepSec` is newer
than the live ini; it is not one of the 59).

### 4.1 Stale — in the ini, not read by any key literal: **1**

| key | ini line | finding |
|---|---|---|
| `GamerProbe` | `AC4Coop.ini:20` | No literal `GetPrivateProfile*` read found in `ref\AC4Coop\src\*.cpp`. It is not one of the `HookEnabled` helper keys either, so it is most likely a leftover from an older build. **Not proven dead** — a literal could live in a translation unit outside `src\*.cpp` or be built by string concatenation; to close it, grep the whole tree for the string `GamerProbe`. Leave it in place; it is inert either way. |

The four `HookEnabled` keys (`HookMultiInstance`, `HookPad`, `HookWindowed`, `HookFrame`) are **not**
stale — they are read at `dllmain.cpp:245` with the key name supplied by the caller.

### 4.2 Relying on defaults — in the code, absent from the ini: **26**

`[Coop]` (24): `ActionDeathLog`, `CrowdProbeIntegrate`, `CrowdProbeLiveKeys`, `DamageRelay`, `Diag`,
`DisableCrowd`, `EntitySelfTest`, `EntitySelfTestMax`, `EntitySelfTestOffset`, `GhostMarkerSuppress`,
`GhostProxy`, `GuestKillMirror`, `IdResolver`, `NetStrictPeer`, `Probe`, `PuppetParkX`, `PuppetPhysics`,
`SceneAware`, `ShipGhostSelfTest`, `ShipPassenger`, `SyncMaxEntities`, `SyncRadiusM`, `VPadEnable`,
`VPadTest`.

`[Net]` (2): `SnapshotHz` (default 20), `InterpMaxExtrapMs` (default 100).

Most of those turn a feature **off** by default, so relying on the default is harmless. The ones whose
default is a *behaviour* (`SceneAware`=1, `NetStrictPeer`=1, `IdResolver`=1, `GuestKillMirror`=1,
`GhostMarkerSuppress`=1, `SyncRadiusM`/`SyncMaxEntities`=60/32) are written out explicitly in
`ops/release.ini` so a shipping build cannot silently inherit a different value.

Note `GhostMarkerSuppress` is absent from the live ini and therefore **on in the live game** by code
default — the old duplicate marker was never seen there because the fix predates that ini.

### 4.3 Drift worth knowing

* `ForceWindowedMs`: code default 5000 (`windowed.cpp:101`), live ini 0. The live file relies on the
  engine starting windowed on its own; `Fullscreen=0` is what actually does the work.
* `GuardNullTarget=0` and `GuardStaleTarget=0` in the live ini, against a code default of 1 and a
  shipping recommendation of 1. That is a deliberate A/B ("quiet build") as of `pre-deploy-20261108b`,
  but it means the live config currently runs with two of the three crash guards **off**.
* `NullReturnObserver=1` in the live ini, against the shipping policy of OFF (hot-path detour).
* `LegacyPadIdHook=0` in the live ini, against a code default of 1 — i.e. the live config is *not* the
  config that a "carried from the tested run" comment implies. `ops/release.ini` now records this.
* Ship-test/probe keys are all **on** in the live ini: `ShipTest=1`, `ShipDump=1`, `ShipDumpFloats=1`,
  `ShipGhost=1`, `ShipHPSync=1`, `BindDiag=1`, `HostileOnly=1`. This is a lab configuration, not a
  release configuration — see `RELEASE-PROFILE.md` §B.

### 4.4 Encoding damage in the live ini

Parts of the live ini still contain mojibake (`A??'A+?T...`) inside comments: the file has been
rewritten at least once with a mismatched code page. Keys and values are intact (all parse), but any
comment text on those lines is unreadable. Do not treat the live ini as documentation; use this table.
When rewriting it, write ASCII only.

---

## 5. Changed since the previous sweep (X14 refresh, 2026-11-08)

Four keys are new since the last extraction; one changed shape (printed, same default); every line
number moved.

| key | default | what changed |
|---|---|---|
| `Coop:GhostProxy` | 0 | **new** — ghost-proxy ship duplication lane (`phase1.cpp:1100`) |
| `Coop:GhostMarkerSuppress` | 1 | **new** — suppresses the player-marker clone on the ghost ship (`phase1.cpp:2032`); default **on** |
| `Coop:Diag` | 0 | **new** — periodic diagnostic scopes (`phase1.cpp:3924`) |
| `Coop:Probe` | 0 | **new** — low-volume one-shot probe lane, no longer silenced by `Diag=0` (`phase1.cpp:3931`) |
| `Coop:HostileOnly` | 0 | pre-existing, unchanged default, now read through `HostileOnly()` at `phase1.cpp:3604` and reported in the status print |

Counts: literal keys 76 → **80** (65 → 69 `[Coop]` literals, i.e. +4; `[Display]` 3 and `[Net]` 8
unchanged), and key names including the 4 `HookEnabled` helpers 80 → **84**. Literal call sites **86**.

Counts after `249133b` (the paragraph above is the earlier record): literal keys 80 -> **81** (69 -> 70
`[Coop]` literals, i.e. +1 `CorpseKeepSec`; `[Display]` 3 and `[Net]` 8 unchanged), key names including the
4 `HookEnabled` helpers 84 -> **85**, literal call sites 86 -> **87**. The table above lists 85 code keys;
`release.ini` carries 86 keys = 85 code keys + the inert `GamerProbe`. Counted from the table rows and a
parse of `release.ini`, not carried over.

Also caught in this refresh: `NET_PROTO_VER` is **11**, not the 10 the previous copy of this file
recorded — see the header. Anything that pinned proto 10 (release template header, test notes) needs the
same correction; the release template has been updated in the same pass.
