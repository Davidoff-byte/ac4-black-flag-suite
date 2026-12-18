# Pre-flight — before the two-machine (D-01) run, 2026-11-09

> **HISTORICAL SNAPSHOT (2026-11-10).** The pin named here (`249133b5`/`BF64A5CD`) is superseded by `297c862`/`F39070B0`
> (`ops/PIN.json`). B1 is resolved on host A (installed ASI hash == pin, verified by `solo_gate.py preflight`);
> B2-B4 are resolved in the installed ini. §4 item 4 is wrong: the startup stamp is `RUN build=<PIN.commit>`.
> The check list is now executable: `py -3.14 ops/tools/solo_gate.py preflight --mode peer` on EACH machine.

Every value below was **re-measured in this pass**, not carried from an earlier report. Where a check could
not be made, it says so.

## 1. Source and build — CLEAN

| check | result |
|---|---|
| `ref/AC4Coop` HEAD | `249133b` — HO-3 + C2-m3 + decomp.py evidence-sha |
| uncommitted source | **0** files |
| staged pin | `dist/builds/PIN-249133b5-BF64A5CD.asi`, 337,408 B, `BF64A5CD…C5A64C` |
| `bin/AC4Coop.asi` | same 337,408 B, **same hash** — the pin is the build |
| `spine_gate.py` | `VERDICT: OK` (44 receipts, 8 engine calls, 0 unitless) |
| `wire_model_test.py` | `PASS` — PlayerState 576 B / 50 fields, EntityState 52, EntityPacket 6672 |
| `peer9.py --selftest` | `SELFTEST PASS 576 / 52 / 6672` |
| `coop_report.py --selftest` | `selftest: OK` (20/20) |
| `ops/release.ini` | 86 keys, **no debug key `=1`** |

## 2. Deployment — NOT READY. Four blockers, all verified

### B1 — the installed ASI is an old build

```
deployed  D:\...\Assassin's Creed IV Black Flag\AC4Coop.asi   312,320 B   F362CBB1…
pin       dist/builds/PIN-249133b5-BF64A5CD.asi               337,408 B   BF64A5CD…
```

The deployed file is **25,088 bytes smaller** and a different hash. Every diagnostic added this session
(`[Net] … SIZE MISMATCH`, `stale=`, `hostile=`/`unknown=`, `[GhostProxy] pick … camSrc=`,
`[Cap] corpse budget`) is **absent** from what is currently installed. A run on this binary would report none
of them and the eight unobserved batches would stay unobserved for no reason.

**Proven by search, not inferred from the size** — each literal is present in the pin and absent from the
deployed file:

| literal | deployed | pin |
|---|---|---|
| `SIZE MISMATCH` | absent | present |
| `hostile=%u unknown=%u` | absent | present |
| `camSrc=` | absent | present |
| `corpse budget` | absent | present |
| `terminal-drop` | absent | present |
| `engine-not-dead` | absent | present |

### B2 — `PeerIP=127.0.0.1` with `NetStrictPeer` defaulting to 1 = silent failure

```
deployed ini:  PeerIP = 127.0.0.1
               NetStrictPeer = <absent>
code default:  GetPrivateProfileIntA("Coop","NetStrictPeer", 1, …)     // = 1
```

`net.cpp` drops any packet whose source address is not `PeerIP`, and **the entire counter block sits inside
the `else`** — so a dropped peer increments nothing. `rx=0`, no rejects, only one
`[Net] dropped packet from unexpected source …` line, while this machine's own loopback traffic keeps
`tx`/`rx`/`proto=11` looking healthy.

### B3 — asymmetric ports require a mirrored config; copying the ini to both machines gives a one-way link

```
deployed ini:  LocalPort = 47801      PeerPort = 47802
```

The module binds `LocalPort` (`INADDR_ANY`) and sends to `PeerIP:PeerPort`. So `47801→47802` **works only
if the other machine is configured `47802→47801`**. Copy the same file to both machines and both bind 47801
while both send to 47802 — nobody receives, and no counter records it.

Use the **symmetric** form (`47801` / `47801` on both) so the failure cannot happen.

### B4 — `HostileOnly=1` on a predicate never observed

```
deployed ini:  HostileOnly = 1        (code default 0)
```

`HostilityToPlayer` returns `HOST_UNKNOWN` when either faction fails to resolve, and the gate is
`hostile != HOST_YES → skip`. The predicate has **never been observed on a real body**; `R2-NIT-2` proved the
`0x17114C0` fast path is sound, but `HO-4` — what it actually returns per body — is still open. Enabling it
on the first run risks silently emptying the world, which would be indistinguishable from a broken link.

Also on, and debug-class: `ShipTest=1`, `ShipDump=1`, `ShipDumpFloats=1` (the last is ~12.5 MiB/s of
`memcmp` when on).

## 3. The exact ini to deploy — machine A

Copy `ops/release.ini`, then set these **seven** values. Everything else stays as the template has it.

```ini
[Net]
Enabled=1
PeerIP=<machine B's LAN IP>      ; NOT 127.0.0.1
LocalPort=47801
PeerPort=47801                   ; same number as LocalPort
SnapshotHz=20
Interpolation=1

[Coop]
EntityHost=1                     ; HOST
NetStrictPeer=1                  ; correct now that PeerIP is the real peer
ShipGhost=1                      ; 0 means no ghost appears at all
ShipSync=1
ShipHPSync=1                      ; ON: the ghost hull write is now clamped fail-closed (PX-m2), so a
                                 ; bad peer value can no longer be written into GcLShip+0xD0
HostileOnly=0                    ; measure hostile=/unknown= first
GhostProxy=0                     ; needs the two-machine check before it is worth enabling
GhostMarkerSuppress=1            ; code default; it is a fix, not a probe
DamageRelay=0
ShipTest=0
ShipDump=0
ShipDumpFloats=0
Probe=0
Diag=0
```

**Machine B** is identical except:

```ini
PeerIP=<machine A's LAN IP>
EntityHost=0                     ; GUEST
```

That is the whole per-machine delta: **`PeerIP` and `EntityHost`**. Ports stay `47801/47801` on both.

## 4. Checks to make at the console before launching

1. **Same ASI on both machines** — hash both copies and compare to `BF64A5CD…C5A64C`. A run on different
   binaries is not a run.
2. **`ping` the peer's LAN IP from each side** — proves the address before the mod has to.
3. **Firewall**: both must accept UDP 47801 inbound. A blocked port looks exactly like B2.
4. **Startup stamp** — each log's first lines must show `[AC4Coop] build commit=297c862 tree=clean`. If it shows
   another commit, the old ASI is still loaded (B1).
5. **No stray ASIs.** Both installs must contain exactly one `.asi` — ours, at the current pin. On 2026-11-10 an
   Oct-17 build (`plugins\AC.BlackFlag.PatchFix.asi`, 1.68 MB) was found **loaded alongside** ours in the same
   process; every live measurement up to that point was taken with two hook sets applied. Check with:
   `Get-ChildItem "<game>" -Recurse -Include *.asi | Select-Object FullName, Length, LastWriteTime`
   See `ops/evidence/two-asis-loaded.md`.
6. **Save safety** — back up `%LOCALAPPDATA%\Ubisoft Game Launcher\savegames\<guid>\437\` first. Sinking a
   quest ship is not reversible.

## 5. What the run must show, in order

| # | must appear | if absent |
|---|---|---|
| 1 | `[AC4Coop] build commit=249133b` on both | wrong binary installed (B1) |
| 2 | `[Net] rx rejects=… protoMismatch=0 sizeMismatch=0 stale=…` with `rx` climbing on **both** | B2 or the firewall — check for the one `dropped packet … unexpected source` line first |
| 3 | `[Health]` line with `net=1 peerMs<2000 proto=11` | the link never came up |
| 4 | `[Sync] bind sent=N bound=N unmatched=0` with `rx>0` | first real bind evidence — every prior "proof" had `rx=0` |
| 5 | `[Sync] scope … hostile=N unknown=M` | the run cannot answer `HO-4` |
| 6 | `[GhostProxy] pick … camSrc=ship` (only with `GhostProxy=1`, second run) | proxy path untested |
| 7 | `[Cap] corpse budget bound=age\|count` on a corpse-heavy scene | `C2-m3` unobserved |

**A mismatch is now loud, not silent.** If the two machines disagree on build, the player lane prints
`[Net] player packet SIZE MISMATCH n=… expected=576` and the entity lane prints
`[Net] entity packet REJECTED protoVer=… expected=11`. Before `c3ca579` those cases incremented **no counter
at all**, so an old log cannot be used to argue the link was healthy.

## 6. Prototype project — independently checked, clean

| check | result |
|---|---|
| `prototypeenginef.dll` | 20,205,568 B, `D331BE20…` — pin MATCH |
| `prototypef.exe` | 2,462,200 B, `0CD6834F…` — pin MATCH |
| static reports | **20** under `work/static/`, 14 generators |
| `make_S_manifest.py --check` | `CHECK OK sha256=c47d296b… entries=7 tables=1` |
| byte copies in the tree | **none** (`*.rcf`, `*.p3d`, `*.lua` excluded in `.gitignore`) |
| `TASKBOARD.md` | untouched — no status written by static work |
| uncommitted files | 0 |

Two findings stand open there and are recorded, not fixed: five `DONE` rows cite artifacts that were never
committed (`INTEGRITY-2026-11-09.md` §1), and an extracted member byte copy reached git in `592af58`
(§2 — removed from the tree, still in history, purge command documented).

## 7. What is still open on the AC4 board, and why none of it blocks the run

`7` register rows: `P7` and `HO-4` and `R5` need a run (this one); `RES-1`, `SD-m3`, `UNIT-2`, `UNIT-3`
need a decompile of a named function. None is code-fixable without guessing, and none is on the run's
critical path.
