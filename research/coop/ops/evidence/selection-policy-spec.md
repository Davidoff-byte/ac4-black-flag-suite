# Selection policy spec — deterministic entity selection with a real budget (X3 follow-on)

Implementation-ready plan for replacing the four silent drop sites characterised in
`ops/evidence/selection-budget.md` (X3) with a ranked, budgeted, counted selection.

Inputs, all already proven in-tree and **not re-derived here**:

| fact | source |
|---|---|
| 128 records per packet (`MAX_SYNC_ENTITIES`) is the binding cap; byte cap is the 16 KiB tx buffer, so 20 + 128×58 = **7444 B** is the true worst case | `selection-budget.md` §2.2, `netstate.h:127,206-209`, `net.cpp:104,591` |
| four silent drop sites: ship prefix truncation, `SCOPE_SEL_CAP=256` by entity-list order, `SyncMaxEntities` nearest-first with no aging, encoder byte break | `selection-budget.md` §3 |
| only instrumentation is `[Net] entwire pkt=… sent=…/…` — **per send, every 60 sends**, and suppressed entirely when `n == 0` | `net.cpp:589-605` (read this session), `selection-budget.md` §3.4 |
| `ApplyShips` never reads `es.key`; ships' wire key is dead weight; naval list is swap-and-pop so an index is never identity | `puppet-validity-and-keys.md` §B1 (I2, I10), §B2 (rank 3) |
| effective capture rate is **~10 Hz** (6-frame throttle binds, `SnapshotHz` 20 is not binding) | `perf-budget.md` §A.1 |
| guard walk already visits all `nobj`; `SCOPE_SEL_CAP` gates only *recording*, not the walk | `selection-budget.md` §1.3 (`phase1.cpp:3724`, walk at `:3547-3549`) |
| `IsRelevantToPeer` fails **open** when the peer position is unknown; guard ref point = peer else local player | `selection-budget.md` §1.2, §1.3 |

No code was changed and no build was run. Every number below is either quoted from the four
evidence files or arithmetic over their constants; anything I could not verify is in §11.

---

## 0. Verdict in one line

Replace the 256-entry scratch array + insertion sort with a **bounded max-heap keyed on
`(bucket, d², objId, arch, slot)`**, give ships and guards a **fixed quota with guard reclaim**, add a
**snapshot-counted streak promotion inside a distance bucket** so no guard starves, and make the whole
thing decidable with the single identity `eligible = emitted + dropB + skip` printed on the **existing**
`[Net] entwire` line. **No proto bump.**

---

## 1. Determinism model — what must actually agree

X3 §4 states the requirement as "two peers must agree on the set from the same inputs". That is
stronger than the code needs, and the extra strength forces compromises (a shared aging clock, a shared
list order) that cause more harm than they prevent. State the real requirement:

> **Only the host selects.** The guest never re-derives the set: it applies records it receives, keyed by
> `objId` (ships, `ApplyShips`) or by the host-assigned slot (`es.key`, guards, `ApplyGuards`). Both of
> those identities travel **inside each record**. Therefore the selection function must be

> **a pure function of (host world snapshot, host streak table, ini budget)** —
> not equal across machines.

Consequences, all of which simplify the design:

1. The raw entity-list index must still be removed from the key, because with it the function is not
   pure *within one machine* (`phase1.cpp:3405-3406` calls `m_Entities` ordering unstable). Removing it
   is the whole point of the change.
2. `d²` may legitimately differ between machines (each computes distance to *its* peer). No desync
   follows, because the guest does not vote.
3. The starved-body promoter (§5) may use a host-local monotonic counter. It is deterministic **given
   the same snapshot sequence**, which is exactly what a replay test needs.
4. A pinned replay (identical ini + identical start state) must produce an identical packet digest —
   that is the oracle in §9.

This correction is the architectural decision the rest of the spec hangs on. If it is rejected, the
aging rule in §5 must be dropped and starvation becomes unbounded again.

---

## 2. The ranking key

```
rank_key( c ) = ( c.bucket, c.d2, c.objIdRank, c.arch, c.slot )
```

| term | type | definition | why |
|---|---|---|---|
| `bucket` | `uint8` | `min(NBUCKETS-1, (uint32_t)(c.d2 / w²))`, `w = R/NBUCKETS` | makes selection stable against float noise in `d²`; a body jittering across a bucket edge at rank B keeps the same relative order |
| `d2` | `float` | squared distance from the **sel ref point** (§2.1) | nearest-to-peer first, as today for guards |
| `objIdRank` | `uint64` | `objId ? objId : UINT64_MAX` | ascending; an unidentified body never outranks an identified one |
| `arch` | `uint16` | `es.arch` | last pure field; rejects churn between same-distance different-archetype bodies |
| `slot` | `uint16` | guards: host sync slot, `SYNC_SLOT_NONE → 0xFFFF`; ships: `0` | totality only; **never reached in practice** because `objId` is unique among live entities |

Constants:

| constant | value | rationale |
|---|---|---|
| `NBUCKETS` | **8**, compile-time, **not an ini key** | at the guard default `R = SyncRadiusM = 60 m` a bucket is 7.5 m wide; an ini key would make two hosts rank differently and would make the "shared constant" claim in X3 §4.5 false |
| `R_guard` | `SyncRadiusM()` (default 60) | existing scope radius |
| `R_ship` | `g_shipRelevanceRadiusM` (default 1000) | existing ship relevance radius |

**Deleted from the key:** `idx` (raw entity-list index / naval list index). Reason, from evidence:
`m_Entities` ordering is not stable (`phase1.cpp:3405-3406`) and the naval list is swap-and-pop
(`ship-despawn-and-damage-event.md:164`, cited in `puppet-validity-and-keys.md` §B). An index is a
*transient cursor*, never identity (`puppet-validity-and-keys.md` §B3 rule).

### 2.1 The reference point (one helper, two lanes)

Today the two lanes use different refs: guards use peer-else-local-player (`phase1.cpp:3554-3555`),
ships use `IsRelevantToPeer` which fails open when `g_peerPosValid == 0` (`phase1.cpp:141-147`).

Add one helper used by both lanes:

```
SelRefPoint( float out[3] ) -> bool      // true if the ref is a real position
    if (g_peerPosValid) { out = g_peerPos; return true; }
    if (local player pos readable) { out = local player pos; return true; }
    return false;
```

When it returns false: `d2 = 0`, `bucket = 0` for every candidate. The order then degenerates to
`(objId, arch, slot)` — still total, still deterministic, still independent of list order. This is a
behaviour change only in the degenerate case where nothing could be ranked meaningfully anyway.

`IsRelevantToPeer` remains the *filter*; it is not replaced. A candidate that fails it is not eligible
and is counted as `walked` only.

---

## 3. Collection: bounded max-heap, no silent 256

### 3.1 Data

```
struct SelCand {                 // ≤ 24 B with natural alignment
    float    d2;                 //  4
    uint64_t objIdRank;          //  8   (already UINT64_MAX-folded)
    uint16_t arch;               //  2
    uint16_t slot;               //  2
    uint8_t  bucket;             //  1
    uint8_t  lane;               //  1  0 = guard, 1 = ship (diagnostics only)
    uint8_t  pad[6];             //    -> 24 B, padded for a stable memcmp/digest
};
static const int SEL_BMAX = 128;              // == MAX_SYNC_ENTITIES
static SelCand s_selHeap[SEL_BMAX];           // 128 × 24 = 3072 B, file-static
static int     s_selN;                        // entries currently in the heap
```

Stack/static cost: **≤ 3072 B**, versus today's `ScopeSel sel[256]` on the stack
(`perf-budget.md` §A.1, `phase1.cpp:3558`). Both are single-digit KiB; this is not a regression. If the
implementer prefers a stack array, size it `SEL_BMAX` and no larger.

### 3.2 Algorithm (keep-best-B max-heap)

A **max-heap** whose root is the **worst** entry currently kept; "worse" = larger under `rank_key`.

```
SelReset(): s_selN = 0

SelOffer(c, B):
    if (B <= 0) return OFFER_REJECTED
    if (s_selN < B)      { s_selHeap[s_selN] = c; SiftUp(s_selN++); return OFFER_KEPT; }
    if (KeyLess(c, s_selHeap[0]) == false) return OFFER_REJECTED     // ties keep the incumbent
    s_selHeap[0] = c; SiftDown(0, s_selN);                          // replace the worst
    return OFFER_KEPT
```

Properties that matter:

- **No order dependency at all.** Only the B best survive, whatever order they arrive in. This is the
  single change that kills the `SCOPE_SEL_CAP` → entity-list-order dependency (X3 §3.2).
- **`KeyLess` is a strict weak ordering** — `bucket`, `d2`, `objIdRank`, `arch`, `slot` are all scalars
  compared with `<`; no float epsilon anywhere (epsilon comparisons are not transitive and would make
  the heap's behaviour depend on insertion order).
- **Ties keep the incumbent** (`KeyLess(c, root) == false` rejects). This makes the result independent
  of insertion order even for exactly-equal keys, and makes replay bit-stable.
- **Drain** for the emit pass: repeatedly swap root with the last element and `SiftDown` → yields
  ascending key order in `O(B log B)`. At the default `B_guard = 16`…`32` that is ≤ 160 compares,
  against today's ≤ 16,384 for the 256-element insertion sort (`perf-budget.md` §A.2). Net win.
- **Cost of collection**: the entity walk is unchanged (it already visits all `nobj`; `SCOPE_SEL_CAP`
  gated only *recording*). Per candidate the added cost is one comparison against the root, plus
  ≤ log₂(128) = 7 sift steps **only when it beats the root**. No new engine getter is called in the
  ranking path.

`SCOPE_SEL_CAP` is **deleted**, not left as dead constant — an unused cap is an invitation to re-add the
gate.

### 3.3 Where the filters stay

The filters themselves do not change; only what happens after them does.

| stage | unchanged behaviour | counter it bumps |
|---|---|---|
| handle/vtable/class gate (ships `vtable 0x01E4A128`; guards skeleton + `BhvGenericNPC` + health service) | unchanged | `walked` |
| self-exclusion (`ent == localShip`, ghost ship) | unchanged, and **before** eligibility | — |
| `IsRelevantToPeer` (ships) / `nearHost || IsRelevantToPeer` (guards) | unchanged | — |
| scope radius (`scopeR2`) | unchanged | `inRadius` |
| `SelOffer` accepted the candidate | — | (nothing; `eligible` is bumped at entry to `SelOffer`, see §6) |

---

## 4. Fixed budget split with guard reclaim

Two caps exist and must not be conflated:
`T = SyncMaxEntities()` (player-facing knob, default 32, clamped `1..MAX_SYNC_ENTITIES` =
`phase1.cpp:3332-3341`) and `MAX_SYNC_ENTITIES = 128` (hard packet cap, enforced on both ends).

```
T      = clamp(SyncMaxEntities(), 1, 128)                 // default 32
Q_ship = clamp(Coop:ShipBudget, 0, T)                     // default 16
Q_guard = T - emittedShips                                // reclaim happens here
```

**Selection order (unchanged wire order: ships then guards):**

1. `SelReset()`; offer ship candidates with budget `Q_ship`; drain ascending; pack into `pkt.ents[0..S)`.
   → `emittedShips = S ≤ Q_ship`.
2. `Q_guard = T - S`. Offer guard candidates with budget `Q_guard`; drain ascending; append at
   `pkt.count`. → `emittedGuards = G ≤ Q_guard`.
3. Total packed `= S + G ≤ T ≤ 128`. Byte worst case `20 + T×58 ≤ 20 + 128×58 = 7444 B ≤ 16384` ⇒ the
   encoder byte break is unreachable (§7).

Why a fixed `Q_ship` and not "ships get whatever they want": today ships consume the budget *first*
(`phase1.cpp:4936-4938`, `CaptureShips` then `CaptureGuards`), so a busy sea lane can emit 128 ships and
zero guards. `Q_ship = 16` is a constant, so the reservation is not a race (X3 §4.5), and because ships
are now **ranked** (§2), the 16 that win are the 16 nearest the peer rather than the first 16 in naval
index order.

Clamps that make this total:

| case | result |
|---|---|
| `Q_ship = 0` | ships are `eligible` but all `dropB`; guards get all `T` |
| `Q_ship = T` | guards get 0; acceptable, it is the operator's choice, and `dropB_guard > 0` is visible on the line |
| `T = 1` | `Q_ship = clamp(16,0,1) = 1`, one ship per packet, zero guards |
| `emittedShips < Q_ship` | guards reclaim automatically via `T - S`; no second pass needed |

Delete the ship loop's `count < MAX_SYNC_ENTITIES` break (`phase1.cpp:2398`) — the heap replaces it, and
leaving both would give two caps with different semantics.

---

## 5. Starvation guard — bounded, snapshot-counted, deterministic

Today a guard at rank 33 is dropped on every tick forever (`selection-budget.md` §3.3: "starvation,
not loss"). The rule below bounds it without a wall clock and without a cross-peer agreement.

### 5.1 Streak table

```
struct StreakEnt { uint32_t objId; uint16_t streak; uint16_t lane; };   // 8 B
static StreakEnt s_streak[256];                                        // 2048 B, file-static
// index = objId % 256; a mismatch on the stored objId resets the entry to {objId, 0, lane}
```

One table for both lanes — `objId` comes from `HandleManager+0x8` and is unique across entity kinds
(`entity-id.md:75,94`, cited in `puppet-validity-and-keys.md` U-list), so no cross-lane collision.
Collision on the modulus is detected by the stored `objId` comparison and reset, exactly the pattern
already used by `s_entObjId[256]` (`phase1.cpp:2710-2734`).

### 5.2 Promotion rule (inside the bucket, never across it)

The key gains one term, inserted **after** `bucket`:

```
aged    = ( streak >= AGING_TICKS ) ? 0 : 1
rank_key = ( bucket, aged, d2, objIdRank, arch, slot )
```

| constant | value | why |
|---|---|---|
| `AGING_TICKS` | **20 snapshots** | at the proven ~10 Hz capture rate (`perf-budget.md` §A.1) that is 2.0 s. The guarantee is stated in **snapshots**, not seconds, so it survives a rate change. |
| `AGING_MAX_TIER` | 1 (boolean tier) | a starving body outranks only the *non-starving* bodies **in its own distance bucket**. It can never displace a body in a nearer bucket, so the nearest-first property that keeps the mirror usable is preserved. |

`aged` sits after `bucket` deliberately: a body that has been starved for 2 s still loses to every
body 7.5 m nearer. What it gains is priority **within its own 7.5 m shell**.

### 5.3 What happens, precisely, to a guard that is repeatedly just outside the budget

1. Snapshot 1..19: eligible, not packed, `dropB++`, `streak++`.
2. Snapshot 20 (`streak == AGING_TICKS`): `aged = 0`, so it is now first among non-starving bodies in
   its bucket → it is packed **unless its own bucket is more oversubscribed than the remaining budget**.
3. On pack: `streak = 0`. Next snapshot it is a normal candidate again.
4. If its bucket is *entirely* oversubscribed (more than `Q_guard` eligible bodies within the same
   7.5 m shell), promotion cannot help one body over another — but then all of them are at essentially
   the same distance, so the set is arbitrary at the metre level and the tie-break
   `(objId, arch, slot)` makes it *stable* rather than fair. This is the residual, and it is stated in
   §11 (U5) rather than papered over.
5. Streaks are cleared on world/scene change by hooking the reset into the existing scene block
   (`world-transitions.md` §3.2 / `puppet-validity-and-keys.md` §B3.5 already call for
   `SyncSlotSweep` to be cleared there — one reset function covers both).

### 5.4 Why a promotion and not a round-robin

A ring rotation over rank would need a cursor both sides agree on, and the cursor's value would change
the *meaning* of rank between snapshots — the exact class of bug X3 removed. The promotion is a pure
function of a counter that only the selector maintains, so replay is exact and the guest is unaffected.
It is also bounded (`AGING_MAX_TIER = 1`), so it cannot invert the distance ordering globally.

Ships use the same table and same rule; the ship quota is small (16) and ships are sparse at 1000 m, so
promotion will almost never fire there — it is included for uniformity, not because ships demonstrate
starvation today (unmeasured, §11 U6).

---

## 6. Counters, their identity, and where each is touched

### 6.1 Definitions (chosen so the identity is exact, not approximate)

```
eligible  candidates that passed every transmissibility filter, i.e. entered SelOffer
emitted   candidates actually packed into pkt.ents[]   (== pkt.count at end of capture)
dropB     eligible but ranked past the budget (never offered a slot / evicted from the heap)
skip      packed-attempted but refused: re-resolution failure (vanished / no skeleton / no BhvGenericNPC
          / no health) — the four cases at phase1.cpp:3745-3762
```

### 6.2 Identity

**Primary (capture level, the one the oracle asserts):**

```
eligible == emitted + dropB + skip
```

Every eligible candidate ends in exactly one terminal state, so the identity is structural, not
empirical: evicted-from-heap or never-offered ⇒ `dropB`; packed ⇒ `emitted`; refused at pack ⇒ `skip`.

**Secondary (wire level, closes the gap to the existing log):**

```
emitted == written + delta + dropBytes
```

with `written = g_wireRecs`, `delta` = records whose mask was 0 (`net.cpp:182`), `dropBytes` = records
refused by the encoder byte break (`net.cpp:198`). `delta` is **derived**, not a new counter:
`delta = emitted − written − dropBytes`.

`dropBytes` **must be 0 for every snapshot with `emitted ≤ 128`**: 20 + 128×58 = 7444 ≤ 16384 (§4
step 3). A non-zero value means either the count cap was raised past 282 (`16364/58`), or a record grew
past 58 B — both are budget regressions, not normal operation.

Do **not** include `walked`/`inRadius` in the identity: they are population diagnostics, and folding
them in would make the identity fail whenever a filter does its job (which would destroy its value as a
bug detector).

### 6.3 Skip reasons (a second identity that localises a break)

```
skip == skipVanished + skipNoSkeleton + skipNoBhvNpc + skipNoHealth
```

The four match the four re-resolution failures at `phase1.cpp:3745-3762`. Without this, `skip > 0`
tells you *that* the packet under-filled, not *why*.

### 6.4 Where each counter is incremented (symbols, not line numbers)

| counter | function | increment site |
|---|---|---|
| reset all | `Phase1::EntitySyncTick` | top of the host capture branch, before `CaptureShips` (single reset point; nothing else may zero them) |
| `walked`, `inRadius` | `CaptureGuards`, `CaptureShips` | per iteration of the entity walk / naval list walk |
| `eligible` | inside `SelOffer` (it is called only for eligible candidates), per lane counter via `c->lane` | — |
| `dropB` | the `SelOffer` return value `OFFER_REJECTED` for an eligible candidate | +1, per lane |
| `skip*` | guard/ship pack pass, at each of the four re-resolution bail-outs | +1 by reason |
| `emitted` | pack pass, on a successful `pkt.ents[count++]` | +1, per lane |
| `dropBytes` | `EncodeEntityPacket`, at `if (o + need > cap) break;` | += count of records not written (see §6.5) |
| `viol` | computed at print time as `eligible != emitted + dropB + skip ? viol+1 : viol` | — |

### 6.5 `dropBytes` — the one detail to confirm in code

`g_wireFullRecs` already exists and is printed as `full=`. If it is **per-encode** (reset at the top of
`EncodeEntityPacket`) then `dropBytes ≡ g_wireFullRecs` and no new counter is needed. If it is
cumulative, add `static uint32_t s_encDropped` reset at the top of `EncodeEntityPacket` and incremented
at the `break`. Read the function's first 10 lines before implementing; do not assume (this is §11 U2).

### 6.6 Print — extend the existing line, do not add one

`net.cpp:596-604` writes into `char m[160]`. The extended line needs more room, so **`m[160]` → `m[256]`**
(the line below is ~180 chars at saturation; 160 would truncate silently, which is the same class of
failure as the missing counters).

Proposed format (all fields additive, existing `pkt= B sent= full=` unchanged in position so old greps
still match):

```
[Net] entwire pkt=%u B sent=%u/%u full=%u/%u elig=%u emit=%u dropB=%u/%u skip=%u(v=%u sk=%u ai=%u hp=%u) dropBy=%u viol=%u sel=%08x\n
```

| field | value |
|---|---|
| `pkt=`, `B` | `n` (encoded size) — unchanged |
| `sent=%u/%u` | `g_wireRecs` / `p.count` — unchanged |
| `full=%u/%u` | `g_wireFullRecs` / `g_wireRecs` — unchanged |
| `elig=` | `eligible` (both lanes) |
| `emit=` | `emitted` (both lanes) |
| `dropB=%u/%u` | ship / guard dropB |
| `skip=%u(v=..sk=..ai=..hp=..)` | total, then `vanished/skeleton/bhv/health` |
| `dropBy=` | `dropBytes` — encoder byte-break refusals (the second `dropB` above is *budget* drops by lane; keep the two field names distinct, `dropB` vs `dropBy`) |
| `viol=` | snapshots where the identity failed (this packet is one) |
| `sel=%08x` | FNV-1a 32-bit over the packed `(objId, arch)` sequence **in wire order** — makes set *and* order equality a single comparable token for the oracle |

The `sel=` digest is what makes the oracle assertable without dumping 128 records per line; it is
computed in the pack pass, costs one 32-bit mix per record.

**Cadence problem, confirmed this session:** the print sits inside `SendEntities` after
`if (n == 0) return;` (`net.cpp:591-592`) and is gated by `(++s_logCounter % 60) == 0` — a **per-send**
counter, so ~6 s at the derived 10 Hz, and **a snapshot where every record delta-omits prints nothing at
all**. Two consequences:

- The oracle's closure runs over *printed* snapshots only. Say so in the oracle; do not pretend the log
  is a census.
- Recommended (one-line move, same line, no new log): move the `% 60` cadence check to the top of
  `SendEntities` (before the `n == 0` return) and print with `sent=0/…` on an empty snapshot. Idle log
  volume is one line per 6 s, which is below the existing 5 s / 10 s / 30 s lines
  (`perf-budget.md` §A.4 rule 8). If the move is rejected, the counters still work for every non-empty
  snapshot and the oracle is scoped accordingly.

---

## 7. Wire change — sender only, no proto bump

**Decision: keep the `key` field in `EntityState`; the fix is entirely in the sender.**

Reasons, all evidence-backed:

1. `ApplyShips` never reads `es.key` (`puppet-validity-and-keys.md` §B1 I10, §B2 rank 3). The value is
   dead on the wire today.
2. The key lives **inside the 16-byte fixed record part** (`u32 key, u8 kind, u8 idKind, u16 mask,
   u64 wireId`, `net.cpp:199-203`). Writing `0` instead of the naval index costs **0 bytes**.
3. Removing the field would shrink the fixed part 16 → 12 and shift every optional field → a real
   layout change → `NET_PROTO_VER` bump → every deployed peer breaks (`wire-audit.md` §3.2 shows the
   entity lane rejects a version mismatch wholesale and silently). **Not worth it for a dead field.**
4. Setting `key = 0` keeps the byte layout, the `protoVer`, the decoder, and `peer9.py` unchanged:
   `netstate.h` declares no size or offset change, so `ops/tools/wire_model_test.py` must still exit 0
   *without modification* — that is a cheap regression guard on this whole change.

Change, exactly one line: `fillShipState(..., key)` at the ship pack site (`phase1.cpp:2520`) passes
**`0u`** instead of `(uint32_t)i`. The `key` argument of `fillShipState` stays in the signature (so the
change is one call site, trivially revertable); add a comment where the parameter is declared:
`// ships: always 0 — ApplyShips keys on objId; this field is reserved (do not bump proto)`.

**Compatibility matrix** (no version change, so all four cells must work):

| sender | receiver | result |
|---|---|---|
| new (`key=0`) | old | old `ApplyShips` ignores `key` → identical behaviour |
| old (`key=index`) | new | new `ApplyShips` still ignores `key` → identical behaviour |
| new | new | identical |
| old | old | unchanged |

Explicitly **out of scope, do not bundle**: the adjacent guard-side defect where
`es.key = (slot != SYNC_SLOT_NONE) ? slot : (uint32_t)idx` (`phase1.cpp:3412`) lets a raw index share
the field with a slot id (`puppet-validity-and-keys.md` §B2 rank 1, "Unsafe today"). It is a real
wrong-entity *write*, but it is a different change with its own bind-tolerance risk
(`ApplyGuards` sticky table, `phase1.cpp:4373-4391`). Adding it here would violate "build stays green
at each step" and would confound the oracle. The **selection** key no longer uses `idx` regardless
(§2), so selection purity does not depend on it.

---

## 8. Per-file change list, ordered, green at every step

Rules for applying: each step compiles and each is independently revertable; no step changes two
concerns; after every step run the step's own check (§8.3) before starting the next.

### 8.1 `ref/AC4Coop/src/netstate.h` (additions only, no layout change)

| step | change |
|---|---|
| **S0** | add a POD `struct SelStats { uint32_t eligible, emitted, dropBudgetShip, dropBudgetGuard, skipVanished, skipNoSkel, skipNoBhv, skipNoHealth, shipEligible, shipEmitted, guardEligible, guardEmitted, dropBytes, viol, digest; uint8_t valid; }` **below** all wire structs, with a comment `// diagnostics only — never on the wire, not part of protoVer`. |
| **S0** | change the `Net::SendEntities` declaration to `void SendEntities(const EntityPacket& p, const SelStats* sel = nullptr);` |

Nothing else in this header. `PlayerState` / `EntityState` / `EntityPacket` / the mask enums are
untouched, which is what keeps `wire_model_test.py` green.

### 8.2 `ref/AC4Coop/src/phase1.cpp`

| step | function | change |
|---|---|---|
| **S1** | new file-static block near `ScopeLess` | add `SelCand`, `SEL_BMAX`, `s_selHeap`, `s_selN`, `KeyLess`, `SiftUp`, `SiftDown`, `SelReset`, `SelOffer`, `SelDrainAscending`, `SelRefPoint`, `s_streak`, `StreakBump`, `StreakReset`, `StreakClearAll`, and the `SelStats s_sel` object. **Nothing calls them yet** — pure addition, compiles, byte-identical behaviour. |
| **S2** | `CaptureGuards` | replace `ScopeSel sel[SCOPE_SEL_CAP]` + `ScopeLess` + the insertion sort with `SelReset()` → `SelOffer(cand, B_guard)` → `SelDrainAscending(...)`. **Delete** `SCOPE_SEL_CAP`, `ScopeLess`, `ScopeSel`, the `if (selN < SCOPE_SEL_CAP)` gate, and the sort loop. Keep the emit pass shape; `B_guard = SyncMaxEntities()` for this step only. |
| **S3** | `CaptureShips` | replace the index-order loop-with-`MAX_SYNC_ENTITIES`-break with collect → `SelOffer(cand, Q_ship)` → drain → pack. Delete the `count < MAX_SYNC_ENTITIES` condition. `Q_ship = clamp(Coop:ShipBudget, 0, T)`, default 16, parsed once into a static like `s_dumpFloats` does. Pass `0u` for `key` (§7). |
| **S4** | `EntitySyncTick` + `CaptureGuards` signature | `CaptureShips(pkt)` returns / records `emittedShips`; `CaptureGuards(pkt, T - emittedShips)` takes the guard budget as a parameter. Delete the `SyncMaxEntities()` read from inside `CaptureGuards` (one source of the budget, not two). |
| **S5** | pack passes in both captures | backfill: on a re-resolution skip, `continue` to the next ranked candidate instead of leaving the slot empty (today's loop does not backfill — `selection-budget.md` §1.3 tail). Convert each of the four bail-outs into `++skipX; continue;`. Stop conditions become "packed == budget" or "ranks exhausted" only. |
| **S6** | `EntitySyncTick` | compute `viol` and `digest` at end of capture; hand `&s_sel` to `Net::SendEntities(pkt, &s_sel)`. Loopback self-test call site passes `nullptr`. |
| **S7** | `CaptureGuards`, `CaptureShips` | insert `aged` into the key (§5.2), bump/reset streaks, and clear the table from the existing scene-change block (same place `SyncSlotSweep` should be cleared). **Land this last of the behaviour steps** so S2–S6 can be validated with aging off and the aging effect is isolated. |

### 8.3 `ref/AC4Coop/src/net.cpp`

| step | function | change |
|---|---|---|
| **S6** | `EncodeEntityPacket` | expose the byte-break count: either confirm `g_wireFullRecs` is per-encode or add `s_encDropped` (§6.5). No other encoder change — `need`/`cap`/`break` logic is already correct. |
| **S6** | `SendEntities` | signature per S0; store `sel->dropBytes = <byte-break count>` before printing (the value comes from the encoder, the rest from `sel`). |
| **S8** | `SendEntities` print block | `char m[160]` → `char m[256]`; new format (§6.6); compute `viol` from `sel` (or trust the capture-side value); print `sel=%08x`. Optionally move the `% 60` cadence check above `if (n == 0) return;` (§6.6). |

### 8.4 Order and why it is safe

```
S0  header POD + decl        → compiles; no caller uses it
S1  primitives, uncalled     → compiles; zero behaviour change (provable by diffing sel=… absent)
S2  guard heap               → behaviour change #1: guard set becomes order-independent
S3  ship ranking + key=0     → behaviour change #2: ships distance-ranked, key dead
S4  budget split             → behaviour change #3: ships can no longer starve guards
S5  backfill + skip reasons  → behaviour change #4: packet fills instead of under-filling
S6  counters + digest        → behaviour change #5: none (observability only)   ← oracle becomes usable here
S7  aging                    → behaviour change #6: starvation bounded
S8  line format              → behaviour change #7: none (observability only)
```

The counter plumbing (S6) deliberately lands **after** all the selection semantics and **before** the
aging rule, so the oracle can be trusted before the one behaviour whose determinism argument is subtlest
(§5.4). S1 and S2 can be merged if a reviewer prefers a single reviewable diff, but then the
"no behaviour change" checkpoint is lost.

Per-step check (one minute each, no game needed for S0–S6):

1. compiles;
2. `py -3.14 ops/tools/wire_model_test.py` exits 0 (no layout drift — must pass at *every* step);
3. `[Net] entwire` still prints and still matches the old field order for the legacy fields;
4. after S6: `viol=0` on any short run, including `Coop:SyncMaxEntities=4` in a crowd;
5. after S6: `Coop:EntitySelfTest=1` loopback with `EntitySelfTestMax` ≥ 8 → `emit == elig` when
   nothing is dropped.

---

## 9. Acceptance oracle

### 9.1 The log line

Host side, `[Net] entwire` in `net.cpp` (§6.6). One line = one snapshot. Nothing else is needed; no new
file, no new line, no side-channels.

### 9.2 Required equalities — a run passes iff **all** hold

| # | assertion | scope | what it catches |
|---|---|---|---|
| **A1** | `eligible == emit + dropB_ship + dropB_guard + skip` | **every printed line** | any lost/uncounted candidate — the whole point of the change |
| **A2** | `skip == v + sk + ai + hp` | every printed line | an unclassified pack bail-out (a filter added without a counter) |
| **A3** | `dropBy == 0` | every printed line with `emit ≤ 128` | byte-cap truncation; a non-zero value means a budget regression, not load |
| **A4** | `emit ≤ T` **and** `shipEmit ≤ Q_ship` | every printed line | budget arithmetic broken |
| **A5** | `dropB > 0 ⇒ emit == T` (except when `skip > 0` and ranks exhausted) | every printed line | "silent under-fill": a line that drops candidates while leaving budget unused is a bug in backfill (S5), not a busy world |
| **A6** | `viol == 0` at end of run | whole run | a single-line summary of A1, so the run is decidable by one grep |
| **A7** | closed-run closure: `Σ eligible == Σ emit + Σ dropB_ship + Σ dropB_guard + Σ skip` over all printed lines | whole run | a snapshot that printed but whose counters were not advanced (or vice versa) |
| **A8** | **replay determinism**: two runs with identical ini and identical start state produce an identical `sel=` sequence for the first **20** snapshots | whole run | non-purity: a reintroduced list-index dependency, an uninitialised heap, a float-epsilon comparison |

A8's window is 20 because `AGING_TICKS = 20`: within the first 20 snapshots every streak is below
threshold, so `aged ≡ 1` and the digest is comparable without needing a reproducible streak history.
Snapshot-by-snapshot equality *after* 20 is still expected but is not part of the gate (it depends on
the two runs having had identical worlds, which the harness cannot guarantee beyond the pinned
scenario).

### 9.3 Negative controls — the oracle must be able to fail

An oracle that cannot fail proves nothing. Run all three; a *passing* run is a failure of the harness:

| control | setup | expected |
|---|---|---|
| **C1** budget sensitivity | `Coop:SyncMaxEntities=4` with ≥ 8 eligible guards in radius | `dropB_guard > 0`, `emit == 4`, **A1 still holds** |
| **C2** no-overflow | `Coop:SyncMaxEntities=128` in a dense crowd | `dropB == 0` OR `emit == 128`; `dropBy == 0` either way |
| **C3** ship starvation gone | `Coop:ShipBudget=0` in a naval fight | `shipEmit == 0`, `guardEmit > 0` (today guards would be starved by ships) |
| **C4** grid-perturbation | same scenario, `m_Entities` order perturbed (spawn/despawn order changed between runs) | `sel=` digest **unchanged** at equal `T` — this is the actual proof that the list-order dependency is gone, and the one control that specifically tests S2 |
| **C5** aging visible | one body parked at rank `T+1` for ≥ 25 snapshots | its `objId` appears in the packed set within `AGING_TICKS + 1` = 21 snapshots; before that it does not |

C4 is the control X3 asked for and nobody has ever run: perturb enumeration order, assert the digest is
invariant.

### 9.4 Where the numbers come from (so the oracle is checkable by hand)

- `T` default 32, clamp 1..128 (`phase1.cpp:3332-3341`).
- `Q_ship` default 16, clamp 0..`T`.
- worst-case bytes at `T = 128`: `20 + 128×58 = 7444 ≤ 16384` ⇒ A3's `dropBy == 0` is a law, not a hope.
- a snapshot is ~1 per 10 Hz tick; the line prints every 60 **sends** (≥ 6 s at 10 Hz, longer if sends
  are suppressed by `n == 0`).
- aging window 20 snapshots = 2.0 s at the derived rate.

---

## 10. Risk list — what could regress

| # | risk | mechanism | control |
|---|---|---|---|
| **R1** | **bind tolerance** — `ApplyGuards` sticky slot bind (`phase1.cpp:4373-4391`) holds a body for up to 10 s; changing *which* guards are selected changes slot occupancy | a slot whose `objId` no longer matches triggers rebind at `:4377`; the delta gate `moved = dp > 0.05² \|\| dq > 1e-4` (`:4607`) means a re-acquired body is not teleported | the 2 s aging window shortens the longest starvation from ∞ to 2 s, so a body can leave and re-enter the set at most ~1/2 s; expect a bounded mirror re-bind at the budget boundary. Check with `[Net] apply` (`:1655`) cadence during a crowd test |
| **R2** | **slot assignment churn on the first packet** — `SyncSlotFor` allocates first-come, so a ranked order assigns different slots than the old index order | one-time guest rebind storm after the patch, bounded by `SYNC_SLOT_MAX = 256` and one snapshot | benign, but do not ship mid-session: patch → fresh world → verify. `SyncSlotSweep` expiry is 10 s (`:3168-3176`), so worst case is 10 s of stale mapping after the first packet — far below the current 10 s window already |
| **R3** | **ghost ordering** — the Jackdaw must never enter the ship candidate set | `ent == localShip` exclusion (`phase1.cpp:2511`) is **upstream of** eligibility; ranking cannot resurrect an excluded ship | keep the exclusion before the `SelOffer` call when rewriting the loop (S3). Verify `[Net] entwire ship=` never counts the local ship while flying it |
| **R4** | **wire ordering vs the apply path** — the packet must stay `[ships…, guards…]` | `CaptureShips` writes the header and resets `count`; `CaptureGuards` appends at `pkt.count` (`:3549`) | preserve the two-pass structure. `net.cpp` publishes whole packets regardless of kind mix, so a reordering would not error — it would silently halve the guard set. Do not touch `pkt.count` bookkeeping in S2/S3 |
| **R5** | **stage log misattribution** — `s_stageLogTbl[es.key % MAX_SYNC_ENTITIES]` (`phase1.cpp:3368`) | ships' key becomes `0`, so all ships share stage-log slot 0 | diagnostic-only (`puppet-validity-and-keys.md` §B2 rank 4). Note it; do not "fix" it here — index it by `objId` in a separate change |
| **R6** | **delta omission + backfill interaction** — backfill (S5) packs a *different* body where an unchanged body would have been delta-omitted | `emitted` rises while `written` may not, so `delta` grows; byte count rises but stays ≤ 7444 | harmless by A3/A4. Watch `delta` on the line: a large jump means the changed-body set is churning |
| **R7** | **`Coop:ShipBudget` becomes a second knob** | an operator setting `ShipBudget = 128` restores ship-first starvation | A4 covers it (`shipEmit ≤ Q_ship`), and the default 16 is the documented behaviour. Consider clamping `Q_ship ≤ T/2` in a later pass — noted, not done, because it is a policy choice |
| **R8** | **heap comparator mistake** — a max-heap used as a min-heap (or a `SiftUp` index bug) silently selects the *farthest* B bodies | the code still "works", packets still flow, nothing logs | C4 cannot catch it (it is deterministic either way); catch it with a one-off check: emit a scenario with a known nearest guard and assert its `objId` appears in the digest — or assert `d2` of the worst packed candidate ≤ `d²` of the best dropped one, which needs a debug dump behind `Coop:KrLog` |
| **R9** | **perf** — the walk is unchanged but every candidate now costs one comparison | budget: walk is `N × ~98` derefs, unchanged; heap adds ≤ 1 compare + ≤ 7 sift steps per *beating* candidate; the 256-element insertion sort (≤ 16,384 compares) is deleted | net improvement at `B ≤ 128`. `perf-budget.md` §A.4 rule 4 ("≤ 32 emitted, ≤ 256 candidates") is **superseded** by this spec: the candidate cap is gone, the emit cap stays. Update that rule |
| **R10** | **log truncation** — `char m[160]` with the new format | fixed by S8 (`m[256]`); if forgotten, `wsprintfA` truncates and the counters silently vanish — the same disease being cured | assert the line ends with `sel=` + 8 hex chars + newline in the oracle |

---

## 11. UNPROVEN

Stated so the next reader does not treat §1–§9 as measured.

1. **U1 — no run, no measurement.** Every number here is arithmetic over constants quoted in
   `selection-budget.md` / `perf-budget.md` (`MAX_SYNC_ENTITIES=128`, header 20, record 58, `T` default
   32, `g_txBuf=16384`, 10 Hz). Nothing was compiled, executed, or observed. X3's own U3 says the same.
2. **U2 — `g_wireFullRecs` scoping.** Whether it is reset per `EncodeEntityPacket` call or cumulative
   across calls determines whether `dropBytes` needs a new counter (§6.5). Read the top of
   `EncodeEntityPacket` before implementing S6. Low risk either way.
3. **U3 — the 10 Hz rate.** Derived from the 6-frame throttle (`phase1.cpp:4874-4876`) and the "60 fps"
   assumption the code's comments state (`:2620`, `:4875`), not measured with a timer. If the frame rate
   is not 60, `AGING_TICKS = 20` is not 2 s — which is why §5.2 states the guarantee in **snapshots**.
4. **U4 — `SyncSlotFor`'s allocation order.** Assumed to be first-come-per-snapshot; not read this
   session. Affects R1/R2 severity, not correctness of selection (slots are carried, not re-derived).
5. **U5 — same-bucket oversubscription.** If more than `Q_guard` eligible guards share one 7.5 m shell,
   promotion cannot give each of them a turn; the tie-break makes the choice *stable* but not *fair*.
   With `SyncRadiusM = 60` and 8 buckets that needs ~T clustered bodies inside 7.5 m — plausible in a
   dense street fight. Not solved; state it, do not claim the starvation guard is total.
6. **U6 — ship starvation is unobserved.** The aging rule is applied to ships for uniformity; whether
   ships ever starve under `Q_ship = 16` at `R = 1000 m` was not measured (needs a naval-density run).
7. **U7 — `NBUCKETS = 8` is untuned.** Chosen so a bucket is ~7.5 m at the guard default. No data
   supports 8 over 4 or 16; the only claim is that *any* fixed compile-time value removes the float-noise
   sensitivity and the list-order dependency.
8. **U8 — `objId` uniqueness across lanes.** The streak table assumes one `objId` namespace for ships and
   guards (`HandleManager+0x8` mint, `entity-id.md:75`). If hulls and humans minted into separate
   counters, a collision would reset a streak spuriously (bounded, benign) — not verified this session.
9. **U9 — the `[Net] entwire` suppression is confirmed** (`net.cpp:591-592` returns before the print when
   `n == 0`; read this session). What is **not** confirmed is whether an empty *capture* even reaches
   `SendEntities` (today `if (pkt.count)` guards the call at `phase1.cpp:4939`), so the exact number of
   invisible snapshots is a function of two nested guards, unmeasured.
10. **U10 — `es.key` for kind 1 is read nowhere.** Taken from `puppet-validity-and-keys.md` §B1 I10
    ("`ApplyShips` never reads `es.key`"), not re-grepped this session. The whole "no proto bump" decision
    (§7) rests on it; re-run `grep -n 'es\.key' phase1.cpp` and confirm every hit is inside
    `ApplyGuards`/`EmitGuardEntity` before merging S3.
11. **U11 — C4 (grid perturbation) has never been run** in any form. It is the control that proves the
    central claim, and it requires a scenario harness that can spawn the same crowd in two different
    enumeration orders. If that harness does not exist, the honest status of this change is
    "deterministic by construction, unverified by experiment".
12. **U12 — stack headroom.** `s_selHeap[128]` is specified as file-static (3072 B) rather than stack,
    because `CaptureGuards` already carries `ScopeSel sel[256]` today. Whether moving to a static is
    thread-safe depends on `EntitySyncTick` being single-threaded (it runs from the frame hook; the poll
    thread is separate and does not capture) — believed true, not verified.
