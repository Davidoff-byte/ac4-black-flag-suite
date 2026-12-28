# X15 — MTU / IP fragmentation risk on the entity wire

**Status:** settled statically + measured locally. No game, no IDA required for the conclusion.
**Script (the oracle, re-runnable):** `ops/evidence/_mtu_probe.py` (`py -3.14 _mtu_probe.py`).
**Date:** 2026-11-08.

---

## 1. What the code actually does

### 1.1 Socket setup — `ref/AC4Coop/src/net.cpp`

The socket is created and configured in `Net::Init()`. **The only socket option ever set is
`SO_REUSEADDR`.** There is no `SO_SNDBUF`, no `IP_DONTFRAGMENT`, no `IP_MTU_DISCOVER`, no
`IP_HDRINCL`, and no `setsockopt` beyond the one line below.

```cpp
// net.cpp:504
g_sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
if (g_sock == INVALID_SOCKET) { dbg("[Net] socket failed\n"); return false; }

// net.cpp:511  — the ONLY setsockopt in the file
{ BOOL reuse = TRUE; setsockopt(g_sock, SOL_SOCKET, SO_REUSEADDR, (const char*)&reuse, sizeof(reuse)); }
```

Consequences, stated precisely:

* `SO_SNDBUF` is left at the Windows default. Winsock's default send buffer is large enough for a
  7184-byte `sendto()` to succeed without blocking, so the send itself is not the risk.
* `IP_DONTFRAGMENT` is **not** set, so Windows is free to fragment. The datagram will be
  *fragmented*, not rejected with `WSAEMSGSIZE`. That is the risk: fragmentation is silent.
* The datagram is sent as **one** `sendto()` of the whole encoded buffer:

```cpp
// net.cpp:589
void SendEntities(const EntityPacket& p) {
    if (!g_enabled) return;
    const size_t n = EncodeEntityPacket(p, g_txBuf, sizeof(g_txBuf));
    if (n == 0) return;
    sendto(g_sock, (const char*)g_txBuf, (int)n, 0, (sockaddr*)&g_peer, sizeof(g_peer));
```

### 1.2 The receive side is all-or-nothing

```cpp
// net.cpp:374
char buf[16384];
for (;;) {
    sockaddr_in from{}; int flen = sizeof(from);
    int n = recvfrom(g_sock, buf, sizeof(buf), 0, (sockaddr*)&from, &flen);
```

Windows reassembles IP fragments in the kernel *before* `recvfrom()` returns. **If any single
fragment is lost, the kernel discards the entire datagram and `recvfrom()` never returns it.**
There is no partial delivery and no error surfaced to this code — the snapshot simply does not
arrive, and the receiver's existing "last snapshot is last-writer-wins" logic silently keeps the
previous one. A lost fragment is indistinguishable from a lost packet on the entity lane.

There is **no application-level chunking, no reassembly buffer, no chunk index and no ACK** anywhere
in `net.cpp` / `net.h`. The protocol has exactly one datagram per snapshot.

### 1.3 The size numbers, from the wire format

`ref/AC4Coop/src/netstate.h`:

| constant | value | line |
|---|---|---|
| `EntityWireHeader` (magic, protoVer, seq, epoch, count) | **20 B** | 189–197 |
| `ENTITY_WIRE_RECORD_MAX` | **66 B** (`16 + 50`) | 198 |
| `MAX_SYNC_ENTITIES` | **128** | 127 |
| `g_txBuf` (encode buffer, `net.cpp:104`) | 16384 B | — |

The real worst-case record, from the encoder's own `need` computation (`net.cpp:189–197`), is
`16 + 12 + 16 + 4 + 4 + 2 + 2 + 1 + 1 = **58 B**`. `ENTITY_WIRE_RECORD_MAX = 66` therefore
**over-estimates by 8 B** (it adds 50 optional bytes where the encoder can only emit 42) — safe, but
not the true size.

So:

* `sizeof(EntityPacket)` = **7184 B** (the struct, as given; **stale as current -- from proto 11 it is 6672 B and the snapshot is chunked into 1400 B payloads, netstate.h:141**) — this is what a naive reader assumes is on the wire.
* True maximum encoded datagram = `20 + 128 × 58` = **7444 B**.
* If one used the defensive constant it would be `20 + 128 × 66` = 8468 B.

**The 7184-byte figure understates the worst case by 260 bytes.** The analysis below uses 7184 B as
instructed, and flags where 7444 B changes the answer.

---

## 2. Fragmentation arithmetic (computed, not estimated)

IPv4: 20-byte IP header per fragment, 8-byte UDP header once (first fragment only). All fragments
except the last must carry an **8-byte multiple** of payload, so usable payload per fragment is
`floor((MTU − 28) / 8) × 8`.

| MTU | usable/fragment | fragments for 7184 B | fragment payloads | wire bytes | overhead |
|---|---|---|---|---|---|
| **1500** | `floor(1472/8)*8 = 1472` | **5** | 1472, 1472, 1472, 1472, 1296 | 7292 B | **108 B (1.50 %)** |
| **1492** | `floor(1464/8)*8 = 1464` | **5** | 1464, 1464, 1464, 1464, 1328 | 7292 B | **108 B (1.50 %)** |
| **1280** | `floor(1252/8)*8 = 1248` | **6** | 1248 ×5, 944 | 7312 B | **128 B (1.78 %)** |

Overhead = `(n × 20 IP) + 8 UDP`. At 1500/1492 that is `100 + 8 = 108 B`; at 1280 `120 + 8 = 128 B`.

For the **true** 7444-byte maximum at MTU 1500: `7444 = 1472×5 + 84` → **6 fragments**, last one
only 84 B. So worst case at a standard 1500 MTU is **6 fragments**, not 5.

At 1280 (IPv6-minimum / typical VPN and some mobile paths) even the 7184-byte case is 6 fragments.

### 2.1 Why this matters — loss amplification

Because reassembly is all-or-nothing, the entity-snapshot delivery probability is that of *every*
fragment surviving:

`P(snapshot lost) = 1 − (1 − p)^n` for per-fragment loss probability `p`.

| per-fragment loss `p` | n=5 (7184 B @1500) | n=6 (7184 B @1280, or 7444 B @1500) | n=1 (no fragmentation) |
|---|---|---|---|
| 0.1 % | 0.50 % | 0.60 % | 0.10 % |
| 0.5 % | 2.48 % | 2.96 % | 0.50 % |
| **1 %** | **4.90 %** | **5.85 %** | 1.00 % |
| 2 % | 9.61 % | 11.42 % | 2.00 % |
| 5 % | 22.62 % | 26.49 % | 5.00 % |

**Amplification factor at `p = 1 %`: 4.90× (5 fragments), 5.85× (6 fragments).** A 1 %-loss path
becomes a ~5 % snapshot-loss path. Since the delta codec's shadow base self-heals only every
`EPOCH_PACKETS = 64` packets (`net.cpp:108`), a 5 % drop rate means the base can drift for many
snapshots before a forced full resync — exactly the "entities slide / desync then snap" symptom.

### 2.2 Reality check against the default config

`Coop/SyncMaxEntities` defaults to **32** (`AUDIT-REPORT-2026-11-08.md:121`), not 128. With 32
records the datagram is much smaller:

| records | record size | UDP payload | fragments @1500 |
|---|---|---|---|
| 32 | 58 B (worst case) | 1876 B | **2** |
| 32 | 40 B | 1300 B | **1** |
| 32 | 32 B | 1044 B | **1** |

So **at default settings the 5-fragment case does not occur** — it becomes real only when
`SyncMaxEntities` is raised toward 128, or when many entities are in radius and records are large.
This is the honest bound: the *structural* defect exists (nothing prevents a >1500 B datagram), but
the *measured* default traffic is 1–2 fragments.

---

## 3. Loopback measurement (what it does and does not prove)

`_mtu_probe.py` sends a 7184-byte datagram between two UDP sockets on `127.0.0.1` and compares it
byte-for-byte with what arrives:

```
LOOPBACK TEST - does a 7184-byte UDP datagram arrive intact on 127.0.0.1?
  size 7184   -> received 7184    intact=True  (23 us)
  size 1400   -> received 1400    intact=True  (16 us)
  size 65507  -> received 65507   intact=True  (33 us)
```

A 65507-byte datagram (the IPv4 maximum UDP payload) also arrives intact.

**This does NOT prove internet behaviour, and must not be cited as if it did.** The loopback
interface MTU is ~64 KB / effectively unlimited, so the kernel performs **no fragmentation at all**
for any of these sizes. What the test does prove:

* 7184 B is a *valid* single `sendto()` call — the failure is not at the API boundary (`WSAEMSGSIZE`
  is not raised, because `IP_DONTFRAGMENT` is off).
* The encoder/decoder are size-correct at this length on this build.
* It establishes the sender-side success path that makes the real defect invisible in local testing:
  **host and guest on one PC (the documented same-PC 2-instance mode) will never reproduce the MTU
  problem**, because loopback never fragments. Only a two-PC link over a 1500/1492-MTU path exposes
  it. That is precisely why this risk survived the same-PC test rounds.

---

## 4. Recommended fix

**The fix is application-level chunking. Reducing the per-packet entity count alone is not
sufficient** — the encoder already silently `break`s when the buffer is full (`net.cpp:198`,
`if (o + need > cap) break;`), so records past the cap are **dropped from the snapshot entirely**.
Lowering the cap would just make that drop happen sooner. Chunking is the only shape that keeps all
entities while staying under the MTU.

### 4.1 Chunk budget

Choose a **1400-byte UDP payload** per chunk → IP total `1400 + 28 = 1428 B`, which fits MTU 1500
**and** 1492 with room to spare, and stays under 1280−28 = 1252 only if reduced further (see 4.4).

Reserve the header, then divide by the real record size:

| header | record budget | `ENTITY_WIRE_RECORD_MAX`=66 | real max 58 | delta rec 42 | pos-only 28 |
|---|---|---|---|---|---|
| 20 B (today) | 1380 B | **20** | 23 | 32 | 49 |
| 24 B (with chunk fields) | 1376 B | **20** | 23 | 32 | 49 |

**Max records per 1400-byte chunk = 20 at the defensive record size (66 B), 23 at the true
58 B.** Use **20** as the fixed cap — it is safe for both, and `MAX_SYNC_ENTITIES = 128` then needs
`ceil(128/20) = 7` chunks (6 chunks if packed at 58 B/budget, but a fixed record cap of 20 gives 7).

### 4.2 Header change

Extend `EntityWireHeader` from 20 to **24 B**:

```c
struct EntityWireHeader {      // was 20 B
    uint32_t magic;            // NET_ENTITY_MAGIC
    uint32_t protoVer;         // bump NET_PROTO_VER — this is a wire break
    uint32_t seq;              // snapshot sequence
    uint32_t epoch;            // shadow-reset epoch
    uint16_t count;            // records in THIS chunk
    uint16_t chunkIndex;       // 0..chunkTotal-1
    uint16_t chunkTotal;       // number of chunks in this snapshot
    uint16_t _pad;             // keep 4-byte alignment
};
```

* `chunkIndex`/`chunkTotal` are additive; a receiver that sees `chunkTotal == 1` behaves exactly as
  today.
* The encoder caps each chunk at 20 records / 1400 B and emits `chunkTotal` chunks back-to-back
  (each its own `sendto()`), **never exceeding 1400 B**.
* The receiver keeps a small per-`seq` reassembly slot array (7 slots is enough at 128 entities):
  accumulate `count` records from chunks until all `chunkTotal` have arrived, then hand the assembled
  `EntityPacket` to the existing decode path. If any chunk is missing, discard the partial snapshot
  and wait for the next `seq` — **the existing last-writer-wins + 3 s TTL semantics already tolerate a
  dropped snapshot**, so no retransmit is needed.
* Keep the `EPOCH_PACKETS` shadow logic untouched; epoch is per-snapshot, chunks share it.

### 4.3 Which is cheaper

At default `SyncMaxEntities = 32` the whole snapshot is often **one chunk** (1300 B at 40 B/record),
so chunking is a no-op in the common case and costs one extra `sendto()` loop iteration. That is a
strictly better trade than raising the MTU risk to reproduce on every two-PC test.

### 4.4 If MTU 1280 must be supported

`1252 B` usable at MTU 1280. With a 24-byte header → 1228 B of records → `floor(1228/66) = 18`
records per chunk. Make the chunk size a constant (`ENTITY_CHUNK_BYTES`, default 1400) so it can be
lowered to 1200 for known 1280-MTU paths without touching the record cap logic.

---

## 5. Verdict

* **Confirmed defect.** The entity snapshot is sent as a single unfragmented-by-design UDP datagram
  up to 7444 B with no chunking. On any 1500/1492-MTU path it is IP-fragmented into 5 (or 6 at the
  true max) fragments; on 1280-MTU paths into 6. Loss of one fragment loses the whole snapshot, with
  no error visible to the plugin.
* **Loss amplification is the real cost**, not the 1.5 % bandwidth overhead: 4.90×–5.85× at `p = 1 %`.
* **Not reproducible on the documented same-PC test setup** (loopback never fragments) — which
  explains why it has not been seen.
* **Fix:** chunk at 1400 B / 20 records with a 24-byte header carrying `chunkIndex`/`chunkTotal`, plus
  per-`seq` reassembly. Bump `NET_PROTO_VER`.

---

## 6. Exact facts this document rests on

| claim | source |
|---|---|
| only `SO_REUSEADDR` is set; no `IP_DONTFRAGMENT`/`SO_SNDBUF` | `net.cpp:511`, whole file grepped for `setsockopt` |
| one `sendto()` per snapshot of the full encoded buffer | `net.cpp:589–596` |
| 16384-byte receive buffer, no chunk handling | `net.cpp:374–377` |
| header 20 B, record max 66 B, 128 entities | `netstate.h:127,189–198` |
| real record max 58 B | `net.cpp:189–197` `need` accumulation |
| shadow self-heal every 64 packets | `net.cpp:108` |
| default `SyncMaxEntities = 32` | `AUDIT-REPORT-2026-11-08.md:121` |
| all MTU/loss numbers | `_mtu_probe.py`, run output in §2–§3 |
