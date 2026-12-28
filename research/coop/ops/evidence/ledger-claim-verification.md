# Ledger claim verification — proto lane and kind handling

**Verdict on the two disputed claims, from code only.**

| | Claim | Verdict |
|---|---|---|
| **A** | "the player lane never checks `protoVer`" | **FALSE.** The check exists, on **both** lanes, with its own counter and its own log line, and it gates the store. |
| **B** | "a proto-10 peer would drop `kind 5` (KIND_VANISH) **silently** in `ProcessKillEvents`" | **SILENT is wrong → LOUD** (`DEC_KIND` reject + log + counter). The stated *mechanism* is also wrong. The stated *consequence* (the vanish is lost, corpse stands) is right. |
| **Q4** | Can a peer tell `kind==3` "terminal kill" from `kind==3` "claim" with a byte-identical layout? | **NO.** Nothing in the record carries the distinction. The bump is load-bearing. |

---

## Provenance — read this before trusting any line number

- Repository `ref/AC4Coop`. **HEAD at the time of the final reads: `172a07886b8a442df3c4ea80ec214bae18e4dab8`**
  (2026-11-08 23:01:15 +0300) — *"PROTO 11: chunked entity transport (<=1400B, per-seq reassembly),
  worldId on the entity lane, hullHP+EF_HULLHP removed (EntityState 52B, EntityPacket 6672)"*.
- **HEAD moved during this verification.** The first pass read `3d8be76` (2026-11-08 22:51:47); commit
  `172a078` (the PROTO 11 batch) landed at 23:01 and every quote below was **re-read and re-numbered**
  at `172a078`. No quote in this document comes from `3d8be76`.
- All four source files were read **from git HEAD** (`git show HEAD:<path>`), never from the working
  tree, because another job was editing them. `git status --short` at the end: clean except
  `?? EVIDENCE-POINTER.md` (the four `src/` files are no longer modified — that job committed).
- `ops/PROTOCOL-LEDGER.md` and `ops/evidence/c2-implementation-spec.md` were read from the working
  tree (not in the edited set) for the claim text being judged.
- No file was modified by this verification except this one.

---

## 1. Claim A — the player lane *does* check `protoVer`

Claim A's origin is `ops/evidence/c2-implementation-spec.md` §5.1:

> `NET_PROTO_VER` 10 → 11 in `netstate.h`. Enforced by the existing entity-lane check
> `h.protoVer != NET_PROTO_VER` **(there is no length check that would catch a semantic change, and the
> player lane has no proto check at all, so this must be the entity lane's).**
> — c2-implementation-spec.md:509-511

That parenthetical is **false**.

### The parse — shared `magic, protoVer` prefix, before the type-specific decode

`src/net.cpp` (HEAD `172a078`), inside `RecvThread`:

```c
// Both packet types put magic first and protoVer second, so the version is
// readable before the type-specific decode (a player datagram is 560 B, an
// entity one >= 20 B, so bytes 4..8 are always inside it).
uint32_t peerProto = NET_PROTO_VER;
std::memcpy(&peerProto, buf + 4, sizeof(peerProto));
```
(net.cpp:501-505)

### The comparison

```c
// Player lane (X4): magic+length alone let a PROTO-9 peer through. 9 -> 10
// turned shipHP from int32 to float WITHOUT changing sizeof(PlayerState), so
// the length check cannot see it and an int hull reads back as a denormal.
const bool playerOk = playerPkt && peerProto == NET_PROTO_VER;
```
(net.cpp:506-509)

### It gates the apply path, it is not a diagnostic

```c
const bool accepted = playerPkt ? playerOk : entityOk;
...
EnterCriticalSection(&g_lock);
if (playerOk) {
```
(net.cpp:515, 534-535)

### The counter and the log

```c
volatile LONG g_rxProtoMismatch = 0;  // subset of the above: protoVer != NET_PROTO_VER on either lane
```
(net.cpp:93)

```c
if (playerPkt && !playerOk) {
    InterlockedIncrement(&g_rxProtoMismatch);
    LogProtoMismatch("player", peerProto);            // one line per process
} else if (entityPkt && !entityOk) {
    if (why == DEC_PROTO) {
        InterlockedIncrement(&g_rxProtoMismatch);
        LogProtoMismatch("entity", peerProto);        // one line per process
    } else if (why == DEC_KIND) {
        LogKindRejected();
    }
}
```
(net.cpp:516-526)

```c
wsprintfA(m, "[Net] %s packet REJECTED protoVer=%u expected=%u (both peers must run the same build)\n",
          lane, (unsigned)got, (unsigned)NET_PROTO_VER);
```
(net.cpp:451-452, in `LogProtoMismatch` at net.cpp:445)

### Present on both lanes — and on the snapshot consumer as well

| Lane | Check | Counter | Log |
|---|---|---|---|
| player | `playerOk = playerPkt && peerProto == NET_PROTO_VER` (net.cpp:509) | `g_rxProtoMismatch` (net.cpp:517) | `LogProtoMismatch("player", …)` (net.cpp:518) |
| entity, one datagram | `if (h.protoVer != NET_PROTO_VER) return fail(DEC_PROTO);` — `DecodeEntityPacket` (net.cpp:330) | `g_rxProtoMismatch` (net.cpp:521) | `LogProtoMismatch("entity", …)` (net.cpp:522) |
| entity, chunked | `if (h.protoVer != NET_PROTO_VER) return fail(DEC_PROTO);` — `DecodeEntityChunk` (net.cpp:388) | same path (`DEC_PROTO` is not swallowed by the chunk layer — net.cpp:398 returns `*why` unchanged) | same |

Plus a second, independent proto gate on the retained snapshot before any apply path:

```c
const bool haveIn = gotPacket && in.protoVer == NET_PROTO_VER;
```
(phase1.cpp:5068)

**Verdict: Claim A is FALSE.** The player lane checks `protoVer`, counts the mismatch in
`g_rxProtoMismatch`, logs `[Net] player packet REJECTED protoVer=%u expected=%u`, and refuses to store
the packet. Both lanes are covered, and the entity lane is covered at *both* decode sites.

**Citation correction to the ledger (`ops/PROTOCOL-LEDGER.md:68`):** it attributes the player-lane gate to
`net.cpp` `Net::Poll`. **There is no `Net::Poll` at HEAD** — `git grep -n "Poll" HEAD -- src/net.h src/net.cpp`
returns nothing. The code is in `static DWORD WINAPI RecvThread(LPVOID)` (net.cpp:474), inside `namespace Net`.
The behaviour the ledger describes is real; only the symbol name is wrong.

---

## 2. Claim B — an unknown kind is rejected **loudly**, at the decoder

Claim under test (`ops/evidence/c2-implementation-spec.md:517-521`):

> it drops `kind == 5` in `ProcessKillEvents` (`kind != KIND_KILL → continue`), so a vanish-class
> death produces a corpse that stands forever — the original bug, reintroduced, **with no log line**.

### The enum is closed

```c
// The entity kind carried by EntityState::kind and by the compact wire record. This is the ONLY
// definition: 0 is reserved and no lane may publish it (net.cpp rejects it with DEC_KIND, as it does
// any value above EK_KILL), so the receive side can never hand an unknown kind to the apply path.
enum EntityKind : uint8_t {
    EK_UNDEFINED = 0,   // reserved / undefined - rejected on receive, never sent
    EK_SHIP      = 1,   // ship        -> phase1.cpp ApplyShips
    EK_GUARD     = 2,   // guard NPC   -> phase1.cpp ApplyGuards
    EK_KILL      = 3,   // one-shot death event -> ProcessKillEvents / Net::GetKillEntities
};
```
(netstate.h:129-137)

### The failure reason

```c
enum DecodeReason : uint8_t {
    DEC_OK = 0,    // decoded
    DEC_SHORT,     // shorter than the wire header
    DEC_MAGIC,     // wrong NET_ENTITY_MAGIC
    DEC_PROTO,     // protoVer != NET_PROTO_VER
    DEC_COUNT,     // count > MAX_SYNC_ENTITIES
    DEC_TRUNC,     // a record, or one of its fields, runs past the datagram
    DEC_MASK,      // a field bit outside the legal wire mask (EF_ALL & ~EF_OBJID)
    DEC_KIND,      // entity kind not in {1 ship, 2 guard, 3 kill} (see EntityKind)
    ...
};
```
(net.cpp:263-271; later members `DEC_WORLD`, `DEC_PENDING` belong to the PROTO 11 batch)

### The whitelist, inside the per-record loop

```c
if (mask & ~(uint16_t)(EF_ALL & ~EF_OBJID)) return fail(DEC_MASK);
// Kind whitelist (X13): 0 is reserved and any value outside the enum is meaningless to
// ApplyShips/ApplyGuards/ProcessKillEvents. Publishing it only moves the failure
// downstream with the raw byte intact, so reject the datagram here and count it.
if (kind != EK_SHIP && kind != EK_GUARD && kind != EK_KILL) return fail(DEC_KIND);
```
(net.cpp:354-358)

`kind == 5` is not 1, 2 or 3 → `DEC_KIND` → `DecodeEntityPacket` returns false → `DecodeEntityChunk`
propagates that reason (net.cpp:398 `if (!DecodeEntityPacket(in, len, out, why)) return *why;`) →
`entityOk` false (net.cpp:512-513) → `accepted` false (net.cpp:515). The datagram is never stored and
never queued, so it cannot reach the kill ring and therefore cannot reach `ProcessKillEvents` through
either wire-fed call site.

### Where the reason is logged and counted

```c
} else if (why == DEC_KIND) {
    LogKindRejected();
}
```
(net.cpp:523-524)

```c
void LogKindRejected() {
    static bool s_logged = false;
    if (s_logged) return;
    s_logged = true;
    dbg("[Net] entity packet REJECTED: kind outside {1 ship, 2 guard, 3 kill} (netstate.h EntityKind)\n");
}
```
(net.cpp:455-460)

```c
if (!accepted && !entityPending) {
    const LONG rejects = InterlockedIncrement(&g_rxRejects);
    if (rejects == 1 || (rejects % 256) == 0) LogRejectSummary(rejects);
}
```
(net.cpp:530-533)

```c
wsprintfA(m, "[Net] rx rejects=%ld protoMismatch=%ld (datagrams dropped without applying state)\n",
          rejects, (LONG)InterlockedCompareExchange(&g_rxProtoMismatch, 0, 0));
```
(net.cpp:469-470)

**Verdict: an unknown kind is rejected LOUDLY.** It is rejected at the *decoder*, emits a named log
line, and increments `g_rxRejects` (exposed by `Net::GetStats`, net.cpp:812/822).

Two honest qualifications — they reduce the loudness, they do not make it silent:

1. `LogKindRejected` is **once per process** (`static bool s_logged`). A second kind-5 datagram in the
   same run produces no second line.
2. There is **no dedicated per-kind counter** — only the aggregate `g_rxRejects`, summarised at reject
   #1 and every 256th. A reader of the summary alone cannot separate a kind reject from a truncation.

**Scope limit:** this proves the decoder's behaviour on a kind-5 record. It does not identify which
behaving build a given peer runs. It does prove that the *mechanism named by the claim*
("decoder accepts, `ProcessKillEvents` silently skips") is not what the code does.

---

## 3. `ProcessKillEvents` — the filter is real, but it is not on the wire path for kind 5

```c
static void ProcessKillEvents(const EntityPacket& pkt) {
    for (uint32_t i = 0; i < pkt.count && i < (uint32_t)MAX_SYNC_ENTITIES; ++i) {
        if (pkt.ents[i].kind != KIND_KILL) continue;
        ApplyPeerHealth(pkt.ents[i].objId, pkt.ents[i].hp,
                        pkt.ents[i].pos[0], pkt.ents[i].pos[1], pkt.ents[i].pos[2]);
    }
}
```
(phase1.cpp:4045-4051; `static const uint8_t KIND_KILL = 3;` at phase1.cpp:2911)

Call sites at HEAD:

| Site | Line | Source of the packet |
|---|---|---|
| `EntitySyncTick` | phase1.cpp:5085 | `if (Net::GetKillEntities(kp, 16) > 0) ProcessKillEvents(kp);` — the B-4 death ring, filled only from successfully decoded packets |
| `EntitySyncTick` | phase1.cpp:5092 | `if (haveIn) ProcessKillEvents(in);` — retained snapshot, already gated by `in.protoVer == NET_PROTO_VER` (phase1.cpp:5068) |
| `GuestPushDeath`, self-test | phase1.cpp:4152 | in-process loopback (`SelfTestModeActive()`) |
| `SendHealthEvent`, self-test | phase1.cpp:6531 | in-process loopback (`SelfTestModeActive()`) |

Both wire-fed sites can only see packets that already passed the decoder, which rejects every kind
outside `{1,2,3}`. The two loopback sites build the packet in-process, where the kind is a literal.

**The distinction the claim confuses:**

- *"decoder rejects"* — what actually happens to a kind-5 record from a peer: `DEC_KIND`, log line,
  counter, nothing applied, nothing queued. **Loud, at the decoder.**
- *"decoder accepts, filter ignores"* — C2 §5.1's description: a decoded packet silently skipped inside
  `ProcessKillEvents`. **That path does not exist for an unknown kind**, because the decoder refuses first.

`kind != KIND_KILL → continue` remains necessary — it is what skips the legitimate kind 1 and 2 snapshot
records — but for kind 5 it is **unreachable from the network**.

**Correction text for C2 §5.1 (lines 517-521):**

> A proto-10 peer fails **loudly** in the kind-5 direction: `DecodeEntityPacket` rejects any kind outside
> `{EK_SHIP, EK_GUARD, EK_KILL}` with `DEC_KIND` (net.cpp:358) **before** the record can reach any apply
> path, logs `[Net] entity packet REJECTED: kind outside {1 ship, 2 guard, 3 kill}` (net.cpp:459, once
> per process) and counts the drop in `g_rxRejects` (net.cpp:530-533). `ProcessKillEvents` never sees it,
> so "it drops `kind == 5` in `ProcessKillEvents` … with no log line" is wrong on both the mechanism and
> the silence. The **outcome is unchanged**: the vanish is not applied and the corpse stands — the
> original bug, reintroduced. But it is *reported*, so it presents as "my peer rejects my packets", not
> as an unexplained desync. The **silent** half of the mixed-build problem is the kind-3 half (§4).

---

## 4. The load-bearing question: is `kind == 3` ambiguous? — **NO**

**Answer: with a byte-identical layout a peer cannot distinguish `kind == 3` "terminal kill" from
`kind == 3` "claim". The bump is justified.**

### The record has no event sub-type

```c
//     u32 key, u8 kind, u8 idKind, u16 fieldMask, u64 wireId,     <- 16-byte fixed part
//     then only the fields whose bit is set (fixed order below).
```
(netstate.h:166-167; the surrounding compact-wire block runs 165-177 and ends with the Proto 11
chunking paragraph, netstate.h:174-177)

and the decoder reads exactly that, with no other discriminator:

```c
uint32_t key = 0; uint8_t kind = 0; uint8_t idKind = 0; uint16_t mask = 0; uint64_t wireId = 0;
std::memcpy(&key, in + o, 4); o += 4;
kind = in[o++];
idKind = in[o++];
std::memcpy(&mask, in + o, 2); o += 2;
std::memcpy(&wireId, in + o, 8); o += 8;
```
(net.cpp:348-353)

`kind` is a single byte and is the **only** field in the record whose meaning is "what sort of thing is
this". There is no sub-kind, no event-type, no flags byte. Any claim that a peer can separate two
meanings of `kind == 3` must lean entirely on the payload.

### The payload carrier that exists at HEAD is not reliable

At HEAD, terminality rides on `hp == 0xFFFF`, not on `kind`:

```c
if (life == 0xFFFFu) {
```
(phase1.cpp:6892, the death branch of `ApplyPeerHealth`; both senders put it there —
`out.ents[0].hp = 0xFFFF;` phase1.cpp:4141 in `GuestPushDeath`, and `out.ents[0].hp = life;`
phase1.cpp:6519 in `SendHealthEvent`, guarded by `if (life == 0xFFFFu)` at phase1.cpp:6503)

But `hp` is a **delta field** — transmitted only when it differs from the sender's shadow, and a record
that comes out "nothing changed" is dropped whole:

```c
if (e.hp          != sh->st.hp)          mask |= EF_HP;
```
(net.cpp:204)

`EF_HP` is an optional mask bit (`EF_HP = 1u << 4`, netstate.h:184; decoder reads it only when set,
net.cpp:367). Consequence:

- `kind` is **always** on the wire; `hp` is **sometimes** on the wire.
- Therefore `hp == 0xFFFF` is a convention, not a wire contract, and cannot be relied on to carry
  "terminal" once `kind` is overloaded.
- If C2 re-uses 3 for a claim, two peers reading identical bytes will apply opposite semantics, with no
  field available to tell them apart. That is the ledger's "forbidden row", and it is not fixable by
  documentation — only by moving the constant.
- The bump changes no byte (`kind` stays 1 byte; at proto 11 `EntityState` is 52 B and the record max
  66 B), which is exactly the case `protoVer` exists for: same layout, different meaning.

**This is the genuinely silent half of the mixed-build problem, and it is the half the bump rests on.**
Claim B picked the wrong half.

---

## 5. Corrections

1. **`ops/PROTOCOL-LEDGER.md:68` — wrong symbol.** "`net.cpp` `Net::Poll`" does not exist at HEAD
   (no `Poll` in `src/net.h`/`src/net.cpp`). Correction: *player-lane gate at `net.cpp:504-509`
   (`peerProto` parse + `playerOk`), counter `net.cpp:517`, log `net.cpp:518`, all inside
   `RecvThread`, `net.cpp:474`.*
2. **`ops/PROTOCOL-LEDGER.md:66` — CONFIRMED, with a caveat.** "present at two decode sites …
   `DecodeEntityPacket` and the per-chunk decode" is **true at HEAD `172a078`**: net.cpp:330 and
   net.cpp:388. It was **not** true at `3d8be76` (one site); it became true when the PROTO 11 commit
   landed mid-verification. Anyone re-checking against an older commit will see one site.
3. **`ops/evidence/c2-implementation-spec.md:511` — "the player lane has no proto check at all" is
   false.** Delete the parenthetical; the player-lane check is the first thing `RecvThread` computes
   after the magic dispatch and it gates the store. This sentence is the sole source of Claim A.
4. **`ops/evidence/c2-implementation-spec.md:518-521` — the kind-5 half is loud, not silent.**
   Replacement text in §3. Keep the outcome ("corpse stands"), delete the mechanism
   (`ProcessKillEvents` skip) and the silence ("with no log line").
5. **Ledger's verdicts on A and on the kind-5 half are behaviourally right.** Ledger:96-100
   ("this half is **loud**, not silent") is **confirmed by code**. Only the `Net::Poll` symbol and the
   c2 §5.1 source sentences need fixing.

---

## 6. UNPROVEN — do not treat as established

- **U-1.** **HEAD moved during this job** (`3d8be76` → `172a078`). Every quote here was re-read at
  `172a078`; if another commit lands, re-run. The working tree at the end was clean except an untracked
  `EVIDENCE-POINTER.md`, so this document describes the committed state, not an in-flight edit.
- **U-2.** Mixed-build behaviour in practice: whether any real pair of shipped binaries is the
  "half-loud, wholly divergent" combination. Static code cannot answer this; it needs two builds and a run.
- **U-3.** Whether `hp == 0xFFFF` is actually present on the wire for *every* `kind == 3` record in a
  live capture. Code proves it is optional (net.cpp:204); only a capture shows the distribution.
- **U-4.** `LogKindRejected` fires at most once per process per run. Whether one line is enough for an
  operator to diagnose a mixed build is a judgement call, not a code fact.
- **U-5.** No in-repo sender emits kind 5 at HEAD (`EntityKind` has no 5), so there is **no existing
  test vector** for the reject path. (Correction: this bullet originally said `tools/peer9.py` still spoke
  proto 9 and would be refused wholesale by `DEC_PROTO`.) `tools/peer9.py` speaks `NET_PROTO_VER = 11`
  (`tools/peer9.py:50`) and its `--selftest` asserts 576 / 52 / 6672, so the proto gate no longer pre-empts
  the question — the gap is a kind-5 sender, not a version mismatch.
- **U-6.** Whether C2's claim (kind 3 = non-terminal claim) will *also* alter `hp` semantics. The spec
  does not say; the ambiguity answer in §4 does not depend on it (it assumes the layout is unchanged,
  which is what the spec asserts).

---

## 7. Source index (HEAD `172a078`)

| Symbol | File:line |
|---|---|
| `NET_PROTO_VER = 11` | netstate.h:141 |
| `enum EntityKind` (1/2/3 only, no 5) | netstate.h:129-137 |
| `EF_HP = 1u << 4` (hullHP bit retired at 11) | netstate.h:182-184 |
| `enum DecodeReason` incl. `DEC_PROTO`, `DEC_KIND` | net.cpp:263-271 |
| `DecodeEntityPacket` proto check | net.cpp:330 |
| `DecodeEntityChunk` proto check (2nd site) | net.cpp:388 |
| kind whitelist `return fail(DEC_KIND);` | net.cpp:358 |
| `LogProtoMismatch` literal | net.cpp:445-454 |
| `LogKindRejected` literal | net.cpp:455-460 |
| `LogRejectSummary` literal | net.cpp:467-472 |
| `RecvThread` (the real "poll") | net.cpp:474 |
| `peerProto` parse | net.cpp:504-505 |
| `playerOk = playerPkt && peerProto == NET_PROTO_VER` | net.cpp:509 |
| `accepted` gate | net.cpp:515 |
| per-lane counters + logs | net.cpp:516-526 |
| reject counter / summary | net.cpp:530-533 |
| `Net::GetStats` exposes both counters | net.cpp:812, 822 |
| `ProcessKillEvents` filter | phase1.cpp:4045-4051 |
| `KIND_KILL = 3` | phase1.cpp:2911 |
| `GuestPushDeath` sends `hp = 0xFFFF` | phase1.cpp:4141 |
| `SendHealthEvent` sends `life`, death = 0xFFFF | phase1.cpp:6503, 6519 |
| `ApplyPeerHealth` death branch `life == 0xFFFFu` | phase1.cpp:6892 |
| kill ring → `ProcessKillEvents` | phase1.cpp:5085 |
| snapshot proto gate `haveIn` → `ProcessKillEvents` | phase1.cpp:5068, 5092 |
