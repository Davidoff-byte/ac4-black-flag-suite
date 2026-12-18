# F — Owner trace: `RegionCellDataLoadingDistance` (`+8` u16)

IDB: `AC4BFSP.exe.i64` — session `4f76b23d` (shared, not closed).
All quotes below are verbatim Hex-Rays output / IDA disassembly, not paraphrases.

---

## 1. Field offset and width — VERIFIED `+8`, `uint16` (2 bytes)

The earlier ambiguity (`+8` vs `+4`) is resolved: **byte offset `+8`, width 2 bytes.**
The `this+4` form seen in slots 2 and 3 is because those slots type `this` as `_WORD *`,
so index `4` == byte offset `8`.

### Constructor `sub_54F5B0` (decompiler fails; disassembly is authoritative)

```
54f5b0  push ebp
54f5b1  mov  ebp, esp
54f5b3  push esi
54f5b4  mov  esi, [ebp+8]
54f5b7  mov  ecx, esi
54f5b9  call sub_5EFBE0
54f5be  mov  eax, 5Fh ; '_'
54f5c3  mov  dword ptr [esi], offset off_1E4F490
54f5c9  mov  [esi+8], ax          <-- u16 store, byte offset +8
54f5cd  pop  esi
54f5ce  pop  ebp
54f5cf  retn
```

Note: `sub_54F5B0` has **no `retn 4`** and takes its object from `[ebp+8]` — it is a
`__cdecl`-style "construct at address" function, matching the reflected-ctor signature
the factory invokes (see §2). Also note `sub_5EFBE0` is called on `ecx=esi` first and
`mov [esi], off_1E4F490` comes *after* it — the vptr is set by the ctor, not by the callee.

### Slot 2 `sub_54F570` — deserialize u16 out of the stream into `+8`

```c
unsigned int __thiscall sub_54F570(_WORD *this, int a2)
{
  unsigned int result; // eax

  sub_1426140(a2);
  result = *(_DWORD *)(a2 + 20) + 2;
  if ( result > *(_DWORD *)(a2 + 24) )
    result = sub_9F0990(a2);
  *(this + 4) = **(_WORD **)(a2 + 20);      /* this+4 * 2 == +8 bytes */
  *(_DWORD *)(a2 + 20) += 2;                /* cursor += 2 */
  return result;
}
```

`this` is `_WORD *`, so `*(this + 4)` is the 16-bit word at byte `+8`.
The stream cursor is `a2+20` (current), bound is `a2+24` (end); it reads one word and
advances by exactly 2. **This is the on-disk/stream representation: a single u16.**

### Slot 3 `sub_54F600` — copy `+8` into a target object at `+8`

```c
int __thiscall sub_54F600(_WORD *this, int a2, int a3)
{
  int v4; // esi

  v4 = sub_A38120((int)off_2767FAC, a2);
  sub_14E6C60(v4, a3);
  *(_WORD *)(v4 + 8) = *(this + 4);         /* target[+8] = this[+8], word */
  return v4;
}
```

Byte `+8` on the source, byte `+8` on the destination — **the field is at `+8` in both**,
and the name (`RegionCellDataLoadingDistance`) travels with it to the same slot.

---

## 2. Xrefs to ctor / dtor

| Target | Xrefs | Sites |
|---|---|---|
| `sub_54F5B0` (ctor) | **0** | `"No cross-references to this address"` |
| `sub_54F5D0` (dtor) | 1, `data` | `0x1E4F490` (vtable slot 0) |
| `sub_54F600` (slot 3) | 1, `data` | `0x1E4F49C` (vtable slot 3) |

**No caller allocates it.** The constructor is reachable only through the reflection
record `0x276A358 + 0x28`, i.e. indirectly through the factory below. There is therefore
**no `new`/stack allocation site that would name a containing class**.

### The factory that calls the ctor pointer — `sub_A38120`

```c
int __cdecl sub_A38120(int a1, int a2)
{
  int result; // eax
  int v3; // edi
  int v4; // eax
  int v5; // edi

  result = a2;
  if ( !a2 )
  {
    v3 = *(_DWORD *)(a1 + 24);
    v4 = sub_A085B0(v3, *(_BYTE *)(a1 + 88) & 0x7F, dword_4DD5EE0);
    v5 = sub_4061F0(v3, 1, v4);
    (*(void (__cdecl **)(int))(a1 + 48))(v5);   /* <-- reflected ctor callback */
    return v5;
  }
  return result;
}
```

`(*(a1+48))(v5)` is the reflected-constructor dispatch (matches the ctor's
"construct at `[ebp+8]`" ABI). `a1` is a reflection-graph descriptor; slot 5
(`sub_54D7E0`) returns the graph root for this type:

```c
_UNKNOWN ***sub_54D7E0()
{
  return off_2767FAC;
}
```

**Conclusion on ownership (inference, clearly flagged):** `RegionCellDataLoadingDistance`
is *not* an embedded member with a normal owning container. It is a **reflection-node
carrier**: the reflection system instantiates it standalone, and slot 3 copies its single
payload into a caller-supplied target object at `+8`. The "owning class" question as posed
has no single answer in code — the type is a *field descriptor* whose payload is injected
into whichever object the reflection copy targets. This is consistent with the zero-xref
ctor.

---

## 3. All 17 slots of vtable `0x1E4F490`

Raw bytes read at `0x1E4F490` (68 bytes):

```
d0 f5 54 00 | b0 0a 9f 00 | 70 f5 54 00 | 00 f6 54 00 | 70 3a 24 01
e0 d7 54 00 | 80 77 6c 00 | a0 8b 40 00 | 70 3a 24 01 | 70 3a 24 01
60 eb 69 01 | 70 3a 24 01 | 80 77 6c 00 | a0 91 75 01 | 70 3a 24 01
70 3a 24 01 | b0 44 42 00
```

| # | Address | Symbol | What it does / field touched |
|---|---|---|---|
| 0 | `0x0054F5D0` | dtor | `*this = &off_1E4F490;` then `sub_5EFBF0()`; `operator delete` if `(a2&1)`. **No field write.** |
| 1 | `0x009F0AB0` | register | `*(a2+48) = this;` + `sub_A51360("ManagedObject", 0, -1147772803, this)`; then `sub_A53540(a2)`; clears bit 3 of `*(a2+101)`. Class/manager registration, touches no payload. |
| 2 | `0x0054F570` | deserialize | **reads u16 from stream -> `this+8`** (§1) |
| 3 | `0x0054F600` | copy-out | **`target+8 = this+8`** (§1) |
| 4 | `0x01243A70` | `nullsub_25` | empty body `;` |
| 5 | `0x0054D7E0` | graph root | `return off_2767FAC;` |
| 6 | `0x006C7780` | const | `return 0;` |
| 7 | `0x00408BA0` | thunk | `return sub_5B1390();` -> `sub_9F2EB0()` |
| 8 | `0x01243A70` | `nullsub_25` | empty |
| 9 | `0x01243A70` | `nullsub_25` | empty |
| 10 | `0x0169EB60` | const | `return 0;` |
| 11 | `0x01243A70` | `nullsub_25` | empty |
| 12 | `0x006C7780` | const | `return 0;` |
| 13 | `0x017591A0` | const | `return 1;` |
| 14 | `0x01243A70` | `nullsub_25` | empty |
| 15 | `0x01243A70` | `nullsub_25` | empty |
| 16 | `0x004244B0` | const | `return 0.0;` (double) |

**Only slots 2 and 3 touch the payload.** Slots 4/8/9/11/14/15 are the same no-op;
6/10/12/13/16 are constant-return stubs; there is **no slot that converts the u16 to a
float** and no slot that computes a squared radius. Whatever consumes the value does so
outside this vtable.

---

## 4. Reader / u16 -> float radius precomputation — NOT FOUND

- Searched `66 3D FF 7F` (word compare against `0x7FFF`): **0 matches**.
- Searched `3D FF 7F 00 00` (`cmp eax, 7FFFh`): 12 hits at
  `0xa691b6, 0xb0828f, 0xb0829d, 0xb86a50, 0xb86ae9, 0xb86b0f, 0xb86c1c, 0xbe7d09,
  0xbe7d1b, 0xccc529, 0xd52919, 0x1dfc853`. **None was tied to this field** — no
  decompilation showed a `RegionCellDataLoadingDistance`/region-cell object being compared
  to `0x7FFF`. Treated as unproven, not evidence.
- No `movzx`/`movsx` of this field feeding a `cvtsi2ss` / `mulss` / `imul` site was
  located. **No radius precomputation site found.**

Slot 3 shows the payload is copied into a *caller-chosen* target at `+8`; the reader
therefore lives in whatever consumes that target, and cannot be located by xref alone
because slot 3 has only the vtable as an xref and the destination is a runtime argument.

---

## 5. Sibling names (exact name + address)

`LoadingDistance` family:

| Address | Name |
|---|---|
| `0x1E4EB94` | `RegionCellDataLoadingDistance` |
| `0x26D1B28` | `MissionActionLoadingDistance` |
| `0x2726564` | `ActionLoadingDistance` |

`RegionCell` family:

| Address | Name |
|---|---|
| `0x1E563C8` | `GenericRegionCellData` |
| `0x1E563E0` | `RegionCellUserData` |
| `0x1E563F4` | `CityRegionCellData` |
| `0x1E56408` | `RegionCellData` |
| `0x1E59D00` | `AmbienceRegionCellData` |
| `0x1E5B390` | `RegionCellTriangleBlock` |
| `0x1E5B3A8` | `RegionCellTriangleNeighbourInfo` |
| `0x1E5B3C8` | `RegionCell` |
| `0x1E5B3D4` | `RegionCellTriangleList` |
| `0x1E5B3EC` | `RegionCellTriangle` |
| `0x26F5478` | `DistrictRegionCellData` |
| `0x2706FD4` | `AssassinAmbienceRegionCellData` |

`CellSize`: **0 matches.** `Resident`: **0 matches.**
`MaxDistance|MinDistance`: only `FogMaxDistance` @ `0x239AA71` and `0x239BC61` (unrelated).
Adjacent strings around the name table: `pcSoundSet` @ `0x1E4EB88` (immediately before),
`taLoadingDistance` @ `0x1E4EBA0` / `e` @ `0x1E4EBB0` (tail fragments of a longer name
ending in `...taLoadingDistance`).

---

## 6. `0x5F` = 95 and `0x7FFF` — status

- `0x5F` is **written unconditionally by the constructor** (`mov eax, 5Fh` / `mov [esi+8], ax`).
  That is a real code fact. Whether 95 means "metres", "cells" or an enumerated tier is
  **not established** — no unit-conversion or compare site was found.
- `0x7FFF` sentinel: **NOT SUPPORTED by code.** No compare against `0x7FFF` (word or dword)
  could be associated with this field. Do not treat it as "unbounded" on present evidence.
- Inference worth testing later: the sibling `ActionLoadingDistance` /
  `MissionActionLoadingDistance` names suggest "distance at which an action/AI behaviour
  becomes active", which would make the u16 a *gameplay activation distance* rather than a
  render radius. Marked **INFERENCE, unverified**.

---

## 7. Still unknown

1. The concrete class that owns the target object written by slot 3 (the destination is a
   runtime argument; the copy target type is not encoded in the type).
2. The reader: no `u16 -> float` site found, so no proof the value becomes a radius.
3. Units and semantics of `95`.
4. Whether `0x7FFF` is a sentinel (no code evidence).
5. What slot 7 (`sub_5B1390` -> `sub_9F2EB0`) does — one thunk hop was inlined but not read.
