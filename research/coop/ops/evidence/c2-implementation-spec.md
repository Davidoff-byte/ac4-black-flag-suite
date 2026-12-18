# C2 implementation spec — death ownership with two classes (plan item C2 + the `applied=0` latch defect)

Status: **design only. No code changed.** Implementation-ready patch plan.
Rev 2026-11-08. Supersedes the "single owner" wording of `authority-model.md` §C2.

Sources read in this session (all in full):

| Source | Used for |
|---|---|
| `ops/evidence/dead-flag-truth.md` | capture predicate, class split, the `[Cap]` / `[KF]` / `[Arch]` log evidence |
| `ops/evidence/dead-flag-repetition.md` | `EncodeEntityPacket` mask/omission/epoch, `DecodeEntityPacket`, shadow semantics, `SelfTestWire` |
| `ops/evidence/kill-relay-and-combat-aliases.md` | lane tables, I1–I11, the `applied=0` latch, A.5 log assertions |
| `ops/evidence/authority-model.md` | C2 decision intent, RULE 1–6, rows 12/13/16 |

**Symbols, not line numbers.** Every line number in the sources above is drift-prone; the ones
below are locators only.

**Log strings.** Every string marked **NEW** does not exist in the tree today. Do not paste a NEW
string into a log-scraping oracle until the step that creates it has shipped. Every string *not*
marked NEW was quoted verbatim from the source or from a captured log in the four documents above.

---

## 0. The one-paragraph answer

The C2 decision as written ("`es.dead` is the only authority") is not implementable, and neither is
its mirror image ("`KIND_KILL` is only advisory"). The reason is not reliability, it is **coverage**:
two disjoint death classes exist, and each is invisible to the other channel by construction. So C2
becomes: **one owner per class, and one shared state machine that makes the two channels idempotent
with each other.** The corpse class is owned by `EF_DEAD` in the snapshot; the vanish class is owned
by a *terminal* kill datagram. The two are made safe against arrival order by a three-state machine
(`ALIVE → CLAIMED → DEAD`) where the claim state deliberately does **nothing** to the body, and by
requiring the owning side to **promote** a corpse-class death to a terminal datagram at the instant
the corpse leaves the capture set. Together with repeat-while-dead encoding (§2) and the latch fix
(§3), every death has at least three independent, idempotent deliveries, and the failure mode of an
undelivered death becomes "the body keeps living", never "the body freezes alive".

---

## 1. The two-class rule

### 1.1 Class definition (decidable, not narrative)

The class of a death is a property of **one body on the side that owns it**, decided by a single
observation the owner already makes:

> **Class C (corpse).** The victim is still enumerable — present in `m_EntityManager.m_Entities` and
> accepted by the `CaptureGuards` gate (skeleton + `BhvGenericNPC` + `GetEntityAI`/`FindHealthInAI`)
> — at a capture pass *after* the death predicate became true. It will therefore be packed by
> `EmitGuardEntity` with `es.dead = 1`.
>
> **Class V (vanish).** The victim stops being enumerable before any capture pass packs it with
> `es.dead = 1`. It can never appear in a snapshot, at any tick, at any epoch.

The decision is **not** made from the causal story (assassination vs combat vs drowning). It is made
from `es.dead` having been *emitted at least once* for that `objId` — the owner records that in
`EmitGuardEntity` (a per-claim `packedDeadOnce` flag). That makes the classifier exact and
race-free:

| Observation by the owner | Class | Channel that owns the termination |
|---|---|---|
| `es.dead = 1` packed at least once before the body stopped being enumerable | **C** | `EF_DEAD` (snapshot), with a terminal promotion at end-of-corpse |
| body stopped being enumerable with `packedDeadOnce == false` | **V** | `KIND_VANISH` datagram |

Corollary that must be designed for, not ignored: **the class of a death can only be finalised when
the body leaves the capture set, or when it is packed.** Any design that must know the class at
detection time is wrong, because at detection time the answer is "not yet".

### 1.2 What each channel owns

| | **Class C (corpse)** | **Class V (vanish)** |
|---|---|---|
| Owner of the *fact* | `EmitGuardEntity` → `es.dead` (host's engine predicate: `hpSvc+0x60 & 0x01000000`, or `!EngineIsAlive` via `0x133F550`) | the owner's own observation that the body left `m_Entities` (host life-watch / vanish branch) |
| Owner of the *transition* on the peer | `EF_DEAD` in the snapshot (repeated, §2) | `KIND_VANISH` (new kind, §5 S6) |
| Datagram's role | **claim only** (`KIND_KILL`, kind 3) — may not terminate | **terminal** |
| Guaranteed delivery | repeat-while-dead (every snapshot) + epoch re-baseline + end-of-corpse promotion | epoch re-announcement of the vanish set (§5 S10), bounded §7 R3 |
| Peer may terminate on | `EF_DEAD == 1` | `KIND_VANISH` |
| Peer must **not** terminate on | `KIND_KILL` (kind 3) | — |

`KIND_KILL` (kind 3) is demoted from "second death channel" to **claim** — it is the advisory
pre-notification `authority-model.md` §C2 asks for, and it is the *only* role it keeps. It is still
useful: it is the earliest possible signal, and on the host side it is what a guest's damage
observation turns into (§1.5).

### 1.3 The state machine

Per **`(objId, ent)`** on the peer that mirrors the body — not per `objId`, because `GktAlreadyPushed`
matches `objId` alone and an objId can be rebound to a different body (`authority-model.md` U5,
`kill-relay-and-combat-aliases.md` A.4(b)2). The table is a bounded ring (`DEATH_STATE_SLOTS`, 256,
round-robin eviction — the same contract as `GktMarkPushed`, I3).

```
                     kind 3 (claim)               EF_DEAD==1  |  KIND_VANISH
   ALIVE  ─────────────────────────────▶ CLAIMED ───────────────────────────▶ DEAD
     │                                      │                                  ▲
     │                                      └──── EF_DEAD==1 | KIND_VANISH ─────┘
     │
     └──────────────────── EF_DEAD==1 | KIND_VANISH ──────────────────────────▶ DEAD
```

| From | Event | To | Action on the body | Log |
|---|---|---|---|---|
| `ALIVE` | `KIND_KILL` (3) | `CLAIMED` | **none.** Record `(objId, ent, tick, attempts=0)`. No `MarkMirrorKilledLocally`, no `MirrorVisualDeath`, no `DeathAppliedRecently`, no engine call. | **NEW** `[Death] claim objId=%llu ent=%08X src=kind3` |
| `ALIVE` | `EF_DEAD == 1` | `DEAD` | terminal recipe (§3.2) | `[Mirror] snapshot death objId=%llu ent=%08X applied=%d retry=%d` (format changed, §3.4) |
| `CLAIMED` | `EF_DEAD == 1` | `DEAD` | terminal recipe | same |
| `ALIVE` / `CLAIMED` | `KIND_VANISH` (5) | `DEAD` | terminal recipe | **NEW** `[Death] vanish applied objId=%llu ent=%08X` |
| `DEAD` | any of the three | `DEAD` | **no-op**, one log line, `reason=tombstone` | `[GKT] push SKIPPED objId=%llu ent=%08X reason=tombstone` (existing string, reused) |
| `DEAD` | objId rebound to a different `ent` | `ALIVE` | reset the slot; this is a respawn, not a resurrection | **NEW** `[Death] reset objId=%llu old=%08X new=%08X` |
| any | `rawSameWorld`/`sameScene` transition, or objId-table eviction | `ALIVE` | slot dropped with the binding | — |

**Illegal transitions** (must be impossible; add a `L()`-visible assert in debug builds):
`DEAD → CLAIMED`; `CLAIMED → ALIVE` without a rebind; a second terminal entry for a live slot;
any engine call while the slot is `CLAIMED`.

**Why `CLAIMED` does nothing.** This is the whole safety argument. Today a claim path calls
`MarkMirrorKilledLocally` before knowing whether it can kill, and the drive tick then treats a live
body as a corpse — behaviour disabled, `m_DriveEntity` cleared, transform not written
(`kill-relay-and-combat-aliases.md` A.4(a) steps 3–4). The observable is a standing, undriven,
behaviour-dead guard. Making `CLAIMED` inert makes the failure mode of every unresolved claim
"the body keeps living and keeps being driven". A frozen live body is a bug; an unsynced live body
is a latency.

This also narrows `authority-model.md` §C2's advisory role on purpose: the claim **may not** "start
the death presentation early". `MirrorVisualDeath` on a still-driven body would fight the drive
tick, and the only presentation that does not touch engine state buys nothing observable (the
corpse still stands and still moves). The claim's whole value is the earliest possible *record*,
so that the terminal path is already prepared when the owner's level arrives.

### 1.4 Arrival-order table — what a peer does when the other channel lands first

| Order of arrival for one `objId` | Peer behaviour | Why it is safe |
|---|---|---|
| `EF_DEAD` first, then `KIND_KILL` | terminate on the snapshot; the later kind 3 hits `DEAD` → `reason=tombstone` | the claim is idempotent by construction |
| `KIND_KILL` first, then `EF_DEAD` | `ALIVE→CLAIMED`, then `CLAIMED→DEAD` on the snapshot, **same terminal recipe as if the claim had never arrived** | the claim mutates no body state, so it cannot pre-empt anything (`authority-model.md` §C2 consequence 4, satisfied structurally rather than by a flag) |
| `KIND_VANISH` first, then anything | terminate; everything later is `tombstone` | class V never produces a snapshot entry, so a later `EF_DEAD` is impossible; if one arrives it is a misclassification and is refused |
| `KIND_KILL` for a class-C body, corpse removed before any `EF_DEAD` arrives | the **promotion** (§1.6) delivers `KIND_VANISH` for that `objId` at the first capture pass where it is absent → terminates | the claim cannot hang |
| `KIND_KILL` for a class-V body (should not happen — the owner classifies) | claim, then promotion's `KIND_VANISH` at the same tick → terminates | worst case is one tick of extra latency |
| body has `objId == 0` | **no death channel at all.** `PushHostDeath` refuses it (`reason=no-objId-at-detection`), `GktAlreadyPushed` falls back to address identity, and `GuestKillMirrorEntity` refuses `viaGuestObj == false` (I10). Leave the existing refusal; do not invent a proximity kill (I10). | explicit, bounded, and must be asserted as zero in the oracle (§6) |

### 1.5 Host role — the owner acting on a claim

The host owns every mirrored body, so on the host a claim is a *report about its own body*, and the
host may act on it — but the action still produces the death through the engine, not through the
wire:

`ProcessKillEvents` (kind 3 or 5) → `ApplyPeerHealth` → resolve `objId` (`ObjMapFind` →
`GuestObjFindResolve` → `FindNearestSoldierTo`) → `KillGuardEntity` **once** (tombstoned by
`s_pushedDeathIds` / its promotion sibling). `KillGuardEntity` sets `hpSvc+0x60 |= 0x01000000` and
`Life = 0xFFFF` (the `[KF] after: … flags=01000004` post-state), so the **very next** `EmitGuardEntity`
packs `es.dead = 1`. The peer's `DEAD` therefore still comes from the snapshot, even for a
guest-originated kill.

That is the sense in which ownership survives: **the peer never writes `DEAD` from its own
observation of a body it does not own.** The host writing its own body is the owner writing.

The one exception, stated so it is not mistaken for ownership: the guest *does* enter `DEAD` when its
own mirror's engine has already killed the body (`TrackMirrorDeathForRelay` reading `Life == 0xFFFF`).
That is not a transition the guest chose — it is the guest recording a local engine fact before the
owner is told. It must still send the claim (`GuestPushDeath`, kind 3), because the host's body may
not be dead yet.

### 1.6 Promotion — the rule that makes class C loss-proof

The owner keeps a small table of **DeathClaims**: `{ objId, ent, tickDetected, packedDeadOnce,
vanishSent }` (bounded 256, round-robin eviction).

On every `CaptureGuards` pass, for each claim:

1. `packedDeadOnce` is set by `EmitGuardEntity` when it packs `es.dead == 1` (§5 S1/S2).
2. If the body is **no longer accepted** by the capture gate this pass and `vanishSent == false`:
   emit **one** `KIND_VANISH` for that `objId` (`SendHealthEvent`-shaped, `hp = 0xFFFF`, last known
   position — I11), set `vanishSent = true`, log **NEW**
   `[Death] vanish promote objId=%llu ent=%08X afterPacks=%u`.

**Hard constraint on "no longer accepted" (added 2026-11-09, from `static-closures-p2-p6.md` §6).**
The answer must be a **membership test** against the pass's own already-collected selection —
`ScopeSel sel[256]` / `usedEnt[]`, both built by the same `CaptureGuards` pass — never a
re-evaluation of the capture gate. Cost, quoted from that pass *(derived from the quoted component
walk)*:

| how "still accepted" is answered | work per pass | verdict |
|---|---|---|
| membership test against `sel[]`/`usedEnt[]` | 256 × (1 word compare + 1 flag write) ≈ **10³ scalar ops** (4 KiB table, 64 cache lines), **< 1 µs** | negligible — allowed |
| **forbidden:** re-run the capture gate per claim (`1 + ≤96` component reads per claim) | 256 × ~96 ≈ **24.6 k pointer derefs** — the same order as the whole entity walk at N=250 (`250 × 98 = 24.5 k`) | **doubles the capture cost** |

The second row is a prohibition, not a trade-off: 24.6 k derefs per capture pass is ≈ the entire
entity walk, on a 10 Hz path, and `perf-budget.md` §A.4 rule 5 caps per-tick linear scans at 256
entries. `CaptureGuards` itself never walks the claim table today; the walk is new work and must stay
O(256) with one compare per entry. It is also pinned at 256: the table must not grow (rule 5's
ceiling is exactly 256).

One rule covers both cases. `packedDeadOnce == true` → normal class C: the promotion is the
guaranteed terminal re-statement of a death the snapshot already owns, issued at the last moment
the owner can still see the body. `packedDeadOnce == false` → the classification was wrong and the
death is retroactively class V; the same datagram carries it.

**Why this is the load-bearing idea.** It converts "the corpse must still be enumerated at an epoch
boundary" (the `dead-flag-repetition.md` §3.3 hole, driven by the unmeasured ragdoll lifetime
U-new-1/P3) into "the corpse must still be enumerated at *some* capture pass", which the `[Cap]` and
`[Arch] accepted=1` evidence already proves happens. It also removes the need for any ack: the
promotion is unconditional and idempotent, so it is safe to send even when the snapshot already
delivered the death.

---

## 2. Repeat-while-dead: the encoder change

### 2.1 The exact condition and where

In `EncodeEntityPacket` (`net.cpp`), in the `else` branch of `if (!sh)` — the block that builds
`mask` per field — the `dead` line is currently:

```cpp
if (e.dead        != sh->st.dead)        mask |= EF_DEAD;
```

Replace **only that line** with:

```cpp
// C2: the dead bit is a LEVEL, not a delta. A corpse that stops changing would otherwise be
// omitted entirely (mask==0) and its death would survive only via the 65-packet epoch
// re-baseline. `|| e.dead != 0` re-sends the bit on every snapshot while dead; the `!=` term
// still fires 1 -> 0 on resurrection, which is the only way a body may come back.
if (e.dead != sh->st.dead || e.dead != 0u) mask |= EF_DEAD;
```

Nothing else in the function changes:

- the `!sh` branch already sets `EF_ALL`, which includes `EF_DEAD` — untouched;
- the shadow writeback `if (mask & EF_DEAD) sh->st.dead = e.dead;` stays, and is now idempotent
  rather than load-bearing;
- `EF_HP`, `EF_ARCH`, `EF_STAGE`, `EF_HULLHP`, `EF_POS`, `EF_QUAT`, `EF_ACTION` are **not** forced.
  Forcing `EF_HP` would make the wire carry the death fact twice (RULE 3, and 2 extra bytes per
  body for every body); after §4 the receiver derives the sentinel, so `hp` may stay change-only.

### 2.2 Which fields, at what cadence

- **Field:** `EF_DEAD` only (bit identified by symbol; do not hardcode a value anywhere new).
- **Cadence:** every encoded snapshot in which the body is in the capture/selection set — i.e. the
  `EntitySyncTick` throttle rate (`perf-budget.md:33`, ~10 Hz) up to `SnapshotHz` (20 Hz), not a
  fixed N and not a counter. There is deliberately **no** `repeatEvery` knob in v1: the oracle in
  §6 is written as "exactly one terminal transition", which is easiest to keep honest when the
  repetition period is "every record".
- **Interaction with `mask == 0` omission:** a dead body's `mask` is now never zero, so its record
  is never omitted. That is the point: `ApplyGuards`'s `es.dead` test then sees a **level on every
  tick**, which is what its own comment already assumes and what `DeathAppliedRecently` was
  silently papering over. Side effect to state plainly: "absent from the packet" stops meaning
  "unchanged" for a dead body, but it still does **not** mean "vanished" (selection can drop a
  body), so absence may never be used as a death or vanish signal. That is why promotion (§1.6) is
  host-local and cannot be inferred by the peer.
- **Interaction with the 65-packet epoch:** the epoch zeroing (`memset(g_txShadow, 0)`,
  `++g_txEpoch`, and the symmetric receiver reset on `h.epoch != g_rxEpoch`) becomes a **redundant**
  safety net for `EF_DEAD` and keeps its role for every other field. `EPOCH_PACKETS` must **not** be
  shortened (`dead-flag-repetition.md` §4 option B, rejected: it re-baselines the whole world to fix
  one field).
- **Cost, quantified honestly:** +1 payload byte per dead body per snapshot, plus the fixed part of
  a record that was previously omitted. Worst case is a world of 128 corpses: 128 records that were
  previously 0 bytes, roughly +1.7 KB per snapshot, ≈ +17 KB/s at 10 Hz. This must be re-checked
  against the `EntitySyncTick` budget in `perf-budget.md` before enabling it in a full-world test.
  The mitigation if the budget does not fit is a `repeatEvery` of K snapshots (same invariant,
  K-tick grace, oracle restated as "within K ticks") — explicitly *not* a shorter epoch.

#### 2.2.1 What the epoch boundary actually is (amended 2026-11-09)

The S10 design "re-announce on the host's epoch boundary" **assumed a kill datagram does not advance
the epoch**. That assumption is false as written; it is superseded, and the quotes are from
`ops/evidence/static-closures-p2-p6.md` §3.

- `++g_txSinceReset` is at the **top of `EncodeEntityPacket`** (`net.cpp:196-204`) — `if
  (++g_txSinceReset > EPOCH_PACKETS) { std::memset(g_txShadow, 0, sizeof(g_txShadow));
  g_txSinceReset = 0; ++g_txEpoch; }` with `static const uint32_t EPOCH_PACKETS = 64;`.
- `EncodeEntityPacket` is the **only** encoder on the entity lane, and `SendEntities` is its only
  caller (`net.cpp:829-856`).
- `GuestPushDeath` builds an ordinary `EntityPacket` with `out.ents[0].kind = KIND_KILL;` and
  `out.ents[0].hp = 0xFFFF;` and calls `Net::SendEntities(out)` (`phase1.cpp:4782-4808`); the host's
  `SendHealthEvent` builds the identical packet (`phase1.cpp:7269-7270`).

Therefore the boundary is **every 65 encoded datagrams of any kind**, not 65 snapshots, and the reset
also `memset`s the shadow, so **a full-record snapshot follows any kill burst**.

Consequences to implement against:

- **Good for reliability:** corpses are re-baselined promptly after combat — a kill burst shortens
  the wall-clock (and snapshot-count) interval to the next full-record snapshot, so `EF_DEAD` gets a
  fresh full-record carrier sooner, not later.
- **The epoch cannot be used as a "time since last corpse send" clock.** Any timer, retention age,
  or "N epochs since promotion" arithmetic built on `g_txEpoch` is measuring *datagram traffic*, not
  elapsed snapshots. S10 must key on `g_txEpoch` **as a value it reads** (and re-announce on a
  change), or state the interval as "≤ 64 datagrams of any kind". It must not assume kills are free.
- `CLAIM_EPOCH_SNAPSHOTS = 64` (`phase1.cpp:4733-4735`) is a local **apply-pass** counter
  (`++at.skip`), not the wire epoch; the two 64s are unsynchronised (wire advances on sends including
  kills, the retry counter advances on received snapshots). Do not equate them.

#### 2.2.2 Corpse chunk arithmetic — corrected (2026-11-09)

Superseded figure, kept as history: *"every corpse is a permanent chunk resident (2 datagrams at
>80 corpses)"*. That does not follow from the constants, and `2` is wrong by a factor of 2.

With `EF_DEAD` repeated every pass, a corpse's record is **never omitted** (`|| e.dead != 0u` forces
`mask != 0`, §2.1), at 17 B minimum (`16` fixed + `1` for `EF_DEAD`); while the body is still falling
it is 45 B (`+EF_POS 12`, `+EF_QUAT 16`). Quoted constants: record 52 B measured,
`ENTITY_CHUNK_MAX = 1400`, `ENTITY_WIRE_HEADER_SIZE = 32`, `ENTITY_CHUNK_DATA = 1368`
(`net.cpp:120-125`), i.e. **26 records per chunk** *(derived: 1368 ÷ 52)*. So:

| corpses | record bytes | chunks | note |
|---|---|---|---|
| 80 | 4,160 | **4** (was stated as 2) | |
| 128 | 6,656 | **4** *(derived)* | 128 × 52 = 6,656; ÷ 1368 = 4.87 → the encoder packs by bytes, so the 4th chunk is the tail |

**Consequence — and it is the important one:** reassembly is all-or-nothing per snapshot, so
**losing any one of those 4 chunks loses the whole snapshot**, not a quarter of it. A corpse-heavy
scene therefore re-introduces exactly the MTU/single-datagram all-or-nothing exposure that chunking
was introduced to bound: chunking fixes *transmission* size, not *loss* semantics. At 4 chunks the
snapshot needs 4 intact datagrams in the same epoch.

**Does this change the `C2-m3` decision (age-out vs budget)?** It does not change the *choice* — both
age-out and a separate corpse budget work by reducing the record count, and both are still valid — but
it changes the **target**: the exposure only disappears when the snapshot fits **one** chunk, i.e.
**≤ 26 corpse records**, not ≤ 52 as the "2 chunks" figure implied. What it does *not* settle is the
sizing of either mechanism: how low the record count can be pushed depends on how many corpses
coexist in a real fight, which is the still-unmeasured ragdoll lifetime/count (P2/P3 residual,
U-new-1). So the decision still needs the observed corpse rate; the correction only moves the
invalidation threshold, and it makes the all-or-nothing hazard a stated consequence of the row rather
than an implied one.

### 2.3 Wire-compatibility of this change

No layout change, no new field, no new kind. An unmodified peer decodes a repeated `EF_DEAD = 1` and
re-applies it idempotently. **S2 does not require a proto bump.** (Only §5 S6 does — see §5.1.)

### 2.4 The oracle this breaks, and how to amend it deliberately

`SelfTestWire` asserts that a second encode pass with nothing changed produces a header-only packet
(`n2 == sizeof(EntityWireHeader) && c.count == 0`), and its fixture is `dead = (i == 1)` for three
entities. Under §2.1 entity 1's record is no longer omitted, so **that assertion fails as written**.

Amendment rules (do not weaken the oracle):

1. The no-change omission assertion **stays** for live entities — change the fixture to
   `dead = 0` for the idle pass, and keep asserting `count == 0`.
2. **Add** an assertion for a dead entity: second pass with `dead = 1` fixed must yield exactly one
   record with `EF_DEAD` set and `count == 1`.
3. **Add** the resurrection assertion: third pass with `dead` flipped back to 0 must yield one record
   with `EF_DEAD` set and `dead == 0` on the wire.
4. Update the `g_wireRecs` / `g_wireFullRecs` instrumentation expectations (`dead-flag-repetition.md`
   P7): any test asserting "all-corpse world ⇒ 0 records" now asserts "⇒ N records".

Deleting assertion 1 instead of re-fixturing it would remove the only test protecting snapshot size,
which is the whole reason the omission exists.

---

## 3. The latch fix

### 3.1 The defect, stated mechanically

`ApplyGuards`'s snapshot lane (`phase1.cpp`, the `es.dead && !GktAlreadyPushed(...)` block) does this:

```cpp
if (es.dead && !GktAlreadyPushed(es.objId, (unsigned int)best)) {
    GktMarkPushed(es.objId, (unsigned int)best);          // (a) tombstone BEFORE success
    MarkMirrorKilledLocally(best);
    bool applied = false;
    if (!DeathAppliedRecently((unsigned int)best)) {      // (b) presentation gate wraps the kill
        MarkDeathApplied((unsigned int)best);
        MirrorVisualDeath(best);
        GuestKillMirrorEntity(es.objId, (unsigned int)best, true);
        applied = true;
    }
    L("[Mirror] snapshot death objId=%llu ent=%08X applied=%d\n", ..., applied ? 1 : 0);
}
```

Two independent defects, and either one alone latches dead-on-paper:

- **(a) Tombstone-before-success.** `GktMarkPushed` is unconditional. If the block runs with
  `applied == 0`, the `objId` is permanently recorded as pushed, and `GktAlreadyPushed` will refuse
  every later snapshot. The `applied=0` line is the fingerprint.
- **(b) The presentation gate wraps the engine call.** `DeathAppliedRecently` — a 5000 ms window
  keyed by **entity address** — is set by the *datagram* path (`ApplyPeerHealth` →
  `MarkDeathApplied`). So a `KIND_KILL` that failed to kill still stamped the window, and the
  snapshot's attempt inside 5 s is skipped. This is exactly `authority-model.md` §C2 consequence 4
  ("`DeathAppliedRecently` must not be able to block the snapshot lane"), unimplemented.

Note the compound case, which is the reachable one: kind 3 arrives → `ApplyPeerHealth` stamps
`MarkPeerApplied` + `MarkMirrorKilledLocally`, `GuestKillMirrorEntity` refuses (`applied=0`) →
`DeathAppliedRecently` is set → the next snapshot's kill is skipped → `GktMarkPushed` latches →
the 5 s window expires but nothing ever retries. Body stands, dead-on-paper, forever.

### 3.2 The reordering (exact)

```
already = GktAlreadyPushed(objId, ent)                 // unchanged test
if (already) -> log reason=tombstone, return

settled = GuestKillMirrorEntitySettled(objId, ent)      // see 3.3
  where the terminal recipe is, in this order:
    1. MarkMirrorKilledLocally(ent)                     // I5: before any engine call, unchanged
    2. if (!DeathAppliedRecently(ent))
           MarkDeathApplied(ent)
           MirrorVisualDeath(ent)                       // I6: visual first, inside the gate only
    3. GuestKillMirrorEntity(objId, ent, true)          // NOT inside any gate
    4. settled = killed || alreadyEngineDead

if (settled) GktMarkPushed(objId, ent)                 // ONLY now
else         ++claim.attempts; log retry=1             // no tombstone, retry next snapshot
```

In words, the four reorderings that matter:

1. **`GktMarkPushed` moves after the attempt** and is conditional on `settled`.
2. **`DeathAppliedRecently` narrows to the presentation only** — it may suppress `MarkDeathApplied`
   + `MirrorVisualDeath`, and nothing else. The engine call is unconditional.
3. `MarkMirrorKilledLocally` stays first, inside the terminal branch, exactly as I5 requires.
4. The claim is **never** cleared on failure (§3.5).

### 3.3 What "settled" must mean — and the read this depends on

`settled` is true iff the body is now dead **by the engine**: either the call this tick made it dead,
or the engine's own predicate already said so (`life == 0xFFFF || deadFlag`), which is the
`reason=already-dead` refusal branch of `GuestKillMirrorEntity`.

This requires `GuestKillMirrorEntity` to distinguish, in its **return value**, three cases:

| Case | Meaning | Tombstone? |
|---|---|---|
| identity unprovable (`viaGuestObj == false`, no `GuestObjFind` binding, `!HostHpSvcValid`) | we do not know what this body is; do not touch it | **no** — retry |
| identity OK, pre-state not (`reason=no-behaviour-component`) | we know the body but cannot reach the component | **no** — retry |
| identity OK, engine already dead (`reason=already-dead`) | settled | **yes** |
| identity OK, engine call made | settled | **yes** |

Its current signature/log shape suggests `bool`, with `applied=0` covering both "refused" and
"already dead" (`[Mirror] dead ent=%08X -> KillGuardEntity applied=0 (GuestKillMirror=…)` vs
`[Mirror] dead ent=%08X skipped reason=already-dead life=%u`). **Whether the boolean currently
separates rows 1–2 from rows 3–4 was not established in this session** — see §7 P1. This is a
prerequisite read, not a design gap: if it does not separate them, add a tri-state return (or an
out-param) before S4. Do not infer it from the log strings.

### 3.4 What to do when it was skipped

- **Retry on the next snapshot** — always. With §2 in place a corpse produces a record every tick,
  so the retry is automatic and costs one attempt per tick.
- **Do not clear the tombstone** — it was never set. That is the point of the reorder: there is no
  stale tombstone to clear. Any `GktMarkPushed` performed by the old build is process-local state
  and dies with the process; no migration.
- **Bound the retry, do not abandon it.** After `CLAIM_MAX_ATTEMPTS` (20 ≈ 1–2 s at the tick rate),
  log once and drop to one retry per **epoch boundary**:
  - every attempt: `L("[Mirror] snapshot death objId=%llu ent=%08X applied=%d retry=%d\n", …)`
    — the format gains `retry=%d`;
  - escalation, once: **NEW** `[Death] unresolved objId=%llu ent=%08X attempts=%u reason=%s`.
  Never give up entirely: an unprovable identity can become provable later (address/binding reuse,
  the `GuestObjFindResolve` recovery path), and a permanently unprovable identity is an identity bug
  that the `[Death] unresolved` line surfaces — it should not also be a silent one.
- **The log line's meaning changes and the oracle must follow.** `applied=1` now means "settled"
  (engine dead, or made dead), not "presented". `applied=0` is only legal together with `retry=1`.
  Any scraper matching the old literal `applied=%d\n` must be updated in the same commit; an
  `applied=0` line **without** `retry=` is a bug.

### 3.5 Second site: same defect on the datagram path

`ApplyPeerHealth`'s guest branch has the identical shape: `MarkPeerApplied` and
`MarkMirrorKilledLocally` run *before* any decision, then
`if (!DeathAppliedRecently(ent)) { … GuestKillMirrorEntity … }`. That is A.4(a) verbatim, minus the
tombstone.

Apply the same treatment, with one addition forced by §1:

- `MarkPeerApplied` stays where it is (echo suppression, notification-only, I7 — it must keep
  running even for a claim).
- `MarkMirrorKilledLocally(ent)` **moves out of the unconditional prologue into the terminal
  branch**, because a kind-3 claim must not make the drive tick drop a live body.
- `DeathAppliedRecently` gates only presentation, exactly as in §3.2.

### 3.6 Invariants preserved

I1 (one spelling), I2 (tombstone before transmit on the *send* side — untouched; §3 changes only the
apply side), I3 (eviction, never refusal), I4 (idempotence — the engine-side already-dead predicate
becomes the *only* backstop for a second kill, so it must not be weakened), I5, I6, I7, I8, I9, I10,
I11 — all unchanged. The change to `DeathAppliedRecently` makes it *weaker as a gate*, which is only
safe because the tombstone is now set **after** success; the two must ship together or a
retry-every-tick body will call `GuestKillMirrorEntity` repeatedly. With the refusal-first order
inside that function the repeat is cheap and safe (two reads and one log line), but it is log spam —
hence `attempts` and the epoch fallback.

---

## 4. The cross-check: `dead` vs `hp == 0xFFFF`

Two independent spellings of one fact, no consistency rule anywhere (`authority-model.md` row 13,
consequence 6). And `hp` is *also* change-only (`dead-flag-repetition.md` §5), so it has the same
65-packet hole while not being repeated by §2.

The rule, in one line: **`dead` is the carrier; `hp == 0xFFFF` is its derivative, in both directions
at both ends.**

### 4.1 Encode side — `EmitGuardEntity`

Immediately after the existing `es.hp` / `es.dead` computation (both branches of the `hpSvcOk`
test), normalise:

```cpp
// C2 cross-check: death has exactly one value. The engine sets Life=0xFFFF and flags|=0x01000000 in
// the same operation, so a disagreement is a capture bug, and the unsafe direction is "dead but we
// would say alive". Converge on dead.
if (es.dead || es.hp == 0xFFFFu) { es.dead = 1; es.hp = 0xFFFFu; }
```

Both directions are needed and both are safe:

- `hp == 0xFFFF, dead == 0` → sending `dead = 0` for a corpse is the exact failure C2 exists to
  prevent. Resolve `dead = 1`.
- `dead == 1, hp != 0xFFFF` → the peer would derive `0xFFFF` anyway (§4.2); asserting it on the wire
  makes the two lanes agree. Resolve `hp = 0xFFFF`.

Consequence to state, because it changes a value: the `else` branch (no health service) sets
`es.hp = 0` as "unknown". A dead body with an unreadable Life now reports `hp = 0xFFFF` rather than
`0`. That is correct for a death sentinel and no reader uses `hp` as a life value on a body it
believes dead.

> **AMENDED 2026-11-09 — the premise below is wrong; do not cite it.** Superseded text, kept as
> history: *"`ApplyGuards`'s Life min-clamp (C1) must be re-read to confirm it treats `0xFFFF` as
> "dead", not as "a very large Life to clamp against" (§7 P4)."*
>
> Verified from the tree (`ops/evidence/static-closures-p2-p6.md` §2): **`ApplyGuards` writes no
> Life at all** — `Select-String "Life"` over `:5181-5530` returns two comments (`:5391`, `:5529`)
> and no assignment. There is no "C1 min-clamp" in `ApplyGuards`. The clamp the sentence referred to
> lives in `ApplyRelayedHealth` (`:5137-5180`), called from `ApplyGuards` at `:5365`, and it is a
> **max** clamp: `const int maxLife = (int)*(int16_t*)(svc + 0x5E); ... if (want > maxLife) want =
> maxLife;`. A `0xFFFF` **never reaches it**: `const int relayed = (int)(int16_t)es.hp; // 0xFFFF ->
> -1` and the very next branch `if (relayed < 0) { ... death lane ... }` returns first. Every
> comparison on the Life value is **signed `int`** (`relayed < 0`, `cur < 0` on
> `(int)*(int16_t*)(svc+0x5C)`, `want > maxLife`, `want <= 0`). So S1 is **safe as specified** — the
> `0xFFFF` sentinel is a death value here, never "a very large Life". P4 is `CLOSED (static)`.

Log the disagreement, deduped per entity like the existing `[Cap]` line:
**NEW** `[Cap] ent=%08X death-cross-check hp=%u dead=%u corrected=1`.

### 4.2 Decode side — `DecodeEntityPacket`

After the field loop has assembled `e` from the shadow seed plus the fields present in this record,
and **before** `sh->st = e`, apply:

```cpp
// C2: a snapshot record may not present two answers. Only records that actually carried one of the
// two death fields are normalised - an untouched shadow value must not ratchet.
if ((mask & (EF_DEAD | EF_HP)) && (e.dead || e.hp == 0xFFFFu)) { e.dead = 1; e.hp = 0xFFFFu; }
```

and let the existing `if (sh) sh->st = e;` write the normalised value back, so the receiver's shadow
agrees with what the apply path will see. Because the writeback is also what a *later* delta is
compared against, this keeps a sender-side inconsistency from being re-amplified.

Only records carrying `EF_DEAD` or `EF_HP` are touched — deliberate. A record that carries neither
must keep the shadow's existing `dead`, or a shadow of `1` would be re-derived as dead forever, and a
delta that legitimately omits `dead` could never be trusted.

**Kill-lane records are exempt.** `KIND_KILL` and `KIND_VANISH` entries are *spikes*: `hp` is their
payload and `dead` is unused (I1: `kind == KIND_KILL && hp == 0xFFFF`, one entry per packet). Applying
the cross-check to them would be harmless but meaningless, and it would blur I1. Gate the rule on
`kind` not being a kill kind.

Effect on the two lanes: after S1 + S3, a lost `EF_HP` no longer matters (the receiver derives the
sentinel from `dead`), and a lost `EF_DEAD` is covered by §2. `hp` may therefore stay change-only,
and §5's "every latched field has the same 65-packet hole" no longer includes the death fact twice.

---

## 5. Per-symbol change list, in build-green order

Each step compiles and runs alone; each is revertable alone; each has a log fingerprint. Steps S1–S5
change no wire layout. **S6 is the proto bump.**

| # | Symbol(s) | Change | Why it is safe alone | Proof it worked (log) |
|---|---|---|---|---|
| **S1** | `EmitGuardEntity` | §4.1 normalisation + `packedDeadOnce` set when `es.dead == 1` (claim table below, S7, consumes it) | pure local normalisation; no wire change | **NEW** `[Cap] ent=… death-cross-check hp=… dead=… corrected=1` appears only on disagreement; the existing `[Cap] ent=… dead=1 … captured into the snapshot` count is unchanged |
| **S2** | `EncodeEntityPacket`, `SelfTestWire` | §2.1 `|| e.dead != 0u`; §2.4 oracle amendment (re-fixture + 2 new assertions + `g_wireRecs` expectations) **in the same commit** or the wire selftest goes red | repeated `EF_DEAD` is idempotent for an old peer; no layout change | receiver-side counter **NEW** `[Wire] dead-repeat objId=%llu n=%u` climbing on consecutive snapshots for one corpse; `SelfTestWire` green with the new three-pass fixture |
| **S3** | `DecodeEntityPacket` | §4.2 decode normalisation + shadow writeback, kill kinds exempt | only fires on inconsistent records; converges, cannot fire on a healthy sender | no log needed — assert via S2's fixture (third pass = resurrection, `EF_DEAD` set, decoded `dead == 0`) |
| **S4** | `ApplyGuards` snapshot lane, `GktMarkPushed`, `DeathAppliedRecently`, `GuestKillMirrorEntity` | §3.2 reorder + §3.3 `settled` + §3.4 retry/escalation; `applied=%d` → `applied=%d retry=%d` | strictly narrows a latch; worst case is now a retry instead of a permanent skip | `[Mirror] snapshot death objId=… applied=0 retry=1` **then** `applied=1` for the same objId; **zero** `applied=0` lines without `retry=`; **zero** `applied=1` twice for one objId |
| **S5** | `ApplyPeerHealth` guest branch, `MarkMirrorKilledLocally` | §3.5: move `MarkMirrorKilledLocally` into the terminal branch; ungate the engine call | same argument as S4 | `[Mirror] dead ent=… left in place` and the drive tick keep running for a merely-claimed body |
| **S6** | `EntityState.kind` values, `Net` peel (`net.cpp` receive), `ProcessKillEvents`, `SendHealthEvent`, `PushHostDeath`, `GuestPushDeath`, **`NET_PROTO_VER`** | add `KIND_VANISH = 5`; kind 3 → claim, kind 5 → terminal; peel **both** kinds out of the snapshot slot (`hadNonKill` must not be set by either); dispatch on kind | see §5.1 — this is the only step that cannot be mixed-build | **NEW** `[Death] claim objId=… ent=… src=kind3`, `[Death] vanish applied objId=… ent=…`; existing `[Kill] push health event … life=65535 -> peer` still exactly once per death |
| **S7** | host `CaptureGuards`/vanish watch, `EmitGuardEntity`, `SendHealthEvent`, new `s_vanishedIds` | DeathClaim table + §1.6 promotion (`vanishSent`, `packedDeadOnce`), round-robin eviction 256 (I3) | additive; without S10 the promotion is a one-shot, which is still strictly better than today | **NEW** `[Death] vanish promote objId=… ent=… afterPacks=%u`, exactly one per death, `afterPacks >= 1` for class C and `== 0` for class V |
| **S8** | new death-state table; `GktAlreadyPushed` / `MarkMirrorKilledLocally` / `DeathAppliedRecently` consumers | §1.3 machine keyed `(objId, ent)`; `CLAIMED` inert; rebind → `ALIVE`; address-keyed fallback unchanged and never promotable | the table *is* the gate the tombstones approximated; behaviour is a subset | **NEW** `[Death] claim …` / `[Death] reset objId=… old=… new=…`; existing `reason=tombstone` skip line for every duplicate |
| **S9** | comments + log literals | `:2904-2905` ("usually never produced") → the class split; `:4707-4712` add the vanish exception; `:4575-4580` "repeated at SnapshotHz" is now true but for a *different* reason (the level rule, not the delta); `[Mirror] … host reports DEAD (es.dead=1, from ai+0x8C)` → `… (es.dead=1, from health flags\|is-alive)` per `dead-flag-truth.md` §5 | comments; the one literal change is oracle-affecting and gets its own commit | grep: zero occurrences of `from ai+0x8C`; the `:4630` assertion in `kill-relay-and-combat-aliases.md` §A.5 updated in the same commit |
| **S10** | `net.cpp` epoch block, host vanish ring, `ProcessKillEvents` dup path | re-announce the vanish set on the epoch boundary (`SN_VANISH_BURST = 16` records/tick, round-robin, retire after 2 epochs) so the loss case is independent of corpse lifetime | idempotent by S8's tombstone; bounded by 256 | **NEW** `[Death] vanish retire objId=… ageEpochs=%u`; duplicate `vanish applied` never exceeds one per objId |

Ordering rationale: **S1 before S2** so the encoder never repeats a self-contradictory record.
**S2 before S3** so the decode cross-check has a sender that cannot produce the inconsistent case
(the check then only ever fires on old peers). **S4 before S5** so the more important lane (the
snapshot owner) is fixed first and each step is independently bisectable. **S6 before S7/S8** because
the claim/vanish vocabulary must exist before anything emits it. **S10 after S8** because the
re-announcement relies on the tombstone to stay idempotent. **S9 last** because it is the only step
that changes a log literal an oracle may be matching.

Steps that must be in the **same commit** or the build/CI goes red:

- S2 + its `SelfTestWire` amendment.
- S9's literal change + every oracle that matches `from ai+0x8C`.
- S6 + the `NET_PROTO_VER` bump + the peel test (a half-done peel writes kind 5 into the snapshot
  slot and `ApplyGuards` sees a `kind == 5` record it cannot drive).

### 5.1 Proto bump: **yes**, at S6 only

`NET_PROTO_VER` 10 → 11 in `netstate.h`. Enforced by the existing proto check on **both** lanes —
`h.protoVer != NET_PROTO_VER` in the entity decode (`DecodeEntityPacket`, and again in the per-chunk
decode), and `playerOk = playerPkt && peerProto == NET_PROTO_VER` on the player lane, which gates the
store, counts `g_rxProtoMismatch` and logs one `[Net] … packet REJECTED protoVer=…` line per process.
There is no length check that would catch a semantic change; the version is the only switch for it.
(Corrected against HEAD `172a078` — see `ops/evidence/ledger-claim-verification.md` §1.)

Why a bump is required even though **no struct size changes**:

- `kind` is an existing wire field and stays 1 byte — the *layout* is untouched, so no size oracle
  moves (`EntityState` 52 B, `sizeof(EntityPacket)` 6672, `ENTITY_WIRE_RECORD_MAX` 62 all stand — corrected
  2026-11-08 for proto 11; the pre-11 figures were 56 B / 7184 / 66).
- But the **meaning** of `kind == 3` changes from *terminal* to *non-terminal*, and `kind == 5` is new.
  A proto-10 peer fails **loudly** in the kind-5 direction: `DecodeEntityPacket` rejects any kind
  outside `{EK_SHIP, EK_GUARD, EK_KILL}` with `DEC_KIND` (net.cpp:358) **before** the record can reach
  any apply path, logs `[Net] entity packet REJECTED: kind outside {1 ship, 2 guard, 3 kill}`
  (net.cpp:459, once per process) and counts the drop in `g_rxRejects` (net.cpp:530-533).
  `ProcessKillEvents` never sees it, so the mechanism is not a silent filter skip. The **outcome is
  unchanged**: the vanish is not applied and the corpse stands — the original bug, reintroduced. But it
  is *reported*, so it presents as "my peer rejects my packets", not as an unexplained desync.
- The **silent** half is the kind-3 half: a proto-10 peer terminates on a claim (today's behaviour, so
  no visible error, but the ownership contract is violated on exactly the bodies that need it), with
  nothing on the wire able to distinguish the two meanings.
- The bump is the only switch that turns that silence into a refusal, and the documented rule is
  already "both peers MUST run the same build" (`netstate.h`, quoted in
  `kill-relay-and-combat-aliases.md` §B.5).

**Why the bump rests on semantics, not detectability.** The compact entity record is
`key, kind, idKind, mask, wireId` followed only by the masked fields (`netstate.h:166-167`); it has
**no sub-kind byte, no event-type and no flags byte**, so `kind` is the only field that says what a
record means. `hp == 0xFFFF` is a *convention, not a contract*: `hp` is a delta field sent only when it
differs from the sender's shadow (net.cpp:204, `EF_HP = 1u << 4`), so it can be absent from a record
entirely. Two byte-identical kind-3 records are therefore indistinguishable to any decoder — which is
why PROTO 12 (the assignment in `ops/PROTOCOL-LEDGER.md` §3.3) is justified by the **semantic** change
alone, and cannot be justified by detectability of any kind.

S1–S5 and S7–S10 are delivered **inside** the bumped protocol; they do not themselves require it.
If the team decides a bump is unacceptable, the only consistent alternative is to keep `KIND_KILL`
terminal for both classes (status quo D in `dead-flag-repetition.md` §4) and withdraw the C2
single-owner goal — say so in the commit message rather than shipping a silent mixed-build failure.

---

## 6. Acceptance oracle

Everything below is a **log equality over N kills**, on two instances, with the counts taken at
quiescence (no kill for ≥ 2 epochs). No human judgement.

### 6.1 Definitions

For a session with
**N_C** = kills whose victim leaves a corpse, **N_V** = kills whose victim vanishes,
**N = N_C + N_V**, and (from §1.5) **N_G** = kills the guest's own engine performed first
(the `[GKT] guest death detected` path):

| Counter | Source line | Expected |
|---|---|---|
| `C_push` | `[Kill] push health event objId=<id> life=65535 -> peer` (host) | `== N` (claim, both classes) |
| `C_cap` | `[Cap] ent=<addr> dead=1 ai=<addr> (captured into the snapshot)` | `>= N_C` (deduped per pointer, so `>=`, not `==`) |
| `C_promote` | **NEW** `[Death] vanish promote objId=<id> ent=<addr> afterPacks=<p>` | `== N`, with `p >= 1` for the `N_C` corpse deaths and `p == 0` for the `N_V` vanish deaths |
| `C_claim` | **NEW** `[Death] claim objId=<id> ent=<addr> src=kind3` (guest) | `== N` |
| `C_snap` | `[Mirror] snapshot death objId=<id> ent=<addr> applied=1 retry=0` (guest) | `== N_C` |
| `C_vanish` | **NEW** `[Death] vanish applied objId=<id> ent=<addr>` (guest) | `== N_V` |
| `C_engine` | `[Mirror] dead ent=<addr> -> KillGuardEntity applied=1 (GuestKillMirror=1)` | `== N` |
| `C_retry` | `[Mirror] snapshot death … applied=0 retry=1` | `>= 0`, informational — **never** required |
| `C_applied0` | `[Mirror] snapshot death … applied=0` **without** `retry=` | `== 0` |
| `C_already` | `[Mirror] dead ent=<addr> skipped reason=already-dead life=65535` | `== N_G` |
| `C_unres` | `[Kill] event objId=<id> unresolved (no soldier within 4m)` and `[Kill] objId=<id> -> stale ent=<addr>, binding dropped` | `== 0` |
| `C_noobj` | `[GKT] push SKIPPED objId=… reason=no-objId-at-detection` (and `no-entity`) | `== 0` |
| `C_unresolved` | **NEW** `[Death] unresolved objId=… attempts=… reason=…` | `== 0` |

### 6.2 The equalities that must hold

For **every** `objId` in the session, exactly one of these is true, and it is the one its class
predicts:

```
per objId:
  C_snap(objId) + C_vanish(objId) == 1                       (exactly one terminal transition)
  C_claim(objId) == 1                                        (exactly one claim)
  C_engine(objId) == 1                                       (exactly one engine death)
  C_promote(objId) == 1                                      (exactly one promotion)

whole session:
  C_engine == N                                              (no death missed, none doubled)
  C_applied0 == 0                                            (the latch cannot fire)
  C_claim == C_engine == C_promote == N
  C_snap == N_C  and  C_vanish == N_V                        (class split exactly as intended)
  C_unres == C_noobj == C_unresolved == 0
  distinct objIds in terminal lines == N                     (no objId counted twice)
```

The two strongest single assertions, and the two that would have caught every historical failure in
`kill-relay-and-combat-aliases.md` §A.5: **`C_applied0 == 0`** (the latch) and
**`distinct objIds in terminal lines == N`** (a death lost, or a death counted twice, both break it).
`C_already == N_G` is the one equality that pins the guest-originated case, and it is the reason the
`already-dead` line is allowed to appear at all.

Bound the timing, not the count: `Net::GetKillEntities` drains at most 16 entries per tick, and the
snapshot runs on the throttled `EntitySyncTick`, so allow a lag of ≤ 2 epochs before evaluating, and
never require same-tick delivery. *(Amended 2026-11-09: the old gloss "≈ 130 snapshots" is
superseded — an epoch is **65 datagrams of any kind**, not 65 snapshots (`net.cpp:196-204`), so a
kill burst advances it early and the two are not interchangeable; `CLAIM_EPOCH_SNAPSHOTS = 64` is a
received-snapshot counter, not the wire epoch. Bound the oracle in **epochs as reported by
`g_txEpoch`**, and if a wall-clock bound is wanted, derive it from `perf-budget.md`'s measured
`min(fps/6, SnapshotHz)` rate.)*

### 6.3 The loss case (explicit, and where the design is load-bearing)

Sequence: kill `N_C − 1` guards normally, then **break the connection** (drop the link; do not
restart either process), then kill the last guard `G`, wait `1 epoch`, reconnect, wait to quiescence.

PASS iff, for `G` alone:

```
C_snap(G) + C_vanish(G) == 1      and the line's timestamp is AFTER the reconnect
C_engine(G) == 1
C_claim(G) <= 1
C_applied0(G) == 0
```

and the session totals are still `C_engine == N`.

Two mechanisms make this pass and both are required:

- `G`'s corpse is still enumerated at reconnect → the **very next** snapshot after reconnect carries
  `EF_DEAD = 1` (§2.1: the bit is a level, so it is in the first packet, not 65 packets later).
- `G`'s corpse was cleaned up during the outage → the host's promotion (S7) already emitted
  `KIND_VANISH`, and the **epoch re-announcement** (S10, ≤ 2 epochs of retention) delivers it after
  reconnect.

This is why S10 is in the implementation rather than deferred: without it the second branch depends on
an unmeasured constant (ragdoll lifetime, U-new-1/P3), and an oracle that depends on an unmeasured
constant is not an oracle. **The outage is bounded at 1 epoch** — see §7 R3 for the unbounded case,
which is a stated limitation, not a pass.

Negative run (must fail loudly, so the oracle is known to be live): set `EF_DEAD` repetition back to
delta-only (`S2` reverted) *and* keep S10 — the loss case must then still pass via the promotion. Then
revert S10 too — the loss case must fail. A design whose oracle cannot be made to fail is not being
measured.

### 6.4 What must **not** be used as evidence

- `[Cap] ent=… dead=1` alone: it is deduped per entity pointer, so it proves one pack per body, not a
  run of them (`dead-flag-truth.md` §1). The repetition proof is the **receiver's** `[Wire] dead-repeat`
  counter (S2), not the sender's deduped line.
- "the mirror is dead in game" — visual inspection is the weakest oracle and is not part of the
  equality set.

---

## 7. UNPROVEN

Not established in this session. Do not cite as fact, and do not let an implementation step silently
assume any of them.

- **P1 (load-bearing for S4). The return contract of `GuestKillMirrorEntity`.** §3.3 requires its
  return value to separate "refused — identity unprovable / no behaviour component" from "settled —
  already dead by the engine". The two log lines exist
  (`-> KillGuardEntity applied=0 (GuestKillMirror=…)` and `skipped reason=already-dead life=%u`) but
  the **boolean** was not read. If it does not separate them, S4 needs a tri-state return or an
  out-param first. Read this before writing S4.
- **P2. Whether a corpse is packed on every capture pass.** `[Cap]` is deduped per entity pointer, so
  the log proves one pack, not a run (`dead-flag-truth.md` U-new-1). §2 and §6.3 both assume the
  corpse is captured on consecutive passes; the unmeasured quantity is the ragdoll lifetime
  (U-new-1/P3), not the capture behaviour.
- **P3. The actual snapshot rate.** 65 encode calls at 20 Hz ≈ 3.25 s, at the `EntitySyncTick`
  ~10 Hz ≈ 6.5 s (`dead-flag-repetition.md` P1, `kill-relay-and-combat-aliases.md` U8). Every
  bounded-lag figure in §6 is expressed in *snapshots*, deliberately, so the oracle does not depend
  on this. The **byte cost** in §2.2 does.
- **P4. ~~`ApplyGuards`'s Life min-clamp on a `0xFFFF` sentinel.~~ RESOLVED 2026-11-09 —
  `CLOSED (static)`; the premise was wrong.** *Superseded text, kept as history:* "§4.1 makes a dead
  body's `es.hp` `0xFFFF` even when its Life was unreadable (`es.hp = 0` today). Whether the min-clamp
  (C1) treats `0xFFFF` as "dead" or as "a very large Life to clamp against" was not re-read. If the
  latter, S1 is not safe to ship before that path is checked."
  Verified (`static-closures-p2-p6.md` §2): `ApplyGuards` **writes no Life at all** (`Select-String
  "Life"` over `:5181-5530` → two comments, `:5391`/`:5529`, no assignment), so there is no min-clamp
  in it. The clamp is a **max** clamp in `ApplyRelayedHealth` (`:5137-5180`, called at `:5365`); a
  `0xFFFF` is converted to `-1` by `const int relayed = (int)(int16_t)es.hp; // 0xFFFF -> -1` and the
  next branch `if (relayed < 0)` takes the death lane and returns **before** any clamp. All Life
  comparisons are signed `int`. **S1 is safe to ship as specified**; see the amendment under §4.1.
- **P5. ~~That a kill datagram advances `g_txSinceReset`.~~ RESOLVED 2026-11-09 — `CLOSED (static)`;
  it does, and the assumption was false as written.** *Superseded text:* "S10 schedules the
  re-announcement against the host's epoch boundary; if kill datagrams do not go through
  `EncodeEntityPacket`, the boundary is reached only by snapshots (which is what S10 assumes) — but
  this was not traced."
  Verified (`static-closures-p2-p6.md` §3): `++g_txSinceReset` is at the top of `EncodeEntityPacket`
  (`net.cpp:196-204`) — the only encoder — and `GuestPushDeath` sends `kind = KIND_KILL` through
  `Net::SendEntities` (`phase1.cpp:4782-4808`). The boundary is therefore **65 datagrams of any
  kind**, and the shadow `memset` means a **full-record snapshot follows any kill burst**. See
  §2.2.1: corpses are re-baselined promptly (good for reliability), but `g_txEpoch` is a
  datagram-traffic clock and **must not** be used as "time since last corpse send".
- **P6. ~~The capture-gate cost of the promotion scan.~~ RESOLVED 2026-11-09 — `CLOSED (static)`
  for the cost; the constraint is now normative.** *Superseded text:* "§1.6 walks the claim table
  once per `CaptureGuards` pass. Whether the capture pass has budget for that at 256 claims was not
  measured against `perf-budget.md`."
  Measured *(derived)*: as a membership test against `sel[]`/`usedEnt[]` it is 256 × (1 compare + 1
  flag) ≈ **10³ scalar ops, < 1 µs** — negligible, and exactly at `perf-budget.md` §A.4 rule 5's
  256-entry ceiling. Re-running the capture gate per claim would be 256 × ≤96 ≈ **24.6 k pointer
  derefs**, ≈ the whole entity walk at N=250 (`250 × 98 = 24.5 k`) — **forbidden** by §1.6's hard
  constraint.
- **P7. Corpus of case (b) and (c) kills.** No captured run shows a host snapshot carrying `dead=1`
  for a body the **guest** killed (`dead-flag-truth.md` U-new-6), nor a drowning/falling death
  (`U-new-7`). N_V in the oracle can only be produced for the assassination class that was observed
  (`dead-flag-truth.md` §3 (a′)).
- **P8. That no reader depends on the record omission of a dead body.** §2.1 stops omitting records
  for corpses. `ApplyGuards`'s per-entry loop obviously benefits, but any selection/page logic that
  counted "records received" as "bodies present" would change meaning. Not audited.
- **P9. `0x133F550`'s body** (`dead-flag-truth.md` U-new-4) — quoted from a comment, not opened. The
  capture predicate's second term is therefore "as documented", not "as verified"; the first term
  (bit `0x01000000`) *is* verified by the `[KF]` transition `00000004 → 01000004`.

### Known limitations of this design (not defects to fix later, limits to accept or fund)

- **R1. A body with no host `objId` has no death channel at all.** `PushHostDeath` refuses it, and
  `GuestKillMirrorEntity` refuses `viaGuestObj == false` (I10, correctly — a proximity kill is worse).
  The oracle asserts this count is zero; the fix is host-side objId assignment at capture, out of
  scope for C2.
- **R2. `CLAIMED` presents nothing.** `authority-model.md` §C2's "start the presentation early" is
  deliberately not implemented (§1.3). Do not re-add a presentation call into `CLAIMED` without
  moving the drive-tick exclusion with it.
- **R3. Outages longer than the vanish retention window (~2 epochs).** A class-V death whose victim
  vanished during a longer disconnect is unrecoverable: there is no snapshot entry and no ack channel,
  so the ring has retired the objId. Recovering it needs a session-generation handshake (a level
  carried on connect), which is a bigger change than C2 and belongs with RULE 6 / world identity.
- **R4. The alternative to R3's machinery, considered and not chosen.** A per-packet "known-dead
  objId list" in `EntityWireHeader` would be a true level for the vanish class — loss-proof by the
  same epoch mechanism, no ring, no retirement, no re-announcement. It costs a fixed +64 B per packet
  at 8 entries, adds a second death vocabulary on the wire, and makes the header (not `KIND_VANISH`)
  the owner of the vanish class, which contradicts the class split the evidence established. Recorded
  so the choice is visible: if R3 proves unacceptable in play, this is the change to make, at proto
  12.

---

## 8. Summary of what changes, in one table

| Concern | Before | After |
|---|---|---|
| Who owns a corpse-class death | `es.dead` in name; `KIND_KILL` still terminates | `EF_DEAD` is the only terminator; `KIND_KILL` is a claim |
| Who owns a vanish-class death | `KIND_KILL`, undocumented as an owner | `KIND_VANISH` (kind 5), explicitly terminal |
| Arrival order | a kind-3 datagram could pre-empt and latch the snapshot lane | `ALIVE → CLAIMED → DEAD`; claims are inert |
| Delivery of a corpse death | up to 65 snapshots (epoch), lost if the corpse leaves first | every snapshot, plus a terminal promotion at end-of-corpse |
| `applied=0` | permanent dead-on-paper latch | retry with an attempt counter; `applied=0` without `retry=` is a bug |
| `dead` vs `hp == 0xFFFF` | independent, unsynchronised | one value: normalised on capture, normalised on decode, `hp` derived |
| Wire | proto 10 | proto 11 (kind-5 semantics; layout unchanged) |
| Failure mode of an undelivered death | body frozen, undriven, still alive | body keeps living and keeps being driven |
