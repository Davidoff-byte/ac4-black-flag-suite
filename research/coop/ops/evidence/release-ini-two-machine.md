# `ops/release.ini` vs. a two-machine session — coherence audit

**Scope:** read-only audit of `ops/release.ini`, `ops/TWO-MACHINE-RUNBOOK.md` and
`ref/AC4Coop/src/{net.cpp,phase1.cpp}`. `release.ini` was **not** modified.
Every behavioural claim below carries a source line. Anything not backed by a line I read is in
§6 (UNPROVEN) and is not used to reach a conclusion.

**Verdict: `release.ini` as shipped is COHERENT-as-a-template but NOT runnable on two machines
without two per-machine edits.** The port layout it ships (`47801`/`47801`) is already the
two-machine layout; the two lines that must change are `[Net] PeerIP` and `[Coop] EntityHost`.
`PeerIP=127.0.0.1` as shipped is **wrong** for two machines and, with `NetStrictPeer=1`, fails
*silently* in a way that looks like a firewall problem. 4 silent-break risks (§5).

---

## 1. Networking keys as written in `ops/release.ini`

| key | section | value in `release.ini` | line | code default | where the default is set |
|---|---|---|---|---|---|
| `Enabled` | `[Net]` | `1` | 196 | `0` | `net.cpp:734` (`GetPrivateProfileIntA("Net","Enabled",0,…)`) |
| `PeerIP` | `[Net]` | `127.0.0.1` | 198 | `127.0.0.1` | `net.cpp:739` |
| `LocalPort` | `[Net]` | `47801` | 201 | `47801` | `net.cpp:736` |
| `PeerPort` | `[Net]` | `47801` | 202 | `47801` | `net.cpp:737` |
| `SnapshotHz` | `[Net]` | `20` | 203 | not read in `net.cpp` | — (see §6) |
| `Interpolation` | `[Net]` | `1` | 204 | not read in `net.cpp` | — (see §6) |
| `InterpDelayMs` | `[Net]` | `100` | 205 | not read in `net.cpp` | — (see §6) |
| `InterpMaxExtrapMs` | `[Net]` | `100` | 206 | not read in `net.cpp` | — (see §6) |
| `NetStrictPeer` | **`[Coop]`** (not `[Net]`) | `1` | 78 | `1` | `phase1.cpp:9051` (`GetPrivateProfileIntA("Coop","NetStrictPeer",1,…)`) |
| `EntityHost` | `[Coop]` | `1` | 63 | **`0`** | `phase1.cpp:5609` (`GetPrivateProfileIntA("Coop","EntityHost",0,…)`) |
| `ShipSync` | `[Coop]` | `1` | 112 | not read in the lines I opened | — |
| `ShipGhost` | `[Coop]` | `0` | 117 | not read in the lines I opened | — |
| `ShipHPSync` | `[Coop]` | `0` | 115 | not read in the lines I opened | — |
| `ShipGhostSelfTest` | `[Coop]` | `0` | 158 | not read in the lines I opened | — |

Two things worth noting about the table itself:

* `NetStrictPeer` is a **`[Coop]`** key. Anyone moving it into `[Net]` "to keep the networking
  keys together" turns strict-peer **off by accident**, because the default read is from `[Coop]`
  and a missing key yields the same `1` only when it is absent *everywhere* — see §5.3.
* `EntityHost`'s code default is **`0`** (`phase1.cpp:5609`), i.e. *guest*. The `1` in
  `release.ini` is a deliberate host-side value, not a default, and there is no way for the code
  to tell "the operator meant guest" from "the operator forgot the key".

---

## 2. Coherence for two machines — the topology the code actually implements

### 2.1 Port layout (verified)

`net.cpp:761-762`:

```cpp
int bindPort = g_secondInstance ? peerPort  : localPort;
int sendPort = g_secondInstance ? localPort : peerPort;
```

`g_secondInstance` comes from an owned mutex marker, not from the network — `net.cpp:753-755`:

```cpp
// Instance slot comes from the owned mutex marker FIRST (D-018). With SO_REUSEADDR below the
// bind can never fail, so a bind failure alone can no longer tell the 2nd instance apart.
g_secondInstance = DetectSecondInstance();
```

and `net.cpp:751` sets `SO_REUSEADDR` to `TRUE`, which is why the bind-failure fallback at
`net.cpp:767-775` is described in the source itself as a **secondary** signal (`:759-760`:
*"a bind failure is kept only as a SECONDARY signal (it can still fire for other reasons)"*).

**Consequence:** on two separate PCs neither process is a "second instance", so on both machines
`bindPort = LocalPort = 47801` and `sendPort = PeerPort = 47801`. The plugin's auto port-swap
**does not engage** between two PCs. It is a same-PC mechanism only.

The bind address is wildcard, not an interface IP — `net.cpp:763-766`:

```cpp
sockaddr_in local{};
local.sin_family = AF_INET;
local.sin_addr.s_addr = INADDR_ANY;
local.sin_port = htons((u_short)bindPort);
```

So neither side needs to know or declare its own IP; there is **no local-IP key**. The peer
address is fully determined by `PeerIP` + `sendPort` — `net.cpp:779-781`:

```cpp
g_peer.sin_family = AF_INET;
g_peer.sin_port = htons((u_short)sendPort);
inet_pton(AF_INET, peerIp, &g_peer.sin_addr);
```

**Verdict: the shipped `LocalPort=47801` / `PeerPort=47801` pair is exactly right for two
machines, on both machines, unchanged.** The configuration is **symmetric** — both sides bind
`0.0.0.0:47801` and send to `peerIP:47801`. No fragment needs a swapped pair. (A *different*
pair such as `47801/47802` would also bind, because the bind is wildcard and on two hosts there
is no conflict — but it would only work if **both** machines used the mirror-image pair, and
nothing in the code enforces that, so it is strictly worse than equal ports.)

### 2.2 Who binds what, who is `EntityHost`

* Both sides bind UDP `47801` on all interfaces (`net.cpp:765`), both send to `47801`
  (`net.cpp:762` when not a second instance).
* Exactly one side must be `EntityHost=1`; `g_entHost` is read **once** at
  `phase1.cpp:5609` (`static int g_entHost = -1;` declared `:2629` — *"1 = authoritative
  sender"*), so it cannot be changed at runtime and a restart is required after editing.
* Nothing in the code stops both sides reading `1`. Two hosts then mint ids independently —
  runbook §9.5 (*"duplicate id minting; two hosts resolving the same kills"*).

### 2.3 `PeerIP=127.0.0.1` on two machines — wrong, and the failure is quiet

Shipping value `release.ini:198` is `127.0.0.1`. On a two-PC pair, `inet_pton` puts loopback
into `g_peer` (`net.cpp:781`), so **every send goes to the sender's own socket**
(`sendto(…, &g_peer, …)`, `net.cpp:799`) and no datagram is ever addressed to the peer's host.

`NetStrictPeer=1` is what turns that from "one-way" into "silently nothing at all". The receive
filter is `net.cpp:609-624`:

```cpp
bool playerPkt = (magic == NET_MAGIC        && n == (int)sizeof(PlayerState));
bool entityPkt = (magic == NET_ENTITY_MAGIC && n >= ENTITY_WIRE_HEADER_SIZE);
if (playerPkt || entityPkt) {
    // Strict peer (Feature #3): accept only datagrams from the configured PeerIP.
    if (g_strictPeer && from.sin_addr.s_addr != g_peer.sin_addr.s_addr) {
        static bool warned = false;
        if (!warned) {
            warned = true;
            …
            wsprintfA(m, "[Net] dropped packet from unexpected source %s (expected %s)\n", got, exp);
            dbg(m);
        }
    } else {
        …   // decode + counters
    }
}
```

Three properties of that `else` matter:

1. `g_peer.sin_addr` is `127.0.0.1`, and the real peer's datagrams carry its LAN/VPN source
   address, so the comparison fails and **every** peer datagram is dropped.
2. The drop is logged **once per process** (`static bool warned`), so it is easy to miss in a log
   that is otherwise producing lines.
3. The whole counter block (`InterlockedIncrement(&g_rxPackets)` at `net.cpp:706`,
   `g_lastRecvMs` at `:705`) sits **inside** the `else`, so a strict-peer drop increments
   **nothing**. `rx=0` results, with no `REJECTED` line, no `protoMismatch`, and no reject
   counter.

Meanwhile the machine keeps receiving **its own** loopback datagrams, whose source *is*
`127.0.0.1`, which therefore **pass** the strict check. So `rx` climbs, `tx` climbs, `proto=11`
matches (same build), `[Net] apply` runs, and the process satisfies itself. The only evidence on
the wire is the `peer=` field of the `[Net] cfg` line (emitted at `phase1.cpp:8921`, documented in
runbook §4 step 3) and the fact that "the peer" is itself.

**Verdict: `PeerIP=127.0.0.1` is incoherent for two machines and must be edited. This is the one
shipping value that is actively wrong, as opposed to merely off-by-choice.**

### 2.4 Do `LocalPort` / `PeerPort` need swapping between machines?

**No.** See §2.1: neither process is a second instance on two PCs, so the swap branch never
executes; both bind `47801` and both send to `47801`. Symmetric. Operators coming from the
same-PC two-instance layout (which *does* need `47801`/`47802`) are the ones at risk of
"helpfully" splitting the ports — which would silently break the link, because an asymmetric
pair sends to a port nobody binds (see §5.4).

---

## 3. Exact per-machine edits

Everything outside these two lines is identical on both machines. Only two keys change.

**Machine A (host)**

```ini
[Net]
PeerIP=<machine B's IP>        ; e.g. 26.x.x.x on Radmin VPN, or 192.168.1.42
LocalPort=47801
PeerPort=47801
Enabled=1
[Coop]
EntityHost=1
```

**Machine B (guest)**

```ini
[Net]
PeerIP=<machine A's IP>
LocalPort=47801
PeerPort=47801
Enabled=1
[Coop]
EntityHost=0
```

Ship the **whole** `release.ini` on both machines, with those two values changed. Do not replace
the file with this fragment: it is a subset, and every key not present falls back to the code
default — which for `[Net] Enabled` is `0` (`net.cpp:734`) and for `[Coop] EntityHost` is `0`
(`phase1.cpp:5609`).

**Symmetric configuration:** yes, supported and recommended — `LocalPort == PeerPort == 47801` on
both, each side bind wildcard, each side send to the other's IP. No port swap, no "A is
47801/47802".

---

## 4. Coherence verdict, key by key

| key | value | verdict for a two-machine run |
|---|---|---|
| `[Net] Enabled` | `1` | **COHERENT.** Required; `0` returns before any socket exists (`net.cpp:734`). |
| `[Net] PeerIP` | `127.0.0.1` | **INCOHERENT AS SHIPPED — must edit per machine.** With `NetStrictPeer=1` it both sends to self and drops the real peer (§2.3). |
| `[Net] LocalPort` | `47801` | **COHERENT, unchanged on both.** |
| `[Net] PeerPort` | `47801` | **COHERENT, unchanged on both.** Equal to `LocalPort` is the two-PC layout by construction (`net.cpp:757-758`: *"Two-PC setups use LocalPort==PeerPort and just bind"*). |
| `[Net] SnapshotHz` | `20` | **COHERENT as a pair** provided both stay `20`. Not a `net.cpp` key; see §6 for what a mismatch would do. |
| `[Net] Interpolation` | `1` | **COHERENT.** Keeping the measured path; `[Smooth]` numbers are only comparable at `1` (runbook §2.1). |
| `[Net] InterpDelayMs` | `100` | **COHERENT.** The measured 100 ms ring; must match on both or `maxD` is not comparable. |
| `[Net] InterpMaxExtrapMs` | `100` | **COHERENT**, same condition. |
| `[Coop] NetStrictPeer` | `1` | **COHERENT AND NECESSARY** — but only because `PeerIP` is correct. It is the key that makes a wrong `PeerIP` fail silently rather than half-work. |
| `[Coop] EntityHost` | `1` | **INCOHERENT FOR B — must edit to `0`.** `release.ini` is a host-side template by construction. |
| `[Coop] ShipSync` | `1` | **COHERENT.** The lane runs; without it no `[ShipSync]` lines (runbook §2.1). |
| `[Coop] ShipGhost` | `0` | **COHERENT BY POLICY, but see §5.2** — the ship lane will produce no visible ghost, and that is not a defect. |
| `[Coop] ShipHPSync` | `0` | **COHERENT BY POLICY.** Experimental float hull pipe; a run with it at `1` is not comparable to one at `0`. |
| `[Coop] ShipGhostSelfTest` | `0` | **COHERENT.** Probe; off in a release. |

---

## 5. Settings that will silently break the run

Ranked by how long they cost a tester to diagnose. "Silent" = no FAIL fingerprint in the log.

### 5.1 `NetStrictPeer=1` + loopback `PeerIP` (the shipped pair, unedited) — **silent**

Send goes to self (`net.cpp:781` → `net.cpp:799`); peer datagrams are dropped at `net.cpp:613`
before **any** counter increments (counters are inside the `else` at `:624`→`:706`). Result:
`rx>0`, `tx>0`, `proto=11`, `protoMismatch=0`, no `REJECTED`, no rejects line — and it is
measuring the process against itself. Runbook §9.2 calls this "`PeerIP` left at `127.0.0.1` …
symptom: `rx>0` but from yourself", which is correct, but its *ranked* position (2, below
firewall) undersells it: it survives every check in §7.4 except check 1 (`both peer=
non-loopback`). That check is the only thing standing between this and a green signoff.

### 5.2 `ShipGhost=0` (shipped) — **silent by design**

No ghost ship exists, so `[ShipSync] auto-spawned ghost ship %p` (`phase1.cpp:9469`, the positive
control the runbook cites in §7.3) can **never** appear, and `ships(ghost=…)` stays `0`. A tester
who turns on `ShipGhost` expecting to *see* the peer's ship, but forgets `GhostProxy` (also `0`,
`release.ini:121`), gets a ship lane that is demonstrably alive (`[ShipSync]` lines) and produces
nothing visible. Runbook §2.1 and §8.2 do warn that a ghost test "must set it 1 deliberately" —
the residual risk is that a tester reports "ship sync is broken" from a `ShipGhost=0` run. The
`[Health] ships(ghost=0)` field is *expected*, not evidence.

### 5.3 `NetStrictPeer` placed in the wrong section — **silent (fails open)**

The reader is hard-coded to `[Coop]` (`phase1.cpp:9051`). A `[Net] NetStrictPeer=0` is simply
never read, and the default `1` applies. That direction is harmless (stricter than intended).
The dangerous direction is someone setting it in `[Net]` **and deleting** the `[Coop]` line while
believing it is off — it stays on, and a `PeerIP` typo then drops everything with one debug line.
There is no way to make strict-peer *looser* by accident, only a belief that it is off.

### 5.4 Ports "fixed" into an asymmetric pair — **silent**

`47801`/`47802` on A and `47802`/`47801` on B works (wildcard bind). `47801`/`47802` on both, or
`47801`/`47802` on A and `47801`/`47801` on B, does not: A sends to `B:47802` where nothing
listens, and B's datagrams to `A:47801` are accepted (A binds wildcard `47801`) — a genuinely
one-way link, `rx>0` on A and `rx=0` on B, with no rejects. Nothing in the code (and nothing in
`release.ini`) prevents it; `net.cpp:757-758` only *documents* the equality.

### 5.5 `EntityHost=1` on both — loud only if you look at kill behaviour

No ini-level or wire-level assertion rejects a duplicate host: `g_entHost` is a local int
(`phase1.cpp:5609`, `:2629`) and is not stamped into any packet header that I read. The
symptom is duplicated id minting and two hosts resolving the same kill (runbook §9.5), visible
only as wrong entity identity / doubled deaths, not as a log line.

### 5.6 `Interpolation=0` and mismatched `SnapshotHz`

Rated *lower* than the above only because no code path I read was affected: with interpolation
off, `[Smooth]` output stops being comparable (runbook §2.1: *"off invalidates `[Smooth]`
numbers"*), and a `SnapshotHz` mismatch between machines changes send cadence. Whether either
produces a *log* signature I did not verify — §6.

---

## 6. UNPROVEN

1. **`SnapshotHz`, `Interpolation`, `InterpDelayMs`, `InterpMaxExtrapMs` readers.** These are
   `[Net]` keys but appear nowhere in `net.cpp`; my grep of
   `PeerIP|LocalPort|PeerPort|strictPeer|127.0.0.1|swap|bind\(` over `net.cpp` did not match
   them and I did not open the file that reads them. Everything I say about their effect is
   therefore *documentation-derived*, not code-derived. Verdicts in §4 for those four rows are
   **coherence-of-pair only**, not behaviour.
2. **`ShipSync` / `ShipGhost` / `ShipHPSync` / `ShipGhostSelfTest` readers.** Not located. The
   §4 verdicts for these are restatements of runbook §2.1, not independent verification.
3. **Whether `SnapshotHz` is in the wire header.** If it is not, a mismatch cannot be detected by
   either peer and will be invisible; if it is, a mismatch might be scored as a proto fault.
   Unverified either way.
4. **Whether a duplicate `EntityHost=1` pair produces any log line at all.** I read the reader
   (`phase1.cpp:5609`) and the declaration comment (`:2629`) but not the consumers.
5. **`DetectSecondInstance()`'s marker mechanism** (D-018). I verified only that `Init()` calls it
   before the bind (`net.cpp:755`) and that `g_secondInstance` gates the port swap (`:761-762`);
   I did not open `DetectSecondInstance` itself. The claim "two separate PCs never take the swap
   branch" therefore rests on the two PCs running in separate processes on separate machines —
   which is true by definition — rather than on reading the marker code.
6. **`[Net] up: bound:…` destination.** `net.cpp:789` calls `dbg(...)`; the runbook §4.5 states
   that means `OutputDebugStringA`. I did not open `dbg()`. Restated from the runbook.
7. **The `[Net] cfg` / `[Net] init` line numbers** (`phase1.cpp:8914`, `:8921`) are quoted from
   the runbook §4, not re-read this session.
8. **Whether `SO_REUSEADDR=TRUE` (`net.cpp:751`) lets a second process on the *peer* machine
   hijack the port.** Out of scope here; the runbook §7.1 already asks for `instance slot` lines.

---

## 7. Does `TWO-MACHINE-RUNBOOK.md` document these edits?

**Mostly yes — and better than the dispatch assumed.** It already has:

* §0 table, line 26: *"`AC4Coop.ini` | differs only in `PeerIP` and `EntityHost` | mirrored | §2"*.
* §2 (lines 111-122): the `LocalPort == PeerPort` statement, the *"Do not hand-edit a lab ini"*
  instruction, and a three-row table naming `EntityHost` (1 on A / 0 on B), `PeerIP` (the other
  machine's IP, *"leave `127.0.0.1` and both sides talk to themselves"*), and the ports
  (47801/47801 on both).
* §2.1: per-key decisions including `NetStrictPeer`, `ShipGhost`, `ShipHPSync`.
* §2.2: a two-machine ini skeleton with A/B and the `EntityHost=0` on B.
* §4 step 3: *"Both logs must show `peer=<the other machine>`, **not** `127.0.0.1`"*, and step 4
  names `NetStrictPeer=1` rejecting a different source address as one cause of `rx=0`.
* §9.2: `PeerIP` left at `127.0.0.1` as a ranked failure mode.

So an operator who reads §2 gets the right answer. **Three gaps remain**, and the first is a real
hazard:

### 7.1 Gap A — §2.2's skeleton reads like a complete ini (the serious one)

§2.2 shows a six-key fragment, and §2 says *"Render from `ops/release.ini`"* — but a reader who
copies §2.2 literally gets an ini with **no** `[Display]` section and **no** `InstallHooks=1` /
`HookFrame=1` / `HookPad=1` / `HookWindowed=1` / `HookMultiInstance=1`, all of which fall back to
code defaults. `[Net] Enabled` also disappears (default `0`, `net.cpp:734` → the lane never
opens) and `EntityHost` on the fragment's `[Coop]` block is present, so the failure is not
uniform. Add to the runbook, immediately after the §2.2 code blocks:

> **§2.2 is a diff, not a file.** The blocks above show only the lines that *differ* between the
> two machines. Do not save them as `AC4Coop.ini` and do not hand-type a minimal ini from them.
> Copy the whole `ops/release.ini` to `AC4Coop.ini` next to `AC4BFSP.exe` on each machine, then
> change exactly two values in that copy: `[Net] PeerIP` (the other machine's IP) and
> `[Coop] EntityHost` (`1` on A, `0` on B). Every key omitted from the fragment falls back to a
> code default that is *not* what `release.ini` ships — `[Net] Enabled` defaults to `0`
> (`net.cpp:734`) and the `[Coop]` hook master switches are not implied by anything in the
> fragment. A minimal ini therefore fails as "the plugin does nothing", which is not a link
> fault and must not be scored as one.

### 7.2 Gap B — the strict-peer/loopback interaction is split across §4 and §9

§4 step 4 lists "`NetStrictPeer=1` rejecting a different source address" as a cause of `rx=0`,
and §9.2 lists loopback `PeerIP`. Neither says what happens when **both** are true at once, which
is the shipped configuration: `rx>0` (self-traffic) *and* zero peer packets, with a single
`[Net] dropped packet from unexpected source … (expected 127.0.0.1)` line in `net_log.txt` as the
only trace (`net.cpp:621`). Add after §4 step 4:

> **The one combination that looks healthy and is not.** If `PeerIP` is still `127.0.0.1` while
> `NetStrictPeer=1`, the process sends to itself and accepts its own datagrams, so `rx` climbs,
> `tx` climbs, `proto=11` matches and **no `REJECTED` line appears**. The real peer's datagrams
> are dropped by the strict-source filter (`net.cpp:613`) *before* `rxPackets` is incremented
> (`net.cpp:706`), so they contribute nothing to `rx` and nothing to `rejects`. The only traces
> are (a) `peer=127.0.0.1` in the `[Net] cfg` line and (b) at most one
> `[Net] dropped packet from unexpected source <B's IP> (expected 127.0.0.1)` line per process in
> `net_log.txt` (`net.cpp:621`, `static bool warned` — it never repeats). Treat a `net_log.txt`
> that contains that line as proof the two machines are configured to talk to themselves; do not
> spend the session on the firewall.

### 7.3 Gap C — the port pair has no explicit "do not split it" warning

§2 says two-machine mode uses `LocalPort == PeerPort` and §0 line 26 says the ini differs only in
`PeerIP`/`EntityHost`. Nothing warns that an *asymmetric* pair (`47801`/`47802` on one side)
produces a one-way link with `rx=0` on one machine and no rejects, because the auto port-swap
never runs between two hosts (`net.cpp:761-762`, gated on `g_secondInstance` from `net.cpp:755`).
Add to §2, after the port paragraph:

> The auto port-swap is a **same-PC** mechanism only: it fires on `g_secondInstance`
> (`net.cpp:755`, `:761-762`), which is never true for a process running alone on its own
> machine. On two PCs the plugin binds `LocalPort` and sends to `PeerPort` **literally**. A pair
> that is not equal on *both* machines therefore sends to a port nobody is bound to, producing a
> one-way link (`rx>0` on one side, `rx=0` on the other, no `REJECTED`, no rejects counter) that
> reads exactly like a firewall problem. Leave both values at `47801` on both machines.

---

## 8. Summary

| question | answer |
|---|---|
| Can `release.ini` as written configure two machines? | **No.** Two values must change: `[Net] PeerIP` (both machines) and `[Coop] EntityHost` (B → `0`). |
| Is the port layout right? | **Yes.** `47801`/`47801` on both, symmetric, no swap. The swap code is same-PC only. |
| Is `PeerIP=127.0.0.1` wrong for two machines? | **Yes**, and with `NetStrictPeer=1` it fails with all counters looking healthy. |
| Do `LocalPort`/`PeerPort` need swapping per machine? | **No.** |
| Does the runbook document the edits? | **Yes** (§0, §2, §2.1, §2.2, §4, §9.2). Three gaps: the fragment-reads-as-a-file hazard, the loopback+strict combination, and the absent "don't split the ports" warning — paragraphs in §7. |
| Silent-break risks | **4**: loopback `PeerIP` + strict (§5.1), `ShipGhost=0` giving no ghost (§5.2), asymmetric ports (§5.4), `EntityHost=1` on both (§5.5); plus the fails-open `NetStrictPeer` section mistake (§5.3). |

---

## 9. Applied — the three runbook gaps (§7) and the ini header

All three gaps in §7 are now written into `ops/TWO-MACHINE-RUNBOOK.md`, and the warnings that
belonged nowhere in the runbook were put on the file itself:

| gap | applied where | content |
|---|---|---|
| **A** (§7.1) — §2.2's skeleton reads as a complete ini | `TWO-MACHINE-RUNBOOK.md` §2.2, block quote directly under the A/B skeletons | "§2.2 is a diff, not a file": copy the whole `release.ini`, change only `PeerIP` and `EntityHost`; `[Net] Enabled` defaults to `0` (`net.cpp:734`) and the `[Coop]` hook masters are not implied. |
| **B** (§7.2) — loopback + `NetStrictPeer=1` | `TWO-MACHINE-RUNBOOK.md` §4, block quote under step 4 | The combination that looks healthy and is not: `rx`/`tx`/`proto=11` all fine, no `REJECTED`, counters stay at zero because the drop precedes them (`net.cpp:613`, counters in the `else` at `:624` → `:706`); the single `[Net] dropped packet from unexpected source … (expected 127.0.0.1)` line is the only trace. |
| **C** (§7.3) — no "do not split the ports" warning | `TWO-MACHINE-RUNBOOK.md` §2, block quote after the `LocalPort == PeerPort` paragraph | The auto port-swap is same-PC only (`net.cpp:755`, `:761-762`); an asymmetric pair sends to a port nobody binds and produces a one-way link with no rejects. |
| — | `ops/release.ini`, new "READ THIS FIRST" block above `[Display]` | Template notice; `PeerIP` must be the other machine's IP (loopback + strict = silent failure); `EntityHost=1` host / `0` guest; same ASI and `NET_PROTO_VER=11` on both; `[Net] Enabled` must be present and `1`; do not split or swap the ports. |

**No key value in `ops/release.ini` changed** — the header is comment-only, so the template's
values, its 85 keys and all of its sections are exactly as audited above. The live game ini and the
`ref/AC4Coop` submodule were not touched.

