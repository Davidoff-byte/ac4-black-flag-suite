# Scenario catalogue (plan item X23)

Date: 2026-11-08. Repo: `bf-coop`. Scope: the numbered checks a tester runs against **one build**, in
order, with an observable decision for each.

> **Re-validated 2026-11-08 against proto 11.** The proto/size/log-literal lines below were corrected
> against `netstate.h:141` (`NET_PROTO_VER = 11`) and the two oracles; every older value that is quoted
> as a record is marked as history rather than deleted. See `ops/evidence/consistency-audit.md`.

## The rule

**A scenario passes only on its log line. Never on "it looked right".** A screenshot, a memory, a
"seemed fine" is not a pass and does not go in `SIGNOFF.md` without the line that decided it. Each
scenario below names the exact line(s) that decide PASS and what a FAIL looks like instead.

Two consequences, stated up front because they are the most common way a test run lies:

1. **A line that does not appear is a FAIL, not "maybe".** Several of these checks are "this line
   appears once and then stops" or "this line never appears". Absence is evidence.
2. **Not every scenario can run on one PC**, and the catalogue says so per scenario. A two-machine
   scenario attempted with a synthetic peer (or two instances on one PC) proves the *wire*, not the
   *result* — `ops/evidence/ship-ghost-hp.md` is the recorded example: the ghost object got the peer's
   hull value while what a player would see was never validated.

### Log files this catalogue reads

| file | written by | holds |
|---|---|---|
| `phase1_log_<pid>.txt` | `Log()` (`phase1.cpp:181`), `logline()` (`dllmain.cpp`) | `[Build]`, `[Paths]`, `[Ship*]`, `[Sync]`, `[Smooth]`, `[KT]`, `[Mirror]`, `[Kill]` |
| `net_log.txt` | `dbg()` in `net.cpp` | `[Net] up`, `[Net] bind(...)`, `[Net] instance slot`, `[Net] ... REJECTED`, `[Net] entwire` |
| `AC4Coop_build_<pid>.log` | build gate (`build_gate.cpp`) | `[BG]` lines, provenance |
| debug viewer (`OutputDebugStringA`) | guard install paths | `[AG] skipped`, `[DG] disabled`, `[CO] disabled` — **not** in any file the plugin writes; capture it with a debug viewer or treat as unavailable. *Unverified* whether any capture file exists. |

Tag spelling below is copied from the emit sites, not from memory.

---

## S1 — Release-ini lint (offline)

**Where:** single PC, no game running. **Why:** it is a file check; if it fails, every later scenario is
testing a build nobody intended to ship.

**Preconditions:** the release zip contents: `AC4Coop.asi`, `AC4Coop.ini` rendered from `ops/release.ini`.

**Action:**

```powershell
Select-String -Path AC4Coop.ini -Pattern 'ShipTest=1|ShipDump=1|ShipDumpFloats=1|BindDiag=1|VPadEnable=1|CombatObserve=1'
```

**PASS:** the command prints **nothing**, and every non-zero key in `ops/release.ini` is present in
`AC4Coop.ini` at the same value. Record the asi's SHA-256 and `NET_PROTO_VER` (currently **11** —
`netstate.h:141`), and the same on both machines, in the run notes.

**FAIL:** any line printed — the lab ini went in the zip. Also FAIL: `ForceUnknownBuild=1` anywhere in a
shipped ini (defeats the byte-checks before patching), a key present in `release.ini` but missing from
the shipped file (absence means *code default*, and several code defaults are not the tested values:
`SceneAware`, `NetStrictPeer`, `IdResolver`, `GuestKillMirror`, `SyncRadiusM`, `SyncMaxEntities`).

**Evidence:** `ops/RELEASE-PROFILE.md` §B.2.

---

## S2 — Boot and build stamp

**Where:** single PC. **Why:** nothing needs a peer.

**Preconditions:** asi + ini deployed next to `AC4BFSP.exe`; `known_builds.txt` beside the asi.

**Action:** launch, reach the main menu, sit 10 s, quit.

**PASS — all three, in this order in `phase1_log_<pid>.txt`:**

```
[Build] asi=<64 hex> commit=<short hex> tree=<clean|dirty>
[Paths] module=<path> ini=<path> inifrom=<...> logdir=<path> logfrom=<...> writable=1 err=0
[BG] build trusted: <label>
```

and `[Build] asi=` must equal the SHA-256 of the `.asi` that was actually copied in.

**FAIL:** `[Build] unavailable`; `[Build] asi=unavailable`; a hash that is not the deployed file's
(something else is loading an ASI — check for `AC4Coop.pending-*.asi`); `[BG] build NOT trusted -- module
stays resident, no patches installed`; `[BG] known_builds.txt MISSING in <dir>`; `[BG] <file> is empty --
refusing to treat 0 bytes as a build`; `writable=0` in the `[Paths]` line.

**Note:** `[Build]` must be the **first** line of the file (`dllmain.cpp:264`, `phase1.cpp:181`). If
anything precedes it, the log is from a different code path than the one being tested.

---

## S3 — Patch census (guards install)

**Where:** single PC. **Why:** install-time only.

**Preconditions:** `GuardNullTarget=1`, `GuardStaleTarget=1`, `FixNullReturn=1` (release values);
`NullReturnObserver=0`, `CombatObserve=0`; `GuardNullActionTarget=0` (ships at 0 by policy).

**Action:** boot to main menu, then quit.

**PASS — in `phase1_log_<pid>.txt`:**

```
[DG] vtable range 0x<lo>..0x<hi> (module image)
[DG] <n> null-deref sites guarded, cave=<ptr>
[DG] stale-target guard @ 0x<site> (vtable range)
[NR] site 0x<site> call -> 0x<callee> verified
[NR] trampoline 0x<cave> (cave) installed; NULL now returns via 0x<cave>
```

`n` must be the site count that build claims (record it; a drop means a pattern stopped matching).
`[AG] disabled by GuardNullActionTarget=0 (resolved, not installed)` is the **expected** line for the
action guard at release settings.

**FAIL:** `[DG] install FAILED: no site matched the expected layout`; `[DG] install FAILED: no cave within
rel32 range`; `[NR] site bytes mismatch/unknown build — not patched`; `[AG] install FAILED @ ...: prologue
mismatch`; `[SIG] <name> pattern=0, build unknown -> hook aborted`; `[SIG] sub_679220 pattern=<n> matches
-> hook aborted`. Any of these means the build does not match the binary and **every later scenario is
invalid** — stop the run.

---

## S4 — Net bring-up

**Where:** single PC, **two instances** (documented same-PC 2-instance mode). **Why:** the link is
loopback; nothing about it needs a second machine.

**Preconditions:** instance 1 `[Net] LocalPort=27015 PeerPort=27016`, instance 2 the reverse,
`PeerIP=127.0.0.1`, `[Net] Enabled=1`. Both inis otherwise identical.

**Action:** start both, wait 10 s.

**PASS — `net_log.txt`, both instances:**

```
[Net] instance slot=1 bind=27015 peer=27016
[Net] up: bound:27015 -> 127.0.0.1:27016
```

and instance 2 the mirrored pair (`slot=2`). In `phase1_log_<pid>.txt`, both:

```
[Net] init=1  (bound/peer line goes to OutputDebugString)
```

**FAIL:** `[Net] bind(27015/27016) failed err=<n>` (port held, usually the other instance already bound
it — the two instances must not share a port); `[Net] init=FALSE -> link disabled ([Net] Enabled=0, or
bind/socket failure; details in net_log.txt)`; `[Net] instance marker failed err=<n> (assuming slot 1)` —
both instances then think they are slot 1 and bind the same port.

---

## S5 — Proto mismatch

**Where:** **two machines** (or two separate game installs on one PC). **Why:** you need two *different*
`AC4Coop.asi` files running at once; a single install cannot load two.

> **Banner (2026-11-08 sweep):** the proto-10 record below is kept as history -- the current header is
> **11** (`netstate.h:141`), so the same scenario runs as 11 vs 10 and `expected=11` is what the newer
> build logs. Literal format strings: `[Net] player packet REJECTED protoVer=%u expected=%u` and
> `[Net] entity packet REJECTED protoVer=%u expected=%u`; proto 11 adds
> `[Net] player packet SIZE MISMATCH n=%d expected=%d`.

**Preconditions:** build under test (proto **11**, `ops/RELEASE-PROFILE.md:35`) on one side; on the other,
either an older `REL-*.asi` or a rebuild with `NET_PROTO_VER` in `netstate.h:141` bumped by one.

**Note on the dispatch's suggested shortcut:** **the ini cannot do this.** `protoVer` is
`NET_PROTO_VER`, a compile-time constant in `netstate.h:141`, stamped into every packet
(`pkt.protoVer = NET_PROTO_VER`). Flipping an ini key is not possible; a mismatched **build** is required.

**Action:** both instances on the same map, peer as host, 30 s.

**PASS — on the side that logs the reject, in `net_log.txt`.** The emit sites are format strings, so a
`Select-String`/ripgrep for the literal prefix matches any pair of versions:

```
[Net] player packet REJECTED protoVer=<recv> expected=<local> (both peers must run the same build)
[Net] entity packet REJECTED protoVer=<recv> expected=<local> (both peers must run the same build)
[Net] player packet SIZE MISMATCH n=<got> expected=<local>
```

Concretely, a proto-10 peer sending to a proto-11 build logs `protoVer=10 expected=11` on both REJECTED
lines. The `SIZE MISMATCH` line is the proto-11 second gate: it fires when `protoVer` matches but the
player record is not `sizeof(PlayerState)` = **576** — i.e. two builds sharing a version number.

```
[Net] rx rejects=<n> protoMismatch=<n> (datagrams dropped without applying state)
```

and in `phase1_log_<pid>.txt`:

```
[Join] first entity packet: protoVer=10 expected=11 accepted=0 count=<n>
```

**FAIL signature that is *not* a pass:** a silent dead link with no `REJECTED` line at all. That means
the datagram never arrived (firewall, wrong `PeerIP`, both on slot 1) — a transport fault, not a version
mismatch. Confirm with `[Net] up:` present and `protoMismatch=0`.

**Also FAIL:** `protoMismatch=0` while `[Join] ... accepted=0` — the join gate refused for some other
reason.

---

## S6 — Bind parity

**Where:** single PC, two instances. **Why:** each instance is a separate world with its own characters,
which is exactly what the resolver binds against. A two-machine run is the stronger form (it is the
recorded gate) but the line is producible on one PC.

**Preconditions:** `[Coop] EntitySync=1`, `IdResolver=1`, `BindDiag=1` (diagnostics only);
`[Net] Interpolation=1`. Peer at a known place — the `[Ident]` block is the parked-position oracle.

**Action:** walk the guest 30 s near the host's characters, stop, wait for one 5 s report block.

**PASS — guest `phase1_log_<pid>.txt`:**

```
[Sync] bind sent=<a> bound=<a> unmatched=0 meanErr=<e> maxErr=<e2>
[Slot] bind slot=<i> objId=<id> -> ent=<8 hex> via=<method>
```

`bound == sent`, `unmatched=0`. Reference values from the proven run (build `75c9bc2c`):
`sent=51 bound=51 unmatched=0 meanErr=0.00 maxErr=0.00`, and at a second body
`sent=12 bound=12 meanErr=0.01 maxErr=0.13`.

**FAIL:** `unmatched > 0`; `meanErr` above the 1.5 m bind tolerance (`phase1.cpp:3985`); `sent=0`
(nothing captured — check `[Sync] scope` in S7 and the `m_CharacterList >= 2` requirement,
`phase1.cpp:4443`); `[BindDiag] recs=<n> ... rej(self=<n> comps=<n> ...)` with a rejection counter equal
to `recs` (the filter, not the resolver, ate everything).

---

## S7 — Scope and selection budget

**Where:** single PC. **Why:** captures what the *local* world offers.

**Preconditions:** `SyncEnemiesOnly`, `SyncRadiusM`, `SyncMaxEntities` set to the release values
(capture what they are — the defaults are not the tested values). `BindDiag=0`.

**Action:** stand in a busy area (a fort or a town square), wait for a 5 s report.

**PASS:**

```
[Sync] scope candidates=<c> inRadius=<r> hostile=<h> unknown=<u> sent=<s> captures=<n> sentPerCap=<x> (SyncEnemiesOnly=<0|1>, SyncRadiusM=<m>, SyncMaxEntities=<k>, HostileOnly=<0|1>)
```

with `hostile + unknown <= candidates`, `candidates >= inRadius`, and

> **HO-3 (2026-11-09): the `enemies=<e>` field is gone.** It was never a hostile count - it was
> `weapon || guardIcon`, two component ids the source itself documents as never attached to a live
> body - so a tester reading it as "enemies in scope" was reading a dead discriminator. `hostile=`
> (and `unknown=` for bodies whose faction will not resolve) is the field to check. Captures taken
> before this change still show `enemies=` as history; do not compare them against `hostile=`.

```
[Sync] krreject total=0
```

**FAIL:** `sent > SyncMaxEntities` (the cap did not apply); `krreject total>0` or a `(+overflow)`
suffix (`[Sync] krreject total=<n> (+overflow)`) — records are being dropped before the wire;
`candidates > 0` but `inRadius=0` with bodies visibly in range (the radius gate reads world units that
are not metres — record the number, do not "fix" it in the log).

---

## S8 — Ghost ship spawn

**Where:** single PC, two instances. **Why:** the trigger is "peer sent ship data", which a second
instance provides. `ops/evidence/ship-ghost-hp.md` produced the line with a synthetic peer.

**Preconditions:** `[Coop] ShipSync=1` (code default 1), `ShipGhost=1`; the peer **aboard a ship**
(sailing, not standing on a dock); `[Net]` link up (S4).

**Action:** peer boards and sails; watch the host instance for 10 s.

**PASS:**

```
[ShipSync] ship list count=<n> captured=<c> withObjId=<w>
[ShipSync] auto-spawned ghost ship <ptr>
```

`captured > 0`.

**FAIL:** no `auto-spawned` line and `captured=0` (the peer is not aboard, or its ship has no `objId` and
the 15 m nearest-position fallback did not match); `[ShipDup] ghost already spawned (<ptr>) - press F11 to
remove` (a ghost from a previous session is still resident — F11 and retry); `[ShipSync] ship list
count=0` (naval manager unresolved).

**Known-good reference:** `[ShipSync] auto-spawned ghost ship 336CE370`.

---

## S9 — Ghost hull HP (plumbing only)

**Where:** single PC, two instances. **Why:** the wire → raw write path was proven on one PC.

**Preconditions:** as S8 plus `[Coop] ShipHPSync=1` (default 0).

**Action:** peer takes hull damage (cannon fire), or the peer runs the synthetic sender with
`--ship-hp 7777`; wait.

**PASS:**

```
[ShipHPSync] want=<v> applied=<v> ghost=<ptr> gcL=<ptr>
```

`applied == want`, `gcL != 00000000`, and the line **stops repeating** once the value takes. The proof is
out-of-band: scan the process for `gcL + 0xD0 == want`, which is what confirmed the path
(`MATCH: object 0x4381BDA0 field 0x4381BE70 = 7777.0 (vtable 0x26A34E8)`).

**FAIL:** the line repeats with `applied=-1.0` — `WriteShipHullHP` refused; on a *duplicated* `GcLShip`
the real setter dereferences `this+1092` → `v10+0x58` into sub-objects the duplicate never initialised,
which is why the ghost path uses `WriteShipHullHPRaw`. A regression to the setter shows exactly this.
Also FAIL: `gcL=00000000` (the ghost has no `GcLShip`); `[ShipHP] EXC 0x<code>`.

**Honest status:** **nothing consumes this value.** A ghost ship has no health bar and is render-only, so
this is a data pipe, not a visible feature. It must not be signed off as "peer hull visible".

---

## S10 — Ship-test harness F9 (damage)

**Where:** single PC. **Why:** local cheat; no peer involved.

**Preconditions:** `[Coop] ShipTest=1`, `ShipTestFracPct=45`, `ShipTestRadiusM=250`. **Back up the save
folder first** (`ops/RELEASE-PROFILE.md` §C.3 — this can sink a quest ship and there is no undo).
Player aboard a ship, ≥ 1 other ship within 250 m.

**Action:** press **F9** once.

**PASS — in this order, same frame or the next:**

```
[AC4Coop] F9 -> damage nearby ships          (dllmain.cpp, poll thread)
[ShipTest] mode=1 ship=<i> obj=<8 hex> max=<m> hp=<h> -> <want>
[ShipTest] mode=1 ships_hit=<k> radius=250m frac=45%
```

with `want == h - m * 0.45` (±0.01), and the ship's HUD hull fraction visibly dropping — but the
**decision** is the arithmetic in the line, not the HUD.

**FAIL:** the F9 line appears but no `[ShipTest]` block at all (either `ShipTest=0`, which is silent by
design, or `GetNavalManager()`/`ShipSyncEnabled()` returned early); `ships_hit=0`; `[ShipTest] EXC` in the
same frame; `want` not matching the arithmetic (the fraction key was not read).

**Reference:** `[ShipTest] mode=1 ship=3 obj=3F8BFFF0 max=900.0 hp=900.0 -> 495.0`.

---

## S11 — Ship-test harness: the local ship is excluded

**Where:** single PC. **Why:** it is a local list filter.

**Preconditions:** as S10, plus `[Coop] ShipDump=1` (which prints the `local` flag).

**Action:** note how many ships are in the naval list and within radius, then press F9.

**PASS:**

1. `ships_hit` in `[ShipTest] mode=1 ships_hit=<k> ...` equals *(ships in radius − 1)*, and
2. no `[ShipTest] ... obj=<v>` line carries the `obj` of the entry that `[ShipDump] idx=<i> ent=<e> vt=<v>
   comps=<c> local=1` marks local.

**FAIL:** `ships_hit` includes the local ship; any `[ShipTest]` `obj=` equal to the `local=1` entry; the
player's own hull drops after F9 (the `if (se == localShip) continue;` line was lost). This bug existed
and sank the user once — distance alone cannot exclude it, because the local ship is at distance 0.

**Weakest-oracle note:** the HUD observation is a human check; only the `ships_hit` arithmetic and the
`local=1` comparison are machine-decided. Use those.

---

## S12 — Ship-test harness F10 (sink)

**Where:** single PC. **Why:** local cheat.

**Preconditions:** as S10.

**Action:** press **F10** once on a ship you are willing to lose.

**PASS:**

```
[AC4Coop] F10 -> sink nearby ships
[ShipTest] mode=2 ship=<i> obj=<8 hex> max=<m> hp=<h> -> -1.0
[ShipTest] mode=2 ships_hit=<k> radius=250m frac=45%
```

followed by the engine's own sink (the zero-health event), not an instant deletion.

**FAIL:** `-> -1.0` absent (a `hp < 0` rejection was re-introduced — that regression already happened
once and made mode 2 impossible); the hull vanishes with no sink animation (a raw field poke instead of
the setter); `ships_hit=0`.

---

## S13 — Damage relay: the guard is on by default

**Where:** **two machines**. **Why:** needs a *mirrored* body on the guest and real damage applied to it;
a synthetic peer has no body for the engine to damage.

**Preconditions:** `[Coop] DamageRelay=0` (default, release value), `EntitySync=1`, `IdResolver=1`. Host
and guest standing near the same guard, both able to see it.

**Action:** guest shoots the mirrored guard (not killing it) while the host watches. 10 s.

**PASS — guest `phase1_log_<pid>.txt`:**

```
[Kill] peer damage objId=<id> hp=<n> IGNORED (death-only lane; absolute hp is not applied)
```

No write to the mirrored body's health, and the guard's life on the host does not move because of the
guest's hit. That is the documented default behaviour: the guest lane is death-only.

**FAIL:** any `[Mirror] hp relay objId=... life <a> -> <b>` line with `DamageRelay=0` — the guard leaked.

**Do not**: turn `DamageRelay=1` and call this a pass. `ops/evidence/authority-model.md` §U1 records that
the conflict it protects against (**C1**) was **never observed live**; the relay is "latent by default"
and its behaviour with the key on is **unverified**. A `DamageRelay=1` result is a new investigation, not
a scenario.

---

## S14 — World change and ghost invalidation

**Where:** **two machines** for the invalidation half; the F11 half is single-PC. **Why:** "the peer
changed world" is a second-machine event; the local hide path is local.

**Preconditions:** S8 green (a ghost exists). `[Coop] IdResolver=1`.

**Action A (single-PC):** press **F11**, then fast-travel to another island.
**Action B (two machines):** the peer fast-travels / boards a different ship while the ghost is up.

**PASS:**

```
[AC4Coop] F11 -> remove ghost ship
[ShipSync] ghost ship hidden (<ptr>) [no RemoveEntity]
```

and, when the peer's ship disappears from the list:

```
[ShipSync] ghost entity gone (id=<16 hex>) -> drop ref
```

plus, if a bound id went stale, `[Kill] objId=<id> -> stale ent=<8 hex>, binding dropped`.
No crash within 30 s, and no ghost left standing in the new world.

**FAIL:** `[ShipSync] ghost liveness EXCEPTION code=0x<code>` repeating (the ghost is pointing at freed
memory — the drop-ref path is not running); a ghost still rendered after world travel; a crash on the
despawn path (`phase1.cpp:1676` is one of the top-5 exception sites in the guard policy).

**Known gap, state it plainly — corrected 2026-11-08:** the proto-11 entity lane carries a **world id**.
`EntityWireHeader` is magic/protoVer/seq/epoch/count + **worldId (u64, at +20)** + chunkIndex/chunkTotal,
**32 B total** (`netstate.h`; the pre-11 header was 20 B with no `worldId` and no chunking). A snapshot
from another world is **dropped by `worldId` mismatch** on the receiver, so a host world change does stop
entity snapshots. The earlier text on this page ("there is no `worldId`") was the pre-11 definition and is
wrong for this build. `sceneKey` is still absent (`ops/evidence/world-transitions.md` row 22), and the
liveness/ID checks below remain as the second line of defence for same-world despawns.

---

## S15 — Interpolation (`[Smooth]`)

**Where:** **two machines**. **Why:** the metric is the *distance the puppet moves per frame* under real
network jitter; a loopback peer at zero jitter does not exercise it.

**Preconditions:** `[Net] Interpolation=1`, `InterpDelayMs` and `InterpMaxExtrapMs` at release values,
`SnapshotHz=20`. Peer sailing a steady course at a constant speed, ~60 fps on the observing machine.

**Action:** 60 s of steady peer motion with no teleports, then read the 5 s report block.

**PASS:**

```
[Smooth] frames=<n> hold=0 ext=<n> clamp=0 eqT=<n> drop=0 wipe=0 extra=<n> avgD=<a> maxD=<m>
```

`hold=0 drop=0 wipe=0 clamp=0`, and `maxD` within ~2× the theoretical per-frame step `v/fps` at 60 fps.
Compute the expected step from the peer's actual speed and write it next to the line.

**FAIL:** `hold>0`; `maxD` at a `v/10`-class stair (the 10 Hz capture rate showing through — the sample
is being held, not interpolated); `drop>0` or `wipe>0`; `clamp>0` without a teleport to explain it.

**Note:** the ghost **ship** drive bypasses interpolation entirely and snaps to the peer's matrix every
frame (`phase1.cpp:8862+`), so a ship that looks steppy is expected and is not an S15 failure. Measure the
puppet on foot.

---

## S16 — MTU / IP fragmentation

**Where:** **two machines, and only two machines.** **Why, precisely:** loopback MTU is ~64 KB, so a
same-PC link performs **no fragmentation at all** and can never reproduce this. A one-PC run of this
scenario is not a weak test, it is a **non-test**. Record it as such rather than as a pass.

**Preconditions:** the two machines on a normal Ethernet/Wi-Fi path (MTU 1500, or 1492 for PPPoE); both
running the same build; enough entities in scope that `pkt` reaches its maximum.

**Action:** both players in a dense area, 5 min, with `[Coop] BindDiag=0` (keep the 5 s block clean).

**PASS:**

```
[Net] entwire pkt=<N> B sent=<a>/<b> full=<c>/<d>
```

with `N` reaching the maximum (7184 B for 128 records in the proto-<=10 struct -- 6672 B from proto 11; 7444 B at the true proto-<=10 limit), **and**
`protoMismatch=0`, **and** no snapshot expiry on either side, **and** `[Smooth] drop=0` in the same window.

**FAIL:** `[Net] entity snapshot expired: no update for 3 s, dropping peer snapshot` recurring roughly
every 3 s — with a large `pkt` and `protoMismatch=0`, that is one lost IP fragment killing a whole
snapshot. The packet is sent as a single `sendto` of up to 7444 B (`net.cpp:593`); at MTU 1500 that is
5–6 fragments, and losing any one loses the snapshot.

**Unverified:** whether AC4's UDP path tolerates that loss profile is **not known** — `selection-budget.md`
records this as U5, and there is no `IP_MTU_DISCOVER` or fragmentation guard in the code. This scenario is
the measurement that would settle it; until it is run on two machines, treat MTU as an open risk, not a
green check. The proposed mitigation (a 1400-byte payload chunk) is a design, not shipped.

---

## S17 — Death invariant: no revive

**Where:** **two machines**. **Why:** needs two independent worlds agreeing on one `objId`; this is the
authority question, not a local check.

**Preconditions:** `EntitySync=1`, `IdResolver=1`, `GuestKillMirror=1`. Both players next to the same
guard, both able to see it.

**Action:** the guest kills the guard. Wait 30 s, then hit the corpse's neighbourhood again (the
"already dead remotely" case).

**PASS:**

```
[KT] death push objId=<id> seq=<n>                       (killer side)
[KT] death recv objId=<id> -> ent=<8 hex> ok=1 applied=1  (mirror side)
```

then **nothing further for that `objId`**: exactly one `applied=1` for the whole session. The guest
tombstone (`GktAlreadyPushed`/`GktMarkPushed`) is the authority; the push is advisory.

**FAIL, and each is a distinct bug:**

| signature | meaning |
|---|---|
| a second `[KT] death recv ... applied=1` for the same `objId` | double-apply; a corpse can be created twice |
| `[KT] death recv ... ok=1 applied=0` | resolved the body but refused to kill it — the guard filtered a real death |
| `[KT] death resolve objId=<id> -> ent=00000000 ok=0` followed by nothing | the id never resolved; kills silently do not mirror |
| `[Mirror] ent=<8 hex> host says dead -> visual death locally` **after** the body was already dead | the mirror is re-deriving a terminal fact it already applied |
| any line raising life on a body that has `applied=1` | a revive — the invariant this scenario exists for |

**Note:** `[Kill] peer damage objId=... IGNORED (death-only lane ...)` is **expected** here too; damage
is not applied, only death. Do not count that line as a failure in S17.

---

# Coverage summary

| scenario | single PC | two machines | gate it maps to |
|---|---|---|---|
| S1 release-ini lint | ✅ offline | — | release gate (RELEASE-PROFILE §B.2) |
| S2 boot / build stamp | ✅ | — | M0 |
| S3 patch census | ✅ | — | M0 |
| S4 net bring-up | ✅ (2 instances) | — | M1 entry |
| S5 proto mismatch | ❌ two different asis | ✅ | M1 entry |
| S6 bind parity | ✅ (2 instances) | ✅ stronger | M1 |
| S7 scope / budget | ✅ | — | M1 |
| S8 ghost spawn | ✅ (2 instances) | ✅ stronger | M4 |
| S9 ghost hull HP | ✅ (2 instances) | ✅ stronger | M4 |
| S10 F9 damage | ✅ | — | M4 (harness) |
| S11 local-ship exclusion | ✅ | — | M4 (harness) |
| S12 F10 sink | ✅ | — | M4 (harness) |
| S13 damage relay (guard=0) | ❌ needs a mirrored body | ✅ | M2 |
| S14 world change / ghost invalid | F11 half only | ✅ | M4 |
| S15 interpolation | ❌ loopback has no jitter | ✅ | M1 |
| S16 MTU / fragmentation | ❌ **loopback never fragments** | ✅ only | M4 entry |
| S17 death invariant | ❌ needs two worlds | ✅ | M2 |

**11 single-PC (S1-S4, S6-S12), 5 two-machine only (S5, S13, S15-S17), 1 shared (S14: the F11 half is
single-PC, the invalidation half needs the peer).** The one-PC/testable split is a property of the design,
not of the tester's patience: everything decided by the *wire format* or by *one process's own state* is
single-PC; everything decided by *two worlds agreeing on a fact* needs two machines.

## What this catalogue cannot decide, even when every line is green

- **Whether a co-op player would see it.** Hull-on-ghost is plumbing with no consumer (S9); the ghost
  wears the local Jackdaw's model because it is a duplicate of the local entity, so *ship identity* is
  not covered by any scenario here.
- **Whether the puppet looks human.** Gait and blend sign-off is a human check in `SIGNOFF.md`
  (`GATES.md` M1 check 7), and it is the only human check this catalogue defers to.
- **Whether MTU is safe.** S16 has never been run on two machines (U5). Absent that run, MTU is an open
  risk, not a passing check.
- **Whether `DamageRelay=1` is safe.** C1 has never been observed live (U1). Do not infer it from S13.

## Tags the dispatch assumed but that do **not** exist

Verified by grepping every emit site in `ref/AC4Coop/src/*.cpp`:

- **`[Net] stats`** — no such literal tag. The 5 s block emits `[Net] init=<0|1>` followed by the
  `[Sync] ...` lines (`phase1.cpp:8284-8431`). `[Net] stats` is the *name* of that block in
  `perf-budget.md`, not a string in a log.
- **`[HPDelta]`** — no such tag. The NPC health diff is `[HealthDiff]`; the ship diff is `[ShipHP]`.
- **`[ShipGhost]`** — no such tag. Ghost lines come from `[ShipDup]`, `[ShipSpawn]`, `[ShipSync]`,
  `[ShipHPSync]`.

Tags used above that **were** verified present: `[Build]`, `[Paths]`, `[BG]`, `[AG]`, `[DG]`, `[NR]`,
`[NO]`, `[CO]`, `[SIG]`, `[Net]` (up / bind / instance slot / REJECTED / rx rejects / entwire /
snapshot expired), `[Join]`, `[Sync]` (scope / bind / krreject), `[Slot] bind`, `[BindDiag]`, `[Smooth]`,
`[ShipSync]`, `[ShipTest]`, `[ShipHP]`, `[ShipHPSync]`, `[ShipDump]`, `[ShipDup]`, `[ShipSpawn]`, `[Ship]`,
`[KT]`, `[GKT]`, `[Kill]`, `[Mirror]`, `[Health]`, `[HealthDiff]`, `[Ident]`, `[AC4Coop]` (hotkey lines).
