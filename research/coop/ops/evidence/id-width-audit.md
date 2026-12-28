# Object-id width audit — every holder, every comparison

Scope: `ref/AC4Coop` at **git HEAD only** (nothing modified). Method: `git show HEAD:src/...`
plus `git grep` over `HEAD -- src/`. Every claim below carries the file:line it came from.
No live probe was run; see **UNPROVEN**.

**Verdict: SAFE = 25, RISK = 6, BROKEN = 0.**

## 0. The premise in the dispatch is stale — corrected up front

The dispatch asserts that `PlayerState`/`EntityState` carry `objId` as 32-bit and that "code
elsewhere stores ids in 64-bit types". At HEAD that is **not true**, and the two statements are
inverted:

| Dispatch claim | What HEAD actually declares |
|---|---|
| `EntityState::objId` is `uint32_t` | `netstate.h:161` — `uint64_t objId;` |
| `PlayerState` carries `objId` as 32-bit | `PlayerState` has **no** `objId` member at all. Its only id is `netstate.h:36` — `uint64_t worldId;` |
| `g_ghostObjId` is `uint64_t` (as a smell) | `phase1.cpp:971` — `static uint64_t g_ghostObjId = 0;` — consistent with the 64-bit storage, not a smell |
| compact wire truncates to u32 | `netstate.h:178` documents `u64 wireId`; `net.cpp:232`/`net.cpp:353` are 8-byte `memcpy` both ways |
| `GetObjectID()` returns 32 bits | `BaseTypes.h:38` — `uint64_t GetObjectID()`; `ManagedObject.h:12` — `uint64_t __thiscall GetObjectID();` |

Two independent corroborations that 32-bit `objId` never existed in code:

* `git log -S "uint32_t objId" -- src/` → **no commits**, i.e. no commit in the repository
  history ever introduced that literal into `src/`.
* `git grep -nE "(u?int(8|16|32|64)_t|unsigned (int|long long)|long long|int)[^;]*\b(objId|wireId)\s*(\[|;|,|=)" HEAD -- src/`
  returns **every** `objId`/`wireId` declaration, and all of them are `uint64_t` (table in §1).

Where the "smell" really lives: **`ops/evidence/proxy-source-fix-spec.md`**, a design document,
not shipped code —

* `:199` "same `ObjIdKey()` helper used everywhere else so there is exactly one truncation point in the file."
* `:248` `else -> ghostId = ObjIdKey(((ManagedObject*)dup)->GetObjectID())`
* `:301` `self-id : ObjIdKey(GetObjectID(se)) == candId`
* `:455` lists `ObjIdKey` among statics to add.

`git grep -n "ObjIdKey" HEAD -- src/` → **no matches**. The helper is unimplemented; the truncation
smell is entirely on paper, plus one sibling spec `ops/evidence/selection-policy-spec.md:234`
(`struct StreakEnt { uint32_t objId; ... }` — also spec-only).

Consequence: the specific bug class the dispatch feared (a 64-bit holder compared to a truncated
32-bit wire value) **does not exist in HEAD**. What does exist is (a) three diagnostic-only
mixed-width *label* comparisons, and (b) two non-width matching hazards that can make a 64-bit id
fail to match for reasons unrelated to bit width. Both are reported below.

## 1. The source of truth: the id really is 64-bit storage, 32-bit producers

`ops/evidence/entity-id.md` is correct and is taken as given (`:32`, `:41`
`*(_QWORD *)(v12 + 12) = v7;` — an 8-byte store at entry+0x0C; `:69`
`_InterlockedIncrement(this + 2)` — a **32-bit** mint; `:169` "stored 64-bit, but every producer
observed is 32-bit"; `:171` "treat it as a u64 whose high half is a *namespace tag*, not a counter").

Both accessors in the mod are 64-bit and neither narrows:

```c
// src/Scimitar/BaseTypes.h:38-42
uint64_t GetObjectID() {
    return m_ObjectID;
}
...
uint64_t m_ObjectID;
```

```cpp
// src/Scimitar/ManagedObject.h:12
uint64_t __thiscall GetObjectID();   // engine 0x9F0B50
```

Per `entity-id.md` §1.3 the engine return is `mov edx,edi; mov eax,esi; retn 0Ch` — the full
EDX:EAX pair. So "does the code store `GetObjectID()` (32-bit) into a 64-bit field, or read the raw
`_QWORD`?" has a third answer: **`GetObjectID()` is a 64-bit read, and the value is the raw
`_QWORD`** (the header accessor is literally `return m_ObjectID` over the +0x0C field). The upper
half is zero only because the *producer* is a 32-bit interlocked increment (`0xA1C9A0`) or a 32-bit
component-slot read (`0xA076A0`, `entity-id.md` §1.3); the transfer itself is lossless. The code
therefore cannot **create** a width mismatch anywhere — only fail to notice one.

## 2. Symbol table

Every holder found. "Write" = where a value enters it; "Compare" = where it is tested for equality.

| # | Symbol | Declared type | Written | Compared | Verdict |
|---|---|---|---|---|---|
| 1 | `HandleContainer::m_ObjectID` (`BaseTypes.h:42`) | `uint64_t` | engine, at construction (`0xA0BBF0`) | all readers | **SAFE** |
| 2 | `ManagedObject::GetObjectID()` (`0x9F0B50`) | returns `uint64_t` | engine | — | **SAFE** |
| 3 | `g_ghostObjId` (`phase1.cpp:971`) | `uint64_t` | `:984` `((ManagedObject*)ent)->GetObjectID()`; zeroed `:982/:9196/:9200` | `:9191` truthiness; `:9193` via `ResolveEntityById` | **SAFE** |
| 4 | `g_puppetObjId` | **does not exist** | — | — | n/a |
| 5 | `g_proxySrcs[8]` (`phase1.cpp:1103`) | `void*` — **entity pointers, not ids** | `:2559` | `:2539` pointer equality | n/a (see §6) |
| 6 | `EntityState::objId` (`netstate.h:161`) | `uint64_t` | `:2570`, `:3778`, `net.cpp:241/361/363` | `net.cpp:187/285`, `phase1.cpp:3739/4758/4828/4855/4898` | **SAFE** |
| 7 | `PlayerState::worldId` (`netstate.h:36`) | `uint64_t` | `:1142` | `net.cpp:336` | **SAFE** |
| 8 | wire `wireId` (`net.cpp:214`, `:348`) | `uint64_t` | `memcpy(...,8)` `:232` | `memcpy(&wireId,...,8)` `:353` | **SAFE** |
| 9 | `EntityPacket.ents[i].objId` (health/kill lane) | `uint64_t` | `:4342`, `:6720` | `:4250`, `:7032`, `:6707` | **SAFE** |
| 10 | `s_entObjId[256]` (`:3041`) | `uint64_t` | `:3049/:3058` | `:3065` | **SAFE** |
| 11 | `s_pushedDeathIds[256]` (`:6699`) | `uint64_t` | `:6711` | `:6707` | **SAFE** |
| 12 | `s_objMap[]` = `ObjEntry` (`:3009`) | `uint64_t objId` | `:3019` | `:3018`, `:3026`, `:6678` | **SAFE** |
| 13 | `s_guestObj[256]` — `ObjEntry` (`:3191`) | `uint64_t objId` | `:3234` (u64 param) | `:3243`, `:3263`, `:4493` | **SAFE** |
| 14 | `HostLifeWatch::objId` (`:3077`) | `uint64_t` | `:3134` | `:3131` | **SAFE** |
| 15 | `AdAlias::objId` (`:3107`) | `uint64_t` | `:3118/:3120` | `:3117`, `:3126` | **SAFE** |
| 16 | `SyncSlotEntry::objId` (`:3504`) | `uint64_t` | `:3520` | `:3514` | **SAFE** |
| 17 | `GuestSlotEntry::objId` (`:3505`) | `uint64_t` | `:4899` | `:4898` | **SAFE** |
| 18 | `ScopeSel::objId` (`:3542`) | `uint64_t` | `:4105` | `:3545` tie-break | **SAFE** |
| 19 | `StageLogSlot::objId` (`:3721`) | `uint64_t` | `:3762` | `:3739` | **SAFE** |
| 20 | `GktPushed::objId` (`:4281`) | `uint64_t` | `:4321` | `:4296`, `:4311` | **SAFE** |
| 21 | `ShadowSlot::id` / `ShadowId()` / `ShadowHash()` (`net.cpp:100/143/147`) | `uint64_t` all three | `:241` | `:153/187` | **SAFE** |
| 22 | `SelectProxySource` local `bestId` (`:2532`) | `uint64_t` | `:2549/:2554` | `:2553` `id < bestId` | **SAFE** |
| 23 | `ResolveEntityById`/`…Raw` param (`:4571`, `:4590`) | `uint64_t` | callers | `:4595` | **SAFE** (deliberate split, §4) |
| 24 | `IdentityIdOf(obj)` (`:8299`) | returns `uint64_t` | `0x9F0B50` | `:8379` | **SAFE** width / arity note §5 |
| 25 | `[IB]` null-sentinel test `:8379` | 32-bit constant in 64-bit compare | — | `:8379` | **RISK** (diag) |
| 26 | `[IB]` band label `:8380` | 64-bit compare, hi-blind | — | `:8380` | **RISK** (cosmetic) |
| 27 | `[KH]` band label `:7050` | 64-bit compare, hi-blind | — | `:7050` | **RISK** (cosmetic) |
| 28 | `thisEnt == (uint32_t)g_ghostShip` (`:9321`) | pointer truncated to u32 | — | `:9321` | **SAFE** (Win32 lossless) |
| 29 | `(unsigned int)e` address keys (`:3801`, `:3813`, `:3046`) | `unsigned int` | — | table key | **SAFE** (Win32 lossless) |
| 30 | `es.key` slot (`:3781`) | `uint32_t` | `:3781` | `:3780` region | **SAFE** (different namespace) |
| 31 | `ObjIdKey()` (`proxy-source-fix-spec.md:199`) | spec only, would be u32 | — | — | **RISK** if implemented |

## 3. Write paths, quoted (the distinction that decides truncation safety)

Every write of an id at HEAD is a **full-width** store from a full-width source. Not one site
assigns a 32-bit expression into an id holder:

```cpp
// phase1.cpp:3778  (CaptureGuards, the canonical entity-lane write)
es.objId = hc->GetObjectID();          // u64 = u64

// phase1.cpp:2566, 2570  (ship lane)
static void fillShipState(EntityState& es, Entity* ent, uint32_t key, uint64_t objId) {
    ...
    es.objId = objId;                   // u64 = u64

// phase1.cpp:2847-2850  (ship capture: explicit u64 local)
uint64_t objId = 0;
...
if (hc) objId = ((HandleContainer*)hc)->GetObjectID();
if (objId) ++withId;

// phase1.cpp:980-985  (GhostTrack — the ghost's identity probe)
static void GhostTrack(void* ent) {
    g_ghostShip = ent;
    g_ghostObjId = 0;
    __try { g_ghostObjId = ((ManagedObject*)ent)->GetObjectID(); }
    __except (EXCEPTION_EXECUTE_HANDLER) { g_ghostObjId = 0; }
```

Only **one** assignment in the entire id surface narrows anything, and it is not an id write — it is
the lossless decomposition the engine's own registry ABI demands:

```cpp
// phase1.cpp:4571-4576
static void* ResolveEntityByIdRaw(uint64_t id) {
    if (!id) return nullptr;
    __try {
        if (*(void**)0x04DD601C == nullptr) return nullptr;
        return Hook::CallClassMethod<void*, void*, uint32_t, uint32_t>(
            0x00A1F160, (void*)0x04DD9824, (uint32_t)id, (uint32_t)(id >> 32));
```

`0x00A1F160` is `(registry, uint32_t id_lo, uint32_t id_hi)` per the comment at `:4559-4560`, so the
split is the ABI, not a truncation — and it is immediately re-validated full-width:

```cpp
// phase1.cpp:4595
if (((ManagedObject*)obj)->GetObjectID() != id) return nullptr;
```

### 3.1 Is the upper half guaranteed zero?

* For **locally minted** ids: yes — `_InterlockedIncrement` on a `__int32` (`entity-id.md` :69-75,
  and `lea edx,[ecx+8] / lock xadd [edx],1` at `0xa2016b`), zero-extended into the 64-bit field by
  the `_QWORD` store at `:32`.
* For **component-slot** ids: yes — `sub_A076A0` returns a dword (`entity-id.md` :151-158).
* For **pre-assigned/authored** ids: **not established.** `entity-id.md` §2.2 (`:219-227`) shows the
  reverse-map insert filter only fires when `HIDWORD(v7) == 1`, i.e. ids with a non-zero high half
  demonstrably exist in the process. Whether any *ship or guard the mod replicates* carries one is
  **unproven** (`entity-id.md` §5 item 2, :333-335).

So: upper half provably zero **for the mint path**, unproven-but-possible non-zero for authored
entities. That is why §6's fix is "keep 64-bit everywhere", not "assume 32-bit".

## 4. Deliberate truncations — and whether the same value is compared untruncated elsewhere

| Site | What is truncated | Is the same value compared untruncated? |
|---|---|---|
| `phase1.cpp:4576` `(uint32_t)id, (uint32_t)(id >> 32)` | an id, split for the registry ABI | **Yes, deliberately and correctly**: `:4595` compares the full 64-bit id against the returned object's own `GetObjectID()`. Not a bug — this is the one place a mixed-width operation is *safe by construction*. |
| `phase1.cpp:9321` `thisEnt == (uint32_t)g_ghostShip` | an **entity pointer**, not an id | No id involved. Win32: every pointer fits 32 bits, so lossless. (Still sloppy — see §6 note.) |
| `phase1.cpp:3801/3813` `(unsigned int)e`, `:3046` `(unsigned int)ent` | an **entity address**, used as a table key | No — but again lossless on Win32 and the tables are keyed consistently. |
| `phase1.cpp:3781` `es.key = slot ? slot : (uint32_t)idx` | a **slot index**, not an id | No. `key` and `objId` are separate namespaces: `objId` is the identity, `key`/slot is the delivery channel (`:3773-3777` documents this and says both the `objId==0` and the saturated-table cases were already unmatchable). |
| **No `ObjIdKey()` exists** | — | The only proposed id truncation is spec-only (`proxy-source-fix-spec.md:199/248/301/455`). Not in `HEAD -- src/`. |

**Result: there is no mixed comparison of an id anywhere in HEAD.** The bug shape the dispatch
looked for (truncate for storage, compare full-width elsewhere) is absent.

## 5. Wire path: could an upper half ever be lost?

No. Both directions are 8-byte copies of a `uint64_t`:

```cpp
// net.cpp:213-214, 232   (encode)
const uint8_t idKind = (e.objId ? 0 : 1);   // 0 = real objId, 1 = synthesised from kind+key
const uint64_t wireId = e.objId ? e.objId : <synthesised, bit 63 set>;
...
std::memcpy(out + o, &wireId, 8); o += 8;
```

```cpp
// net.cpp:348, 353, 361   (decode)
uint32_t key = 0; uint8_t kind = 0; uint8_t idKind = 0; uint16_t mask = 0; uint64_t wireId = 0;
...
std::memcpy(&wireId, in + o, 8); o += 8;
...
e.objId = (idKind == 0) ? wireId : 0;
```

The shadow table that decides deltas also keys on the full value (`net.cpp:100`
`struct ShadowSlot { uint64_t id; EntityState st; };`, `:143`
`ShadowId(uint8_t kind, uint32_t key, uint64_t objId)`, `:147-148` a 64-bit multiplicative hash).
`EntityState` equality includes `a.objId == b.objId` full-width (`net.cpp:285`).

The **only** 32-bit field in the fixed part is `key` (`net.h` / `netstate.h:178` diagram), which is
the slot/index namespace, not the id. So a non-zero upper half would survive the wire intact; the
failure would instead be on the *resolver* side (§7, R4/R5).

## 6. Per-site verdicts

### SAFE (25)

Rows 1-3, 6-24, 28-30 of §2. Reason in one line each where not already stated:

* **1-2** engine-side 64-bit field and 64-bit accessor; the value the mod reads is the raw `_QWORD`.
* **3** `g_ghostObjId` — u64 written from a u64 accessor; compared only through
  `ResolveEntityById` (u64) and a truthiness test. No narrowing anywhere in the cycle
  `:984 → :9191 → :9193 → :4595`.
* **6** `EntityState::objId` — the single canonical decoded field; every store u64, every compare u64,
  including the delta encoder.
* **8-21** all auxiliary tables (`s_objMap`, `s_guestObj`, `s_entObjId`, `s_pushedDeathIds`,
  `HostLifeWatch`, `AdAlias`, `SyncSlotEntry`, `GuestSlotEntry`, `ScopeSel`, `StageLogSlot`,
  `GktPushed`, `ShadowSlot`) declare `uint64_t objId` and are written from `uint64_t` parameters.
* **22** `SelectProxySource` — `uint64_t bestId` (`:2532`) fed by `GetObjectID()` (`:2549`) and
  compared to another `uint64_t` (`:2553`). It is a *tie-break*, never an identity gate.
* **23** `ResolveEntityById` — see §4: split-then-verify is correct.
* **28-30** pointer/address/slot truncations, all lossless on this 32-bit build and none of them
  comparable to an id value.

### AT RISK (6) — none can lose an id, all are diagnosable

**R1 — `phase1.cpp:8379`: a 32-bit sentinel compared in 64-bit space.**

```cpp
if (id != 0 && id != 0xFFFFFFFFull)
    band = (id >= 0xF0000000ull) ? "minted" : "portable";
```

`0xFFFFFFFF` is a 32-bit null sentinel (`:8291` comment: "0xFFFFFFFF is the null sentinel"), but the
holder is 64-bit. Two consequences: (a) a genuine minted id of exactly `0xFFFFFFFF` — reachable after
4.29 G mints, and inside the very band the next line calls `minted` — is mislabelled `null`;
(b) if the engine's real null were `0xFFFFFFFFFFFFFFFF` (high half set), this test would print it as
`portable` instead of `null`. Diagnostic only: no logic branches on `band`.
*Minimal fix:* drop the second term and rely on `id != 0` (the accessor's only null is 0 —
`entity-id.md` §1.3 `return 0;` for the disabled/absent case), or test both spellings explicitly:
`if (id != 0 && id != 0xFFFFFFFFull && id != 0xFFFFFFFFFFFFFFFFull)`. The high half is already
printed separately at `:8384` (`(unsigned)(id >> 32), (unsigned)(id & 0xFFFFFFFFu)`), so nothing is
hidden by removing the sentinel.

**R2 — `phase1.cpp:8380`: the band label is high-half-blind.**

```cpp
band = (id >= 0xF0000000ull) ? "minted" : "portable";
```

A value with `HIDWORD(id) == 1` is `>= 0x100000000` and therefore labelled `portable`, while a
minted id in `[0xF0000000, 0xF8000000)` is labelled `minted`. Per `entity-id.md` §1.4 the mint band
is a *32-bit* counter range, so the correct predicate is "high half zero **and** low half in band":
`(id >> 32) == 0 && (uint32_t)id >= 0xF0000000u`. Cosmetic (log only).

**R3 — `phase1.cpp:7050`: same high-half-blind band test in the `[KH]` diagnostic.**

```cpp
const unsigned int band = (objId >= 0xF0000000ull && objId < 0xF8000000ull) ? 1u : 0u;
```

Identical shape to R2, and it feeds the `minted`/`authored` label at `:7051-7052`. Same cosmetic fix.

**R4 — `phase1.cpp:9191-9193`: the ghost liveness check depends on registry *coverage*, not width.**

```cpp
if (g_ghostShip && g_ghostObjId) {
    if (ResolveEntityById(g_ghostObjId) != (Entity*)g_ghostShip) {
        ... g_ghostShip = nullptr; g_ghostObjId = 0; ...
```

Ids match width-wise. But `ResolveEntityByIdRaw` looks the id up in the registry at
`0x04DD9824 + 0x10` (`:4558-4560`), while `entity-id.md` §2.2 proves the *other* map
(`mgr+0xA4`) only ever receives entries for `HIDWORD(id) != 0`. If the `+0x10` registry is similarly
authored-only, a **locally minted** ghost id never resolves, `ResolveEntityById` returns `nullptr`,
and the comparison is `nullptr != g_ghostShip` → true → the ghost is dropped on the very next frame
it is probed. The width is not the defect; the identity's *namespace* is. `entity-id.md` §5 item 1
(`byte_27F4AC6`) is the related gate.
*Minimal fix:* none until probed — but make the failure visible by logging which side was null
(`resolved==0` vs `resolved!=g_ghostShip`), so a registry miss is not indistinguishable from a
streamer reclaim.

**R5 — `phase1.cpp:4637-4651`: `GuestObjFindResolve` lets the *guest* resolve a *host* id.**

```cpp
static unsigned int GuestObjFindResolve(uint64_t objId) {
    if (!objId || !g_idResolver) return 0;
    ... Entity* e = ResolveEntityById(objId); ...
```

Per `entity-id.md` §1.4 the mint is "an interlocked increment of one process-wide counter", i.e.
**per-process**. A host-minted id is a small integer that the guest's own counter can also have
issued to an unrelated object. The guard at `:4595` (`GetObjectID() == id`) verifies only that
*some* object on this machine carries that number — it cannot distinguish "the peer's entity" from
"my entity with the same number". So this can *match the wrong body*, and the code's own comment at
`:4634` concedes "On the host an objId IS the engine's own id". This is an aliasing hazard, not a
width hazard, and it is bounded by the fallback ordering (snapshot dict first).
*Minimal fix:* gate the resolver to the host lane (`g_entHost`) or require that the id not be in the
local mint band before trusting a cross-process hit.

**R6 — `ops/evidence/proxy-source-fix-spec.md:199/248/301/455`: `ObjIdKey()` — do not implement as
specified.** The spec's whole purpose is a truncation helper, and the value it would truncate is the
same one `EntityState::objId` and the wire `wireId` keep at 64 bits (§2 rows 6, 8). That *is* the
mixed-comparison bug shape — it just has not been written yet.
*Minimal fix:* define `static inline uint64_t ObjIdKey(uint64_t id) { return id; }` (identity, so the
call sites stay readable and the decision is one line), or delete the helper from the spec. If a
compact 32-bit key is genuinely needed for a hash table, use `ShadowHash()`'s existing 64-bit
multiply (`net.cpp:147`) rather than the low half.

### BROKEN (0)

No site in HEAD can fail to match an id because of bit width.

## 7. Adjacent width-hygiene issues (same family, found while auditing)

1. **`phase1.cpp:8302` passes a phantom second argument** to a callee that takes `this` only —
   `Hook::CallClassMethod<uint64_t, void*>(0x9F0B50, obj, 0u)`. Independent of width; already
   documented in `entity-id.md` §4.3 item 1 (callee's `retn` at `0x9f0b5f` is plain). Not fixed here
   (read-only audit).
2. **The comment at `:8291-8292` ("only ids < 0xF0000000 are wire-portable") is not enforced
   anywhere.** Nothing rejects or rewrites a non-portable id before `net.cpp` encodes it, so the
   claim is documentation, not a guard. See UNPROVEN 3.
3. `es.key` is deliberately 32-bit and shares no value space with `objId`; if a future change ever
   falls back to "match by key when objId is 0" across peers, that *would* create the first genuine
   truncated-identity comparison in the file. Currently the fallback is local-index only (`:3773-3777`).

## 8. UNPROVEN (do not build on these without a probe)

1. **`HIDWORD(id)` for ships/guards.** `entity-id.md` §5 item 2: whether the naval path mints
   (high half 0) or is pre-assigned with `hi == 1` is unestablished. Every 64-bit holder is
   therefore correct-by-construction but its upper half is **not proven zero** for real entities.
   Cheap probe: log `(unsigned)(id >> 32)` for the Jackdaw and one guard (the `[IB]` line at `:8381`
   already prints exactly this) and confirm it is 0.
2. **`byte_27F4AC6`** (`entity-id.md` §5 item 1) — if 0, `sub_A200D0` returns 0 for every object and
   *all* id comparisons degenerate to "no match" regardless of width. Not probed.
3. **Whether any code path enforces the "portable band" policy.** The comment at `:8291-8292` and the
   diagnostic at `:7050` imply it; no rejection, rewrite or gate was found in `src/`.
4. **Registry coverage at `0x04DD9824 + 0x10`** (R4): whether locally minted ids are present in the
   `+0x10` table. This decides whether R4 is a cosmetic logging issue or a per-frame ghost despawn.
   `entity-id.md` does not cover the `+0x10` table (it documents `mgr+0x4` and `mgr+0xA4` only).
5. **Whether `s_guestObj`/`GuestObjFindResolve` has ever produced a false positive** (R5). The
   `[Mirror] objId=%llu rebound via resolver` line (`:4651`) exists precisely to observe this; no
   log evidence was reviewed in this pass.
6. **`ProxySrcPair`/`g_proxySrcRing`/`ProxySrcGhostId*`** from `proxy-source-fix-spec.md:455` —
   whether any of them landed after HEAD. `git grep` at HEAD finds only `g_proxySrcs` (a pointer
   ring), so this audit covers HEAD only.
