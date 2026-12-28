# Co-op map (2026-11-08)

> **STALE — `ship_sync.cpp` was deleted** in commit `bfc5423`
> ("remove dead ship_sync.cpp"); no `ship_sync*` file remains in `ref/AC4Coop/src`, and no `docs/dead/`
> note was written for it (`PLAN-CLOSURE.md` D5). Wherever this page still describes `ship_sync.cpp` as
> "reference only", read it as **deleted**. Current status of every capability: **`STATUS-TRUTH.md`**;
> which evidence files are current/superseded: **`EVIDENCE-INDEX.md`**.

One page for the whole mod: what loads, what it patches, what crosses the wire, what actually works, and
what is missing. Everything here has a file:line or a receipt behind it; nothing is inferred from a name.

## 1. Load chain

```
AC4BFSP.exe  (PE32 x86, image base 0x400000, no ASLR, no .reloc)
  └─ dinput8.dll (5.4 MB loader)
       └─ AC4Coop.asi  (305,664 B, built from e405494; [Build] line is the first line of every log)
            DllMain (dllmain.cpp:563)
              1. BuildGate::Verify        – sha256 of the running exe vs known_builds.txt; fails closed
              2. HookMultiInstance        – IAT patch on CreateMutexW (allows a 2nd process)
              3. HookWindowed             – CreateWindow style patch (RVA 0x65A0)
              4. HookFrame -> Phase1::InstallFrameHook   (phase1.cpp:8603)
                   reads all [Coop]/[Net] keys, then installs:
                   • Human::Update frame detour  RVA 0x12FAACD  (steal 6)
                   • GetUnusedPadID detour       RVA 0x54D0     (LegacyPadIdHook=0 disables)
                   • spawn hooks                 RVA 0x39B8D0 / 0x1578B50  (only if DisableSpawns)
                   • SetGlobalMatrixInternal      VA 0x00528200 (HookSgm=0 disables)
              5. ActionGuard::Init        – detour at 0x00679220 (GuardNullActionTarget=0 = OFF)
              6. DerefGuard::Init         – 6 per-site guards + 1 stale-literal + null-return fix
              7. CombatObserve::Init      – 4 log-only detours (CombatObserve=0 = OFF)
              8. poll thread (20 Hz): virtual-pad hook once xinput1_3.dll appears
```

Hook gates: `[Coop] InstallHooks=1` **and** the per-hook key; unknown build ⇒ module stays resident and
patches nothing.

## 2. Source map (`ref\AC4Coop\src`)

| file | size | role |
|---|---|---|
| `phase1.cpp` | 497,192 | everything: puppet spawn/despawn, state capture/apply, entity sync, kill lane, ship probes, HUD-less debug keys |
| `deref_guard.cpp` | 50,709 | 6 site guards + stale-literal guard + null-return fix + NULL-return observer |
| `net.cpp` | 32,376 | UDP transport, three message types, delta entity encoding |
| `dllmain.cpp` | 30,598 | DllMain chain, key poll, multi-instance/windowed hooks |
| `combat_observe.cpp` | 20,451 | 4 prologue detours that only log (`[CO] site=…`) |
| `build_gate.cpp` | 17,033 | BCrypt sha256 of the running exe → KNOWN / UNKNOWN_BUILD |
| `paths.cpp` | 15,025 | ASI dir, ini, log dir (never assumes the cwd) |
| `action_guard.cpp` | 12,475 | 7-byte detour at `0x679220`; "does this node have a bound target?" |
| `HookMath.cpp` | 12,461 | own matrix/quat math |
| `windowed.cpp` | 4,523 | window style patch |
| `pattern_scan.cpp` | 4,115 | strict scanner, rejects shortened signatures |
| `ship_sync.cpp` | 3,934 | **reference only, not compiled**; its hull-HP source is disproved |
| `Hook.cpp` | 1,834 | E9 detour + NOP fill |

`Scimitar\` (52 headers) is a reconstructed layout mirror, not engine code.

## 3. Wire (NET_PROTO_VER = 11 -- heading said 9 until the 2026-11-08 sweep, one UDP socket)

| message | magic | contents |
|---|---|---|
| Player | `AC4C` | seq, worldId, sceneKey/cell, matrix, speeds, heading, movement context (2 ground / 10 swim / 30 climbing…), 7 stalking counters, actionAlias/channel/layer, `blendFactors[46]`, actionRatio, blend-in triple, timeScale, SwimBlock, ship block |
| Entity list | `AC4E` | delta-encoded: header + `u32 key, u8 kind, u16 fieldMask` then changed fields; `epoch` invalidates both bases; static NPC = 7 B instead of 56 |
| Kill | (kind=3) | death entries kept out of the snapshot slot, 32-slot ring, read by `Net::GetKillEntities` |

Tick: capture local → `Net::Send` → `Net::DrainRemote(8)` → interpolate (`InterpDelayMs=100`,
`InterpMaxExtrapMs=100`) → `ApplyRemoteState`. Peer accepted only if `NetStrictPeer` and recv < 2000 ms;
entity snapshot expires after 3 s; `worldId` mismatch ⇒ puppet not shown; `sceneKey` is the interior gate.

## 4. What actually works (measured)

Full feature-by-feature matrix, with gates and gaps: **`ops/COOP-FEATURES.md`**. Summary table:

| capability | state | evidence | gate |
|---|---|---|---|
| puppet spawn | **works** | live (D1/D3 builds) | `InstallHooks`,`IntegratePuppet=1`,`RegisterPad1=1` |
| puppet movement | **works** | live, C11 position mirror `avgD=0.06` | `PuppetPhysics=0` |
| action/animation replication | **partial** | source only: alias+46 blend factors+ratio+blend-in; no live claim | `DriveActions=1`,`HybridLoco=1` |
| damage relay | **partial** | host-authoritative `hp`/`hullHP`; guest death detection only | `GuestKillMirror` |
| death/kill relay | **works** | live, C7 (VERIFIED-BINARY+LIVE) | `KillTrace=1` |
| enemy sync | **partial** | predicate verified (`kind==2/3` + role set); C24 **incomplete** (no faction) | `SyncEnemiesOnly=1`,`EntitySync=1` |
| AI / stealth perception | **absent** | design only (T5: puppet has no perception registration) | — |
| objectives / missions | **absent** | no code | — |
| ships / naval | **partial** | `ship_sync.cpp` not compiled; hull HP source disproved | `ShipGhost=0`,`ShipPassenger=0` |
| ambient NPCs | **partial** | C8 one AI vtable; C9 vtables never attached | `EntitySync`,`DisableCrowd` |
| HUD / markers | **absent** | no code, no key | — |
| save / load | **absent** | no code | — |
| identity (id resolver) | **unverified** | C14 never run in game | `IdResolver` (default 1) |
| interpolation | **present** | ring buffer, no live claim | `[Net] Interpolation=1` |

## 5. Known defects / seams

1. **Empty-handle singleton — handled at the choke point, not everywhere.** `GetObjectID`/`HandleManager`
   can return `&dword_4DD5F8C` (VA `0x4DD5F8C`), a real mapped singleton, not null. `handleResolve`
   (`phase1.cpp:251-259`) **does** test for it and returns null — verified in the source, not assumed.
   What is *not* covered is `deref_guard`, whose wild-pointer bound is `0x00010000`: a raw
   `[node+0x114]`/`[node+0x118]` that held the singleton would pass the guard. Whether the engine ever
   stores the singleton in those slots is **unverified** — the highest-risk unknown left.
2. **Enemy filter incomplete (C24).** Role set is right (PS3-confirmed), but faction (allies/enemies
   lists, properties 1 and 2 on the Faction object) is not modelled, so "hostile" is still not known.
3. **Ship hull HP disproved.** `netstate.h` and `ship_sync.cpp` disagree; the field regenerates.
4. **Guard disabled on purpose.** `GuardNullActionTarget=0` after the 2026-11-08 crash (D-022).
5. **`+0x660` is read by nothing** (X-11): not FocusFlags, not a pointer.
6. **`Evil` classification vtables** (`0x027106A8`) are component vtables; the "AI bearing" test measures
   component attachment (X-13).

## 6. Execution order

**Offline, no game:**
1. Move the empty-handle singleton from "unverified risk" to "measured": log it at the two handle-resolve
   sites (ship, puppet) — no behaviour change, evidence for the next run.
2. Faction L2: find the property accessor used with immediates 1 and 2 (`Faction_IDEnum`) and confirm on
   the pinned exe. This is the only path to a real "hostile" predicate.
3. Register the deref hosts `0x00679750` / `0x00681980` and the name table `0x01406C70` as spine units.

**Needs the game (one machine):**
4. One solo run on the deployed build → `coop_report.py --expect-hash <asi>` baseline (kills/sync lines).
5. 420 s action-lane run only after the guard is fixed or deliberately disabled (currently disabled).

**Needs a second machine (the only way to close D-01/G3):**
6. `dist/2pc-kit-2026-11-08` (ASI `1ac9730a`) → host/guest → `coop_report.py` on both logs with
   `--expect-hash 1ac9730a`.

## 7. How this map was checked

- Code facts: greps over `ref\AC4Coop\src` (file sizes, `GetPrivateProfile*` sites, `VirtualProtect`/E9
  sites, `Net::` call sites) — 2026-11-08.
- Live facts: `phase1_log_4468.txt` (91 lines, build `12058eb9`, `commit=ee52fe0`), plus the audit.
- Oracle baseline: `coop_report.py phase1_log_4468.txt --expect-hash 1ac9730a` → `build agree` PASS,
  `crashes` PASS; the network/sync/slot checks FAIL **because that run was a solo loopback boot**, which
  is the expected result, not a defect.
