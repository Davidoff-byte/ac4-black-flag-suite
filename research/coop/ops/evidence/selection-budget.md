# X3 — Entity selection and packet budget

Scope: which entities go on the wire, in what order, where the cap is applied, and what the real
byte budget is. All quotes are `file:line` from `ref/AC4Coop/src/` (read-only audit; no code changed).

Verdict in one line: **selection is already deterministic and nearest-to-peer first for guards, but the
cap is a silent prefix truncation with no counter, ships are selected by a different (unordered) rule,
and the "7184 B packet" (the **pre-proto-11** `EntityPacket`; **6,672 B** since proto 11) is not the send cap — the send cap is the 128-record count cap.**

---

## 1. Trace: how a packet is built

### 1.1 Entry point

`EntitySyncTick()` (`phase1.cpp:4813`) is host-only for capture:

```cpp
4936:            EntityPacket pkt;
4937:            CaptureShips(pkt);
4938:            CaptureGuards(pkt);   // append the characters after the ships
4939:            if (pkt.count) Net::SendEntities(pkt);
```

`CaptureShips` writes the header and resets `count` (`phase1.cpp:2273-2274`):

```cpp
2273: static void CaptureShips(EntityPacket& pkt) {
2274:     pkt.magic = NET_ENTITY_MAGIC; pkt.protoVer = NET_PROTO_VER; pkt.count = 0;
2277:     if (!ShipSyncEnabled()) return;
```

`CaptureGuards` then appends at `pkt.count` (`phase1.cpp:3549`):

```cpp
3549:     uint32_t count = pkt.count;   // append after the ships (kind=1)
```

So the packet is ordered **[ships…, guards…]**, and ships consume the budget *before* any guard is
considered.

Send cadence (`phase1.cpp:4928-4935`), default `g_snapHz = 20` (`phase1.cpp:148`):

```cpp
4933:        uint32_t snapInterval = g_snapHz > 0 ? (1000u / (uint32_t)g_snapHz) : 0u;
4934:        if (snapInterval == 0 || s_lastSnapMs == 0 || snapNow - s_lastSnapMs >= snapInterval) {
```

### 1.2 Ships — list, order, filters

Source list: the naval manager's own array, indexed by `i`, count read at `mgr+0x3EE`
(`phase1.cpp:2278-2280`):

```cpp
2278:     void* mgr = GetNavalManager();
2279:     if (!mgr || !readable((char*)mgr + 0x3E8, 8)) return;
2280:     unsigned short n = *(unsigned short*)((char*)mgr + 0x3EE);
2398:         for (int i = 0; i < (int)n && count < (uint32_t)MAX_SYNC_ENTITIES; ++i) {
```

Filters, in order:

```cpp
2400:             if (!ent || *(uint32_t*)ent != 0x01E4A128u) continue;      // vtable = ship
2511:             if (ent == localShip) continue;   // skip the Jackdaw (synced via g_ghostShip)
2513:             if (!IsRelevantToPeer(ent->m_GlobalMatrix.M41, ent->m_GlobalMatrix.M42, ent->m_GlobalMatrix.M43,
2514:                                   g_shipRelevanceRadiusM)) continue;
```

`IsRelevantToPeer` (`phase1.cpp:141-147`) fails **open** when the peer position is unknown:

```cpp
141: static bool IsRelevantToPeer(float x, float y, float z, float radiusM) {
142:     if (!g_peerPosValid || radiusM <= 0.0f) return true;
146:     return (dx * dx + dy * dy + dz * dz) <= (radiusM * radiusM);
```

Radius default 1000 m (`phase1.cpp:139`). **There is no sort and no distance ranking for ships** — they
are emitted in naval-manager index order until the cap. No tie-break exists because there is no ordering.

### 1.3 Guards — list, order, filters, cap

Candidate walk is the world entity list (`phase1.cpp:3547-3549`):

```cpp
3547:     BaseBigArray<Reference>& ents = world->m_EntityManager.m_Entities;
3548:     int nobj = ents.GetSize();
```

Reference point for relevance/scope (`phase1.cpp:3553-3557`) — the **peer** when known, else the local
player:

```cpp
3554:     float refX = px, refY = py, refZ = pz;
3555:     if (g_peerPosValid) { refX = g_peerPos[0]; refY = g_peerPos[1]; refZ = g_peerPos[2]; }
3556:     const float scopeR  = (float)SyncRadiusM();
3557:     const float scopeR2 = scopeR * scopeR;
```

Per-candidate filters (in evaluation order):

```cpp
3641:                 if (!aiPre || !hpPre || !readable(aiPre, 0xC0)) continue;      // human + health service
3713:             const bool nearHost = (dx*dx + dy*dy + dz*dz) <= (80.0f * 80.0f);
3714:             if (!nearHost && !IsRelevantToPeer(x, y, z, g_relevanceRadiusM)) continue;
3722:             if (scopeR2 > 0.0f && sd2 > scopeR2) continue;                     // SyncRadiusM (default 60)
3723:             ++s_scopeInRadius;
3724:             if (selN < SCOPE_SEL_CAP) {
3725:                 ScopeSel& c = sel[selN++];
3726:                 c.d2 = sd2;
3727:                 c.objId = hc->GetObjectID();   // tie-break only; the emit pass re-reads it
3728:                 c.idx = i;
3729:             }
```

`SCOPE_SEL_CAP = 256` (`phase1.cpp:3181`). **Note `3724`: once 256 in-radius candidates are collected,
further candidates are silently not collected — the 256 are whichever the entity list happened to
enumerate first.**

Ordering is a deterministic insertion sort by squared distance, then objId, then list index
(`phase1.cpp:3183-3187`, `3734-3739`):

```cpp
3183: static inline bool ScopeLess(const ScopeSel& a, const ScopeSel& b) {
3184:     if (a.d2 != b.d2) return a.d2 < b.d2;          // nearest to the peer first
3185:     if (a.objId != b.objId) return a.objId < b.objId;   // stable, machine-independent tie-break
3186:     return a.idx < b.idx;                          // last resort: the capture's own order
3187: }
...
3734:         for (int a = 1; a < selN; ++a) {
3735:             const ScopeSel v = sel[a];
3736:             int b = a - 1;
3737:             while (b >= 0 && ScopeLess(v, sel[b])) { sel[b + 1] = sel[b]; --b; }
3738:             sel[b + 1] = v;
3739:         }
```

Cap application + emit (`phase1.cpp:3740-3741`):

```cpp
3740:         const int maxEmit = SyncMaxEntities();
3741:         for (int s = 0; s < selN && s < maxEmit && count < (uint32_t)MAX_SYNC_ENTITIES; ++s) {
```

`SyncMaxEntities()` default **32**, clamped to `MAX_SYNC_ENTITIES` (`phase1.cpp:3332-3341`):

```cpp
3336:         v = (int)GetPrivateProfileIntA("Coop", "SyncMaxEntities", 32, Paths::Ini());
3338:         if (v > MAX_SYNC_ENTITIES) v = MAX_SYNC_ENTITIES;
```

Re-resolution inside the emit loop can still skip a candidate (`phase1.cpp:3745-3762`): a body that
vanished mid-capture, no skeleton vtable `0x01E41E58`, or no `BhvGenericNPC` vtable `0x026E34D8` is
dropped — and the loop does **not** backfill from `sel[maxEmit…]`, so a skip reduces the packet by one.

### 1.4 Byte-level encoding

`net.cpp:138-211`. Record layout: 16 B fixed (`key` u32, `kind` u8, `idKind` u8, `mask` u16,
`wireId` u64 — `net.cpp:199-203`) plus masked fields. Unchanged records are omitted entirely
(`net.cpp:182`):

```cpp
182:            if (mask == 0) continue;
...
198:            if (o + need > cap) break;   // full: send the records that fit; h.count is patched to `written` below
```

`need` is computed from the mask before writing (`net.cpp:189-197`), so there is no overflow —
truncation is clean.

---

## 2. Real budget (computed)

### 2.1 Sizes

| Item | Bytes | Source |
|---|---|---|
| Wire header | 20 | `netstate.h:197-205`, `ENTITY_WIRE_HEADER_SIZE = 20` |
| Record, fixed part | 16 | `net.cpp:199-203` |
| Optional fields, all set | 42 | POS 12 + QUAT 16 + ACTION 4 + HULLHP 4 + HP 2 + ARCH 2 + DEAD 1 + STAGE 1 (`net.cpp:190-197`) |
| **Record, worst case** | **58** | `netstate.h:206-209` ("true worst case is 16 + 42 = 58") |
| Record, moving guard (POS+QUAT) | 16+12+16 = **44** | 58 − HP2 − ARCH2 − DEAD1 − STAGE1 − ACTION4 − HULLHP4 |
| Record, POS only (+arch) | 16+12+2 = **30** | dispatch's "typical" case |
| Record, unchanged | **0** (omitted) | `net.cpp:182` |
| `sizeof(EntityPacket)` decoded | 16 + 128×56 = **7184** | 128 × (4+1+1+1+1+12+16+4+4+8+2+2) |

`ENTITY_WIRE_RECORD_MAX` is `16 + 50 = 66` (`netstate.h:209`) — deliberate headroom, **not used by the
encoder** (the encoder sums `need` from the mask).

### 2.2 Which limit actually binds

```cpp
net.cpp:104:    uint8_t    g_txBuf[16384];
net.cpp:591:    const size_t n = EncodeEntityPacket(p, g_txBuf, sizeof(g_txBuf));
```

The encode cap is **16384**, not 7184. The receive buffer matches (`net.cpp:374`, `char buf[16384]`).
7184 was only `sizeof(EntityPacket)` **before proto 11** (**6,672 B** since) — the decoded form, never a transmit limit.

Records that fit in the byte budget:

- 16384 − 20 = **16364 B** available for records.
- 16364 / 58 = **282** records (58×282 = 16356; 283 would need 16414).
- 16364 / 44 = **371** records (44×371 = 16324).
- 16364 / 30 = **545** records (30×545 = 16350).

Against the nominal 7184 figure: 7164 B available → 58 B: **123** (123×58 = 7134; 124×58 = 7192 >
7164); 44 B: **162**; 30 B: **238**.

But `MAX_SYNC_ENTITIES = 128` (`netstate.h:127`) is enforced on the capture side (`phase1.cpp:2398`,
`3741`) **and** on the decode side (`net.cpp:302`):

```cpp
302:        if (h.count > (uint32_t)MAX_SYNC_ENTITIES) return fail(DEC_COUNT);
```

**Answer: the maximum number of entities per packet is 128, and the binding limit is the count cap, not
bytes** — 282 worst-case records would fit in 16 KiB, so a byte-truncation (`net.cpp:198`) is
unreachable at ≤128 records. Worst-case wire size = 20 + 128×58 = **7444 B** (larger than the 7184 B
decoded struct, because per-record `mask`(2) + `kind`(1) + `idKind`(1) + `wireId`(8) exceeds the fields
it replaces).

If someone later "corrects" the buffer down to 7184, the cliff is at **123** worst-case records.

### 2.3 Throughput at the send rate

`g_snapHz = 20` → 1000/20 = 50 ms interval (`phase1.cpp:148`, `4933`).

| Case | Records/packet | Records/s | Bytes/s (worst 58 B) | Bit/s |
|---|---|---|---|---|
| Hard ceiling (count cap) | 128 | 20 × 128 = **2560** | 148,480 | **1.19 Mbit/s** |
| Ships only, saturating | 128 | 2560 | 148,480 | 1.19 Mbit/s |
| Default guards (`SyncMaxEntities=32`) | 32 | **640** | 37,120 | **297 kbit/s** |
| Same, moving guard @44 B | 32 | 640 | 28,160 | 225 kbit/s |

Add the player lane (`PlayerState`, `netstate.h:32-113`) on every frame — separately budgeted, not
counted here. Practical steady state is far below these numbers because of delta omission
(`net.cpp:182`, 5 cm / 0.3° quantisation at `net.cpp:168-171`): a standing crowd costs ~0 B/s.

---

## 3. What happens today when more qualifies than fits

Four distinct cap sites, none of which reports a drop:

1. **Ships — silent prefix truncation.** `phase1.cpp:2398`
   `count < (uint32_t)MAX_SYNC_ENTITIES` ends the loop. Ships beyond the 128th are never visited; no
   log, no counter, and no notion of which ship matters (no distance ranking at all).
2. **Guards — capture-side truncation at 256 candidates.** `phase1.cpp:3724` `if (selN < SCOPE_SEL_CAP)`
   simply stops recording. The set that survives is determined by entity-list enumeration order, which
   the code itself calls unstable (`phase1.cpp:3405-3406`: "m_Entities ordering is not stable across
   frames or machines"), so *which* 256 survive is not even stable frame-to-frame when more than 256
   bodies are in radius.
3. **Guards — emit-side truncation at `SyncMaxEntities` (32) and the packet count.** `phase1.cpp:3741`.
   The survivors are the nearest-by-sort, so this one *is* deterministic. The rest are dropped with no
   record. There is no round-robin and no aging: a body that stays at rank 33 is dropped every tick
   (20 Hz) for as long as it stays there — **starvation, not loss**.
4. **Bytes — truncation in the encoder.** `net.cpp:198` `break`, then
   `net.cpp:149` / `228-229`: `h.count` is patched to the written count. The tail is dropped silently.
   The only instrumentation is a 3-second text line (`net.cpp:598-603`):

   ```cpp
   600:        wsprintfA(m, "[Net] entwire pkt=%u B sent=%u/%u full=%u/%u\n",
   601:                  (unsigned)n, (unsigned)g_wireRecs, (unsigned)p.count,
   602:                  (unsigned)g_wireFullRecs, (unsigned)g_wireRecs);
   ```

   `sent=written/captured` shows the ratio but not *why*, and there is no monotonic counter a test can
   assert on.

State the honest summary: **truncation, deterministic for guards, arbitrary for ships, silent
everywhere, and never round-robin.**

---

## 4. Proposed deterministic selection policy

Two peers must agree on the set from the same inputs. Guards already sort by
`(d², objId, idx)`; ships have no order at all, and the 256-entry scratch buffer makes the guard set
depend on list order when oversubscribed.

### 4.1 Policy

For each lane independently, with a single shared budget B = `SyncMaxEntities` (clamped 1..128):

1. **Collect without a silent cap.** Replace the `if (selN < SCOPE_SEL_CAP)` gate with a
   keep-worst-and-replace (max-heap of size B, or insert-then-evict-the-largest). Collection cost stays
   O(candidates × log B); memory stays B entries. This removes the enumeration-order dependency
   entirely: only the B best survive, whatever order they were seen in.
2. **Order key = (bucket, d², objId, idx)** where
   `bucket = (uint32_t)(d² / (R/NBUCKETS)²)` with `R = SyncRadiusM`, `NBUCKETS = 8`. Bucketing first
   makes the set stable against float noise in `d²` (a body jittering across a bucket edge at
   rank B still loses the same tie-break), and makes the selection legible in logs ("nearest 12 in
   bucket 0, 20 in bucket 1").
3. **Tie-break, explicitly and in this order:** `d²` ascending → `objId` ascending (0 → treat as
   `UINT64_MAX`, i.e. never ahead of an identified body) → `arch` ascending → `key` (host stable slot)
   ascending. Drop the raw list index from the key: it is not identical across peers, so it can never be
   part of an agreement rule.
4. **Ships use the same key** (`d²` to the peer, then handled objId, then naval index only as the final
   never-reached fallback). This is the actual change: ships currently have no ranking, so a 900 m
   sloop can occupy a slot ahead of a 20 m brig.
5. **Budget split across lanes:** ships and guards share the 128 count. Fix the split rather than
   letting ships-first starve guards: reserve `Smax = min(16, 128)` for ships (default
   `ShipRelevance` set is sparse — `phase1.cpp:139` uses 1000 m) and give the remaining
   `128 − Smax` to guards, then let guards reclaim unused ship slots in a second pass. Deterministic
   because the reservation is a constant, not a race.
6. **Optional anti-starvation (off by default):** if a body has been `dropped` for N consecutive
   snapshots, promote it one bucket. This is *not* deterministic across peers unless the counter is
   itself a function of time the peers agree on, so it must be gated behind a flag and never enabled in
   a test that asserts set equality. Determinism first.

### 4.2 Counters that make the choice observable

Per lane, per snapshot, exposed in one `[Sel]` line at ≤1 Hz plus monotonic totals:

| Counter | Meaning | Assertion a test can make |
|---|---|---|
| `cand` | candidates walked | population sanity |
| `inRadius` | passed the radius gate | scope works |
| `eligible` | passed the class/skeleton/AI/health gate | not a filter bug |
| `selected` | written into `sel[]` before the budget | `selected ≥ emitted` |
| `emitted` | actually packed | `emitted ≤ B` |
| `sent` | actually on the wire after `net.cpp:198` | `sent == h.count` |
| `droppedBudget` | eligible but ranked past B | `droppedBudget = eligible − emitted` (identity) |
| `droppedSkip` | selected but re-resolve/`vanished` | explains `emitted < selected` |
| `droppedBytes` | encoder `break` (`net.cpp:198`) | must be **0** while B ≤ 128; a non-zero value is a budget regression |
| `budgetUsed` / `budgetMax` | bytes and B | the arithmetic in §2.2, live |
| `droppedStreakMax` | longest consecutive-drop run (anti-starvation probe) | starvation is visible without a human |

The identity `eligible = emitted + droppedBudget + droppedSkip` (plus `droppedBytes` on the wire side)
is what makes the cap decidable: any packet where it does not hold is a bug, and it holds without
reference to frame rate or content.

---

## 5. UNPROVEN

- **U1** — `ComputeSceneKey` / `computeSceneKey` (`phase1.cpp:1074`) definition was not read; the claim
  that `sceneKey` is a packed world cell rests on the `netstate.h:37` comment only.
- **U2** — Whether `m_Entities` enumeration order is stable *within one process between frames* is
  asserted by the comment at `phase1.cpp:3405-3406`, not measured here.
- **U3** — No test or log was run: every number in §2 is arithmetic from the constants
  (`MAX_SYNC_ENTITIES=128`, header 20, max record 58, `g_snapHz=20`, `g_txBuf=16384`), not a measured
  capture. The `[Net] entwire` line (`net.cpp:600`) would confirm `pkt=` bytes empirically.
- **U4** — `EntityState` = 56 B is derived by summing `#pragma pack(1)` fields; no `static_assert` on it
  was found, so the 7184 figure is arithmetic, not a compiler guarantee.
- **U5** — The real MTU path is unverified: 7444 B in one `sendto` (`net.cpp:593`) will be IP-fragmented
  (1472 B payload on a 1500 B MTU). Whether AC4's UDP path tolerates that loss profile was not tested,
  and there is no `IP_MTU_DISCOVER`/fragmentation guard in the code. A single lost fragment kills the
  whole snapshot.
- **U6** — The claim that ships are unranked is from the loop at `phase1.cpp:2398-2520`; the tail of that
  loop (2520+) was not read in full, so a later sort/filter cannot be fully excluded.
