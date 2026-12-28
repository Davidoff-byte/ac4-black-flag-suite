# M1 — entity-chunk reassembler resets on an OLDER seq

Status: CURRENT evidence. Verdict: **M1 CONFIRMED.**
Source of truth: git HEAD, not the working tree.
Repo `ref/AC4Coop` @ `HEAD = 5f4b1a5` ("PROTO 11: add PlayerState.shipMaxHP …").
Files: `src/net.cpp` (all line numbers below are HEAD line numbers), `src/netstate.h`.
(Note: the dispatch path `bf-coop/src/net.cpp` does not exist; the netcode lives in the nested
repo `bf-coop/ref/AC4Coop`. That repo's own HEAD was used.)

---

## 1. The reassembler, quoted

### 1a. State and constants (`src/net.cpp`)

```
 117:     static const int ENTITY_CHUNK_MAX       = 1400;                              // UDP payload budget
 118:     static const int ENTITY_CHUNK_DATA      = ENTITY_CHUNK_MAX - ENTITY_WIRE_HEADER_SIZE; // 1368 B records/chunk
 119:     static const int ENTITY_CHUNK_MAX_TOTAL = 16;                                // g_txBuf/1368 = 12, 16 is headroom
 120:     static const uint64_t ENTITY_CHUNK_TIMEOUT_MS = 1000;   // drop an incomplete set after 1 s
```

```
 130:     // Receiver reassembly: one in-flight snapshot (seq is monotonic; a new seq discards the old one).
 131:     struct RxAssembly {
 132:         uint32_t seq;
 133:         uint32_t epoch;
 134:         uint16_t chunkTotal;
 135:         uint16_t receivedMask;   // bit i set once chunk i has arrived
 136:         uint32_t receivedBytes;  // record bytes buffered so far
 137:         uint64_t firstMs;        // first chunk arrival (bounded drop)
 138:         bool     active;
 139:         uint8_t  data[16384];    // header + record region (reassembled)
 140:     };
 141:     RxAssembly g_asm;
```

`EntityWireHeader` is `#pragma pack(push,1)`, 4+4+4+4+4+8+2+2 = **32 bytes**
(`src/netstate.h:208-220`, `ENTITY_WIRE_HEADER_SIZE = 32`). So `ENTITY_CHUNK_DATA = 1400 - 32 = 1368`
and the record-region capacity of `g_asm.data` is `16384 - 32 = 16352` bytes.

### 1b. Decoder entry / fast path (`src/net.cpp:381-400`)

```
 381:     DecodeReason DecodeEntityChunk(const uint8_t* in, size_t len, EntityPacket& out, DecodeReason* why) {
 384:         if (len < sizeof(EntityWireHeader)) return fail(DEC_SHORT);
 385:         EntityWireHeader h{};
 386:         std::memcpy(&h, in, sizeof(h));
 387:         if (h.magic != NET_ENTITY_MAGIC) return fail(DEC_MAGIC);
 388:         if (h.protoVer != NET_PROTO_VER) return fail(DEC_PROTO);
 389:         if (h.chunkTotal == 0 || h.chunkTotal > ENTITY_CHUNK_MAX_TOTAL) return fail(DEC_MASK);
 390:         if (h.chunkIndex >= h.chunkTotal) return fail(DEC_MASK);
 391:         if (h.count > (uint32_t)MAX_SYNC_ENTITIES) return fail(DEC_COUNT);
 392:
 393:         const size_t hdr = sizeof(h);
 394:         const size_t chunkBytes = len - hdr;
 395:
 396:         // Fast path: a single-chunk snapshot (the common case) decodes straight out of the datagram.
 397:         if (h.chunkTotal == 1) {
 398:             if (!DecodeEntityPacket(in, len, out, why)) return *why;   // reason already set
 399:             return DEC_OK;
 400:         }
```

### 1c. THE RESET CONDITION (`src/net.cpp:402-418`) — this is M1

```
 402:         // Multi-chunk: reassemble. A new seq, or an incomplete set that has aged out, discards the old.
 403:         const uint64_t now = GetTickCount64();
 404:         if (g_asm.active && (h.seq != g_asm.seq || (now - g_asm.firstMs) > ENTITY_CHUNK_TIMEOUT_MS)) {
 405:             std::memset(&g_asm, 0, sizeof(g_asm));
 406:         }
 407:         if (!g_asm.active) {
 408:             g_asm.active = true;
 409:             g_asm.seq = h.seq;
 410:             g_asm.epoch = h.epoch;
 411:             g_asm.chunkTotal = h.chunkTotal;
 412:             g_asm.receivedMask = 0;
 413:             g_asm.receivedBytes = 0;
 414:             g_asm.firstMs = now;
 415:             std::memcpy(g_asm.data, in, hdr);   // chunk 0's header is the canonical one
 416:         } else if (h.epoch != g_asm.epoch || h.chunkTotal != g_asm.chunkTotal) {
 417:             return fail(DEC_MASK);              // same seq but inconsistent split -> malformed
 418:         }
```

`h.seq != g_asm.seq` is a **symmetric** inequality: it cannot distinguish "newer snapshot" from
"older snapshot". Any seq change — forwards *or backwards* — discards the set in flight.

### 1d. Where `chunkIndex` / `chunkTotal` are written by the receiver

```
 421:         if (!(g_asm.receivedMask & (uint16_t)(1u << h.chunkIndex))) {
 422:             const size_t off = (size_t)h.chunkIndex * ENTITY_CHUNK_DATA;
 423:             if (off + chunkBytes > sizeof(g_asm.data) - hdr) return fail(DEC_TRUNC);
 424:             std::memcpy(g_asm.data + hdr + off, in + hdr, chunkBytes);
 425:             g_asm.receivedMask |= (uint16_t)(1u << h.chunkIndex);
 426:             g_asm.receivedBytes += (uint32_t)chunkBytes;
 427:         }
```

`chunkIndex` is never stored — it is applied immediately as a bit and a fixed stride offset.
`chunkTotal` is stored once, at activation (line 411), and thereafter only compared (line 416).

Sender side, `SendEntities` (`src/net.cpp:702-720`):

```
 702:     // X15: chunk the record region so every UDP payload stays <= ENTITY_CHUNK_MAX. A header-only
 703:     // snapshot (recordBytes == 0) still sends one chunk so the peer sees the heartbeat.
 704:     const uint16_t total = (recordBytes == 0) ? 1u
 705:                             : (uint16_t)((recordBytes + ENTITY_CHUNK_DATA - 1) / ENTITY_CHUNK_DATA);
 706:     uint8_t chunk[ENTITY_CHUNK_MAX];
 707:     for (uint16_t i = 0; i < total; ++i) {
 708:         const size_t off = (size_t)i * ENTITY_CHUNK_DATA;
 709:         size_t len = recordBytes - off;
 710:         if (len > (size_t)ENTITY_CHUNK_DATA) len = (size_t)ENTITY_CHUNK_DATA;
 711:         EntityWireHeader h{};
 712:         std::memcpy(&h, g_txBuf, sizeof(h));   // magic/proto/seq/epoch/count/worldId already set
 713:         h.chunkIndex = i;
 714:         h.chunkTotal = total;
```

All chunks of one snapshot are emitted **in one burst, back to back**, in ascending index order
(lines 707-717). `h.seq` was copied from `p.seq` at encode time (line 178). So on the wire the
sender is ordered; only reordering on the network (or a receiver-thread scheduling hiccup) can
deliver a chunk out of order — and it is exactly that case the reset logic mishandles.

### 1e. Completion test and teardown (`src/net.cpp:429-437`)

```
 429:         if (g_asm.receivedMask == (uint16_t)((1u << h.chunkTotal) - 1)) {
 430:             // Complete: decode the reassembled snapshot, then consume the assembler.
 431:             const size_t total = hdr + g_asm.receivedBytes;
 432:             const bool ok = DecodeEntityPacket(g_asm.data, total, out, why);
 433:             std::memset(&g_asm, 0, sizeof(g_asm));
 434:             if (!ok) return *why;
 435:             return DEC_OK;
 436:         }
 437:         return DEC_PENDING;
 438:     }
```

Teardown happens in exactly two places in the whole file: line 405 (reset) and line 433
(completion — cleared *before* the `ok` test, so a failed decode does not leave a full/partial set).

### 1f. What the caller does with the reasons (`src/net.cpp:511-533`)

```
 511:                         DecodeReason why = DEC_OK;
 512:                         const bool entityOk = entityPkt &&
 513:                             (DecodeEntityChunk((const uint8_t*)buf, (size_t)n, decoded, &why) == DEC_OK);
 514:                         const bool entityPending = entityPkt && !entityOk && why == DEC_PENDING;
 530:                         if (!accepted && !entityPending) {
 531:                             const LONG rejects = InterlockedIncrement(&g_rxRejects);
```

Any reason other than `DEC_OK` / `DEC_PENDING` lands in the generic reject counter.

---

## 2. Verdict: M1 CONFIRMED

Case analysis. "Set in flight" = `g_asm.active` holding chunks of snapshot S at seq s.

| Incoming | Today (line 404) | Result |
|---|---|---|
| same seq, expected chunk | no reset (`h.seq == g_asm.seq`) | stored, mask bit set — **correct** |
| same seq, duplicate chunk | no reset | bit already set, `receivedBytes` not double-counted (421) — **correct** |
| newer seq, first chunk | reset + re-activate on the new seq | **correct** |
| newer seq, later chunk | reset + re-activate — *loses the earlier chunks of that same new snapshot* | only reachable if the new set was already discarded (see below) |
| **older seq, late chunk** | `h.seq != g_asm.seq` → `memset` → re-activate on the **older** seq | **BUG**: destroys the in-progress newer set and starts a set for a snapshot that is already superseded |
| seq aged past `ENTITY_CHUNK_TIMEOUT_MS` | reset | correct (but see 3c) |

Why it is fatal rather than merely wasteful, under sustained reordering:

1. A newer chunk arrives → the older partial set is discarded and the newer set starts. Correct.
2. A late chunk of the *previous* snapshot arrives → line 404 wipes the newer set and activates on
   the older seq, storing just that one stale chunk.
3. The remaining chunks of the newer snapshot arrive → `h.seq != g_asm.seq` → wipe the stale set and
   re-activate on the newer seq — but the newer chunks that arrived at step 1 are gone, and a
   snapshot is only ever transmitted **once** (no retransmit anywhere in `SendEntities`). The set can
   therefore never be completed.

With two or more snapshots in flight and any steady reordering, every chunk that would complete a set
is preceded by a wipe. The entity lane degenerates to `DEC_PENDING` forever — no snapshot ever
decodes, so the ghost entity feed freezes until reordering stops. That is exactly what M1 claims.

Scope/trigger: only multi-chunk snapshots are affected (single chunk returns at line 397-400). A
set needs `recordBytes > 1368`, i.e. a record region above one chunk — a busy scene. The bug is
absent when the link does not reorder, which is why the wire oracle passes.

The proposed fix — reset only on `h.seq > g_asm.seq`, drop chunks with `h.seq < g_asm.seq`, keep the
timeout — is **correct and sufficient**, with the caveat in §2a that `>` must be a signed difference,
not the raw `>`.

### 2a. Wraparound

`h.seq` is `uint32_t` (netstate.h:211, `p.seq` copied at net.cpp:178). A raw `h.seq > g_asm.seq`
is wrong exactly once per 2^32: when a live session crosses the wrap, the new (small) seq looks
older than the old (large) seq and every chunk after the wrap would be rejected as stale — the lane
would die permanently, not for 1 s. Not acceptable, even if rare.

At 20 Hz (SnapshotHz — dispatch-supplied, see UNPROVEN) one wrap is 2^32/20 ≈ **214,748,364 s ≈ 6.8
years** of continuous sending, so a wrap inside a session is not realistic. It becomes realistic if
`seq` is ever reseeded or restarted per process, and a peer restart is a real event in this project.
Do not rely on "it cannot happen": use the wrap-safe form.

Correct comparison — signed difference of the two counters, which is well-defined for unsigned types
in C++ (modular arithmetic) and the standard serial-number comparison (RFC 1982 §3.2):

```cpp
static inline bool SeqNewer(uint32_t a, uint32_t b) { return (int32_t)(a - b) > 0; }
static inline bool SeqOlder(uint32_t a, uint32_t b) { return (int32_t)(a - b) < 0; }
```

`(int32_t)(a - b) > 0` means "a is newer than b" provided the true distance `|a - b| < 2^31`. At 20 Hz
that is a 3.4-year skew allowance, i.e. any reordering distance a network can produce. Caveat to
record honestly: if a buggy or hostile peer jumps `seq` by more than 2^31, the comparison can
misjudge direction — the same class of failure as today's unconditional reset, no worse, and it
self-heals within one timeout because the set ages out.

---

## 3. `g_asm` lifetime / failure paths / timeout origin

**3a. Not cleared on the early rejects.** Lines 384-391 return before `g_asm` is touched, so a
magic/proto/`chunkTotal`/`chunkIndex`/`count` reject leaves an in-flight set intact. Correct.

**3b. Cleared on error? — partially.** `return fail(DEC_TRUNC)` at line 423 returns **with
`g_asm.active` still true**, holding every previously buffered chunk and the original `firstMs`. Also
line 417 (`DEC_MASK`, inconsistent split on the same seq) keeps the set. So yes: **a partially-filled
set survives a `DEC_*` failure path.** It is bounded — `firstMs` is never refreshed, so it ages out
1 s after the *first* chunk — so the leak cannot accumulate; at worst it occupies the single
assembler slot for up to 1 s. The trunc path (423) is only reachable for `chunkIndex >= 12`
(see §4c), which the real encoder never emits, so this is theoretical today.
By contrast, the complete path clears at 433 *before* the `ok` test, so a failed decode of the
assembled snapshot leaves nothing behind. Good.

**3c. Timeout is measured from the FIRST chunk, not the last.** `firstMs` is written only at
activation (line 414) and never updated on subsequent chunks (421-427 do not touch it). So an
incomplete set lives at most `ENTITY_CHUNK_TIMEOUT_MS` (1000 ms) after the arrival of its first chunk.
Since a sender emits a whole set in one back-to-back burst (707-717), 1 s is generous even at 20 Hz,
and a set that loses even one chunk simply expires and the next snapshot starts fresh. The comparison
is `>` (strict), so exactly 1000 ms is still alive; `GetTickCount64` cannot wrap in any realistic
session.

**3d. Never cleared on shutdown.** A grep of HEAD finds exactly two `memset(&g_asm, …)`: lines 405
and 433. `Net::Shutdown` / socket re-open does not clear it (see UNPROVEN): a re-opened session could
inherit a partial set for up to the remaining timeout. Bounded at 1 s, harmless, but worth a
one-line `std::memset(&g_asm, 0, sizeof(g_asm));` in the shutdown path next time that file is opened.

---

## 4. Patch

### 4a. Reset / accept logic

Replace `src/net.cpp:402-418` with:

```diff
-        // Multi-chunk: reassemble. A new seq, or an incomplete set that has aged out, discards the old.
-        const uint64_t now = GetTickCount64();
-        if (g_asm.active && (h.seq != g_asm.seq || (now - g_asm.firstMs) > ENTITY_CHUNK_TIMEOUT_MS)) {
-            std::memset(&g_asm, 0, sizeof(g_asm));
-        }
+        // Multi-chunk: reassemble. A chunk belonging to a NEWER snapshot, or a set that has aged out,
+        // discards the old. A chunk belonging to an OLDER snapshot (late / reordered) is DROPPED so it
+        // cannot destroy an in-progress newer set: with no retransmit, losing one already-arrived chunk
+        // makes a snapshot unreassemblable forever (M1). seq is a uint32 counter, so direction is a
+        // signed difference - (int32_t)(a - b) > 0 is "a newer than b" and is correct across the 2^32
+        // wrap (RFC 1982 serial-number comparison; valid for any |a-b| < 2^31).
+        const uint64_t now = GetTickCount64();
+        if (g_asm.active) {
+            const int32_t dseq = (int32_t)(h.seq - g_asm.seq);
+            if (dseq < 0) return fail(DEC_STALE);           // late chunk of a superseded snapshot
+            if (dseq > 0 || (now - g_asm.firstMs) > ENTITY_CHUNK_TIMEOUT_MS) {
+                std::memset(&g_asm, 0, sizeof(g_asm));
+            }
+        }
         if (!g_asm.active) {
```

Lines 407-433 are otherwise **unchanged** — the init block, the `epoch`/`chunkTotal` consistency
check (416-417), the chunk placement (421-427) and the completion test (429-436) all stay as they are.
After the block above, either `g_asm` is inactive (fresh init) or `g_asm.seq == h.seq` exactly, so
`DEC_MASK` at 417 keeps its "same seq, inconsistent split" meaning.

Add the new reason to the enum (`src/net.cpp:272`):

```diff
         DEC_PENDING,   // chunk buffered for reassembly; snapshot not complete yet (X15)
+        DEC_STALE,     // chunk for a snapshot OLDER than the one being reassembled: dropped (M1)
     };
```

Caller impact: none required. `DEC_STALE` is neither `DEC_OK` nor `DEC_PENDING`, so the recv thread
takes the generic path at `src/net.cpp:530-532` and counts it in `g_rxRejects`. That is the honest
outcome (the datagram *was* dropped), and the reason is loggable later without touching the switch.
If a reject-counter bump per reordered chunk is unwanted at 20 Hz on a bad link, the alternative is to
`return DEC_PENDING;` there instead — but that reports "buffered" for a datagram that was discarded,
so `DEC_STALE` is preferred.

### 4b. Wraparound helpers (optional but recommended)

At line 128, next to `ReadLocalWorldId`:

```cpp
    // RFC 1982 serial-number comparison on the uint32 seq counter: valid while |a-b| < 2^31, i.e. for
    // any reordering distance a real link can produce (2^31 at 20 Hz is 3.4 years of skew).
    static inline int32_t SeqDiff(uint32_t a, uint32_t b) { return (int32_t)(a - b); }
```

and use `const int32_t dseq = SeqDiff(h.seq, g_asm.seq);`. (Inlining the cast, as in the diff above,
is equivalent; the helper only names the intent.)

### 4c. `static_assert`s tying `ENTITY_CHUNK_MAX_TOTAL` to the buffer

Place immediately after `RxAssembly g_asm;` (line 141) — `RxAssembly` must be complete, and
`g_txBuf` (line 104) already is:

```cpp
    // M1 hardening: the mask has one bit per chunk, and the receive buffer must hold the largest set
    // the encoder can ever emit. recordBytes <= sizeof(g_txBuf) - header = 16352, and
    // ceil(16352/1368) = 12 chunks (the last one short): 11*1368 = 15048 < 16352.
    static_assert(ENTITY_CHUNK_MAX_TOTAL <= 16,
                  "receivedMask is uint16_t: one bit per chunk index");
    static_assert((ENTITY_CHUNK_MAX_TOTAL - 1) * ENTITY_CHUNK_DATA
                      < (int)sizeof(RxAssembly::data) - ENTITY_WIRE_HEADER_SIZE,
                  "a full chunk set does not fit RxAssembly::data");
    static_assert((int)((sizeof(g_txBuf) - ENTITY_WIRE_HEADER_SIZE + ENTITY_CHUNK_DATA - 1)
                        / ENTITY_CHUNK_DATA) <= ENTITY_CHUNK_MAX_TOTAL,
                  "encoder can emit more chunks than the validator accepts");
```

**The second assert fails at today's value** `ENTITY_CHUNK_MAX_TOTAL = 16`: `15 * 1368 = 20520` is
not `< 16352`. That is not an accident of the assert — it is a real defect in the current code that
the assert exposes. `16` is claimed as "headroom" (line 119) but the 16384-byte receive buffer can
only ever hold 12 chunks; a peer sending `chunkTotal` 13..16 passes the validator (389) and then hits
`DEC_TRUNC` at 423 on every chunk with `chunkIndex >= 12`, i.e. the slot is held for the full 1 s
timeout and nothing decodes. Today that is unreachable because the encoder is capped at 12 by
`g_txBuf`. The two consistent choices:

```diff
-    static const int ENTITY_CHUNK_MAX_TOTAL = 16;                                // g_txBuf/1368 = 12, 16 is headroom
+    static const int ENTITY_CHUNK_MAX_TOTAL = 12;                                // = ceil((16384-32)/1368): the
+                                                                                 // receive buffer cannot hold more
```

(recommended: makes the assert true, rejects the unreachable range, and cannot reject real traffic
since the encoder already caps at 12), or keep `16` and drop the second assert, documenting that
indices 12..15 are accepted-then-`DEC_TRUNC`. The third assert holds either way.

### 4d. Wire bytes

**Unchanged.** Everything in §4a-4c is receiver-side: the reset/accept decision, a new local enum
value, compile-time asserts, and a validator constant that is not serialised. `EncodeEntityPacket`,
`SendEntities` and `EntityWireHeader` are not touched; `NET_PROTO_VER` stays 11; chunk count, chunk
stride and header layout are identical. A peer running the old receiver interoperates in both
directions — the fix only changes *which received chunks are kept*, never what is sent. No PROTO bump.

---

## 5. UNPROVEN (not verified in this pass — do not treat as fact)

- **Snapshot rate 20 Hz** is dispatch-supplied. `SnapshotHz`/`NET_*_HZ` was not read from source here,
  so the "6.8 years per wrap" and "3.4 years of allowed skew" figures are conditional on it.
- **`p.seq` is strictly monotonic at the producer.** `net.cpp:178` copies `h.seq = p.seq`; the code
  that fills `p.seq` (frame loop / phase1) was not inspected. If `seq` can be reseeded or restarted
  within a live socket (e.g. a re-entered mission), the signed-difference comparison will treat the
  new lower values as stale until the timeout. The fix is still no worse than HEAD there.
- **`g_asm` is not cleared on shutdown / socket re-open.** Only two memsets exist in `net.cpp` HEAD
  (405, 433). Whether `Net::Shutdown` is reachable and re-openable within one process without a
  restart is unverified; the exposure is bounded by the 1 s timeout regardless.
- **The 1 s timeout being "from first chunk"** is read off lines 414/421-427 (no other writer of
  `firstMs` in the file) — high confidence, but not exercised at runtime.
- **Real link reordering** was not measured. M1 is a logic defect proven from the source, not an
  observed symptom; the "lane starves under reordering" consequence follows from the absence of any
  retransmit path (no resend in `SendEntities`, 696-730), which was read but not exercised.
- **`ENTITY_CHUNK_MAX_TOTAL = 16` vs the 16352-byte buffer**: the mismatch and the `DEC_TRUNC` at
  `chunkIndex >= 12` follow from the arithmetic (32-byte header, 1368-byte stride, 16384-byte field).
  Whether any peer has ever sent `chunkTotal > 12` is unverified; the encoder cannot.
- **No build, no test.** Per dispatch, nothing was compiled or run; all of §4 is patch text, not
  verified code. There is no unit test for `DecodeEntityChunk` in HEAD — a table-driven test (chunks
  delivered as 0,2,1 and as 1,0,2 must both decode; a stale chunk interleaved must not) is the
  missing oracle for this class of bug.
- **`DEC_STALE` inflating `g_rxRejects`** (via `net.cpp:530`) is by design of the caller, not
  measured on a bad link.
