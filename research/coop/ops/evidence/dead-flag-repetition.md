# Is `EF_DEAD` repeated every snapshot, or only when it changes? (settles U-new-2 from `dead-flag-truth.md`)

Status: static investigation of the entity encoder + decoder. No code changed, no game, no IDA.
Rev 2026-11-08.

Sources read **in this session**:

| Source | What was read |
|---|---|
| `ref/AC4Coop/src/net.cpp` | `:100-339` — shadow tables, `EncodeEntityPacket` (`:138-231`), wire selftest (`:259-291`), `DecodeEntityPacket` (`:293-339`) |
| `ref/AC4Coop/src/net.cpp` | targeted `Select-String` for `EPOCH_PACKETS`, `g_remoteEntities =`, `epoch`, `keyframe`, `forceFull`, `resend` across `net.cpp` + `phase1.cpp` |
| `ops/evidence/dead-flag-truth.md` | in full (capture predicate for `es.dead`) |
| `ops/evidence/kill-relay-and-combat-aliases.md` | in full (C2 gap table, lanes) |
| `ops/evidence/wire-audit.md` | in full (mask bits, record layout, receive path) |

Line numbers are from **this** revision of `net.cpp`. The `phase1.cpp` quotes below are taken from
`dead-flag-truth.md` §1 and `kill-relay-and-combat-aliases.md` §A.1.3, not re-read here.

---

## 0. Short answer

**`EF_DEAD` is delta-only.** It is set **iff `e.dead != sh->st.dead`** — the sender's shadow copy of
the last *sent* value (`net.cpp:176`). It is **not** repeated every snapshot, and it is not even
"first N packets then delta".

There is exactly **one** periodic full-state mechanism on the entity lane: a symmetric **epoch
re-baseline every 65 encode calls** (`EPOCH_PACKETS = 64`, `net.cpp:108-109`, applied at `:142-146`),
which zeroes the sender shadow (so every field whose value is non-zero re-sends) *and* makes the
receiver zero its own shadow on the same epoch (`:304-307`). That is the "self-heal bound after a
lost delta packet (~3 s)" the comment names.

Consequences, precisely:

- A lost datagram carrying the death is **not** permanently lost **while the corpse is still
  enumerated**, because the epoch re-baseline re-sends `dead=1` at the next epoch boundary — bounded
  at 65 encode calls, not at one snapshot.
- It **is** permanently lost if the body stops being captured (ragdoll removed / never enumerated)
  before the next epoch boundary. That is exactly the vanish class, already owned by `KIND_KILL`.
- The apply-side claim "delta-encoded **and repeated at SnapshotHz**"
  (`phase1.cpp:4575-4580`, quoted in `kill-relay-and-combat-aliases.md` §A.1.3) is **false as
  written** in two independent ways: the *bit* is delta, and the *record itself* is omitted entirely
  when nothing changed (`net.cpp:180-182`).

### C2 verdict (detail in §4)

`es.dead` **cannot** be made the sole owner of the corpse class on the encoder as it stands. It is
the right *authority*, but it is not a channel with a delivery guarantee the owner role requires: its
re-assertion period is 65 snapshots and it stops the moment the body is no longer captured. To make
`es.dead` the owner, the encoder must repeat the bit while dead (one line,
`if (e.dead != sh->st.dead || e.dead) mask |= EF_DEAD;`), or `KIND_KILL` must stay the owner
(terminal-capable), which is today's behaviour.

---

## 1. The encoder: how a mask bit is decided

### 1.1 The shadow is "last value **sent**", not "last value seen"

`net.cpp:100-103`:

```cpp
    struct ShadowSlot { uint64_t id; EntityState st; };
    static const int SHADOW_SLOTS = 4096;
    ShadowSlot g_txShadow[SHADOW_SLOTS];
    ShadowSlot g_rxShadow[SHADOW_SLOTS];
```

The sender-side table keeps the *sent* value, stated at `net.cpp:162-164`:

```cpp
                // Quantised delta: position/quaternion only go on the wire when they moved enough to be
                // visible. The shadow keeps the SENT value, so small movements accumulate rather than
                // being lost. 5 cm / ~0.3 deg.
```

and installed at `net.cpp:212-222` (only the fields that were actually written are copied back):

```cpp
            if (sh) {
                sh->st.key = e.key; sh->st.kind = e.kind; sh->st.objId = e.objId;
                if (mask & EF_POS)    std::memcpy(sh->st.pos,  e.pos,  sizeof(e.pos));
                if (mask & EF_QUAT)   std::memcpy(sh->st.quat, e.quat, sizeof(e.quat));
                if (mask & EF_ACTION) sh->st.actionAlias = e.actionAlias;
                if (mask & EF_HULLHP) sh->st.hullHP = e.hullHP;
                if (mask & EF_HP)     sh->st.hp = e.hp;
                if (mask & EF_ARCH)   sh->st.arch = e.arch;
                if (mask & EF_DEAD)   sh->st.dead = e.dead;
                if (mask & EF_STAGE)  sh->st.stage = e.stage;
            }
```

### 1.2 The mask itself — one comparison per field, dead included

`net.cpp:158-179`, verbatim:

```cpp
            uint16_t mask = 0;
            if (!sh) {
                mask = (uint16_t)(EF_ALL & ~EF_OBJID);   // table saturated: send everything
            } else {
                // Quantised delta: position/quaternion only go on the wire when they moved enough to be
                // visible. The shadow keeps the SENT value, so small movements accumulate rather than
                // being lost. 5 cm / ~0.3 deg.
                const float dx = e.pos[0] - sh->st.pos[0];
                const float dy = e.pos[1] - sh->st.pos[1];
                const float dz = e.pos[2] - sh->st.pos[2];
                if (dx * dx + dy * dy + dz * dz > 0.0025f) mask |= EF_POS;
                float dq = 0.0f;
                for (int q = 0; q < 4; ++q) { float d = e.quat[q] - sh->st.quat[q]; dq += (d < 0.0f ? -d : d); }
                if (dq > 0.005f) mask |= EF_QUAT;
                if (e.actionAlias != sh->st.actionAlias) mask |= EF_ACTION;
                if (e.hullHP      != sh->st.hullHP)      mask |= EF_HULLHP;
                if (e.hp          != sh->st.hp)          mask |= EF_HP;
                if (e.arch        != sh->st.arch)        mask |= EF_ARCH;
                if (e.dead        != sh->st.dead)        mask |= EF_DEAD;
                if (e.stage       != sh->st.stage)       mask |= EF_STAGE;
                // objId is carried by the record identity, never by a field bit.
            }
```

**The dead bit is `net.cpp:176`.** No "always", no "first N packets", no per-field resend counter, no
keyframe flag. There are only two non-delta paths:

| Non-delta path | Condition | Effect on `EF_DEAD` |
|---|---|---|
| Shadow-table saturation / first sight of this id | `!sh` → `mask = EF_ALL & ~EF_OBJID` (`:159-160`) | bit set — **but** this fires only when the id has never been sent *in this epoch*, because an existing slot is found by `ShadowFind(..., true)` (`:157`) |
| Epoch re-baseline | `net.cpp:142-146` | shadow zeroed ⇒ `e.dead != 0` ⇒ bit set for every dead body |

### 1.3 The record is omitted entirely when nothing changed

`net.cpp:180-182`:

```cpp
            // Nothing changed since the last packet: omit the record entirely (0 bytes instead of a
            // 16-byte stub). Absence is safe - ApplyGuards/ApplyShips only drive what is present.
            if (mask == 0) continue;
```

The file's own selftest asserts this behaviour (`net.cpp:278-281`):

```cpp
        // Second pass: nothing changed, so every entity must be omitted (header only).
        const size_t n2 = EncodeEntityPacket(a, buf, sizeof(buf));
        EntityPacket c{};
        bool ok2 = (n2 == sizeof(EntityWireHeader)) && DecodeEntityPacket(buf, n2, c) && c.count == 0;
```

**This is stronger than "the bit is delta".** A static corpse produces **no record at all**: not a
record with `EF_DEAD` clear, but *no entry in `EntityPacket.ents[]`* — so the apply path is not even
given an `EntityState` for it on that tick.

### 1.4 The one periodic re-baseline: the epoch

`net.cpp:104-109`:

```cpp
    uint8_t    g_txBuf[16384];
    uint32_t   g_txEpoch = 1;
    uint32_t   g_txSinceReset = 0;
    uint32_t   g_rxEpoch = 1;
    static const uint32_t EPOCH_PACKETS = 64;    // both sides drop their shadow this often; also the
                                                 // self-heal bound after a lost delta packet (~3 s)
```

`net.cpp:140-146`:

```cpp
        // Symmetric epoch reset: the receiver drops its base when it sees a new epoch, so the two
        // tables can never drift apart.
        if (++g_txSinceReset > EPOCH_PACKETS) {
            std::memset(g_txShadow, 0, sizeof(g_txShadow));
            g_txSinceReset = 0;
            ++g_txEpoch;
        }
```

Note the exact predicate: `++g_txSinceReset > 64` resets on the **65th** encode call after the
previous reset, i.e. the epoch period is 65 packets, not 64. Sender epoch is written into every
datagram (`:148`).

Receiver side, `net.cpp:303-307`:

```cpp
        // Same epoch rule as the sender: a new epoch means the base is gone on both sides.
        if (h.epoch != g_rxEpoch) {
            std::memset(g_rxShadow, 0, sizeof(g_rxShadow));
            g_rxEpoch = h.epoch;
        }
```

So the re-baseline is symmetric: both ends drop their table; the sender then emits every field that
differs from *zero*, and the receiver reconstructs from zero. A corpse re-emits `EF_DEAD` at that
point (`1 != 0`), **provided it is still in the capture set on that tick.**

No other full-state mechanism exists. The `Select-String` sweep for `keyframe|forceFull|resend|
full snapshot|epoch` over `net.cpp` **and** `phase1.cpp` returned only: the epoch block itself, the
three selftest resets, the ship-physics `keyframed` remarks at `phase1.cpp:1754/1803/1994/2004`
(unrelated — rigid-body motion type), and `g_remoteEntities =` at `net.cpp:454`.

---

## 2. The decoder: absent bit = "keep the receiver's shadow", absent record = "not there at all"

`net.cpp:323-337`:

```cpp
            EntityState e{};
            e.key = key; e.kind = kind; e._pad = 0;
            e.objId = (idKind == 0) ? wireId : 0;
            ShadowSlot* sh = ShadowFind(g_rxShadow, ShadowId(kind, key, e.objId), true);
            if (sh) e = sh->st, e.key = key, e.kind = kind, e._pad = 0, e.objId = (idKind == 0) ? wireId : 0;
            if (mask & EF_POS)    { if (o + 12 > len) return fail(DEC_TRUNC); std::memcpy(e.pos, in + o, 12); o += 12; }
            if (mask & EF_QUAT)   { if (o + 16 > len) return fail(DEC_TRUNC); std::memcpy(e.quat, in + o, 16); o += 16; }
            if (mask & EF_ACTION) { if (o + 4 > len) return fail(DEC_TRUNC); std::memcpy(&e.actionAlias, in + o, 4); o += 4; }
            if (mask & EF_HULLHP) { if (o + 4 > len) return fail(DEC_TRUNC); std::memcpy(&e.hullHP, in + o, 4); o += 4; }
            if (mask & EF_HP)     { if (o + 2 > len) return fail(DEC_TRUNC); std::memcpy(&e.hp, in + o, 2); o += 2; }
            if (mask & EF_ARCH)   { if (o + 2 > len) return fail(DEC_TRUNC); std::memcpy(&e.arch, in + o, 2); o += 2; }
            if (mask & EF_DEAD)   { if (o + 1 > len) return fail(DEC_TRUNC); e.dead = in[o++]; }
            if (mask & EF_STAGE)  { if (o + 1 > len) return fail(DEC_TRUNC); e.stage = in[o++]; }
            if (sh) sh->st = e;
            out.ents[out.count++] = e;
```

Three distinct semantics, all relevant:

1. **Absent bit inside a present record** = *keep the receiver's shadow value* (`:327` pre-seeds `e`
   from `sh->st`). If this id was never seen, the seed is a zeroed `EntityState` (`ShadowFind`
   memsets on create, `:131`), so absent bit = **0**, not "unchanged".
2. **Present bit** = overwrite from the wire (`:328-335`).
3. **Absent record** = the entity does not appear in `out.ents[]` at all. `DecodeEntityPacket`
   appends only per decoded record (`:337`), and the receive path publishes the packet wholesale —
   `net.cpp:454` `g_remoteEntities = decoded; g_haveEntities = true;`, described at `net.cpp:30` as
   "`g_remoteEntities` is last-writer-wins: `g_remoteEntities = decoded` below overwrites whatever the
   …". So the snapshot slot contains **only the delta subset from that datagram**.

Point 3 is what makes the delta model lossy in a way "absent bit = keep previous" alone would not be:
the apply path is not handed a repeated level for an unchanged corpse, so `if (es.dead …)` in
`ApplyGuards` (`phase1.cpp:4585`, quoted in `kill-relay-and-combat-aliases.md` §A.1.3) cannot re-fire
from a snapshot that does not carry that body.

---

## 3. What one lost datagram does

Transport is UDP with no retransmit (`net.cpp` has no ack/retry path), and the chunking work in
flight does not change the delta model — it changes how many records fit per datagram.

### 3.1 Lost in the middle of an epoch

1. Sender captures `dead=1`, `e.dead != sh->st.dead` ⇒ `EF_DEAD` set, record written, **shadow updated
   to 1** (`:220`) *before* the datagram is handed to `sendto` (shadow write is inside
   `EncodeEntityPacket`, which returns the buffer; send happens after).
2. Datagram is dropped. Receiver's `g_rxShadow` still says `dead=0`.
3. From the next packet on, `e.dead == sh->st.dead == 1` ⇒ **no `EF_DEAD`**, and if nothing else about
   the corpse moves, `mask == 0` ⇒ **no record at all** (`:182`). The peer's mirror stays alive.
4. At the next epoch boundary the sender zeroes its shadow and re-sends `EF_DEAD=1` for the corpse —
   **if the corpse is still in the capture set**. Receiver zeroes its shadow on the new epoch and
   installs `dead=1`.

So: **recovered, bounded by ≤ 65 encode calls**, provided the body is still enumerated.

### 3.2 Lost *on* the epoch-boundary packet (worse, and it is a base desync, not just a lost death)

The receiver resets its shadow when it first *sees* a new epoch (`:304-307`). If packet *N* is the
first packet of epoch *E+1* and it is lost:

- the receiver does not reset at *N*; it resets at *N+1*, when it finally sees `h.epoch = E+1`;
- but the sender's deltas at *N+1…* are computed against the shadow it rebuilt **at *N***;
- therefore every field the sender considered unchanged since *N* is silently dropped by the
  receiver, which has just zeroed its base.

That is a whole-state corruption that persists until the next epoch boundary (another 65 packets),
at which point both sides re-baseline again from zero. For the death bit specifically the same bound
applies: the corpse re-announces at the next boundary. **This follows directly from `:142-146` +
`:304-307`; it is not observed in a log** (see §6).

### 3.3 Lost after the corpse stops being captured

If the body leaves the capture set (vanish class, or ragdoll cleanup) before the epoch boundary, the
epoch re-baseline has nothing to re-send. The death is then **permanently lost on this lane** — the
exact failure mode `KIND_KILL` was introduced to fix. This is the same class split
`dead-flag-truth.md` §3-§4 already established, now with a time bound on the corpse class:
*the corpse class is only self-healing while the corpse is still enumerated at an epoch boundary.*

### 3.4 Effective re-assertion rate

65 encode calls. With `SnapshotHz` nominally 20 that is ≈3.25 s; with the effective
`EntitySyncTick` throttle (~10 Hz per `perf-budget.md:33`, U8 in `kill-relay-and-combat-aliases.md`)
it is ≈6.5 s. The comment's "~3 s" (`:109`) matches the 20 Hz figure. **Which rate the build actually
runs at is UNPROVEN here** (§6).

---

## 4. The C2 answer

**Question:** can `es.dead` own death for the corpse class, given the delta behaviour?

**No — not on the current encoder, if "own" means the channel that guarantees the transition arrives.**

Why, in the code's own terms:

1. `EF_DEAD` is change-only (`:176`); the *record* is change-only too (`:180-182`). The apply-side
   justification for making the snapshot the owner — "delta-encoded **and repeated at SnapshotHz**"
   (`phase1.cpp:4575-4580`) — is false on both counts. It is repeated at *epoch* rate, 65 snapshots.
2. The re-assertion is conditional on the body still being captured at the boundary. For a ragdoll
   with a short lifetime that is not guaranteed (`dead-flag-truth.md` U-new-1: corpse lifetime
   unmeasured).
3. Therefore a lost datagram can still mean "host pushed, guest never logged" for up to 3–6.5 s, or
   permanently if the corpse is gone by the boundary. That is precisely the symptom `KIND_KILL`
   exists to remove.

**What must change — pick one, and only one, so ownership stays single:**

| Option | Change | Cost | Verdict |
|---|---|---|---|
| **A (recommended)** | Repeat the bit while dead: `net.cpp:176` → `if (e.dead != sh->st.dead \|\| e.dead) mask |= EF_DEAD;` | +1 byte per dead body per snapshot; record is no longer omitted for a corpse, so the apply path sees the level every tick — which is also what `ApplyGuards:4585` and the `applied=0` latch (§A.4(a) of the C2 doc) actually assume | Makes `es.dead` a genuine owner for the corpse class. Note the shadow must still be updated (`:220`) so the bit is not a duplicate-only artefact |
| B | Shorten `EPOCH_PACKETS` (e.g. 8) | re-baselines the whole world 8× more often; wrong tool — it inflates every lane's bytes to fix one field | Not recommended |
| C | A dedicated periodic "dead list" in the header | new wire field, `NET_PROTO_VER` bump | Heavier than A for the same guarantee |
| **D (status quo)** | Keep `KIND_KILL` as the owner; `es.dead` is corroboration | none | Correct today; contradicts the C2 decision text but matches the code's behaviour |

Additional condition that holds **independently of A/B/D**: the vanish class can never be owned by the
snapshot (no entity ⇒ no record, at any epoch). `KIND_KILL` must remain terminal-capable for it
(`dead-flag-truth.md` §4). So the C2 statement is at best:

> `es.dead`, **with the dead bit repeated while dead (option A)**, is the sole owner of the corpse
> class. `KIND_KILL` remains the sole owner of the vanish class.

Without option A the honest statement is D, and the C2 "single owner" claim should be withdrawn.

---

## 5. The same question for every other latched field

All of these are latched (value stops changing at some point) and are therefore subject to the same
65-packet hole. The mask line is the same block (`net.cpp:172-177`).

| Field | Mask bit / site | Encoding | Same hole? | Verdict |
|---|---|---|---|---|
| `hp` = `0xFFFF` (dead sentinel) | `EF_HP`, `:174` | delta (`e.hp != sh->st.hp`) | **Yes** — sent once on `36 → 65535`, then never | Same as `dead`, and worse: `wire-audit.md` §2.2 records that `hp` is **not** cross-checked against `dead` on receive, so a lost `EF_HP` is not covered by anything else |
| `arch` | `EF_ARCH`, `:175` | delta; effectively constant per body | **Yes** — sent once when first differing from 0, then never until the epoch | Same hole. Lower impact: `arch` is a static archetype and is re-sent at the boundary; a peer that never receives it keeps 0 |
| `stage` (`HumanGroundStage`) | `EF_STAGE`, `:177` | delta on an AI stage that changes rarely | **Yes** — a `Fight(4)` latch can be lost for up to 65 packets | Same hole, cosmetic/aggro-logging impact (`netstate.h:144`) |
| `actionAlias` | `EF_ACTION`, `:172` | delta — but aliases change constantly during play | **Yes in principle, in practice self-healing**: the next clip change re-sends | Not a real risk; the two-snapshot debounce (`MirrorAliasShouldApply`) already assumes occasional misses |
| `hullHP` | `EF_HULLHP`, `:173` | delta | **Yes** for a ship that stops taking damage after its last hit | Same hole; last-hit hull value can be lost for up to an epoch |
| `pos` / `quat` | `EF_POS`/`EF_QUAT`, `:168-171` | quantised delta (5 cm / 0.3°), shadow keeps the **sent** value so error accumulates | **No permanent hole** for a moving body; a *frozen* body latches | A stationary body's first position after a teleport can be lost for up to an epoch — same class |
| `kind` | **fixed part**, `:200` (`out[o++] = e.kind;`) — not a mask bit | always present *when the record is written* | **Record-level only** | `kind` is never delta'd, but it inherits `:182`'s record omission. No separate hole |
| `key` / `objId` / `idKind` | fixed part, `:199-203` (`wireId`) | always present when the record is written | Record-level only | As above. `ShadowId` keys the shadow on `objId` when non-zero (`:113-116`) |

**One line answers §5:** every scalar field on the entity lane shares the same delta+omission
behaviour, so the "lost for up to 65 snapshots, permanently if the value never changes again and the
body leaves the capture set" verdict is a property of the **encoder**, not of `EF_DEAD`. Fixing it for
`dead` alone (option A) leaves `hp==0xFFFF` — the other death predicate — still change-only.

---

## 6. UNPROVEN

Not established in this session. Do not cite as fact.

- **P1. Which packet rate the epoch corresponds to.** 65 encode calls at 20 Hz ≈ 3.25 s; at the
  effective `EntitySyncTick` ~10 Hz (`perf-budget.md:33`) ≈ 6.5 s. `SnapshotHz` reachability is U8 in
  `kill-relay-and-combat-aliases.md` and was not measured here.
- **P2. Whether kill datagrams advance `g_txSinceReset`.** `SendHealthEvent`/`GuestPushDeath` build an
  `EntityPacket` and send it; if that goes through `EncodeEntityPacket`, one-entry kill datagrams
  consume epoch budget and can trigger the re-baseline themselves. Not traced in this session.
- **P3. Corporal lifetime vs the epoch.** How many snapshots a corpse is still captured for
  (`dead-flag-truth.md` U-new-1) is unmeasured, so "the epoch will still see it" is an assumption, not
  a fact.
- **P4. The lost-epoch-boundary desync of §3.2** follows from `net.cpp:142-146` + `:304-307` but was
  not observed in any log or test. The `SelfTestWire` oracle only exercises the *no-loss* path
  (`:274-281`) — it never drops the boundary packet.
- **P5. The apply side's use of the delta subset.** `g_remoteEntities = decoded` (`net.cpp:454`) hands
  the apply path only the records present in that datagram; that `ApplyGuards` therefore cannot see an
  unchanged corpse was **not** re-read in `phase1.cpp` here (the per-entry `es.dead` test is quoted
  from `kill-relay-and-combat-aliases.md` §A.1.3). If `ApplyGuards` keeps a merged/retained copy of
  the last snapshot per entity, point 3 of §2 is weaker — but `net.cpp:30`'s own comment says
  last-writer-wins, so merging would have to happen downstream and was not found.
- **P6. The 3000 ms snapshot staleness drop** (`net.cpp:528-537`, `wire-audit.md` §2.1) interacting
  with a corpse-only packet: a datagram carrying one dead body is a valid publish, so no interaction
  is expected — not tested.
- **P7. Behaviour of option A on the receiver's shadow.** With `EF_DEAD` forced every snapshot, the
  shadow write at `:220` is idempotent, but the record is no longer omitted, so `g_wireRecs`/`g_wireFullRecs`
  instrumentation (`:228-229`) and the `nochange` selftest assertion at `:279-281` would need updating.
  The selftest uses `dead = (i == 1)` for three entities, so **option A would fail that assertion as
  written** — any change must amend the oracle deliberately, not silently.

---

## 7. One-line summary for the C2 work item

`EF_DEAD` is **delta-only** (`net.cpp:176`), the record carrying it is **omitted when unchanged**
(`:182`), and the only repetition is a **65-packet epoch re-baseline** (`:142-146`, `:304-307`) that
also requires the body to still be captured. Therefore `es.dead` cannot own the corpse class as-is:
either repeat the bit while dead (one line at `:176`) or keep `KIND_KILL` as the owner. Either way,
the vanish class stays with `KIND_KILL`.
