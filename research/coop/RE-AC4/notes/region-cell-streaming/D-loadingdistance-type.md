# D — `RegionCellDataLoadingDistance`: type layout and data-flow verdict

IDB: `AC4BFSP.exe.i64`, session `4f76b23d` (shared, not closed).
All offsets below are quoted from decompiler output / raw bytes read in this session.

---

## 0. Verdict up front

| Question | Answer |
|---|---|
| Is `0x1E4F490` a vtable of a small data class holding distance floats? | **No.** It is a vtable of a **12-byte codec/type object** that holds a single **16-bit** value at `this+8`. There are no float getters/setters and no `this+0x10/0x14/0x18` accesses. |
| `RegionCellData` member offset for `RegionCellDataLoadingDistance` | **NOT RECOVERED.** The record at `0x276A358` was decoded (see §3) but no field of it was proven to be the member byte-offset, and no consumer was seen using one. |
| Writer of `entry+0x20` (squared radius) | **NOT FOUND.** The store pattern is not unique (60+ candidates) and could not be disambiguated read-only. |
| `LoadingDistance field -> squared -> entry+0x20` | **NOT PROVEN.** Say it plainly: the link is unproven. |

Correction to a prior-stage premise: `entry+0x20` is **not a dword carrying a squared radius**. It is an `__m128` and the consumer requires **all four lanes** to exceed `distSq`, i.e. it is a *splat* of one scalar squared radius (§4).

---

## 1. What `0x1E4F490` actually is

`decompile 0x1E4F490` → `Decompilation failed at 0x1e4f490` (it is data, not code).
`xrefs_to 0x1E4F490` → exactly **two** data xrefs, both inside one tiny function pair:

```
0x54f5c3  data   (inside sub_54F5B0)
0x54f5d6  data   fn=sub_54F5D0
```

### 1.1 Constructor — `sub_54F5B0` (the second xref, and the dword stored at record+0x28)

Raw bytes `0x54F5B0`:

```
55                push ebp
8B EC             mov  ebp, esp
56                push esi
8B 75 08          mov  esi, [ebp+8]        ; this
8B CE             mov  ecx, esi
E8 22 06 0A 00    call <base-class ctor>
B8 5F 00 00 00    mov  eax, 5Fh
C7 06 90 F4 E4 01 mov  dword ptr [esi], offset off_1E4F490   ; <-- vtable
66 89 46 08       mov  [esi+8], ax         ; <-- WORD at +8 = 0x005F
5E 5D C3          pop esi / pop ebp / retn
```

Note: `xrefs_to` reported "No function at 0x54f5b0" — IDA has not defined a function there
(it sits between `sub_54F570` (ends `0x54F5A6`) and `sub_54F5D0`). Decoded by hand from the
raw bytes above. **Inference:** `0x005F` (95) is a type/property id, not a distance.

### 1.2 Destructor — `sub_54F5D0`

```c
_DWORD *__thiscall sub_54F5D0(_DWORD *this, char a2)
{
  *this = &off_1E4F490; /*0x54f5d6*/
  sub_5EFBF0(); /*0x54f5dc*/
  if ( (a2 & 1) != 0 ) /*0x54f5e5*/
    operator delete(this); /*0x54f5e8*/
  return this; /*0x54f5f2*/
}
```
Classic MSVC scalar-deleting destructor. Confirms `0x1E4F490` is a **vtable pointer** stored at object `+0`.

### 1.3 Vtable extent: **17 slots**, and the next vtable starts at `0x1E4F4D4`

Proof that the block is not one ~60-slot table: `sub_54F660` is the deleting destructor of a
**different** class and writes a **different** vtable pointer:

```c
_DWORD *__thiscall sub_54F660(_DWORD *this, char a2)
{
  *this = &off_1E4F4D4; /*0x54f666*/
  dword_2AC1694 = 0; /*0x54f66c*/
  sub_1468120(this); /*0x54f676*/
  ...
}
```

`0x1E4F4D4 - 0x1E4F490 = 0x44 = 17 dwords`, so the `off_1E4F490` vtable holds slots
`[0]..[16]` = `0x1E4F490 .. 0x1E4F4D0`. The prior stage's "~60 slots" is the sum of several
adjacent vtables packed in the same metadata blob.

Slot map (dwords read at `0x1E4F490`, first 17):

| slot | addr of slot | value | note |
|---|---|---|---|
| 0 | 0x1E4F490 | `0x0054F5D0` | deleting destructor (§1.2) |
| 1 | 0x1E4F494 | `0x009F0AB0` | not examined |
| 2 | 0x1E4F498 | `0x0054F570` | **reads WORD from stream -> this+8** (§1.4) |
| 3 | 0x1E4F49C | `0x0054F600` | **writes this+8 into record+8** (§1.4) |
| 4 | 0x1E4F4A0 | `0x01243A70` | shared stub (repeats all over the blob) |
| 5 | 0x1E4F4A4 | `0x0054D7E0` | `return off_2767FAC;` -> reflection graph root |
| 6..16 | 0x1E4F4A8..0x1E4F4D0 | `0x006C7780`, `0x00408BA0`, `0x01243A70` ×2, `0x0169EB60`, `0x01243A70`, `0x006C7780`, `0x017591A0`, `0x01243A70`, `0x01243A70`, `0x004244B0` | mostly shared stubs / same addresses reused in the neighbouring vtables |

### 1.4 The only two slots that touch object state — both touch `+8` as a **WORD**

Slot 2, `sub_54F570` — stream reader of a 16-bit value:

```c
unsigned int __thiscall sub_54F570(_WORD *this, int a2)
{
  sub_1426140(a2); /*0x54f57b*/
  result = *(_DWORD *)(a2 + 20) + 2; /*0x54f583*/
  if ( result > *(_DWORD *)(a2 + 24) ) /*0x54f589*/
    result = sub_9F0990(a2); /*0x54f58d*/
  *(this + 4) = **(_WORD **)(a2 + 20); /*0x54f598*/     // this+8 (WORD) = *stream
  *(_DWORD *)(a2 + 20) += 2; /*0x54f59c*/               // stream pos += 2
  return result; /*0x54f5a0*/
}
```

Slot 3, `sub_54F600` — publishes the 16-bit value into the reflection record:

```c
int __thiscall sub_54F600(_WORD *this, int a2, int a3)
{
  v4 = sub_A38120((int)off_2767FAC, a2); /*0x54f61d*/
  sub_14E6C60(v4, a3); /*0x54f623*/
  *(_WORD *)(v4 + 8) = *(this + 4); /*0x54f62c*/        // record+8 = this+8
  return v4; /*0x54f630*/
}
```
(`this + 4` on a `_WORD*` is byte `+8`.)

Slot 5, `sub_54D7E0`:
```c
_UNKNOWN ***sub_54D7E0() { return off_2767FAC; /*0x54d7e5*/ }
```

### 1.5 Type layout (measured, not inferred)

| offset | size | type | evidence |
|---|---|---|---|
| +0x00 | 4 | `void **vftable` = `off_1E4F490` | ctor `mov [esi], offset off_1E4F490`; dtor `*this = &off_1E4F490` |
| +0x04 | 4 | unknown dword | never touched by slots 0/2/3/5 (no reads/writes seen) |
| +0x08 | 2 | **`uint16`** | ctor `mov [esi+8], ax` with `ax=0x5F`; slot 2 writes a WORD; slot 3 reads a WORD |
| +0x0A | 2 | padding | object size 12 bytes (§3 gives `0x0C`) |

**No float field exists in this object.** No slot reads or writes `this+0x10`, `+0x14`, `+0x18`,
`+0x1C`, `+0x20`. The "getters/setters over `this+N`" description is not supported by the code.

---

## 2. Constructors / initialisers found

- `sub_54F5B0` — the **only** constructor (writes vtable + `WORD 0x5F` at `+8`). No other
  function references `0x1E4F490`: `xref_count = 2`, both listed in §1.1.
- Therefore there is **no** function anywhere that writes "several consecutive floats" into
  `this+N` for this type — such a function does not exist, because the type has no float fields.
- The two adjacent-class destructors (`sub_54F5D0`, `sub_54F660`) and the blobs of `0x01243A70`
  show this region `0x1E4F470..0x1E4F59C` is a **packed metadata blob of many small vtables
  immediately followed by string data** (right after dword 67 of the region the bytes are
  `53 70 61 77 6E 65 64` = `"Spawne`… — the `"Spawned Cinematic Entity ID:%s"` literal).
  There is no zero terminator, i.e. do not delimit vtables here by scanning for `00 00 00 00`.

---

## 3. The reflection record at `0x276A358` (real bytes, decoded)

Raw read at `0x276A340`, length `0x80`:

```
0x276A348: 88 7f 76 02        -> 0x02767F88   (pointer, unknown)
0x276A358: 94 eb e4 01        -> 0x01E4EB94   = "RegionCellDataLoadingDistance" string
0x276A35C: 2b 47 f1 b6        -> 0xB6F1472B   = crc32("RegionCellData")        <-- PARENT class
0x276A360: e3 50 48 08        -> 0x084850E3   = crc32("RegionCellDataLoadingDistance") <-- OWN name
0x276A364: 0c 00 00 00        -> 12           (dword; matches the 12-byte class of §1.5)
0x276A368: 00 00 00 00
0x276A36C: 00 00 00 00
0x276A370: 00 00 00 00
0x276A374: 00 00 00 00
0x276A378: 00 00 00 00
0x276A37C: ff 7f ff 7f        -> 0x7FFF7FFF   (= two WORDs 32767, 32767, or one dword 2147450879)
0x276A380: b0 f5 54 00        -> 0x0054F5B0   = the CONSTRUCTOR sub_54F5B0 (§1.1)
0x276A384: 00 00 00 00 ...
```

Record layout, **as observed** (base `0x276A358`):

| off | type | value | meaning |
|---|---|---|---|
| +0x00 | `char*` | `0x01E4EB94` | type name string |
| +0x04 | `u32` | `0xB6F1472B` | crc32 of the **parent** name (`RegionCellData`) |
| +0x08 | `u32` | `0x084850E3` | crc32 of the type's **own** name |
| +0x0C | `u32` | `12` | matches the 12-byte object of §1.5 (**inference**) |
| +0x10..+0x20 | `u32`×5 | 0 | — |
| +0x24 | `u32` (or 2×`u16`) | `0x7FFF7FFF` | default / clamp pair, 32767 — **inference**, not proven |
| +0x28 | `void(*)()` | `0x0054F5B0` | factory/ctor of the type object |

Caveat on the dispatch premise: `crc32("RegionCellDataLoadingDistance") = 0x084850E3` is at
**`0x276A360`**, not `0x276A35C`. `0x276A35C` holds `0xB6F1472B` = `crc32("RegionCellData")`.
So the two hashes sit **adjacent**: `+0x04` = parent, `+0x08` = self. That adjacency is the most
likely source of the earlier confusion.

### 3.1 Registry lookup `sub_A38120` (used by slot 3)

```c
int __cdecl sub_A38120(int a1, int a2)
{
  result = a2; /*0xa38123*/
  if ( !a2 ) /*0xa38128*/
  {
    v3 = *(_DWORD *)(a1 + 24); /*0xa38139*/
    v4 = sub_A085B0(v3, *(_BYTE *)(a1 + 88) & 0x7F, dword_4DD5EE0); /*0xa38142*/
    v5 = sub_4061F0(v3, 1, v4); /*0xa38153*/
    (*(void (__cdecl **)(int))(a1 + 48))(v5); /*0xa38156*/
    return v5; /*0xa3815b*/
  }
  return result; /*0xa3815f*/
}
```
This is **not** a hash->record map lookup; with a non-null `a2` it returns `a2` unchanged, and
with null it allocates via an allocator at `a1+24` / vfunc at `a1+48`. So `sub_54F600`'s
`*(_WORD *)(v4 + 8)` is writing through a caller-supplied object, **not** through a
hash-resolved record. I could not reproduce a "hash -> member offset" mapping here.

Consequence for task 3: **no member-offset field was found or proven.** I did not find any code
that reads the `12` at record `+0x0C` nor any code that maps `0x084850E3` to a `RegionCellData`
member offset. The `+0x0C` value matching the object size is suggestive only.

---

## 4. The consumer `sub_4B84F0` — what `entry+0x20` really is

```c
    v10 = *(_DWORD *)(v2 + 228);            // manager+0xE4 = count
    v11 = *(__m128 ***)(v2 + 224);          // manager+0xE0 = array of entry POINTERS
    for ( i = &v11[v10]; v11 < i; v23 = v11 )
    {
      v12 = *v11;                           // v12 = entry
      v13 = *(_DWORD *)(v20 + 8);           // camera holder
      v19 = (*v11)[2];                      // entry+0x20  (__m128)
      ...
      v15 = _mm_sub_ps( masked(v14[3]), v12[3] );   // camPos - entry+0x30
      v16 = _mm_mul_ps(v15, v15);
      v17 = _mm_add_ps(_mm_shuffle_ps(v16, v16, 78), v16);
      if ( _mm_movemask_ps(_mm_cmplt_ps(_mm_add_ps(_mm_shuffle_ps(v17, v17, 17), v17), v19)) == 15 )
```

- `entry+0x30` = `__m128` position (`v12[3]`).
- `entry+0x20` = `__m128` (`v12[2]`, i.e. `(*v11)[2]`).
- `distSq` is broadcast to **all four lanes** by the two shuffles, then compared with `v19`
  lane-wise and `movemask == 15` requires **every lane** to be strictly less.
  Therefore `entry+0x20` must be a **splat of one scalar squared radius**, not a packing of
  four different values.

**So the "near/far pair" reading of the hypothesis is contradicted by the consumer itself:** a
near/far pair in one `__m128` would fail the `movemask == 15` test on three lanes. Whatever the
source field is, the consumer sees a single scalar splatted four times.

---

## 5. Task 4/5 — writer of `entry+0x20`: NOT FOUND / NOT PROVEN

Attempts made (all read-only):

1. Callers of `sub_4B84F0`: exactly one, `sub_585820`. Its decompilation fails
   (`Decompilation failed at 0x585820 (address: 0x585833)`) — IDA mis-parsed it; decoded by hand
   from raw bytes it is a **cleanup/destructor**:
   ```
   56               push esi
   8B F1            mov  esi, ecx
   8B 0E            mov  ecx, [esi]        ; this->[0]
   57               push edi
   8D BE 64 02 00 00 lea edi, [esi+264h]
   57               push edi
   81 C1 90 00 00 00 add  ecx, 90h
   E8 ...           call sub_583D37
   8B 06            mov  eax, [esi]
   57 50            push edi / push eax
   E8 ...           call sub_8884DC
   83 C4 08         add  esp, 8
   8D 8E 3C 03 00 00 lea ecx, [esi+33Ch]
   51               push ecx
   8B 0E            mov  ecx, [esi]
   81 C1 B8 00 00 00 add  ecx, 0B8h
   E8 ...           call sub_583D37
   5F 5E C3         pop edi / pop esi / retn
   ```
   Useful fact: the object owning the consumer holds `*(this+0)` (a sub-object) plus own fields
   at `+0x264` and `+0x33C`. The `a1` of `sub_4B84F0` is most likely that `*(this+0)` sub-object
   (inference — the caller passes `this->[0]+0x90`/`+0xB8` to a teardown helper).

2. Byte-pattern search for the paired stores (the shape an initialiser of such an entry has):
   - `0F 29 ?? 20 0F 29 ?? 30` (movaps -> +0x20 then +0x30): **60+ matches**
     (`0x421d76, 0x423f91, 0x423fa1, 0x429a18, 0x42e719, 0x45cae8, 0x4602f4, 0x488ca6, 0x499059, 0x49e5dd, 0x4a7118, 0x4a71db, 0x4cc2e6, 0x4ccc05, …`).
   - `0F 11 ?? 20 0F 11 ?? 30` (movups): `0x1c51383, 0x1c5b617`.
   - `F3 0F 11 ?? 20 F3 0F 11 ?? 30` (movss): `0x7ab9c3, 0x7adea7, 0x128b7dc, 0x180005a`.
   With wildcarded registers the pattern cannot be tied to *this* struct, and the entry type's
   vtable was never recovered (the consumer reads `v12[0]`/`v12[1]` but never uses them), so there
   is no way to attribute any match read-only.

3. Byte-pattern search on the manager fields `+0xE0` / `+0xE4`
   (`89 ?? E0 00 00 00`, `89 ?? E4 00 00 00`, `C7 ?? E4 00 00 00 ........`): 40+ matches each —
   `0xE0`/`0xE4` are extremely common struct offsets, so an intersection is guesswork. Not used.

**Nothing in this session shows a single squared-radius computation feeding
`entry+0x20`, and nothing shows any read of a `RegionCellDataLoadingDistance` field at all.**

---

## 6. What would settle it (next round)

1. Recover the entry type: `entry+0x00` and `entry+0x04` are read as dwords in the consumer's
   setup but unused. Dump the `manager+0xE0` array at runtime, or find the **allocator** for the
   entries (search for the allocation size of the entries — trace `sub_4061F0`/`sub_A085B0`
   callers that then `movaps` into `+0x20/+0x30` in the *same* function).
2. Identify the owning class of `sub_4B84F0` (the `*(this+0)` sub-object with `+0x90`,
   `+0xB8`, `+0x264`, `+0x33C`) and decompile its **load/build** function — that is where the
   array is populated.
3. Re-examine whether `RegionCellDataLoadingDistance` at record `+0x0C = 12` is a byte offset
   into `RegionCellData` or the type's size: dump two or three **sibling** records (other
   `RegionCellData*` names) and compare the `+0x0C` column, plus find any code that indexes a
   `RegionCellData` object with a value taken from `+0x0C`.

---

## 7. One-line summary

`0x1E4F490` is the 17-slot vtable of a 12-byte reflection **codec** whose only state is a
`uint16` at `+8` (ctor `sub_54F5B0` seeds it to `0x5F`); `RegionCellDataLoadingDistance`'s
record at `0x276A358` stores `name / crc32(parent) / crc32(self) / 12 / 0x7FFF7FFF / ctor`;
`entry+0x20` in `sub_4B84F0` is a **4-lane splat** of one squared radius, and **no writer of it
and no link from any LoadingDistance field was proven** — verdict **NOT PROVEN**.
