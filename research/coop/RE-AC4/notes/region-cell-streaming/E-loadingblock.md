# RegionLayoutLoadingBlock — what it actually is

IDB session: **4f76b23d** (`...\Assassin's Creed IV Black Flag\AC4BFSP.exe.i64`, shared, read-only)
Method: `ida.xrefs_to`, `ida.get_bytes`, `ida.decompile`, `ida.analyze_batch` only. No renames, no comments.

## 0. Answer up front

**`RegionLayoutLoadingBlock` is a 20-byte reflected data record holding two small arrays of pointers/handles. It is NOT a
streaming cell: it has no position, no radius, no bounding box, no residency flag and no distance test. Its entire
8-slot vtable is reflection plumbing (destructor, serialize, clone, get-class, clear-array).**

Therefore the region-cell load distance is *not* applied in this class, and task 4 ("find the float compared against
distSq") has a negative result **by construction**: there is no field in this class that a distance could be compared
against. A bounding sphere/box is equally absent.

---

## 1. Vtable confirmation

`off_1E64D4C` is a real vtable, written by exactly two sites:

- `0x6EC964` in `sub_6EC960` → `*this = &off_1E64D4C;` (this sets it from a **destructor** body: it frees members, then
  tail-calls `sub_A1C980`)
- `0x6F2C0C` inside the function at `0x6F2C00` (not yet defined in IDA; raw bytes
  `55 8b ec 56 8b 75 08 6a 00 8d 4e 04 c7 06 4c 4d e6 01 e8 ...` = `push ebp / mov ebp,esp / push esi / mov esi,[ebp+8] /
  push 0 / lea ecx,[esi+4] / mov dword ptr [esi], 1E64D4Ch / call ...`) → this is the **constructor**.

Slot dump from `0x1E64D44` (16-byte read window, `0x1E64D4C` = `70 0b 6f 00`):

| idx | slot addr | value | function | what it is |
|----|-----------|-------|----------|-----------|
| 0 | `0x1E64D4C` | `0x006F0B70` | `sub_6F0B70` | scalar deleting destructor (`sub_6EC960` + `operator delete`) |
| 1 | `0x1E64D50` | `0x01243A70` | `nullsub_25` | empty (`retn 4`) — stub, 38686 callers |
| 2 | `0x1E64D54` | `0x006E6AC0` | `sub_6E6AC0` | **serialize** array B (+0x0C) with per-element type hash |
| 3 | `0x1E64D58` | `0x006EC8D0` | `sub_6EC8D0` | **clone / copy-construct** into a fresh instance |
| 4 | `0x1E64D5C` | `0x01243A70` | `nullsub_25` | empty, same stub as slot 1 |
| 5 | `0x1E64D60` | `0x006DD790` | `sub_6DD790` | **get class descriptor** → `return off_2799008;` |
| 6 | `0x1E64D64` | `0x006C7780` | `sub_6C7780` | `return 0;` — generic stub (13294 data refs across the type tables) |
| 7 | `0x1E64D68` | `0x004DE850` | `sub_4DE850` | **clear** array A (+0x04): free storage, set count 0 |

**Slot count = 8.** Next dword after slot 7 is `0x1E64D6C = 0x43960000` (= 300.0f), which is *not* a code pointer and
not part of this vtable — unrelated neighbouring data (the `.rdata` blob packs vtables at 4-byte alignment, so the
preceding qword `0x1E64D44` is also not an RTTI COL; there is no RTTI pointer for this vtable).

## 2. Decompiled slot bodies (verbatim)

### slot 0 — `sub_6F0B70` (deleting destructor)
```c
_DWORD *__thiscall sub_6F0B70(_DWORD *this, char a2)
{
  sub_6EC960(this);
  if ( (a2 & 1) != 0 )
    operator delete(this);
  return this;
}
```

### `sub_6EC960` (real destructor body — this is where the layout is readable)
```c
int __thiscall sub_6EC960(_DWORD *this)
{
  *this = &off_1E64D4C;
  if ( (*(this + 4) & 0x4000) == 0 )
    sub_681570(*(this + 3), *(this + 3) + 4 * *((unsigned __int16 *)this + 9));
  if ( (*(this + 4) & 0x8000) == 0 )
  {
    v2 = *(this + 3);
    if ( v2 )
    {
      v3 = sub_80AC30(*(this + 3));
      (*(...)(**(_DWORD **)dword_2AC40F0 + 20))(*(_DWORD *)dword_2AC40F0, v2, v3);
    }
  }
  if ( (*(this + 2) & 0x4000) == 0 )
    sub_42EAB0(*(this + 1), *(this + 1) + 4 * *((unsigned __int16 *)this + 5));
  if ( (*(this + 2) & 0x8000) == 0 ) { /* same two-step release on member at +4 */ }
  return sub_A1C980(this);
}
```

### slot 2 — `sub_6E6AC0` (serialize array B)
```c
int __thiscall sub_6E6AC0(unsigned __int16 *this, int a2)
{
  v3 = this + 6;                                   // byte +0x0C
  result = sub_105DDB0(this + 6, off_2798FC4);     // begin writing container
  for ( i = 0; i < *(this + 9);                       // count at byte +0x12
        result = sub_9F54F0(1516049155, *v3 + 4 * i++, off_2798FC4) )  // 0x5A5D1303
    ;
  return result;
}
```

### slot 3 — `sub_6EC8D0` (clone)
```c
int __thiscall sub_6EC8D0(int this, int a2, int a3)
{
  v4 = sub_A38120((int)off_2799008, a2);      // allocate instance of THIS class type
  sub_A2B630(this, v4);                       // copy scalar/base part
  nullsub_26();                               // no-op in this build
  sub_616640(*(unsigned __int16 *)(this + 10), dword_4DD5EE0);
  sub_610A90(*(_DWORD *)(v4 + 4), *(_DWORD *)(this + 4), *(unsigned __int16 *)(this + 10), a3);  // copy array A
  sub_1455090(*(unsigned __int16 *)(this + 18), dword_4DD5EE0);
  sub_A2B870(*(_DWORD *)(v4 + 12), *(_DWORD *)(this + 12), *(unsigned __int16 *)(this + 18), 0);  // copy array B
  return v4;
}
```

### slot 5 — `sub_6DD790` (class descriptor)
```c
_UNKNOWN **sub_6DD790() { return off_2799008; }
```

### slot 7 — `sub_4DE850` (clear array A)
```c
char __thiscall sub_4DE850(int this)
{
  v1 = this + 4;
  result = ~(unsigned __int8)(*(_DWORD *)(this + 8) >> 14);
  if ( (*(_DWORD *)(this + 8) & 0x4000) == 0 )
  {
    sub_42EAB0(*(_DWORD *)v1, *(_DWORD *)(this + 4) + 4 * *(unsigned __int16 *)(this + 10));
    result = 0;
  }
  *(_WORD *)(v1 + 6) = 0;
  return result;
}
```

## 3. Struct layout (every offset touched)

Class size is **0x14 (20)** — corroborated independently below by the type descriptor's size field.

| offset | type | touched in | meaning (inference marked) |
|--------|------|-----------|-----------------------------|
| +0x00 | `void**` | `sub_6EC960`, `0x6F2C00` | vtable → `0x1E64D4C` |
| +0x04 | `ptr` | dtor, `sub_4DE850`, `sub_6EC8D0` | array **A** element storage (4-byte stride → array of ptr/ref handles) |
| +0x08 | `u16` | `& 0x4000`, `& 0x8000`, clear, copy | array A **flags**. `0x4000` ⇒ skip `sub_42EAB0` free (inference: *not owned / static*); `0x8000` ⇒ skip allocator release (inference: *allocated from a pool, allocator tells length*). IDA reads this as a dword because it pulls in +0x0A |
| +0x0A | `u16` | `*((u16*)this+5)`, `*(u16*)(this+10)`, clear | array A **count** |
| +0x0C | `ptr` | dtor, `sub_6E6AC0`, `sub_6EC8D0` | array **B** element storage (4-byte stride) |
| +0x10 | `u16` | `& 0x4000`, `& 0x8000` | array B **flags** (same 2-bit convention) |
| +0x12 | `u16` | `*((u16*)this+9)`, `*(u16*)(this+18)` | array B **count** |

So the object is exactly: `vptr; {ptr data; u16 flags; u16 count} a; {ptr data; u16 flags; u16 count} b;` — two
`ArrayRef`/`TArray`-style members, nothing else. No floats, no vectors, no ids, no names.

## 4. Name proof — the type descriptor at `0x279A1A8` (resolves the "zero xrefs" puzzle)

`off_2799008` (returned by vtable slot 5) → `0x0279A1A8`. Raw bytes:

```
0x279A1A8: c8 8f 79 02 | 00 00 00 00 | 00 00 00 00 | bc 40 e6 01 | 02 00 00 00
0x279A1BC: 67 02 f8 f3 | 14 00 00 00 | 00 ... 00
0x279A1D0: ff 7f ff 7f | 00 2c 6f 00 | 00 ...
```

| off | value | note |
|-----|-------|------|
| +0x00 | `0x02798FC8` | parent/namespace or property-list object (not chased) |
| +0x0C | **`0x01E640BC`** | **pointer to the string "RegionLayoutLoadingBlock"** |
| +0x10 | `0x00000002` | kind/flags (2 ⇒ reflected class, cf. 0x279A208 sibling record) |
| +0x14 | `0xF3F80267` | name hash (the crc32 key the records are indexed by) |
| +0x18 | **`0x00000014`** | **instance size = 0x14 = 20 bytes — matches the layout above exactly** |
| +0x28 | `0x7FFF7FFF` | default flags mask |
| +0x2C | `0x006F2C00` | **factory / constructor** — the same function that writes `off_1E64D4C` |

This closes the loop with three independent agreements: (a) the string at `0x1E640BC`, (b) `sizeof == 0x14` == the
destroyer's field span, (c) the factory in the descriptor is the function that installs vtable `0x1E64D4C`.

**Note for the earlier stage:** `xrefs_to(0x1E640BC)` returns 0 only because `0x279A1B4` is *undefined data* in this
IDB, so IDA never typed it as an offset. The pointer is there. "Zero xrefs ⇒ name unreachable" was a tooling artifact.

## 5. Distance / culling search — result: nothing

Searched all 8 slots (bodies quoted above) plus their immediate callees (`sub_681570`, `sub_A1C980`, `sub_105DDB0`,
`sub_9F54F0`, `sub_A38120`, `sub_A2B630`, `sub_610A90`, `sub_A2B870`, `sub_42EAB0` — all reached only as allocator /
serializer / array helpers):

- no `sub_70E810`, no `sub_6BC3A0`, no view/camera dereference, no `view+0x30`;
- no `distSq`, no `sqrt`, no dot product, no `dx*dx+dy*dy+dz*dz`;
- **no float constants at all** in the vtable region — the only floats in the neighbourhood (`300.0f` at `0x1E64D6C`,
  `1200.0f` at `0x1E64D70`) are outside the 8-slot table and are not referenced by any slot;
- no radius field: there is nowhere in a 20-byte `{vptr, ptr, u16, u16, ptr, u16, u16}` to keep one.

The only numeric constants in any slot are flags (`0x4000`, `0x8000`) and the element type hash `0x5A5D1303`.

## 6. `sub_4B8000` / `sub_41E7F0` (task 5)

```c
int __stdcall sub_4B8000(int a1, int a2)
{
  v2 = *(unsigned __int16 *)(a2 + 218);          // +0xDA  u16 count
  v3 = 0;
  if ( *(_WORD *)(a2 + 218) )
  {
    do
      sub_41E7F0(a1, *(_DWORD *)(*(_DWORD *)(a2 + 212) + 8 * v3++));   // +0xD4 array, stride 8
    while ( v3 < v2 );
    *(_WORD *)(a2 + 218) = 0;                    // drain: count := 0
    return 0;
  }
  *(_WORD *)(a2 + 218) = 0;
  return result;
}
```

```c
int __thiscall sub_41E7F0(void *this, int a2, int a3)
{
  sub_A062A0(0);
  (*(...)(*(_DWORD *)this + 84))(this, a2, a3, (int)this + 56, v5);   // virtual slot 21
  sub_70B270(v5, 0);
  sub_41CAF0(a2, a3, v5);
  sub_709690(this, 0);
  return sub_415A80(v5);
}
```

**One line:** `sub_41E7F0` is a *per-item emit/dispatch* — it builds a scratch record on the stack (`v5`), calls the
host's virtual #21 with `(this, a2, a3, this+0x38, &v5)` to fill it, feeds it to `sub_41CAF0(a2, a3, v5)`, and clears
the host — it is **not** a destructor or a free: nothing is released and `a1` is untouched except through the virtual.

`sub_4B8000` is itself a vtable slot (data xref from `0x1E469F4`), i.e. a virtual "flush my pending list" on a *different*
class whose pending list is `+0xD4` (array, stride 8) / `+0xDA` (u16 count). Consistent with a deferred work queue, not
with region unload. Nothing here references `RegionLayoutLoadingBlock`'s layout.

## 7. Verdict

1. **`RegionLayoutLoadingBlock` is a data-loading record, not a runtime cell.** It is a 20-byte reflected object with two
   pointer arrays (nested `{ptr,u16 flags,u16 count}`), produced by factory `0x6F2C00`, serialized by slot 2 (array B,
   element type hash `0x5A5D1303`), cloned by slot 3 via the type descriptor's allocator. Semantically it is "a block of
   things to load", i.e. a chunk of the `RegionLayout` asset that a loader consumes — the *description* of a region
   load, not the loaded cell and not the distance test.
2. **No load distance is applied here.** Task 4 is answered negatively: no `distSq`/radius/bounding-sphere/box test
   exists in this class or its slots. Any region streaming radius must live in the manager
   (`RegionLayoutManager` @ `0x1E68090`) or in whatever consumer reads the `RegionLayout` asset — **not** in
   `RegionLayoutLoadingBlock`.
3. **`sub_4B84F0` remains unproven** as a streaming path; nothing found here rehabilitates it, and nothing here
   contradicts the prior finding that it sits in the AI gather task.
4. **Actionable lead for the next stage:** resolve `<element type>` by matching a crc32 of a candidate class name to
   **`0x5A5D1303`** (the serialize hash in `sub_6E6AC0`), and enumerate sibling descriptors around `0x279A1A8` /
   `0x279A208`, which are the real class registry (`{…, name ptr @+0x0C, hash @+0x14, size @+0x18, factory @+0x2C}`).
   Walking that registry for names containing `RegionLayout` is the reliable way to find the class that *does* hold
   cell coordinates/residency.
