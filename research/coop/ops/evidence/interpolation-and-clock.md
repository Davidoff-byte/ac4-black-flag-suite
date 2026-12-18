# Interpolation policy & clock model — AC4 Black Flag co-op

Plan items **X19** (interpolation) and **X20** (clock). **No code was changed.** Every number below is
either quoted from the source with `file:line` or computed from a quoted constant. Anything that depends
on a runtime quantity I did not measure is marked *not measured* or appears in the UNPROVEN list.

Sources read: `ref/AC4Coop/src/phase1.cpp`, `ref/AC4Coop/src/netstate.h`, `ref/AC4Coop/src/net.cpp`,
`ops/evidence/perf-budget.md`, `ops/evidence/wire-audit.md`, `ops/INI-KEYS.md`.

> **Headline correction to the dispatch premise.** The dispatch assumes interpolation is unimplemented
> ("a buffer of past states, an interpolation function, or only a snap?"). It **is** implemented —
> 32-entry ring, QPC timestamps, 100 ms render delay, 100 ms extrapolation cap — and it is **on by
> default**. The real defect is narrower and worse: **the interpolation is wired to the player puppet
> only. The ghost ship drive bypasses it entirely**, so the ship snaps while the puppet lerps. The
> 10 Hz tick gate is also *not* the rate that governs the ship ghost (see A.2).

---

# PART A — X19 interpolation

## A.1 What is implemented today

### A.1.1 The configuration (three ini keys, all live)

`phase1.cpp:127-131`:

```cpp
// [Net] interpolation: buffer remote snapshots and render the puppet a fixed delay behind local
// time, lerping between the two snapshots bracketing render time. Hides jitter and packet loss.
int    g_interpEnabled = 1;  // [Net] Interpolation
int    g_interpDelayMs = 100;// [Net] InterpDelayMs (render this far behind now; >= ~2 packet intervals)
int    g_interpMaxExtrapMs = 100; // [Net] InterpMaxExtrapMs (bounded forward extrapolation past the newest packet)
```

Read and clamped at `phase1.cpp:9130-9134`:

```cpp
g_interpEnabled = GetPrivateProfileIntA("Net", "Interpolation", 1, Paths::Ini());
g_interpDelayMs = GetPrivateProfileIntA("Net", "InterpDelayMs", 100, Paths::Ini());
g_interpMaxExtrapMs = GetPrivateProfileIntA("Net", "InterpMaxExtrapMs", 100, Paths::Ini());
if (g_interpMaxExtrapMs < 0)   g_interpMaxExtrapMs = 0;
if (g_interpMaxExtrapMs > 300) g_interpMaxExtrapMs = 300;
```

`InterpMaxExtrapMs` being absent from the live ini is therefore **harmless**: `GetPrivateProfileIntA`
returns the default 100. It is a documentation gap, not a behaviour gap. `ops/INI-KEYS.md:108-110` already
lists all three with the correct defaults.

### A.1.2 The buffer — exists, 32 entries

`phase1.cpp:7257-7264`:

```cpp
struct Snap { PlayerState st; uint64_t t; };
static const int SNAP_MAX = 32;
static Snap     g_snaps[SNAP_MAX];
static int      g_snapCount = 0;   // filled entries (<= SNAP_MAX)
static int      g_snapHead  = 0;   // ring index of the next write slot
static uint32_t g_lastSnapSeq = 0;
static bool     g_haveSnapSeq = false;
static float    s_lastLerpT = 0.0f;   // last valid lerp ratio (reused when two stamps are equal)
```

Timestamps are **local QPC microseconds**, not `GetTickCount64`, and the code says why
(`phase1.cpp:7266-7273`):

```cpp
// Microsecond monotonic clock. GetTickCount64() ticks at the 15.6 ms timer resolution, which turns
// the interpolation buffer's timestamps into visible stairs; QPC does not.
static uint64_t NowUs() { ... QueryPerformanceCounter(&c); ... }
```

### A.1.3 Arrival, dedupe, reorder, restart

`phase1.cpp:7366-7384` (`PushSnapshot`) — dedupe by `seq`, drop a single reorder, wipe only if `seq`
jumps back by more than 1000:

```cpp
if (s.seq == g_lastSnapSeq) return;            // duplicate of the newest
if (s.seq <  g_lastSnapSeq) {
    if ((g_lastSnapSeq - s.seq) > 1000) {      // peer restart -> the old history is useless
        g_snapCount = 0; g_snapHead = 0;
        ++s_wipeCount;
    } else {
        ++s_reorderDrops;                      // late/reordered packet: drop it, keep the buffer
        return;
    }
}
g_snaps[g_snapHead].st = s;
g_snaps[g_snapHead].t  = nowUs;
g_snapHead = (g_snapHead + 1) % SNAP_MAX;
if (g_snapCount < SNAP_MAX) ++g_snapCount;
```

Fed with **every** packet drained in the frame, not just the last (`phase1.cpp:8549-8554`):

```cpp
if (g_interpEnabled && protoOk) {
    // Feed the buffer EVERY packet received this frame, not just the last one; PushSnapshot
    // dedupes by seq, so a re-drained or duplicate packet is harmless.
    for (int i = 0; i < nb; ++i) if (batch[i].valid) PushSnapshot(batch[i], nowUs);
    if (nb > 1) ++s_batchExtra;
}
```

### A.1.4 The interpolation function — exists, with bracketed lerp + bounded extrapolation

`phase1.cpp:7388-7436` (`ComputeInterpolated`). Render time is `now - delayUs` (`:7393-7394`). Three
branches, in order:

| Condition | Line | Behaviour |
|---|---|---|
| `g_snapCount == 1` | 7396 | hold newest (`++s_holdFrames`) |
| `renderT > newest.t` | 7397-7415 | **bounded forward extrapolation**, position only, clamped by `cap = g_interpMaxExtrapMs * 1000`; if `dt == 0 \|\| cap == 0 \|\| gap > cap` → hold newest |
| `renderT <= oldest.t` | 7416 | clamp to oldest (`++s_clampFrames`) |
| otherwise | 7417-7434 | find bracketing pair, `t = (renderT - ta)/(tb - ta)`, `lerpState(a, b, t, out)` |

The extrapolation is strictly `M41..M43` (`phase1.cpp:7409-7412`):

```cpp
out = newest.st;
out.matrix.M41 = newest.st.matrix.M41 + (newest.st.matrix.M41 - prev.st.matrix.M41) * inv * (float)gap;
out.matrix.M42 = ...;
out.matrix.M43 = ...;
++s_extrapFrames;
```

`lerpState` (`phase1.cpp:7313-7361`) interpolates: matrix translation, matrix rotation basis (per-row
nlerp, deliberately **not** round-tripped through the engine quaternion — `:7322-7326`), `curSpeed`,
`destSpeed`, `heading`, `blendFactors`, `timeScale`, `actionRatio` (with loop-wrap guard `:7357-7359`).
Discrete fields (`seq`, `worldId`, `contextId`, flags, `bytes`) are taken from the **newer** sample
(`:7310` comment: "Start from the newer (copies seq/worldId/contextId/flags/bytes/valid ...)").

**`shipPos` / `shipQuat` are not in that list.** They arrive via `out = b` and are therefore held, not
interpolated. This is the whole defect — see A.2.2.

### A.1.5 Instrumentation already present (this is the oracle, A.4)

`phase1.cpp:7276-7290` counters `s_interpFrames / s_holdFrames / s_extrapFrames / s_clampFrames /
s_eqTFrames / s_reorderDrops / s_wipeCount / s_batchExtra`, and `NoteAppliedPos` (`:7293-7300`) measures
the **per-frame movement of the puppet's applied matrix**:

```cpp
double d = (double)sqrtf(dx * dx + dz * dz) + (double)fabsf(dy);
s_appliedSum += d;
if (d > s_appliedMax) s_appliedMax = d;
```

Reported every 5 s at `phase1.cpp:8295`:

```cpp
L("[Smooth] frames=%u hold=%u ext=%u clamp=%u eqT=%u drop=%u wipe=%u extra=%u avgD=%.4f maxD=%.4f\n", ...)
```

---

## A.2 The ghost drive, traced

### A.2.1 Write side (packet arrival) → read side (per-frame drive)

**Written** in `ApplyRemoteState`, `phase1.cpp:1285-1293`, from the `PlayerState` that was handed in:

```cpp
if (s.valid && s.shipValid) {
    g_ghostSyncPos[0] = s.shipPos[0];
    g_ghostSyncPos[1] = s.shipPos[1];
    g_ghostSyncPos[2] = s.shipPos[2];
    g_ghostSyncQuat[0] = s.shipQuat[0];
    ... g_ghostHasSync = 1;
}
```

Those originate in `CaptureLocalState` at `phase1.cpp:1236-1247` (`s.shipPos[i] = sm->M4x`), i.e. the
sender's own ship matrix, straight off the engine, every capture.

**Read** in the frame hook at `phase1.cpp:8768-8788`:

```cpp
if (g_ghostShip && g_ghostHasSync) {
    HookMath::Quaternion q;
    q.x = g_ghostSyncQuat[0]; ... q.w = g_ghostSyncQuat[3];
    HookMath::Transform m;
    HookMath::ToMatrix(&q, &m);
    m.M41 = g_ghostSyncPos[0]; m.M42 = g_ghostSyncPos[1]; m.M43 = g_localShipZ;
    ...
    ((Entity*)g_ghostShip)->SetGlobalMatrixInternal(&m, true);
}
```

So the chain is: **sender's ship matrix → 560-byte `PlayerState` → `shipPos/shipQuat` → `g_ghostSyncPos/Quat`
→ matrix rebuilt → `SetGlobalMatrixInternal` every frame.** No `ComputeInterpolated`, no `g_snaps`, no
`g_interpDelayMs` anywhere on this path.

Two consequences worth stating explicitly:

1. The **puppet** is rendered 100 ms in the past; the **ghost ship** is rendered at the newest received
   sample, i.e. "now". They are deliberately desynchronised by `g_interpDelayMs`. With both on screen the
   peer's ship and the peer's character are 100 ms apart in time.
2. `m.M43 = g_localShipZ` (`:8773`) discards the peer's Z and substitutes the **local** ship's wave
   height — documented as conflict C4 at `ops/evidence/perf-budget.md:224, 262-271`. Any ship
   interpolation must therefore be **X/Y only**; Z must stay derived.

### A.2.2 The handed-in state is already the interpolated one — but `shipPos` is not part of it

`phase1.cpp:8691-8693`:

```cpp
// Render a delayed, interpolated state; with interp off, use the raw latest packet.
if (g_interpEnabled) haveRemote = ComputeInterpolated(nowUs, remote);
```

and `phase1.cpp:8751` `Phase1::ApplyRemoteState(remote);`. So `g_ghostSyncPos` **is** re-read out of the
interpolated `PlayerState` each frame — but since `lerpState` starts from `out = b` (the newer sample) and
never touches `shipPos`, the value written on line 1286 is **the newest sample's `shipPos`, held**. The
ship thus gets a step function whose step interval equals the packet interval, while the puppet gets a
continuous curve. Interpolation is half-applied.

### A.2.3 Effective update rate vs render rate

The dispatch attributes the ghost's rate to the `++tick >= 6` gate. **That gate does not govern this path.**
That gate is `EntitySyncTick`'s (`phase1.cpp:4813`, gate at `:4874-4876`):

```cpp
static uint32_t tick = 0;
if (++tick < 6) return;      // ~10 Hz throttle (60fps / 6)
```

`EntitySyncTick` carries the **entity** lanes — `CaptureShips`, `CaptureGuards`, `ApplyShips`,
`ApplyGuards` — confirmed at `ops/evidence/perf-budget.md:33-37`. The player/ship lane is separate and
per-frame; `perf-budget.md:38` states it directly:

> | `ApplyRemoteState` | `phase1.cpp:1276-1661` | **every frame (~60 Hz)** when a valid remote exists (`:8751`) |

and the sender transmits per frame at `phase1.cpp:8509`:

```cpp
if (localOk) { static uint32_t seq = 0; local.seq = ++seq; Net::Send(local); if (stable < 100000) ++stable; }
```

`Net::Send` has no pacing (`net.cpp:557-559`, a bare `sendto`). So:

| Path | Governing rate | Source |
|---|---|---|
| Poppet pose (`ApplyRemoteState` → `SetGlobalMatrixInternal`, `:1319`) | per frame ~60 Hz, rendered at `now-100 ms` | `:8509`, `:8693`, `:8751` |
| Ghost ship pose (`g_ghostSyncPos` → `SetGlobalMatrixInternal`, `:8786`) | per frame drive, but **new value only on packet arrival ≈ sender frame rate ~60 Hz** | `:8509`, `:1286`, `:8768` |
| Ships/guards (entity lane) | **~10 Hz** (`6`-frame gate; `SnapshotHz`=20 is *not* binding) | `:4874-4876`, `perf-budget.md:24-26` |

The render rate is the frame rate. `perf-budget.md:23` records the code's own assumption of 60 fps
(`:4875`).

So the dispatch's "10 Hz → hold 6 frames → jump" arithmetic describes the **entity lane**, not the ship
ghost. The ship ghost's step is one packet interval — nominal 16.7 ms, **but irregular**, because arrival
is UDP and nothing re-times it. That irregularity, plus a freeze on any gap (no extrapolation for
`shipPos`), is what is visible.

---

## A.3 Quantified discontinuity

### A.3.1 The formula

A pose held for one update interval `Δt` then replaced moves the rendered object by

```
d = v · Δt          (metres per step, metres per second × seconds)
```

and the pose is displayed for `n = Δt · fps` frames before it is replaced. For the ghost ship, `Δt` is
the **packet arrival interval**; for an entity-lane body it is the 6-frame gate.

### A.3.2 Arithmetic

`Δt` values: per-frame at 60 fps = `1/60 s = 16.67 ms`; the entity-lane gate = `6/60 s = 100 ms`;
a `SnapshotHz`=20 entity send = `50 ms` (for comparison only — not binding, `perf-budget.md:25-26`).

| Speed `v` | `Δt`=16.67 ms (60 Hz) | `Δt`=50 ms (20 Hz) | `Δt`=100 ms (10 Hz) |
|---|---|---|---|
| 5 m/s | 0.083 m | 0.250 m | 0.500 m |
| 10 m/s | 0.167 m | 0.500 m | 1.000 m |
| 15 m/s | 0.250 m | 0.750 m | 1.500 m |

Frames each pose is displayed at 60 fps render: `Δt`=16.67 ms → **1**, `Δt`=50 ms → **3**,
`Δt`=100 ms → **6**.

**Ship speeds are not measured in any evidence file I read.** The table is the formula evaluated at three
plausible `v` values, not a measurement; the correctness of the arithmetic does not depend on which `v`
is real. A measured `v` is required before any "this is/isn't visible" claim (see UNPROVEN).

### A.3.3 Budget of the existing buffer

| Quantity | Value | Derivation |
|---|---|---|
| Buffer depth | 32 entries | `SNAP_MAX` `:7258` |
| History held at 60 pkt/s | **533 ms** | `32 / 60 s` |
| History held at 20 pkt/s | **1600 ms** | `32 / 20 s` |
| Render delay | **100 ms** | `g_interpDelayMs` `:130` |
| Delay in packets at 60 pkt/s | **6 packets** | `100 ms / 16.67 ms` |
| Delay in packets at 20 pkt/s | **2 packets** | `100 ms / 50 ms` |
| Extrapolation cap | **100 ms** | `g_interpMaxExtrapMs` `:131` (clamped 0..300, `:9133-9134`) |
| Worst-case time before a hard freeze | **200 ms** | `delayUs + cap` = `:7394` + `:7406` |
| `seq` wrap at 60 pkt/s | **828 days** | `2^32 / 60 s` |

533 ms of buffer against a 100 ms render delay leaves 433 ms of slack — 26 packets at 60 Hz — before
`renderT` falls behind `oldestIdx` and the `:7416` clamp engages. The buffer is **not** undersized.

---

## A.4 Recommendation

**Keep the existing machinery and its existing numbers. Do not invent new ones.** Every constant below is
already in the binary and already running:

| Decision | Value | Tied to |
|---|---|---|
| Ring buffer size | **32** | `SNAP_MAX` `phase1.cpp:7258` — already 533 ms @ 60 Hz, 433 ms of slack over the delay |
| Interpolate between | the two samples bracketing `renderT` | `:7417-7434`, already implemented |
| Fixed render delay | **100 ms** | `g_interpDelayMs` `:130` = 6 packet intervals at the ~60 Hz player lane |
| On gap ≤ cap | extrapolate **position only**, up to **100 ms** | `:7397-7413` |
| On gap > cap | **hold newest** | `:7407` |
| On `seq` jump back > 1000 | wipe buffer | `:7370-7372` |
| On single reorder | drop the packet, keep history | `:7373-7375` |

**The one required change** (not made here — this document is analysis only):

1. **Route the ghost ship through `ComputeInterpolated`.** The state handed to the ghost drive must be the
   *same* `remote` the puppet uses (it already is, `:8751`) and `lerpState` must additionally interpolate
   `shipPos` and `shipQuat`:
   - `shipPos` — component lerp, same as the translation row `:7318-7320`.
   - `shipQuat` — nlerp, and **renormalise**; do not lerp a quaternion without normalising.
   - `shipHP` — discrete, take from the newer sample (already the `out = b` behaviour); do not lerp.
2. **Extend the extrapolation branch** (`:7409-7412`) to `shipPos[0..1]` as well as `M41..M43`, using the
   same `inv * gap` velocity term. **`shipPos[2]` must not be extrapolated or applied** — it is already
   discarded at `:8773` in favour of `g_localShipZ` (conflict C4).
3. **Do not add a clock to do this** (see PART B).

Why 100 ms and not 200 ms: the ship rides the per-frame player lane, so 100 ms is 6 packet intervals — a
6-packet tolerance for jitter, which is generous. If `shipPos` were ever moved onto the `EntitySyncTick`
entity lane (100 ms intervals), 100 ms would be **one** interval and would clamp constantly; the delay
would then have to rise to ≥ 200 ms. `ops/INI-KEYS.md:108` already documents that scaling rule
("~100 LAN, 150-200 jittery WAN"). Keep the two lanes separate and the current delay is correct.

### The oracle (machine-checkable PASS/FAIL, no human opinion)

The code already contains the measurement. `[Smooth] avgD/maxD` (`:7295-7296`, printed `:8295`) is the
per-frame movement of the puppet's applied matrix. With interpolation correct, `maxD ≈ v/fps`; with a
snap, `maxD ≈ v·Δt`.

- **PASS**: at ~60 fps and a steady ship speed, `maxD` for the ghost stays within ~2× of the theoretical
  `v/60` (i.e. no single frame moves more than roughly two frame-intervals' worth of travel) across a
  30 s run containing at least one induced 200 ms packet gap, and `hold` reported by `[Smooth]` stays at 0
  except during the induced gap.
- **FAIL**: any `maxD` step of the `v/10`-class (a 10 Hz-looking stair) or `hold > 0` without an induced
  gap.

`NoteAppliedPos` is currently called only for the puppet (`:8732`/`:8751` region); measuring the ghost
needs the same two lines added after `:8786`. That is a measurement change, not a policy change.

---

# PART B — X20 clock

## B.1 Does any packet carry a timestamp or send-tick?

**No.** The complete player wire header, `netstate.h:32-38`:

```cpp
struct PlayerState {
    uint32_t magic;                 // NET_MAGIC
    uint32_t protoVer;              // NET_PROTO_VER — struct/wire-layout version (both peers MUST match)
    uint32_t seq;                   // sender frame counter
    uint64_t worldId;               // ManagedObject::GetObjectID(world) — must match to show a puppet
    uint32_t sceneKey;              // packed world-cell of the player (0 = unknown) — interior/exterior gate
    uint32_t sceneCellId;           // engine's own last-load cell id (diagnosis only)
    HookMath::Transform    matrix;  // global matrix (rows 0-2 rotation, row 3 translation)
```

`sender frame counter` is the only ordering field. It is **a per-process monotonic counter with no time
base**, assigned at `phase1.cpp:8509` (`static uint32_t seq = 0; local.seq = ++seq;`) — 1, 2, 3, … It
carries no epoch and no wall-clock.

The entity wire header (`netstate.h:197-203`) is:

```cpp
struct EntityWireHeader {
    uint32_t magic;    // NET_ENTITY_MAGIC
    uint32_t protoVer; // NET_PROTO_VER
    uint32_t seq;
    uint32_t epoch;    // shadow generation: both peers drop their delta base when this changes
    uint32_t count;
};
```

`epoch` is explicitly **a delta-base generation**, not time — `net.cpp:105-108` (`g_txEpoch`,
`EPOCH_PACKETS = 64`), `:140-148`, `:303-306`. Its purpose ("both peers drop their delta base when this
changes") is state resynchronisation. It cannot be used to reason about *when*.

There **are** `GetTickCount`-seeded values in the tree, but not on this lane:

- `phase1.cpp:332` `*(DWORD*)(b) = GetTickCount(); // packet number` — a *number*, not a timestamp.
- `phase1.cpp:3958` `out.seq = GetTickCount();` and `:6334` `out.seq = GetTickCount();` — death/kill
  datagram sequence numbers.
- `net.cpp:650` `if (n) out.seq = GetTickCount();`

All three use the local tick count as a **monotone sequence identifier**; none of them is compared against
a remote clock, and none of them is in `PlayerState`.

Arrival times exist, but they are **local only** — `NowUs()` at `phase1.cpp:7268-7273`, stamped into
`g_snaps[head].t` at `:7380`. That timestamp is never transmitted.

## B.2 Can two peers reason about "when"?

**No — there is no shared time base, and nothing in the protocol is a candidate for one.**

- No field carries a send time or send tick.
- No RTT estimate, no ping, no clock-sync lane exists (nothing in `net.cpp` sends or measures a round
  trip other than the liveness timer `g_lastRecvMs`, which is local, `net.cpp:465`).
- `Net::MillisSinceRecv` (`net.h:26`) returns a **local** delta: `(uint32_t)(GetTickCount64() - t)`
  (`net.cpp:671`). It answers "how long since I last heard from you", not "what time is it where you are".

So any statement of the form "peer state S describes time T" is currently **unrepresentable**.

### If a clock were ever required, the minimum addition

A single `uint32_t sendTickMs` in `PlayerState`, sampled from `GetTickCount64()` (truncated) at send time,
placed **after** `seq`, would let a receiver compute a one-way offset. A mirrored `GetTickCount64` alone is
**not** sufficient — two machines boot at arbitrary offsets; without a round trip it is not an offset, it
is noise.

Wire impact — this is why it is not free:

| Consequence | Detail |
|---|---|
| `sizeof(PlayerState)` does **not** grow | 576 → **576**: the 8 B of new fields are absorbed by the 15 B of tail pad that already existed after `valid@+560` (`round_up(569, 16) = 576`). The old 560 base is the proto ≤10 layout (`wire-audit.md:70-72` is that measurement), not the current one. Earlier copies of this row said 592 — an arithmetic error that put the fields after the padded size |
| The size gate silently admits nothing new | the player validator is `magic == 0x43344341 && n == sizeof(PlayerState)` (`net.cpp:325`, `wire-audit.md:187`) — it compares against the *local* `sizeof`, so both peers change together and it still passes; it does **not** discriminate builds |
| `protoVer` must be bumped | `wire-audit.md:289-291` already records a case where a field changed type **without** changing size, so "same 560" (the proto ≤10 size; **576** now) is not proof of compatibility. The `protoVer` check (`:8528`) is the only real discriminator |
| The model test must be recomputed | `wire-audit.md:27` (`48 fields, 560 bytes`) and `:64` (`sizeof 560`) are **pre-proto-11 assertions** over the declaration list; every offset after the inserted field shifts by 4 (or 12) |
| `PLAYERSTATE_SIZE` / `assert` | `wire-audit.md:172` (`assert _o == PLAYERSTATE_SIZE`) fails at runtime until updated |
| Bandwidth | +4 B/packet × 60/s = **+240 B/s** — negligible; the cost is entirely compatibility churn |

**Recommendation: do not add it.** `+240 B/s` is not the objection; invalidating the 576-byte model test
and forcing a `protoVer` bump for a clock that the recommended policy does not consume is.

## B.3 Does the recommended interpolation need a clock?

**No. Explicitly no.** State it plainly, because this is the whole point of X20:

- `PushSnapshot` stamps each packet with the **receiver's own** `NowUs()` (`phase1.cpp:7380`).
- `ComputeInterpolated` derives render time as `renderT = nowUs - delayUs` on the **receiver's own** clock
  (`:7393-7394`).
- The only cross-peer information used is **arrival order**, via `seq` for dedupe/reorder/restart
  (`:7367-7377`).

Delay buffering on arrival stamps requires nothing from the sender but *ordering* and *a stable send
cadence*. Both peers' clocks are never compared. A send-tick field would be dead weight on this path — a
clock you don't need is a liability (it forces a proto bump, a test rewrite, and creates a false sense
that state is time-aligned when the delay is what actually aligns it).

The one thing it would buy, and the reason to keep it on the shelf rather than build it now: **latency
compensation for remote actions** (firing a cannon 80 ms after the peer's packet says so). That is a
gameplay-authority problem (X17), not an interpolation problem.

---

# UNPROVEN

Explicitly not established by this document. Do not cite these as facts.

1. **Ship speed `v`.** No measurement in `perf-budget.md`, `wire-audit.md`, or `ops/INI-KEYS.md`. The
   A.3.2 table is the formula evaluated at 5/10/15 m/s; the real figure is unknown, so *no statement
   here about whether the stutter is perceptible is backed by measurement.*
2. **Actual packet arrival interval in play.** The nominal 16.67 ms is inferred from the per-frame send
   at `:8509` and the 60 fps assumption at `:4875`. Host scheduling, the receive thread, and UDP itself
   were not measured. Jitter magnitude is unknown.
3. **The branch condition enclosing `ApplyRemoteState(pr)` at `phase1.cpp:8732`.** I quoted the call
   (`:8726` makes `pr` a copy "never mutate the shared interpolated state") but did not read the
   enclosing `if`, so I cannot say which path runs when `ComputeInterpolated` returns false. The `:8751`
   call is the normal path.
4. **Whether `CaptureLocalState`'s ship block (`:1236-1247`) is gated/conditional.** The assignments and
   `s.shipValid = true` (`:1247`) were read; the enclosing condition was not. If the block is throttled,
   the sender-side ship rate is lower than the nominal 60 Hz and A.2.3's conclusion shifts.
5. **`g_localShipZ` derivation.** Cited from `perf-budget.md:224` (authority-table row 16, `:8773`,
   `:8205-8209`) rather than read in this pass. It is not load-bearing for the interpolation policy (only for "interpolate X/Y, not Z").
6. **Whether the live 10 s / 5 s `[Smooth]` numbers look like a stair today.** The instrumentation exists
   (`:7276-7300`, `:8295`); no log was read in this pass. The oracle in A.4 is proposed, not yet applied.
7. **`InterpMaxExtrapMs` absence from the live ini.** Confirmed present in `ops/INI-KEYS.md:109` and read
   with default 100 at `:9132`; I did not inspect the deployed ini file itself, so "absent from the live
   ini, harmless via default" is the dispatch's report plus the code's default — not an independent
   observation.
8. **Ghost-ship interpolation does not exist.** *This one is verified, not unproven*: `lerpState`
   (`:7313-7361`) has no `shipPos`/`shipQuat` term, and the drive (`:8773`) reads the raw globals. Listed
   here only to distinguish it from the items above.
