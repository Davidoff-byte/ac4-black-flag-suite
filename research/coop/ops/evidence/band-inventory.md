# Band inventory — naval band code that was never mapped

SP idb: `ref\ida\AC4BFSP.exe.i64` — sha256 `bc11ad79…ab5150` (matches the RULES-RE.md pin).
Base `0x400000`, 32-bit. Total functions **128,618 → 131,573** after this pass.

Method note: this job did **not** rely on `lookup_funcs`/`find_bytes` at large batch sizes — both
silently truncate by output size. `find_bytes` returns garbage at `limit=10000` (10 matches, `n=10000`);
it is correct only at `limit≤1000` with `cursor.next` paging. `xrefs_to` caps `xref_count` at its
`limit` argument (verified: `sub_A094D0` → `xref_count 1` at limit 1, `1000` at limit 1000). All counts
below were taken with `entity_query` at `count=500` (the largest page size that does not truncate) and
`xrefs_to` at `limit=300` batch 100.

---

## 1. Functions defined, per band

Prologue families swept (rule 3): `55 8B EC` (EBP frame), `8B FF 55 8B EC` (hotpatch NOP + EBP frame),
`53 8B DC` (EBX/aligned frame). **Not** swept: `56 8B F1` (thiscall, frameless), SEH
(`6A FF 68 … 64 A1 00 00 00 00`), and other frameless prologues — so these numbers are a **lower bound**
on the still-undefined code in these bands.

| band | range | before | after | created |
|---|---|---|---|---|
| band1 — naval/core | `0x1050000–0x1100000` | 3,425 | 4,029 | **+604** |
| band4 — (secondary) | `0x1100000–0x1200000` | 4,972 | 6,156 | **+1,184** |
| band2 — GcLShip | `0x1200000–0x12A0000` | 2,859 | 3,548 | **+689** |
| band3 — ship-region 2 | `0x1300000–0x1350000` | 1,778 | 2,256 | **+478** |
| **total** | | 13,034 | 15,989 | **+2,955** |

Overlap check (a new function start inside another function's `[start,start+size)`): **0 overlaps** in all
four bands — the defines split nothing; they filled genuine undefined regions. Decompile verified clean on
8 sampled/known functions (naval manager ×4, damage writers ×2, top-2 hubs ×2), all `ok`.

---

## 2. Most-referenced 10 per band (xrefs_to, capped at 300; ~900 of ~16k entries dropped by batch truncation)

High xref density = engine entry points.

**band1 `0x1050000–0x1100000`**
| addr | name | xrefs |
|---|---|---|
| 0x105B470 | sub_105B470 | 192 |
| 0x10A9F80 | sub_10A9F80 | 138 |
| 0x10FC720 | sub_10FC720 | 116 |
| 0x1084FF0 | sub_1084FF0 | 101 |
| 0x10AB8C0 | sub_10AB8C0 | 79 |
| 0x10EFC30 | sub_10EFC30 | 73 |
| 0x10A6360 | sub_10A6360 | 66 |
| 0x10B9140 | sub_10B9140 | 64 |
| 0x10EF420 | sub_10EF420 | 61 |
| 0x10FD040 | sub_10FD040 | 58 |

**band4 `0x1100000–0x1200000`**
| addr | name | xrefs |
|---|---|---|
| 0x11A3180 | sub_11A3180 | 159 |
| 0x11020D0 | sub_11020D0 | 158 |
| 0x1165B60 | sub_1165B60 | 155 |
| 0x11B44C0 | sub_11B44C0 | 130 |
| 0x114A6A0 | sub_114A6A0 | 95 |
| 0x112D810 | sub_112D810 | 88 |
| 0x118B780 | sub_118B780 | 76 |
| 0x110BF50 | sub_110BF50 | 65 |
| 0x11DDED0 | sub_11DDED0 | 63 |
| 0x117F0C0 | sub_117F0C0 | 61 |

**band2 `0x1200000–0x12A0000`**
| addr | name | xrefs |
|---|---|---|
| 0x1243A70 | nullsub_25 | 300 |
| 0x1260540 | sub_1260540 | 127 |
| 0x1256C90 | sub_1256C90 | 107 |
| 0x12605A0 | sub_12605A0 | 49 |
| 0x122BA20 | sub_122BA20 | 36 |
| 0x123A5B0 | sub_123A5B0 | 32 |
| 0x121F3E0 | sub_121F3E0 | 29 |
| 0x1238BB0 | sub_1238BB0 | 29 |
| 0x1281250 | sub_1281250 | 29 |
| 0x1247C50 | sub_1247C50 | 28 |

**band3 `0x1300000–0x1350000`**
| addr | name | xrefs |
|---|---|---|
| 0x130E160 | sub_130E160 | 105 |
| 0x1311470 | sub_1311470 | 73 |
| 0x1311540 | sub_1311540 | 53 |
| 0x133A4C0 | sub_133A4C0 | 48 |
| 0x1346460 | sub_1346460 | 48 |
| 0x1343680 | sub_1343680 | 45 |
| 0x13114E0 | sub_13114E0 | 39 |
| 0x133AE10 | sub_133AE10 | 38 |
| 0x1301E40 | sub_1301E40 | 32 |
| 0x1343210 | sub_1343210 | 28 |

---

## 3. Spawn / registration surface

### 3.1 de-register → register pair — FOUND

`sub_107D1D0` (remove) and `sub_109B500` (insert) are a matched pair on the **same container**
(array base @ `+0x3E8`, capacity @ `+0x3EC & 0x3FFF`, **count @ `+0x3EE`**, element stride **0xD0 = 208**).

Remove — `sub_107D1D0` loops the strided array for a matching id, then swap-removes and decrements the count:

```c
result = *(unsigned __int16 *)(this + 1006);          // count = this+0x3EE
for ( i = *(_DWORD *)(this + 1000); ; i += 208 ) {    // array base = this+0x3E8, stride 208
  v8 = (*(int *)(*(_DWORD *)i + 8) >> 31) & **(_DWORD **)i;   // id decode
  if ( v8 == a2 ) break;                               // match by id
  ...
}
if ( v6 + 1 != v9 )
  sub_1066950(208 * v9 + *(_DWORD *)(this + 1000) - 208);  // move last -> slot
sub_1285DF0(208 * v9 + *(_DWORD *)(this + 1000) - 208);    // release last
--*(_WORD *)(this + 1006);                             // DECREMENT count (+0x3EE)
```

Insert — `sub_109B500` searches for an existing id and, if absent, constructs + appends + **increments** the count:

```c
v13 = *(unsigned __int16 *)(v9 + 1006) + 1;
*(_WORD *)(v9 + 1006) = v13;          // INCREMENT count (+0x3EE)
v13 *= 208;
v14 = v13 + v12 - 208;                // append slot = base + (count-1)*208
*(_DWORD *)v14 = v20;                 // write handle + refcount fields
*(_DWORD *)(v14 + 4) = v21;
*(_DWORD *)(v14 + 8) = v22;
```

### 3.2 alloc → construct → insert into count/strided array — FOUND

`sub_109B500` is exactly this shape: `sub_128D1E0(&v20)` constructs the element, `sub_106A020` grows the
array when `count+1 > capacity`, then the strided append above. Element = 208 bytes: `+0` handle (refcounted
ptr), `+4`/`+8` refcounted ptrs, `+16` 196-byte payload (`sub_1045840`), `+192`/`+193` bytes.

### 3.3 handle mint / HandleManager insert — FOUND (decode matches 0xA200D0)

The id comparison used by both insert and remove is the **compressed-handle decode**:

```c
(*(int *)(*(_DWORD *)elem + 8) >> 31) & **(_DWORD **)elem
```

This is the same `(u32 >> 31) & *ptr` pattern as `HandleContainer_ResolveObjectID` @ `0xA200D0` — the
registry elements store refcounted handles (`_InterlockedExchangeAdd(ptr+4, 1)` / `_InterlockedDecrement`
+ `sub_A094D0` release throughout). The registry is a **handle-indexed entity/actor table**, not a flat
value array.

---

## 4. Naval-manager cross-check — CONFIRMED, with one correction

The earlier reading (functions "found without definitions") is resolved; all four decompile cleanly now.

- `sub_109B500` = **register/insert** (the `+0x3EE` increment). `__userpurge` (EBP is a param register —
  which is *why* its prologue is the `53 8B DC` aligned-frame form, not `55 8B EC`).
- `sub_12350A0` = **caller / registration driver**. `sub_109B500(v2[348], &savedregs, v2[41]);` — registers
  entity id `v2[41]` into the manager at `v2[348]`, then registers a component batch
  (`sub_128C8F0()` get-instance + `sub_507020(...)==1` + `sub_1234xxx` per component).
- `sub_107D1D0` = **remove/deregister** (the `+0x3EE` decrement).
- `sub_1066950` = element move helper (swap-remove: copies `+0/+4/+8` refcounted, `+16` via `sub_105ECA0`,
  `+192/+193`).

**Correction to "sub_109B500 is the only `+0x3EE` increment":** the field is written by *two* functions —
`sub_109B500` **increments** it (register) and `sub_107D1D0` **decrements** it (deregister). The "exactly one
writer" claim as previously stated is wrong on its face. Method/coverage caveat (rule 3): this was observed by
decompiling the four known functions and their direct callees, **not** by an exhaustive
`mov/lea+inc/add` instruction sweep over the band for `[reg+0x3EE]`. So "these two are the *only* writers"
remains **[UNPROVEN]**; "these two *are* writers" is **CONFIRMED**.

---

## 5. Damage writers — corrected

- **`0x120C30` is 96 bytes of `0x00`** (verified `get_bytes 0x120C00–0x120C60` → all `0x00`, and
  `0x120B80–0x120C80` → all `0x00`; `lookup_funcs` → "Not a function"). It is alignment padding, **not** a
  function. The earlier "damage/hull writer at 0x120C30" was a misread (rule 7 case: "damage source
  unmappable" was IDA without `define_func` — but here the address is not code at all).
- **`sub_121F2F0`** — clamp setter: `*(this + 45) = (a2 > 1.0) ? a2 : 1.0;` (byte offset `0xB4`).
- **`sub_1225A10`** — the actual hull/damage writer. Writes the hull field `GcLShip+0xD0`:
  `*(float *)(this + 208) = a2;` (and `this+1312`). Calls vtable slots **`0xB0` (176), `0x90` (144),
  `0x1B8` (440, a `double` getter/rate), `0x198` (408)**.

**"0x1B4 getter ∩ 0x12C setter" intersection is EMPTY** (the "damage-source gap" as stated):
```
CLAIM: no function in 0x1200000–0x12A0000 both calls [vtable+0x1B4] and [vtable+0x12C]
METHOD: find_bytes "FF ?? B4 01 00 00" and "FF ?? 2C 01 00 00", whole binary, filtered to band2
COVERED: call [reg+disp32] encoding only (modrm 0x90–0x9F). NOT covered: SIB [reg+reg*N+disp],
         mov reg,[reg+disp]; call reg, computed/lea'd vtable addresses, 16-bit disp.
VERDICT: NEGATIVE (for the direct-call encoding) — 0x1B4 has 1 whole-binary hit (0x10858AF, band1),
         0x12C has 8 whole-binary hits, none in band2.
```
Most likely the earlier "0x1B4 / 0x12C" were off-by-one-slot misreads of the *actual* slots the hull
writer uses (`0x1B8` getter, direct field store `this+208` for the write). The damage-write path is
`sub_1225A10`, not a vtable setter.

---

## 6. RE targets discovered

Each address has a concrete reason; nothing padded.

| addr | why it matters |
|---|---|
| `0x109B500` sub_109B500 | naval entity **register/insert** seam — the `+0x3EE` count increment; ghost-proxy/registration hook point |
| `0x107D1D0` sub_107D1D0 | naval entity **deregister/remove** seam — paired with the insert; the co-op despawn hook |
| `0x12350A0` sub_12350A0 | **registration driver**: registers entity id `v2[41]` into manager `v2[348]` then a component batch — the spawn/attach entry point |
| `0x1066950` sub_1066950 | swap-remove element move helper — used by remove; defines the 208-byte element copy semantics |
| `0x1225A10` sub_1225A10 | **hull/damage writer** — the single place that stores `GcLShip+0xD0`; the damage-source gap resolves here |
| `0x121F2F0` sub_121F2F0 | clamp setter (`max(1.0, x)` into `this+0xB4`) — secondary damage/ratio write |
| manager object (`this` of sub_109B500 / `v2[348]` of sub_12350A0) | the **registry struct**: array base `+0x3E8`, capacity `+0x3EC&0x3FFF`, count `+0x3EE`, stride `0xD0` — the entity table a co-op must replicate |
| `0xA200D0` HandleContainer_ResolveObjectID | reference decode for the registry's `(u32>>31)&*ptr` handle mint — compare against the registry id decode |
| `0x105B470` sub_105B470 | 192 direct xrefs — top band1 hub, the ship getter used by the hull writer (`sub_105B470(this+1392)`) |
| `0x1243A70` nullsub_25 | 300 xrefs — top band2 hub (stub); likely a debug/no-op dispatch target, useful as a stable anchor |

---

## Method integrity

- `find_bytes`: `limit≤1000` only (10000 truncates). `entity_query`: `count≤500` only.
- `xrefs_to`: `xref_count` is capped at `limit`; used `limit=300` (hubs capped at 300, `nullsub_25` is ≥300).
- `lookup_funcs`: truncates large batches; used only in ≤200-chunks for mapping call sites.
- idb saved and closed (`idb_save` ok, `idb_close` saved=true). Project `ref\ida\AC4BFSP.exe.i64` now
  carries the 2,955 new functions (verified by re-open: 131,573 total).
