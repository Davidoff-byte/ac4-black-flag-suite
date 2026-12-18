# Kill relay invariants + combat action aliases (plan items C2, C3)

Status: documentation only (no code changed). Rev 2026-11-08.
Sources read in this session:

| Source | Revision read |
|---|---|
| `ref/AC4Coop/src/phase1.cpp` | 535,777 B, 2026-11-08 10:36 |
| `ref/AC4Coop/src/net.cpp` | 38,631 B, 2026-11-08 10:19 |
| `ref/AC4Coop/src/netstate.h` | 14,052 B, 2026-11-08 10:19 |
| `ops/evidence/authority-model.md` | C2 decision §"C2 – Guard death: the snapshot is the single owner" |
| `ops/evidence/perf-budget.md` | `EntitySyncTick` budget row + C2 conflict row |
| `ops/evidence/RUN-2026-10-29-identity/phase1_log_24456.txt` | 175,546 B (live capture log) |

**Line-number caveat.** Every `phase1.cpp:NNNN` in this document was read from the
**current** file. The line numbers quoted in `authority-model.md` and `perf-budget.md`
(e.g. `:4541`, `:6711`) are from an **older revision** and do not match today's file —
they are off by roughly +40 lines in `ApplyGuards` and +60 in `ApplyPeerHealth`. Do not
copy those numbers into new work; use the ones here.

Everything below is quoted from the file at the line stated. Where I could not verify
something against code or a captured log, it is in the **UNPROVEN** section at the end and
is *not* stated as fact anywhere else.

---

# PART A — C2: kill-relay invariants

## A.1 The kill path, end to end

There are **two** senders and **two** apply paths. Keep them straight: the wire lane is
`KIND_KILL` (a one-entry `EntityPacket`), the state lane is `es.dead` inside the snapshot.

### A.1.1 Host → guest, datagram lane (`KIND_KILL` value = 3)

The host watches each soldier's `Life` because a killed NPC leaves the entity list — this
is stated explicitly at `phase1.cpp:2771-2775`:

```cpp
// ---- host -> guest death lane -------------------------------------------------------------------
// A killed NPC drops out of m_EntityManager.m_Entities, so a dead=1 snapshot entry is usually never
// produced and the peer's mirror stays alive. The host therefore watches each soldier's Life and
// reports the 0xFFFF transition through the same kind=3 lane the guest already uses (ApplyPeerHealth
// handles life==0xFFFF on either side).
static const uint8_t KIND_KILL = 3;
```

That comment is load-bearing for the whole C2 discussion — see §A.4(a).

1. **Detection (host).** The vanish branch of the host life watch marks the watch
   tombstoned and forwards the victim's last live position (`phase1.cpp:3870-3882`):

```cpp
w.life = 0xFFFFu;
w.tombstoned = true;
...
float vanishPos[3] = { w.lastX, w.lastY, w.lastZ };
PushHostDeath(w.objId, w.lastEnt, vanishPos);
```

2. **Dedicated one-entry packet.** `PushHostDeath` refuses an id-less death and otherwise
   routes through `SendHealthEvent` (`phase1.cpp:6404-6408`):

```cpp
static void PushHostDeath(uint64_t objId, unsigned int ent, const float* pos) {
    if (!objId) { KtSkipPush(objId, ent, "no-objId-at-detection"); return; }
    SendHealthEvent(objId, 0xFFFFu,
                    pos ? pos[0] : 0.0f, pos ? pos[1] : 0.0f, pos ? pos[2] : 0.0f);
}
```

3. **Send-side tombstone** — `s_pushedDeathIds` — before the packet is built
   (`phase1.cpp:6368-6375`), then the packet is filled with `kind = KIND_KILL`, `hp =
   life` and sent (`:6376-6389`):

```cpp
if (life == 0xFFFFu) {
    for (int i = 0; i < s_pushedDeathN; ++i)
        if (s_pushedDeathIds[i] == objId) {
            KtSkipPush(objId, 0, "tombstone");       // already announced this death
            return;
        }
    if (s_pushedDeathN < 256) s_pushedDeathIds[s_pushedDeathN++] = objId;
}
...
out.ents[0].kind = KIND_KILL;
out.ents[0].objId = objId;
out.ents[0].hp = life;
...
L("[Kill] push health event objId=%llu life=%u -> peer\n", (unsigned long long)objId, (unsigned)life);
```

4. **Receive (guest), split off the snapshot slot.** `net.cpp` pulls every
   `NET_KIND_KILL` entry out into a dedicated ring, and *only* a datagram containing a
   non-kill record touches the snapshot slot (`net.cpp:437-456`):

```cpp
// B-4: pull the death entries out into their own ring first. A packet made
// only of them (the dedicated one-entry death push) does not touch the
// snapshot slot at all, so it can neither be overwritten before the frame
// reads it nor clobber a snapshot.
bool hadNonKill = false;
for (uint32_t ki = 0; ki < decoded.count; ++ki) {
    const EntityState& ks = decoded.ents[ki];
    if (ks.kind != NET_KIND_KILL) { hadNonKill = true; continue; }
    if (g_killCount == NET_KILLQ) ++killDrops;
    g_killRing[g_killHead] = ks;
    ...
}
if (hadNonKill || decoded.count == 0) {
    g_remoteEntities = decoded; g_haveEntities = true;
    ...
}
```

5. **Drain, oldest first**, `Net::GetKillEntities` (`net.cpp:634-652`), called once per
   tick (`phase1.cpp:4948-4951`):

```cpp
EntityPacket kp{};
if (Net::GetKillEntities(kp, 16) > 0) ProcessKillEvents(kp);
```

6. **Dispatch** (`phase1.cpp:3910-3916`) — the only consumer, purely by `kind`:

```cpp
static void ProcessKillEvents(const EntityPacket& pkt) {
    for (uint32_t i = 0; i < pkt.count && i < (uint32_t)MAX_SYNC_ENTITIES; ++i) {
        if (pkt.ents[i].kind != KIND_KILL) continue;
        ApplyPeerHealth(pkt.ents[i].objId, pkt.ents[i].hp,
                        pkt.ents[i].pos[0], pkt.ents[i].pos[1], pkt.ents[i].pos[2]);
    }
}
```

7. **Resolve** (`ApplyPeerHealth`, `phase1.cpp:6693-6705`): host objId table → guest objId
   table (with a registry-backed re-bind) → 4 m position fallback:

```cpp
unsigned int ent = 0, hp = 0;
bool byId = ObjMapFind(objId, &ent, &hp);
bool viaGuestObj = false;
if (!byId) {
    unsigned int ge = GuestObjFindResolve(objId);
    if (ge) { ent = ge; byId = true; viaGuestObj = true; hp = CachedHealthForEntity(ge); }
}
if (!byId) {
    Entity* e = FindNearestSoldierTo(x, y, z, 4.0f);
```

8. **Apply** (`phase1.cpp:6757-6783`). Note this is where the *datagram* still runs the
   terminal engine kill:

```cpp
if (life == 0xFFFFu) {
    L("[Kill] peer DEATH objId=%llu -> ent=%08X health=%08X\n", ...);
    ...
    if (ent) {
        MarkPeerApplied(ent);                 // don't echo it back
        MarkMirrorKilledLocally((void*)ent);  // stop driving the corpse
        bool applied = false;
        if (g_entHost) { KillGuardEntity((Entity*)ent); applied = true; }
        else if (!DeathAppliedRecently(ent)) {
            MarkDeathApplied(ent);
            MirrorVisualDeath((Entity*)ent);
            GuestKillMirrorEntity(objId, ent, viaGuestObj);
            applied = true;
        }
```

### A.1.2 Guest → host, datagram lane

Guest mirror dies natively (the file states this at `phase1.cpp:3890-3893`), the guest
notices the transition and reports it.

1. **Sample** the mirror's `Life` at `hp + 0x5C` (`phase1.cpp:4040-4059`), entry point is
   `TrackMirrorDeathForRelay(best, es)` from `ApplyGuards` (`:4571`).
2. **Local mark before anything else**, and skip if the host already killed it
   (`:4068-4074`):

```cpp
const bool fromHost = MirrorKilledLocally(e);
MarkMirrorKilledLocally(e);            // stop driving the corpse at once
if (fromHost) { GktSkip(es.objId, (unsigned int)e, "already-killed-by-peer"); return; }

L("[GKT] guest death detected objId=%llu ent=%08X life=%u->%u\n", ...);
GuestPushDeath(es.objId, (unsigned int)e, es.pos[0], es.pos[1], es.pos[2]);
```

3. **Dedupe + send** (`GuestPushDeath`, `phase1.cpp:3991-4011`):

```cpp
static void GuestPushDeath(uint64_t objId, unsigned int ent, float x, float y, float z) {
    if (!ent)                        { GktSkip(objId, ent, "no-entity"); return; }
    if (GktAlreadyPushed(objId, ent)){ GktSkip(objId, ent, "tombstone"); return; }
    if (GktMarkPushed(objId, ent) < 0) { GktSkip(objId, ent, "tombstone"); return; }
    ...
    out.count    = 1;
    out.ents[0].kind    = KIND_KILL;
    out.ents[0].objId   = objId;
    out.ents[0].hp      = 0xFFFF;
```

4. Host side receives it through the same ring (`net.cpp:437-452` → `phase1.cpp:4950` →
   `ProcessKillEvents`) and runs `KillGuardEntity` on the real guard (`:6770`).

### A.1.3 Snapshot lane (`es.dead`) — already the practical owner

`ApplyGuards` runs the death from the repeated snapshot flag (`phase1.cpp:4575-4601`):

```cpp
// B-4 (TASK 4): the SNAPSHOT is the reliable death channel. `es.dead` is the host's own
// engine predicate, evaluated on every capture (:2632), delta-encoded and repeated at
// SnapshotHz - and the live logs show it already reaching the guest. The one-shot KIND_KILL
// datagram is not that reliable: it can be lost in transit or overwritten on the receive side
// (see the death ring in net.cpp), which is exactly the observed "host pushed, guest never
// logged". Driving the kill from this repeated flag makes delivery independent of that packet.
...
if (es.dead && !GktAlreadyPushed(es.objId, (unsigned int)best)) {
    GktMarkPushed(es.objId, (unsigned int)best);
    MarkMirrorKilledLocally(best);             // stop driving the corpse, stop the echo
    bool applied = false;
    if (!DeathAppliedRecently((unsigned int)best)) {
        MarkDeathApplied((unsigned int)best);
        MirrorVisualDeath(best);               // visual death first, as on the packet path
        GuestKillMirrorEntity(es.objId, (unsigned int)best, true);
        applied = true;
    }
```

### A.1.4 The dedupe gates

| Gate | Definition | Scope |
|---|---|---|
| `GktAlreadyPushed(objId, ent)` | `phase1.cpp:3957-3963` — matches on `objId`, or on `ent` when `objId == 0` | guest, both lanes |
| `GktMarkPushed(objId, ent)` | `phase1.cpp:3971-3987` — returns `-1` if present; else appends, and **at 256 entries overwrites round-robin** (`s_gktPushedNext`) | guest, both lanes |
| `DeathAppliedRecently(ent)` | `phase1.cpp:4172-4177` — 5000 ms window keyed by **entity address** | guest presentation |
| `MarkDeathApplied(ent)` | `phase1.cpp:4178-4185` — refresh / append, or slot `ent % 256` | guest presentation |
| `MarkMirrorKilledLocally(e)` / `MirrorKilledLocally(e)` | `phase1.cpp:4144-4151` — 512-slot ring of dead local bodies | guest drive tick |
| `s_pushedDeathIds` | `phase1.cpp:6362-6374` — 256 ids, **never evicted**, send-side only | host, datagram lane |
| `MarkPeerApplied(ent)` / `PeerApplied(ent)` | `phase1.cpp:2995-3008` — LRU-64 recency set | echo suppression |

The eviction policy is deliberate and documented at `phase1.cpp:3965-3970`:

```cpp
// Record (objId,ent) in the pushed-death tombstone. Returns the slot used, or -1 when the pair is
// already recorded. Bounded at 256, and once full it evicts the oldest entry instead of doing what the
// old code did ("tombstone-table-full" => this death is never remembered, silently, for the rest of the
// session - the same saturation shape as the objId table in TASK 1). Losing a very old tombstone can at
// worst let a long-dead body be announced once more; the already-dead / DeathAppliedRecently gates in
// the apply paths still refuse a second kill.
```

---

## A.2 Invariants (what works today and must not be broken)

Eleven invariants. Each one names the code that enforces it. "Must not relax" is called
out after I1–I11 collectively, but each entry also states its own break condition.

### I1 — A death has exactly one wire spelling
`kind == KIND_KILL` **and** `hp == 0xFFFF`, one entry per packet, `count == 1`.
Enforced at `phase1.cpp:4004-4007` (guest) and `:6382-6385` (host); the receiver only
keys on `kind` (`:3912`) and then on `life == 0xFFFF` (`:6757`).
Break: sending a kill with any other `hp`, or a packet with mixed kinds.

### I2 — Send-side at-most-once (tombstone before transmit)
Both senders record the death **before** `Net::SendEntities`:
`phase1.cpp:3993-3996` (`GktAlreadyPushed` → `GktMarkPushed` → build), `:6368-6375`
(`s_pushedDeathIds` → build).
Break: moving the tombstone after the send (a re-entrant or retried send duplicates the
datagram).

### I3 — The tombstone evicts, it never refuses
`phase1.cpp:3977-3986` overwrites via `s_gktPushedNext % 256` instead of the old
"table-full ⇒ never remember". This exists because the previous refusal caused *silent
one-way loss mid-session* (`:2882-2888` for the sibling objId table).
Break: reinstating `if (full) return;` — that is the historical bug, not a safety measure.

### I4 — Apply-side idempotence: a body dies once
Four independent gates, in order of execution:
`GktAlreadyPushed` (`:4585`, `:4357`), `DeathAppliedRecently` (`:4589`, `:4357`, `:4678`,
`:6771`), and finally the engine-side refusal inside `GuestKillMirrorEntity`
(`:6645-6648`):

```cpp
// D: SetLife(-1) on an ALREADY dead body is refused by the engine (live log: "rc=-1
// life 65535 -> 65535") but still walks the health-event path that drives the action/blend
// dispatcher - the state in which this->[0x114] is null (crash at 0x67B2EA, 0xC0000005).
// A body that is dead on any of the two proven predicates is never killed a second time.
if (hpOk && (life == 0xFFFFu || deadFlag)) {
    L("[Mirror] dead ent=%08X skipped reason=already-dead life=%u\n", ent, (unsigned)life);
    return false;
}
```

Break: removing the engine-side predicate because "the tombstone already covers it". The
tombstone can evict (I3); this predicate cannot.

### I5 — Local death-marking precedes any engine call
`MarkMirrorKilledLocally` is called **before** `MirrorVisualDeath` / `GuestKillMirrorEntity`
on every guest path: `:4359-4363`, `:4587-4592`, `:4069` (detect), `:6764` (recv).
The drive tick then skips the body (`:4612`, `:4619`, `:4633`). The reason the tables are
512 entries is documented at `:4091-4095` — filling them made `MirrorKilledLocally()`
return false and "every dead body re-ran the full visual-death path every frame - that was
the guest freeze."
Break: reordering the mark after the engine call, or shrinking `MIRROR_TABLE` so the ring
can be flushed inside one snapshot.

### I6 — Visual death first, engine kill second
Stated in the code and in the comments: `:4589-4591` "visual death first, as on the packet
path", `:6767-6774`:

```cpp
// Guest: the same recipe is run only when the mirror identity is provable (see
// GuestKillMirrorEntity); MirrorVisualDeath stays first so the "[Mirror] dead ..." line is
// still emitted exactly as before.
```
Break: swapping them changes which log line a regression test can rely on, and changes the
engine state `GuestKillMirrorEntity` observes.

### I7 — A death received from the peer is never echoed back
`MarkPeerApplied(ent)` at `:6763`, consulted by `PeerApplied` in the relay gate. And the
guest's own detect path refuses a body the host already killed (`:4068-4070`,
`already-killed-by-peer`).
Break: dropping `MarkPeerApplied` turns both sides into a kill ping-pong.

### I8 — The death datagram cannot be clobbered by a snapshot
`net.cpp:437-456`: kill entries are peeled into `g_killRing`; the snapshot slot is only
written `if (hadNonKill || decoded.count == 0)`.
Break: writing `g_remoteEntities = decoded` unconditionally destroys every one-entry kill
packet on arrival (this is the "overwritten on the receive side" the C2 decision quotes).

### I9 — Ring drain strictly before the retained snapshot's kill lane
`phase1.cpp:4952-4956`:

```cpp
// Order is deliberate: the exactly-once ring is applied BEFORE the retained snapshot's kill lane.
// `in` stays in the slot and is re-processed on every throttled tick, so if it went first a replayed
// entry would consume DeathAppliedRecently and swallow the ring's fresh death - and on the guest a
// stale entry can still resolve through the 4 m position fallback onto whatever body is there now.
// Both lanes collapse duplicates in DeathAppliedRecently, so this only decides which lane wins.
```
Break: reversing the two calls is a real, silent death-loss bug — `DeathAppliedRecently`
is shared state between the lanes, so the loser of the race is permanently suppressed for
5 s.

### I10 — Identity before the engine: no proximity kill
`GuestKillMirrorEntity` requires *all* of: `ent` non-zero, `viaGuestObj` true, a live
`GuestObjFind(objId) == ent` binding, and `HostHpSvcValid(hpSvc)` (`:6629-6648`); if the
behaviour component cannot be reached the kill is refused (`:6675-6678`). The contract is
written at `:6605-6616`: "A proximity kill here would be far worse than a corpse that keeps
standing, so the default for an unprovable target is *do nothing*."
Break: passing `viaGuestObj = true` for a position-fallback resolution.

### I11 — The datagram always carries a usable position
`phase1.cpp:3875-3882` (the B-3 fix): the vanish lane used to send `nullptr`, i.e.
`(0,0,0)`, which made the 4 m fallback impossible by construction. Any new emit site must
pass the last live position.
Break: a new `PushHostDeath(objId, ent, nullptr)`.

### What must not be relaxed, in one paragraph

The relay works because a death is (i) published on exactly one spelling, (ii) tombstoned
before it is sent, (iii) tombstoned again on arrival by two independent gates, one of
which lives inside the engine-touching function, (iv) marked locally before any engine
call, and (v) never resolved by proximity when identity is provable. Remove any one of
those and the failure is *silent* — the logs show `[Kill] push health event` on the
sender and nothing on the receiver, which is exactly the historical symptom described at
`phase1.cpp:2886-2888`. The eviction-vs-refusal rule (I3) is part of this: every one of
these tables was previously an append-only array that saturated mid-session and turned
into silent loss, and that pattern recurred three times (`:2882`, `:2981`, `:3966`).

---

## A.3 Reconciling with the C2 authority decision

The decision (`ops/evidence/authority-model.md:89-114`): `es.dead` is the **only**
authority; `KIND_KILL` is **advisory pre-notification** that "may start the death
presentation early, and it must not terminate a body the snapshot has not also declared
dead." The same file lists the six consequences.

| # | Change implied by C2 | State in the code today | Evidence |
|---|---|---|---|
| 1 | `hp == 0xFFFF` must stop being an independent trigger; on receive it is **derived from `dead`** | **NOT implemented.** `ApplyPeerHealth` still switches on the wire `life` and runs the terminal recipe on it; `net.cpp` never cross-checks `hp` against `dead`. | `phase1.cpp:6757-6783`; `net.cpp` decode path only reads fields (`net.cpp:330`), no consistency check |
| 2 | The terminal transition (`KillGuardEntity` / `GuestKillMirrorEntity`) runs **from the snapshot lane only** | **NOT implemented.** The datagram path calls `KillGuardEntity` (`:6770`) and `GuestKillMirrorEntity` (`:6774`) directly. | `phase1.cpp:6769-6776` |
| 3 | `GktAlreadyPushed` / `GktMarkPushed` become the **authoritative** tombstone, set by the snapshot lane | **Partly.** The snapshot lane does use them (`:4585-4586`), but the datagram lanes also *set* them — on guest send (`:3996`) and in the hp-relay path (`:4359`). A datagram can therefore pre-empt the snapshot's authoritative kill. | `phase1.cpp:3996`, `:4359`, `:4585` |
| 4 | `DeathAppliedRecently` must **not be able to block** the snapshot lane, only suppress a duplicate presentation | **NOT implemented.** It gates the snapshot lane directly: `if (!DeathAppliedRecently((unsigned int)best))` skips `MarkDeathApplied` + `MirrorVisualDeath` + `GuestKillMirrorEntity` entirely. This is precisely the "KIND_KILL-first must not prevent the snapshot from completing the kill" case. | `phase1.cpp:4589-4594` |
| 5 | `s_pushedDeathIds` / `MarkPeerApplied` become **notification** dedupe, gating no state change | **Satisfied.** `s_pushedDeathIds` only suppresses the send (`:6368-6375`); `MarkPeerApplied`/`PeerApplied` only suppresses the echo. Neither gates a state transition. | `phase1.cpp:6368-6375`, `:2990-3008` |
| 6 | Wire-level cross-check of `dead` vs `hp` on send/receive | **NOT implemented.** `EntityWireHeader`/decode has no consistency rule; `EF_DEAD` and `EF_HP` are independent mask bits. | `netstate.h:180-194`, `net.cpp:172-216` |

**Net assessment.** C2 is currently a *documented intent that matches half of the code*.
The snapshot lane already exists and is already the practical owner (`:4575-4601`), and
one of the six consequences (notification-only dedupe) is already true. Four consequences
are unimplemented, and consequence 3 is half-done in the direction that matters
(a datagram still writes the tombstone the snapshot is supposed to own).

---

## A.4 Where the two channels can produce a bad state

### (a) "Pending but never dead" — the serious one

**Mechanism.** `GuestKillMirrorEntity` requires provable identity; the datagram's most
common failure is exactly the unprovable case (position fallback ⇒ `viaGuestObj = false`,
or a stale/forgotten binding). When that happens:

1. `ApplyPeerHealth` has already run `MarkPeerApplied(ent)` and
   `MarkMirrorKilledLocally((void*)ent)` (`:6763-6764`).
2. `GuestKillMirrorEntity` refuses, logs `applied=0` (`:6687-6688`).
3. From that moment the drive tick treats the body as a corpse: `locallyDead` is true, so
   the behaviour disable (`:4616-4617`), the `m_DriveEntity` clear (`:4619-4622`) and the
   transform write (`:4633`) are all skipped.
4. The engine body was never killed. It stands there, behaviour-disabled and undriven.
5. The snapshot lane can still rescue it — its gate is `GktAlreadyPushed`, which
   `ApplyPeerHealth` does *not* set. So a snapshot with `es.dead == 1` will run the kill
   (`:4585`). The state becomes permanent only through the latch below, or if no snapshot
   with `dead=1` is ever sent (see U4, which is the real risk).

**The latch that makes this permanent**: the snapshot lane sets the tombstone *before*
attempting the kill and never clears it on failure (`:4585-4594`):

```cpp
if (es.dead && !GktAlreadyPushed(es.objId, (unsigned int)best)) {
    GktMarkPushed(es.objId, (unsigned int)best);      // <-- unconditional, before success
    MarkMirrorKilledLocally(best);
    bool applied = false;
    if (!DeathAppliedRecently((unsigned int)best)) {
        ...
        applied = true;
    }
    ... L("[Mirror] snapshot death objId=%llu ent=%08X applied=%d\n", ..., applied ? 1 : 0);
```

If `applied` comes out `0` (because `DeathAppliedRecently` was set by an earlier datagram
within 5 s), the tombstone is nevertheless written, so on the next snapshot — when the
5 s window has passed — `GktAlreadyPushed` is true and **the lane never retries**. The
`applied=0` log line is the fingerprint of this state. This is a genuine
"pending but never dead" latch, reachable without any exotic condition: any datagram that
presents a death and *fails* to kill, followed by a snapshot inside the 5 s window.

**Aggravating factor, straight from the code comment.** The host comment at
`phase1.cpp:2772-2775` states that a killed NPC *drops out of* `m_EntityManager.m_Entities`
and "a dead=1 snapshot entry is usually never produced". If that still holds for real
kills, then for exactly the deaths that matter the snapshot lane has nothing to send, and
demoting `KIND_KILL` to advisory (§A.3 #2) would remove the only working channel. **This
must be resolved before implementing C2's consequence 2** — see UNPROVEN U4. The two
comments (`:2772-2775` "snapshot entry usually never produced" and `:4575-4580` "the
SNAPSHOT is the reliable death channel … the live logs show it already reaching the
guest") are in direct tension and one of them is stale.

**Second, milder form**: ring overflow. `net.cpp:448` counts `killDrops` when
`g_killCount == NET_KILLQ` and overwrites the oldest death. With the snapshot as the only
owner, a dropped datagram is harmless; with the current advisory-but-still-terminal code it
is a lost kill unless the snapshot carries `dead=1`.

### (b) "Dead twice"

Three concrete routes, in decreasing severity:

1. **Tombstone eviction after 256 deaths + 5 s window expiry.** `GktMarkPushed` overwrites
   round-robin (`:3980-3983`) and `DeathAppliedRecently` is a 5 s window (`:4175`). After
   256 guest deaths, an old objId can be pushed again; the re-application is then only
   stopped by `GuestKillMirrorEntity`'s already-dead predicate (`:6645`). For the *engine*
   kill this is safe by design (`:3968-3970` says so explicitly); for the *presentation*
   path (`MirrorVisualDeath`) it re-logs, which is cosmetic today because
   `MirrorVisualDeathInner` touches no engine state (`:6424-6432`).
2. **Entity-address reuse crossing two different guards.** `DeathAppliedRecently` is keyed
   by `unsigned int ent` = the body address (`:4169-4185`), not by `objId`. A heap address
   recycled to a *different* guard within 5 s inherits the "already presented" verdict — a
   false suppression, which then flips into a false *permit* 5 s later, after which the new
   body's death is presented twice (once per lane) with only the tombstone standing between
   it and a second engine kill. `GktAlreadyPushed`'s `objId == 0` branch is likewise
   address-keyed (`:3960`), so a locally-spawned guard (no host id) has only an address as
   identity — the weakest case in the whole relay.
3. **`MarkDeathApplied`'s fallback slot collides.** When the table is full,
   `s_recentDeath[e % 256]` overwrites whatever body hashed there (`:4183-4184`), silently
   shortening *that* body's window to zero. Harmless for termination (the engine predicate
   still refuses), but it means the "presented once" guarantee is not bounded.

---

## A.5 Regression test: assert on log lines that actually exist

All strings below were read verbatim from the source at the cited line. Enable
`Kt`-gated lines via `KtOn(KT_PUSH | KT_RECV | KT_RESOLVE | KT_LOCAL)` — the `[KT]`
lines are conditional (`:3872`, `:6387`, `:6777`).

**Sender assertions**

| Assertion | Line | Source |
|---|---|---|
| exactly one `[Kill] push health event objId=<id> life=65535 -> peer` per death | `:6386` | `SendHealthEvent` |
| a duplicate attempt yields `[GKT] push SKIPPED objId=<id> ent=<hex> reason=tombstone` (guest) and no second `[Kill] push health event` (host) | `:3953`, `:6368` | `GktSkip`, `SendHealthEvent` |
| `[KT] death push objId=<id> seq=<n>` appears once per death | `:6388` | host, `KT_PUSH` |
| `[GKT] guest death push objId=<id> seq=<n> ent=<hex>` once per guest-observed death | `:4009` | `GuestPushDeath` |
| no `reason=no-entity`, `reason=no-objId-at-detection` | `:3992`, `:6405` | precedes any send |
| `[GKT] guest death detected objId=<id> ent=<hex> life=<a>->65535` precedes the push | `:4072` | transition, not level |

**Receiver assertions**

| Assertion | Line | Source |
|---|---|---|
| `[Kill] peer DEATH objId=<id> -> ent=<hex> health=<hex>` appears | `:6758` | `ApplyPeerHealth` |
| `[KT] death recv objId=<id> -> ent=<hex> ok=1 applied=1` | `:6778` | `KT_RECV` |
| exactly one `[Mirror] dead ent=<hex> -> KillGuardEntity applied=1 (GuestKillMirror=1)` per body | `:6684` | terminal engine call |
| a second attempt on the same body yields `[Mirror] dead ent=<hex> skipped reason=already-dead life=65535` and NOT a second `applied=1` | `:6646` | engine-side idempotence (I4) |
| snapshot lane: `[Mirror] snapshot death objId=<id> ent=<hex> applied=1` | `:4598` | snapshot owner |
| **`applied=0` on that line is a FAILURE of the invariant**, not a benign skip — it is the latch of §A.4(a) | `:4599` | see §A.4 |
| `[Mirror] ent=<hex> host reports DEAD (es.dead=1, from ai+0x8C)` appears once per dead mirror | `:4630` | `es.dead` arrival |

**Negative assertions (fail the test if present)**

| Symptom | Line |
|---|---|
| `[Kill] event objId=<id> unresolved (no soldier within 4m)` | `:6725` |
| `[Kill] objId=<id> -> stale ent=<hex>, binding dropped` | `:6747` |
| `[Mirror] objId table evicted n=<n> (cap 256)` (saturation — I3 territory) | `:2959` |
| `[Mirror] dead ent=<hex> skipped reason=no-behaviour-component` (identity OK, pre-state not) | `:6676` |
| `[Mirror] dead ent=<hex> -> KillGuardEntity applied=0 (GuestKillMirror=... )` | `:6687` |
| `[HD]`/`[KH]` unresolved-id diagnostic lines | `:6714` |

**Count-based oracle (strongest available, no human judgement):** for N kills performed in
one session, the receiver log must contain exactly N `-> KillGuardEntity applied=1` lines
and exactly N `[Kill] peer DEATH` lines, and the sender exactly N `[Kill] push health
event` lines. `applied=0` lines must be zero. The existing self-test loopback
(`:6393-6398`, `:4014-4018`) lets this run on one machine with `EntitySelfTest=1`.

Caveat: `GetKillEntities` drains at most 16 entries per tick (`:4950`), so a burst of >16
deaths within one tick is *delayed*, not lost — the oracle must allow a bounded lag, not
require same-tick delivery.

---

# PART B — C3: combat-state action aliases

## B.1 How the mod captures the five fields, and where the alias comes from

All five are captured on the **player** lane, `CaptureLocalState`, from the local player's
`ActionComponent` (`phase1.cpp:1131-1183`):

```cpp
// Current primary action (anim clip) the player is playing – the file-defined alias at Action+0x08.
// Replicated so the puppet plays the same clip regardless of context (universal animation sync).
s.actionAlias = 0;
s.actionChannel = 0xFFFF;
s.actionLayer = ACTLAYER_PRIMARY;
s.blendCount = 0;
...
s.actionRatio = ac->GetCurrentActionRatio(0, ACTLAYER_PRIMARY);   // playback phase (seek on switch)
...
void* act = ac->GetCurrentAction(&mirrored, 0, ACTLAYER_PRIMARY);
if (readable(act, 0x14)) {
    s.actionAlias = *(uint32_t*)((char*)act + 8);
    g_capPlayerAlias = s.actionAlias;                  // A1: mirror for the [AD] log
    void* bpc = *(void**)((char*)act + 0x0C);          // Action::m_BodyPartChannel
    if (readable(bpc, 0x0A)) s.actionChannel = *(uint16_t*)((char*)bpc + 8);
    s.actionLayer = *(int32_t*)((char*)act + 0x10);    // Action::m_Layer (ACTLayer)
    ...
    int n = ac->GetBlendFactorCount(0, ACTLAYER_PRIMARY);
    ...
    s.blendFactors[i] = ac->GetBlendFactor((unsigned char)i, 0, ACTLAYER_PRIMARY);
```

**Where the alias value comes from: the `Action` object, not a table in the mod.** It is
read as a `u32` field at `Action + 0x08`, described by the code itself as "the
file-defined alias" (`:1131`). The alias→animation mapping therefore lives in the game's
action/animation **data** (the CAS/action set the `Action` object was instantiated from),
not in `AC4BFSP.exe` and not in this mod. `netstate.h:67-69` repeats the same definition.
There is no lookup table, no name, and no enum anywhere in the mod's source: the value is
forwarded opaquely.

The guard side uses the identical read, factored out (`phase1.cpp:6874-6883`):

```cpp
static unsigned int GuardActionAlias(Entity* e) {
    Human* h = AIEntityHelper::GetHuman(e);
    ...
    ActionComponent* ac = h->GetActionComponent();
    ...
    void* act = ac->GetCurrentAction(&mirrored, 0, ACTLAYER_PRIMARY);
    if (act && readable(act, 0x14)) return *(uint32_t*)((char*)act + 8);
    return 0;
}
```

and the guard capture stores it into the snapshot (`:3495-3505`):

```cpp
es.actionAlias = 0;
...
if (act && readable(act, 0x14)) es.actionAlias = *(uint32_t*)((char*)act + 8);
```

## B.2 What is actually on the wire today

**`EntityState` carries `actionAlias` and nothing else from this group**
(`netstate.h:148`, mask bit `EF_ACTION = 1u << 2` at `:183`). `actionChannel`,
`actionLayer`, `blendFactors`, `blendCount`, `actionRatio`, `blendIn*`, `timeScale` are
`PlayerState` fields (`netstate.h:67-95`) — the **player/puppet lane only**. They are not
in the guard snapshot at all.

**And the mirror drops what it has.** `ApplyGuards` applies the guard alias with a
hardcoded channel and layer (`phase1.cpp:4667-4672`):

```cpp
if (es.actionAlias && MirrorAliasShouldApply(best, es.actionAlias)) {
    if (bh && readable(bh, 4)) {
        ActionComponent* ac = bh->GetActionComponent();
        if (ac && readable(ac, 0x40))
            ac->SetTargetAction((int)es.actionAlias, 0, 0, 0xFFFF, ACTLAYER_PRIMARY);
    }
}
```

whereas the player puppet passes the real values (`:1535`):

```cpp
ac->SetTargetAction((int)s.actionAlias, 0, 0, (int)s.actionChannel, (int)s.actionLayer);
```

`netstate.h:70-73` warns, in its own words, that this exact default is wrong:

```cpp
uint32_t actionChannel;         // the action's BodyPartChannel id (*(u16*)(*(Action+0x0C)+8)). Passed to
                                // SetTargetAction as the channel instead of 0xFFFF: 0xFFFF makes the
                                // CharacterActionSetManager re-derive it via a kit lookup that bails (no
                                // CAS override -> Connor's base clip); the real channel takes that path.
```

So a guard mirror is issued a clip with no CAS override and `ACTLAYER_PRIMARY` regardless
of where the host played it. For locomotion this is invisible (the clip plays); for a
combat clip that needs a CAS override it is a candidate cause of the wrong clip — see
UNPROVEN U3.

**Alias idempotence has its own invariant**, which any change must preserve
(`phase1.cpp:4197-4200`):

```cpp
// Alias debounce: the captured clip can alternate between two values for a snapshot or two (it is read
// mid-switch), and re-issuing SetTargetAction on every change restarts the clip - which reads as flicker.
// Only apply an alias that has been stable for two consecutive snapshots.
static bool MirrorAliasShouldApply(void* e, unsigned int alias) {
```

This is the C3 twin of the kill tombstone: an alias is applied on *change*, debounced over
two snapshots. Adding channel/layer to the wire must extend this debounce key, not bypass
it, or every snapshot re-issues `SetTargetAction` and the alias flickers.

## B.3 Alias evidence: what the logs actually show

The only captured log with alias traffic found in this session is
`ops/evidence/RUN-2026-10-29-identity/phase1_log_24456.txt` (single-machine capture,
player lane). Its alias lines look like:

```
197: [Net] cap SWITCH 0 -> 48 blendIn=0.20 type=0 flags=0600 tgt=0.00 trans=0 ratio=0.00
290: [Net] cap action=48 ch=0 ly=0 blend(n=1)={0:1.00} ts=1.00 VEL=0.000
303: [Net] cap SWITCH 48 -> 110764536 blendIn=0.30 type=1 flags=06C1 tgt=0.00 trans=1 ratio=0.00
304: [Net] cap action=110764536 ch=0 ly=0 blend(n=8)={1:1.00} ts=1.00 VEL=0.000
351: [Net] cap SWITCH 110764536 -> 194060297 blendIn=0.20 type=6 flags=0406 tgt=0.00 trans=0 ratio=0.13
355: [Net] cap action=194060297 ch=0 ly=0 blend(n=46)={17:0.01 18:0.26 ...} ts=1.00 VEL=0.093
364: [Net] cap SWITCH 194060297 -> 3595255830 blendIn=0.20 type=1 flags=0601 tgt=0.00 trans=0 ratio=0.00
386: [Net] cap SWITCH 3595255830 -> 3595255831 blendIn=0.20 type=0 flags=0600 tgt=0.00 trans=1 ratio=0.00
663: [Net] cap SWITCH 194060297 -> 86 blendIn=0.20 type=1 flags=0601 tgt=0.00 trans=0 ratio=0.00
681: [Net] cap SWITCH 86 -> 90 blendIn=0.00 type=0 flags=0400 tgt=0.00 trans=1 ratio=0.00
707: [Net] cap SWITCH 90 -> 53 blendIn=0.20 type=6 flags=0406 tgt=0.00 trans=0 ratio=0.00
743: [Net] cap SWITCH 53 -> 110759372 blendIn=0.20 type=1 flags=0601 tgt=0.00 trans=1 ratio=0.00
839: [Net] cap SWITCH 110759372 -> 110764537 blendIn=0.30 type=1 flags=06C1 tgt=0.00 trans=1 ratio=0.00
```

Distinct alias values observed (11, including the `0` sentinel):

| Alias (dec) | Hex | Blend width seen | VEL seen | Context the log supports | Named behaviour |
|---|---|---|---|---|---|
| `0` | `0x00000000` | — | — | sentinel "no action" (`netstate.h:148`) | **none / unknown** |
| `48` | `0x00000030` | 1 | 0.000 | first clip after load, stationary | **unknown** |
| `53` | `0x00000035` | 1 | 0.006 | stationary, entered from `90` | **unknown** |
| `86` | `0x00000056` | — (switch only) | — | entered from the 46-slot locomotion loop | **unknown** |
| `90` | `0x0000005A` | 1 | 0.007 | `type=0 flags=0400` hard-cut transition out of `86` | **unknown** |
| `110759372` | `0x069A0DCC` | 1 | 0.006 | stationary | **unknown** |
| `110764536` | `0x069A21F8` | 8 | 0.000 | `flags=06C1`, `trans=1`, blend-in 0.30 | **unknown** |
| `110764537` | `0x069A21F9` | 8 | 0.006 | adjacent id to the above (`…F8`+1) | **unknown** |
| `194060297` | `0x0B912009` | **46** | 0.06–0.22 | 46-slot blend tree with gait weights | **unknown** (consistent with the ground-move loop — see below) |
| `3595255830` | `0xD64B4016` | 1 | 0.106 | alternates with `…17` | **unknown** |
| `3595255831` | `0xD64B4017` | 3 | 0.096 | adjacent id, alternates with `…16` | **unknown** |

**No alias name is recoverable from these logs, and the alias map is not in the image.**
Two checks were run:

1. The alias ids were converted to hex and looked up in `logs/crc_all.txt` (the
   `crc32 → symbol name` table, 8.9 MB): **zero hits** for `069a21f8`, `069a0dcc`,
   `0b912009`, `d64b4016`. So the alias is **not** a CRC of an animation name in that
   table; it is an opaque per-file alias minted by the game's action/CAS data.
2. Small values (`48`, `53`, `86`, `90`) are far too small to be CRC32s at all — they are
   indices/ids in that data, which is why they collide with ordinary numbers.

The only *contextual* reading the code supports: `194060297` appears with `blend(n=46)`,
and `phase1.cpp:1175-1177` documents that "the ground move cycle evaluates a 46-slot blend
tree (`UpdateGroundBlendTree -> SetTargetBlendFactors(46 floats, 0, PRIMARY)`) and the gait
weights live past slot 3". That is **consistent with** `194060297` being the locomotion
loop, and nothing stronger. It is recorded here as an unverified hint, not as an alias.

**Instrumentation that exists but has produced no data yet.** The mod already has a
die-clip watcher whose purpose is exactly to name one of these aliases
(`phase1.cpp:6860-6864`): "To reproduce it we need the death clip's action alias. This
samples the nearest soldier's current action alias and, when its dead flag flips 0->1,
dumps the alias window around the transition". It would emit
`[DieClip] *** DEATH ent=<hex> ai=<hex> health=<hex> life=%u/%u flags=<hex> alias=<n>`
(`:6950`). A search for `[DieClip]` across `logs/` and `ops/` returned **zero** lines:
the watcher has never been exercised in a captured run. That is the cheapest path to a
first *named* alias.

## B.4 Behaviour → alias table (only what can be supported)

**Honest result: zero of the nine requested combat behaviours has a supportable alias.**
The alias map is game data, not in the image; the logs contain numeric aliases with no
names; no captured log shows a combat clip.

| Behaviour | Alias | How it would be captured today | Evidence status |
|---|---|---|---|
| block | **unknown** | `Action+0x08` via `GetCurrentAction(0, ACTLAYER_PRIMARY)` (`:6874-6883`), logged by `[Net] cap SWITCH` / `[DieClip]` | no log line, no table entry |
| parry | **unknown** | same | same |
| dodge / evade | **unknown** | same | same |
| aim | **unknown** | same; note `RangeWeaponFightAction.AimingDuration` PID `0xF4289FFC` exists in the property system (`COMBAT-FIELDS.md` §4) but is **not** an action alias | same |
| shoot | **unknown** | same; `RangeWeaponFightAction` has `UseExternalTriggerToShoot` / `AllowExternalTriggerToShoot` PIDs, again not aliases | same |
| melee attack | **unknown** | same; `AttackFightAction.AllowAttackOnGround`, `ComboAttackFightAction.NbHits` PIDs exist, not aliases | same |
| counter | **unknown** | same; only a *statechart state name* `ExecuteInterfaceTransition_CounterKillExecute` was found in the CRC table (`logs/crc_all.txt`, `0x00018640`) — a symbol name, not an alias value | same |
| finisher / execution | **unknown** | same | same |
| climb | **unknown** | same; `HumanGroundStage` (`stage`, `EntityState:144`) can distinguish Navigation/Fight but not climb | same |
| death clip | **unknown** | `[DieClip] *** DEATH ... alias=<n>` — instrumented, never captured | watcher exists `:6885-6960`, zero log lines found |

The `stage` field is the only *named* combat state that already crosses the wire
(`netstate.h:144`: "HumanGroundStage (Fight=4 = aggro, Navigation=1 = calm)") — but it is a
coarse AI stage, not an alias, and it is used only by the aggro logging at `:3413-3435`.

## B.5 What must be transmitted for combat parity

Derived from the mirror apply path, not from guesswork about the game:

| Field | Needed because | Today |
|---|---|---|
| `actionAlias` (`u32`) | the clip identity | **on the wire** (`EF_ACTION`) |
| `actionChannel` (`u32`) | `SetTargetAction`'s CAS-routing argument; `0xFFFF` "bails (no CAS override -> base clip)" per `netstate.h:70-73` | **missing on the guard lane**; mirror hardcodes `0xFFFF` (`:4671`) |
| `actionLayer` (`i32`) | the action's `ACTLayer`; the mirror hardcodes `ACTLAYER_PRIMARY` | **missing on the guard lane** (`:4671`) |
| `actionRatio` (`f32`) | a combat clip that is mid-swing must start in phase; player lane already seeks on switch (`:1539-1540`) | **missing on the guard lane** |
| `blendInLen` + `blendInFlags` (+ start-from-end / target-start) | `phase1.cpp:1150-1158` copies the peer's blend-in precisely because FSM-generated transitions "the puppet can't look up itself"; `netstate.h:89-91` documents that the engine default for a transition-less `SetTargetAction` is `flags 0x600 = ACTBLENDTYPE_NONE` — a hard cut | **missing on the guard lane** |
| `timeScale` (`f32`) | clip speed; combat clips are not always 1.0 | **missing on the guard lane** |
| `blendCount` / `blendFactors` | gait weights — **not** needed for a discrete combat clip; needed only for the locomotion loop | on the player lane only (`:78-79`) |

Cost note: adding fields to `EntityState` is a `NET_PROTO_VER` bump (`netstate.h:117-119`,
currently 10, with the explicit rule "both peers MUST run the same build"), and it costs
worst-case wire bytes at `SnapshotHz` — see `perf-budget.md:33` for the per-tick budget this
rides on. The cheapest correct shape is the one the player lane already uses: a small
"action block" gated by a mask bit, with the existing two-snapshot debounce
(`MirrorAliasShouldApply`, `:4197-4200`) extended to include channel and layer in the
change key.

---

# UNPROVEN

Explicitly **not** established in this session. Do not cite any of these as fact.

- **U1. No alias→behaviour mapping exists anywhere I looked.** Not in `phase1.cpp` /
  `net.cpp` / `netstate.h`, not in `logs/crc_all.txt` (zero CRC hits for the observed
  ids), not in `ops/evidence/*.md`, not in `COMBAT-FIELDS.md` (which maps *property PIDs*,
  not action aliases). The mapping is presumed to live in the game's action/CAS data,
  unopened here. **All nine combat aliases remain unknown.**
- **U2. The "46-slot blend tree ⇒ locomotion loop" reading of `194060297` is an
  inference** from the code comment at `:1175-1177` plus the blend width and velocity in
  one log. Not proven; not used as an alias above.
- **U3. That hardcoding `0xFFFF` / `ACTLAYER_PRIMARY` at `:4671` actually degrades combat
  clips.** It contradicts the documented intent at `netstate.h:70-73`, but no log shows a
  guard mirror playing a combat clip at all, so the effect is untested.
- **U4. Whether a real kill appears as `dead=1` in a snapshot.** `phase1.cpp:2772-2775`
  says a dead NPC leaves the entity list and "a dead=1 snapshot entry is usually never
  produced"; `:4575-4580` says the opposite ("the live logs show it already reaching the
  guest"). These are contradictory comments in the same file. **C2's entire premise rests
  on resolving this**, and I did not re-probe it live.
- **U5. The exact text of the `killDrops` log line.** `net.cpp:469-471` increments a
  static counter and calls into a logging block; I read the counter logic but not the
  format string, so it is not quoted in §A.5.
- **U6. `KillGuardEntity`'s body.** Only the wrapper (`phase1.cpp:6438-6440`) and its
  call contract were read (`:6435-6437`, `notifyPeer` semantics). The recipe it applies
  (AI flags, health encoding) was **not** re-read in this session; the summary "full
  recipe" is the code's own comment, not my verification.
- **U7. The `applied=0` latch of §A.4(a) is a code-reading conclusion**, not an observed
  log. It follows from `GktMarkPushed` being called unconditionally before the
  `DeathAppliedRecently` test at `:4585-4594`; no captured run was checked for an
  `applied=0` line.
- **U8. Whether `g_snapHz` / `SnapshotHz` reachability makes the snapshot lane reliable
  *in practice*.** `perf-budget.md:33` documents `EntitySyncTick` at ~10 Hz (6-frame
  throttle) against a configured 20 Hz snapshot; the claim "the live logs show it already
  reaching the guest" was not reproduced here.
- **U9. `GuestObjFindResolve` recovery rate.** It is documented as the B-1 miss path
  (`:4287-4299`) and its validation predicate is the character-vtable test; whether it
  recovers a binding for a body that has just been killed was not measured. `:4292-4295`
  argues it *can* (a dead body's health service is gone, so `MirrorCandidateBhv` would
  reject it) — that is the author's argument, not a probe.

---

## Sources

- `ref/AC4Coop/src/phase1.cpp` — death lanes `:2771-3010`, `:3870-4020`, `:4040-4075`,
  `:4144-4185`, `:4287-4388`, `:4568-4601`, `:4666-4683`, `:4944-4957`, `:6362-6440`,
  `:6590-6790`, `:6860-6960`.
- `ref/AC4Coop/src/net.cpp` — kill ring `:437-472`, drain `:630-652`.
- `ref/AC4Coop/src/netstate.h` — `EntityState` `:139-166`, `EntityField` `:180-194`,
  `PlayerState` action block `:55-95`, `NET_PROTO_VER` `:117-119`.
- `ops/evidence/authority-model.md` — C2 decision `:89-114`, authority table rows 12/13/16.
- `ops/evidence/perf-budget.md` — `EntitySyncTick` budget `:33`, C2 conflict `:220-249`.
- `ops/evidence/RUN-2026-10-29-identity/phase1_log_24456.txt` — alias lines `:197-902`.
- `logs/crc_all.txt` — CRC→name table, queried for the observed alias ids (no hits).
- `COMBAT-FIELDS.md` — property-PID map (relevant to *what* combat state exists, not to
  aliases).
