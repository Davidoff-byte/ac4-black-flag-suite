# Static closures — R2-NIT-2, P2, P3, P4, P5, P6, C2-n2

Written 2026-11-09. These seven register rows were filed as "needs a run". Each is answered below
from code only: the decompiled binary (IDA, `AC4BFSP.exe.i64`, session `200c08be`, opened and closed
in this pass) and/or the source tree at
`ref/AC4Coop/src/{phase1.cpp,net.cpp,netstate.h}`.

Rules observed: every claim below is a **quote** from the tree, the decompile or the disassembly.
Anything that is arithmetic on quoted constants is labelled *(derived)*. Nothing here was observed
live, and nothing is marked closed that a quote does not settle.

Line numbers cited as `phase1.cpp:N` are the ones printed by `Select-String` in this pass. Where a
`Get-Content` slice at the same index disagreed with the `Select-String` number (the file splits
differently past ~line 9400), the quote is still verbatim and only the number is approximate; those
are written `phase1.cpp:~N`.

---

## 1. R2-NIT-2 (load-bearing) — `0x17114C0` return contract

**Claim under test:** `0x17114C0` returns 1 only when it resolved both factions, which is what lets
`HostilityToPlayer` treat a `1` as `HOST_YES` with no extra resolution.

**Use site** (`phase1.cpp:3745-3747`):

```cpp
        // Fast path: 0x17114C0 returns 1 only when it resolved BOTH factions itself, so a 1 here
        // is YES with no extra engine calls.  Subject first: (player, e).
        if (((BOOL(__cdecl*)(void*, void*))0x017114C0)((void*)player, (void*)e)) return HOST_YES;
```

**Decompile** (`C:\Users\Administrator\ac4-decomp\17114C0.c`, whole function, size 64):

```c
BOOL __cdecl sub_17114C0(int a1, int a2)
{
  int v2; // esi
  int v3; // eax

  v2 = sub_133A4C0(a1);
  v3 = sub_133A4C0(a2);
  return v2 && v3 && (unsigned __int8)sub_19017C0(v3, v2 + 20);
}
```

**Disassembly** (`tools.ida.disasm`, `0x17114C0`, 30 instructions) — this is the decisive evidence,
because it rules out the Hex-Rays `if (!a) return 0; return b;` → `a && b` folding artefact: the
return value is materialised as the constant 1, never as a pass-through of the callee's byte.

```
17114c8  call sub_133A4C0        ; v2 = faction(A)
17114d3  call sub_133A4C0        ; v3 = faction(B)
17114db  test esi, esi
17114dd  jz   short loc_17114FB  ; A unresolved -> 0
17114df  test eax, eax
17114e1  jz   short loc_17114FB  ; B unresolved -> 0
17114e3  lea  edx, [esi+14h]     ; &A[0x14]  (A's relation array)
17114e6  push edx
17114e7  push eax
17114e8  mov  ecx, esi
17114ea  call sub_19017C0
17114ef  test al, al
17114f1  jz   short loc_17114FB  ; relation miss -> 0
17114f3  mov  eax, 1             ; <-- the ONLY way to return non-zero
17114f8  pop  esi
17114f9  pop  ebp
17114fa  retn
loc_17114FB:
17114fb  xor  eax, eax           ; every failure path converges here
17114fd  pop  esi
17114fe  pop  ebp
17114ff  retn
```

So the return value is exactly `{0, 1}` and `1` requires **both** `test`-and-branch pairs to pass
and `sub_19017C0` to return non-zero.

**Both directions of the failed-resolution question** — `sub_133A4C0`
(`ac4-decomp\133A4C0.c`) returns 0 on every failure path:

```c
  if ( !a1 )
    return 0;
  v3 = (_DWORD *)sub_6F5F70(a1);
  v4 = v3;
  if ( v3 && sub_F916A0(v3) )
    return v4[41];                       // faction pointer; 0 if the entity has none
  ...
  v9 = *v6 & (v7 >> 31);                 // v7 < 0 => found; otherwise the mask is 0 => 0
```

`(v7 >> 31)` is 0 for a "not found" entry, so the fallback lookup yields 0; `v4[41]` yields 0 for an
entity whose faction slot is empty. `0x17114C0` is called with the same callee for both arguments, so
A-unresolved, B-unresolved and "entity has no faction" all take the same `jz → xor eax,eax` exit.

**Empty relation arrays** — `sub_19017C0` (`ac4-decomp\19017C0.c`) forwards to `sub_15DFF10`, whose
first test is the empty case:

```c
  v3 = *(_DWORD *)this + 4 * *(this + 3);
  if ( *(_DWORD *)this == v3 )
    return 0;                            // empty array => 0, never 1
```

and whose only non-zero exit is `return 1;` (it is a `char` function with two exits, 0 and 1).

**Verdict: claim HOLDS.** `1` ⇒ both factions resolved and A's relation array at `+0x14` contains
B's faction object. A failed resolution returns 0 in every direction. No fix needed in
`HostilityToPlayer`.

**Caveat, stated so it is not over-read:** this settles the *contract*. It does not settle what the
predicate answers for a real candidate body in a live world (relationship data loaded or not) — that
is HO-4, which stays open. Note also that `HostilityToPlayer`'s doc block says
`HOST_UNKNOWN == 0` / `HOST_NO == 1` / `HOST_YES == 2`, so the engine's `1` is mapped to
`HOST_YES == 2` by the `if`, not returned raw — no confusion between the two encodings.

**Status: CLOSED (static).**

---

## 2. P4 — `ApplyGuards` Life "min-clamp" vs the `0xFFFF` sentinel

**The premise in the spec is wrong, and that is the answer.** `ApplyGuards` writes no Life at all:
`Select-String -Path phase1.cpp -Pattern "Life"` over the whole of `ApplyGuards`
(`:5181-5530`) returns two **comments** (`:5391`, `:5529`) and no assignment. The clamp the spec
means ("C1") lives in the relayed-health path, `ApplyRelayedHealth` (`:5137-5180`), which
`ApplyGuards` calls at `:5365` (`ApplyRelayedHealth(es.objId, best, es);`), and it is a **max**
clamp, not a min clamp.

**Quotes** (`phase1.cpp:5137-5174`):

```cpp
static void ApplyRelayedHealth(uint64_t objId, Entity* e, const EntityState& es) {
    if (!DamageRelayEnabled()) return;
    if (!e || es.dead) return;                    // the host's death lane owns this body (below)
    if (MirrorKilledLocally(e)) return;           // already a corpse locally
    const int relayed = (int)(int16_t)es.hp;      // 0xFFFF -> -1 = kill
    if (relayed == 0) return;                     // absent/unchanged, never "life 0"
    const unsigned int ent = (unsigned int)e;
    if (relayed < 0) {
        ...                                       // death lane, returns
    }
    __try {
        unsigned int svc = CachedHealthForEntity(ent);
        ...
        const int cur = (int)*(int16_t*)(svc + 0x5C);         // signed: negative = dead
        if (cur < 0) return;                                  // never revive a corpse
        if ((*(unsigned int*)(svc + 0x60) & 0x01000000u) != 0) return;   // engine dead flag
        const int maxLife = (int)*(int16_t*)(svc + 0x5E);     // HostHpSvcValid proved 1..2000
        int want = relayed;
        if (want > maxLife) want = maxLife;                   // already at/over max: no write
        if (want <= 0 || want == cur) return;                 // idempotent: one write per real change
        ((int (__thiscall*)(void*, int))0x19FB4C0)((void*)svc, want);   // CSrvNPCHealth::SetLife
```

**Answer to the three questions.**

1. *What happens when the relayed value is `0xFFFF`?* `es.hp` is `unsigned short`; the cast
   `(int)(int16_t)es.hp` sign-extends `0xFFFF` to `-1`, and the very next branch
   `if (relayed < 0)` sends it to the death lane and returns. It never reaches the clamp.
2. *Signed or unsigned?* Every comparison on the Life value is **signed `int`**: `relayed < 0`,
   `cur < 0` (on `(int)*(int16_t*)(svc+0x5C)`), `want > maxLife` (both `int`), `want <= 0`. There is
   no unsigned comparison anywhere on this path. `HostHpSvcValid` (`:3356-3357`) bounds
   `maxLife` to `1..2000` on the raw `unsigned short`, which is why `maxLife` is a sane positive.
3. *Can a `0xFFFF` be clamped to a low positive and revive a corpse?* **No**, for three independent
   reasons, in this order: `relayed < 0` returns before the clamp; `cur < 0` and the engine dead-flag
   test return before the write; and `want <= 0` returns. A `0xFFFF` that somehow reached the clamp
   (only possible if the `relayed < 0` branch were reordered away *and* it were not sign-extended)
   would clamp to `maxLife ≤ 2000` and write a positive Life onto a corpse — that is exactly the
   revive the guard order prevents.

**Verdict: safe.** No fix required. **One-line hardening if the branch order is ever touched:** keep
`if ((unsigned short)es.hp == 0xFFFFu) return killLane();` as the first test, ahead of the sign test.

**Status: CLOSED (static).** (The spec sentence at `c2-implementation-spec.md:438-439` and §7-P4
should be amended: there is no min-clamp in `ApplyGuards`, and the max-clamp is downstream of a
sign test that already excludes the sentinel.)

---

## 3. P5 — does a kind-3 (kill) datagram advance `g_txSinceReset`?

**Yes.** The counter is incremented at the top of `EncodeEntityPacket`, which is the only entity-lane
encoder, and every datagram on that lane passes through it (`net.cpp:196-204`):

```cpp
    size_t EncodeEntityPacket(const EntityPacket& p, uint8_t* out, size_t cap) {
        if (cap < sizeof(EntityWireHeader)) return 0;
        // Symmetric epoch reset: the receiver drops its base when it sees a new epoch, so the two
        // tables can never drift apart.
        if (++g_txSinceReset > EPOCH_PACKETS) {
            std::memset(g_txShadow, 0, sizeof(g_txShadow));
            g_txSinceReset = 0;
            ++g_txEpoch;
        }
```

with `static const uint32_t EPOCH_PACKETS = 64;` (`net.cpp:113`) and `uint32_t g_txSinceReset = 0;`
(`net.cpp:111`).

The send path is single-entry: `SendEntities` is the only function that encodes and sends
(`net.cpp:829-856`):

```cpp
void SendEntities(const EntityPacket& p) {
    if (!g_enabled) return;
    const size_t n = EncodeEntityPacket(p, g_txBuf, sizeof(g_txBuf));   // [header][records]
```

and a kill record is built as an ordinary `EntityPacket` and handed to it — the guest lane
(`phase1.cpp:4782-4808`):

```cpp
    EntityPacket out;
    memset(&out, 0, sizeof(out));
    out.magic    = NET_ENTITY_MAGIC;
    ...
    out.count    = 1;
    out.ents[0].kind    = KIND_KILL;
    out.ents[0].objId   = objId;
    out.ents[0].hp      = 0xFFFF;
    ...
    Net::SendEntities(out);
```

(The host lane, `SendHealthEvent`, builds the identical `EntityPacket` with `out.ents[0].kind =
KIND_KILL` at `phase1.cpp:7269-7270` and is the same function's other caller; the send call itself is
one line past the quote range read here, and `SendEntities` is the only encoder+`sendto` in
`net.cpp`.)

**Consequence for S10's epoch assumption — the assumption is false in the direction that matters.**
S10 schedules the vanish re-announcement "on the host's epoch boundary". The boundary is reached
every 65 **encoded datagrams of any kind**, not every 65 snapshots:

- a kill burst shortens the wall-clock (and snapshot-count) interval to the next epoch boundary;
- the reset also does `memset(g_txShadow, 0, …)`, so the first snapshot after a kill burst is a
  **full-record** snapshot for every entity — a bandwidth spike immediately after combat;
- the guest's retry cadence `CLAIM_EPOCH_SNAPSHOTS = 64` (`phase1.cpp:4733-4735`, comment
  "EPOCH_PACKETS (net.cpp:109) - the retry fallback cadence only; not a wire constant") is a local
  *apply-pass* counter (`++at.skip`), not the wire epoch. The two 64s are not synchronised: wire
  epochs advance on sends (including kills), the retry counter advances on received snapshots.

So S10 must either (a) key the re-announcement on `g_txEpoch` directly (a value it can read, not an
assumption about what advances it), or (b) state that the boundary is "≤ 64 datagrams of any kind".
The register's "S10 epoch assumption" sentence should be amended to say kills **do** advance it.

**Status: CLOSED (static).** No observation needed.

---

## 4. P3 — the real snapshot rate

Two gates are in series on the host send path. Both are quoted.

**(a) The frame gate** — top of `EntitySyncTick` (`phase1.cpp:5684`, gate at `:5738-5740`):

```cpp
    static uint32_t tick = 0;
    if (++tick < 6) return;      // ~10 Hz throttle (60fps / 6)
    tick = 0;
```

`EntitySyncTick` is called once per frame (from the frame hook: `phase1.cpp:9418`,
`EntitySyncTick();   // host broadcasts entity transforms; peer mirrors them (synced worlds)`).

**(b) The `SnapshotHz` gate**, host branch only (`phase1.cpp:5811-5820`):

```cpp
        // Snapshot cadence, decoupled from the frame rate: sending the 7 KB EntityPacket every frame was
        // the whole bandwidth cost of this protocol. [Net] SnapshotHz (default 20).
        static uint64_t s_lastSnapMs = 0;
        uint64_t snapNow = GetTickCount64();
        uint32_t snapInterval = g_snapHz > 0 ? (1000u / (uint32_t)g_snapHz) : 0u;
        if (snapInterval == 0 || s_lastSnapMs == 0 || snapNow - s_lastSnapMs >= snapInterval) {
            s_lastSnapMs = snapNow;
            EntityPacket pkt;
            CaptureShips(pkt);
            CaptureGuards(pkt);   // append the characters after the ships
            if (pkt.count) Net::SendEntities(pkt);
        }
```

`g_snapHz` is the ini key (`phase1.cpp:148` `int g_snapHz = 20;` and the read at `phase1.cpp:10080`
`g_snapHz = GetPrivateProfileIntA("Net", "SnapshotHz", 20, Paths::Ini());`).

**Which one governs capture and send: both, in series — the slower one wins.** Capture *and* send sit
inside the `if`, so nothing is captured or sent on a frame that either gate rejects. Effective rate
*(derived)*:

```
effective Hz = min( fps / 6 , g_snapHz )
```

- 60 fps → 6 frames = 100 ms → **10.0 Hz** (the 50 ms `SnapshotHz` interval is always already
  satisfied, so the 20 Hz key **never binds**).
- 30 fps → 6 frames = 200 ms → **5.0 Hz**.
- only above ~120 fps does the key bind: 144 fps → 6 frames = 41.7 ms < 50 ms → **20 Hz**.

So the `[Net] SnapshotHz` key **is used on that path** (quoted above — it is the second gate, not
dead code), but at 60 and 30 fps it is not the limiter; the 6-frame counter is. The spec's "65 encode
calls at 20 Hz ≈ 3.25 s / at `EntitySyncTick` ~10 Hz ≈ 6.5 s" therefore resolves to **≈6.5 s at
60 fps** and **≈13 s at 30 fps** for 65 passes.

**Byte cost per second** *(derived from the encoder, `net.cpp:255-263` and the chunk constants
`net.cpp:120-125`)*. Record = 52 B measured; `ENTITY_CHUNK_MAX = 1400`, `ENTITY_WIRE_HEADER_SIZE =
32`, `ENTITY_CHUNK_DATA = 1368`; one 32 B header per chunk; chunks =
`ceil(50 × records / 1368)`.

| case | records | record bytes | chunks | wire bytes/snapshot | @10 Hz | @5 Hz |
|---|---|---|---|---|---|---|
| ≤128 entities @ 52 B (worst case) | 128 | 6,656 | 5 | 6,816 | **68,160 B/s** | **34,080 B/s** |
| default `SyncMaxEntities=32` @ 52 B | 32 | 1,664 | 2 | 1,728 | 17,280 B/s | 8,640 B/s |
| 128 corpses, steady state (17 B: `16 + EF_DEAD`) | 128 | 2,176 | 2 | 2,240 | 22,400 B/s | 11,200 B/s |

The third row is the realistic corpse cost and follows from §5 below: a settled corpse's record is
`16` fixed + `1` (`EF_DEAD`) once position and quaternion stop changing.

**Status: CLOSED (static).** No run is needed for the rate or the byte cost; the only live number
that stays unmeasured is the *ragdoll lifetime* (how many passes a corpse remains enumerable), which
is P2's/U-new-1's residual.

---

## 5. P2 — is a corpse packed on every capture pass?

**Two separate answers, and both are "no dedupe on the record".**

**(a) The `[Cap]` line is deduped per entity pointer** (`phase1.cpp:4299-4306`):

```cpp
    if (es.dead) {
        static void* s_capDead[64];
        static int   s_capDeadN = 0;
        bool seen = false;
        for (int cq = 0; cq < s_capDeadN; ++cq) if (s_capDead[cq] == e) { seen = true; break; }
        if (!seen && s_capDeadN < 64) {
            s_capDead[s_capDeadN++] = e;
            L("[Cap] ent=%08X dead=1 ai=%08X (captured into the snapshot)\n", e, ai);
        }
    }
```

Note for the oracle: this is a 64-slot table that never recycles, so corpse #65 of a process logs
nothing at all — the `[Cap] dead=1` line under-counts in any long session.

**(b) The record emission is NOT deduped — the encoder re-sends a dead body every pass, by design**
(`net.cpp:234-248`):

```cpp
                // C2 §2.1: the dead bit is a LEVEL, not a delta. A corpse whose other fields have
                // stopped changing would otherwise be omitted entirely (mask == 0) and its death
                // would survive only through the epoch re-baseline. `|| e.dead != 0` re-sends the bit
                // on every snapshot while dead; the `!=` term still fires 1 -> 0 on resurrection,
                // which is the only way a body may come back.
                if (e.dead != sh->st.dead || e.dead != 0u) mask |= EF_DEAD;
                ...
            // Nothing changed since the last packet: omit the record entirely (0 bytes instead of a
            // 16-byte stub). Absence is safe - ApplyGuards/ApplyShips only drive what is present.
            if (mask == 0) continue;
```

`e.dead != 0u` forces `mask != 0` for any dead body, so `if (mask == 0) continue;` can never skip a
corpse. A dead body is emitted **every** pass in which it is captured, at 17 B minimum
(`16` fixed + `1` for `EF_DEAD`), 45 B while it is still falling (`+EF_POS 12`, `+EF_QUAT 16`).

The capture side does not filter corpses either: the gate quoted in `CaptureGuards` is
`if (!skel || !bhvC) continue;` (`phase1.cpp:4541`) plus the proximity/selection logic — there is no
`dead` test between the gate and `EmitGuardEntity(pkt, count, i, e, bhvC, hc, px, py, pz, nowMs);`
(`:4544`), and `EmitGuardEntity` ends with `++count; ++s_scopeSent;` (`:4307-4309`).

**Consequence for `C2-m3`'s chunk-residency claim:** the claim is correct, and it is now settled from
code rather than from ragdoll lifetime — a corpse that is captured occupies a record in *every*
snapshot, so it is a permanent chunk resident for as long as the capture gate accepts it. The
residency is caused by `net.cpp:242`, not by an accident of the capture loop, so ageing corpses out
must be done in the encoder or the capture selection (the register's fix #6), not by hoping the delta
encoder will drop them. The only remaining live unknown is how long the capture gate keeps accepting
the body (ragdoll lifetime) — that is the *duration*, not the *behaviour*.

**Also corrected here:** the register's parenthetical "2 datagrams at >80 corpses" does not follow
from the constants. With 52 B records and `ENTITY_CHUNK_DATA = 1368`, one chunk holds 26 records, so
80 corpses is 4 chunks (2 chunks ≈ 52 corpses). The direction of the finding is unchanged.

**Status: CLOSED (static).**

---

## 6. P6 — promotion-scan cost at 256 claims

**First, a fact the row does not state: the promotion scan does not exist in the tree.** `grep` for
every use of `s_gktAttempt` returns only the table, `GktAttemptSlot`, `GktAttemptClear` and one call
site (`phase1.cpp:4740-4770`, `:5389`); `CaptureGuards` never walks the claim table. So P6 is the
cost of the *specified* §1.6 scan, and the answer has to be conditional on how it is written.

**The specified shape** (`c2-implementation-spec.md:162-173`): "On every `CaptureGuards` pass, for
each claim: … If the body is **no longer accepted** by the capture gate this pass and
`vanishSent == false` …". That is a 256-entry walk per capture pass.

**Cost, two implementations** *(derived)*:

| implementation of "is the body still accepted" | work per pass | verdict |
|---|---|---|
| membership test against the pass's own accepted set (`ScopeSel sel[256]` / `usedEnt[]`, both already built) | 256 iterations × (1 word compare + 1 flag write) ≈ 10³ scalar ops, 4 KiB of table touched (64 cache lines) — **< 1 µs** | negligible |
| re-run the capture gate per claim (`1 + ≤96` component reads per claim) | 256 × ~96 ≈ **24.6 k pointer derefs** — the same order as the whole entity walk at N=250 (`250 × 98 = 24.5 k`) | doubles the capture cost — **needs a bound** |

**Against `perf-budget.md`:** §A.4 rule 4 sets the per-tick envelope (`≤32 emitted, ≤256 candidates`)
and rule 5 says verbatim: *"No linear table scan on a per-tick path above 256 entries."* A 256-entry
walk is exactly at that ceiling — compliant at the specified bound, and non-compliant the moment the
claim table is enlarged.

**Verdict: negligible / acceptable, provided the scan is a membership test against the set the
capture already collected, and the table stays at 256.** The bound to write into the spec is: *the
promotion scan must not re-evaluate the capture gate; it may only test membership in the pass's
already-collected selection.*

**Status: CLOSED (static) for the cost; the "do not re-run the gate" constraint is a spec amendment,
not an observation.**

---

## 7. C2-n2 — `GktAttemptSlot` keying

**Quotes** (`phase1.cpp:4740-4758`):

```cpp
static GktAttempt& GktAttemptSlot(uint64_t objId, unsigned int ent) {
    for (int i = 0; i < s_gktAttemptN; ++i) {
        if (objId) { if (s_gktAttempt[i].objId == objId) return s_gktAttempt[i]; }
        else       { if (s_gktAttempt[i].objId == 0 && s_gktAttempt[i].ent == ent) return s_gktAttempt[i]; }
    }
    int slot;
    if (s_gktAttemptN < 256) {
        slot = s_gktAttemptN++;
    } else {
        slot = s_gktAttemptNext % 256;
        ++s_gktAttemptNext;
    }
    s_gktAttempt[slot].objId     = objId;
    ...
```

and the clear path, which frees no slot (`:4762-4771`), with the code's own note at `:4759-4761`:

```cpp
// Settlement resets the counters in place (the slot stays allocated and keyed, at zero): dropping the
// key would let a rebind to a different body inherit nothing anyway, and re-creating it costs a scan.
```

**The four confirmations asked for:**

1. *Round-robin at 256?* Yes: `slot = s_gktAttemptNext % 256; ++s_gktAttemptNext;` — a single
   monotonically incremented cursor mod 256, so eviction order is fixed and stale slots are reused in
   allocation order, not by age.
2. *`objId==0` keyed on `(0, ent)`?* Yes, quoted above — but **that branch is unreachable at
   present**: the only call site is under `if (es.dead && es.objId && !GktAlreadyPushed(es.objId,
   (unsigned int)best))` (`phase1.cpp:5379`, `GktAttempt& at = GktAttemptSlot(es.objId, dent);` at
   `:5389`), so `objId == 0` never reaches `GktAttemptSlot`. The pointer-alias hazard in the `(0,ent)`
   branch is latent, not live.
3. *`attempts=` is not monotonic?* Correct, once a slot is evicted: the new owner starts at `n = 0`,
   and the evicted claim's next retry also starts at `n = 0` because its row was overwritten.
4. *At what claim count does it actually misbehave?* **The 257th distinct claim.** Below 256 distinct
   claims the table only appends (`s_gktAttemptN++`) and no row is ever lost; at 257 the first
   overwrite of slot 0 happens. Because `GktAttemptClear` resets in place and never frees keys, every
   body that ever received a claim keeps its slot for the rest of the session, so "256 claims" is a
   lifetime total, not a concurrent one.

**Is 257 reachable in a normal session?** *(derived, from the capture cap)*. Claims are created one
per distinct `(objId)` per dead record the guest applies, and a snapshot can carry at most
`SyncMaxEntities` records — default 32 (`perf-budget.md` §A.4 rule 4, `SyncMaxEntities()` at
`phase1.cpp:4068-4073`, clamped to `MAX_SYNC_ENTITIES = 128`, `netstate.h:155`). So:

- within one engagement: bounded by ~32 corpses per snapshot → **not reachable**;
- across a session: 256 / 32 ≈ **8 full captures' worth of distinct corpses** reaches the ceiling.
  A session that kills 257 distinct guards — several fort/patrol clears — **does** reach it, and the
  first body evicted loses its terminal-attempt guarantee (C2-M2's `terminal` state can then never
  be reached for it: `n` restarts from 0 and the body is retried again).

So: not a per-fight bug, a session-length bug. The fix is unaffected by this analysis (`GktAttemptClear`
should free/`objId=0` the key, or the table should key on a hash), but the *severity* is "long
session", not "any session".

**Status: CLOSED (static).**

---

## Summary

| id | question | verdict | status |
|---|---|---|---|
| R2-NIT-2 | does `0x17114C0` return 1 only when both factions resolved? | **claim HOLDS** — `jz → xor eax,eax` on either null, `mov eax,1` only after the relation hit | CLOSED (static) |
| P4 | `0xFFFF` vs the Life clamp | **safe** — no min-clamp exists; `relayed < 0` and signed `cur < 0` return before the max-clamp | CLOSED (static) |
| P5 | does a kill advance `g_txSinceReset`? | **yes** — `++g_txSinceReset` is in `EncodeEntityPacket`, the only encoder | CLOSED (static) |
| P3 | the real snapshot rate | `min(fps/6, SnapshotHz)` → **10 Hz @60 fps, 5 Hz @30 fps**; 68,160 B/s worst case | CLOSED (static) |
| P2 | corpse packed every pass? | **yes** — `|| e.dead != 0u` forces a record; the `[Cap]` dedupe is log-only | CLOSED (static) |
| P6 | promotion-scan cost at 256 | **negligible** (≈10³ ops) as a membership test; **2× the capture** if it re-runs the gate | CLOSED (static) |
| C2-n2 | `GktAttemptSlot` keying | round-robin at 256, `(0,ent)` branch unreachable, misbehaves at the **257th distinct claim** (session-length, not per-fight) | CLOSED (static) |

Nothing in this pass needed a live capture. The items that remain observation-only in the same
neighbourhood, and are **not** closed here: HO-4 (what the predicate answers for real bodies),
C2-n1 (`dead=1, hp=50` pass), C2-n3 (which predicate won), P7 (capture corpus), and the ragdoll
lifetime that P2/P3 still cite as the *duration* constant.
