# Log guide — the 90 log tags, in eight families

Every line the ASI writes starts with a bracketed **tag**: `[Net]`, `[KF]`, `[GhostProxy]`, …
The tag tells you which lane emitted it, and therefore what kind of decision the line is reporting.
90 distinct tags exist. They fall into **eight families**, below. Emit counts are the measured
census (how many emit sites carry that tag), not how often a tag appears in any one run.

**How to read a line.** `<tag> <key=value ...>` — the tag names the family, the `key=value` pairs are
the decision. No field is decorative: if `applied=0` is printed, something refused, and the same line
carries the reason. Quoted strings below are the **format strings from `ref/AC4Coop/src`**, with `%d`
style placeholders — they are the shape of the line, not a captured sample.

Three literals that are **new in the current build** (the older docs said they did not exist):

- **`[AC4Coop] CFG`** — 85 lines at init, one per key actually read, `[AC4Coop] CFG <section>.<key>=<value>`;
  a key that is absent is marked `= <value> (default)`. **run** family.
- **`[AC4Coop] RUN`** — one line at init: `build=<commit> tree=<tree> proto=<NET_PROTO_VER> ini=<path>
  pid=<pid> exe=<path>`. **run** family.
- **`[E] ev=`** — the event line: sixteen transitions, one line each. **Cross-cutting**, not a ninth
  family — see "the event line" below.

`[Net] cfg`, `[AC4Coop] build commit=%s tree=%s` and `[Build] asi=%s commit=%s tree=%s` all still exist;
`CFG` and `RUN` are additions, not replacements.

## the event line — `[E] ev=`

`[E]` is **additional** to the eight families, not a re-shuffle: no tag changes family, the 90/90
placement below is untouched, and these sixteen sites report transitions the family lines already
name (they are the event form of the same decisions). `triage.py` reads them.

| event | written to |
|---|---|
| `link-up`, `link-down`, `peer-first-packet`, `world-change`, `scene-change`, `ghost-spawn`, `ghost-despawn`, `ghost-latch-clear`, `proxy-pick`, `bind`, `death-applied`, `death-unsettled`, `corpse-budget` (13) | `phase1_log_<pid>.txt` |
| `proto-mismatch`, `size-mismatch`, `reject` (3) | `net_log.txt` — the recv thread, `OutputDebugString` |

A complete picture therefore needs **both** files.

`world-change` fires only when the **world id** changes (`world=<old>-><new>`); `scene-change` fires when
only the scene cell key changes within one world (`world=<w>`). The previous build named both
`world-change`, which read as "the world changed" once per scene cell — the split makes the two real.

**Healthy**

```text
[E] ev=link-up peerMs=%u world=%08X scene=%08X
[E] ev=bind slot=%u objId=%llu ent=%08X via=%s
[E] ev=peer-first-packet protoVer=%u expected=%u accepted=%d count=%u
```

`link-up` (and no following `link-down`) is the liveness fact; `bind` mirrors `[Slot] bind`;
`peer-first-packet … accepted=1` is the same gate as `[Join]`.

**Bad**

```text
[E] ev=link-down peerMs=%u world=%08X scene=%08X
[E] ev=proto-mismatch lane=%s got=%u expected=%u            (net_log.txt)
[E] ev=size-mismatch n=%d expected=%d                       (net_log.txt)
[E] ev=reject lane=entity reason=world-mismatch             (net_log.txt)
[E] ev=death-unsettled objId=%llu ent=%08X attempts=%u reason=terminal-drop lastRefusal=%s
```

`link-down` = the session ended (crash, unload, or world change). `proto-mismatch` /
`size-mismatch` = build skew, and `reject` = a packet dropped before applying state — all three are in
`net_log.txt`, so grepping only the phase1 log will miss them.

## The eight families

| family | meaning | tags (count) | emits |
|---|---|---|---|
| **run** | process lifecycle, build, config, hook install | `AC4Coop` 21, `BG` 27, `Build` 4, `Hook` 4, `Paths` 2, `SGM` 3, `HB` 1 | 62 |
| **net** | transport, socket, wire, join | `Net` 46, `Join` 1 | 47 |
| **sync** | capture/apply of bodies: scope, bind, mirror, slots, ids | `Phase1` 32, `Mirror` 24, `Enum` 13, `Sync` 8, `Slot` 6, `Map` 6, `Cap` 3, `Id` 3, `IdRes` 3, `Obj` 1 | 99 |
| **ship** | ghost, hull, proxy, sail, ship runtime | `GhostProxy` 15, `Ship` 13, `ShipSync` 13, `GP` 9, `ShipHP` 8, `Sail` 5, `ShipSpawn` 5, `GhostMarker` 4, `ShipDup` 3, `ShipDrive` 1, `ShipHPSync` 1, `HBar` 1, `Smooth` 1 | 79 |
| **death** | kill path, tombstones, corpse budget | `Kill` 26, `KF` 17, `Death` 15, `KT` 11, `GKT` 7, `DieClip` 4, `AD` 3, `KR` 1 | 84 |
| **health** | health/damage relay and health-object walks | `Health` 13, `HealthDiff` 8, `DR` 8, `RelayTest` 6, `Relay` 2 | 37 |
| **input** | pad, keys, windowing, pad-manager gate | `Input` 12, `VPad` 11, `Gate` 11 | 34 |
| **probe** | diagnostics: gated dumps, watch traps, self-tests | `Probe` 31, `DG` 26, `CO` 19, `WB` 17, `CT` 15, `AG` 11, `ShipDiff` 11, `NO` 10, `NR` 9, `ShipCtor` 9, `Rev` 8, `ShipPhys` 8, `TD` 7, `FF` 7, `SIG` 7, `Phys` 7, `Dump` 6, `Scene` 6, `Tpl` 6, `ShipHold` 6, `Data` 5, `MI` 5, `TP` 5, `Ident` 4, `Fight` 4, `Target` 4, `ShipPhysC` 4, `IB` 3, `Drive` 3, `Guard` 2, `KH` 2, `P98` 2, `Pup` 2, `ShipDump` 2, `ShipTest` 2, `Arch` 1, `BindDiag` 1, `Crowd` 1, `Frame` 1, `G10` 1, `ShipDelta` 1, `ShipFloat` 1 | 282 |

Totals: 7 + 2 + 10 + 13 + 8 + 5 + 3 + 42 = **90 tags**, 724 emit sites.

---

## run

Process lifecycle, build identity, config resolution, hook installation. These lines are written at
load time, before any networking.

**Healthy**

```text
[Build] asi=%s commit=%s tree=%s
[AC4Coop] build commit=%s tree=%s
[AC4Coop] RUN build=%s tree=%s proto=%u ini=%s pid=%u exe=%s
[AC4Coop] CFG %s.%s=%d%s
[AC4Coop] CFG Net.PeerIP=%s
[AC4Coop] CFG Coop.DriveContextMask=%s%s
[BG] ts=<local ISO8601 ms> pid=<pid> path=<...> size=<n> mtime=<filetime> sha256=<hex> imagebase=<0x...> verdict=KNOWN <label>
[Hook] GetUnusedPadID detour: installed
```

At the current pin the `[Build]` line renders as `asi=63c8ae7c…4da1a8 commit=cddbc41 tree=clean` (`ops/PIN.json`;
earlier pins `297c862`/`F39070B0` and `249133b5`/`BF64A5CD` are superseded). Since `cddbc41` the `krreject` line reads
`total=N k/r:n …` with a space after the total. It is the **first** bytes written to the log, and `verdict=KNOWN`
means the image the ASI is patching was recognised. `tree=clean` means the ASI was built from an
unmodified checkout.

`RUN` renders once, e.g. `build=249133b5 tree=clean proto=11 ini=…\AC4Coop.ini pid=12372 exe=…\AC4BFSP.exe`
— the one line that says *which build, which ini, which process* was actually running. `CFG` follows it
with 85 lines, one per key read, rendered as `[AC4Coop] CFG Net.LocalPort=47801`; a key the ini does
not set prints the fallback value and is tagged ` (default)`, e.g.
`[AC4Coop] CFG Coop.DriveContextMask=(empty) (default)`. Absent keys are visible, not invisible.

**Bad**

```text
[Build] unavailable
verdict=UNKNOWN_BUILD
[AC4Coop] build commit=%s tree=%s          (with tree=dirty)
[AC4Coop] CFG Net.PeerIP=127.0.0.1         (loopback: you are talking to yourself)
```

`[Build] unavailable` = the ASI could not read its own hash. `UNKNOWN_BUILD` = the EXE is not the one
this build was verified against — nothing downstream is trustworthy. A **missing** `RUN`/`CFG` block
means the ASI never got as far as the ini dump — check that `AC4Coop.ini` sits next to `AC4BFSP.exe`
before reading any other line.

## net

Transport only: socket setup, the wire, rejects, the first packet of a session. `[Net] up:` and the
`[Net] dropped packet …` line go to `OutputDebugString` (they land in `net_log.txt`, not the phase1 log
file); the counters and `[Net] cfg` are in the phase1 log.

**Healthy**

```text
[Net] cfg enabled=%d peer=%s local=%d peerPort=%d strictPeer=%d
[Net] up: bound:%d -> %s:%d
[Net] stats tx=%u pkt, %u B, %u recs  rx=%u pkt, %u B  |  %.1f kB/s up, %.1f kB/s down  |  mirror ok=%u nobod=%u steal=%u rejects=%u protoMismatch=%u
[Net] rx rejects=%ld protoMismatch=%ld sizeMismatch=%ld stale=%ld (datagrams dropped without applying state)
[Join] first entity packet: protoVer=%u expected=%u accepted=%d count=%u
```

Healthy is `rejects=0 protoMismatch=0 sizeMismatch=0` and `rx` non-zero with `accepted=1`. On host A with
`deploy/A.ini` that `cfg` line renders `peer=192.168.1.50 local=0 peerPort=47801 strictPeer=1`, and
`peer=` must be the **other** machine — `127.0.0.1` on a two-PC run is the silent-failure case.

**Bad**

```text
[Net] dropped packet from unexpected source %s (expected %s)
[Net] %s packet REJECTED protoVer=%u expected=%u (both peers must run the same build)
[Net] player packet SIZE MISMATCH n=%d expected=%d (peer build differs; protoVer=%u)
[Net] entity packet REJECTED: header worldId != local world (world change in progress?)
```

`unexpected source` = `PeerIP` is wrong (usually still `127.0.0.1`); the real peer is being dropped and
**no counter increments**. `REJECTED protoVer` / `SIZE MISMATCH` = build skew: different ASI or
different `NET_PROTO_VER`. Not a desync — the packet never applied.

## sync

The core lane: what the sender decided to send (`[Sync] scope`), how many object ids bound
(`[Sync] bind`, `[Slot] bind`), and what the receiver did with each snapshot (`[Mirror]`).

**Healthy**

```text
[Sync] scope candidates=%u inRadius=%u hostile=%u unknown=%u sent=%u captures=%u sentPerCap=%.2f (SyncEnemiesOnly=%d, SyncRadiusM=%d, SyncMaxEntities=%d, HostileOnly=%d)
[Sync] bind sent=%u bound=%u unmatched=%u meanErr=%.2f maxErr=%.2f
[Slot] bind slot=%u objId=%llu -> ent=%08X via=%s
[Mirror] snapshot death objId=%llu ent=%08X applied=1 retry=0 attempts=%u
```

The invariant on `[Sync] bind` is **`sent == bound + unmatched`**; `meanErr`/`maxErr` are metres, so a
healthy bind is a small error, not zero. `applied=1 retry=0` is the only passing death form.

**Bad**

```text
[Sync] krreject total=%u%s%s
[Mirror] snapshot death objId=%llu ent=%08X applied=0 retry=1 attempts=%u lastRefusal=%s
[Mirror] refused to steal ent=%08X (already objId=%llu, wanted %llu)
[Mirror] objId table evicted n=%d (cap 256)
```

`applied=0` carries `attempts` and `lastRefusal` — the refusal name is the diagnosis, not the count.
`krreject` non-zero means the key-role filter dropped captures before they were ever sent.
`evicted n=` means the 256-entry table overflowed and bindings were forgotten.

## ship

Ghost ship, hull HP, proxy selection, sail state, ship physics lane.

**Healthy**

```text
[GhostProxy] pick src=%08X id=%u cls=%u peerCls=%u delta=%.0f idx=%d retry=%u classMiss=%d camSrc=%s
[GhostProxy] hull-prewrite max=%.0f cur=%.0f
```

Healthy pick is `retry=0 classMiss=0` with `cls` and `peerCls` equal (or a `delta` inside the tier
band). Hull prewrite is the "before" value the readback is checked against.

**Bad**

```text
[GhostProxy] hull-readback FAIL want=%.1f/%.1f got=unwritten (max setter refused)
[GhostProxy] hull-readback FAIL want=%.1f/%.1f got=%.1f/%.1f
[GhostProxy] shipHP out of band raw=%g -> %g reason=%s
[GhostProxy] fallback reason=hull-write-failed
```

`got=unwritten` = the max-HP setter refused outright. `out of band` = a sanitised value, and `reason=`
says which band rule fired. `fallback` = the proxy gave up and the ghost will not have the peer's hull.

## death

Detection, the kill path, tombstones, and the corpse budget (packing only — it never decides who died).

**Healthy**

```text
[KT] local death detected objId=%llu ent=%08X hp=%u->%u
[KF] verdict ent=%08X life=%u engineDead=%d
[Cap] corpse budget bound=%s kept=%u dropped=%u
[Cap] ent=%08X dead=1 via=%s ai=%08X (captured into the snapshot)
```

`hp=%u->%u` is the transition that proved death; `[KF] verdict` is the independent re-read
(`life=65535` and `engineDead=1` together is the engine's own death fact). `dropped=` is a **packing**
count, not a lost death.

**Bad**

```text
[KT] death push SKIPPED objId=%llu ent=%08X reason=%s
[KF] EXCEPTION 0x%08X (ent=%08X) - kill aborted
[KF] no health service (ai=%08X) -> skip
[Death] unresolved objId=%llu ent=%08X attempts=%u reason=terminal-drop lastRefusal=%s
```

A skipped push is a death the peer will never learn about. `kill aborted` = the SEH guard fired inside
the kill path. `terminal-drop` = the id never resolved and the record was given up on.

## health

The health service: object walks, health differences, write traps, and the damage relay path.

**Healthy**

```text
[Health] guard=%p human=%p e+0C=%08X e+58=%08X e+5C=%08X e+60=%08X | h+5C=%08X h+60=%08X h+64=%08X
[Mirror] hp relay objId=%llu ent=%08X life %d -> %d (host %d, local max %d)
[Relay] objId=%llu vanished dead=%d life=%u
```

The `[Health]` walk is a chain of readable pointers; every field non-`(unreadable)` means the service
resolved. `hp relay` is the applied form — `(host, local max)` is the clamp context.

**Bad**

```text
[Health]   e+E8=%08X svc=%08X (unreadable)
[DR] Life was written by eip=%08X (write@%08X)
[HealthDiff] EXCEPTION code=0x%08X
[RelayTest] no soldier within 40m
```

`(unreadable)` = the health service pointer did not resolve; anything derived from it is a guess.
`[DR]` is a write-trap firing — an unexpected writer touched `Life`, which is exactly what the trap
exists to catch.

## input

Pad and key injection, the pad manager, and windowing.

**Healthy**

```text
[Gate] padManager=%p
[Input] inputMgr(dword_2ABE524)=%08X
[VPad] verdict: whichever moved owns the pad-1 input
```

The pad manager resolving to a non-null pointer is the precondition for any injected input.

**Bad**

```text
[Gate] pad manager unreadable
[Gate] no world
```

A null/unreadable pad manager means injection is impossible this session; the family has no other
failure literal, so a *missing* `[Input]` line is itself the failure signal (absence rule).

## probe

Diagnostics. Everything here is gated by an ini switch (`Diag=0`, `Probe=0`, `ShipDump=0`, …) and is
expected to be **silent** in a release. These lines exist to explain a run, never to decide one — with
the deliberate exception of the self-test result lines (`[CT] RESULT`, `[RelayTest]`).

**Healthy**

```text
[Probe] F8: world=%p player=%p
[Ident] --- world=%p worldId=%llu entities=%d ---
[CT] RESULT stayed_dead=%d resurrected=%d lost=%d
```

**Bad**

```text
[Probe] F8: no world (not in-world)
[Frame] EXCEPTION 0x%08X in on-frame work (skipped)
[Pup] mode=%s physics=%d collision=%s          (physics=0 = the puppet is not physical)
```

If probe tags appear in a run that was supposed to be a release profile, the config was not the
release profile — check the `[Net] cfg` / ini before reading anything else.

---

## grep cookbook — eleven questions, eleven one-liners

PowerShell, from the folder holding the logs. `<log>` = the `phase1_log_*.txt`; `net_log.txt` is the
separate socket log (it holds the lines that go to `OutputDebugString`).

| question | one-liner |
|---|---|
| What config ran? | `Select-String <log> -Pattern '\[AC4Coop\] (RUN\|CFG)\|\[Net\] cfg'` |
| Did the link come up / shut down? | `Select-String <log> -Pattern '\[E\] ev=link-(up\|down)'` |
| Which file has which event? | `Select-String <log>,net_log.txt -Pattern '\[E\] ev='` |
| Did the peer get dropped? | `Select-String net_log.txt -SimpleMatch 'dropped packet from unexpected source'` |
| Did bind succeed? | `Select-String <log> -SimpleMatch '[Sync] bind'` |
| Was the filter on? | `Select-String <log> -SimpleMatch '[Sync] scope'` |
| Did the ghost spawn? | `Select-String <log> -SimpleMatch '[GhostProxy] pick'` |
| Was the hull applied? | `Select-String <log> -Pattern '\[GhostProxy\] hull-(prewrite\|readback)'` |
| Did a death apply? | `Select-String <log> -Pattern '\[Mirror\] snapshot death\|\[Cap\] ent='` |
| Did a corpse get budgeted? | `Select-String <log> -SimpleMatch '[Cap] corpse budget'` |
| Did anything reject? | `Select-String <log>,net_log.txt -Pattern 'rejects=[1-9]\|REJECTED\|SIZE MISMATCH\|krreject total=[1-9]\|lastRefusal='` |

The whole run, decided in one command instead of eleven: `py ops/tools/triage.py <log> [net_log.txt]`
(12 checks, PASS / FAIL / SILENT, exit `0` = no FAIL, `1` = FAIL, `2` = unparseable file).
`py ops/tools/coop_report.py <log>` is the older, coarser gate (exit `0` / `1` / `2`); it predates
`CFG`, `RUN` and `[E]`.

---

## Placement notes

Every tag appears exactly once above. Places where the tag's actual emit site contradicted the
obvious guess:

- `BG` is in **run**, not probe: `[BG] ts=… verdict=KNOWN|UNKNOWN_BUILD` is build provenance/trust
  (`build_gate.cpp`), read before any run is meaningful.
- `Hook` and `SGM` are in **run**: both emit at install time (`[Hook] GetUnusedPadID detour: installed`).
- `Gate` is in **input**, not net: its lines are `[Gate] padManager=%p` / `[Gate] pad manager
  unreadable` — a pad-manager precondition, not transport.
- `GhostMarker` is in **ship**: it reports suppression on the ghost ship's cloned player marker.
- `[Ship*]` splits two ways: the **runtime** lanes (`Ship`, `ShipSync`, `ShipHP`, `ShipSpawn`,
  `ShipDrive`, `ShipDup`, `ShipHPSync`) are in **ship**; the **dump/diagnostic** tags (`ShipDump`,
  `ShipDiff`, `ShipPhys`, `ShipPhysC`, `ShipCtor`, `ShipHold`, `ShipFloat`, `ShipDelta`, `ShipTest`)
  are in **probe**. `[Ship*] (all)` would otherwise put the same tag in two families.
- `DR` stays in **health**: `[DR] Life was written by eip=…` is a health-write trap, not a generic probe.
- `AC4Coop` stays in **run** and now carries three shapes: `[AC4Coop] build …` (one line),
  `[AC4Coop] RUN …` (one line) and 85 `[AC4Coop] CFG …` lines. `[E]` is **not** a tag family at all —
  it is the cross-cutting event line above, additional to the 90 and outside this table.
- `CO` (19), `DG` (26), `AG` (11), `NO` (10), `NR` (9), `SIG` (7), `MI` (5) are emit sites whose
  literals are assembled outside a plain `L("…")` call; their family is **probe** on the strength of
  their ini switches (`CombatObserve`, `Diag`, `GuardNullActionTarget`, …). Flagged rather than guessed.

**Sources.** Tag census: the 90-tag emit counts in this repo's log-tag census. Every quoted literal
was read from `ref/AC4Coop/src` with `Select-String` on 2026-11-09 (`phase1.cpp`, `net.cpp`,
`dllmain.cpp`, `build_gate.cpp`, `combat_observe.cpp`, `action_guard.cpp`). Format strings only — no
captured sample is claimed, and whether a given line appears in a past log is not asserted here.

**Late additions, re-read at commit `0c737d8` (`phase1.cpp`, `net.cpp`):** `[AC4Coop] CFG`
(`phase1.cpp:9369`, plus the `Net.PeerIP` and `Coop.DriveContextMask` string forms at 9374/9376),
`[AC4Coop] RUN` (`phase1.cpp:9325`), and the `[E] ev=` sites (`phase1.cpp` 2362, 4227, 5522, 5572,
5593, 5599, 5945, 9764, 9769, 9838, 10029, 10037, 10041; `net.cpp` 560, 580, 587, 594). These are
**additional** tags — the 90/90 family placement above is unchanged.
