# `sub_1038330(entity, 0)` — what class does it return?

Project: AC4 Black Flag co-op. Binary: `AC4BFSP.exe` (imagebase 0x400000), IDB session used and closed.
Evidence gathered offline (IDA Pro 9.3 / Hex-Rays + existing live log). **No game run.**
Live data source: `D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\phase1_log_14484.txt`.

---

## 0. Headline

`sub_1038330` does **not** return the object produced by the virtual call. It returns
`v11 = *(v10 + 0x64)` — a **pointer field** of `v10`, handed straight to the caller, which then calls
vtable slot **0x1B4 (436)** on it. So the object that owns the hull-health getter is *whatever object
sits at `+0x64` of `v10`*, and `v10` is produced by `(component+0x0C)->vtbl[3]()`.

The class **name** of that object cannot be produced from this binary (AnvilNext ships no MSVC RTTI
names; class identity is only a vtable/descriptor address). The single missing fact is stated in §5.

---

## 1. What `sub_1038330` actually does — VA 0x1038330

Hex-Rays body (trimmed to the relevant path; `a3` = entity, `a4` = the 0/1 flag):

```c
int __usercall sub_1038330(int a1@<ebx>, int a2@<edi>, int a3, char a4)
{
  if ( !a3 ) return 0;
  sub_FA3AA0(&v15);
  if ( a4 ) { (*(void (__thiscall **)(int, int **, int))(*(_DWORD *)a3 + 104))(a3, &v15, 1); }
  else      { sub_79B5E0(&v15, 1); sub_525590(a3); }

  v17 = &v15[HIWORD(v16)];
  ...
  while ( 1 )
  {
    if ( !a4 || ... )
    {
      v10 = (*(int (__thiscall **)(int))(*(_DWORD *)(*v5 + 12) + 12))(*v5 + 12);   // <-- THE CALL
      v11 = *(_DWORD *)(v10 + 100);                                               // <-- +0x64
      if ( v11 )
        if ( (unsigned __int8)sub_101A430(*(_DWORD *)(v10 + 100)) ) break;
    }
    if ( ++v5 == v17 ) { v5 = v15; goto LABEL_13; }
  }
  ...
  return v11;                                                                      // <-- RETURNS v11
}
```

Facts pinned by this body:

* `v10` = result of a **thiscall on the object whose vptr is stored at `component + 0x0C`**, slot
  **+0x0C (slot 3)**, with `this = component + 0x0C`. Load sequence is literally
  `*(_DWORD *)(*(_DWORD *)(*v5 + 12) + 12)`; i.e. `p = *(void**)(comp+0x0C)` then `p->vtbl[3]()`.
* `v11 = *(int*)(v10 + 0x64)`; `+0x64` non-null is the first filter; `sub_101A430(v11)` is the second.
* The function **returns `v11`**, not `v10`.

Consumer confirmation — `C:\Users\Administrator\ac4-decomp\1913100.c`:

```c
v3  = sub_1038330(v9, 0);
v10 = v3;
v11 = ((double (__thiscall *)(int, int))*(_DWORD *)(*(_DWORD *)v3 + 440))(v3, a2);   // 440 = 0x1B8
v17 = ((double (__thiscall *)(int))*(_DWORD *)(*(_DWORD *)v10 + 436))(v10) / v16 * 100.0;  // 436 = 0x1B4
```

So `v3` (= `v11`) is the object whose vtable slot 0x1B4/0x1B8 are the current/max hull values.

---

## 2. `sub_521370` — the lower_bound helper — VA 0x521370

Not a recognised IDA function (mid-template instantiation). Disassembly (0x521370–0x5213A5, the
comparison site):

```
521370  push ebp
521371  mov  ebp, esp
521373  push ebx
521374  mov  ebx, [ebp+10h]        ; last
521377  push esi
521378  push edi
521379  mov  edi, [ebp+0Ch]        ; first
52137c  sub  ebx, edi
52137e  sar  ebx, 2                ; n = (last-first)/4   -> container of 4-byte elements (pointers)
521381  test ebx, ebx
521383  jle  short loc_5213E8
521385  mov  eax, ebx              ; loc_521385: binary-search loop
521387  cdq
521388  sub  eax, edx
52138a  mov  esi, eax
52138c  mov  eax, [ebp+14h]        ; &key
52138f  mov  eax, [eax]            ; key value (dereferenced once)
521391  sar  esi, 1
521393  mov  ecx, [edi+esi*4]      ; candidate element  (this)
521396  mov  edx, [ecx]            ; vptr
521398  lea  edi, [edi+esi*4]
52139b  push eax                   ; arg  = key
52139c  mov  eax, [edx+14h]        ; *** vtable slot +0x14 (slot 5) ***
52139f  call eax                   ; candidate->vtbl[0x14](key)
5213a1  push eax                   ; arg2 = its return value
5213a2  lea  ecx, [ebp+18h]        ; comparator object
5213a5  call sub_512390            ; comparator(...) -> al
5213aa  test al, al
5213ac  jz   short loc_5213BD
5213ae  or   ecx, 0FFFFFFFFh
5213b1  add  edi, 4
5213b4  sub  ecx, esi
5213b6  mov  [ebp+0Ch], edi        ; first = mid + 1
5213b9  add  ebx, ecx
5213bb  jmp  short loc_5213E1
5213bd  mov  edx, [ebp+14h]        ; loc_5213BD (other comparator direction)
5213c0  mov  eax, [edx]
5213c2  mov  ecx, [edi]
5213c4  mov  edx, [ecx]
5213c6  mov  [ebp+10h], eax
5213c9  mov  eax, [edx+14h]        ; *** same vtable slot +0x14 ***
5213cc  call eax                   ; candidate->vtbl[0x14]()
5213ce  mov  ecx, [ebp+10h]
5213d1  push eax
5213d2  push ecx
5213d3  lea  ecx, [ebp+18h]
5213d6  call sub_512390
```

**Key expression (verified):** `key = element->vtbl[0x14](...)`, i.e. the **virtual method at vtable
offset 0x14 = slot 5**, invoked on the candidate element. The load is `mov eax,[edx+14h]` at
`0x52139C` / `0x5213C9`, where `edx = *(element)`. It is *not* the component class id read from a
plain field — it is a virtual call.

**Is the container sorted ascending?** `sub_521370` is a classic lower_bound (binary search halving
`n`, adjusting `first` when `cmp(mid, key)` is true), so yes, the algorithm *assumes* ascending order
by `sub_512390(cmp, a, b)`. But:

> The live dump order is **not** ascending by `crc` (see §3). Therefore the sort key is **not** the
> `crc` printed by the logger, and the dispatch's premise "first component in crc order" is **not**
> supported. `crc` is an unrelated hash of the class name printed by the dump tool.

**What the slot-5 function returns (verified on two classes)** — it returns a **class-descriptor
pointer**, not an integer id:

```c
// VA 0x10A9E80 (component c[0], vtable 0x02695708, slot 5)
_UNKNOWN ***sub_10A9E80() { return off_28BD6EC; }

// VA 0x0070D940 (component c[1], vtable 0x01E66A40, slot 5)
_UNKNOWN ***sub_70D940() { return off_279EB98; }
```

So the ordering key is the **class-descriptor address** (equivalent to the vtable/type identity),
compared by `sub_512390`. Whether descriptor order equals creation order is not established here.

---

## 3. `sub_525590` — VA 0x525590 (builds the candidate list)

Not an IDA function; disassembly head:

```
525590  push ebp
525593  sub  esp, 8
525596  mov  eax, [ebp+arg_0]      ; entity
525599  push ebx
52559a  push 0
52559c  push eax
52559d  movzx eax, word ptr [ecx+66h]   ; count  @ entity+0x66
5255a1  lea  edx, [ebp+arg_0]
5255a4  push edx
5255a5  mov  edx, [ecx+60h]             ; array  @ entity+0x60
5255a8  lea  eax, [edx+eax*4]           ; last = array + count*4
5255ab  push eax
5255ac  push edx                        ; first = array
5255ad  lea  edx, [ebp+var_8]
5255b0  push edx                        ; out iterator
5255b1  call sub_521370                 ; lower_bound
5255b6  mov  ebx, [ebp+var_8]
5255bc  cmp  ebx, [ebp+var_4]
5255bf  jz   short loc_525626
5255c6  movzx edx, word ptr [esi+6]     ; loc_5255C6: destination vector count
5255ca  mov  ecx, [esi+4]               ; capacity (masked 0x3FFF)
5255cd  mov  eax, [ebx]                 ; *it  (component pointer)
5255d6  mov  [ebp+arg_0], eax
...
52561b  mov  [ecx+eax*4-4], edx         ; push_back(component)
52561f  cmp  ebx, [ebp+var_4]
525622  jnz  short loc_5255C6           ; loop to end
```

Confirms: the container is `[entity+0x60]` (pointer array) with count `(u16)[entity+0x66]`, walked
**from the lower_bound position to the end**, pushing each 4-byte component pointer into the output
vector. `sub_1038330` then walks that vector's pointer list in the same order.

### Component table (ship idx=0, ent=3B4AAEF0, comps=23) — as printed, i.e. array order

| k | vt | crc | slot 3 (vtbl[3]) | slot 5 (vtbl[0x14]) |
|---|----|-----|------------------|---------------------|
| 0 | 0x02695708 | 91423769 | 0x010B5280 | 0x010A9E80 |
| 1 | 0x01E66A40 | -1099882746 | 0x0070F560 | 0x0070D940 |
| 2 | 0x01E4A1B0 | 476739111 | 0x00501460 | 0x004ED640 |
| 3 | 0x01E6D9B0 | 492202595 | 0x007A35D0 | 0x0079B5E0 |
| 4 | 0x01E6D9B0 | 492202595 | 0x007A35D0 | 0x0079B5E0 |
| 5 | 0x01E65930 | 715225515 | 0x006F7180 | 0x006F5A20 |
| 6 | 0x01E5F018 | 1139133171 | 0x006966E0 | 0x00694D70 |
| 7 | 0x026E5690 | 1303865978 | 0x016A9CD0 | 0x0169DBF0 |
| 8 | 0x01E59AB0 | -1995306013 | 0x0062A4D0 | 0x0061EC60 |
| 9 | 0x02593FB0 | 1364444245 | 0x0090F5F0 | 0x0090CC60 |
| 10 | 0x02698180 | -1839577357 | 0x01133620 | 0x01115D60 |
| 11 | 0x0268A098 | 1804543191 | 0x00FE6E40 | 0x00FC7720 |
| 12 | 0x01E4FD10 | -1376659994 | 0x0054F410 | 0x0054D780 |
| 13 | 0x026EE630 | -1176494282 | 0x01734430 | 0x01711360 |
| 14 | 0x01E43B00 | -920887496 | 0x00469B80 | 0x0045B4C0 |
| 15 | 0x01E41DA0 | -877900426 | 0x00425470 | 0x00422CA0 |
| 16 | 0x01E4C9F8 | -625729121 | 0x0050D500 | 0x00508740 |
| 17 | 0x01E472E0 | -611827997 | 0x0049A270 | 0x00496720 |
| 18 | 0x02725AA0 | -513971971 | 0x01BDA2C0 | 0x01BA4A80 |
| 19 | 0x01E6CC50 | -401391520 | 0x0078D220 | 0x00777BF0 |
| 20 | 0x0272D378 | 2036133539 | 0x01C8EE10 | 0x01C517B0 |
| 21 | 0x01E63CB8 | -1937071715 | 0x006D5B90 | 0x006C6FA0 |
| 22 | 0x01E4FAB0 | 870870259 | 0x005560F0 | 0x0054CAF0 |

Same rows **sorted by crc, signed ascending** (the ordering the dispatch asked for):

| crc | k | vt |
|-----|---|----|
| -1995306013 | 8 | 0x01E59AB0 |
| -1937071715 | 21 | 0x01E63CB8 |
| -1839577357 | 10 | 0x02698180 |
| -1376659994 | 12 | 0x01E4FD10 |
| -1176494282 | 13 | 0x026EE630 |
| -1099882746 | 1 | 0x01E66A40 |
| -920887496 | 14 | 0x01E43B00 |
| -877900426 | 15 | 0x01E41DA0 |
| -625729121 | 16 | 0x01E4C9F8 |
| -611827997 | 17 | 0x01E472E0 |
| -513971971 | 18 | 0x02725AA0 |
| -401391520 | 19 | 0x01E6CC50 |
| 91423769 | 0 | 0x02695708 |
| 476739111 | 2 | 0x01E4A1B0 |
| 492202595 | 3 | 0x01E6D9B0 |
| 492202595 | 4 | 0x01E6D9B0 |
| 715225515 | 5 | 0x01E65930 |
| 870870259 | 22 | 0x01E4FAB0 |
| 1139133171 | 6 | 0x01E5F018 |
| 1303865978 | 7 | 0x026E5690 |
| 1364444245 | 9 | 0x02593FB0 |
| 1804543191 | 11 | 0x0268A098 |
| 2036133539 | 20 | 0x0272D378 |

Note c[3] and c[4] share one vtable/slot set and c[3]'s slot 5 is `0x0079B5E0` — the same global
getter `sub_1038330` calls with `a4 == 0`. So one of the 23 components *is* the object that
`sub_79B5E0` returns (consistent with it being the "ship" component the accessor walks).

---

## 4. vtbl[3] — what `v10` is

Decompiled slot-3 functions of the component vtables (these are **clone/copy factories**, not simple
getters):

```c
// VA 0x10B5280  (slot 3 of vtable 0x02695708, component c[0])
int __thiscall sub_10B5280(int this, int a2, int a3)
{
  v4 = sub_A38120(off_28BD6EC, a2);        // allocate a new object of class descriptor off_28BD6EC
  sub_717D40(v4, a3);                      // construct
  *(_DWORD *)(v4 + 12)  = *(_DWORD *)(this + 12);
  *(float *)(v4 + 16)   = *(float *)(this + 16);
  v5 = sub_18E79E0();
  sub_A275A0(v5, v4 + 128, this + 128, a3);
  sub_A2D870(v4 + 20,  this + 20,  0);
  sub_A2D870(v4 + 24,  this + 24,  0);
  sub_A2D870(v4 + 28,  this + 28,  0);
  sub_A2D870(v4 + 32,  this + 32,  0);
  sub_A275C0(off_28BD954, v4 + 132, this + 132, a3, 16, 4);
  sub_A2B760(v4 + 36,  this + 36,  0);
  sub_A27530(v4 + 40,  this + 40,  a3);
  sub_A2D870(v4 + 100, this + 100, 0);     // <-- +0x64 IS COPIED
  sub_A2D870(v4 + 104, this + 104, 0);
  sub_A2D870(v4 + 108, this + 108, 0);
  sub_A2D870(v4 + 112, this + 112, 0);
  sub_A2D870(v4 + 116, this + 116, 0);
  sub_A2D870(v4 + 120, this + 120, 0);
  sub_A2D870(v4 + 124, this + 124, 0);
  return v4;
}

// VA 0x70F560  (slot 3 of vtable 0x01E66A40, component c[1])
int __thiscall sub_70F560(_DWORD *this, int a2, int a3)
{
  v4 = sub_A38120(off_279EB98, a2);        // allocate a new object of class descriptor off_279EB98
  sub_5D1660(v4, a3);
  sub_A27530(v4 + 16, this + 4, a3);
  *(_DWORD *)(v4 + 288) = *(this + 72);
  return v4;
}
```

`+0x64` question (dispatch step 4), answered: **yes** — `sub_A2D870(v4 + 100, this + 100, 0)`
(100 = 0x64) copies the source's `+0x64` into the clone, so the non-null test in `sub_1038330` sees
exactly the source object's `+0x64` value. `+0x64` is **not** initialised in these clone bodies; it is
a pointer carried over from the component instance, i.e. a runtime-populated reference (assigned
elsewhere, not by this copy routine).

---

## 5. Conclusion

Verified chain (all steps quoted above):

1. `sub_1038330(ship, 0)` builds a candidate list from `[entity+0x60]`/`[entity+0x66]` (lower_bound
   to end) — `sub_525590` @ 0x525590 + `sub_521370` @ 0x521370.
2. For each candidate it calls `(*(void**)(comp + 0x0C))->vtbl[3]()`, i.e. slot **3** of the vtable
   **stored at `component + 0x0C`** (a thiscall with `this = comp + 0x0C`).
3. That slot is a **clone factory**: `sub_A38120(classDescriptor, alloc)` + field copy, including
   `+0x64`. So `v10` is a **copy of the component class** (descriptor `off_28BD6EC` for c[0],
   `off_279EB98` for c[1]).
4. It then reads `v11 = *(v10 + 0x64)` and **returns `v11`**.
5. The caller (`1913100.c`) immediately calls vtable slot 0x1B4 (current hull) and 0x1B8 (max hull)
   on that returned pointer.

**Returned class:** the object referenced by `+0x64` of the cloned ship component — i.e. the object at
`*(component + 0x0C + 0x64)` = `*(component + 0x70)` in the wrapper frame, **not** the component
itself and **not** `v10`. Its vtable is the one carrying the 0x1B4/0x1B8 hull accessors.

**Single missing fact** (everything else above is proven from the binary):
the concrete class / class-descriptor of the pointer stored at `+0x64` of the component object at
`component+0x0C`. Nothing in `AC4BFSP.exe` names it — AnvilNext has no RTTI names, and the field is
populated at runtime, so it is not recoverable from the static image alone. To name it, one of:
a live read of `*(*(comp+0x0C)+0x64)`'s vptr (game must run — excluded here), or
the setter that stores into `+0x64` (not present in the two clone bodies examined; find its writer by
auditing the component class constructor reachable from `sub_717D40`, which clones call as the ctor).

---

## UNPROVEN / corrections to the dispatch

* **UNPROVEN** — that the vptr used by the slot-3 call (`*(comp+0x0C)`) is the component's own vtable.
  The code loads the vptr from `comp+0x0C`, not from `comp+0`. The two clone bodies decompiled here
  belong to the vtables *printed by the dump* (offset 0), so they only apply if the component's vptr
  lives at `+0x0C`. If it does not, `v10` is a clone of a *different* (embedded) class whose descriptor
  is unknown.
* **CORRECTED** — the component array is **not** sorted by `crc`; the live dump order is not
  crc-ascending (see §3). The lower_bound key is a **virtual call at vtable+0x14 (slot 5)** that
  returns a **class-descriptor pointer** (`off_28BD6EC`, `off_279EB98`), not an integer class id read
  from a field. Whether that descriptor ordering equals creation order is **UNPROVEN**.
* **UNPROVEN** — `sub_A1D0D0` "vtable+20 → class id" mapping; not re-checked in this pass, and it is
  not needed for the result above.
* **UNPROVEN** — which component actually wins the race at runtime: the loop is over the
  lower_bound-suffix, and the first element with `+0x64 != 0` **and** `sub_101A430` true wins.
  `sub_101A430` was described as a spatial predicate; with `a4 == 0` the spatial branch is skipped,
  so the winner is purely "first in list order with non-null `+0x64` that passes `sub_101A430`".
  No runtime confirmation of the winner without a probe.
* **UNPROVEN** — Hex-Rays failed on `sub_521370` and `sub_525590` ("not a function" per IDA); the
  quotes for these are **disassembly**, not decompiled C.
