# Two-machine runbook

**Revision: 2026-11-08 (evening), proto 11.** Supersedes the proto-10 revision of this file.

The first gate that needs a second PC. Everything below assumes both machines run the **same game
build**, the **same ASI**, and the **same `NET_PROTO_VER`**. §0–§0.2 exist because "the log looked
healthy" is no longer an acceptable substitute for checking that.

Source of the log literals below: emit sites in `ref/AC4Coop/src` (verified with `Select-String` on
2026-11-08). Where a line is quoted, the quote is the format string, not a captured sample. Whether a
given format actually appeared in a past log is **not** claimed here.

**Read `ops/SCENARIOS.md` first.** This runbook is the two-machine *procedure*; the pass/fail wording
lives in the scenario catalogue and is not duplicated.

---

## 0. What "same" means (check first, not later)

| item | machine A | machine B | how to check |
|---|---|---|---|
| `AC4BFSP.exe` sha256 | `bc11ad79…ab5150` | identical | `Get-FileHash AC4BFSP.exe -Algorithm SHA256` |
| deployed `AC4Coop.asi` sha256 | the staged ORCH build | **identical** | `Get-FileHash AC4Coop.asi -Algorithm SHA256` |
| staged name | `dist/builds/ORCH-<8 hex>.asi` | **the same file, same 8 hex** | see §0.1 |
| `NET_PROTO_VER` stamped in that asi | `11` | `11` | §0.2 |
| `AC4Coop.ini` | differs only in `PeerIP` and `EntityHost` | mirrored | §2 |

If the exe hash differs, stop: every offset in the project is wrong for that copy.

### 0.1 The staged-hash convention

Builds are staged in `dist/builds/` as **`ORCH-<8 hex>.asi`** — 39 such files were present as of
2026-11-08, e.g. `ORCH-BA11812D.asi` (331 776 B, 23:30). `REL-*.asi` are the older release-stage
artifacts and are **not** candidates for this run (they predate proto 11; see S5).

Procedure, on the machine that stages:

```powershell
$f = "dist\builds\ORCH-<8 hex>.asi"
Get-FileHash $f -Algorithm SHA256                                # record this verbatim in SIGNOFF
Copy-Item $f "<game dir>\AC4Coop.asi" -Force
Get-FileHash "<game dir>\AC4Coop.asi" -Algorithm SHA256          # must equal the line above
```

Copy the **same file** to the other machine (USB/network share), then re-hash it there. Do not
rebuild on machine B: two independent builds of the same source are not the same binary and the
whole point of this section is that you can prove the bytes match.

Two traps, both proven failure signatures in `SCENARIOS.md` S2:

* an `AC4Coop.pending-*.asi` left next to the exe is a second ASI that can load instead — check for
  it and delete it (`dist/builds/AC4Coop.pending-20261107-ec64542e.asi` is the known stray);
* `[Build] unavailable` / `[Build] asi=unavailable` / a hash that is not the deployed file's means
  you are not testing the artifact you think you are.

*Unverified:* the exact relationship between the 8 hex in the `ORCH-` filename and the SHA-256 of
the file was not confirmed this session. Treat the **full SHA-256** as the identity of record and the
8 hex as a dispatch label only.

### 0.2 Proto version

`NET_PROTO_VER = 11` — `ref/AC4Coop/src/netstate.h:141`:

```
static const uint32_t NET_PROTO_VER = 11;  // 11: entity chunking + worldId, hullHP removed, shipMaxHP
```

It is a **compile-time constant** stamped into every packet header
(`pkt.protoVer = NET_PROTO_VER` at `net.cpp:309`, `:837`, `phase1.cpp:1246`, `:2813`, `:4583`,
`:6961`). It cannot be changed by an ini key. If the two machines disagree, the only fixes are
"install the same asi" or "rebuild one side", never "edit the ini".

### 0.3 What each side prints at startup, and what to compare

`dllmain.cpp:307` emits the build stamp:

```
[AC4Coop] build commit=%s tree=%s
```

i.e. in a real log: `[AC4Coop] build commit=<BUILD_GIT_COMMIT> tree=<BUILD_GIT_TREE>`. Separately,
the `[Build] asi=<sha256> commit=<short> tree=<clean|dirty>` line documented at `phase1.cpp:30` is
produced from `dllmain.cpp` and is the line `SCENARIOS.md` S2 decides on.

Compare across the two machines, in this order:

| # | field | pass |
|---|---|---|
| 1 | `[AC4Coop] build commit=` | identical `commit` on both |
| 2 | `[AC4Coop] build commit=… tree=` | `clean` on both (a `dirty` tree means the deployed bytes are not the committed bytes) |
| 3 | `[Build] asi=` | equal to each machine's own `Get-FileHash AC4Coop.asi` **and** equal to each other |
| 4 | `NET_PROTO_VER` | 11 on both (implied by 1–3; the `[Health]` line prints `proto=` as a live confirmation) |

If any of 1–3 differ, **stop before launching the second machine**, not after. There is nothing to
learn from a mismatched pair except that it mismatched.

---

## 1. Network

* Prefer a virtual LAN (Radmin VPN / ZeroTier / Hamachi) or the same physical LAN.
* Both machines must be able to ping each other.
* Windows Firewall: allow the game exe's inbound UDP on the chosen port (default `47801`) on **both**
  machines, or the session looks like "nothing happens".
* Record both IPs. A is the one that starts first.

---

## 2. Configuration

Two-machine mode uses **`LocalPort == PeerPort`** (each side binds the same port locally and sends to
the peer's same port). This is different from the same-PC two-instance layout, which needs distinct
ports because the sockets share a host.

> **Do not split the ports between the machines.** The auto port-swap is a **same-PC** mechanism only:
> it fires on `g_secondInstance` (`net.cpp:755`, `:761-762`), which is never true for a process running
> alone on its own machine. On two PCs the plugin binds `LocalPort` and sends to `PeerPort`
> **literally**, so a pair that is not equal on *both* machines sends to a port nobody is bound to. The
> result is a one-way link (`rx>0` on one side, `rx=0` on the other, no `REJECTED`, no rejects counter)
> that reads exactly like a firewall problem. Leave both values at `47801` on both machines.

**Do not hand-edit a lab ini for this run.** Render from `ops/release.ini` and change only the four
host/guest lines named in that file's header:

| key | file | value for this run | why |
|---|---|---|---|
| `[Coop] EntityHost` | `release.ini` | `1` on A, `0` on B | exactly one id minter; both at 1 = two hosts trying to resolve kills |
| `[Net] PeerIP` | `release.ini` | the other machine's IP | leave `127.0.0.1` and both sides talk to themselves |
| `[Net] LocalPort`, `PeerPort` | `release.ini` | `47801` / `47801` on both | two-machine layout (§2 above) |

### 2.1 The keys that matter for this run

Only these keys decide whether a two-machine test is meaningful. Values are `ops/release.ini` as
shipped; "default" is what the code does when the key is absent. Everything else in `release.ini`
(animation, guards, display) is orthogonal to link health — leave it alone.

| key | release.ini | code default | decision for the two-machine run |
|---|---|---|---|
| `[Net] Enabled` | `1` | — | **ON.** 0 disables the whole lane; the run then tests nothing. |
| `[Net] PeerIP` | `127.0.0.1` | — | **must be edited per machine.** The only key that legitimately differs besides `EntityHost`. |
| `[Net] LocalPort` / `PeerPort` | `47801` / `47801` | — | **equal on both machines** for this layout. |
| `[Net] SnapshotHz` | `20` | — | **leave.** Raising it changes packet size distribution mid-test. |
| `[Net] Interpolation` | `1` | on | **leave ON.** The 100 ms ring is the measured path; off invalidates `[Smooth]` numbers. |
| `[Coop] EntitySync` | `1` | — | **ON.** Without it the entity lane never runs: no cross-machine id, no kill relay. |
| `[Coop] EntityHost` | `1` | — | **host=1 / guest=0**, per machine. |
| `[Coop] NetStrictPeer` | `1` | — | **ON.** At 0 the receive-timer arm is inert and a silent peer looks present. |
| `[Coop] ShipSync` | `1` | — | **ON.** The ship lane; without it no `[ShipSync]` lines and no ghost. |
| `[Coop] ShipHPSync` | `0` | `0` | **OFF by default.** Experimental float hull pipe (`GcLShip+0xD0`, max `+0xB4`). Turn on only for a deliberate hull-HP desync test, and say so in SIGNOFF — a run with it at 1 is not comparable to a run with it at 0. |
| `[Coop] ShipGhost` | `0` | — | **OFF by default.** Ghost ship replication is unproven. A ghost-ship test **must** set it 1 deliberately; otherwise `[ShipSync] auto-spawned ghost ship` will never appear and its absence is *not* a defect. |
| `[Coop] DamageRelay` | `0` | `0` | **OFF.** The host's death lane owns the body; relaying damages doubles it. On only for the A/B in `evidence/kill-relay-and-combat.md`. |
| `[Coop] GhostProxy` | `0` | — | **OFF, and needs a two-machine check before it can ever ship.** Duplicates the peer's ship locally; the source cannot be hidden (no supported hide seam). On only for the M12 probe in `evidence/ghost-vanish-diagnosis.md`. |
| `[Coop] GhostMarkerSuppress` | `1` | `1` | **ON.** Not a probe — it removes the duplicate player marker the ghost ship spawns, hooks the marker add/deactivate pair, and never frees a possibly shared sub-object (`+0x3C` check). If a marker regression appears, this is the switch to A/B, not to leave at 0. |
| `[Coop] SyncEnemiesOnly` | `1` | — | **leave ON.** Civilians are untested and double the packet. |

Deliberately **off** for this run and why it matters that they stay off: `ShipTest` (damages and can
**sink quest ships**), `IdentityBand=1` (470 MB in three minutes, froze the game),
`EntitySelfTest=1` (returns before the incoming-packet poll — presence works, entity/kill lanes are
dead), `ActionDeathLog` (clip capture, single-machine only), `BindDiag` (diagnostics only; S6 needs it,
so set it only for S6 and note it).

### 2.2 The two-machine ini skeleton

A (host):

```ini
[Net]
Enabled=1
PeerIP=<B's IP>
LocalPort=47801
PeerPort=47801
[Coop]
EntitySync=1
EntityHost=1
```

B (guest): identical except `PeerIP=<A's IP>` and `EntityHost=0`.

> **§2.2 is a diff, not a file.** The blocks above show only the lines that *differ* between the two
> machines. Do not save them as `AC4Coop.ini` and do not hand-type a minimal ini from them. Copy the
> whole `ops/release.ini` next to `AC4BFSP.exe` on each machine, then change exactly two values in that
> copy: `[Net] PeerIP` (the other machine's IP) and `[Coop] EntityHost` (`1` on A, `0` on B). Every key
> omitted from the fragment falls back to a code default that is *not* what `release.ini` ships:
> `[Net] Enabled` defaults to **0** (`net.cpp:734`), so the lane never opens, and the `[Coop]` hook
> master switches (`InstallHooks`, `HookFrame`, `HookPad`, `HookWindowed`, `HookMultiInstance`) are not
> implied by anything in the fragment. A minimal ini therefore fails as "the plugin does nothing",
> which is not a link fault and must not be scored as one.

---

## 3. Saves (do this before launching, both machines)

The plugin never touches saves, but two machines with the same profile can still overwrite each other
through the game. Back up the slot on each machine:

```powershell
$save = "$env:LOCALAPPDATA\Ubisoft Game Launcher\savegames"
Copy-Item $save "$save.backup-$(Get-Date -f yyyyMMdd-HHmm)" -Recurse
```

Both players should load **the same mission/checkpoint**, in the same district. `ops/RELEASE-PROFILE.md`
carries the rollback procedure; do not run any scenario that can sink a ship (`ShipTest=1`) without it.

---

## 4. Launch and verify (before any scene)

1. Start A, load the save, get in-world. Start B, same.
2. On each machine, `phase1_log_<pid>.txt` must contain, in this order:

```
[Build] asi=<64 hex> commit=<short hex> tree=<clean|dirty>
[AC4Coop] build commit=<short hex> tree=<clean|dirty>
[Net] init=1  (bound/peer line goes to OutputDebugString)
[Net] cfg enabled=1 peer=<peer IP> local=47801 peerPort=47801 strictPeer=1
[Net] stats tx=N pkt, … B, … recs  rx=N pkt, … B  |  …  |  mirror ok=… nobod=… steal=… rejects=… protoMismatch=…
[Net] apply seq=… pos=(…) spd=… dst=… ctx=… bundle=…
```

(`[Net] init=%d  (bound/peer line goes to OutputDebugString)` — `phase1.cpp:8914`;
`[Net] cfg enabled=%d peer=%s local=%d peerPort=%d strictPeer=%d` — `:8921`;
`[Net] stats tx=%u pkt, %u B, %u recs  rx=%u pkt, %u B  |  %.1f kB/s up, %.1f kB/s down  |  mirror ok=%u nobod=%u steal=%u rejects=%u protoMismatch=%u` — `:8972`;
`[Net] apply seq=%u pos=(%.1f,%.1f,%.1f) spd=%.2f dst=%.2f ctx=%d bundle=%d` — `:1858`.)

3. Both logs must show `peer=<the other machine>`, **not** `127.0.0.1`.
4. If either shows `rx=0`, the cause is one of: firewall, wrong `PeerIP`, or `NetStrictPeer=1`
   rejecting a different source address.

   > **The one combination that looks healthy and is not.** If `PeerIP` is still `127.0.0.1` while
   > `NetStrictPeer=1` (the shipped pair), the process sends to itself and accepts its own datagrams:
   > `rx` climbs, `tx` climbs, `proto=11` matches and **no `REJECTED` line appears**. The real peer's
   > datagrams are dropped by the strict-source filter (`net.cpp:613`) *before* `rxPackets` is
   > incremented (`net.cpp:706`), and the whole counter block sits in the `else` at `:624`, so they
   > contribute nothing to `rx` and nothing to `rejects`. The only traces are (a) `peer=127.0.0.1` in
   > the `[Net] cfg` line and (b) at most one
   > `[Net] dropped packet from unexpected source <B's IP> (expected 127.0.0.1)` line per process in
   > `net_log.txt` (`net.cpp:621`, `static bool warned` — it never repeats). Treat that line as proof
   > the two machines are configured to talk to themselves; do not spend the session on the firewall.
5. The `[Net] up: bound:…` line is **not in the file** — it goes to `OutputDebugStringA`. Do not read
   its absence as a link failure; read `[Net] init` + `rx>0` instead.

### 4.1 What a mismatch now looks like

Before this session a version-skewed peer was **dropped with no trace at all**: `rx` climbed, the
datagrams were discarded, and `net_log.txt` said nothing. Three consequences you must not forget:

* **An old log cannot be used to argue that a link was healthy.** "No errors in net_log.txt" from a
  pre-X4/X18 build is silence, not health. Only logs that predate this change are affected, but you
  cannot tell the two apart by eye — so use a current build.
* **Absence of these lines is now evidence.** On this build, a mismatched peer produces a line. If
  there is no line and `rx=0`, that is a *transport* fault (firewall, wrong `PeerIP`, duplicate slot),
  not a version fault.
* The named lines are **one line per process per lane** (static latch), plus counters. A flood of them
  is a bug; exactly one is expected.

| signature (exact format string) | emit site | meaning |
|---|---|---|
| `[Net] entity packet REJECTED protoVer=%u expected=%u (both peers must run the same build)` | `net.cpp:491` (`LogProtoMismatch`, lane `entity`) | entity/join datagram arrived, header version ≠ 11 |
| `[Net] player packet REJECTED protoVer=%u expected=%u (both peers must run the same build)` | same function, lane `player` | player snapshot arrived, header version ≠ 11 |
| `[Net] player packet SIZE MISMATCH n=%d expected=%d (peer build differs; protoVer=%u)` | `net.cpp:506` (variant `protoVer=?` at `:509` when the datagram is too short) | the datagram carries our magic but not `sizeof(PlayerState)` — a different `PlayerState` layout. **This is the case that used to vanish before the version branch could even run.** |
| `[Net] rx rejects=%ld protoMismatch=%ld sizeMismatch=%ld (datagrams dropped without applying state)` | `net.cpp:527` (`LogRejectSummary`) | roll-up of the three counters; `protoMismatch` is a subset of `rejects`, `sizeMismatch` is the player lane's |
| `[Net] PEER PROTO MISMATCH (peer=%u local=%u) — refusing to spawn/drive. Update BOTH machines to the same build.` | `phase1.cpp:9194` (once per process) | the puppet gate refused the peer outright |

Two more `REJECTED` forms exist and are **not** version mismatches — do not score them as S5:

* `[Net] entity packet REJECTED: kind outside {1 ship, 2 guard, 3 kill} (netstate.h EntityKind)`
  (`net.cpp:517`) — malformed/foreign packet.
* `[Net] entity packet REJECTED: header worldId != local world (world change in progress?)`
  (`net.cpp:523`) — one side is mid-transition; retry after the world settles.

**Expected reading of a healthy pair:** no `REJECTED` line on either side, `protoMismatch=0` and
`sizeMismatch=0` in every `[Net] stats` block, and `proto=11` in every `[Health]` line.

`[Net] stats` prints `rejects=`/`protoMismatch=` from the **5 s window**; `[Net] rx rejects=…` closes a
window when it is non-zero. Do not sum the two.

---

## 5. Scenario mapping

Numbered entries are in `ops/SCENARIOS.md`; that file is the authority on pass/fail text. This table
only says which ones this run executes and which need two machines.

| scenario | runs here? | two machines required? |
|---|---|---|
| **S1** Release-ini lint (offline) | **yes — must pass before anything else** | no |
| **S2** Boot and build stamp | **yes**, on both machines, and the two logs are compared (§0.3) | no, but the run needs it on both |
| **S3** Patch census (guards install) | **yes**, both machines | no — but both must pass or the run is invalid |
| **S4** Net bring-up | **as a reference only** — it is defined for same-PC two instances; on two machines read it with `LocalPort==PeerPort` and expect `[Net] cfg … peer=<other machine>` | **no** (single-PC form is the recorded one) |
| **S5** Proto mismatch | **only if you deliberately stage two different ASIs** — do not run it on the pair you use for the real scenes | **yes** — two *different* ASI files must be live at once |
| **S6** Bind parity | **yes**, guest side, with `BindDiag=1` for this scenario only | **stronger with two machines**, but the line is producible on one PC |

**Only S5 is impossible without a second machine** in the set above; S6's two-machine form is the
recorded gate but is not the only way to produce the line. Note this is a floor, not a ceiling: the
catalogue continues past S6 and those later entries were not part of this revision — if one of them is
listed as two-machine-only there, it inherits this run's requirements.

Two-machine-only by construction, whatever their number, are any scenario that needs **two different
ASIs live simultaneously** (S5 is the known instance): one install cannot load two.

---

## 6. The scenes

Keep the M1 script so runs stay comparable (`ops/SCENARIOS.md` is authoritative where they overlap):

| t | action | both players |
|---|---|---|
| 0–60 s | walk in a straight line | same direction, 20 m apart |
| 60–90 s | sprint | |
| 90–120 s | climb one wall | |
| 120–150 s | jump from a roof | |
| 150–180 s | enter and exit water (swim 20 s) | |
| 180–300 s | free roam, cross one district boundary | |
| 300–600 s | stand still, then walk away 100 m and back | streaming |

Stop, quit normally on both.

---

## 7. What to capture, and how to score

### 7.1 Files, from **both** machines

| file | why |
|---|---|
| `phase1_log_<pid>.txt` | `[Build]`, `[AC4Coop] build`, `[Net] init/cfg/stats/apply`, `[Smooth]`, `[Sync]`, `[Ship*]`, `[Join]`, `[Health]` |
| `net_log.txt` | `[Net] up`, `[Net] bind(…)`, `instance slot`, every `REJECTED`, `rx rejects=…`, `ENTWIRE` |
| `AC4Coop_build_<pid>.log` | `[BG]` provenance for the build gate |
| the two `AC4Coop.ini` files, IPs redacted | proves what was actually tested |
| `Get-FileHash AC4Coop.asi -Algorithm SHA256` output, both machines | §0.1 |

Store under `ops/evidence/M1-<date>/machineA/` and `…/machineB/`. Do not merge the two logs into one
file — the `[Health]` and `[Net] stats` lines are per-process counters and merging destroys the
comparison.

`OutputDebugString` guard lines (`[AG]`, `[DG]`, `[CO]`) are **not** in any file the plugin writes;
capture them with a debug viewer or record them as unavailable. *Unverified* whether a capture file
exists for them.

### 7.2 The `[Health]` line

One line every ~10 s (`phase1.cpp:9238`, `_snprintf_s`, fixed 288 B buffer):

```
[Health] net=%d peerMs=%u proto=%u bind(sent=%u bound=%u unmatched=%u err=%.2f) recs(sent=%u recv=?) ships(ghost=%d hpWant=%.1f hpApplied=%.1f) …
```

Read it as:

| field | healthy | unhealthy |
|---|---|---|
| `net=` | `1` | `0` — link disabled, go back to §4 step 4 |
| `peerMs=` | small and rising/falling, never ≥ 2000 | ≥ 2000 means `peerPresent` is false: the peer is not fresh, not same-world, or `NetStrictPeer` timer expired |
| `proto=` | `11` on both | anything else — the peers are not the same build |
| `bind(… unmatched=0)` | `unmatched=0` and `sent == bound` | `unmatched>0` — identity resolution failed; see S6 |
| `ships(ghost=…)` | `0` unless `ShipGhost=1` | `ghost!=0` with `ShipGhost=0` is a bug, not a feature |
| `hpWant` / `hpApplied` | equal when `ShipHPSync=1` | differing values mean the hull pipe accepted and did not apply |

Absence of any `[Health]` line after 20 s in-world is a **FAIL**, not "maybe": the format is
unconditional once the tick runs.

### 7.3 Failure fingerprints

Use the ones already written down; do not invent new ones:

* **`ops/SCENARIOS.md`** — per-scenario FAIL lines (S1–S6 read; the file continues beyond).
* **`ops/evidence/ghost-vanish-diagnosis.md` §3 "Log signatures"** and **§4 decision tree** — for any
  "the ghost ship spawned and then disappeared" report. The two you will need most:
  * `[GhostProxy] pick src=…` then `[GhostProxy] fallback reason=hull-write-failed|dup-failed|no-candidate|no-peer-max`
    (≈1/s) — M12, proxy hull identity failed;
  * **no line at all** on the auto-spawn path when `GhostTrack(SpawnGhostShip())` returns null — M7.
    That silence is the documented defect: only the *manual* path logs
    `[ShipDup] spawn failed (not aboard?)`. The proposed one-liner
    `[ShipSync] auto-spawn failed hasSync=%d proxy=%d peerMax=%.0f` is **spec, not code** unless you
    verify it in `phase1.cpp` on the build you are running.
  * Positive control: `[ShipSync] auto-spawned ghost ship %p` (`phase1.cpp:9469`).
* Ghost-vanish §6 states plainly that **no mod log was reviewed** in any evidence pass and that which
  mechanism fired is UNPROVEN. Treat this run as the first measuring pass, not as a confirmation.

### 7.4 Scoring

Then:

```powershell
py ops\tools\gate.py check M1 --evidence ops\evidence\M1-<date>
```

| # | check | pass |
|---|---|---|
| 1 | both `peer=` non-loopback | both |
| 2 | `rx > 0` and `tx > 0` on both | both |
| 3 | `[Net] apply` ≈ `rx` | ≥ 90 % |
| 4 | `[Smooth] frames=… hold=… ext=… clamp=… eqT=… drop=0 wipe=0 extra=…` | `drop=0 wipe=0` on both |
| 5 | `maxD` (from `[Smooth] avgD=%.4f maxD=%.4f`) | p99 ≤ 1.0 m, max ≤ 2.0 m |
| 6 | `[Net] stats … protoMismatch=0` and no `REJECTED` line | both |
| 7 | crash | 0 in 10 min |
| 8 | human sign-off, with the `asi=` hash and `tree=` recorded | both |

Anything not backed by a log line is **not** a pass. A screenshot is not a pass.

---

## 8. Honest preconditions

1. **D-01 is the only remaining gate.** `ops/COOP-MAP.md` records that a second machine is "the only
   way to close D-01/G3"; everything else in the project is code-closed or has a single-PC
   measurement. This run exists to close D-01, so it must be scored as one — one 10-minute session
   with all eight checks, not a set of impressions.
2. **The features this run is about are off by default.** `ShipGhost=0`, `ShipHPSync=0`,
   `GhostProxy=0`, `DamageRelay=0` in `ops/release.ini`, and `[Net] Enabled=1` only binds if the ini
   reaches the game directory. A run against the shipped ini tests the puppet lane and nothing else.
   **Produce a deliberate ini** (§2.2), state in SIGNOFF which of those four you turned on, and do not
   compare results across differing sets.
3. **Save safety is a precondition, not a footnote.** §3 first, on both machines. Do not set
   `ShipTest=1` at all for this run; it damages and can sink quest ships.
4. **A run on different binaries is not a run.** §0 before anything else. This is the one failure mode
   that produces a plausible-looking log with no usable information.
5. **Old logs prove nothing about the link.** Before this session, a version or size mismatch was
   dropped silently (§4.1). Do not cite a pre-existing `net_log.txt` as evidence that a link was
   healthy.

---

## 9. Known failure modes, ranked

1. **Firewall** — the most common. Symptom: `rx=0` on both, `tx>0`, and **no** `REJECTED` line.
2. **`PeerIP` left at `127.0.0.1`** — symptom: `rx>0` but from yourself; `peer=` in the log is still
   loopback.
3. **Different ASI / different proto** — now *loud*: `[Net] entity packet REJECTED protoVer=… expected=…`,
   `[Net] player packet SIZE MISMATCH n=… expected=…`, or `[Net] PEER PROTO MISMATCH (peer=… local=…)`,
   with `protoMismatch>0` in `[Net] rx rejects=…`. Before this session the same fault was silent, so a
   log without these lines is not evidence of a healthy link.
4. **`EntitySelfTest=1`** — presence works, entity/kill lanes are dead.
5. **Both sides `EntityHost=1`** — duplicate id minting; two hosts resolving the same kills.
6. **Save/profile collision** — the game may refuse to load or overwrite progress; that is why §3
   exists.
